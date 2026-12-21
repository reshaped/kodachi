// The epilogue builder installs freshly allocated operands in empty slots.
#include "shcpep_alloc.h"
#include "shcpep_copy.h"

void SHC_CDECL fill_psd_record(shcpep_psd *rec, int op, int flg, int misc,
                               int tmp, int sp_travel, int expno, short filno,
                               unsigned short linno, shcpep_ea *ea1,
                               shcpep_ea *ea2)
{
    rec->op = (unsigned char)op;
    rec->flg = (unsigned char)flg;
    rec->misc = (unsigned char)misc;
    rec->tmp = (unsigned char)tmp;
    rec->sp_travel = sp_travel;
    rec->expno = expno;
    rec->filno = filno;
    rec->linno = linno;
    rec->u1.ea1 = ea1;
    rec->u2.ea2 = ea2;
}

shcpep_ea *SHC_CDECL new_ea_operand(int mode, int base, int index, int disp,
                                    shcpep_label_ref *labels)
{
    shcpep_ea *operand;

    operand = alloc_zeroed_flushing_blocks(sizeof(*operand));
    operand->mode = (char)mode;
    operand->base = (signed char)base;
    operand->index = (signed char)index;
    operand->disp = disp;
    operand->labels = labels;
    return operand;
}
