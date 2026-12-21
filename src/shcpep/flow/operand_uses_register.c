// Direct register references and the registers that form an address.
#include "shcpep_crt.h"
#include "shcpep_io.h"
#include "shcpep_mask.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#define EA_DIRECT_MEMORY 0x0d
#define BAD_OPERAND_NUMBER 4730

char SHC_CDECL operand_uses_register(shcpep_psd *rec, signed char reg,
                                     signed char which)
{
    unsigned int query[2];
    unsigned int operand[2];
    shcpep_ea *ea;
    signed char used;
    unsigned char op;
    signed char mode;

    used = 0;
    CLEAR_QUERY_MASK(operand);
    CLEAR_QUERY_MASK(query);
    ADD_QUERY_REGISTER(query, reg);
    op = rec->op;
    if (op == SHC_OP_CTBL || op == SHC_OP_CENT || op == SHC_OP_LINE ||
        op == SHC_OP_BBGN || op == SHC_OP_BEND ||
        (op >= SHC_OP_LABEL && op <= SHC_OP_FLABEL) || op == SHC_OP_ASM ||
        op == SHC_OP_SWBGN || op == SHC_OP_SWEND) {
        return 0;
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_opuse_start);
    }
    if (g_stage_flags & SHCPEP_TRACE_OPERANDS) {
        stock_printf(g_fmt_opuse_reg, reg);
    }
    if (g_op_is_macro[rec->op]) {
        used = macro_record_references_register(rec, reg);
    } else if (which == 1 && rec->op == SHC_OP_FMAC &&
               (reg == SHC_REG_FR0 || reg == SHC_REG_DR0 ||
                reg == SHC_REG_FV0)) {
        used = 1;
    } else {
        switch (which) {
        case 1:
            ea = rec->u1.ea1;
            break;
        case 2:
            ea = rec->u2.ea2;
            break;
        default:
            // This deletes the temporary files and exits with 11.
            report_fatal_message(0, 0, BAD_OPERAND_NUMBER);
#if !defined(_MSC_VER)
            // A test can return from the exit hook.
            ea = 0;
#endif
            break;
        }
        if (ea != 0) {
            mode = (signed char)SHC_EA_MODE(ea);
            if (mode != SHC_EA_IMMEDIATE && mode != EA_DIRECT_MEMORY) {
                // VC6 in R04 to R13 reads the mode again for the switch.
                // Switching on mode changes 326 of the function's 686 bytes.
                switch (SHC_EA_MODE(ea)) {
                case SHC_EA_PC_REL:
                    if (reg == SHC_REG_PC) {
                        used = 1;
                    }
                    break;
                case SHC_EA_GBR_INDEXED:
                    ADD_QUERY_REGISTER(operand, ea->index);
                    if (REG_MASK_INTERSECT(operand, query)) {
                        used = 1;
                        break;
                    }
                    // Fall through.
                case SHC_EA_GBR_REL:
                    if (reg == SHC_REG_GBR) {
                        used = 1;
                    }
                    break;
                default:
                    ADD_QUERY_REGISTER(operand, ea->base);
                    if (REG_MASK_INTERSECT(operand, query)) {
                        used = 1;
                    } else if (mode == SHC_EA_INDEXED) {
                        ADD_QUERY_REGISTER(operand, ea->index);
                        if (REG_MASK_INTERSECT(operand, query)) {
                            used = 1;
                        }
                    }
                    break;
                }
            }
        }
    }
    if (g_stage_flags & SHCPEP_TRACE_REGISTERS) {
        stock_printf(g_fmt_opuse_end, used);
    }
    return used;
}
