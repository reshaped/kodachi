// Store each option's value through its action's target_slot.
#include "shcprm_io.h"
#include "shcprm_options.h"

void SHC_CDECL set_or_clear_list_flag(const shcprm_opt_action *spec, int level,
                                      int row)
{
    if (level == SHCPRM_LEVEL_SUBOPTION) {
        if (spec->target_size == 2) {
            if (row % 2 != 0) {
                *(unsigned short *)(*spec->target_slot) &= g_show_bitmasks[row];
            } else {
                *(unsigned short *)(*spec->target_slot) |= g_show_bitmasks[row];
            }
        } else {
            report_message(SHCPRM_MSG_BAD_FLAG_ACTION);
        }
    } else if (level == SHCPRM_LEVEL_VALUE) {
        *(int *)(*spec->target_slot) = (int)g_tok.parsed_num;
    } else {
        report_message(SHCPRM_MSG_BAD_FLAG_ACTION);
    }
}

void SHC_CDECL store_parsed_number(const shcprm_opt_action *spec, int level,
                                   int row)
{
    (void)level;
    (void)row;
    if (spec->target_size == 4) {
        *(int *)(*spec->target_slot) = (int)g_tok.parsed_num;
    } else if (spec->target_size == 2) {
        *(short *)(*spec->target_slot) = (short)g_tok.parsed_num;
    } else {
        *(unsigned char *)(*spec->target_slot) =
            (unsigned char)g_tok.parsed_num;
    }
}

void SHC_CDECL store_fixed_option_value(const shcprm_opt_action *spec,
                                        int level, int row)
{
    (void)level;
    (void)row;
    if (spec->target_size == 4) {
        *(int *)(*spec->target_slot) = (int)spec->fixed_value;
    } else if (spec->target_size == 2) {
        *(short *)(*spec->target_slot) = spec->fixed_value;
    } else {
        *(unsigned char *)(*spec->target_slot) =
            (unsigned char)spec->fixed_value;
    }
}

void SHC_CDECL store_string_option(const shcprm_opt_action *spec, int level,
                                   int row)
{
    (void)level;
    (void)row;
    if (*(char **)(*spec->target_slot) != 0) {
        stock_free(*(char **)(*spec->target_slot));
    }
    *(char **)(*spec->target_slot) = dup_string_n(g_tok.cur, 0);
}

void SHC_CDECL insert_include_dir(const shcprm_opt_action *spec, int level,
                                  int row)
{
    shcprm_include_dir *prev;
    shcprm_include_dir *cur;
    shcprm_include_dir *node;
    int len;

    (void)level;
    (void)row;
    cur = *(shcprm_include_dir **)(*spec->target_slot);
    prev = 0;
    while (cur != 0 && cur->next != 0 &&
           cur->origin == SHCPRM_ORIGIN_COMMAND_LINE) {
        prev = cur;
        cur = cur->next;
    }
    node = (shcprm_include_dir *)alloc_zeroed_or_fatal(
        (int)sizeof(shcprm_include_dir));
    node->origin = SHCPRM_ORIGIN_COMMAND_LINE;
    if (cur != 0) {
        if (prev != 0) {
            prev->next = node;
        } else {
            *(shcprm_include_dir **)(*spec->target_slot) = node;
        }
        node->next = cur;
    } else {
        *(shcprm_include_dir **)(*spec->target_slot) = node;
    }
    len = (int)strlen(g_tok.cur);
    // For an empty name or a lone backslash, the original reads before
    // g_tok.cur. The native build takes the byte there as a NUL.
#if defined(_MSC_VER)
    if (g_tok.cur[len - 1] == '\\' && g_tok.cur[len - 2] != '\0' &&
#else
    if (len >= 2 && g_tok.cur[len - 1] == '\\' && g_tok.cur[len - 2] != '\0' &&
#endif
        (g_mbctype[(unsigned char)g_tok.cur[len - 2] + 1] & SHCPRM_MBCS_LEAD) ==
            0) {
        node->str = dup_string_n(g_tok.cur, 0);
    } else {
        node->str = dup_string_n(g_tok.cur, len + 1);
        strcat(node->str, g_str_backslash);
    }
}

void SHC_CDECL append_preinclude(const shcprm_opt_action *spec, int level,
                                 int row)
{
    shc_cmn_sized_str *cur;
    shc_cmn_sized_str *tail;
    shc_cmn_sized_str *node;

    (void)level;
    (void)row;
    cur = *(shc_cmn_sized_str **)(*spec->target_slot);
    // tail keeps this value only where cur is 0. VC4.1 and VC6 build the
    // originals only with tail set from cur here. With tail = 0, each
    // compiler clears a register in place of the copy.
    tail = cur;
    while (cur != 0) {
        tail = cur;
        cur = cur->next;
    }
    node = (shc_cmn_sized_str *)alloc_zeroed_or_fatal(
        (int)sizeof(shc_cmn_sized_str));
    if (tail != 0) {
        tail->next = node;
    } else {
        *(shc_cmn_sized_str **)(*spec->target_slot) = node;
    }
    if (g_tok.len > SHCPRM_PATH_LIMIT) {
        report_message(SHC_MSG_INVALID_PARAM);
    }
    node->str = dup_string_n(g_tok.cur, 0);
    node->len = (short)strlen(node->str);
    node->next = 0;
}

void SHC_CDECL append_define(const shcprm_opt_action *spec, int level, int row)
{
    shc_cmn_str_node *cur;

    (void)level;
    (void)row;
    cur = *(shc_cmn_str_node **)(*spec->target_slot);
    while (cur != 0 && cur->next != 0) {
        cur = cur->next;
    }
    if (cur != 0) {
        cur->next = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        cur = cur->next;
    } else {
        cur = (shc_cmn_str_node *)alloc_zeroed_or_fatal(
            (int)sizeof(shc_cmn_str_node));
        *(shc_cmn_str_node **)(*spec->target_slot) = cur;
    }
    cur->str = dup_string_n(g_tok.cur, 0);
}

// The bytes append_define_value's copy of a macro has for the "=" before
// its value, and a spare byte.
#define SHCPRM_EQ_ROOM 2

void SHC_CDECL append_define_value(const shcprm_opt_action *spec, int level,
                                   int row)
{
    shc_cmn_str_node *cur;
    char *old_text;

    (void)level;
    (void)row;
    if (*spec->target_slot == 0) {
        report_message(SHCPRM_MSG_BAD_OPTION_ENTRY);
    }
    cur = *(shc_cmn_str_node **)(*spec->target_slot);
    while (cur->next != 0) {
        cur = cur->next;
    }
    old_text = cur->str;
    cur->str = dup_string_n(old_text,
                            (int)strlen(old_text) + g_tok.len + SHCPRM_EQ_ROOM);
    strcat(cur->str, g_str_eq);
    strcat(cur->str, g_tok.cur);
    stock_free(old_text);
}
