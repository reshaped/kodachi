// Write each output's S-records from the ELF input's segments.
#include "cnvs_elf.h"
#include <stdlib.h>
#include <string.h>

int SHC_CDECL convert_elf(cnvs_elf_header *header, cnvs_segment *segments)
{
    int index;
    int status;
    cnvs_segment *segment;

    g_output = &g_first_output;
    open_input_stream(&g_input.buffered);
    if (!g_error) {
        while (g_output != NULL) {
#if !defined(_MSC_VER)
            // The original reads status without setting it when the S0
            // record fails or the header lists no segments. On the first
            // output it is uninitialized. On a later one it holds what
            // the output before left.
            status = CNVS_ELF_NEXT_SEGMENT;
#endif
            segment = segments;
            open_output(g_output);
            if (!g_error) {
                emit_header_record();
                if (!g_error) {
                    for (index = 0; index < header->phnum; segment++, index++) {
                        status = convert_elf_segment(segment);
                        // A last segment below the range marks the output
                        // empty, even after earlier segments wrote data.
                        if (status == CNVS_ELF_BELOW_RANGE) {
                            status = header->phnum - index - 1 == 0
                                         ? CNVS_ELF_RANGE_EMPTY
                                         : CNVS_ELF_NEXT_SEGMENT;
                        }
                        if (status != CNVS_ELF_NEXT_SEGMENT) {
                            break;
                        }
                    }
                    if (!g_error && (status == CNVS_ELF_NEXT_SEGMENT ||
                                     status == CNVS_ELF_RANGE_DONE)) {
                        emit_elf_end(header);
                        emit_elf_extra_end(*header);
                    }
                }
                close_output(g_output);
                if (!g_error && status == CNVS_ELF_RANGE_EMPTY) {
                    report_error(CNVS_EMPTY_RANGE, g_output->path);
                    if (remove(g_output->path) == -1) {
                        report_error(CNVS_DELETE_ERROR, g_output->path);
                        status = CNVS_ELF_ERROR;
                    }
                }
                if (status == CNVS_ELF_ERROR) {
                    break;
                }
            }
            g_output = g_output->next;
        }
        close_input_stream(&g_input.buffered);
    }
    free(segments);
    if (!g_error) {
        return 0;
    }
    for (g_output = &g_first_output; g_output != NULL;
         g_output = g_output->next) {
        if (stock_access(g_output->path, CNVS_ACCESS_EXISTS) == 0) {
            if (remove(g_output->path) == -1) {
                report_error(CNVS_DELETE_ERROR, g_output->path);
            }
        }
    }
    return 1;
}

int SHC_CDECL emit_elf_end(cnvs_elf_header *header)
{
    signed char entry_width;
    short address_bytes;

    entry_width = srecord_address_width(&header->entry);
    address_bytes = entry_width;
    strcpy((char *)g_output->record, g_elf_ends[address_bytes]);
    write_srecord_address(entry_width, &header->entry);
    finish_srecord(0, address_bytes, g_output->record);
    write_srecord();
    return g_error != 0;
}

int SHC_CDECL emit_elf_data(const unsigned char *data, unsigned int length,
                            unsigned int start)
{
    unsigned int address, remaining;
    unsigned int record_bytes;
    // VC4.0 matches the original only with this signed copy of remaining.
    // With remaining in its place, no count of names gives the original.
    // At the nearest count, VC4.0 swaps ECX and EDI. It also compares first
    // with address, where the original compares address with first.
    int segment_length;
    signed char width, forced_width, required_width;

    remaining = length;
    address = start;
    record_bytes = 0;
    // The code below sets forced_width when g_forced_record_type is set,
    // and reads it only then. So the original, which leaves it unset here,
    // never reads it unset.
#if !defined(_MSC_VER)
    forced_width = 0;
#endif
    if (g_output->range_kind == CNVS_ADDRESS_RANGE) {
        unsigned int first = g_output->first;

        segment_length = remaining;
        if (address < first) {
            // VC4.0 matches the original with first in the test above and in
            // the assignment to address. Everywhere else in this block, the
            // Windows build reads g_output->first again. With first
            // throughout, VC4.0 emits 6 fewer bytes. With g_output->first
            // throughout, VC4.0 emits 2 more.
            if ((unsigned int)segment_length + address <= g_output->first) {
                return CNVS_ELF_BELOW_RANGE;
            }
            data += g_output->first - address;
            // The original sets address before it subtracts, so remaining
            // keeps the whole length. When last lies past the segment's
            // end, the copy then runs past the segment's buffer. It reads
            // up to first - start bytes beyond it. The native build
            // subtracts the skipped prefix.
#if !defined(_MSC_VER)
            remaining -= first - address;
            address = first;
#else
            address = first;
            remaining = (unsigned int)(segment_length - (int)g_output->first +
                                       (int)address);
#endif
        } else if (address > g_output->last) {
            if (g_output->has_prior_data == 1) {
                return CNVS_ELF_RANGE_DONE;
            }
            if (g_output->has_prior_data == 0) {
                return CNVS_ELF_RANGE_EMPTY;
            }
        }
    }
    if (g_forced_record_type) {
        required_width = srecord_address_width(&address);
        // The cast changes no value, since g_forced_record_type is at most
        // 3. Without it, VC4.0 zero-extends the type where the original
        // sign-extends it, and emits 1 more byte.
        if (required_width > (signed char)g_forced_record_type + 1) {
            report_error(CNVS_ADDRESS_OVERFLOW, NULL);
            return CNVS_ELF_ERROR;
        }
        forced_width = g_forced_record_type + 1;
    }
    while (remaining) {
        // Widen the address so that a full line's last byte, 15 past it,
        // still fits. A short tail gets the same width.
        required_width = srecord_address_width(&address);
        if (required_width == 2 && address > CNVS_S1_LAST_START) {
            required_width = 3;
        } else if (required_width == 3 && address > CNVS_S2_LAST_START) {
            required_width = 4;
        }
        if (g_forced_record_type) {
            if (required_width > forced_width) {
                report_error(CNVS_ADDRESS_OVERFLOW, NULL);
                return CNVS_ELF_ERROR;
            }
            width = forced_width;
        } else {
            width = required_width;
        }
        strcpy((char *)g_output->record, g_elf_data_types[width]);
        write_srecord_address(width, &address);
        g_srecord_cursor = (unsigned char *)(g_output->record + width + 2);
        while (remaining && record_bytes < CNVS_LINE_BYTES) {
            if (g_output->range_kind == CNVS_ADDRESS_RANGE &&
                address > g_output->last) {
                remaining = 0;
                break;
            }
            write_hex_byte(*data, g_srecord_cursor);
            ++data;
            record_bytes++;
            remaining--;
            address++;
            g_srecord_cursor += 2;
        }
        finish_srecord(width, record_bytes, g_output->record);
        write_srecord();
        if (g_error) {
            return CNVS_ELF_ERROR;
        }
        record_bytes = 0;
        if (g_output->range_kind == CNVS_ADDRESS_RANGE &&
            address > g_output->last) {
            return CNVS_ELF_RANGE_DONE;
        }
    }
    g_output->has_prior_data = 1;
    return CNVS_ELF_NEXT_SEGMENT;
}

int SHC_CDECL convert_elf_segment(const cnvs_segment *segment)
{
    unsigned char *data;
    int status;
    int bytes_read;

    if (segment->filesz == 0) {
        return CNVS_ELF_NEXT_SEGMENT;
    }
    data = malloc(segment->filesz);
    if (data == NULL) {
        report_error(CNVS_OUT_OF_MEMORY, NULL);
        return CNVS_ELF_ERROR;
    }
    // The original returns after a seek or read error without freeing
    // data. The native build frees it.
    rewind(g_input.buffered.stream);
    if (fseek(g_input.buffered.stream, segment->offset, SEEK_SET) != 0) {
#if !defined(_MSC_VER)
        free(data);
#endif
        report_error(CNVS_READ_ERROR, g_input.buffered.path);
        return CNVS_ELF_ERROR;
    }
    bytes_read = (int)fread(data, 1, segment->filesz, g_input.buffered.stream);
    if (bytes_read < (int)segment->filesz) {
#if !defined(_MSC_VER)
        free(data);
#endif
        if (!ferror(g_input.buffered.stream)) {
            report_error(CNVS_BAD_FORMAT, g_input.buffered.path);
            return CNVS_ELF_ERROR;
        }
        report_error(CNVS_READ_ERROR, g_input.buffered.path);
        return CNVS_ELF_ERROR;
    }
    status = emit_elf_data(data, segment->filesz, segment->vaddr);
    free(data);
    return status;
}

int SHC_CDECL emit_elf_extra_end(cnvs_elf_header header)
{
    unsigned int zero = 0;

    if (!g_append_s9) {
        return 0;
    }
    if (srecord_address_width(&header.entry) == 2) {
        return 0;
    }
    strcpy((char *)g_output->record, g_elf_s9);
    write_srecord_address(2, &zero);
    finish_srecord(0, 2, g_output->record);
    write_srecord();
    return g_error != 0;
}
