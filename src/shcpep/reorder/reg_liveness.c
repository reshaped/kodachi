// Discarding the value before a write and following it across a call.
#include "shcpep_mask.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

shcpep_psd *SHC_CDECL psd_overwrites_register(shcpep_psd *rec, signed char reg)
{
    short first;
    short second;

    first = 0;
    second = 0;
    if (rec->op == SHC_OP_CASEJMP) {
        return 0;
    }
    if (rec->u1.ea1 != 0) {
        first = (short)SHC_EA_MODE(rec->u1.ea1);
        if ((first == SHC_EA_PREDEC || first == SHC_EA_POSTINC) &&
            operand_uses_register(rec, reg, 1)) {
            return 0;
        }
    }
    if (rec->u2.ea2 != 0) {
        second = (short)SHC_EA_MODE(rec->u2.ea2);
        if ((second == SHC_EA_PREDEC || second == SHC_EA_POSTINC) &&
            operand_uses_register(rec, reg, 2)) {
            return 0;
        }
    }
    if (rec->op == SHC_OP_CALL &&
        rec->u1.ea1->labels->lab0 <= SHCPEP_LAST_HELPER &&
        (unsigned char)reg != rec->tmp &&
        macro_record_references_register(rec, reg)) {
        return 0;
    }
    // VC4.1 and VC6 test each mode against zero first. Omitting the
    // zero tests costs 13 bytes under VC6, in R04 to R13.
    if ((first != 0 && first == SHC_EA_REG) ||
        (second != 0 && second == SHC_EA_REG)) {
        switch (g_op_dest_operand[rec->op]) {
        case 1:
            if (rec->op != SHC_OP_FLDI0 && rec->op != SHC_OP_FLDI1) {
                rec = 0;
            }
            break;
        case 2:
            if ((rec->op >= SHC_OP_ADD && rec->op <= SHC_OP_SUBV) ||
                (rec->op >= SHC_OP_AND && rec->op <= SHC_OP_XOR) ||
                rec->op == SHC_OP_SHAD || rec->op == SHC_OP_SHLD ||
                rec->op == SHC_OP_XTRCT ||
                (rec->op >= SHC_OP_FADD && rec->op <= SHC_OP_FDIV) ||
                rec->op == SHC_OP_FMAC || rec->op == SHC_OP_FIPR ||
                rec->op == SHC_OP_FTRV) {
                rec = 0;
            }
            break;
        default:
            if ((rec->op == SHC_OP_MOV_LOC && reg == SHC_REG_R0)
#if SHC_RELEASE >= 5026
                || rec->op == SHC_OP_FPRSET
#endif
            ) {
                rec = 0;
            }
            break;
        }
#if SHC_RELEASE >= 5026
    } else if (second != 0 && second == SHC_EA_INDIRECT &&
               rec->op == SHC_OP_EXTST) {
        rec = 0;
#endif
    }
    return rec;
}

char SHC_CDECL call_register_effect(shcpep_psd *rec, signed char reg,
                                    int check_write)
{
    char effect;
    shcpep_symbol *callee;

    effect = 0;
    switch (rec->op) {
    case SHC_OP_TRAPA:
        if (reg == SHC_REG_R0) {
            effect = -1;
            break;
        }
        // Fall through.
    case SHC_OP_CALL:
        if (rec->op == SHC_OP_CALL &&
            rec->u1.ea1->labels->lab0 <= SHCPEP_LAST_HELPER) {
            if (macro_record_changes_register(rec, reg) ||
                macro_record_references_register(rec, reg)) {
                effect = 1;
                break;
            }
            break;
        }
        // Fall through.
    case SHC_OP_BSR:
    case SHC_OP_JSR:
    case SHC_OP_BSRF:
        if (IS_CALL_TEMP_REG(reg)) {
            if (check_write) {
                if (record_changes_register(rec, reg)) {
                    effect = 1;
                    break;
                }
            } else {
                effect = 1;
                break;
            }
            break;
        }
        if (IS_CALL_ARG_REG(reg)) {
            effect = -1;
            break;
        }
        if (IS_CALLEE_SAVED_REG(reg)) {
            // Label 0 finds no symbol either way. Without the originals'
            // lab0 != 0 test, VC4.1's function is eight bytes shorter. Under
            // VC6, 255 or 256 of its 688 bytes differ.
            callee = find_label_symbol(rec->u1.ea1 != 0 &&
                                               rec->u1.ea1->labels != 0 &&
                                               rec->u1.ea1->labels->lab0 != 0
                                           ? rec->u1.ea1->labels->lab0
                                           : 0);
            // SHCPEP negates the byte before applying the 0x10 mask.
            // Neither 0 nor 1 can set that bit, so even noregsave
            // leaves the decision to the global register test. For R8
            // outside that mask, copy deferral can pass a BSR with
            // result 0 here. The ADD and MOVI scans instead test
            // CALLEE_OMITS_SAVES and stop at the same call.
            if (callee != 0 && ((!callee->attributes) & SHCPEP_ATTR_REGSAVE) &&
                (callee->attributes &
                 (SHCPEP_ATTR_NOREGSAVE | SHCPEP_ATTR_NOREGALLOC))) {
                effect = -1;
                break;
            }
            if (IS_GLOBAL_REG(reg)) {
                effect = -1;
                break;
            }
        } else if (reg == SHC_REG_FPUL || reg == SHC_REG_FPSCR) {
            effect = -1;
        } else if (g_driver_info->macsave == 0 &&
                   (reg == SHC_REG_MACH || reg == SHC_REG_MACL)) {
            effect = -1;
            break;
        }
        break;
    default:
        break;
    }
    return effect;
}
