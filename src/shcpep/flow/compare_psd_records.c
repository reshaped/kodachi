// Record equality for a tail that two paths share.
#include "shcpep_flow.h"

char SHC_CDECL compare_psd_records(shcpep_psd *rec1, shcpep_psd *rec2)
{
    // VC6 in R04 to R13 needs the two null tests apart. Joined, they make the
    // function 36 bytes shorter: the label comparison shares its tail with
    // another case and the jump table moves.
#if SHC_VC6
    if (rec1 == 0) {
        return SHCPEP_RECORDS_DIFFER;
    }
    if (rec2 == 0) {
#else
    if (rec1 == 0 || rec2 == 0) {
#endif
        return SHCPEP_RECORDS_DIFFER;
    }
    if (rec1->op != rec2->op || rec1->flg != rec2->flg ||
        rec1->misc != rec2->misc || rec1->sp_travel != rec2->sp_travel) {
        return SHCPEP_RECORDS_DIFFER;
    }
    switch (rec1->op) {
#if SHC_VC6
    // VC6 in R04 to R13 shares the comparison of ASM with CASEJMP.
    case SHC_OP_LINE:
        if (rec1->u1.lin.state != rec2->u1.lin.state ||
            rec1->u1.lin.pad_01 != rec2->u1.lin.pad_01 ||
            rec1->u1.lin.pad_02 != rec2->u1.lin.pad_02 ||
            rec1->u2.val != rec2->u2.val) {
            return SHCPEP_RECORDS_DIFFER;
        }
        // VC6 folds this test into the one after the switch. Its
        // position still affects register allocation below.
        if (rec1->tmp != rec2->tmp) {
            break;
        }
        // Fall through.
    case SHC_OP_SWBGN:
    case SHC_OP_SWEND:
        break;
#else
    case SHC_OP_ASM:
        if (rec1->filno != rec2->filno || rec1->linno != rec2->linno ||
            rec1->u1.body_offset != rec2->u1.body_offset ||
            rec1->u2.asm_size != rec2->u2.asm_size) {
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
    case SHC_OP_CASEJMP:
        if (rec1->filno != rec2->filno || rec1->linno != rec2->linno ||
            rec1->u1.casmin != rec2->u1.casmin ||
            rec1->u2.val != rec2->u2.val) {
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
#endif
    case SHC_OP_CTBL:
    case SHC_OP_CENT:
        if (rec1->filno != rec2->filno || rec1->linno != rec2->linno ||
            rec1->u1.lbl.labno != rec2->u1.lbl.labno ||
            rec1->u1.lbl.pad_02 != rec2->u1.lbl.pad_02 ||
            rec1->u2.val != rec2->u2.val) {
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
    case SHC_OP_LABEL:
    case SHC_OP_CLABEL:
    case SHC_OP_DLABEL:
    case SHC_OP_FLABEL:
        if (rec1->u1.lbl.labno != rec2->u1.lbl.labno ||
            rec1->u1.lbl.pad_02 != rec2->u1.lbl.pad_02 ||
            rec1->u2.val != rec2->u2.val) {
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
#if SHC_VC6
    case SHC_OP_ASM:
    case SHC_OP_CASEJMP:
        if (rec1->filno != rec2->filno || rec1->linno != rec2->linno ||
            rec1->u1.casmin != rec2->u1.casmin ||
            rec1->u2.val != rec2->u2.val) {
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
#else
    case SHC_OP_LINE:
        if (rec1->u1.lin.state != rec2->u1.lin.state ||
            rec1->u1.lin.pad_01 != rec2->u1.lin.pad_01 ||
            rec1->u1.lin.pad_02 != rec2->u1.lin.pad_02 ||
            rec1->u2.val != rec2->u2.val) {
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
    case SHC_OP_SWBGN:
    case SHC_OP_SWEND:
        break;
#endif
    default:
#if SHC_RELEASE == 5010
        if (SHCPEP_R10_BARRIER(rec1) || SHCPEP_R10_BARRIER(rec2)) {
            return SHCPEP_RECORDS_DIFFER;
        }
#endif
        if (!common_code_ea_equal(rec1->u1.ea1, rec2->u1.ea1) ||
            !common_code_ea_equal(rec1->u2.ea2, rec2->u2.ea2)) {
            if (rec1->op == SHC_OP_JUMP || rec1->op == SHC_OP_JUMPT ||
                rec1->op == SHC_OP_JUMPF) {
                return SHCPEP_BRANCHES_DIFFER;
            }
            return SHCPEP_RECORDS_DIFFER;
        }
        break;
    }
    if (rec1->tmp != rec2->tmp) {
        if (rec1->op == SHC_OP_JUMP || rec1->op == SHC_OP_JUMPT ||
            rec1->op == SHC_OP_JUMPF) {
            return SHCPEP_BRANCHES_DIFFER;
        }
        return SHCPEP_RECORDS_DIFFER;
    }
    return SHCPEP_RECORDS_ALIKE;
}
