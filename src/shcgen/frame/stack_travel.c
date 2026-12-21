#include "shcgen_frame.h"
#include "shcgen_io.h"

void SHC_CDECL update_stack_travel(int explicit_delta, int delta,
                                   shcgen_psd *rec)
{
    int nbytes;
    shcgen_ea *opnd;
    unsigned int travel;

    SHCGEN_HOST_INIT(nbytes, 0);
    // The sums run unsigned, so that the native build wraps as the originals
    // do where g_sptravel overflows.
    if (explicit_delta != 0) {
        g_sptravel += (unsigned int)delta;
    } else if (rec->op == SHC_OP_ADD &&
               (rec->first.operand->type & SHC_EA_MODE_MASK) ==
                   SHC_EA_IMMEDIATE &&
               (rec->second.operand->type & SHC_EA_MODE_MASK) == SHC_EA_REG &&
               rec->second.operand->base == SHC_REG_SP) {
        g_sptravel -= (unsigned int)rec->first.operand->disp;
    } else {
        // nbytes is the bytes a push or pop of the record's size moves. A
        // record of SHCGEN_SIZE_DOUBLE sets none, and must not push or pop
        // through R15. The originals would move g_sptravel by whatever nbytes
        // held, and the native build moves it by 0.
        if ((rec->flg & SHC_SIZE_MASK) == SHC_SIZE_BYTE) {
            nbytes = 1;
        } else if ((rec->flg & SHC_SIZE_MASK) == SHC_SIZE_WORD) {
            nbytes = 2;
        } else if ((rec->flg & SHC_SIZE_MASK) == SHC_SIZE_LONG) {
            nbytes = 4;
        }
        opnd = rec->first.operand;
        if (opnd != 0 && (opnd->type & SHC_EA_MODE_MASK) == SHC_EA_POSTINC &&
            opnd->base == SHC_REG_SP) {
            g_sptravel -= (unsigned int)nbytes;
        }
        opnd = rec->second.operand;
        if (opnd != 0 && (opnd->type & SHC_EA_MODE_MASK) == SHC_EA_PREDEC &&
            opnd->base == SHC_REG_SP) {
            g_sptravel += (unsigned int)nbytes;
        }
    }
    // The peak compares unsigned, so a g_sptravel below 0 becomes the peak too
    // before it reports.
    travel = (unsigned int)g_sptravel;
    if (travel > g_max_sptravel) {
        g_max_sptravel = travel;
    }
    if (g_sptravel < 0) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_FRAME_OVERFLOW);
    }
}
