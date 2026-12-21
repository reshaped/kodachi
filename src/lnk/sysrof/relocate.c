// Each input section's data, read in pieces and relocated for an ELF or a
// SYSROF output. Under FORM=R a SYSROF output copies it with its relocations
// as read.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// VC5.0 reads a short defined in the same file as a masked dword. R26's
// read_elf_section, read_rof_section, output_rof_pieces, locate_rof_field,
// relocate_rof_pieces and build_rof_mask read these shorts so. VC5.0 builds
// those six only with the shorts defined here.
unsigned short g_piece_count = 0;
unsigned short g_reloc_bytes = 0;
unsigned short g_reloc_size = 0;

// The expression stack's slots. Slot 0 stays unused.
#define STACK_SLOTS 256

void SHC_CDECL output_rof_sections(unsigned char *header)
{
    int i, count, base, shared;
    lnk_input *input;
    lnk_module *module;
    const char *path;
    const unsigned char *p;
    int section, error, index;

#if !defined(_MSC_VER)
    // The first input opens its file, which sets path. The native compiler
    // can't see that, and would warn of an unset value.
    path = NULL;
#endif
    g_rof_output_header = header;
    shared = 0;
    count = g_input_count;
    base = 0;
    for (i = 0, input = g_input_table; i < count; ++i, ++input) {
        if (input->kind == INPUT_FILE ||
            (input->kind == INPUT_MODULE && !shared)) {
            // VC5.0 needs the sum written again for stock_fopen, as in
            // build.c's read_programs.
            path = g_string_table + input->name;
            g_record_file =
                stock_fopen(g_string_table + input->name, g_elf_read_mode);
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
            index = base + read_be16(&p);
            module = &g_module_table[index];
            if (module->state) {
                if (skip_section_records()) {
                    report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
                    fatal_exit();
                }
            } else {
                section = read_be16(&p);
                output_rof_selection(module->number, section);
                index = module->first_section;
                for (; section > 0; --section) {
                    index = g_input_sections[index].next;
                }
                error = output_rof_pieces(index);
                if (error == LNK_ILLEGAL_FILE_FORMAT) {
                    report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
                    fatal_exit();
                }
                if (error == PIECES_DATA ||
                    error == (PIECES_DATA | PIECES_RELOCATIONS)) {
                    g_rof_output_header[ROF_KIND_DATA] = ROF_KIND_HELD;
                }
                if (error == PIECES_RELOCATIONS ||
                    error == (PIECES_DATA | PIECES_RELOCATIONS)) {
                    g_rof_output_header[ROF_KIND_RELOCATIONS] = ROF_KIND_HELD;
                }
            }
        }
        // VC4.1 builds R10's switch only from a signed char: it loads the
        // byte into AL and masks EAX. From the plain byte, it masks CL and
        // copies it to AL.
        switch ((signed char)g_library_data[0] & RECORD_TYPE) {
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
    }
}

int SHC_CDECL output_rof_pieces(int index)
{
    int error;
    unsigned short i;
    short pending;
    unsigned char type;

    for (i = 0; i < PIECE_LIMIT; ++i) {
        g_rof_pieces[i].complete = 1;
    }
    g_rof_piece_flags = 0;
    pending = 0;
    g_input_section = &g_input_sections[index];
    g_input_module = &g_module_table[g_input_section->module];
    g_piece_address = g_input_section->address;
    if (g_form == LNK_FORM_RELOCATABLE) {
        error = copy_rof_pieces();
        if (error) {
            return error;
        }
    } else {
        error = read_record(g_library_data);
        if (!error) {
            type = g_library_data[0] & RECORD_TYPE;
            // error is 0 at each test of these loops, since each failure
            // returns. R10's original makes both tests, and VC4.1 makes only
            // those that are written. VC5.0 drops the outer one, as R26 does.
            // VC5.0 builds R26's inner loop only with the test there. Without
            // it, the function is 3 bytes longer.
            while ((type == DATA_RECORD || type == RELOCATION_RECORD) &&
                   !error) {
                if (type == DATA_RECORD) {
                    if (!pending) {
                        g_piece_count = 0;
                        error = read_pieces(g_rof_pieces, g_rof_piece_buffer);
                        if (error) {
                            return error;
                        }
                        pending = 1;
                        error = read_record(g_library_data);
                        if (!error) {
                            type = g_library_data[0] & RECORD_TYPE;
                            while (type == DATA_RECORD) {
                                g_rof_last_piece =
                                    &g_rof_pieces[g_piece_count - 1];
                                g_rof_piece_next = g_rof_last_piece->end;
                                ++g_rof_last_piece;
                                error = read_pieces(g_rof_last_piece,
                                                    g_rof_piece_next);
                                if (error) {
                                    return error;
                                }
                                error = read_record(g_library_data);
                                if (error) {
                                    return error;
                                }
                                type = g_library_data[0] & RECORD_TYPE;
                            }
                        } else {
                            return error;
                        }
                    } else {
                        flush_rof_pieces(g_rof_pieces);
                        pending = 0;
                        g_rof_piece_flags |= PIECES_DATA;
                    }
                } else {
                    while (!error && type == RELOCATION_RECORD) {
                        error = relocate_rof_pieces(g_rof_pieces, index);
                        if (error) {
                            return error;
                        }
                        error = read_record(g_library_data);
                        if (error) {
                            return error;
                        }
                        type = g_library_data[0] & RECORD_TYPE;
                    }
                    if (pending == 1) {
                        flush_rof_pieces(g_rof_pieces);
                        pending = 0;
                        g_rof_piece_flags |= PIECES_DATA;
                    }
                }
            }
            if (pending == 1) {
                flush_rof_pieces(g_rof_pieces);
                g_rof_piece_flags |= PIECES_DATA;
            }
        } else {
            return error;
        }
    }
    return g_rof_piece_flags;
}

int SHC_CDECL copy_rof_pieces(void)
{
    int error;
    short done = 0;
#if !SHC_VC4
    unsigned char type;
#endif

    g_rof_piece_flags = 0;
    error = read_record(g_library_data);
    if (error) {
        return error;
    }
    if ((g_library_data[0] & RECORD_TYPE) == RELOCATION_RECORD) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    // error is 0 at this test and the one after the switch, since each failure
    // returns. Both originals test error in both places.
    while (!error && !done) {
#if SHC_VC4
        // VC4.1 builds R10's type test only from the switch on a signed
        // char, which loads the byte into DL. With type, it masks the byte
        // in BL and saves EBX. VC5.0 builds R26's test only through type, as
        // a byte compare in CL. The signed char makes it load a dword into
        // ECX.
        switch ((signed char)g_library_data[0] & RECORD_TYPE) {
#else
        type = g_library_data[0] & RECORD_TYPE;
        switch (type) {
#endif
        case DATA_RECORD:
            g_rof_piece_flags |= PIECES_DATA;
            break;
        case RELOCATION_RECORD:
            g_rof_piece_flags |= PIECES_RELOCATIONS;
            break;
        default:
            done = 1;
        }
        if (!error && !done) {
            write_record(g_library_data, 1);
            error = read_record(g_library_data);
            if (error) {
                return error;
            }
        }
    }
    return g_rof_piece_flags;
}

#if !defined(_MSC_VER)
// Return 1 if one of the PIECE_LIMIT slots is free and record is a data
// record that decode_piece can read within its length. Return 0 otherwise.
// The record's address, repeat count, length byte, data and checksum must fit
// within that length.
static int valid_piece(const unsigned char *record)
{
    int offset = DATA_FIELDS_OFFSET;

    if (g_piece_count >= PIECE_LIMIT ||
        (record[0] & RECORD_TYPE) != DATA_RECORD || record[1] < 5) {
        return 0;
    }
    if (g_field_width != 2 && g_field_width != 4) {
        return 0;
    }
    if (record[RECORD_DATA_OFFSET] & DATA_ADDRESSED) {
        offset += g_field_width;
    }
    if (record[RECORD_DATA_OFFSET] & DATA_REPEATED) {
        offset += g_field_width;
    }
    return offset + 2 <= record[1] && offset + 2 + record[offset] <= record[1];
}
#endif
int SHC_CDECL read_pieces(lnk_rof_piece *piece, unsigned char *dest)
{
    unsigned char last;
    // R26 reads the length with MOV and AND 0xFF. VC5.0 does so only through a
    // char pointer. Reading through g_library_data directly makes the function
    // 3 bytes shorter.
    const char *record = (const char *)g_library_data;
    unsigned char *base = dest;
    int rc;

#if !defined(_MSC_VER)
    if (!valid_piece(g_library_data)) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
#endif
    last = record[0] & RECORD_LAST;
    copy_block(record, dest, record[1] & 0xffU);
    ++g_piece_count;
    decode_piece(piece, dest, g_input_section);
    rc = 0;
    while (!rc && !last) {
        dest = piece->end;
        rc = read_record(dest);
        if (!rc) {
#if !defined(_MSC_VER)
            if (!valid_piece(dest)) {
                return LNK_ILLEGAL_FILE_FORMAT;
            }
#endif
            ++piece;
            ++g_piece_count;
            decode_piece(piece, dest, g_input_section);
            if (piece->end - base > MAX_GROUP_BYTES) {
                report_error(LNK_PROGRAM_ERROR, g_piece_error, 0, 0);
                fatal_exit();
            }
            last = dest[0] & RECORD_LAST;
        }
    }
    return rc;
}

unsigned int SHC_CDECL piece_address(const unsigned char *record,
                                     const lnk_input_section *section)
{
#if SHC_VC4
    // R10's original keeps the cursor just before the address in its frame,
    // and returns from each store. The struct and the returns give VC4.1
    // that layout. VC5.0 builds R26's code only from the other arm. From
    // this one, it makes an 8-byte frame, where R26 pushes ECX for 4.
    struct {
        const unsigned char *next;
        unsigned int address;
    } field;
    unsigned char present;

    field.next = record + RECORD_DATA_OFFSET;
    present = *field.next++ & DATA_ADDRESSED;
    if (present) {
        read_field(&field.next, &field.address);
        if (section->relative) {
            return g_piece_address = section->address + field.address;
        } else if (g_banked_address) {
            return g_piece_address =
                       (section->address & BANK_MASK) + field.address;
        } else {
            return g_piece_address = field.address;
        }
    }
#else
    const unsigned char *src = record + RECORD_DATA_OFFSET;
    unsigned int value;
    unsigned char present = *src++ & DATA_ADDRESSED;

    if (present) {
        read_field(&src, &value);
        if (section->relative) {
            g_piece_address = section->address + value;
        } else if (g_banked_address) {
            g_piece_address = (section->address & BANK_MASK) + value;
        } else {
            g_piece_address = value;
        }
    }
#endif
    return g_piece_address;
}

void SHC_CDECL decode_piece(lnk_rof_piece *piece, unsigned char *record,
                            const lnk_input_section *section)
{
    const unsigned char *src;
    unsigned char flags;
    unsigned int count;
    int offset = 0;

    piece->record = record;
    piece->end = record + record[1];
    src = record + RECORD_DATA_OFFSET;
    flags = *src++;
    if (flags & DATA_ADDRESSED) {
        offset = g_field_width;
        src += g_field_width;
    }
    if (flags & DATA_REPEATED) {
        offset += g_field_width;
        read_field(&src, &count);
    } else {
        count = 1;
    }
    piece->data = piece->record + offset + DATA_BYTES_OFFSET;
    piece->address = piece_address(piece->record, section);
    // The masked char is for VC5.0, as in read_pieces.
    piece->length = (char)*src & 255;
    g_piece_address += count * piece->length;
}

void SHC_CDECL flush_rof_pieces(lnk_rof_piece *piece)
{
    unsigned char *p;
    unsigned int value;
    unsigned char flag;

    while (g_piece_count > 0) {
        p = (unsigned char *)piece->record + RECORD_DATA_OFFSET;
        flag = *p++ & DATA_ADDRESSED;
        if (flag) {
            if (!g_banked_address) {
                value = piece->address;
            } else {
                value = piece->address & (g_rof_bits[g_field_width * 8] - 1);
            }
            store_rof_bytes(p, value, g_field_width);
        }
        // Both originals read complete back for the call, and test RECORD_LAST
        // before they set it. VC4.1 and VC5.0 make the read and the test only
        // where the source writes them.
        piece->complete = 0;
        if (!(piece->record[0] & RECORD_LAST)) {
            *(unsigned char *)piece->record |= RECORD_LAST;
        }
        write_record((unsigned char *)piece->record, piece->complete);
        --g_piece_count;
        ++piece;
    }
}

#if !defined(_MSC_VER)
// Return 1 if the expression in the remaining bytes at p is well formed and
// leaves one value or more, or 0.
static int valid_expression(const unsigned char *p, int remaining)
{
    int depth = 0, op, bytes;

    while (remaining > 0) {
        op = *p++;
        --remaining;
        if (op == EXPRESSION_END) {
            return depth > 0;
        }
        if (op <= OPERAND_OUTPUT_ADDRESS ||
            (op >= OPERATOR_SHIFT_RIGHT && op <= OPERATOR_MASK)) {
            if (op <= OPERAND_OUTPUT_ADDRESS) {
                ++depth;
            } else if (depth == 0) {
                return 0;
            }
            if (op == OPERAND_CONSTANT || op > OPERAND_OUTPUT_ADDRESS) {
                if (!remaining) {
                    return 0;
                }
                bytes = *p++;
                --remaining;
                if (bytes != 1 && bytes != 2 && bytes != 4) {
                    return 0;
                }
            } else {
                bytes = op == OPERAND_LOCATION ? 0 : 2;
            }
            if (bytes > remaining) {
                return 0;
            }
            remaining -= bytes;
            p += bytes;
        } else if (op >= OPERATOR_ADD && op <= OPERATOR_CHECK_EVEN) {
            if (op <= OPERATOR_DIVIDE) {
                --depth;
            }
            if (depth < 1) {
                return 0;
            }
        } else {
            return 0;
        }
    }
    return 0;
}
#endif
int SHC_CDECL relocate_rof_pieces(lnk_rof_piece *piece, int index)
{
    int value;
    const unsigned char *p;
    unsigned char *field;
    lnk_rof_piece *found;
    int remaining, error;
    unsigned int address;
    unsigned short control, unsigned_field, positive, low, slices, length;
    unsigned short count, bits, first, i;
    int width;

    remaining = g_library_data[1] - RECORD_OVERHEAD;
    p = g_library_data + RECORD_DATA_OFFSET;
    error = 0;
    while (!error && remaining > 0) {
        // The originals read a relocation's bytes signed, with MOVSX, here and
        // in its expression. Each bit taken from control lies in the byte
        // itself, and a mask drops length's sign.
        control = (char)*p++;
        slices = (control >> 4) & 15;
        g_reloc_size = count = slices + 1;
        unsigned_field = control & 1;
        positive = (control >> 1) & 1;
        low = (control >> 2) & 1;
#if !defined(_MSC_VER)
        if (remaining < 2 + g_field_width + 2 * count) {
            goto bad_length;
        }
#endif
        read_field(&p, &address);
        g_reloc_address = address;
        for (i = 0; i < count; ++i) {
            g_reloc_slices[i].start = (char)*p++;
            g_reloc_slices[i].width = (char)*p++;
#if !defined(_MSC_VER)
            if (g_reloc_slices[i].start + g_reloc_slices[i].width > 32) {
                goto bad_length;
            }
#endif
        }
        build_rof_mask();
        length = (char)*p++;
        length &= 0xff;
        if (remaining - (2 * slices + 4) - length - g_field_width < 0) {
            g_reloc_status = '1';
            error = LNK_ILLEGAL_RECORD_FORMAT;
        } else {
#if !defined(_MSC_VER)
            if (!valid_expression(p, length)) {
                g_reloc_status = '2';
                return LNK_ILLEGAL_RECORD_FORMAT;
            }
#endif
            error = evaluate_rof_expression(p, &value, index);
            if (error) {
                g_reloc_status = '2';
            } else {
                if (g_input_section->relative) {
                    address += g_input_section->address;
                }
                width = g_reloc_start + g_reloc_width;
#if !defined(_MSC_VER)
                if (g_reloc_start < 0 || g_reloc_width <= 0 || width > 32) {
                    goto bad_length;
                }
#endif
                g_reloc_bytes = 0;
                if (width % 8) {
                    g_reloc_bytes = 1;
                }
                g_reloc_bytes += width / 8;
                g_reloc_tail = NULL;
                if (!locate_rof_field(piece, &found, &field, address)) {
                    p += length;
                    // Both originals make the three tests without a branch,
                    // R10 with SBB and R26 with SETE, and AND the results.
                    // VC4.1 and VC5.0 do so from the bitwise ANDs. From &&,
                    // both branch on each test.
                    if (((g_banked_address == 1) & (positive == 1)) &
                        (unsigned_field == 1)) {
                        if (!low) {
                            value = (value >> 16) & 0xffff;
                        } else {
                            value &= 0xffff;
                        }
                    } else if (g_banked_address == 1 && !low) {
                        value = (value & BANK_MASK) >> BANK_SHIFT;
                        value = (int)((unsigned int)value << 24) >> 24;
                    }
                    apply_rof_value(field, &value, unsigned_field, positive,
                                    &bits, address);
                    if (g_reloc_size != 1) {
                        value = reverse_rof_bytes(value);
                    }
                    if (g_reloc_tail) {
                        first = bits / 8 - g_reloc_bytes;
                        store_rof_bytes(
                            field, value >> ((bits / 8 - first) * 8), first);
                        store_rof_bytes(g_reloc_tail, value, g_reloc_bytes);
                    } else {
                        store_rof_bytes(field, value,
                                        (unsigned short)(bits / 8));
                    }
                    remaining -= (2 * slices + 4) + length + g_field_width;
                } else {
                    g_reloc_status = '3';
                    report_error(LNK_PROGRAM_ERROR, g_reloc_missing, 0, 0);
                    fatal_exit();
                }
            }
        }
    }
    return error;
#if !defined(_MSC_VER)

bad_length:
    g_reloc_status = '1';
    return LNK_ILLEGAL_RECORD_FORMAT;
#endif
}

int SHC_CDECL locate_rof_field(lnk_rof_piece *piece, lnk_rof_piece **found,
                               unsigned char **field, unsigned int address)
{
    unsigned int end;
    int error;
    unsigned short count = g_piece_count;

    error = -1;
    // The loop makes this test too. Without it here, VC5.0 changes 168 of the
    // 173 bytes of R26's function. VC4.1 builds R10's from either.
    if (g_piece_count > 0) {
        while (count > 0 && error == -1) {
            if (address >= piece->address) {
                end = piece->address + piece->length - 1;
                if (address <= end) {
                    *found = piece;
                    *field = (unsigned char *)piece->data +
                             (address - piece->address);
                    if (address + g_reloc_bytes - 1 > end) {
                        if (--count > 0) {
                            ++piece;
                            g_reloc_tail = (unsigned char *)piece->data;
                            g_reloc_bytes = address + g_reloc_bytes - end - 1;
                            error = 0;
                        } else {
                            error = 1;
                        }
                    } else {
                        error = 0;
                    }
                } else {
                    ++piece;
                    --count;
                }
            } else {
                error = 1;
            }
        }
    }
    if (error == -1) {
        error = 1;
    }
    return error;
}

int SHC_CDECL evaluate_rof_expression(const unsigned char *p, int *result,
                                      int section)
{
    int combined = 0;
    int stack[STACK_SLOTS];
    unsigned short top, width;
    int value, right;
    int previous, count;
    char op, size;

    value = 0;
    top = 0;
    *result = 0;
    while (*p != EXPRESSION_END) {
        op = *p;
        if (op >= OPERATOR_ADD && op <= OPERATOR_CHECK_EVEN) {
            if (op >= OPERATOR_ADD && op <= OPERATOR_DIVIDE) {
                value = stack[top - 1];
                right = stack[top];
                switch (op) {
                case OPERATOR_ADD:
                    combined = (unsigned int)value + right;
                    break;
                case OPERATOR_SUBTRACT:
                    combined = (unsigned int)value - right;
                    break;
                case OPERATOR_MULTIPLY:
                    combined = (unsigned int)right * value;
                    break;
                case OPERATOR_DIVIDE:
                    if (right) {
                        combined = value / right;
                    } else {
                        report_rof_division();
                    }
                    break;
                }
                stack[top - 1] = combined;
                --top;
                ++p;
            } else {
                ++p;
                if (op == OPERATOR_NEGATE) {
                    stack[top] = 0U - stack[top];
                } else if (op == OPERATOR_CHECK_EVEN) {
                    if ((stack[top] & 1) == 1) {
                        report_rof_alignment();
                    }
                } else {
                    value = stack[top];
                    size = *p++;
                    switch (size) {
                    case 1:
                        width = (char)*p++;
                        break;
                    case 2:
                        width = read_be16(&p);
                        break;
                    default:
                        width = (unsigned short)read_be32(&p);
                        break;
                    }
                    switch (op) {
                    case OPERATOR_SHIFT_RIGHT:
                        previous = value;
                        count = width;
                        shift_right(&previous, &count, &value);
                        break;
                    case OPERATOR_SHIFT_LEFT:
                        previous = value;
                        count = width;
                        shift_left((unsigned int *)&previous, &count,
                                   (unsigned int *)&value);
                        break;
                    default:
                        value &= g_rof_bits[width] - 1;
                        break;
                    }
                    stack[top] = value;
                }
            }
        } else {
            if (read_rof_operand(&p, &value, section)) {
                g_reloc_status = 'B';
                return LNK_ILLEGAL_RECORD_FORMAT;
            }
            ++top;
            if (top > STACK_SLOTS - 1) {
                g_reloc_status = 'A';
                g_reloc_stack_error = 2;
                report_error(LNK_PROGRAM_ERROR, g_reloc_full, 0, 0);
                fatal_exit();
            }
            stack[top] = value;
        }
    }
    *result = stack[1];
    return 0;
}

int SHC_CDECL read_rof_operand(const unsigned char **p, int *result,
                               int section)
{
    int index, imported, value;
    short size;
    int type, copy;
    lnk_input_section *input;
    lnk_output_section *output;

#if !defined(_MSC_VER)
    // In the originals, two operands store an indeterminate value. One is a
    // location in a section neither relative nor banked. The other is an
    // import that DEFINE resolves to a symbol of a kind rof_symbol_value
    // skips. The native build stores 0 for both.
    imported = value = 0;
#endif
    // As in relocate_rof_pieces, the originals read these bytes signed. A
    // negative type thus fails a test of its own. A constant of one byte keeps
    // its sign.
    if ((char)**p < 0 || (char)**p > OPERAND_OUTPUT_ADDRESS) {
        g_reloc_status = 'T';
        return LNK_ILLEGAL_RECORD_FORMAT;
    }
    type = (char)**p;
    ++*p;
    switch (type) {
    case OPERAND_SECTION_ADDRESS:
        index = read_be16(p);
        value = rof_section_address(index);
        break;
    case OPERAND_LOCATION:
        if (g_input_section->relative) {
            value = g_input_section->address + g_reloc_address;
        } else if (g_banked_address) {
            value = (g_input_section->address & BANK_MASK) + g_reloc_address;
        }
        break;
    case OPERAND_IMPORT:
        index = read_be16(p);
        if (rof_import_value(index, &imported)) {
            value = 0;
        } else {
            value = imported;
        }
        if (has_start_group()) {
            check_rof_group(index, section);
        }
        break;
    case OPERAND_CONSTANT:
        size = (char)*(*p)++;
        if (size == 1) {
            value = (char)*(*p)++;
        } else if (size == 2) {
            value = read_be16(p);
        } else if (size == 4) {
            value = read_be32(p);
        } else {
            g_reloc_status = 'V';
            return LNK_ILLEGAL_RECORD_FORMAT;
        }
        break;
    case OPERAND_OUTPUT_SIZE:
    case OPERAND_OUTPUT_ADDRESS:
#if SHC_VC4
        // VC4.1 builds R10's section index only through the local index.
        // R26's single expression makes it zero-extend the number into ECX
        // before it pops read_be16's argument. It also loads g_input_module
        // into EAX, where R10 has ECX. VC5.0 builds R26's code only from the
        // single expression. Through index, it masks EAX with 0xFFFF twice.
        index = read_be16(p);
        index = (unsigned short)index + g_input_module->first_section;
        input = &g_input_sections[index];
#else
        input = &g_input_sections[read_be16(p) + g_input_module->first_section];
#endif
        copy = input->rom_copy;
        if (copy >= 0 && type == OPERAND_OUTPUT_SIZE) {
            input = &g_input_sections[copy];
        }
        if ((input->attributes & (TYPE_MASK << 16)) != (TYPE_DUMMY << 16)) {
            output = &g_output_sections[g_section_map[input->output]];
            if (type == OPERAND_OUTPUT_SIZE) {
                value = output->size;
            } else {
                value = output->address;
            }
        } else if (type == OPERAND_OUTPUT_SIZE) {
            value = input->size;
        } else {
            value = input->address;
        }
        break;
    }
    *result = value;
    return 0;
}

unsigned int SHC_CDECL rof_section_address(int index)
{
    lnk_input_section *section =
        &g_input_sections[g_input_module->first_section + index];
    int copy = section->rom_copy;

    if (copy != NO_ROM_COPY && copy != IS_ROM_COPY) {
        section = &g_input_sections[copy];
    }
    return section->address;
}

int SHC_CDECL rof_import_value(int index, int *result)
{
    int error = 0;
    lnk_import *entry;
    lnk_symbol *symbol;
    lnk_definition *definition;
    int state;

    entry = &g_import_table[g_input_module->first_import + index];
    entry->used = 1;
    symbol = &g_symbol_table[entry->symbol];
    state = symbol->state;
    if (state & SYMBOL_DEFINED) {
        *result = symbol->value;
    } else if (state & SYMBOL_DEFINE_APPLIED) {
        definition = &g_definition_table[symbol->definition];
        if (definition->kind == DEFINITION_ADDRESS) {
            *result = definition->offset;
        } else if (definition->kind == DEFINITION_BANK) {
            unsigned int bank_mask, offset_mask;
            int bank_width, address_width;

            address_width = g_address_width;
            bank_width = g_bank_width;
            bank_mask = (1U << bank_width) - 1;
            offset_mask = (1U << address_width) - 1;
            *result = ((definition->bank & bank_mask) << address_width) +
                      (definition->offset & offset_mask);
        } else if (rof_symbol_value(definition->index, result)) {
            error = 1;
        }
    } else {
        error = 1;
    }
    return error;
}

int SHC_CDECL rof_symbol_value(int index, int *result)
{
    int error = 0;
    lnk_symbol *symbol = &g_symbol_table[index];
    lnk_symbol_info *info = &g_symbol_aux_table[index];
    switch (info->kind) {
    case EXPORT_ENTRY:
    case EXPORT_DATA:
    case EXPORT_CONSTANT:
        *result = symbol->value;
        break;
    case EXPORT_NO_VALUE:
        error = 1;
        break;
    }
    return error;
}

void SHC_CDECL apply_rof_value(unsigned char *field, int *value,
                               unsigned short unsigned_field,
                               unsigned short positive, unsigned short *bits,
                               unsigned int address)
{
    int minimum, maximum;
    const unsigned char *q;
    int old, length, v;
    char width;
    const unsigned char *p;
    int addend;
#if SHC_VC4
    // R10's original reads g_reloc_start into a byte on entry, as it does
    // g_reloc_width. VC4.1 builds that from this arm, with p and q set
    // below the branch on unsigned_field. From R26's setup in each branch,
    // it keeps start in a dword and makes the frame 4 bytes larger.
    char start;

    start = g_reloc_start;
#else
    unsigned int mask;
    unsigned char pos;
    int start;
#endif
    width = g_reloc_width;
    if (g_reloc_width == 32) {
        maximum = 0x7fffffff;
        minimum = g_rof_bits[g_reloc_width - 1];
    } else {
        maximum = g_rof_bits[g_reloc_width - 1] - 1;
        minimum = 0U - g_rof_bits[g_reloc_width - 1];
    }
    if (positive == 1) {
        minimum = 0;
    }
    // R26's original sets start, pos, p and q in each branch. With that
    // setup below the branch, VC5.0 drops R26's second MOV EDI,1. In the
    // 32-bit read it then compares g_reloc_size with DI, where R26 compares
    // it with 1.
    if (unsigned_field == 1) {
        maximum = g_rof_bits[(int)g_reloc_width] - 1;
        if (g_reloc_width == 32) {
            maximum = -1;
        }
#if !SHC_VC4
        start = g_reloc_start;
        pos = start;
        p = field;
        q = g_reloc_tail;
    } else {
        start = g_reloc_start;
        pos = start;
        p = field;
        q = g_reloc_tail;
#endif
    }
    // length holds width again. VC4.1 and VC5.0 build the originals only with
    // both names. With width alone, the function is 3 bytes shorter in R10
    // and 10 bytes longer in R26.
    length = g_reloc_width;
#if SHC_VC4
    p = field;
    q = g_reloc_tail;
#endif
    if (start + width <= 8) {
        *bits = 8;
        old = (char)*p;
        addend = (unsigned int)old << (start + 24);
    } else if (start + width <= 16) {
        *bits = 16;
        if (g_reloc_tail) {
#if SHC_VC4
            // R10's original reads both bytes zero-extended, shifts them
            // into the top half and makes old with one SAR. From R26's
            // spelling, VC4.1 reads *p with MOVSX and holds old in EBP,
            // where R10 has EBX.
            old = (unsigned int)*p << 24;
            old |= (unsigned int)*q << 16;
            old >>= 16;
#else
            old = (unsigned int)(char)*p << 8;
            old |= *q;
            old = (int)((unsigned int)old << 16) >> 16;
#endif
        } else {
            old = read_be16(&p);
        }
        if (g_reloc_size != 1) {
            old = reverse_rof_bytes(old);
        }
        addend = (unsigned int)old << (start + 16);
    } else {
        *bits = 32;
        if (g_reloc_tail) {
            // Both originals mask read_be16's 16 bits again, with AND 0xFFFF,
            // in this chain. VC4.1 and VC5.0 make the AND only where a mask is
            // written.
            if (g_reloc_bytes == 1) {
                v = (char)*p++;
                old = (unsigned int)v << 24;
                v = read_be16(&p);
                old |= (v & 0xffffU) << 8;
                old |= *q;
            } else if (g_reloc_bytes == 2) {
                v = read_be16(&p);
                old = (unsigned int)v << 16;
                v = read_be16(&q);
                old |= v & 0xffffU;
            } else {
                v = (char)*p++;
                old = (unsigned int)v << 24;
                v = read_be16(&q);
                old |= (v & 0xffffU) << 8;
                old |= *q;
            }
        } else {
            old = read_be32(&p);
        }
        if (g_reloc_size != 1) {
            old = reverse_rof_bytes(old);
        }
        addend = (unsigned int)old << start;
    }
#if SHC_VC4
    // R10's original adds the addend to *value with ADD [EBP],EAX, and the
    // range check reads the sum back. Without the volatile, VC4.1 adds in
    // EAX, and the range check reads EAX.
    addend >>= 32 - width;
    *(volatile int *)value += (unsigned int)addend;
#else
    addend >>= 32 - length;
    *value = (unsigned int)*value + addend;
#endif
    if (!(width == 32 && unsigned_field) &&
        !(g_banked_address == 1 && width == 16)) {
        if (maximum < *value || minimum > *value) {
            g_reloc_status = '4';
            report_rof_overflow(address);
        }
    }
#if SHC_VC4
    // R10's original keeps the field's mask in ESI, minimum's register,
    // once the range check is done with minimum. So minimum holds the mask.
    // With a mask of its own, VC4.1 keeps the mask in EAX.
    if (width != 32) {
        minimum = g_rof_bits[length] - 1;
        if (width == 31) {
            minimum = 0x7fffffff;
        }
        *value = *value & minimum;
    } else {
        minimum = ~0U;
    }
    *value = (unsigned int)*value << (*bits - width - start);
    minimum = (unsigned int)minimum << (*bits - width - start);
    old &= ~minimum;
    *value = old | *value;
#else
    if (width != 32) {
        mask = g_rof_bits[length] - 1;
        if (width == 31) {
            mask = 0x7fffffff;
        }
        *value &= mask;
    } else {
        mask = ~0U;
    }
    // pos and start hold the same offset. From start in both shifts, VC5.0
    // gives start EBP and width EBX, where R26 has start in EBX and width in
    // EBP.
    *value = (unsigned int)*value << (*bits - (pos + width));
    mask <<= *bits - (start + width);
    old &= ~mask;
#if SHC_VC5
    // R26's original reads *value back from memory for the OR. VC5.0 does so
    // only through this volatile read into mask. With *value |= old, it keeps
    // the shifted value in EBP and grows its frame by 4 bytes.
    mask = *(volatile int *)value;
    *value = mask | old;
#else
    *value |= old;
#endif
#endif
}

void SHC_CDECL report_rof_overflow(unsigned int address)
{
    char number[16];
    const char *section = g_string_table + g_input_section->name + 1;
    const char *module =
        g_string_table + g_module_table[g_input_section->module].name + 1;

    stock_sprintf(number, g_reloc_format,
                  (unsigned long)(g_input_section->relative
                                      ? address - g_input_section->address
                                      : address));
    report_error(LNK_RELOCATION_OVERFLOW, module, section, number);
}

void SHC_CDECL store_rof_bytes(unsigned char *p, int value, unsigned short size)
{
    unsigned short i;

    p += size - 1;
    for (i = 0; i < size; ++i) {
        *p-- = (unsigned char)(value >> (i * 8));
    }
}

void SHC_CDECL report_rof_alignment(void)
{
    char number[16];
    const char *section = g_string_table + g_input_section->name + 1;
    const char *module =
        g_string_table + g_module_table[g_input_section->module].name + 1;

    stock_sprintf(number, g_reloc_format, (unsigned long)g_reloc_address);
    report_error(LNK_ODD_RELOCATION, module, section, number);
}

void SHC_CDECL report_rof_division(void)
{
    char number[16];
    const char *section = g_string_table + g_input_section->name + 1;
    const char *module =
        g_string_table + g_module_table[g_input_section->module].name + 1;

    stock_sprintf(number, g_reloc_format, (unsigned long)g_reloc_address);
    report_error(LNK_RELOCATION_DIVIDES_BY_ZERO, module, section, number);
}

unsigned int SHC_CDECL reverse_rof_bytes(int value)
{
    unsigned int result = 0;
    unsigned short i;

    if (g_reloc_size == 4) {
#if SHC_VC4
        // VC4.1 builds R10's loop only by counting bytes, with DEC BX. SHL CL,3
        // then forms the shift count (3 - i) * 8. Counting bits makes VC4.1
        // step BX by 8 with SUB.
        //
        // VC5.0 builds R26's loop only by counting bits, with SUB CL,DL each
        // pass. Counting bytes makes VC5.0 step the shift count in ECX by 8
        // independently of i. VC5.0 also needs i unsigned, to step it with
        // ADD 0xFFF8 as R26 does. A signed i makes VC5.0 step it with SUB 8.
        // The cast in #else makes VC5.0 form the shift count in CL.
        for (i = 3; (short)i >= 0; --i) {
            result |= (value >> ((3 - i) * 8)) & 255;
#else
        for (i = 24; (short)i >= 0; i -= 8) {
            result |= (value >> (unsigned short)(24 - i)) & 255;
#endif
            if (i) {
                result <<= 8;
            }
        }
    } else if (g_reloc_size == 2) {
#if SHC_VC4
        for (i = 1; (short)i >= 0; --i) {
            result |= (value >> ((1 - i) * 8)) & 255;
#else
        for (i = 8; (short)i >= 0; i -= 8) {
            result |= (value >> (unsigned short)(8 - i)) & 255;
#endif
            if (i) {
                result <<= 8;
            }
        }
    }
    return result;
}

void SHC_CDECL build_rof_mask(void)
{
    unsigned short i, end, size = g_reloc_size;
    unsigned short j;

    g_reloc_mask = 0;
    for (i = 0; i < size; ++i) {
        j = g_reloc_slices[i].start;
        end = g_reloc_slices[i].width + g_reloc_slices[i].start;
        for (; j < end; ++j) {
            g_reloc_mask |= g_reloc_bits[j];
        }
    }
    g_reloc_start = (char)g_reloc_slices[0].start;
    g_reloc_width = (char)g_reloc_slices[0].width;
    for (i = 1; i < size; ++i) {
        // Both originals compare 16 bits here. From g_reloc_start itself, VC4.1
        // and VC5.0 widen both sides and compare 32.
        if (g_reloc_slices[i].start < (unsigned short)g_reloc_start) {
            g_reloc_start = (char)g_reloc_slices[i].start;
        }
        g_reloc_width += (char)g_reloc_slices[i].width;
    }
    if (g_reloc_size != 1 && g_reloc_width % 8) {
        g_reloc_start = (char)(g_reloc_size * 8 - g_reloc_width);
    }
}

void SHC_CDECL shift_right(const int *value, const int *count, int *result)
{
    int v = *value;
    int n = *count;

    if (n < 0 || n > 31) {
        v = (v & 0x80000000U) ? -1 : 0;
    } else {
        v = v >> n;
    }
    *result = v;
}

void SHC_CDECL shift_left(const unsigned int *value, const int *count,
                          unsigned int *result)
{
    unsigned int v = *value;
    int n = *count;

    if (n < 0 || n > 31) {
        v = 0;
    } else {
        v = v << n;
    }
    *result = v;
}

void SHC_CDECL check_rof_group(int index, int section)
{
    int span;
    int found = 0;
#if SHC_RELEASE == 5010
    lnk_module *module;
    const char *text, *decoded;
#endif
    unsigned int state;
    int id, name, number, first, j, count, i, to, from;
    const char *source, *target;
    lnk_symbol *symbol;
    lnk_symbol_info *info;
    lnk_definition *definition;
    lnk_input_section *input;
    lnk_output_section *left, *right;
    lnk_start *table, *start;
#if !SHC_VC4
    lnk_start *next;
#endif

#if !defined(_MSC_VER)
    // number is read only once found is set, which sets number too. The
    // native compiler can't see that, and would warn of an unset value.
    number = 0;
#endif
    id = g_import_table[g_input_module->first_import + index].symbol;
    symbol = &g_symbol_table[id];
    info = &g_symbol_aux_table[id];
    name = symbol->name;
    state = symbol->state;
    if (state & SYMBOL_DEFINED) {
        if (info->kind == EXPORT_ENTRY || info->kind == EXPORT_DATA) {
            number = info->section;
            found = 1;
        }
    } else if (state & SYMBOL_DEFINE_APPLIED) {
        definition = &g_definition_table[symbol->definition];
        if (definition->kind == DEFINITION_SYMBOL) {
            id = definition->index;
            symbol = &g_symbol_table[id];
            info = &g_symbol_aux_table[id];
            if (info->kind == EXPORT_ENTRY || info->kind == EXPORT_DATA) {
                number = info->section;
                found = 1;
            }
        }
    }
    if (found == 1) {
#if SHC_RELEASE == 5010
        module = &g_module_table[symbol->module];
#endif
#if SHC_VC4
        // VC4.1 builds R10's walk from this arm. From R26's, it holds number
        // in ESI, where R10 keeps it in a stack slot.
        first = module->first_section;
        for (j = 0; j < number; ++j) {
            first = g_input_sections[first].next;
        }
#else
        first = g_module_table[symbol->module].first_section;
        while (number > 0) {
            first = g_input_sections[first].next;
            --number;
        }
#endif
        input = &g_input_sections[first];
        if (input->rom_copy != NO_ROM_COPY && input->rom_copy != IS_ROM_COPY) {
            input = &g_input_sections[input->rom_copy];
        }
        left = &g_output_sections[find_output_section(input->name, 0, NULL)];
        input = &g_input_sections[section];
        if (input->rom_copy != NO_ROM_COPY && input->rom_copy != IS_ROM_COPY) {
            input = &g_input_sections[input->rom_copy];
        }
        right = &g_output_sections[find_output_section(input->name, 0, NULL)];
        if (left->placed == 1 && right->placed == 1) {
            target = g_string_table + left->name + 1;
            source = g_string_table + right->name + 1;
            table = g_start_table;
            for (i = 0; i < g_start_count; ++i) {
                start = &table[i];
                if (start->group == 1) {
                    span = 1;
                    count = 1;
#if SHC_VC4
                    // VC4.1 builds R10's count from this arm, which forms
                    // i + span + 1 with LEA on each pass and compares it
                    // with g_start_count. From R26's loop, it keeps j in
                    // EAX and compares g_start_count with j.
                    for (; i + span < g_start_count; span++) {
                        if (table[i + span].group != 1 ||
                            table[i + span].address != start->address) {
                            break;
                        }
                        ++count;
                    }
#else
                    for (j = i + 1, next = start + 1; j < g_start_count;
                         ++j, ++next) {
                        if (next->group != 1 ||
                            start->address != next->address) {
                            break;
                        }
                        ++count;
                        ++span;
                    }
#endif
                    to = start_for_section(target, start, count);
                    from = start_for_section(source, start, count);
                    if (to == -1 && from == -1) {
                        i += span - 1;
                    } else {
                        if (to != -1 && from != -1 && to != from) {
#if SHC_RELEASE == 5010
                            text = g_string_table + name + 1;
                            if (MODULE_LANGUAGE(*module) == LANGUAGE_CPP &&
                                !demangle_symbol(text, &decoded)) {
                                text = decoded;
                            }
                            report_error(LNK_ILLEGAL_REFERENCE, text, 0, 0);
#else
                            report_error(LNK_ILLEGAL_REFERENCE,
                                         g_string_table + name + 1, 0, 0);
#endif
                        }
                        return;
                    }
                }
            }
        }
    }
}

// FLUSH_GROUP flushes a finished group of data records. LAST_SECTION_PIECE
// finds the last piece read, after which the next data record's pieces go.
// The native build returns a flush's error, and counts whole pieces.
#if !defined(_MSC_VER)
#define FLUSH_GROUP(call)                                                      \
    do {                                                                       \
        error = (call);                                                        \
        if (error)                                                             \
            return error;                                                      \
    } while (0)
#define LAST_SECTION_PIECE(base) ((base) + (g_piece_count - 1))

#else
// In the originals a flush returns nothing, and both readers end without a
// return statement. The readers' result is whatever the last call left. The
// originals also step g_piece_count - 1 shorts past base, not pieces. With
// two or more pieces read, the next group's pieces start inside the earlier
// pieces and overwrite them. That group's records go to whatever address
// the end field of the piece at that offset holds.
#define FLUSH_GROUP(call) call
#define LAST_SECTION_PIECE(base)                                               \
    ((lnk_rof_piece *)((short *)(base) + (g_piece_count - 1)))
#endif

int SHC_CDECL read_elf_section(int index, int output)
{
    int error;
    short pending;
    unsigned char type;

    pending = 0;
    g_input_section = &g_input_sections[index];
    g_input_module = &g_module_table[g_input_section->module];
    g_piece_address = g_input_section->address;
    error = read_record(g_library_data);
    if (!error) {
        type = g_library_data[0] & RECORD_TYPE;
#if !defined(_MSC_VER)
        // A relocation record before any data has no piece to patch. In the
        // originals a well-formed entry then reports LNK_PROGRAM_ERROR, PROGRAM
        // ERROR, and exits. The native build returns LNK_ILLEGAL_FILE_FORMAT
        // first.
        if (type == RELOCATION_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        // error is 0 at each test of these loops, as in output_rof_pieces.
        while ((type == DATA_RECORD || type == RELOCATION_RECORD) && !error) {
            if (type == DATA_RECORD) {
                if (!pending) {
                    g_piece_count = 0;
                    error = read_pieces(g_elf_pieces, g_elf_piece_buffer);
                    if (error) {
                        return error;
                    }
                    pending = 1;
                    error = read_record(g_library_data);
                    if (!error) {
                        type = g_library_data[0] & RECORD_TYPE;
                        while (type == DATA_RECORD) {
                            g_elf_last_piece = LAST_SECTION_PIECE(g_elf_pieces);
                            g_elf_piece_next = g_elf_last_piece->end;
                            ++g_elf_last_piece;
                            error =
                                read_pieces(g_elf_last_piece, g_elf_piece_next);
                            if (error) {
                                return error;
                            }
                            error = read_record(g_library_data);
                            if (error) {
                                return error;
                            }
                            type = g_library_data[0] & RECORD_TYPE;
                        }
                    } else {
                        return error;
                    }
                } else {
                    FLUSH_GROUP(flush_elf_chunks(g_elf_pieces, output));
                    pending = 0;
                }
            } else {
                while (!error && type == RELOCATION_RECORD) {
                    error = relocate_rof_pieces(g_elf_pieces, index);
                    if (error) {
                        return error;
                    }
                    error = read_record(g_library_data);
                    if (error) {
                        return error;
                    }
                    type = g_library_data[0] & RECORD_TYPE;
                }
                if (pending == 1) {
                    FLUSH_GROUP(flush_elf_chunks(g_elf_pieces, output));
                    pending = 0;
                }
            }
        }
        if (pending == 1) {
            FLUSH_GROUP(flush_elf_chunks(g_elf_pieces, output));
        }
    } else {
        return error;
    }
#if !defined(_MSC_VER)
    return error;
#endif
}

int SHC_CDECL read_rof_section(int index, int output)
{
    int error;
    short pending;
    unsigned char type;

    pending = 0;
    g_input_section = &g_input_sections[index];
    g_input_module = &g_module_table[g_input_section->module];
    g_piece_address = g_input_section->address;
    error = read_record(g_library_data);
    if (!error) {
        type = g_library_data[0] & RECORD_TYPE;
#if !defined(_MSC_VER)
        // As in read_elf_section, a relocation before any data returns
        // LNK_ILLEGAL_FILE_FORMAT.
        if (type == RELOCATION_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
#endif
        // As in read_elf_section, error is 0 at each test of these loops.
        while ((type == DATA_RECORD || type == RELOCATION_RECORD) && !error) {
            if (type == DATA_RECORD) {
                if (!pending) {
                    g_piece_count = 0;
                    error = read_pieces(g_rof_output_pieces,
                                        g_rof_output_piece_buffer);
                    if (error) {
                        return error;
                    }
                    pending = 1;
                    error = read_record(g_library_data);
                    if (!error) {
                        type = g_library_data[0] & RECORD_TYPE;
                        while (type == DATA_RECORD) {
                            g_rof_output_last_piece =
                                LAST_SECTION_PIECE(g_rof_output_pieces);
                            g_rof_output_piece_next =
                                g_rof_output_last_piece->end;
                            ++g_rof_output_last_piece;
                            error = read_pieces(g_rof_output_last_piece,
                                                g_rof_output_piece_next);
                            if (error) {
                                return error;
                            }
                            error = read_record(g_library_data);
                            if (error) {
                                return error;
                            }
                            type = g_library_data[0] & RECORD_TYPE;
                        }
                    } else {
                        return error;
                    }
                } else {
                    FLUSH_GROUP(
                        flush_rof_output_chunks(g_rof_output_pieces, output));
                    pending = 0;
                }
            } else {
                while (!error && type == RELOCATION_RECORD) {
                    error = relocate_rof_pieces(g_rof_output_pieces, index);
                    if (error) {
                        return error;
                    }
                    error = read_record(g_library_data);
                    if (error) {
                        return error;
                    }
                    type = g_library_data[0] & RECORD_TYPE;
                }
                if (pending == 1) {
                    FLUSH_GROUP(
                        flush_rof_output_chunks(g_rof_output_pieces, output));
                    pending = 0;
                }
            }
        }
        if (pending == 1) {
            FLUSH_GROUP(flush_rof_output_chunks(g_rof_output_pieces, output));
        }
    } else {
        return error;
    }
#if !defined(_MSC_VER)
    return error;
#endif
}
