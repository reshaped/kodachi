// The destination table covers only explicit register operands.
#include "shcpep_crt.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

char SHC_CDECL record_changes_register(shcpep_psd *rec, signed char reg)
{
    short first;
    short second;
    char written;
    int destination;

    first = 0;
    second = 0;
    written = 0;
    if (rec->op == SHC_OP_CTBL || rec->op == SHC_OP_CENT ||
        rec->op == SHC_OP_LINE || rec->op == SHC_OP_BBGN ||
        rec->op == SHC_OP_BEND || rec->op == SHC_OP_ASM ||
        (rec->op >= SHC_OP_LABEL && rec->op <= SHC_OP_FLABEL)) {
        return 0;
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_regchgchk_start);
    }
    if (g_stage_flags & SHCPEP_TRACE_OPERANDS) {
        stock_printf(g_fmt_check_regno, reg);
    }
    if (g_op_is_macro[rec->op]) {
        written = macro_record_changes_register(rec, reg);
    } else {
        if (rec->u1.ea1 != 0) {
            first = (short)SHC_EA_MODE(rec->u1.ea1);
        }
        if (rec->u2.ea2 != 0) {
            second = (short)SHC_EA_MODE(rec->u2.ea2);
        }
        // The originals test each mode for zero before comparing it.
        // Without those tests the function is 44 bytes shorter under VC4.1,
        // 56 in R10, and 20 under VC6.
        if ((first && (first == SHC_EA_PREDEC || first == SHC_EA_POSTINC) &&
             operand_uses_register(rec, reg, 1) == 1) ||
            (second && (second == SHC_EA_PREDEC || second == SHC_EA_POSTINC) &&
             operand_uses_register(rec, reg, 2) == 1)) {
            written = 1;
        } else {
            if ((first && first == SHC_EA_REG) ||
                (second && second == SHC_EA_REG)) {
                destination = g_op_dest_operand[rec->op];
                if (destination == 1 && first == SHC_EA_REG) {
                    written = operand_uses_register(rec, reg, 1);
                } else if (destination == 2 && second == SHC_EA_REG) {
                    written = operand_uses_register(rec, reg, 2);
                }
            }
            if (second &&
                ((second == SHC_EA_CONTROL && rec->op == SHC_OP_LDC) ||
                 (second == SHC_EA_SYSTEM && rec->op == SHC_OP_LDS) ||
                 (second == SHC_EA_FPUL && rec->op == SHC_OP_LDS) ||
                 (second == SHC_EA_FPSCR && rec->op == SHC_OP_LDS) ||
                 (second == SHC_EA_FPUL && rec->op == SHC_OP_FTRC) ||
                 (second == SHC_EA_FPUL && rec->op == SHC_OP_FLDS)
#if SHC_RELEASE >= 5026
                 || (second == SHC_EA_FPUL && rec->op == SHC_OP_FCNVDS)
#endif
                     )) {
                written = operand_uses_register(rec, reg, 2);
            }
            // VC6 in R04 to R13 leads with BSR and JSR.
            switch (rec->op) {
#if !SHC_VC6
            case SHC_OP_MUL:
                if (reg == SHC_REG_MACL) {
                    written = 1;
                }
                break;
            case SHC_OP_DT:
                if (reg == SHC_REG_SR) {
                    written = 1;
                }
                break;
            case SHC_OP_RTE:
                if (reg == SHC_REG_PC || reg == SHC_REG_SR) {
                    written = 1;
                }
                break;
#endif
            case SHC_OP_BSR:
            case SHC_OP_JSR:
                if (reg == SHC_REG_PR) {
                    written = 1;
                }
                // Fall through.
            case SHC_OP_BF:
            case SHC_OP_BT:
            case SHC_OP_BRA:
            case SHC_OP_JMP:
            case SHC_OP_RTS:
            case SHC_OP_BT_S:
            case SHC_OP_BF_S:
            // BSRF sets PR on SH-4. This query counts only PC.
            case SHC_OP_BSRF:
            case SHC_OP_BRAF:
            case SHC_OP_TRAPA:
                // The originals use written |= 1 here, where the other cases
                // store 1. Storing 1 makes the function 16 bytes shorter
                // under VC4.1 (28 in R10) and four under VC6.
                if (reg == SHC_REG_PC) {
                    written |= 1;
                }
                break;
#if SHC_VC6
            case SHC_OP_RTE:
                if (reg == SHC_REG_PC || reg == SHC_REG_SR) {
                    written = 1;
                }
                break;
            case SHC_OP_MUL:
                if (reg == SHC_REG_MACL) {
                    written = 1;
                }
                break;
            case SHC_OP_DT:
                if (reg == SHC_REG_SR) {
                    written = 1;
                }
                break;
#endif
#if SHC_RELEASE == 5010
            case SHC_OP_FCNVDS:
                if (reg == SHC_REG_FPUL) {
                    written = 1;
                }
                break;
            // R26 drops this case even though FRCHG still
            // toggles the FR bit in FPSCR.
            case SHC_OP_FRCHG:
            case SHC_OP_FSCHG:
                if (reg == SHC_REG_FPSCR) {
                    written = 1;
                }
                break;
#endif
            default:
                break;
            }
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_regchgchk_end, written);
    }
    return written;
}

#if SHC_VC6
// VC6 in R04 to R13 builds the macro query here. Compiling it alone lets VC6
// merge the otherwise separate MOVA_PC, MOVA_LC and MOVI tests.
#define SHCPEP_RECORD_CHANGES
#include "macro_record_changes_register.c"
#undef SHCPEP_RECORD_CHANGES
#endif
