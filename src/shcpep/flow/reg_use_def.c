// Liveness at one instruction and on two paths with a common prefix.
#include "shcpep_delay.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_registers.h"
#include "shcpep_state.h"

#include <limits.h>

#define UPDATES_ADDRESS(ea)                                                    \
    (SHC_EA_MODE(ea) == SHC_EA_PREDEC || SHC_EA_MODE(ea) == SHC_EA_POSTINC)

char SHC_CDECL compute_record_register_use_def(shcpep_psd *rec,
                                               unsigned int *use,
                                               unsigned int *def)
{
    char barrier;

    barrier = 0;
    if (rec == 0 || use == 0 || def == 0) {
        return 0;
    }
#if SHC_VC4
    // VC4.1 in R10 to R03 repeats the pointer tests and clears the high word
    // first. Unconditional stores remove both tests.
    if (use != 0) {
        use[1] = 0;
        use[0] = 0;
    }
    if (def != 0) {
        def[1] = 0;
        def[0] = 0;
    }
#else
    use[0] = 0;
    use[1] = 0;
    def[0] = 0;
    def[1] = 0;
#endif
    switch (rec->op) {
    case SHC_OP_ENTER:
    case SHC_OP_EXIT:
    case SHC_OP_RETURN:
        collect_enter_exit_register_masks(rec, use, def);
        break;
    case SHC_OP_TRAPA:
        barrier = 1;
        // Fall through.
    case SHC_OP_CALL:
    case SHC_OP_BSR:
    case SHC_OP_JSR:
    case SHC_OP_BSRF:
        compute_call_register_use_def(rec, use, def);
        break;
    case SHC_OP_ASM:
    case SHC_OP_SLEEP:
        barrier = 1;
        use[0] = UINT_MAX;
        use[1] = UINT_MAX;
        def[0] = UINT_MAX;
        def[1] = UINT_MAX;
        break;
    default:
        if (rec->op == SHC_OP_ADD &&
            SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
            rec->u1.ea1->labels == 0 && rec->u1.ea1->disp == 0) {
            break;
        }
        if (compute_record_register_masks(rec)) {
            barrier = 1;
        }
        // The common masks count most registers the record writes as
        // used too. Keep only the uses of registers it does not write.
        // Then put back the base of each @-Rn and @Rn+ operand, which
        // the record reads before it changes it.
        COPY_REGISTER_MASK(def, g_common_def_mask);
        use[0] = ~g_common_def_mask[0] & g_common_use_mask[0];
        use[1] = ~g_common_def_mask[1] & g_common_use_mask[1];
        if (SHCPEP_USES_EA_SLOTS(rec->op)) {
            if (rec->u1.ea1 != 0 && UPDATES_ADDRESS(rec->u1.ea1)) {
                ADD_REGISTER(use, rec->u1.ea1->base);
            }
        }
        if (SHCPEP_USES_EA_SLOTS(rec->op)) {
            if (rec->u2.ea2 != 0 && UPDATES_ADDRESS(rec->u2.ea2)) {
                ADD_REGISTER(use, rec->u2.ea2->base);
            }
        }
        add_implicit_register_uses(rec, use);
        break;
    }
    return barrier;
}

// These loops test R0 through FR15. R26 and later still emit the
// DR test for the two FR halves. The signed shift lets VC4.1, in R10 to R03,
// reuse the save bit for the global test. In native builds the shift into bit
// 31 must be unsigned.
#if SHC_VC4 || SHC_VC6
#define GLOBAL_SINGLE(r) ((int)g_driver_info->global_reg_mask & (1 << (r)))
#define GLOBAL_PAIR(r)                                                         \
    ((int)g_driver_info->global_reg_mask &                                     \
     ((1 << ((r) - 15)) | (1 << ((r) - 16))))
#if SHC_RELEASE == 5010
#define FLOW_GLOBAL_REG(r) GLOBAL_SINGLE(r)
#else
#define FLOW_GLOBAL_REG(r)                                                     \
    ((r) < SHC_REG_DR0 ? GLOBAL_SINGLE(r)                                      \
                       : ((r) < SHC_REG_DR14 + 1 ? GLOBAL_PAIR(r) : 0))
#endif
#else
#define FLOW_GLOBAL_REG(r) IS_GLOBAL_REG(r)
#endif

#define CURRENT_FRAME g_func_aux_table[g_cur_func_idx]

// ENTER saves the same special registers that EXIT restores.
#define SAVED_SPECIALS(mask)                                                   \
    {                                                                          \
        if (aux->mac_mask & SHCPEP_SAVE_MACH) {                                \
            ADD_FIXED_REGISTER(mask, SHC_REG_MACH);                            \
        }                                                                      \
        if (aux->mac_mask & SHCPEP_SAVE_MACL) {                                \
            ADD_FIXED_REGISTER(mask, SHC_REG_MACL);                            \
        }                                                                      \
        if (aux->sys_mask & SHCPEP_SAVE_FPUL) {                                \
            ADD_FIXED_REGISTER(mask, SHC_REG_FPUL);                            \
        }                                                                      \
        if (aux->sys_mask & SHCPEP_SAVE_FPSCR) {                               \
            ADD_FIXED_REGISTER(mask, SHC_REG_FPSCR);                           \
        }                                                                      \
    }

void SHC_CDECL collect_enter_exit_register_masks(shcpep_psd *rec,
                                                 unsigned int *use,
                                                 unsigned int *def)
{
    shcpep_func_aux *aux;
    signed char reg;

    aux = &CURRENT_FRAME;
    switch (rec->op) {
    case SHC_OP_ENTER:
        ADD_FIXED_REGISTER(use, SHC_REG_R0);
        ADD_FIXED_REGISTER(def, SHC_REG_R0);
        ADD_FIXED_REGISTER(use, SHC_REG_SP);
        ADD_FIXED_REGISTER(def, SHC_REG_SP);
        ADD_FIXED_REGISTER(def, SHCPEP_REG_MEMORY);
        // The originals index g_func_aux_table again for each save
        // test and load each mask with MOVSX. Through aux without the
        // casts, the function is 88 bytes shorter in R10, 110 in R26
        // to R03 and 104 in R04 to R13.
        for (reg = 0; reg < 16; ++reg) {
            if ((short)CURRENT_FRAME.gpr_mask & (1 << reg)) {
                ADD_REGISTER(use, reg);
            }
        }
        for (reg = 0; reg < 16; ++reg) {
            if ((short)CURRENT_FRAME.fpr_mask & (1 << reg)) {
                ADD_REGISTER(use, reg + SHC_REG_FR0);
            }
        }
        SAVED_SPECIALS(use);
        break;
    case SHC_OP_RETURN:
        if (count_function_saved_registers() >= 2) {
            ADD_FIXED_REGISTER(def, SHC_REG_R1);
            ADD_FIXED_REGISTER(use, SHC_REG_PC);
            ADD_FIXED_REGISTER(def, SHC_REG_PC);
            break;
        }
        // Fall through.
    case SHC_OP_EXIT:
        if (aux->exit_sp_adjust + aux->frame_size >=
            SHCPEP_ADD_IMMEDIATE_LIMIT) {
            ADD_FIXED_REGISTER(def, SHC_REG_R1);
        }
        if (!(CURRENT_FRAME.flags & SHCPEP_OMIT_PR_SAVE)) {
            ADD_FIXED_REGISTER(def, SHC_REG_PR);
        }
        ADD_FIXED_REGISTER(use, SHC_REG_SP);
        ADD_FIXED_REGISTER(def, SHC_REG_SP);
        ADD_FIXED_REGISTER(use, SHCPEP_REG_MEMORY);
        // A global left unrestored carries its value to the caller.
        for (reg = 0; reg < 16; ++reg) {
            if ((short)CURRENT_FRAME.gpr_mask & (1 << reg)) {
                ADD_REGISTER(def, reg);
            } else if (FLOW_GLOBAL_REG(reg)) {
                ADD_REGISTER(use, reg);
            }
        }
        for (reg = 0; reg < 16; ++reg) {
            if ((short)CURRENT_FRAME.fpr_mask & (1 << reg)) {
                ADD_REGISTER(def, reg + SHC_REG_FR0);
            } else if (FLOW_GLOBAL_REG(reg + SHC_REG_FR0)) {
                ADD_REGISTER(use, reg + SHC_REG_FR0);
            }
        }
        SAVED_SPECIALS(def);
        break;
    }
}

#define FIRST_RECORD(rec, node)                                                \
    {                                                                          \
        if ((rec) == 0) {                                                      \
            (rec) = (node)->recs;                                              \
            if ((rec)->op == SHC_OP_DUMMY || (rec)->op == SHC_OP_LINE ||       \
                (rec)->op == SHC_OP_BBGN || (rec)->op == SHC_OP_BEND) {        \
                (rec) = find_next_psd_record(node, rec);                       \
            }                                                                  \
        }                                                                      \
    }

// VC6 in R04 to R13 tests the addresses of these local arrays before each use.
// Direct memory tests and a while loop together shorten the function from 602
// bytes to 528.
#if SHC_VC6
#define RUN_CLEAR(m) CLEAR_REGISTER_MASK(m)
#define RUN_COPY(dst, src) COPY_REGISTER_MASK(dst, src)
#define RUN_HAS_MEMORY(m)                                                      \
    ((REG_MASK_PTR(m) ? (m)[1] & SHCPEP_MEMORY_MASK : 0) != 0)
#define RUN_HAS_SR(m)                                                          \
    (REG_MASK_PTR(m) ? ((m)[1] & g_reg_mask_table[SHC_REG_SR]) != 0 : 0)
#define RUN_USE_SR(m) ADD_FIXED_REGISTER(m, SHC_REG_SR)
#define RUN_USE_MEMORY(m)                                                      \
    {                                                                          \
        if (REG_MASK_PTR(m)) {                                                 \
            (m)[1] |= SHCPEP_MEMORY_MASK;                                      \
        }                                                                      \
    }
#else
#define RUN_CLEAR(m)                                                           \
    {                                                                          \
        (m)[0] = 0;                                                            \
        (m)[1] = 0;                                                            \
    }
// VC4.1 tests the global destinations even though neither can be
// null. Omitting the tests shortens match_common_record_run by 18
// bytes in R10 to R03.
#define RUN_COPY(dst, src)                                                     \
    {                                                                          \
        if (REG_MASK_PTR(dst) != 0) {                                          \
            (dst)[1] = (src)[1];                                               \
            (dst)[0] = (src)[0];                                               \
        }                                                                      \
    }
#define RUN_HAS_MEMORY(m) ((m)[1] & SHCPEP_MEMORY_MASK)
#define RUN_HAS_SR(m) ((m)[1] & g_reg_mask_table[SHC_REG_SR])
#define RUN_USE_SR(m) ((m)[1] |= g_reg_mask_table[SHC_REG_SR])
#define RUN_USE_MEMORY(m) ((m)[1] |= SHCPEP_MEMORY_MASK)
#endif

char SHC_CDECL match_common_record_run(shcpep_node *node1, shcpep_psd *rec1,
                                       shcpep_node *node2, shcpep_psd *rec2,
                                       shcpep_psd **pair)
{
    unsigned int used[2];
    unsigned int written[2];
    unsigned int use[2];
    unsigned int def[2];
    char result;
    unsigned char read_after_write;

    read_after_write = 0;
    if (node1 == 0 || node2 == 0 || pair == 0) {
        return 0;
    }
    FIRST_RECORD(rec1, node1);
    FIRST_RECORD(rec2, node2);
    RUN_CLEAR(used);
    RUN_CLEAR(written);
    result = compare_psd_records(rec1, rec2);
    if (result == SHCPEP_RECORDS_DIFFER) {
        return 0;
    }
    // A difference in operands or tmp on the first pair of jumps
    // counts SR even on JUMP, which does not read T. Within a run
    // only conditional jumps can add SR here.
    if (result == SHCPEP_BRANCHES_DIFFER) {
        RUN_USE_SR(used);
#if SHC_VC6
    } else if (result == SHCPEP_RECORDS_ALIKE) {
        do {
            if (!rec1 || !rec2) {
                break;
            }
#else
    } else {
        while (result == SHCPEP_RECORDS_ALIKE && rec1 != 0 && rec2 != 0) {
#endif
            if (rec1->op == SHC_OP_JUMPT || rec1->op == SHC_OP_JUMPF) {
                if (!RUN_HAS_SR(written)) {
                    RUN_USE_SR(used);
                }
            } else if (rec1->op != SHC_OP_JUMP) {
                compute_record_register_use_def(rec1, use, def);
                used[0] |= ~written[0] & use[0];
                used[1] |= ~written[1] & use[1];
                if (RUN_HAS_MEMORY(use) && RUN_HAS_MEMORY(written)) {
                    read_after_write = 1;
                }
                written[0] |= def[0];
                written[1] |= def[1];
                // A single memory bit cannot tell which address an
                // earlier store supplied. A second store after that
                // read makes the incoming memory live again.
                if (RUN_HAS_MEMORY(def) && read_after_write == 1) {
                    RUN_USE_MEMORY(used);
                }
            }
            rec1 = find_next_psd_record(node1, rec1);
            rec2 = find_next_psd_record(node2, rec2);
            result = compare_psd_records(rec1, rec2);
#if SHC_VC6
        } while (result == SHCPEP_RECORDS_ALIKE);
#else
        }
#endif
    }
    pair[0] = rec1;
    pair[1] = rec2;
    RUN_COPY(g_common_use_mask, used);
    RUN_COPY(g_common_def_mask, written);
    return result;
}

void SHC_CDECL add_implicit_register_uses(shcpep_psd *rec, unsigned int *use)
{
    if (rec->op == SHC_OP_CASEJMP) {
        ADD_FIXED_REGISTER(use, SHC_REG_R0);
    }
#if SHC_RELEASE == 5010
    if (rec->op == SHC_OP_FRCHG || rec->op == SHC_OP_FSCHG) {
        ADD_FIXED_REGISTER(use, SHC_REG_FPSCR);
    }
#endif
    // These instructions read operand two before replacing it.
    if (rec->op == SHC_OP_XTRCT || rec->op == SHC_OP_SHAD ||
        rec->op == SHC_OP_SHLD ||
        (rec->op >= SHC_OP_ADD && rec->op <= SHC_OP_SUBV) ||
        (rec->op >= SHC_OP_AND && rec->op <= SHC_OP_XOR) ||
        (rec->op >= SHC_OP_FADD && rec->op <= SHC_OP_FDIV) ||
        rec->op == SHC_OP_FMAC || rec->op == SHC_OP_FIPR ||
        rec->op == SHC_OP_FTRV) {
        if (rec->u2.ea2 != 0 && SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG) {
            ADD_REGISTER(use, rec->u2.ea2->base);
        }
    }
    if ((rec->op >= SHC_OP_SHAL && rec->op <= SHC_OP_ROTCL) ||
        (rec->op >= SHC_OP_SHAR && rec->op <= SHC_OP_ROTCR) ||
        rec->op == SHC_OP_DT ||
        (rec->op >= SHC_OP_FNEG && rec->op <= SHC_OP_FSQRT) ||
        rec->op == SHC_OP_FSRRA) {
        if (rec->u1.ea1 != 0 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG) {
            ADD_REGISTER(use, rec->u1.ea1->base);
        }
    }
    if (rec->op == SHC_OP_TAS ||
        ((rec->op >= SHC_OP_AND && rec->op <= SHC_OP_XOR) && rec->u2.ea2 != 0 &&
         SHC_EA_MODE(rec->u2.ea2) == SHC_EA_GBR_INDEXED)) {
        ADD_FIXED_REGISTER(use, SHCPEP_REG_MEMORY);
    }
    // The incoming T supplies the carry, borrow or shifted bit.
    if (rec->op == SHC_OP_ROTCL || rec->op == SHC_OP_ROTCR ||
        rec->op == SHC_OP_ADDC || rec->op == SHC_OP_SUBC ||
        rec->op == SHC_OP_NEGC) {
        ADD_FIXED_REGISTER(use, SHC_REG_SR);
    }
    if (rec->op == SHC_OP_CASEJMP ||
        (rec->op >= SHC_OP_JUMP && rec->op <= SHC_OP_JUMPF) ||
        (rec->op >= SHC_OP_BF && rec->op <= SHC_OP_BRAF &&
         rec->op != SHC_OP_JMP && rec->op != SHC_OP_RTS)) {
        ADD_FIXED_REGISTER(use, SHC_REG_PC);
    }
    // Replacing a register still reads it when it supplies the
    // source address or overlaps the source register.
    if (rec->op == SHC_OP_MOV || rec->op == SHC_OP_SWAP ||
        (rec->op >= SHC_OP_NEG && rec->op <= SHC_OP_EXTU) ||
        rec->op == SHC_OP_NOT || rec->op == SHC_OP_FMOV) {
        if (rec->u2.ea2 != 0 && SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
            operand_uses_register(rec, rec->u2.ea2->base, 1) == 1) {
            ADD_REGISTER(use, rec->u2.ea2->base);
        }
    }
#if SHC_RELEASE >= 5026
    if (rec->op == SHC_OP_FPRSET) {
        // The four vector masks cover FR0 through FR15.
        ADD_FIXED_REGISTER(use, SHC_REG_FV0);
        ADD_FIXED_REGISTER(use, SHC_REG_FV4);
        ADD_FIXED_REGISTER(use, SHC_REG_FV8);
        ADD_FIXED_REGISTER(use, SHC_REG_FV12);
        ADD_FIXED_REGISTER(use, SHC_REG_FPSCR);
    }
    if (rec->op == SHC_OP_EXTST && rec->u2.ea2 != 0 &&
        SHC_EA_MODE(rec->u2.ea2) == SHC_EA_INDIRECT) {
        ADD_REGISTER(use, rec->u2.ea2->base);
    }
#endif
}
