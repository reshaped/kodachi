// A switch's dispatch as a jump table.
#include "shcgen_psd.h"
#include "shcgen_switch.h"

unsigned short SHC_CDECL emit_switch_jump_table(unsigned int serial,
                                                shcgen_node *sw)
{
    int value;
    shcgen_switch_case *cur_case;
    shcgen_switch_case *prev_case;
    short remaining;

    fill_casejmp_record(&g_psd_scratch, SHC_OP_CASEJMP, SHC_SIZE_LONG, 0,
                        serial, sw->symx, g_switch_default_label,
                        g_switch_min_case,
                        g_switch_max_case - g_switch_min_case + 1);
    emit_psd_record(&g_psd_scratch, 0);
    fill_case_table_record(&g_psd_scratch, SHC_OP_CTBL,
                           (short)(g_switch_max_case - g_switch_min_case + 1),
                           g_break_label);
    emit_psd_record(&g_psd_scratch, 0);
    prev_case = g_switch_cases;
    cur_case = prev_case;
    remaining = g_switch_case_count;
    while (remaining != 0) {
#if !defined(_MSC_VER)
        // The original runs this loop before the first case too, where it
        // writes nothing, but for a single case of INT_MAX. There
        // prev_case->value + 1 wraps to INT_MIN.
        if (prev_case != cur_case)
#endif
        {
            for (value = prev_case->value + 1; value < cur_case->value;
                 value++) {
                fill_case_table_record(&g_psd_scratch, SHC_OP_CENT, 0,
                                       g_switch_default_label);
                emit_psd_record(&g_psd_scratch, 0);
            }
        }
        fill_case_table_record(&g_psd_scratch, SHC_OP_CENT, 0, cur_case->label);
        emit_psd_record(&g_psd_scratch, 0);
        remaining--;
        prev_case = cur_case;
        cur_case++;
    }
    return SHCGEN_SWITCH_REGS;
}
