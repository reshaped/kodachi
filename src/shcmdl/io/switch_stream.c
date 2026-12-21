// The switch tables of the .swi file: read_switch_table reads a function's,
// and write_switch_tables appends the copies the inliner makes.
#include "shcmdl_driver.h"

void SHC_CDECL read_switch_table(int switch_no)
{
    int pos;
    short swno;
    char has_def;
    short def_lbl;
    short count;
    switch_table *tbl;
    switch_table *cur;

    def_lbl = 0;
#if defined(_MSC_VER)
    // find_switch_offset leaves pos unset for a switch the request doesn't
    // place, and the originals seek to it anyway. The native build fails with
    // SHC_MSG_READ_FAILED, before the table joins g_switch_tables.
    find_switch_offset(g_cmn_info, switch_no, &pos);
    stock_fseek((shc_file *)g_switch_file, pos, SEEK_SET);
#else
    if (!find_switch_offset(g_cmn_info, switch_no, &pos) || pos < 0 ||
        stock_fseek((shc_file *)g_switch_file, pos, SEEK_SET) != 0) {
        fatal_error(SHC_MSG_READ_FAILED);
        return;
    }
#endif
    tbl = (switch_table *)stock_calloc(1, sizeof(switch_table));
    if (tbl == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    if (g_switch_tables != 0) {
        cur = g_switch_tables;
        while (cur->next != 0) {
            cur = cur->next;
        }
        cur->next = tbl;
    } else {
        g_switch_tables = tbl;
    }
    read_or_fail(g_switch_file, (char *)&swno, 2);
    read_or_fail(g_switch_file, &has_def, 1);
    if (has_def != 0) {
        def_lbl = read_switch_short();
    }
    read_or_fail(g_switch_file, (char *)&count, 2);
    // The native build refuses a table that isn't switch_no's or has a
    // negative count. The originals take it as read.
#if !defined(_MSC_VER)
    if (swno != (short)switch_no || count < 0) {
        fatal_error(SHC_MSG_READ_FAILED);
        return;
    }
#endif
    if (count != 0) {
        read_switch_cases(tbl, count);
    }
    tbl->switch_no = swno;
    tbl->has_default = has_def;
    tbl->default_label = def_lbl;
    tbl->case_count = count;
}

void SHC_CDECL read_switch_cases(switch_table *tbl, short n)
{
    short i;
    int val;
    switch_case *cases;

    // VC4.1 builds the originals of R10 to R03 only with i cleared before the
    // allocation. From for (i = 0; ...), 47 or 48 of 119 bytes differ. VC6
    // builds the originals of R04 to R13 from either.
    i = 0;
    cases =
        (switch_case *)stock_calloc((unsigned int)(int)n, sizeof(switch_case));
    if (cases == 0) {
        fatal_error(SHC_MSG_MEMORY_OVERFLOW);
    }
    tbl->cases = cases;
    for (; i < n; i++) {
        read_or_fail(g_switch_file, (char *)&val, 4);
        cases[i].value = val;
        cases[i].label = read_switch_short();
    }
}

short SHC_CDECL read_switch_short(void)
{
    short val;

    read_or_fail(g_switch_file, (char *)&val, 2);
    return val;
}

void SHC_CDECL write_switch_cases(switch_table *tbl, short n)
{
    switch_case *c;
    short i;

    c = tbl->cases;
    for (i = 0; i < n; i++, c++) {
        write_symbol_bytes(g_switch_file, (const char *)&c->value, 4);
        write_symbol_bytes(g_switch_file, (const char *)&c->label, 2);
    }
}

switch_table *SHC_CDECL find_switch_table(short switch_no)
{
    switch_table *tbl;

    for (tbl = g_switch_tables; tbl != 0; tbl = tbl->next) {
        if (tbl->switch_no == switch_no) {
            break;
        }
    }
    return tbl;
}

void SHC_CDECL free_switch_tables(void)
{
    switch_table *tbl;
    switch_table *nxt;

    tbl = g_switch_tables;
    while (tbl != 0) {
        nxt = tbl->next;
        if (tbl->cases != 0) {
            stock_free(tbl->cases);
        }
        stock_free(tbl);
        tbl = nxt;
    }
    g_switch_tables = 0;
}

void SHC_CDECL write_switch_tables(void)
{
    switch_table *tbl;
    shc_cmn_switch *position;
    // The originals check neither the seek nor the offset. The native build
    // fails with SHC_MSG_WRITE_FAILED on a failed seek or an offset past
    // 0x7fffffff.
#if !defined(_MSC_VER)
    long offset;

    if (stock_fseek((shc_file *)g_switch_file, 0, SEEK_END) != 0) {
        fatal_error(SHC_MSG_WRITE_FAILED);
        return;
    }
#else
    stock_fseek((shc_file *)g_switch_file, 0, SEEK_END);
#endif
    for (tbl = g_switch_tables; tbl != 0; tbl = tbl->next) {
#if !defined(_MSC_VER)
        offset = stock_ftell((shc_file *)g_switch_file);
        if (offset < 0 || offset > 0x7fffffffL) {
            fatal_error(SHC_MSG_WRITE_FAILED);
            return;
        }
#endif
        position = (shc_cmn_switch *)stock_malloc(sizeof(shc_cmn_switch));
        if (position == 0) {
            fatal_error(SHC_MSG_MEMORY_OVERFLOW);
        }
        position->switch_id = tbl->switch_no;
#if !defined(_MSC_VER)
        position->file_offset = (int)offset;
        // write_cmn_switch_list writes label_id with the other fields. The
        // originals write what stock_malloc left there, and the native build
        // 0.
        position->label_id = 0;
#else
        position->file_offset = (int)stock_ftell((shc_file *)g_switch_file);
#endif
        position->next = g_cmn_info->switch_positions;
        g_cmn_info->switch_positions = position;
        write_symbol_bytes(g_switch_file, &tbl->switch_no, 2);
        write_symbol_bytes(g_switch_file, &tbl->has_default, 1);
        if (tbl->has_default != 0) {
            write_symbol_bytes(g_switch_file, &tbl->default_label, 2);
        }
        write_symbol_bytes(g_switch_file, &tbl->case_count, 2);
        if (tbl->case_count != 0) {
            write_switch_cases(tbl, tbl->case_count);
        }
    }
}
