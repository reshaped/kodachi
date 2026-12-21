// The predefined macros and the -define options.
#include "shc_cmn_options.h"
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_macro.h"
#include "shcprep_memory.h"
#include "shcprep_output.h"
#include "shcprep_pragma.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

// __LINE__ is right-justified, so it can start with blanks.
#define LINE_COLUMNS 5

void SHC_CDECL format_line_macro(char *dst)
{
    format_int_padded(g_cur_file_ctx->line_no, dst, LINE_COLUMNS);
    dst[LINE_COLUMNS] = '\0';
}

void SHC_CDECL format_file_macro(char *dst)
{
    int i;

    *dst++ = '"';
    for (i = 0; g_cur_file_ctx->file_node->name[i]; ++i) {
        if (g_cur_file_ctx->file_node->name[i] == '\\') {
            *dst++ = '\\';
        }
        *dst++ = g_cur_file_ctx->file_node->name[i];
    }
    *dst = '"';
    dst[1] = '\0';
}

// The request gives both macros a single "dd-Mmm-yyyy hh:mm:ss".
void SHC_CDECL format_date_macro(char *dst)
{
    int i;

    *dst++ = '"';
    for (i = 3; i < 6; ++i) {
        *dst++ = g_cmn_info->timestamp[i];
    }
    *dst++ = ' ';
    for (i = 0; i < 2; ++i) {
        *dst++ = g_cmn_info->timestamp[i];
    }
    *dst++ = ' ';
    for (i = 7; i < 11; ++i) {
        *dst++ = g_cmn_info->timestamp[i];
    }
    *dst = '"';
    dst[1] = '\0';
}

void SHC_CDECL format_time_macro(char *dst)
{
    int i;

    *dst++ = '"';
    for (i = 12; i < 20; ++i) {
        *dst++ = g_cmn_info->timestamp[i];
    }
    *dst = '"';
    dst[1] = '\0';
}

void SHC_CDECL format_stdc_macro(char *dst)
{
    *dst++ = '1';
    *dst = '\0';
}

void SHC_CDECL format_cplusplus_macro(char *dst)
{
    *dst++ = '1';
    *dst = '\0';
}

void SHC_CDECL init_predefined_macros(void)
{
    int i;
    int hash;
    shc_cmn_str_node *option;
    shcprep_symbol *macro;
    shcprep_symbol *old;
    char *builtin;
    char *name;
    shcprep_predef_xref *last;
    shcprep_predef_xref *first;
    shcprep_predef_xref *use;
    char *scan;
    char *text;
    // From R31 on, count first holds the index of the last built-in macro
    // to install. VC4.1 builds R32's original, which R01 and R03 share, only
    // with that index and a name's length in this one local. Given a local
    // of its own, the index moves from EBX to EDI. The cursor into
    // g_predef_macros then moves from ESI to EBX, and len from EDI to ESI.
    // No place for that local, and no number of unused names above the
    // function, undoes that.
    int count;
    int len;
    unsigned char reserved;

    g_macro_tok = &g_macro_exp_tok_buf;
#if SHC_RELEASE >= 5031
    if (SHC_CMN_IS_CPP(g_cmn_info)) {
        count = SHCPREP_PREDEF_CPLUSPLUS;
    } else {
        count = SHCPREP_PREDEF_STDC;
    }
    for (i = 0; i <= count; ++i) {
#else
    for (i = 0; i <= SHCPREP_PREDEF_CPLUSPLUS; ++i) {
#endif
        len = g_predef_macros[i].len;
        builtin = alloc_aligned_copy(len, g_predef_macros[i].name);
        macro = insert_symbol(hash_identifier(builtin, len), SHCPREP_SYM_MACRO,
                              builtin, len, 0);
        macro->subkind = SHCPREP_MACRO_PREDEFINED;
        macro->body = g_predef_macros[i].name;
        macro->body_len = (short)len;
        macro->param_cnt = 0;
    }

    last = 0;
    first = 0;
    for (option = g_cmn_info->macro_options; option; option = option->next) {
        scan = option->str;
        count = 0;
        while (*scan && *scan != '=') {
            ++scan;
            ++count;
        }
        if (count == 0) {
            continue;
        }
        if (count > SHCPREP_MACRO_NAME_LIMIT) {
            count = SHCPREP_MACRO_NAME_LIMIT;
        }
        hash = hash_identifier(option->str, count);
        old = lookup_symbol(hash, SHCPREP_SYM_BOTH, option->str, count, 0);
        reserved = 0;
        if (old) {
            if (old->kind == SHCPREP_SYM_MACRO) {
                if (old->subkind == SHCPREP_MACRO_PREDEFINED) {
                    emit_diag_by_file_name(g_str_empty, 0,
                                           SHCPREP_MSG_RESERVED_MACRO, 0);
                    reserved = 1;
                }
            } else if (old->dir_op == SHCPREP_DIR_DEFINED) {
                emit_diag_by_file_name(g_str_empty, 0,
                                       SHCPREP_MSG_RESERVED_MACRO, 0);
                reserved = 1;
            }
        }
        if (reserved) {
            continue;
        }

        // text holds the name until name takes it. Then text holds the value.
        // Using name from the start leaves VC4.1 2 bytes short in R26 to R03.
        // VC6 is 10 bytes longer in R04 to R13.
        text = alloc_aligned_copy(count, option->str);
        macro = insert_symbol(hash_identifier(text, count), SHCPREP_SYM_MACRO,
                              text, count, 0);
        name = text;
        if (*scan == '=') {
            ++scan;
            len = 0;
            text = scan;
            while (*scan) {
                ++scan;
                ++len;
            }
            if (len) {
                macro->subkind = SHCPREP_MACRO_OBJECT;
                macro->body = stock_malloc(len + 1);
                if (macro->body == 0) {
                    emit_diag_by_file_name(g_str_empty, 0,
                                           SHC_MSG_MEMORY_OVERFLOW, 0);
                    finish_and_exit(SHC_STAGE_STATUS_FATAL);
                }
                strcpy(macro->body, text);
            } else {
                macro->subkind = SHCPREP_MACRO_EMPTY;
                macro->body = 0;
            }
            macro->body_len = (short)len;
        } else {
            macro->subkind = SHCPREP_MACRO_EMPTY;
            macro->body = 0;
            macro->body_len = 0;
        }
        macro->param_cnt = 0;

        if (g_cmn_info->cpp_info->browser) {
            use = find_predef_xref_node(first, count, name);
            if (use) {
                use->sym = macro;
            } else {
                use = stock_malloc(sizeof(*use));
                if (use == 0) {
                    emit_diag_by_file_name(g_str_empty, 0,
                                           SHC_MSG_MEMORY_OVERFLOW, 0);
                    finish_and_exit(SHC_STAGE_STATUS_FATAL);
                }
                zero_dwords(use, sizeof(*use) / 4);
                use->next = 0;
                use->name_len = (short)count;
                use->name = name;
                use->sym = macro;
                if (first == 0) {
                    first = use;
                } else {
                    last->next = use;
                }
                last = use;
            }
        }
    }
    if (g_cmn_info->cpp_info->browser) {
        emit_predef_macro_xrefs(first);
    }
}

shcprep_predef_xref *SHC_CDECL find_predef_xref_node(shcprep_predef_xref *head,
                                                     int len, const char *name)
{
    shcprep_predef_xref *node;

    for (node = head; node != 0; node = node->next) {
        if (len == node->name_len &&
            stock_strncmp(name, node->name, (unsigned int)len) == 0) {
            break;
        }
    }
    return node;
}

void SHC_CDECL emit_predef_macro_xrefs(shcprep_predef_xref *node)
{
#if SHC_VC4 && SHC_RELEASE == 5103
    // VC4.1 builds R03's original only with value declared first. It then
    // loads both lengths again for the rec_len sum. With record first,
    // which R26 to R01 need, it adds the name length to the value length
    // still in AX.
    shcprep_xref_value value;
    shcprep_xref_node record;
#else
    shcprep_xref_node record;
    shcprep_xref_value value;
#endif
    shcprep_predef_xref *next;

    while (node != 0) {
        zero_dwords(&record, sizeof(record) / 4);
        zero_dwords(&value, sizeof(value) / 4);
        next = node->next;
        record.next = 0;
        record.name_len = node->name_len;
        record.name = node->name;
        record.flags = SHCPREP_XREF_KIND_PREDEFINED;
        record.extra.value = &value;
        value.len = node->sym->body_len;
        value.text = node->sym->body;
        // A predefined value adds a 2-byte length and its text.
        record.rec_len =
            (short)(record.name_len + value.len + SHCPREP_XREF_FIELD_BYTES + 2);
        write_xref_symbol_list(&record);
        stock_free(node);
        node = next;
    }
}
