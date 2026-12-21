// Fill an operand and a label term, and number a new label.
#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"

void SHC_CDECL fill_ea(shcgen_ea *operand, unsigned char type, signed char base,
                       signed char index, signed char misc, int disp,
                       shcgen_label_ref *labels)
{
    zero_words(operand, (int)(sizeof(*operand) / 4));
    operand->type = type;
    operand->base = base;
    operand->index = index;
    operand->misc = misc;
    operand->disp = disp;
    operand->labels = labels;
}

void SHC_CDECL fill_label_ref(shcgen_label_ref *ref, short lab0, short lab1)
{
    ref->next = 0;
    ref->lab0 = lab0;
    ref->lab1 = lab1;
}

short SHC_CDECL make_new_label_number(void)
{
    g_request->label_count++;
    if (g_request->label_count > SHCGEN_LABEL_MAX) {
        report_stage_message(SHCGEN_MSG_TOO_MANY_SYMBOLS, 1, 0, 0, 0);
    }
    return (short)g_request->label_count;
}
