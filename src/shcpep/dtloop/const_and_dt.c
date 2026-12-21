// Pairs of stack adjustments and the decrement before a loop test.
#include "shcpep_branches.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#define MIXED(add) (((add)->flg & SHCPEP_MIXED_SIGN_SP_ADD) != 0)

shcpep_psd *SHC_CDECL find_next_stack_adjust(shcpep_node *node,
                                             shcpep_psd *first)
{
    shcpep_psd *later;
    shcpep_psd *rec;
    int before;
    int after;

    later = find_next_psd_record(node, first);
    while (later != 0) {
        if ((later->op == SHC_OP_ADD && !is_record_volatile(later) &&
             SHC_EA_MODE(later->u1.ea1) == SHC_EA_IMMEDIATE &&
             SHC_EA_MODE(later->u2.ea2) == SHC_EA_REG &&
             later->u2.ea2->base == SHC_REG_SP) ||
            (later->op == SHC_OP_EXIT && !is_record_volatile(later))) {
            break;
        }
        later = find_next_psd_record(node, later);
    }
    // In R10 to R13, VC4.1 and VC6 test the signs twice for calls and mixed
    // pairs. Combining the tests drops both sets of branches and shortens the
    // function by at least 53 bytes.
    if (later != 0) {
        before = first->u1.ea1->disp;
        if (later->op == SHC_OP_EXIT) {
            after = g_func_aux_table[g_cur_func_idx].exit_sp_adjust +
                    g_func_aux_table[g_cur_func_idx].frame_size;
        } else {
            after = later->u1.ea1->disp;
        }

        for (rec = find_next_psd_record(node, first); rec != later;
             rec = find_next_psd_record(node, rec)) {
            if (!record_changes_register(rec, SHC_REG_SP) &&
                !operand_uses_register(rec, SHC_REG_SP, 1) &&
                !operand_uses_register(rec, SHC_REG_SP, 2)) {
                if (!IS_CALL_OP(rec->op)) {
                    continue;
                }
                if (MIXED(first) || MIXED(later) || before <= 0 || after <= 0) {
                    later = 0;
                    break;
                }
            }
            if (MIXED(first) || MIXED(later) || before <= 0 || after <= 0) {
                later = 0;
                break;
            }
        }
        if (later != 0 &&
            (MIXED(first) || MIXED(later) || (before > 0 && after > 0)) &&
            ((before > 0 && after > 0) || (MIXED(first) && MIXED(later)) ||
             (MIXED(first) && after > 0) || (before > 0 && MIXED(later)))) {
            if ((first->flg & SHCPEP_NESTED_STACK_RELEASE) ==
                    SHCPEP_NESTED_STACK_RELEASE ||
                (later->flg & SHCPEP_NESTED_STACK_RELEASE) ==
                    SHCPEP_NESTED_STACK_RELEASE) {
                later = 0;
            }
        }
    }
    return later;
}

void SHC_CDECL merge_sp_add_flags(shcpep_psd *first, shcpep_psd *later, int sum)
{
    int before;
    int after;

    (void)sum;
    before = first->u1.ea1->disp;
    after = later->u1.ea1->disp;
    later->flg |= first->flg & SHCPEP_NESTED_STACK_RELEASE;
    if ((before > 0 && after < 0) || (before < 0 && after > 0)) {
        later->flg |= SHCPEP_MIXED_SIGN_SP_ADD;
    }
    later->flg |= first->flg & SHCPEP_MIXED_SIGN_SP_ADD;
}

void SHC_CDECL fold_decrement_test_into_dt(shcpep_node *node, shcpep_psd *test)
{
    shcpep_psd *add;
    signed char reg;
    char matched;

    matched = 0;
    add = find_previous_psd_record(node, test);
    if (add == 0) {
        return;
    }
#if SHC_RELEASE == 5010
    if (SHCPEP_R10_BARRIER(add)) {
        return;
    }
#endif
    switch (test->op) {
    case SHC_OP_CMP_EQ:
        if (test->u1.ea1 != 0 &&
            SHC_EA_MODE(test->u1.ea1) == SHC_EA_IMMEDIATE &&
            test->u1.ea1->disp == 0 && test->u2.ea2 != 0 &&
            SHC_EA_MODE(test->u2.ea2) == SHC_EA_REG) {
            reg = test->u2.ea2->base;
            matched = 1;
        }
        break;
    case SHC_OP_CMP_PL:
        if (test->u1.ea1 != 0 && SHC_EA_MODE(test->u1.ea1) == SHC_EA_REG) {
            reg = test->u1.ea1->base;
            matched = 1;
        }
        break;
    case SHC_OP_TST:
        if (test->u1.ea1 != 0 && SHC_EA_MODE(test->u1.ea1) == SHC_EA_REG &&
            test->u2.ea2 != 0 && SHC_EA_MODE(test->u2.ea2) == SHC_EA_REG &&
            test->u1.ea1->base == test->u2.ea2->base) {
            reg = test->u1.ea1->base;
            matched = 1;
        }
        break;
    }
    if (matched == 1 && add->op == SHC_OP_ADD && add->u1.ea1 != 0 &&
        SHC_EA_MODE(add->u1.ea1) == SHC_EA_IMMEDIATE &&
        add->u1.ea1->disp == -1 && add->u2.ea2 != 0 &&
        SHC_EA_MODE(add->u2.ea2) == SHC_EA_REG && add->u2.ea2->base == reg) {
        convert_test_to_dt(test, add);
    }
}

void SHC_CDECL convert_test_to_dt(shcpep_psd *test, shcpep_psd *add)
{
#if SHC_VC4
    // VC4.1 in R10 to R03 stores DT on the stack, then copies the byte to the
    // record through AL. A direct assignment stores 0x8a there.
    volatile unsigned char opcode;
    opcode = SHC_OP_DT;
    test->op = opcode;
#else
    test->op = SHC_OP_DT;
#endif
    // The reader allocates both operands even for TST Rn,Rn.
    // Replacing the first leaves its pool slot allocated. DT needs
    // its own copy since deleting the ADD frees both operands.
    test->u1.ea1 = copy_ea(add->u2.ea2);
    free_ea(test->u2.ea2);
    test->u2.ea2 = 0;
    delete_psd_record(add);
}
