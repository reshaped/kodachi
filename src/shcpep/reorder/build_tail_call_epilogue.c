// A tail jump takes the register state the caller promised to restore.
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_state.h"
#include "shcpep_tail.h"

// Every instruction inherits the tail call's position. Only JUMP
// inherits its scratch register.
#define EMIT(op, tmp, src, dest)                                               \
    fill_psd_record(dst, op, SHC_SIZE_LONG, 0, tmp, 0, call_rec->expno,        \
                    call_rec->filno, call_rec->linno, src, dest)

#define POP(op, mode, reg)                                                     \
    do {                                                                       \
        src = new_ea_operand(SHC_EA_POSTINC, SHC_REG_SP, 0, 0, 0);             \
        dest = new_ea_operand(mode, reg, 0, 0, 0);                             \
        EMIT(op, (signed char)SHCPEP_NO_TMP, src, dest);                       \
    } while (0)

unsigned char SHC_CDECL build_tail_call_epilogue_records(shcpep_node *node,
                                                         shcpep_psd *call_rec)
{
    shcpep_psd *dst;
    shcpep_ea *src;
    shcpep_ea *dest;
    shcpep_func_aux *aux;
    int slot;
    int adjustment;
    int i;
    unsigned char direct;

    slot = 1;
    dst = node->recs;
    aux = &g_func_aux_table[g_cur_func_idx];
    adjustment = aux->exit_sp_adjust + aux->frame_size;
    if (adjustment != 0) {
        if (adjustment < SHCPEP_ADD_IMMEDIATE_LIMIT) {
            src = new_ea_operand(SHC_EA_IMMEDIATE, 0, 0, adjustment, 0);
            dest = new_ea_operand(SHC_EA_REG, SHC_REG_SP, 0, 0, 0);
            EMIT(SHC_OP_ADD, (signed char)SHCPEP_NO_TMP, src, dest);
            dst++;
            slot = 2;
        } else {
            src = new_ea_operand(SHC_EA_IMMEDIATE, 0, 0, adjustment, 0);
            dest = new_ea_operand(SHC_EA_REG, SHC_REG_R1, 0, 0, 0);
            EMIT(SHC_OP_MOVI, (signed char)SHCPEP_NO_TMP, src, dest);
            dst++;
            src = new_ea_operand(SHC_EA_REG, SHC_REG_R1, 0, 0, 0);
            dest = new_ea_operand(SHC_EA_REG, SHC_REG_SP, 0, 0, 0);
            EMIT(SHC_OP_ADD, (signed char)SHCPEP_NO_TMP, src, dest);
            dst++;
            slot = 3;
        }
    }
    // The adjustment and the five possible LDS instructions always
    // fit the first node. slot counts from one.
    if (g_func_aux_table[g_cur_func_idx].sys_mask & SHCPEP_SAVE_FPSCR) {
        POP(SHC_OP_LDS, SHC_EA_FPSCR, SHC_REG_FPSCR);
        dst++;
        slot++;
    }
    if (g_func_aux_table[g_cur_func_idx].sys_mask & SHCPEP_SAVE_FPUL) {
        POP(SHC_OP_LDS, SHC_EA_FPUL, SHC_REG_FPUL);
        dst++;
        slot++;
    }
    if (g_func_aux_table[g_cur_func_idx].mac_mask & SHCPEP_SAVE_MACL) {
        POP(SHC_OP_LDS, SHC_EA_SYSTEM, SHC_REG_MACL);
        dst++;
        slot++;
    }
    if (g_func_aux_table[g_cur_func_idx].mac_mask & SHCPEP_SAVE_MACH) {
        POP(SHC_OP_LDS, SHC_EA_SYSTEM, SHC_REG_MACH);
        dst++;
        slot++;
    }
    if (!(g_func_aux_table[g_cur_func_idx].flags & SHCPEP_OMIT_PR_SAVE)) {
        POP(SHC_OP_LDS, SHC_EA_SYSTEM, SHC_REG_PR);
        dst++;
        slot++;
    }
    for (i = 0; i < 16; i++) {
        if ((1 << i) & (short)g_func_aux_table[g_cur_func_idx].fpr_mask) {
            POP(SHC_OP_FMOV, SHC_EA_REG, SHC_REG_FR0 + i);
            if (slot == SHCPEP_NODE_CAPACITY) {
                slot = 1;
                node = node->next;
                dst = node->recs;
            } else {
                slot++;
                dst++;
            }
        }
    }
    for (i = 0; i < 16; i++) {
        if ((1 << i) & (short)g_func_aux_table[g_cur_func_idx].gpr_mask) {
            POP(SHC_OP_MOV, SHC_EA_REG, i);
            if (slot == SHCPEP_NODE_CAPACITY) {
                slot = 1;
                node = node->next;
                dst = node->recs;
            } else {
                slot++;
                dst++;
            }
        }
    }
    switch (call_rec->op) {
    case SHC_OP_CALL:
        src = copy_ea(call_rec->u1.ea1);
        EMIT(SHC_OP_JUMP, (signed char)call_rec->tmp, src, 0);
        direct = 1;
        break;
    case SHC_OP_BSR:
        src = copy_ea(call_rec->u1.ea1);
        EMIT(SHC_OP_BRA, (signed char)SHCPEP_NO_TMP, src, 0);
        direct = 1;
        break;
    case SHC_OP_JSR:
        src = copy_ea(call_rec->u1.ea1);
        EMIT(SHC_OP_JMP, (signed char)SHCPEP_NO_TMP, src, 0);
        direct = 0;
        break;
        // expand_tail_calls passes only CALL, BSR and JSR. The originals have
        // no default, so any other opcode leaves direct unset at the return.
        // Adding a default shortens VC4.1's function by two bytes and changes
        // 186 of VC6's 1337 bytes. The native build returns 0.
#if !defined(_MSC_VER)
    default:
        direct = 0;
        break;
#endif
    }
    return direct;
}
