// The output's programs: each output section's data read into chunk ranges,
// and the ELF headers that place them. output_sysrof reads its programs here
// too.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_debug.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

#define PT_LOAD 1
#define PF_X 1
#define PF_W 2
#define PF_R 4
#define EM_SH 42
#define EM_H8_300 46
#define EM_H8_300H 47
#define EM_H8S 48
#define EM_H8_500 49
#define ET_EXEC 2
#define EV_CURRENT 1
#define ELFDATA2LSB 1
#define ELFDATA2MSB 2
#define ELFCLASS32 1

// ELF has no class for 16-bit addresses, and the linker gives them 3.
#define ELFCLASS16 3

// The bits of an output section's permissions that build_segment turns into
// PF_R, PF_W and PF_X.
#define PERMISSION_READ 2
#define PERMISSION_WRITE 8
#define PERMISSION_EXECUTE 32

// The bytes INIT_ELF_HEADER gives the machine name, which a length byte
// counts. The originals give it 32 bytes, and a longer name runs past them.
// The native build gives it 128, room for any count a signed char holds.
#if !defined(_MSC_VER)
#define MACHINE_NAME_CAPACITY 128
#else
#define MACHINE_NAME_CAPACITY 32
#endif

// Find the entry point and fill the header fields that make_elf_header and
// make_debug_header share. A machine name that none of the cases knows leaves
// machine as it was. Both originals repeat this code in full in each function,
// so it is a macro.
//
// Both originals store ELFCLASS32 once for each of the widths 32 and 24.
// VC4.1 and VC5.0 build both stores only from separate arms. With one test
// of both widths, make_elf_header is 8 bytes shorter in R10 and 4 in R26.
//
// Both originals load g_machine_id first. VC4.1 and VC5.0 do so only through
// id. With g_machine_id in the sum, VC4.1 holds p in EAX, where R10 has ESI.
// VC5.0 then adds with LEA, where R26 has ADD.
#define INIT_ELF_HEADER()                                                      \
    do {                                                                       \
        char name[MACHINE_NAME_CAPACITY];                                      \
        char *p;                                                               \
        char length;                                                           \
        int i, id;                                                             \
        resolve_entry();                                                       \
        g_output_header.ident[0] = 0x7f;                                       \
        g_output_header.ident[1] = 'E';                                        \
        g_output_header.ident[2] = 'L';                                        \
        g_output_header.ident[3] = 'F';                                        \
        if (g_address_width == 32) {                                           \
            g_output_header.ident[4] = ELFCLASS32;                             \
        } else if (g_address_width == 24) {                                    \
            g_output_header.ident[4] = ELFCLASS32;                             \
        } else if (g_address_width == 16) {                                    \
            g_output_header.ident[4] = ELFCLASS16;                             \
        }                                                                      \
        if (g_elf_endian == 1) {                                               \
            g_output_header.ident[5] = ELFDATA2LSB;                            \
        } else {                                                               \
            g_output_header.ident[5] = ELFDATA2MSB;                            \
        }                                                                      \
        g_output_header.ident[6] = EV_CURRENT;                                 \
        g_output_header.ident[7] = 0;                                          \
        g_output_header.type = ET_EXEC;                                        \
        id = g_machine_id;                                                     \
        p = g_string_table + id;                                               \
        length = *p++;                                                         \
        for (i = 0; i < length; ++i) {                                         \
            name[i] = *p++;                                                    \
        }                                                                      \
        switch (length) {                                                      \
        case 2:                                                                \
            if (!strncmp(name, g_machine_sh, 2)) {                             \
                g_output_header.machine = EM_SH;                               \
            }                                                                  \
            break;                                                             \
        case 6:                                                                \
            if (!strncmp(name, g_h8300, 6)) {                                  \
                g_output_header.machine = EM_H8_300;                           \
            } else if (!strncmp(name, g_h8500, 6)) {                           \
                g_output_header.machine = EM_H8_500;                           \
            }                                                                  \
            break;                                                             \
        case 7:                                                                \
            if (!strncmp(name, g_h8300h, 7)) {                                 \
                g_output_header.machine = EM_H8_300H;                          \
            } else if (!strncmp(name, g_h8300l, 7)) {                          \
                g_output_header.machine = EM_H8_300;                           \
            }                                                                  \
            break;                                                             \
        case 8:                                                                \
            if (!strncmp(name, g_h8s2000, 8) ||                                \
                !strncmp(name, g_h8s2600, 8)) {                                \
                g_output_header.machine = EM_H8S;                              \
            }                                                                  \
            break;                                                             \
        }                                                                      \
        g_output_header.version = EV_CURRENT;                                  \
        if (g_has_entry == 1) {                                                \
            g_output_header.entry = g_entry_address;                           \
        }                                                                      \
        g_output_header.program_offset = ELF_HEADER_SIZE;                      \
    } while (0)

void SHC_CDECL build_elf(void)
{
    lnk_output_section *sections;
    int i;
    int count = g_output_section_count;

    if (count > SECTION_LIMIT) {
        report_error(LNK_TOO_MANY_SECTIONS, 0, 0, 0);
        fatal_exit();
    }
    reset_output_tables();
    for (i = 0; i < count; ++i) {
        // VC4.1 builds R10's loop only through sections. With
        // g_output_sections indexed directly, VC4.1 loads it again after each
        // call.
        sections = g_output_sections;
        new_program(&sections[i]);
    }
    read_elf_programs();
    // Both originals count g_output_section_count down in EDI, with DEC and
    // JNE. VC4.1 and VC5.0 build that only from the countdown. With
    // i < count, each compares i with the count at the loop's foot.
    for (i = 0, count = g_output_section_count; count > 0; ++i, --count) {
        build_segment(i);
    }
    make_elf_header();
    layout_programs();
    output_elf();
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ELF_SIDECAR) {
        emit_sidecar();
    }
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ELF &&
        (g_debug == LNK_OPTION_ON || g_enable_sdebug == 1)) {
        report_error(LNK_NO_DEBUG_INFORMATION, 0, 0, 0);
    }
    free_programs();
    free_program_headers();
    free_chunk_ranges();
}

void SHC_CDECL reset_output_tables(void)
{
    memset(g_output_header.ident, 0, sizeof(g_output_header.ident));
    g_output_header.type = 0;
    g_output_header.machine = 0;
    g_output_header.version = 0;
    g_output_header.entry = 0;
    g_output_header.program_offset = 0;
    g_output_header.section_offset = 0;
    g_output_header.flags = 0;
    g_output_header.header_size = 0;
    g_output_header.program_size = 0;
    g_output_header.programs = 0;
    g_output_header.section_size = 0;
    g_output_header.sections = 0;
    g_output_header.names = 0;
    g_phdr_tail = 0;
    g_current_phdr = 0;
    g_phdr_index = 0;
    g_phdr_count = 0;
    g_phdr_reserved = 0;
    g_chunk_tail = 0;
    g_current_chunk = 0;
    g_chunk_index = 0;
    g_chunk_count = 0;
    g_chunk_bytes = 0;
    g_program_tail = 0;
    g_current_program = 0;
    g_program_index = 0;
    g_program_count = 0;
    g_program_reserved = 0;
    g_phdr_blocks = 0;
    g_chunk_blocks = 0;
    g_shdr_blocks = 0;
    g_program_blocks = 0;
    g_name_blocks = 0;
    g_shdr_tail = 0;
    g_current_shdr = 0;
    g_shdr_index = 0;
    g_shdr_count = 0;
    g_shdr_reserved = 0;
    g_name_base = 0;
    g_name_tail = 0;
    g_name_pos = 0;
    g_name_bytes = 0;
    g_debug_name_offset = 0;
    g_line_name_offset = 0;
    g_names_offset = 0;
    g_line_output = &g_line_spool;
    g_debug_output = &g_debug_spool;
}

// Read each input's section records, from its position, into the output
// sections. rof says the output is SYSROF, and there an output section gets a
// program before its first data. Sections of modules that have left the link
// are skipped. A library's chained modules share one open stream. Each
// input's position is left at its debug records, or at -1 if it has none. A
// failure reports its code with the input's path and exits. read_elf_section
// and read_rof_section report only LNK_ILLEGAL_FILE_FORMAT that way. Their
// other codes are dropped, and the walk goes on. Both originals hold this
// walk in full in each reader below, with rof fixed. VC4.1 compiles both
// readers at the end of the file, so the names declared below them break
// their ties too.
static SHC_INLINE void read_programs(int rof)
{
#if SHC_VC4
    // R10's original compares g_input_count with 0 in memory before it
    // copies the count to the frame. VC4.1 builds that from the loop on i
    // below. From R26's countdown, it loads the count into a register and
    // stores it before the test.
    int i, count = g_input_count;
    int shared = 0, base = 0;
    lnk_input *input;
#else
    int count = g_input_count;
    lnk_input *input = g_input_table;
    int shared = 0, base = 0;
#endif
    const char *path;
    const unsigned char *p;
    int id, error, index, output, n;
    lnk_module *module;
    lnk_input_section *section;
    int *map;
    lnk_output_section *dest;

#if !defined(_MSC_VER)
    // path is set where a stream opens, and the first input always opens
    // one. The native build clears it so that its compiler sees it set.
    path = NULL;
#endif
#if SHC_VC4
    for (i = 0, input = g_input_table; i < count; ++i, ++input) {
#else
    while (count > 0) {
#endif
        if (input->kind == INPUT_FILE ||
            (input->kind == INPUT_MODULE && !shared)) {
            id = input->name;
            // stock_fopen takes the sum again, though path holds it. With path
            // there, VC4.1 loads the offset before g_string_table, where R10
            // loads g_string_table first. VC5.0 forms the sum with ADD, where
            // R26 has LEA, and picks other registers.
            path = g_string_table + id;
            g_record_file = stock_fopen(g_string_table + id, g_elf_read_mode);
            if (!g_record_file) {
                report_error(LNK_CANNOT_OPEN, path, 0, 0);
                fatal_exit();
            }
        }
        if (stock_fseek(g_record_file, input->position, FILE_START)) {
            report_error(LNK_CANNOT_READ, path, 0, 0);
            fatal_exit();
        }
        if (input->kind == INPUT_MODULE && input->index != -1) {
            shared = 1;
        } else {
            shared = 0;
        }
        error = read_record(g_library_data);
        if (error) {
            report_error(error, path, 0, 0);
            fatal_exit();
        }
        while ((g_library_data[0] & RECORD_TYPE) == SELECTION_RECORD) {
            p = g_library_data + RECORD_DATA_OFFSET;
#if SHC_VC4
            // R10's original forms the module's number in EAX and copies it
            // to the register that scales it by the record's size. VC4.1
            // builds that through index. From R26's one expression, it forms
            // the number in that register and copies it to EAX.
            index = base + read_be16(&p);
            module = &g_module_table[index];
#else
            module = &g_module_table[base + read_be16(&p)];
#endif
            if (module->state) {
                if (skip_section_records()) {
                    report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
                    fatal_exit();
                }
            } else {
                n = read_be16(&p);
                index = module->first_section;
                section = &g_input_sections[index];
                for (; n > 0; --n) {
                    index = section->next;
                    section = &g_input_sections[index];
                }
                map = g_section_map;
                output = map[section->output];
                if (rof) {
                    dest = &g_output_sections[output];
                    if (!dest->program) {
                        new_program(dest);
                    }
                }
                error = rof ? read_rof_section(index, output)
                            : read_elf_section(index, output);
                if (error == LNK_ILLEGAL_FILE_FORMAT) {
                    report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
                    fatal_exit();
                }
            }
        }
#if SHC_VC4
        // R10's original widens the record's type byte into EAX before it
        // masks it. VC4.1 builds that from the signed char. From the plain
        // byte, it masks the byte in CL and then widens it.
        switch ((signed char)g_library_data[0] & RECORD_TYPE) {
#else
        switch (g_library_data[0] & RECORD_TYPE) {
#endif
        case DEBUG_MODULE_RECORD:
            input->position = stock_ftell(g_record_file) - g_library_data[1];
            break;
        case END_RECORD:
            input->position = -1;
            break;
        default:
            report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
            fatal_exit();
        }
        if (!shared && stock_fclose(g_record_file)) {
            report_error(LNK_CANNOT_CLOSE, path, 0, 0);
            fatal_exit();
        }
        base += input->module_count;
#if !SHC_VC4
        ++input;
        --count;
#endif
    }
}

void SHC_CDECL read_elf_programs(void)
{
    read_programs(0);
}

#if !defined(_MSC_VER)
int SHC_CDECL flush_elf_chunks(lnk_rof_piece *piece, int output)
#else
void SHC_CDECL flush_elf_chunks(lnk_rof_piece *piece, int output)
#endif
{
    unsigned int address, repeat, size, total, i;
    unsigned char present, repeated;
    const char *p, *src;
    unsigned int j;
    const unsigned char *data;
    lnk_data_block *block;
    lnk_chunk_list *range;

#if !defined(_MSC_VER)
    // append_chunks reads block only after repeat_chunk has set it, for a
    // size past LNK_CHUNK_CAPACITY. The native compiler can't see that, and
    // would warn of an unset value.
    block = 0;
#endif
    while (g_piece_count > 0) {
#if !defined(_MSC_VER)
        if (g_field_width != 2 && g_field_width != 4) {
            goto invalid;
        }
#endif
#if SHC_VC4
        // VC4.1 builds R10's code only through src, which it forms with LEA
        // EAX,[ECX+2] before reading the flags. The indexed reads make it
        // read [ECX+2] directly. VC5.0 builds R26's code only from the
        // indexed reads. src makes it load two stack slots in the other
        // order.
        src = (const char *)piece->record + RECORD_DATA_OFFSET;
        repeated = *src & DATA_REPEATED;
        present = *src & DATA_ADDRESSED;
#else
        repeated = piece->record[RECORD_DATA_OFFSET] & DATA_REPEATED;
        present = piece->record[RECORD_DATA_OFFSET] & DATA_ADDRESSED;
#endif
        if (!g_banked_address) {
            address = piece->address;
        } else {
            address = piece->address & (g_rof_bits[g_field_width * 8] - 1);
        }
        // A record that holds its address has it before the count or
        // length. The piece's address above stands in for it.
        if (present) {
            data = piece->record + DATA_BYTES_OFFSET + g_field_width;
            p = (const char *)piece->record + DATA_FIELDS_OFFSET +
                g_field_width;
        } else {
            data = piece->record + DATA_BYTES_OFFSET;
            p = (const char *)piece->record + DATA_FIELDS_OFFSET;
        }
        if (repeated) {
            if (g_field_width == 2) {
                repeat = (*p++ & 255) << 8;
                repeat |= *p++ & 255;
                size = *p++ & 255;
            } else if (g_field_width == 4) {
                repeat = (unsigned int)(*p++ & 255) << 24;
                repeat |= (*p++ & 255) << 16;
                repeat |= (*p++ & 255) << 8;
                repeat |= *p++ & 255;
                size = *p++ & 255;
            }
#if !defined(_MSC_VER)
            // An empty repeat adds no bytes. A size that overflows would
            // pass the buffer test below with a wrapped total.
            if (!size || !repeat) {
                size = 0;
                goto next;
            }
            if (repeat > 0xffffffffU / size) {
                goto invalid;
            }
#endif
            total = size * repeat;
            if (total <= LNK_CHUNK_CAPACITY) {
                for (i = 0; i < repeat; ++i) {
                    src = p;
                    for (j = 0; j < size; ++j) {
                        g_elf_repeat_buffer[i * size + j] = *src++;
                    }
                }
                size = total;
                data = g_elf_repeat_buffer;
            } else {
                block = repeat_chunk((const unsigned char *)p, repeat, size);
                size = total;
            }
        } else {
            size = *p & 255;
#if !defined(_MSC_VER)
            if (!size) {
                goto next;
            }
#endif
        }
        range = get_chunk_range(output, address, size);
        if (size > LNK_CHUNK_CAPACITY) {
            append_chunks(block, range, size);
        } else {
            block = reserve_chunk(range, size);
            fill_chunk(data, block, range, size);
        }
#if !defined(_MSC_VER)
    next:
#endif
        --g_piece_count;
        ++piece;
        g_chunk_bytes += size;
    }
#if !defined(_MSC_VER)
    return 0;

invalid:
    g_piece_count = 0;
    return LNK_ILLEGAL_FILE_FORMAT;
#endif
}

void SHC_CDECL new_program(lnk_output_section *section)
{
    lnk_program_block *tail = g_program_tail;
    lnk_program_block *block;

    // Both originals compute both tests with SBB and OR them, with no branch
    // between. VC4.1 and VC5.0 build that only from |. From || they branch
    // after each test.
    if ((tail == 0) | (g_program_index == LNK_BLOCK_ENTRIES)) {
        block = (lnk_program_block *)alloc_block(LNK_PROGRAM_BLOCK);
        g_program_index = 0;
        if (tail) {
            tail->next = block;
        } else {
            g_program_blocks = block;
        }
        tail = block;
        g_program_tail = block;
    }
    // Each store spells the lookup out. VC4.1 computes it once for both, as
    // R10's original does. Both originals sign-extend the index's low byte,
    // with MOVSX, for each table of blocks. VC4.1 and VC5.0 do so only from
    // the casts here and below.
    g_current_program = &tail->entries[(signed char)g_program_index];
    section->program = &tail->entries[(signed char)g_program_index];
    ++g_program_index;
    ++g_program_count;
}

lnk_chunk_list *SHC_CDECL get_chunk_range(int section, unsigned int address,
                                          unsigned int length)
{
    lnk_chunk_block *tail;
    unsigned int index;
    unsigned int end;
    lnk_chunk_block *block;
    lnk_chunk_list *entry, *current, *run, *saved, *next;
    lnk_program *program;
    lnk_chunk_list *prev;
#if SHC_VC5
    // Each compiler builds its release's get_chunk_range only from that
    // release's arms. R26's arms give VC4.1 a frame of 8 bytes, not 12, and
    // other registers throughout. R10's give VC5.0 17 more bytes, and hold
    // program in EDI, where R26 has EBX.
    lnk_chunk_list *prior;
    int done;
#endif

    (void)length;
    program = g_output_sections[section].program;
    current = g_current_chunk;
    tail = g_chunk_tail;
    index = g_chunk_index;
    if (!tail) {
#if SHC_VC5
        g_chunk_blocks = alloc_block(LNK_CHUNK_BLOCK);
        tail = g_chunk_blocks;
        current = &g_chunk_blocks->entries[0];
        current->address = address;
        program->ranges = current;
        ++g_chunk_count;
        index = 1;
        run = current;
    } else if (!(saved = program->ranges)) {
#else
        g_chunk_blocks = block = alloc_block(LNK_CHUNK_BLOCK);
        index = 1;
        tail = block;
        g_chunk_blocks->entries[0].address = address;
#if SHC_VC4
        // R10's original stores current, in memory, before program->ranges.
        // VC4.1 does so only through the volatile store. A plain store makes
        // it hold program in EBX, where R10 reloads it into EDX.
        program->ranges = (*(lnk_chunk_list *volatile *)&current) =
            &block->entries[0];
#else
        program->ranges = current = &block->entries[0];
#endif
        ++g_chunk_count;
        run = current;
    } else if (!(run = program->ranges)) {
#endif
        // entry, current and run all name the new run. VC5.0 builds R26's code
        // only with all three names. With one name here, it holds program in
        // EBP, where R26 has EBX.
        //
        // Both originals load current->next again just after they store it.
        // VC4.1 and VC5.0 emit that load only from current = current->next.
        if (index < LNK_BLOCK_ENTRIES) {
            entry = current->next = &tail->entries[(signed char)index];
            current = current->next;
            current->address = address;
            run = entry;
            program->ranges = run;
            ++index;
            ++g_chunk_count;
        } else {
            tail->next = block = alloc_block(LNK_CHUNK_BLOCK);
            tail = block;
            index = 1;
            entry = current->next = &block->entries[0];
            current = current->next;
            current->address = address;
            program->ranges = entry;
            run = current;
            ++g_chunk_count;
        }
    } else {
#if SHC_VC5
        // R26's original loads ranges again for prev, and the head's address
        // again for the test below. VC5.0 reloads the address only through
        // the volatile read. A plain read makes it compare the copy it keeps
        // at [ESP+0x18].
        prev = program->ranges;
        end = saved->length + saved->address;
        next = prev->next_range;
        if (end == address) {
            run = saved;
            goto finished;
        }
        if (((volatile lnk_chunk_list *)saved)->address > address) {
#else
        // saved keeps the head's successor, where the rescan below starts.
        prev = run;
        saved = prev->next_range;
        next = saved;
        end = run->length + run->address;
        if (address == end) {
            goto finished;
        }
        if (address < run->address) {
#endif
            if (index == LNK_BLOCK_ENTRIES) {
                tail->next = block = alloc_block(LNK_CHUNK_BLOCK);
                index = 0;
                tail = block;
            }
            program->ranges = run = &tail->entries[(signed char)index];
            run->address = address;
            program->ranges->next_range = prev;
            ++index;
            ++g_chunk_count;
            ++program->range_count;
        } else {
            // VC4.1 and VC5.0 build the originals' walk only from this loop.
            // It continues after a step, and breaks once a run is found or
            // made. From a loop that only steps, the function is 27 bytes
            // longer in R10 and 24 in R26.
            while (1) {
                if (!next) {
                    if (index < LNK_BLOCK_ENTRIES) {
                        entry = &tail->entries[(signed char)index];
                        prev->next_range = entry;
                        entry->address = address;
#if SHC_VC5
                        ++index;
                        run = entry;
#else
                        run = entry;
                        ++g_chunk_count;
                        ++index;
#endif
                    } else {
                        tail->next = block = alloc_block(LNK_CHUNK_BLOCK);
                        tail = block;
                        index = 1;
                        run = prev->next_range = &block->entries[0];
                        run->address = address;
#if !SHC_VC5
                        ++g_chunk_count;
#endif
                    }
#if SHC_VC5
                    // R26's original counts the run after either branch, by a
                    // load, INC and store of g_chunk_count. VC5.0 makes the
                    // same three from ++g_chunk_count. Only the volatile read
                    // keeps program in EBX: a plain increment swaps EBX and
                    // EDI through the function.
                    g_chunk_count =
                        *(volatile unsigned int *)&g_chunk_count + 1;
#endif
                    ++program->range_count;
                } else if (next->address + next->length == address) {
                    run = next;
                } else if (next->address > address) {
                    // address lies before next. Find again, from the head,
                    // the first run past address, and put the new run
                    // before it.
#if SHC_VC5
                    // Without the volatile read, VC5.0 gives this function one
                    // stack slot where R26's original has three, and other
                    // registers.
                    prior = ((volatile lnk_program *)program)->ranges;
                    next = prior->next_range;
                    while (1) {
                        if (next->address > address) {
                            if (index == LNK_BLOCK_ENTRIES) {
                                tail->next = block =
                                    alloc_block(LNK_CHUNK_BLOCK);
                                index = 0;
                                tail = block;
                            }
                            prior->next_range = run =
                                &tail->entries[(signed char)index++];
                            run->address = address;
                            prior->next_range->next_range = next;
                            ++g_chunk_count;
                            ++program->range_count;
                            done = 1;
                        } else {
                            prior = next;
                            next = prior->next_range;
                            done = 0;
                        }
                        if (done) {
                            break;
                        }
                    }
#else
                    prev = run;
                    for (;;) {
                        if (saved->address > address) {
                            break;
                        }
                        prev = saved;
                        saved = prev->next_range;
                    }
                    if (index == LNK_BLOCK_ENTRIES) {
                        tail->next = block = alloc_block(LNK_CHUNK_BLOCK);
                        index = 0;
                        tail = block;
                    }
                    prev->next_range = run = &tail->entries[(signed char)index];
                    run->address = address;
                    prev->next_range->next_range = saved;
                    ++index;
                    ++g_chunk_count;
                    ++program->range_count;
#endif
                } else {
                    prev = next;
                    next = prev->next_range;
                    continue;
                }
                break;
            }
        }
    }
finished:
    g_chunk_tail = tail;
    g_current_chunk = current;
    g_chunk_index = index;
    return run;
}

lnk_data_block *SHC_CDECL reserve_chunk(lnk_chunk_list *list,
                                        unsigned int length)
{
    lnk_data_block *tail, *block;

    if (!list->first) {
        block = (lnk_data_block *)alloc_block(LNK_DATA_BLOCK);
        list->first = block;
        list->last = block;
        return block;
    }
    tail = list->last;
    if (length <= LNK_CHUNK_CAPACITY - tail->length) {
        return tail;
    }
    block = (lnk_data_block *)alloc_block(LNK_DATA_BLOCK);
    tail->next = block;
    list->last = block;
    return block;
}

void SHC_CDECL fill_chunk(const unsigned char *src, lnk_data_block *block,
                          lnk_chunk_list *list, unsigned int length)
{
    // VC4.1 and VC5.0 build the originals only through p. With src itself,
    // VC4.1 loads length before src, and VC5.0 swaps ESI and EDI.
    const unsigned char *p = src;
    unsigned int i;

    for (i = 0; i < length; ++i) {
        block->data[block->length + i] = *p++;
    }
    list->length += length;
    block->length += length;
}

lnk_data_block *SHC_CDECL repeat_chunk(const unsigned char *src,
                                       unsigned int count, unsigned int size)
{
    lnk_data_block *first, *p, *block;
    unsigned int i, j, pos, extra;
    const unsigned char *data;

#if !defined(_MSC_VER)
    if (!size || !count || count > 0xffffffffU / size) {
        return 0;
    }
#endif
#if SHC_VC4
    // VC4.1 builds R10's code only from this arm. size * count makes it
    // multiply as IMUL EBP,ESI, where R10 has IMUL EBP,EDI. first = p makes
    // it store first ahead of the argument loads. VC5.0 builds R26's code
    // only from its own arm. This one makes it keep first in ESI, where R26
    // reloads it from the stack.
    p = first = (lnk_data_block *)alloc_block(LNK_DATA_BLOCK);
    extra = (count * size - 1) / LNK_CHUNK_CAPACITY;
#else
    first = p = (lnk_data_block *)alloc_block(LNK_DATA_BLOCK);
    extra = (size * count - 1) / LNK_CHUNK_CAPACITY;
#endif
    for (i = 0; i < extra; ++i) {
        block = (lnk_data_block *)alloc_block(LNK_DATA_BLOCK);
        p->next = block;
        p = block;
    }
    p = first;
    pos = 0;
    for (i = 0; i < count; ++i) {
        data = src;
        for (j = 0; j < size; ++j) {
            if (pos < LNK_CHUNK_CAPACITY) {
                p->data[pos] = *data++;
                ++pos;
            }
            if (pos == LNK_CHUNK_CAPACITY) {
                p->length = pos;
                p = p->next;
                pos = 0;
            }
        }
    }
    if (pos) {
        p->length = pos;
    }
    return first;
}

void SHC_CDECL append_chunks(lnk_data_block *block, lnk_chunk_list *list,
                             unsigned int size)
{
    lnk_data_block *p = block;

    // Both originals walk the chain in each branch. With one walk after the
    // branches, VC4.1 and VC5.0 build one. The function is then 21 bytes
    // shorter in R10 and 16 in R26.
    if (!list->first) {
        list->first = p;
        while (p->next) {
            p = p->next;
        }
        list->last = p;
    } else {
        list->last->next = p;
        while (p->next) {
            p = p->next;
        }
        list->last = p;
    }
    list->length += size;
}

void *SHC_CDECL alloc_block(int kind)
{
    void *result;
    int i;
    lnk_phdr_block *headers;
    lnk_program_block *programs;
    lnk_chunk_block *chunks;
    lnk_data_block *data;
    lnk_range_block *ranges;
    lnk_shdr_block *sections;

    switch (kind) {
    case LNK_PHDR_BLOCK:
        headers = (lnk_phdr_block *)stock_malloc(sizeof(*headers));
        if (!headers) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        headers->next = 0;
        for (i = 0; i < LNK_BLOCK_ENTRIES; ++i) {
            headers->entries[i].type = 0;
            headers->entries[i].offset = 0;
            headers->entries[i].virtual_address = 0;
            headers->entries[i].physical_address = 0;
            headers->entries[i].file_size = 0;
            headers->entries[i].memory_size = 0;
            headers->entries[i].flags = 0;
            headers->entries[i].alignment = 0;
            headers->entries[i].next = 0;
            headers->entries[i].continuation = 0;
            headers->entries[i].chunks = 0;
            headers->entries[i].unused = 0;
        }
        result = headers;
        break;
    case LNK_PROGRAM_BLOCK:
        programs = (lnk_program_block *)stock_malloc(sizeof(*programs));
        if (!programs) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        programs->next = 0;
        for (i = 0; i < LNK_BLOCK_ENTRIES; ++i) {
            programs->entries[i].first = 0;
            programs->entries[i].ranges = 0;
            programs->entries[i].unused = 0;
            programs->entries[i].range_count = 0;
            programs->entries[i].name_offset = 0;
            programs->entries[i].size = 0;
            programs->entries[i].initialized = 0;
            programs->entries[i].padding = 0;
            programs->entries[i].offset = 0;
        }
        result = programs;
        break;
    case LNK_CHUNK_BLOCK:
        chunks = (lnk_chunk_block *)stock_malloc(sizeof(*chunks));
        if (!chunks) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        chunks->next = 0;
        for (i = 0; i < LNK_BLOCK_ENTRIES; ++i) {
            chunks->entries[i].first = 0;
            chunks->entries[i].last = 0;
            chunks->entries[i].length = 0;
            chunks->entries[i].next = 0;
            chunks->entries[i].next_range = 0;
            chunks->entries[i].address = 0;
        }
        result = chunks;
        break;
    case LNK_DATA_BLOCK:
        data = (lnk_data_block *)stock_malloc(sizeof(*data));
        if (!data) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        data->next = 0;
        data->length = 0;
        result = data;
        for (i = 0; i < LNK_CHUNK_CAPACITY; ++i) {
            data->data[i] = 0;
        }
        break;
    case LNK_RANGE_BLOCK:
        ranges = (lnk_range_block *)stock_malloc(sizeof(*ranges));
        if (!ranges) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        ranges->next = 0;
        for (i = 0; i < LNK_RANGE_ENTRIES; ++i) {
            ranges->entries[i].offset = 0;
            ranges->entries[i].output_offset = 0;
            ranges->entries[i].size = 0;
            ranges->entries[i].output_size = 0;
        }
        result = ranges;
        break;
    case LNK_SHDR_BLOCK:
        sections = (lnk_shdr_block *)stock_malloc(sizeof(*sections));
        if (!sections) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        sections->next = 0;
        for (i = 0; i < LNK_BLOCK_ENTRIES; ++i) {
            sections->entries[i].header.name = 0;
            sections->entries[i].header.type = 0;
            sections->entries[i].header.flags = 0;
            sections->entries[i].header.address = 0;
            sections->entries[i].header.offset = 0;
            sections->entries[i].header.size = 0;
            sections->entries[i].header.link = 0;
            sections->entries[i].header.info = 0;
            sections->entries[i].header.alignment = 0;
            sections->entries[i].header.entry_size = 0;
            sections->entries[i].next = 0;
            sections->entries[i].unused[0] = 0;
            sections->entries[i].unused[1] = 0;
        }
        result = sections;
        break;
#if !defined(_MSC_VER)
    // Every caller passes one of the six kinds. The originals have no
    // default, so another kind would return result unset.
    default:
        return 0;
#endif
    }
    return result;
}

void SHC_CDECL new_program_header(lnk_phdr **dest, int section, int kind)
{
    lnk_output_section *output = &g_output_sections[section];
    lnk_phdr_block *tail = g_phdr_tail;
    lnk_phdr *last = g_current_phdr;
    lnk_phdr_block *block;

    // As in new_program, | gives both originals' test without a branch.
    if ((tail == 0) | (g_phdr_index == LNK_BLOCK_ENTRIES)) {
        block = (lnk_phdr_block *)alloc_block(LNK_PHDR_BLOCK);
        g_phdr_index = 0;
        if (g_phdr_tail) {
            g_phdr_tail->next = block;
        } else {
            g_phdr_blocks = block;
            last = &block->entries[0];
        }
        g_phdr_tail = block;
    }
    tail = g_phdr_tail;
    // Both originals compute the new header's address for each store. VC4.1 and
    // VC5.0 do so only from a lookup at each store. With one lookup into a
    // local, the function is 54 bytes shorter in R10 and 45 in R26.
    if (kind == LNK_PHDR_FIRST) {
        output->program->first = &tail->entries[(signed char)g_phdr_index];
        if (g_phdr_count > 0) {
            last->next = &tail->entries[(signed char)g_phdr_index];
        }
    } else if (kind == LNK_PHDR_CONTINUED) {
        last->continuation = &tail->entries[(signed char)g_phdr_index];
    }
    last = &tail->entries[(signed char)g_phdr_index];
    g_current_phdr = last;
    *dest = last;
    ++g_phdr_index;
    ++g_phdr_count;
}

void SHC_CDECL build_segment(int index)
{
    lnk_output_section *section = &g_output_sections[index];
    lnk_program *program = section->program;
    lnk_chunk_list *range = program->ranges, *next;
    unsigned int flags = 0;
    unsigned int count = program->range_count;
    int leading = 0;
    lnk_phdr *header;

    new_program_header(&header, index, LNK_PHDR_FIRST);
    header->type = PT_LOAD;
    header->physical_address = 0;
    if (!range) {
        header->virtual_address = section->address;
        header->file_size = 0;
        header->memory_size = section->size;
        header->chunks = 0;
    } else if (range->address != section->address) {
        header->virtual_address = section->address;
        header->file_size = 0;
        header->memory_size = range->address - section->address;
        header->chunks = 0;
        leading = 1;
    } else {
        header->virtual_address = range->address;
        header->file_size = range->length;
        header->memory_size = range->length;
        header->chunks = range;
    }
    if (section->permissions & PERMISSION_READ) {
        flags |= PF_R;
    }
    if (section->permissions & PERMISSION_WRITE) {
        flags |= PF_W;
    }
    if (section->permissions & PERMISSION_EXECUTE) {
        flags |= PF_X;
    }
    header->flags = flags;
    header->alignment = section->alignment;
    if (range && !count && section->size != range->length &&
        range->address != section->address) {
        new_program_header(&header, index, LNK_PHDR_CONTINUED);
        header->type = PT_LOAD;
        header->physical_address = 0;
        header->virtual_address = range->address;
        header->file_size = range->length;
        header->memory_size = range->length;
        header->chunks = range;
        header->flags = flags;
        header->alignment = section->alignment;
    }
    while (count > 0) {
        if (!leading) {
            next = range->next_range;
            if ((int)(next->address - range->length - range->address) > 0) {
                new_program_header(&header, index, LNK_PHDR_CONTINUED);
                header->type = PT_LOAD;
                header->physical_address = 0;
                header->virtual_address = range->address + range->length;
                header->file_size = 0;
                header->memory_size =
                    next->address - range->length - range->address;
                header->flags = flags;
                header->alignment = section->alignment;
                header->chunks = 0;
            }
            --count;
        } else {
            next = range;
            leading = 0;
        }
        new_program_header(&header, index, LNK_PHDR_CONTINUED);
        header->type = PT_LOAD;
        header->physical_address = 0;
        header->virtual_address = next->address;
        header->file_size = next->length;
        header->memory_size = next->length;
        header->flags = flags;
        header->alignment = section->alignment;
        header->chunks = next;
        range = next;
    }
    if (range &&
        range->address + range->length != section->size + section->address) {
        new_program_header(&header, index, LNK_PHDR_CONTINUED);
        header->type = PT_LOAD;
        header->physical_address = 0;
        header->virtual_address = range->address + range->length;
        header->file_size = 0;
        header->memory_size =
            section->size - range->length - range->address + section->address;
        header->flags = flags;
        header->alignment = section->alignment;
        header->chunks = 0;
    }
}

void SHC_CDECL make_elf_header(void)
{
    INIT_ELF_HEADER();
    g_output_header.section_offset = 0;
    g_output_header.flags = 0;
    g_output_header.header_size = ELF_HEADER_SIZE;
    g_output_header.program_size = PROGRAM_HEADER_SIZE;
    g_output_header.programs = (unsigned short)g_output_section_count;
    g_output_header.section_size = 0;
    g_output_header.sections = 0;
    g_output_header.names = 0;
}

void SHC_CDECL free_chunk_ranges(void)
{
    lnk_chunk_block *p, *next;
    lnk_data_block *block, *after;
    int i;
    unsigned int count = g_chunk_count;

    for (p = g_chunk_blocks; p; p = next) {
        for (i = 0; i < LNK_BLOCK_ENTRIES; ++i) {
            for (block = p->entries[i].first; block; block = after) {
                after = block->next;
                stock_free(block);
            }
            if (!--count) {
                break;
            }
        }
        next = p->next;
        stock_free(p);
    }
}

void SHC_CDECL read_rof_programs(void)
{
    read_programs(1);
}

#if !defined(_MSC_VER)
int SHC_CDECL flush_rof_output_chunks(lnk_rof_piece *piece, int output)
#else
void SHC_CDECL flush_rof_output_chunks(lnk_rof_piece *piece, int output)
#endif
{
    char *p;
    lnk_rof_piece *r;
    unsigned int unit;
    unsigned char full, present, repeat;
    unsigned int times, address, size;
    lnk_chunk_list *range;
    lnk_data_block *block;

    if (g_piece_count > 0) {
#if !defined(_MSC_VER)
        if (g_field_width != 2 && g_field_width != 4) {
            goto invalid;
        }
        r = piece;
#elif SHC_RELEASE == 5010
        // R10 leaves times unset, as its original does.
        r = piece;
#else
        // R26's original loads piece twice, once for r and once to start
        // times. The volatile read keeps the two loads apart.
        r = *(lnk_rof_piece *volatile *)&piece;
        times = (unsigned int)piece;
#endif
        do {
            full = r->record[1];
            p = (char *)r->record + RECORD_DATA_OFFSET;
            repeat = *p & DATA_REPEATED;
            present = *p++ & DATA_ADDRESSED;
            if (!g_banked_address) {
                address = r->address;
            } else {
                address = r->address & (g_rof_bits[g_field_width * 8] - 1);
            }
            // The originals store the address at DATA_FIELDS_OFFSET. If the
            // record has no slot there, the store overwrites the length or
            // repeat count read below.
#if defined(_MSC_VER)
            store_rof_bytes((unsigned char *)p, address, g_field_width);
#endif
            if (present) {
                p = (char *)r->record + DATA_FIELDS_OFFSET + g_field_width;
            } else {
                p = (char *)r->record + DATA_FIELDS_OFFSET;
            }
            if (repeat) {
                if (g_field_width == 2) {
                    times = (*p++ & 255) << 8;
                    times |= *p & 255;
                    unit = *++p & 255;
                } else {
                    // The originals OR the count into what times held. Before
                    // the first count, that is piece in R26 and unset in R10.
                    // Before a later count, it is the count before.
#if !defined(_MSC_VER)
                    times = 0;
#endif
                    times |= (unsigned int)*p++ << 24;
                    times |= (*p++ & 255) << 16;
                    times |= (*p++ & 255) << 8;
                    times |= *p & 255;
                    unit = *++p & 255;
                }
#if !defined(_MSC_VER)
                if (unit && times > 0xffffffffU / unit) {
                    goto invalid;
                }
#endif
                size = unit * times;
            } else {
                size = *p & 255;
            }
#if !defined(_MSC_VER)
            if (!size) {
                goto next;
            }
            // Only a record that holds its address has a slot for it.
            if (present) {
                store_rof_bytes((unsigned char *)r->record + DATA_FIELDS_OFFSET,
                                address, g_field_width);
            }
#endif
            range = get_chunk_range(output, address, size);
            block = reserve_chunk(range, full);
            fill_record_chunk(r, block, range);
#if !defined(_MSC_VER)
        next:
#endif
            --g_piece_count;
            ++r;
        } while (g_piece_count > 0);
    }
#if !defined(_MSC_VER)
    return 0;

invalid:
    g_piece_count = 0;
    return LNK_ILLEGAL_FILE_FORMAT;
#endif
}

// The lengths of ".line", ".debug" and ".shstrtab", the section names that
// build_debug_elf appends.
#define LINE_NAME_LENGTH 5
#define DEBUG_NAME_LENGTH 6
#define NAMES_NAME_LENGTH 9

void SHC_CDECL build_debug_elf(void)
{
    int count = g_output_section_count;
    int i, j, n, debug = 0;
    unsigned int size, offset;
    lnk_data_block *names;
    lnk_shdr_block *headers;
    lnk_output_section *section;
    const char *name;

    // n here, j and offset below, and name's second value each repeat another
    // local or global. VC5.0 builds R26's build_debug_elf only with all four.
    // Without any one, over 400 of its 525 bytes differ.
    n = count;
    if (count > SECTION_LIMIT) {
        report_error(LNK_TOO_MANY_SECTIONS, 0, 0, 0);
        fatal_exit();
    }
    reset_output_tables();
    for (i = 0; i < n; ++i) {
        new_program(&g_output_sections[i]);
    }
    read_elf_programs();
    // As in build_elf, both originals count a copy of count down with DEC
    // and JNE, here and in the last loop below. VC4.1 and VC5.0 build that
    // only from the countdown. From i < count, each compares i with the
    // count at the loop's foot.
    for (i = 0, n = count; n > 0; ++i, --n) {
        build_segment(i);
    }
    layout_programs();
    size = program_file_bytes();

    // The section names start with the empty name, one NUL byte.
    names = alloc_block(LNK_DATA_BLOCK);
    g_name_blocks = names;
    g_name_base = names;
    g_name_tail = names;
    g_name_pos = 1;
    g_name_bytes = 1;
    names->length = 1;
    if (g_debug == LNK_OPTION_ON) {
        debug = prepare_debug_data();
        if (debug == 1) {
            // The names list .line before .debug, though the section
            // headers put .debug first.
            g_line_name_offset = g_name_bytes;
            append_section_name(g_line_label, LINE_NAME_LENGTH);
            g_debug_name_offset = g_name_bytes;
            append_section_name(g_debug_label, DEBUG_NAME_LENGTH);
        } else {
            report_error(LNK_NO_DEBUG_INFORMATION, 0, 0, 0);
        }
    }
    // VC4.1 builds R10's register choices only from this countdown. With
    // j < count, it swaps ESI and EDI throughout the function.
    for (j = 0, n = count; n > 0; ++j, --n) {
        section = &g_output_sections[j];
        name = g_string_table + section->name;
        section->program->name_offset = g_name_bytes;
        append_section_name(name + 1, *name & 255);
    }
    offset = g_name_bytes;
    name = g_names_label;
    g_names_offset = offset;
    append_section_name(name, NAMES_NAME_LENGTH);

    // Section header 0 is the null header.
    headers = alloc_block(LNK_SHDR_BLOCK);
    g_shdr_blocks = headers;
    g_shdr_tail = headers;
    g_current_shdr = &headers->entries[0];
    g_shdr_index = 1;
    g_shdr_count = 1;
    // As in the build_segment loop above, VC4.1 and VC5.0 build DEC and JNE
    // only from the countdown.
    for (i = 0; count > 0; ++i, --count) {
        build_section_header(i, SHDR_SECTION, 0);
    }
    if (debug == 1) {
        build_section_header(-1, SHDR_DEBUG, size);
        build_section_header(-1, SHDR_LINE, size);
    }
    build_section_header(-1, SHDR_NAMES, size);
    make_debug_header(size);
    output_debug_elf();
    free_programs();
    free_program_headers();
    free_chunk_ranges();
    free_section_headers();
    free_section_names();
}

void SHC_CDECL new_section_header(lnk_shdr_entry **entry)
{
    lnk_shdr_entry *previous = g_current_shdr;
    lnk_shdr_block *block;
    lnk_shdr_entry *current;

    if (g_shdr_index == LNK_BLOCK_ENTRIES) {
        lnk_shdr_block *tail = alloc_block(LNK_SHDR_BLOCK);

        g_shdr_index = 0;
        g_shdr_tail->next = tail;
        g_shdr_tail = tail;
    }
    // As in new_program_header, both originals compute the address for each
    // store. Here both read g_shdr_tail once. With one lookup of the address,
    // the function is 22 bytes shorter in R10 and 2 in R26.
    block = g_shdr_tail;
    previous->next = &block->entries[(signed char)g_shdr_index];
    current = &block->entries[(signed char)g_shdr_index];
    g_current_shdr = current;
    *entry = current;
    ++g_shdr_index;
    ++g_shdr_count;
}

void SHC_CDECL make_debug_header(unsigned int data_size)
{
    INIT_ELF_HEADER();
    g_output_header.section_offset =
        ELF_HEADER_SIZE + PROGRAM_HEADER_SIZE * g_output_section_count +
        data_size + g_program_padding + g_line_spool.total +
        g_debug_spool.total;
    g_output_header.flags = 0;
    g_output_header.header_size = ELF_HEADER_SIZE;
    g_output_header.program_size = PROGRAM_HEADER_SIZE;
    g_output_header.programs = (unsigned short)g_output_section_count;
    g_output_header.section_size = SECTION_HEADER_SIZE;
    g_output_header.sections = (unsigned short)g_shdr_count;
    g_output_header.names = (unsigned short)(g_shdr_count - 1);
}
