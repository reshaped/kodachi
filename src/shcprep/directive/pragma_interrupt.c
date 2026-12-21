// #pragma interrupt: its list of functions and their sp and tn options.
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

#define OPTION_LEN 2

short SHC_CDECL parse_interrupt_opt_kw(shcprep_token *tok)
{
    short option;

    option = 0;
    if (IS_NAME(*tok) && tok->len == OPTION_LEN) {
        if (!stock_strncmp(tok->text, g_str_sp, OPTION_LEN)) {
            option = SHCPREP_INTR_SP;
        } else if (!stock_strncmp(tok->text, g_str_tn, OPTION_LEN)) {
            option = SHCPREP_INTR_TN;
        }
    }
    return option;
}

#define BAD_OPTION()                                                           \
    (REPORT(SHCPREP_MSG_INTERRUPT_SYNTAX), error = SHCPREP_INTR_ERR_SYNTAX)

short SHC_CDECL parse_interrupt_opts(shcprep_pragma_interrupt *node)
{
    shcprep_token keyword;
    shcprep_token token;
    shcprep_token value;
    SHCPREP_LINE_BUFFER(text);
    char *out;
    char *scan;
    char *spelling;
    short id;
    short error;
    short option;

    SHCPREP_ACQUIRE_LINE(text);
    out = text;
    error = 0;
    READ_RAW(keyword);
    option = parse_interrupt_opt_kw(&keyword);
    if (option) {
        while (option) {
            if (error) {
                break;
            }
            READ_SPELLING(token);
            if (token.assc == SHCPREP_ASSIGN) {
                READ_SPELLING(token);
                while (token.sidc != SHCPREP_NEWLINE &&
                       token.sidc != SHCPREP_EOF &&
                       token.delc != SHCPREP_RPAREN &&
                       token.delc != SHCPREP_COMMA) {
                    COPY_OPTION_TOKEN(out, token);
                }
                if (token.delc == SHCPREP_COMMA ||
                    token.delc == SHCPREP_RPAREN) {
                    // out starts again at text before its next use. VC4.1
                    // builds R26 to R03 only with the increment, an INC ESI.
                    // VC6 builds either.
                    *out++ = '\n';
                    scan = text;
                    READ_OPTION(scan, value);

                    if (option == SHCPREP_INTR_TN &&
                        (node->flags & SHCPREP_INTR_TN) == 0) {
                        if (value.conc == SHCPREP_CONST_INT &&
                            value.invalf == 0) {
                            node->tn_val = value.int_val;
                            READ_OPTION(scan, value);
                            if ((unsigned int)node->tn_val > SHCPREP_TN_MAX) {
                                REPORT(SHCPREP_MSG_TN_RANGE);
                                error = SHCPREP_INTR_ERR_TN_RANGE;
                            } else if (value.sidc != SHCPREP_NEWLINE) {
                                BAD_OPTION();
                            } else {
                                node->flags |= (unsigned char)option;
                            }
                        } else {
                            BAD_OPTION();
                        }
                    } else if (option == SHCPREP_INTR_SP &&
                               (node->flags & SHCPREP_INTR_SP) == 0) {
                        if (value.conc == SHCPREP_CONST_INT &&
                            value.invalf == 0) {
                            node->sp.int_val = value.int_val;
                            READ_OPTION(scan, value);
                            if (value.sidc != SHCPREP_NEWLINE) {
                                BAD_OPTION();
                            } else {
                                node->flags |= (unsigned char)option;
                            }
                        } else if (value.varc == SHCPREP_WORD_IDENT ||
                                   value.othc == SHCPREP_AMPERSAND) {
                            option |= SHCPREP_INTR_SP_SYMBOL;
                            if (value.othc == SHCPREP_AMPERSAND) {
                                READ_OPTION(scan, value);
                                option |= SHCPREP_INTR_SP_ADDRESS;
                            }
                            if (value.varc == SHCPREP_WORD_IDENT) {
                                spelling =
                                    alloc_aligned_copy(value.len, value.text);
                                id = intern_pragma_sym_id(value.hash, spelling,
                                                          value.len);
                                // A symbol commits its flags before the
                                // trailing-token check. An integer waits.
                                node->flags |= (unsigned char)option;
                                node->sp.sym_id = id;
                                READ_OPTION(scan, value);
                                if (value.sidc != SHCPREP_NEWLINE) {
                                    BAD_OPTION();
                                }
                            } else {
                                BAD_OPTION();
                            }
                        } else {
                            BAD_OPTION();
                        }
                    } else {
                        REPORT(SHCPREP_MSG_REPEATED_OPTION);
                        error = SHCPREP_INTR_ERR_REPEATED;
                    }
                } else {
                    BAD_OPTION();
                }

                option = 0;
                if (error == 0 && token.delc == SHCPREP_COMMA) {
                    out = text;
                    READ_SPELLING(keyword);
                    option = parse_interrupt_opt_kw(&keyword);
                    if (option == 0) {
                        BAD_OPTION();
                    }
                }
            } else {
                BAD_OPTION();
            }
        }
        if (error == 0 && token.delc != SHCPREP_RPAREN) {
            BAD_OPTION();
        }
    } else {
        BAD_OPTION();
    }
    SHCPREP_RELEASE_LINE(text);
    return error;
}

void SHC_CDECL parse_pragma_interrupt_list(void)
{
    shcprep_token delimiter;
    shcprep_token name;
    short error;
    shcprep_pragma_interrupt *entry;
    char *spelling;
    shcprep_pragma_interrupt *previous;

    FIND_LAST(previous, g_pragma_interrupt_list);
    error = 0;
    READ_VALUE(delimiter);
    if (delimiter.delc == SHCPREP_LPAREN) {
        READ_VALUE(name);
        while (IS_NAME(name) && error == 0) {
#if SHC_RELEASE < 5031
            if (find_pragma_inlasm(name.text, name.len)) {
                REPORT(SHCPREP_MSG_INLINE_ASM_CONFLICT);
                error = SHCPREP_INTR_ERR_INLASM;
                continue;
            }
#endif
            entry = stock_malloc(sizeof(*entry));
            CHECK_SPACE(entry);
            zero_dwords(entry, sizeof(*entry) / 4);
            entry->name = stock_malloc(name.len + 1);
            CHECK_SPACE(entry->name);
            entry->name_len = (short)name.len;
            stock_strncpy(entry->name, name.text, entry->name_len);
            entry->name[entry->name_len] = '\0';
            spelling = alloc_aligned_copy(name.len, name.text);
#if SHC_RELEASE >= 5031
            entry->parts.first_id =
                intern_pragma_sym_id(name.hash, spelling, name.len);
            entry->parts.count = 1;
            parse_pragma_parts(&entry->parts, &delimiter);
            if (entry->parts.count == 1 &&
                find_pragma_inlasm(name.text, name.len)) {
                REPORT(SHCPREP_MSG_INLINE_ASM_CONFLICT);
                error = SHCPREP_INTR_ERR_INLASM;
                stock_free(entry->name);
                stock_free(entry);
                continue;
            }
#else
            entry->sym_id = intern_pragma_sym_id(name.hash, spelling, name.len);
            READ_VALUE(delimiter);
#endif
            if (delimiter.delc == SHCPREP_LPAREN) {
                error = parse_interrupt_opts(entry);
                if (error) {
                    if (error == SHCPREP_INTR_ERR_REPEATED) {
                        append_pragma_interrupt(entry);
                    } else {
                        stock_free(entry->name);
#if SHC_RELEASE >= 5031
                        free_pragma_parts(entry->parts.head);
#endif
                        stock_free(entry);
                    }
                } else {
                    READ_VALUE(delimiter);
                }
            }

            if (error == 0) {
                if (delimiter.delc == SHCPREP_RPAREN ||
                    delimiter.delc == SHCPREP_COMMA) {
                    READ_VALUE(name);
                    append_pragma_interrupt(entry);
                } else {
                    REPORT(SHCPREP_MSG_INTERRUPT_SYNTAX);
                    stock_free(entry->name);
#if SHC_RELEASE >= 5031
                    free_pragma_parts(entry->parts.head);
#endif
                    stock_free(entry);
                    error = SHCPREP_INTR_ERR_SYNTAX;
                    DISCARD_STRING(delimiter);
                }
            }
        }
        if (error == 0 && name.sidc != SHCPREP_NEWLINE) {
            REPORT(SHCPREP_MSG_INTERRUPT_SYNTAX);
            error = SHCPREP_INTR_ERR_SYNTAX;
            DISCARD_STRING(name);
        }
    } else {
        REPORT(SHCPREP_MSG_INTERRUPT_SYNTAX);
        error = SHCPREP_INTR_ERR_SYNTAX;
        DISCARD_STRING(delimiter);
    }

    if (g_cmn_info->cpp_info->preprocessor == 0 &&
        error != SHCPREP_INTR_ERR_SYNTAX) {
        if (previous == 0) {
            emit_pragma_interrupt_list(g_pragma_interrupt_list);
        } else {
            emit_pragma_interrupt_list(previous->next);
        }
    }
}

shcprep_pragma_interrupt *SHC_CDECL find_pragma_interrupt(const char *name,
                                                          int len)
{
    shcprep_pragma_interrupt *entry;

    entry = g_pragma_interrupt_list;
    while (entry != 0) {
        // VC6 builds R04 to R13 only with len on the left. With name_len
        // first, it swaps the operands of the CMP.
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

void SHC_CDECL append_pragma_interrupt(shcprep_pragma_interrupt *node)
{
    shcprep_pragma_interrupt *last;

    if (g_pragma_interrupt_list == 0) {
        g_pragma_interrupt_list = node;
        return;
    }
    last = g_pragma_interrupt_list;
    while (last->next != 0) {
        last = last->next;
    }
    last->next = node;
}
