// The block statement, and the registers of its register locals.
#include "shcgen_crt.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"
#include "shcgen_statement.h"

// The bits of a storage operand's type that the test for a register reads. They
// leave out SHC_EA_MODE_MASK's fifth, which only SHC_EA_FPSCR sets.
#define STORAGE_MODE_MASK 0x0f

#define SCOPE_SYMBOL(symx) g_symbol_table[SHCGEN_ABS_INDEX((int)(symx))]

// Whether reg, an FPR, is an FR and not a DR. R10 assigns no DR.
#if SHCGEN_DECODE_FR_PAIRS
#define IS_SINGLE_FR(reg) ((reg) < SHC_REG_DR0)
#else
#define IS_SINGLE_FR(reg) 1
#endif

void SHC_CDECL generate_block_statement(shcgen_node *stmt)
{
    unsigned short saved_gpr_mask;
    unsigned short saved_fpr_mask;
    shcgen_local_block *scope_block;
    shcgen_node *inner;
    short i;
    short symx;
    short var_reg;

    if (g_request->optimize == 0 &&
        (stmt->val & SHCGEN_BLOCK_OMITS_MARKERS) == 0) {
        fill_psd_record(&g_psd_scratch, SHC_OP_BBGN, SHC_SIZE_LONG, 0,
                        g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
        emit_psd_record(&g_psd_scratch, 0);
    }
    saved_gpr_mask = g_var_gpr_mask;
    saved_fpr_mask = g_var_fpr_mask;
    for (scope_block = SHCGEN_NODE_SYMBOL(stmt).detail.locals; scope_block != 0;
         scope_block = scope_block->next) {
        for (i = 0; i < SHCGEN_LOCAL_BLOCK_SLOTS; i++) {
            symx = scope_block->symno[i];
            if (symx == -1) {
                break;
            }
            if (SCOPE_SYMBOL(symx).sclass == SHCGEN_SCLASS_REGISTER &&
                (SCOPE_SYMBOL(symx).storage.type & STORAGE_MODE_MASK) ==
                    SHC_EA_REG) {
                var_reg = SCOPE_SYMBOL(symx).storage.base;
                if (var_reg < SHC_REG_FR0) {
                    g_var_gpr_mask |= (unsigned short)SHCGEN_REG_BIT(var_reg);
                } else if (IS_SINGLE_FR(var_reg)) {
                    g_var_fpr_mask |=
                        (unsigned short)SHCGEN_REG_BIT(var_reg - SHC_REG_FR0);
                } else {
                    g_var_fpr_mask |=
                        (unsigned short)SHCGEN_DR_PAIR_BITS(var_reg);
                }
            }
        }
    }
    inner = read_ilb_node(g_ilb_file);
    if (inner == 0) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                             (unsigned int)stmt->line, stmt->listno, 0);
    }
    while (inner->op != SHCGEN_IL_E_BLOCK) {
        generate_statement(inner);
        unlink_and_free_subtree(stmt->child);
        inner = read_ilb_node(g_ilb_file);
        if (inner == 0) {
            report_stage_message(SHCGEN_MSG_READ_FAILED, stmt->filn,
                                 (unsigned int)stmt->line, stmt->listno, 0);
        }
    }
    if (inner->parent->parent->op == SHCGEN_IL_FUNC) {
        fill_line_record(&g_psd_scratch, SHC_OP_LINE, inner->filn, inner->line,
                         SHCGEN_LINE_BLOCK);
        emit_psd_record(&g_psd_scratch, 0);
        g_msg_filn = inner->filn;
        g_msg_line = inner->line;
    }
    unlink_and_free_subtree(inner);
    stmt->child = 0;
    g_var_fpr_mask = saved_fpr_mask;
    g_var_gpr_mask = saved_gpr_mask;
    if (g_request->optimize == 0 &&
        (stmt->val & SHCGEN_BLOCK_OMITS_MARKERS) == 0) {
        fill_psd_record(&g_psd_scratch, SHC_OP_BEND, SHC_SIZE_LONG, 0,
                        g_stmt_serial, g_msg_filn, g_msg_line, 0, 0, 0, 0);
        emit_psd_record(&g_psd_scratch, 0);
    }
}
