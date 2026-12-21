#include "shcgen_addr.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"

// The parameter at hand, and its type without qualifiers or signedness.
#define PARAM_SYMBOL g_symbol_table[SHCGEN_ABS_INDEX((int)param_symno)]
#define PARAM_BASE_TYPE (PARAM_SYMBOL.type & SHCGEN_TY_BASE_MASK)

// The argument FRs' bits. The second form cuts its mask to a short before the
// shift, as the originals do where they store it.
#define ARG_FPR_MASK SHCGEN_ARG_FPR_MASK(g_request->extra_reg)
#define ARG_FPR_MASK_SHORT                                                     \
    ((short)(((short)1 << g_request->extra_reg) - 1) << SHCGEN_FIRST_ARG_FR)

// Whether the function keeps both argument banks for itself. It does unless PR
// needs no save, and even then if it calls trapa_svc or inline assembly. A
// leaf can otherwise reuse a moved parameter's incoming register.
#define RESERVE_ARG_REGS                                                       \
    (no_pr_save == 0 || calls_trapa_svc != 0 || calls_inlasm != 0)

void SHC_CDECL assign_parameter_storage(shcgen_node *func)
{
    short gpr_used;
    short fpr_used;
    short param_symno;
    unsigned char positions_left;
    signed char variadic;
    unsigned char no_pr_save;
    unsigned char calls_trapa_svc;
    unsigned char calls_inlasm;
    shcgen_param_block *blk;
    short slot_no;
    short reg;
    int stack_off;
    short ret_type;

    SHCGEN_HOST_INIT(no_pr_save, 0);
    SHCGEN_HOST_INIT(calls_trapa_svc, 0);
    SHCGEN_HOST_INIT(calls_inlasm, 0);
    // gpr_used and fpr_used mark the argument registers taken so far. A move
    // can clear a bit of g_used_gpr_mask or g_used_fpr_mask, but not of these.
    // So the parameter after one moved off R4 still arrives in R5.
    gpr_used = (short)~SHCGEN_ARG_GPR_MASK;
    fpr_used = (short)~ARG_FPR_MASK_SHORT;
    g_stack_param_offset = 0;
    param_symno = 0;
    positions_left = 0;
    variadic = 0;
    if (func->op == SHCGEN_IL_FUNC) {
        no_pr_save = (unsigned char)(SHCGEN_NODE_SYMBOL(func).sym_flags &
                                     SHCGEN_SYMFLAG_NO_PR_SAVE);
        calls_trapa_svc = (unsigned char)(SHCGEN_NODE_SYMBOL(func).sym_flags &
                                          SHCGEN_SYMFLAG_CALLS_TRAPA_SVC);
        calls_inlasm = (unsigned char)(SHCGEN_NODE_SYMBOL(func).sym_flags &
                                       SHCGEN_SYMFLAG_CALLS_INLASM);
    } else {
        report_stage_message(SHCGEN_MSG_EXPECTED_FUNCTION, func->filn,
                             (unsigned int)func->line, func->listno, 0);
    }
    // The pointer to a struct or memory double result takes the first stack
    // word.
    ret_type = (signed char)SHCGEN_NODE_SYMBOL(func).ret_type;
    if ((ret_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
        (!SHCGEN_DOUBLE_IN_REGS(g_request) &&
         (ret_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE)) {
        g_stack_param_offset = SHCGEN_RESULT_POINTER_BYTES;
    }
    // A variadic function's last named parameter arrives on the stack.
    // positions_left counts down the parameters before it, across blocks,
    // whether or not each takes a register. It is 0 at the last, and wraps past
    // 0 after it.
    if ((SHCGEN_NODE_SYMBOL(func).sym_flags & SHCGEN_SYMFLAG_VARIADIC) != 0) {
        variadic = 1;
        positions_left = SHCGEN_NODE_SYMBOL(func).prototype_count;
        if (positions_left != 0) {
            positions_left--;
        }
    }
    if (RESERVE_ARG_REGS) {
        g_used_gpr_mask |= SHCGEN_ARG_GPR_MASK;
        SHCGEN_CALL_FPR_MASK(g_used_fpr_mask) |= (short)ARG_FPR_MASK_SHORT;
    }
    stack_off = g_stack_param_offset;
    blk = SHCGEN_NODE_SYMBOL(func).info.params;
    while (blk != 0 && param_symno != -1) {
        for (slot_no = 0; slot_no < SHCGEN_PARAM_BLOCK_SLOTS; slot_no++) {
            param_symno = blk->symno[slot_no];
            if (param_symno == -1) {
                break;
            }
            if (SHCGEN_LOAD_STORE_DOUBLE(PARAM_SYMBOL.type) &&
                has_free_register_pair(fpr_used, ARG_FPR_MASK) != 0 &&
                (!variadic || positions_left != 0)) {
                reg = alloc_argument_fr_pair(fpr_used);
                fill_ea(&PARAM_SYMBOL.storage, SHC_EA_REG, reg, -1, 0, 0, 0);
                blk->state[slot_no] = SHCGEN_PARAM_IN_REG;
                fpr_used |= (short)(((short)1 << (reg - (SHC_REG_DR0 - 1))) |
                                    ((short)1 << (reg - SHC_REG_DR0)));
            } else if (SHCGEN_LOAD_STORE_FLOAT(PARAM_SYMBOL.type) &&
                       ((fpr_used & ARG_FPR_MASK) != ARG_FPR_MASK) &&
                       (!variadic || positions_left != 0)) {
                reg = alloc_argument_fr(fpr_used);
                fill_ea(&PARAM_SYMBOL.storage, SHC_EA_REG, reg, -1, 0, 0, 0);
                blk->state[slot_no] = SHCGEN_PARAM_IN_REG;
                fpr_used |= (short)((short)1 << (reg - SHC_REG_FR0));
            } else {
                if (((PARAM_SYMBOL.type & SHCGEN_TY_KIND_MASK) ==
                         SHCGEN_TY_INTEGER ||
                     PARAM_BASE_TYPE == SHCGEN_TY_FLOAT ||
                     PARAM_BASE_TYPE == SHCGEN_TY_POINTER) &&
                    !(PARAM_BASE_TYPE == SHCGEN_TY_FLOAT &&
                      SHCGEN_FPU_LEVEL() != 0) &&
                    ((gpr_used & SHCGEN_ARG_GPR_MASK) != SHCGEN_ARG_GPR_MASK) &&
                    (!variadic || positions_left != 0)) {
                    reg = alloc_argument_gpr(gpr_used);
                    fill_ea(&PARAM_SYMBOL.storage, SHC_EA_REG, reg, -1, 0, 0,
                            0);
                    blk->state[slot_no] = SHCGEN_PARAM_IN_REG;
                    gpr_used |= (short)((short)1 << reg);
                } else {
                    // A char or short argument sits in the low-order bytes of
                    // its word. A big-endian target puts those at offset 3
                    // or 2. Either way the next stack argument starts at the
                    // next word.
                    if (g_request->little_endian == 0) {
                        if (PARAM_BASE_TYPE == SHCGEN_TY_CHAR) {
                            stack_off += 3;
                        } else if (PARAM_BASE_TYPE == SHCGEN_TY_SHORT) {
                            stack_off += 2;
                        }
                    }
                    fill_ea(&PARAM_SYMBOL.storage, SHC_EA_DISP,
                            SHCGEN_FRAME_BASE, -1, 0, stack_off, 0);
                    switch (PARAM_SYMBOL.type & SHCGEN_TY_UNQUALIFIED_MASK) {
                    case SHCGEN_TY_DOUBLE:
                    case SHCGEN_TY_LONG_DOUBLE:
                        stack_off += 8;
                        break;
                    case SHCGEN_TY_INT:
                    case SHCGEN_TY_INT | SHCGEN_TY_UNSIGNED:
                    case SHCGEN_TY_LONG:
                    case SHCGEN_TY_LONG | SHCGEN_TY_UNSIGNED:
                    case SHCGEN_TY_FLOAT:
                    case SHCGEN_TY_POINTER:
                        stack_off += 4;
                        break;
                    case SHCGEN_TY_SHORT:
                    case SHCGEN_TY_SHORT | SHCGEN_TY_UNSIGNED:
                        stack_off += 2;
                        break;
                    case SHCGEN_TY_CHAR:
                    case SHCGEN_TY_CHAR | SHCGEN_TY_UNSIGNED:
                        stack_off += 1;
                        break;
                    case SHCGEN_TY_STRUCT:
                    case SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_2:
                    case SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_4:
                    case SHCGEN_TY_ARRAY:
                    case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_2:
                    case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_4:
                        stack_off += PARAM_SYMBOL.info.size;
                        break;
                    default:
                        break;
                    }
                    switch (stack_off % 4) {
                    case 1:
                        stack_off += 3;
                        break;
                    case 2:
                        stack_off += 2;
                        break;
                    case 3:
                        stack_off += 1;
                        break;
                    }
                    if (stack_off <= 0) {
                        SHCGEN_REPORT_HERE(SHCGEN_MSG_FRAME_OVERFLOW);
                    }
                }
            }
            if (variadic) {
                positions_left--;
            }
            g_assigned_symbol_count++;
            assign_parameter_home(blk, slot_no, RESERVE_ARG_REGS ? 0 : 1, func);
        }
        blk = blk->next;
    }
    g_stack_param_offset = stack_off;
}
