// Print label sums, copy source lines into the listing, build relocation
// expressions, look up symbols and sections, name sections, and report
// messages.
#include "shcasm_crt.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_request.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// Copy "$G0" or "$G1" and its NUL, by a call in R26's and R28's originals and
// as one longword in the others'.
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
#define COPY_GROUP_NAME(dst, name) stock_strcpy(dst, name)
#else
#define COPY_GROUP_NAME(dst, name) memcpy(dst, name, sizeof("$G0"))
#endif

// The buffer that a listed source line is read into. stock_fgets reads at most
// 133 characters of a line.
#define SOURCE_LINE_SIZE 136
#define SOURCE_LINE_LIMIT 134

// The terms and operators of a SYSROF relocation's postfix expression, each a
// byte before its operands.
// A section's address, by its number in a word.
#define RELOC_TERM_SECTION_ADDR 0x00
// An imported symbol, by its index in a word.
#define RELOC_TERM_IMPORT 0x02
// A constant: the count of its bytes, then those bytes.
#define RELOC_TERM_CONST 0x03
// The start of a section, by its number in a word.
#define RELOC_TERM_SECTION_START 0x05
#define RELOC_OP_ADD 0x20
#define RELOC_OP_SUB 0x21
#define RELOC_OP_NEG 0x24
// A right shift: a 1, then the count of bits.
#define RELOC_OP_SHR 0x25
#define RELOC_OP_END 0xff

void SHC_CDECL print_label_ref_expression(short chan, shcasm_label_ref *ref,
                                          short has_prev)
{
    short terms;

    terms = has_prev;
    while (ref != 0) {
        if (ref->sym1 != 0) {
            if (terms++ != 0 && ref->sym1 > 0) {
                put_char_at_column(chan, '+', SHCASM_FIELD_OPERAND);
            }
            write_label_name(chan, ref->sym1, SHCASM_FIELD_OPERAND);
            if (ref->sym2 != 0) {
                if (ref->sym2 > 0) {
                    put_char_at_column(chan, '+', SHCASM_FIELD_OPERAND);
                }
                write_label_name(chan, ref->sym2, SHCASM_FIELD_OPERAND);
            } else {
                break;
            }
        } else {
            break;
        }
        ref = ref->next;
    }
}

void SHC_CDECL get_source_file_basename(char *out, shc_cmn_file_tag *node)
{
    char *past_name;
    char *file_pos;
    char *path;
    char file[SHCASM_FILE_NAME_SIZE];

    path = node->name;
    if (copy_path_file_name(file, path) == -1) {
        report_message_at_source_line(0, 0, SHCASM_MSG_PATH_MISSING, 0, 0);
    }
    file_pos = file;
    while (*file_pos != '\0') {
        file_pos++;
    }
    past_name = file_pos;
    *out = (char)(past_name - file);
    out++;
    file_pos = file;
    while (file_pos < past_name) {
        *out = *file_pos;
        file_pos++;
        out++;
    }
}

void SHC_CDECL copy_source_lines_to_listing(unsigned char kind, short filno,
                                            unsigned short linno)
{
    // 1 once line linno is read.
    int reached;
    int status;
    char source_line[SOURCE_LINE_SIZE];

    reached = 0;
    if (kind != SHC_OP_CASEJMP && linno != 0 &&
        (g_listing_last_source_file != filno ||
         g_listing_last_source_line < linno)) {
        while (g_source_listing_at_end == 0 &&
               (filno != g_source_listing_file ||
                linno >= g_source_listing_line)) {
            if (stock_fgets(source_line, SOURCE_LINE_LIMIT,
                            g_source_listing_input) == 0) {
                report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
            }
            if (g_source_listing_file == SHCASM_MAIN_SOURCE_FILE ||
                (g_request->list_flags & SHCASM_LIST_INCLUDE)) {
                g_listing_page_line_count++;
                if (SHCASM_PAGE_IS_FULL(g_request)) {
                    emit_listing_page_header();
                }
                if (stock_fputs(source_line,
                                g_output_channels[SHCASM_CHANNEL_LISTING].fp) ==
                    -1) {
                    report_message_at_source_line(0, 0, SHC_MSG_WRITE_FAILED, 0,
                                                  0);
                }
            }
            if (reached == 0 && filno == g_source_listing_file &&
                linno == g_source_listing_line) {
                reached = 1;
            }
            status =
                read_file_bytes(g_source_listing_input, &g_source_listing_file,
                                sizeof(g_source_listing_file));
            if (status == -1) {
                report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
            } else if (status != 0) {
                if (read_file_bytes(g_source_listing_input,
                                    &g_source_listing_line,
                                    sizeof(g_source_listing_line)) == -1) {
                    report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0,
                                                  0);
                }
                // Another file's lines wait for a later call.
                if (reached == 1 && filno != g_source_listing_file) {
                    break;
                }
            } else {
                g_source_listing_at_end = 1;
            }
        }
        g_listing_last_source_file = filno;
        g_listing_last_source_line = linno;
    }
}

short SHC_CDECL reverse_bits_16(short val)
{
    short reversed;
    short i;

    reversed = 0;
    for (i = 0; i < 16; i++) {
        if (val & 1) {
            reversed |= 1;
        }
        val >>= 1;
        if (i != 15) {
            reversed <<= 1;
        }
    }
    return reversed;
}

short SHC_CDECL is_unprintable_char(short ch)
{
    short result;

    result = 1;
    if (ch >= ' ' && ch <= '~') {
        result = 0;
    }
    return result;
}

void SHC_CDECL print_label_sum_from_backend_stream(short chan, short count,
                                                   short need_plus)
{
    short label;
    short index;

    for (index = 0; index < count; index++) {
        SHCASM_READ_BYTES(g_backend_record_input, &label, sizeof(label));
        if (need_plus == 1 && label > 0) {
            put_char_at_column(chan, '+', SHCASM_FIELD_OPERAND);
        }
        write_label_name(chan, label, SHCASM_FIELD_OPERAND);
        need_plus = 1;
    }
}

int SHC_CDECL emit_relocation_expression(shcasm_label_ref *ref, int addend,
                                         int offset, int bit_width, int shift,
                                         int is_rel)
{
    int value;
    char *length_at;
    short any_terms;

    append_reloc_entry_header(offset, bit_width, is_rel);
    length_at = g_object_expr_cursor;
    g_object_expr_cursor++;
    any_terms = 0;
    while (ref != 0) {
        if (ref->sym1 != 0) {
            value = emit_relocation_symbol_term(ref->sym1);
            if (ref->sym1 > 0) {
                if (any_terms == 1) {
                    append_reloc_expression_byte(RELOC_OP_ADD);
                } else {
                    any_terms = 1;
                }
            } else {
                if (any_terms == 1) {
                    append_reloc_expression_byte(RELOC_OP_SUB);
                } else {
                    append_reloc_expression_byte(RELOC_OP_NEG);
                    any_terms = 1;
                }
            }
            addend += value;
        } else {
            break;
        }
        if (ref->sym2 != 0) {
            value = emit_relocation_symbol_term(ref->sym2);
            if (ref->sym2 > 0) {
                append_reloc_expression_byte(RELOC_OP_ADD);
            } else {
                append_reloc_expression_byte(RELOC_OP_SUB);
            }
            addend += value;
        } else {
            break;
        }
        ref = ref->next;
    }
#if SHC_RELEASE >= 5103
    if (g_request->iop_enabled != 0 || (bit_width <= 16 && addend != 0)) {
#else
    if (bit_width <= 16 && addend != 0) {
#endif
        append_reloc_expression_byte(RELOC_TERM_CONST);
        append_reloc_expression_byte(sizeof(addend));
        append_reloc_expression_long(addend);
        addend = 0;
        append_reloc_expression_byte(RELOC_OP_ADD);
    }
    if (shift != 0) {
        append_reloc_expression_byte(RELOC_OP_SHR);
        append_reloc_expression_byte(1);
        append_reloc_expression_byte(shift);
    }
    append_reloc_expression_byte(RELOC_OP_END);
    *length_at = (char)(g_object_expr_cursor - length_at - 1);
    append_reloc_expression_bytes(0, 0);
    return addend;
}

int SHC_CDECL emit_relocation_symbol_term(short sym_id)
{
    shcasm_sym_entry *symbol;
    int addr;

    if (sym_id == SHC_LABEL_GBR_BASE) {
        append_reloc_expression_byte(RELOC_TERM_SECTION_START);
        append_reloc_expression_word(
            SHCASM_SECTION_OBJ(SHCASM_G0_SECTION(g_request))
                ->sec_num[SHCASM_DATA]);
#if SHC_RELEASE >= 5103
        if (g_request->iop_enabled != 0) {
            append_reloc_expression_byte(RELOC_TERM_CONST);
            append_reloc_expression_byte(sizeof(addr));
            append_reloc_expression_long(0);
            append_reloc_expression_byte(RELOC_OP_ADD);
        }
#endif
        return 0;
    }
    symbol = find_symbol_by_id((short)(sym_id < 0 ? -sym_id : sym_id));
    if (((symbol->kind & SHC_AS_TAG_MASK) >= SHC_AS_FUNCTION_LABEL &&
         (symbol->kind & SHC_AS_TAG_MASK) <= SHC_AS_NAMED_LABEL) ||
        ((symbol->kind & SHC_AS_TAG_MASK) >= SHC_AS_CONST_LABEL &&
         (symbol->kind & SHC_AS_TAG_MASK) <= SHC_AS_BSS_LABEL)) {
        addr = symbol->addr.value;
        append_reloc_expression_byte(RELOC_TERM_SECTION_ADDR);
        if ((symbol->kind & SHC_AS_TAG_MASK) == SHC_AS_LABEL) {
            symbol->section_num =
                SHCASM_SECTION_OBJ(
                    find_section_by_id(g_request, symbol->section.id))
                    ->sec_num[SHCASM_CODE];
        }
        append_reloc_expression_word(symbol->section_num);
#if SHC_RELEASE >= 5103
        if (g_request->iop_enabled != 0) {
            append_reloc_expression_byte(RELOC_TERM_CONST);
            append_reloc_expression_byte(sizeof(addr));
            append_reloc_expression_long(addr);
            append_reloc_expression_byte(RELOC_OP_ADD);
            addr = 0;
        }
#endif
    } else {
        addr = symbol->addr.value;
        append_reloc_expression_byte(RELOC_TERM_IMPORT);
        append_reloc_expression_word((short)symbol->obj_index);
    }
    if (sym_id < 0) {
        addr = -addr;
    }
    return addr;
}

shcasm_sym_entry *SHC_CDECL find_symbol_by_id(short id)
{
    shcasm_sym_entry *symbol;

    if (id == SHC_LABEL_GBR_BASE) {
        report_message_at_source_line(0, 0, SHCASM_MSG_G0_START_LOOKUP, 0, 0);
    }
    symbol = g_symbol_hash[id % SHCASM_SYMBOL_HASH_SIZE];
    while (symbol != 0 && symbol->sym_id.id != id) {
        symbol = symbol->hash_next;
    }
    if (symbol == 0) {
        report_message_at_source_line(0, 0, SHCASM_MSG_NO_SUCH_SYMBOL, 0, 0);
    }
    return symbol;
}

int SHC_CDECL immediate_bit_width(char sign_kind, int val)
{
    unsigned int unsigned_val;
    int bit_count;

    bit_count = 0;
    if (val != 0) {
        bit_count = 32;
        switch (sign_kind) {
        case 'u':
            unsigned_val = (unsigned int)val;
            if (unsigned_val < 16) {
                bit_count = 4;
            } else if (unsigned_val < 32) {
                bit_count = 5;
            } else if (unsigned_val < 64) {
                bit_count = 6;
            } else if (unsigned_val < 256) {
                bit_count = 8;
            } else if (unsigned_val < 512) {
                bit_count = 9;
            } else if (unsigned_val < 1024) {
                bit_count = 10;
            }
            break;
        case 's':
            if (val >= -128 && val <= 127) {
                bit_count = 8;
            } else if (val >= -256 && val <= 255) {
                bit_count = 9;
            } else if (val >= -512 && val <= 511) {
                bit_count = 10;
            } else if (val >= -4096 && val <= 4095) {
                bit_count = 13;
            }
            break;
        default:
            break;
        }
    }
    return bit_count;
}

void SHC_CDECL print_label_ref_expression_to_listing(shcasm_label_ref *ref,
                                                     short has_prev)
{
    char done;
    short terms;

    terms = has_prev;
    if (ref->sym1 == 0) {
        done = 1;
    } else {
        done = 0;
    }
    while (ref != 0 && done == 0) {
        if (ref->sym1 != 0) {
            if (terms++ != 0 && ref->sym1 > 0) {
                put_char_at_column(SHCASM_CHANNEL_LISTING, '+',
                                   SHCASM_FIELD_OPERAND);
            }
            write_label_name(SHCASM_CHANNEL_LISTING, ref->sym1,
                             SHCASM_FIELD_OPERAND);
        } else {
            done = 1;
            continue;
        }
        if (ref->sym2 != 0) {
            if (ref->sym2 > 0) {
                put_char_at_column(SHCASM_CHANNEL_LISTING, '+',
                                   SHCASM_FIELD_OPERAND);
            }
            write_label_name(SHCASM_CHANNEL_LISTING, ref->sym2,
                             SHCASM_FIELD_OPERAND);
        }
        ref = ref->next;
    }
}

void SHC_CDECL byte_swap_value(unsigned int *dst, const int *src, int size_kind)
{
    switch (size_kind) {
    case SHC_SIZE_WORD:
        *dst = ((((unsigned int)*src) << 8) & 0xff00U) |
               ((((unsigned int)*src) >> 8) & 0x00ffU);
        break;
    case SHC_SIZE_LONG:
        *dst = ((((unsigned int)*src) << 8) & 0x00ff0000U) |
               ((((unsigned int)*src) >> 8) & 0x0000ff00U) |
               ((((unsigned int)*src) << 24) & 0xff000000U) |
               ((((unsigned int)*src) >> 24) & 0x000000ffU);
        break;
    }
}

int SHC_CDECL symbol_address_is_abs16(short sym_id)
{
    int result;

    result = 0;
    if ((char)g_request->abs16 == (SHCASM_ABS16_RUN | SHCASM_ABS16_ALL)) {
        result = 1;
    } else if (sym_id <= SHCASM_LAST_RUNTIME_SYMBOL &&
               ((char)g_request->abs16 & SHCASM_ABS16_RUN)) {
        result = 1;
    } else if (sym_id > SHCASM_LAST_RUNTIME_SYMBOL &&
               (find_symbol_by_id(sym_id)->attr_flags &
                SHCASM_SYM_ATTR_ABS16)) {
        result = 1;
    }
    return result;
}

int SHC_CDECL get_symbol_attribute_bits(short sym_id)
{
    int bits;

    bits = 0;
    if (sym_id > SHCASM_LAST_RUNTIME_SYMBOL) {
        bits = find_symbol_by_id(sym_id)->attr_flags & SHCASM_SYM_ATTR_GBR_MASK;
    }
    return bits;
}

shc_cmn_section *SHC_CDECL find_section_by_id(shc_cmn_info *req, short sec_id)
{
    shc_cmn_section *section;

    for (section = req->section_list; section != 0 && section->kind != sec_id;
         section = section->next) {
    }
    if (section == 0) {
        report_message_at_source_line(0, 0, SHCASM_MSG_NO_SUCH_SECTION, 0, 0);
    }
    return section;
}

void SHC_CDECL report_message_at_source_line(short filno, int linno,
                                             short msgno, const char *arg1,
                                             const char *arg2)
{
    char *file_name;
    shc_cmn_file_tag *entry;

    (void)arg2;
    file_name = 0;
    if (g_common_info != 0) {
        entry = g_common_info->file_tags;
        while (entry != 0) {
            if (filno == entry->tag) {
                break;
            }
            entry = entry->next;
        }
        if (entry != 0) {
            file_name = entry->name;
        }
    }
    report_message_by_code(file_name, (unsigned short)linno, msgno, arg1);
    if (msgno >= SHCASM_FIRST_FATAL_MESSAGE) {
        close_and_delete_temp_files();
        if (msgno >= SHCASM_FIRST_INTERNAL_MESSAGE) {
            stock_exit(SHCASM_EXIT_INTERNAL);
        } else {
            stock_exit(SHCASM_EXIT_FATAL);
        }
    }
}

char SHC_CDECL build_section_name(char *out, shc_cmn_section *sec,
                                  short sec_kind)
{
    char length;

#if SHC_RELEASE == 5010
    switch (sec->kind) {
    case SHC_SECTION_G0:
        COPY_GROUP_NAME(out, g_str_sec_g0);
        return (char)strlen(out);
    case SHC_SECTION_G0_8:
        strcpy(out, "$G0$8");
        return (char)strlen(out);
    case SHC_SECTION_G1:
        COPY_GROUP_NAME(out, g_str_sec_g1);
        return (char)strlen(out);
    case SHC_SECTION_G1_8:
        strcpy(out, "$G1$8");
        return (char)strlen(out);
    }
#else
    if (sec->kind == SHC_SECTION_G0 || sec->kind == SHC_SECTION_G1) {
        if (sec->kind == SHC_SECTION_G0) {
            COPY_GROUP_NAME(out, g_str_sec_g0);
        } else {
            COPY_GROUP_NAME(out, g_str_sec_g1);
        }
        return (char)SHCASM_STRLEN(out);
    }
#endif
    switch (sec_kind) {
    case SHCASM_CODE:
        length = (char)SHCASM_STRLEN(g_request->sec_program);
        break;
    case SHCASM_CONST:
        length = (char)SHCASM_STRLEN(g_request->sec_const);
        break;
    case SHCASM_DATA:
        length = (char)SHCASM_STRLEN(g_request->sec_data);
        break;
    case SHCASM_BSS:
        length = (char)SHCASM_STRLEN(g_request->sec_bss);
        break;
#if !defined(_MSC_VER)
    // The original goes on with length unset for any other kind.
    default:
        out[0] = '\0';
        return 0;
#endif
    }
    length = (char)(sec->name_len + length);
    if (length > SHCASM_SECTION_NAME_SIZE - 1) {
        report_message_at_source_line(0, 0, SHCASM_MSG_SECTION_NAME_TOO_LONG, 0,
                                      0);
        g_max_error_severity = SHC_STAGE_STATUS_ERROR;
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5103)
        // VC4.1 builds R10's and R03's originals only through letter. Without
        // it, it stores the NUL before it reads the letter.
        {
            const char *letter = &g_str_pcdb[sec_kind];

            length = 1;
            out[0] = *letter;
        }
#else
        length = 1;
        out[0] = g_str_pcdb[sec_kind];
#endif
        out[1] = '\0';
    } else {
        switch (sec_kind) {
        case SHCASM_CODE:
            SHCASM_STRCPY(out, g_request->sec_program);
            break;
        case SHCASM_CONST:
            SHCASM_STRCPY(out, g_request->sec_const);
            break;
        case SHCASM_DATA:
            SHCASM_STRCPY(out, g_request->sec_data);
            break;
        case SHCASM_BSS:
            SHCASM_STRCPY(out, g_request->sec_bss);
            break;
        }
        if (sec->name_len != 0) {
            SHCASM_STRCAT(out, sec->name);
        }
    }
    return length;
}
