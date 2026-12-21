#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"

void SHC_CDECL allocate_temp_frame_slot(shcgen_node *node, int size,
                                        shcgen_ea *out)
{
    int temp;
    int top;

    temp = size % 4;
    if (temp != 0) {
        size = size - temp + 4;
    }
    top = node->desc->frame_top - size;
    node->desc->frame_top = top;
    if (((g_max_temp_frame + (unsigned int)size) & 0x80000000U) != 0) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_FRAME_OVERFLOW);
    }
    if ((unsigned int)(g_frame_end - top) > g_max_temp_frame) {
        g_max_temp_frame = (unsigned int)(g_frame_end - top);
    }
    if (node->desc->frame_low > top) {
        node->desc->frame_low = top;
    }
    fill_ea(out, SHC_EA_DISP, SHCGEN_FRAME_BASE, -1, 0, top, 0);
}
