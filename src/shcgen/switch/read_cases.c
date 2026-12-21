// A switch's cases, from the switch file.
#include "shcgen_crt.h"
#include "shcgen_io.h"
#include "shcgen_request.h"
#include "shcgen_switch.h"

// Read the next bytes of the switch file into dst, or end the run.
#define READ_SWI_FIELD(dst, bytes)                                             \
    do {                                                                       \
        nread = read_file_bytes(g_swi_file, (dst), (bytes));                   \
        if (nread < (bytes)) {                                                 \
            if (nread == -1) {                                                 \
                report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);      \
            } else {                                                           \
                report_stage_message(SHCGEN_MSG_SHORT_SWITCH, 1, 0, 0, 0);     \
            }                                                                  \
        }                                                                      \
    } while (0)

void SHC_CDECL read_switch_case_table(shcgen_node *sw)
{
    short case_label;
    unsigned char buf[8];
    int swi_offset;
    int case_value;
    int nread;
    shcgen_switch_case *case_rec;
    int i;

    g_switch_min_case = 0;
    g_switch_max_case = 0;
    g_switch_cases = 0;
#if SHC_RELEASE >= 5103
    g_switch_case_order = 0;
#endif
    if (find_switch_offset(g_request, sw->symx, &swi_offset) == 0) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_MISSING_SWITCH);
    }
    stock_fseek(g_swi_file, swi_offset, SEEK_SET);
    READ_SWI_FIELD(buf, 2); // The table's number, which swi_offset chose.
    READ_SWI_FIELD(buf, 1); // Whether a default label follows.
    if (buf[0] != 0) {
        READ_SWI_FIELD(buf, 2);
        ((unsigned char *)&g_switch_default_label)[0] = buf[0];
        ((unsigned char *)&g_switch_default_label)[1] = buf[1];
        g_switch_default_label =
            (short)(g_switch_default_label + (short)g_request->symbol_count +
                    SHCGEN_SYMBOL_BIAS);
    } else {
        g_switch_default_label = 0;
    }
    READ_SWI_FIELD(buf, 2);
    ((unsigned char *)&g_switch_case_count)[0] = buf[0];
    ((unsigned char *)&g_switch_case_count)[1] = buf[1];
    if (g_switch_case_count != 0) {
        g_switch_cases = (shcgen_switch_case *)stock_malloc(
            (unsigned int)g_switch_case_count * sizeof *g_switch_cases);
        if (g_switch_cases != 0) {
            g_switch_min_case = 0x7fffffff;
            g_switch_max_case = (int)0x80000000U;
            case_rec = g_switch_cases;
            for (i = 0; i < (int)g_switch_case_count; i++, case_rec++) {
                READ_SWI_FIELD(&case_value, 4);
                case_rec->value = case_value;
                READ_SWI_FIELD(&case_label, 2);
                case_rec->label = (short)((short)g_request->symbol_count +
                                          case_label + SHCGEN_SYMBOL_BIAS);
                if (g_switch_min_case > case_rec->value) {
                    g_switch_min_case = case_rec->value;
                }
                if (g_switch_max_case < case_rec->value) {
                    g_switch_max_case = case_rec->value;
                }
            }
        } else {
            report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
        }
#if SHC_RELEASE >= 5103
        g_switch_case_order = (short *)stock_malloc(
            (unsigned int)g_switch_case_count * sizeof *g_switch_case_order);
        order_switch_cases_by_label();
#endif
    }
}

#if SHC_RELEASE >= 5103

void SHC_CDECL order_switch_cases_by_label(void)
{
    short i;
    short j;
    short previous_label;
    short selected_index;
    short next_label;
    short label;

    SHCGEN_HOST_INIT(selected_index, 0);
    previous_label = -1;
    for (i = 0; i < g_switch_case_count;) {
        for (j = 0, next_label = 0; j < g_switch_case_count; j++) {
            label = g_switch_cases[j].label;
            if (previous_label < label) {
                // VC6 builds the originals only with these two updates in
                // separate branches.
                if (next_label == 0) {
                    next_label = label;
                    selected_index = j;
                } else if (next_label > label) {
                    next_label = label;
                    selected_index = j;
                }
            }
        }
        previous_label = next_label;
        // VC4.1 builds R03 only with i counted on before the store. From the
        // plain store the function has 123 bytes for 124.
#if SHC_VC4
        {
            int at = i++;

            g_switch_case_order[at] = selected_index;
        }
#else
        g_switch_case_order[i++] = selected_index;
#endif
    }
}
#endif
