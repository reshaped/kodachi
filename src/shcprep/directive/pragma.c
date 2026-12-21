// #pragma dispatch, and the pragmas that list names.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_pragma_output.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

#include <ctype.h>

// Take a node from the free list for either a new bucket or the end of
// an existing hash chain. Only the former can start the .id table.
#define TAKE_ID(entry)                                                         \
    do {                                                                       \
        if (g_pragma_sym_count >= SHCPREP_PRAGMA_LAST_ID) {                    \
            emit_diag_by_file_name(g_cur_file_ctx->file_node->name,            \
                                   g_cur_file_ctx->line_no,                    \
                                   SHCPREP_MSG_ID_LIMIT, 0);                   \
            finish_and_exit(SHC_STAGE_STATUS_FATAL);                           \
        }                                                                      \
        (entry) = g_pragma_sym_free;                                           \
        if ((entry) == 0) {                                                    \
            alloc_pragma_sym_pool();                                           \
            if (g_pragma_sym_free == 0) {                                      \
                fatal_macro_error(SHC_MSG_MEMORY_OVERFLOW);                    \
            }                                                                  \
            (entry) = g_pragma_sym_free;                                       \
        }                                                                      \
    } while (0)

#define SET_SPELLING(entry, text, length)                                      \
    do {                                                                       \
        zero_dwords((entry), sizeof(*(entry)) / 4);                            \
        (entry)->bucket_next = 0;                                              \
        (entry)->name = (text);                                                \
        (entry)->name_len = (short)(length);                                   \
        (entry)->order_next = 0;                                               \
    } while (0)

void SHC_CDECL handle_pragma_directive(void)
{
    shcprep_token argument;
    shcprep_token keyword;
    int size;
    shcprep_asm_block *block;

    READ_RAW(keyword);
    if (keyword.keyc == SHCPREP_PRAGMA_KW_INTERRUPT) {
        parse_pragma_interrupt_list();
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_ASM) {
        READ_SPELLING(argument);
        if (argument.delc == SHCPREP_LPAREN) {
            if (parse_inlasm_size_arg(&size)) {
                // The '(' remains in argument and fails the newline
                // check as well.
                REPORT(SHCPREP_MSG_SYNTAX);
            } else {
                READ_SPELLING(argument);
            }
        } else {
            size = 0;
        }
        if (argument.sidc != SHCPREP_NEWLINE) {
            REPORT(SHCPREP_MSG_SYNTAX);
            ECHO_AND_ADVANCE();
            return;
        }
        if (g_cmn_info->code_mode == SHCPREP_OBJECT_CODE) {
            REPORT(SHCPREP_MSG_ASM_IN_OBJECT);
        } else {
            block = stock_malloc(sizeof(*block));
            CHECK_SPACE(block);
            if (g_asmb_head && g_asmb_tail) {
                g_asmb_tail->next = block;
                g_asmb_tail = block;
            } else {
                g_asmb_tail = block;
                g_asmb_head = block;
            }
            block->next = 0;
            block->file_no = (short)g_tok_file_id;
            block->line_no = (short)g_tok_line_no;
            block->list_no = (short)g_tok_list_no;
            buf_flush(g_asm_stream);
            block->body_offset = (int)stock_ftell(g_asm_stream->fp);
            block->declared_size = size;
            g_asmb_active = 1;
        }
        g_asmb_size_pos = 0;
        g_asmb_body_len = 0;
        ECHO_AND_ADVANCE();
        capture_pragma_block_body();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_ENDASM) {
        REPORT(SHCPREP_MSG_SYNTAX);
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_SECTION) {
        parse_pragma_section();
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_INLINE) {
        if (g_cmn_info->nestinline) {
            parse_pragma_inline_list();
        }
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_INLINE_ASM) {
        if (g_cmn_info->code_mode == SHCPREP_OBJECT_CODE) {
            REPORT(SHCPREP_MSG_INLINE_ASM_IN_OBJECT);
        } else {
            parse_pragma_inlasm_list();
        }
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_GBR_BASE) {
        parse_pragma_gbr_list(SHCPREP_GBR_BASE);
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_GBR_BASE1) {
        parse_pragma_gbr_list(SHCPREP_GBR_BASE1);
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_NOREGSAVE) {
        parse_pragma_attr_list(SHCPREP_ATTR_NOREGSAVE);
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_NOREGALLOC) {
        parse_pragma_attr_list(SHCPREP_ATTR_NOREGALLOC);
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_REGSAVE) {
        parse_pragma_attr_list(SHCPREP_ATTR_REGSAVE);
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_ABS16) {
        parse_pragma_abs16_list();
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_GLOBAL_REGISTER) {
        parse_pragma_global_register();
        ECHO_AND_ADVANCE();
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_ALIGNDATA8) {
#if SHC_RELEASE < 5103
        if (g_cmn_info->cpu == SHCPREP_CPU_SH4) {
            parse_pragma_aligndata8_list();
        }
#else
        parse_pragma_aligndata8_list();
#endif
        ECHO_AND_ADVANCE();
#if SHC_RELEASE >= 5101
    } else if (keyword.keyc == SHCPREP_PRAGMA_KW_ALIGNDATA32) {
#if SHC_RELEASE < 5103
        if (g_cmn_info->cpu == SHCPREP_CPU_SH4) {
            parse_pragma_aligndata32_list();
        }
#else
        parse_pragma_aligndata32_list();
#endif
        ECHO_AND_ADVANCE();
#endif
    } else {
        ECHO_AND_ADVANCE();
    }
}

void SHC_CDECL parse_pragma_section(void)
{
    unsigned char tag[2];
    short length;
    shcprep_token name;
    shcprep_token after;
    short bad_number;

    g_pragma_section_err = 0;
    READ_SPELLING(name);
    if (name.sidc != SHCPREP_NEWLINE) {
        bad_number = 0;
        if (name.conc == SHCPREP_CONST_INT &&
            (name.text[0] == '0' || !isdigit(name.text[name.len - 1]))) {
            bad_number = 1;
        }
        if ((name.conc == SHCPREP_CONST_INT && bad_number == 0 &&
             name.invalf == 0) ||
            IS_NAME(name)) {
            if (name.len <= SHCPREP_SECTION_NAME_LIMIT) {
                READ_SPELLING(after);
                if (after.sidc != SHCPREP_NEWLINE) {
                    REPORT(SHCPREP_MSG_SYNTAX);
                    g_pragma_section_err = 1;
                }
            } else {
                REPORT(SHCPREP_MSG_SECTION_NAME_TOO_LONG);
                g_pragma_section_err = 1;
            }
        } else {
            REPORT(SHCPREP_MSG_SYNTAX);
            g_pragma_section_err = 1;
        }
    } else {
        g_pragma_section_err = 1;
    }

    if (g_cmn_info->cpp_info->preprocessor == 0) {
        tag[0] = SHCPREP_PRAGMA_REC_TAG;
        tag[1] = SHCPREP_PRAGMA_REC_SECTION;
        buf_write(g_tkn_stream, tag, 1);
        buf_write(g_tkn_stream, tag + 1, 1);
        if (g_pragma_section_err == 1) {
            length = 0;
            buf_write(g_tkn_stream, &length, 2);
        } else {
            length = (short)name.len;
            buf_write(g_tkn_stream, &length, 2);
            buf_write(g_tkn_stream, name.text, length);
        }
    }
}

#define LIST_PARSER parse_pragma_gbr_list(short mode)
#define LIST_ENTRY shcprep_pragma_gbr
#define LIST_HEAD g_pragma_gbr_list
#define LIST_ID sym_id
#define LIST_ERROR SHCPREP_MSG_GBR_SYNTAX
#define SET_ATTRIBUTE(entry) ((entry)->mode = mode)
#define WRITE_LIST(head) emit_pragma_gbr_list((head), mode)
#include "pragma_names.inc"

#define LIST_PARSER parse_pragma_attr_list(signed char flag_bits)
#define LIST_ENTRY shcprep_pragma_attr
#define LIST_HEAD g_pragma_attr_list
#define LIST_ID sym_id
#define LIST_ERROR SHCPREP_MSG_ATTRIBUTE_SYNTAX
#define FUNCTION_LIST
#define ATTRIBUTE_LIST
#define SET_ATTRIBUTE(entry) ((entry)->attr |= (unsigned char)flag_bits)
#define WRITE_LIST(head) emit_pragma_attr_list((head), flag_bits)
#include "pragma_names.inc"

shcprep_pragma_attr *SHC_CDECL find_pragma_attr(const char *name, int len)
{
    shcprep_pragma_attr *entry;

    entry = g_pragma_attr_list;
    while (entry != 0) {
        if (len == entry->name_len &&
#if SHC_RELEASE >= 5031
            entry->parts.count == 1 &&
#endif
            stock_strncmp(name, entry->name, len) == 0) {
            break;
        }
        entry = entry->next;
    }
    return entry;
}

#define LIST_PARSER parse_pragma_abs16_list(void)
#define LIST_ENTRY shcprep_pragma_name
#define LIST_HEAD g_pragma_abs16_list
#define LIST_ID sym_id
#define ABS16_LIST
#define LIST_ERROR SHCPREP_MSG_ABS16_SYNTAX
#define WRITE_LIST(head) emit_pragma_abs16_list(head)
#include "pragma_names.inc"

#define REG_R8 8
#define REG_R15 15
#define REG_FR0 16
#define REG_FR4 20
#define REG_FR15 31
#define REG_DR0 32
#define REG_DR4 36
#define REG_DR14 46

signed char SHC_CDECL parse_pragma_register_name(char *name, int len)
{
    signed char row;
    signed char i;
    signed char code;
    signed char bit;

    code = -1;
    for (row = 0; g_reg_name_table[row].reg_code != -1; ++row) {
        if (len == g_reg_name_table[row].name_len) {
            for (i = 0; i < len; ++i) {
                if (name[i] != g_reg_name_table[row].name[i]) {
                    break;
                }
            }
            if (i == len) {
                code = g_reg_name_table[row].reg_code;
                break;
            }
        }
    }
    if (code == -1) {
        return code;
    }

    if (g_cmn_info->cpu == SHCPREP_CPU_SH4) {
        if (code > REG_DR14) {
            return -1;
        }
        if (g_cmn_info->fpu_precision == SHCPREP_PRECISION_SINGLE) {
            if (code >= REG_DR0 && code <= REG_DR14) {
                return -1;
            }
        } else if (g_cmn_info->fpu_precision == SHCPREP_PRECISION_DOUBLE) {
            if (code >= REG_FR0 && code <= REG_FR15) {
                return -1;
            }
        }

        // extra_reg counts argument registers from FR4. Even one such
        // register in a pair takes the entire DR out of consideration.
        if (code >= REG_DR0 &&
            code < REG_DR4 + (signed char)g_cmn_info->extra_reg) {
            return -1;
        }
        if (code >= REG_FR0) {
            if (code < REG_FR4 + (signed char)g_cmn_info->extra_reg) {
                return -1;
            }
        }
        if (code < REG_R8 || code == REG_R15) {
            return -1;
        }
#if SHC_RELEASE >= 5031
    } else if ((g_cmn_info->cpu == SHCPREP_CPU_SH2 &&
                (g_cmn_info->fpu_flags & SHC_FPU_PRESENT)) ||
               (g_cmn_info->cpu == SHCPREP_CPU_SH3 &&
                (g_cmn_info->fpu_flags & SHC_FPU_PRESENT))) {
#else
    } else if (g_cmn_info->cpu == SHCPREP_CPU_SH3 &&
               g_cmn_info->fpu_flags == SHCPREP_FPU_SH3E) {
#endif
        if (code > REG_FR15) {
            return -1;
        }
        if (code >= REG_FR0 &&
            code < REG_FR4 + (signed char)g_cmn_info->extra_reg) {
            return -1;
        }
        if (code < REG_R8 || code == REG_R15) {
            return -1;
        }
    } else if (code >= REG_R15 || code < REG_R8) {
        return -1;
    }

    if (code >= REG_DR0 && code <= REG_DR14) {
        bit = (signed char)(code - (REG_DR0 - REG_FR0));
        if ((g_cmn_info->global_reg_mask & (1U << bit)) ||
            (g_cmn_info->global_reg_mask & (1U << (bit + 1)))) {
            code = -1;
        } else {
            g_cmn_info->global_reg_mask |= 1U << bit;
            g_cmn_info->global_reg_mask |= 1U << (bit + 1);
        }
    } else {
        if (g_cmn_info->global_reg_mask & (1U << code)) {
            code = -1;
        } else {
            g_cmn_info->global_reg_mask |= 1U << code;
        }
    }
    return code;
}

void SHC_CDECL parse_pragma_global_register(void)
{
    shcprep_token delimiter;
    shcprep_token variable;
    shcprep_token reg;
    shcprep_global_register *head;
    short error;
    unsigned char closed;
    signed char code;
    shcprep_global_register *entry;
    shcprep_global_register *last;
    char *rejected;
    char *spelling;

    head = 0;
    error = 0;
    closed = 0;
    READ_VALUE(delimiter);
    if (delimiter.delc == SHCPREP_LPAREN) {
        READ_VALUE(variable);
        while (IS_NAME(variable)) {
            if (error) {
                break;
            }
#if SHC_RELEASE >= 5031
            // A qualified name needs the entry before the '='. The
            // original loses this entry when the pair fails.
            entry = stock_malloc(sizeof(*entry));
            CHECK_SPACE(entry);
            zero_dwords(entry, sizeof(*entry) / 4);
            spelling = alloc_aligned_copy(variable.len, variable.text);
            entry->parts.first_id =
                intern_pragma_sym_id(variable.hash, spelling, variable.len);
            entry->parts.count = 1;
            parse_pragma_parts(&entry->parts, &reg);
#else
            READ_VALUE(reg);
#endif
            if (reg.assc == SHCPREP_ASSIGN) {
                READ_VALUE(reg);
                if (!IS_NAME(reg)) {
                    REPORT(SHCPREP_MSG_REGISTER_SYNTAX);
                    error = 1;
                    DISCARD_STRING(reg);
                    continue;
                }

                code = parse_pragma_register_name(reg.text, reg.len);
                if (code == -1) {
                    // The original allocates just
                    // SHCPREP_REGISTER_NAME_ROOM bytes for the
                    // diagnostic's copy. A longer name overruns them.
                    rejected = stock_malloc(SHCPREP_REGISTER_NAME_ROOM);
                    CHECK_SPACE(rejected);
                    stock_strncpy(rejected, reg.text, reg.len);
                    rejected[reg.len] = '\0';
                    REPORT_WITH(SHCPREP_MSG_REGISTER_UNAVAILABLE, rejected);
                    stock_free(rejected);
                    error = 1;
                }
                if (error) {
                    continue;
                }
                READ_VALUE(delimiter);
                if (delimiter.delc != SHCPREP_RPAREN &&
                    delimiter.delc != SHCPREP_COMMA) {
                    REPORT(SHCPREP_MSG_REGISTER_SYNTAX);
                    error = 1;
                    DISCARD_STRING(delimiter);
                    continue;
                }
#if SHC_RELEASE < 5031
                entry = stock_malloc(sizeof(*entry));
                CHECK_SPACE(entry);
                zero_dwords(entry, sizeof(*entry) / 4);
                spelling = alloc_aligned_copy(variable.len, variable.text);
                entry->sym_id =
                    intern_pragma_sym_id(variable.hash, spelling, variable.len);
#endif
                entry->reg_code = code;
                APPEND_ENTRY(head, last, entry);
                READ_VALUE(variable);
                if (delimiter.delc == SHCPREP_RPAREN) {
                    closed = 1;
                    break;
                }
            } else {
                REPORT(SHCPREP_MSG_REGISTER_SYNTAX);
                error = 1;
                DISCARD_STRING(reg);
            }
        }
        if (error == 0 && (closed == 0 || variable.sidc != SHCPREP_NEWLINE)) {
            REPORT(SHCPREP_MSG_REGISTER_SYNTAX);
            error = 1;
            DISCARD_STRING(variable);
        }
    } else {
        REPORT(SHCPREP_MSG_REGISTER_SYNTAX);
        DISCARD_STRING(delimiter);
    }

    if (g_cmn_info->cpp_info->preprocessor == 0 && head && error == 0) {
        emit_pragma_global_registers(head);
    }
    last = head;
    while (last) {
        entry = last;
        last = last->next;
#if SHC_RELEASE >= 5031
        free_pragma_parts(entry->parts.head);
#endif
        stock_free(entry);
    }
}

#define ALIGNMENT_PARSER parse_pragma_aligndata8_list
#define ALIGNMENT_WRITER emit_pragma_aligndata8_list
#define ALIGNMENT_LIST g_pragma_aligndata8_list
#include "pragma_alignment.inc"

short SHC_CDECL intern_pragma_sym_id(int hash, char *name, int len)
{
    shcprep_id_node *entry;
    shcprep_id_node *last;

    if (g_pragma_sym_buckets[hash] == 0) {
        TAKE_ID(entry);
        if (g_id_list_head == 0) {
            // g_pragma_sym_free equals entry here. VC4.1 builds R26 to R03
            // only with the global read again. With entry, VC4.1 is 4 bytes
            // short. VC6 builds either.
            g_id_list_head = g_pragma_sym_free;
        }
        g_pragma_sym_free = g_pragma_sym_free->bucket_next;
        g_pragma_sym_buckets[hash] = entry;
        SET_SPELLING(entry, name, len);
        if (g_pragma_sym_count) {
            g_pragma_sym_tail->order_next = entry;
        }
        entry->sym_id = ++g_pragma_sym_count;
        g_pragma_sym_tail = entry;
    } else {
        entry = g_pragma_sym_buckets[hash];
        while (entry) {
            if (!compare_sized_strings(len, entry->name_len, name,
                                       entry->name)) {
                break;
            }
            last = entry;
            entry = entry->bucket_next;
        }
        if (entry == 0) {
            TAKE_ID(entry);
            g_pragma_sym_free = g_pragma_sym_free->bucket_next;
            last->bucket_next = entry;
            SET_SPELLING(entry, name, len);
            g_pragma_sym_tail->order_next = entry;
            entry->sym_id = ++g_pragma_sym_count;
            g_pragma_sym_tail = entry;
        }
    }
    return entry->sym_id;
}

void SHC_CDECL alloc_pragma_sym_pool(void)
{
    shcprep_id_node *entry;
    shcprep_id_node *previous;
    int i;

    entry = stock_calloc(SHCPREP_PRAGMA_IDS_PER_POOL, sizeof(*entry));
    g_pragma_sym_free = entry;
    if (entry) {
        for (i = 1; i < SHCPREP_PRAGMA_IDS_PER_POOL; ++i) {
            previous = entry++;
            previous->bucket_next = entry;
        }
        entry->bucket_next = 0;
    }
}
