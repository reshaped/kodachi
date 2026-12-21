// The choice of the scratch GPR that a template's move or a transfer needs.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

// From R04 on, the Windows build compiles count_clear_mask_bits here too, ahead
// of choose_move_entry_register. VC6 then shares the tails of the register
// choices, as the originals do. The copy that is linked is the one compiled
// with invalidate_slot_registers.
#if SHC_VC6
#include "../scratch/count_clear_mask_bits.inc"
#endif

// Whether MOV.L, for a value of type t, reaches displacement d.
#define FITS_LONG_DISP(t, d)                                                   \
    (SHCGEN_ALIGN_IS_4(t) && (d) > 0 && (d) <= SHCGEN_MAX_DISP_LONG)

// Choose a GPR outside excluded, R0 first, or no register at all. Either sets
// reg and found.
#define CHOOSE_FROM_R0()                                                       \
    g_last_chosen_reg = -1;                                                    \
    reg = choose_general_register(excluded, SHCGEN_R0_MASK, 1);                \
    found = (reg != -1)
#define CHOOSE_NONE()                                                          \
    reg = -1;                                                                  \
    found = 1

// The register cache learns that reg holds ea's value as an immediate: an
// address's displacement, labels included, or a symbol's address.
#define RECORD_AS_CONSTANT(ea)                                                 \
    immediate = copy_ea(ea);                                                   \
    immediate->type = SHCGEN_EA_WITH_MODE(immediate->type, SHC_EA_IMMEDIATE);  \
    record_constant_in_register(immediate, (int)reg, node);                    \
    free_ea(immediate)

// Whether the register cache learns that a symbol's load, of type t, leaves the
// symbol's address in its scratch. From R31 on, a double's doesn't count.
#if SHC_RELEASE >= 5031
#define RECORDS_LOADED_ADDRESS(t) (!SHCGEN_LOAD_STORE_DOUBLE(t))
#else
#define RECORDS_LOADED_ADDRESS(t) 1
#endif

// The cases that the compilers need in different places. A load of a symbol in
// one of GBR's sections into R0 needs no scratch. Any other load of a symbol
// takes one, R0 first for a GBR symbol bound for a GPR.
#define SYMBOL_LOAD_CASE                                                       \
    case SHCGEN_EA_DIRECT_MEMORY:                                              \
        if (SHCGEN_EA_MODE(dst) == SHC_EA_REG && dst->base == SHC_REG_R0 &&    \
            SHCGEN_IN_GBR_SECTION(src)) {                                      \
            CHOOSE_NONE();                                                     \
            break;                                                             \
        }                                                                      \
        if (SHCGEN_LOAD_STORE_FLOAT(value_type) ||                             \
            SHCGEN_LOAD_STORE_DOUBLE(value_type)) {                            \
            preferred_mask = 0;                                                \
            ascending = 0;                                                     \
        } else if (SHCGEN_IN_GBR_SECTION(src)) {                               \
            preferred_mask = SHCGEN_R0_MASK;                                   \
            ascending = 1;                                                     \
        } else {                                                               \
            preferred_mask = 0;                                                \
            ascending = 0;                                                     \
        }                                                                      \
        excluded |= ea_register_mask(dst);                                     \
        reg = choose_general_register(excluded, (int)preferred_mask,           \
                                      (int)ascending);                         \
        found = (reg != -1);                                                   \
        if ((unsigned short)found == 1) {                                      \
            if (!SHCGEN_IN_GBR_SECTION(src) ||                                 \
                (reg != SHC_REG_R0 && (SHCGEN_EA_MODE(dst) != SHC_EA_REG ||    \
                                       dst->base != SHC_REG_R0))) {            \
                immediate = copy_ea(src);                                      \
                immediate->type =                                              \
                    SHCGEN_EA_WITH_MODE(immediate->type, SHC_EA_IMMEDIATE);    \
                if (RECORDS_LOADED_ADDRESS(value_type)) {                      \
                    record_constant_in_register(immediate, (int)reg, node);    \
                }                                                              \
                free_ea(immediate);                                            \
            }                                                                  \
        }                                                                      \
        break;

#define REGISTER_CASES                                                         \
    case SHC_EA_REG:                                                           \
    case SHC_EA_POSTINC:                                                       \
        CHOOSE_NONE();                                                         \
        break;

// Only a double moved through a DR takes a scratch.
#define INDIRECT_CASES                                                         \
    case SHC_EA_INDIRECT:                                                      \
    case SHC_EA_INDEXED:                                                       \
        if (SHCGEN_LOAD_STORE_DOUBLE(value_type)) {                            \
            CHOOSE_FROM_R0();                                                  \
        } else {                                                               \
            CHOOSE_NONE();                                                     \
        }                                                                      \
        break;

// Whether a float constant of type t always comes from a literal, through a
// GPR. It does from R31 on where the request leaves the SH-4's precision open.
// Elsewhere FLDI0 and FLDI1 load 0.0f and 1.0f without a scratch.
#if SHC_RELEASE >= 5031
#define IS_LITERAL_FLOAT(t)                                                    \
    (SHCGEN_DOUBLE_IN_REGS(g_request) &&                                       \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&                         \
     g_request->fpu_precision == SHCGEN_PRECISION_DEFAULT)
#else
#define IS_LITERAL_FLOAT(t) 0
#endif
// The double immediate's label, and the tests of a double and of such a float.
// R10 has neither.
#if SHC_RELEASE == 5010
#define DOUBLE_IMMEDIATE_CASE
#else
#define DOUBLE_IMMEDIATE_CASE                                                  \
    case SHCGEN_EA_DOUBLE_IMMEDIATE:                                           \
        if (SHCGEN_LOAD_STORE_DOUBLE(value_type)) {                            \
            CHOOSE_FROM_R0();                                                  \
        } else if (IS_LITERAL_FLOAT(value_type)) {                             \
            CHOOSE_FROM_R0();                                                  \
        } else
#endif
// The immediate case falls through to the double-immediate case.
#define CONSTANT_CASES                                                         \
    case SHC_EA_IMMEDIATE:                                                     \
        record_constant_in_register(src, (int)dst->base, node);                \
        DOUBLE_IMMEDIATE_CASE                                                  \
        if (SHCGEN_LOAD_STORE_FLOAT(value_type)) {                             \
            disp = src->disp;                                                  \
            if (disp == g_float_one_bits || disp == g_float_zero_bits) {       \
                CHOOSE_NONE();                                                 \
            } else {                                                           \
                CHOOSE_FROM_R0();                                              \
            }                                                                  \
        } else {                                                               \
            CHOOSE_NONE();                                                     \
        }                                                                      \
        break;

// Whether b is a scratch register that no variable holds, and then b itself.
// VC4.1 builds R10's original only where var takes b.
#if SHC_VC4 && SHC_RELEASE == 5010
#define IS_SCRATCH_BASE(b, var) SHCGEN_TEMP_REG_FROM(((var) = (b)), var)
#define PUSHED_BASE(b, var) (var)
#else
#define IS_SCRATCH_BASE(b, var) SHCGEN_IS_TEMP_REG(b)
#define PUSHED_BASE(b, var) (b)
#endif

// The load's cases before and after its displacement's.
#if SHC_VC6
#define CASES_BEFORE_DISP SYMBOL_LOAD_CASE REGISTER_CASES CONSTANT_CASES
#define CASES_AFTER_DISP INDIRECT_CASES
#elif SHC_VC4 && SHC_RELEASE == 5010
#define CASES_BEFORE_DISP CONSTANT_CASES
#define CASES_AFTER_DISP SYMBOL_LOAD_CASE
#else
#define CASES_BEFORE_DISP REGISTER_CASES INDIRECT_CASES
#define CASES_AFTER_DISP SYMBOL_LOAD_CASE CONSTANT_CASES
#endif

unsigned short SHC_CDECL choose_move_entry_register(
    shcgen_ea *src, shcgen_ea *dst, unsigned char slot, shcgen_node *node,
    unsigned short op, signed char value_type, unsigned int excluded,
    shcgen_node *account_node)
{
    unsigned short old_op;
    short reg;
    int disp;
    // VC6 builds the originals of R04 and later only when found is an int. The
    // tests read it as an unsigned short. With found == 1, R04's function has
    // 3888 bytes, not 3889.
#if SHC_VC6
    int found;
#else
    unsigned short found;
#endif
    unsigned int original_exclusions;
    shcgen_ea *immediate;
    short ascending;
    short preferred_mask;
    unsigned int source_mask;

    // A test's report_stage_message may return from an op or a mode that no
    // case takes. The native build then gives 0 and charges nothing.
    SHCGEN_HOST_INIT(found, 0);
    SHCGEN_HOST_INIT(reg, -1);
    // Every register chosen afresh avoids src's registers too. A push of an
    // indexed address may instead reuse one of them that the caller's own
    // excluded leaves free.
    original_exclusions = excluded;
    source_mask = ea_register_mask(src);
    old_op = op;
    excluded = original_exclusions | source_mask;

    // An operand with SHCGEN_EA_ADDRESS loads as the address, a pointer. The
    // originals test old_op twice here.
    if (old_op == SHCGEN_MACRO_LOAD_REGISTER &&
        (src->type & SHCGEN_EA_ADDRESS) != 0) {
        value_type = SHCGEN_TY_POINTER;
        if (old_op == SHCGEN_MACRO_LOAD_REGISTER) {
            op = SHCGEN_MACRO_LOAD_ADDRESS;
        }
    }

    switch (op) {
    case SHCGEN_MACRO_LOAD_REGISTER:
    case SHCGEN_MACRO_LOAD_ALIGNED:
    case SHCGEN_MACRO_LOAD_LONG:
        switch ((signed char)SHCGEN_EA_MODE(src)) {
            CASES_BEFORE_DISP
        case SHC_EA_DISP:
            disp = src->disp;
            if (SHCGEN_LOAD_STORE_DOUBLE(value_type)) {
                CHOOSE_FROM_R0();
            } else if (SHCGEN_LOAD_STORE_FLOAT(value_type)) {
                if (src->base == SHCGEN_FRAME_BASE || disp != 0 ||
                    src->labels != 0) {
                    CHOOSE_FROM_R0();
                } else {
                    CHOOSE_NONE();
                }
                break;
            } else if (SHCGEN_EA_IS_FRAME(src) || src->labels != 0 ||
                       (disp != 0 && !FITS_LONG_DISP(value_type, disp) &&
                        ((src->base != SHC_REG_R0 || dst->base != SHC_REG_R0) ||
                         !SHCGEN_FITS_NARROW_DISP(value_type, disp)) &&
                        (src->base == SHC_REG_R0 || src->base == dst->base ||
                         (excluded & SHCGEN_R0_MASK) == 0))) {
                CHOOSE_FROM_R0();
                if ((unsigned short)found == 1 && !SHCGEN_EA_IS_FRAME(src)) {
                    // reg holds src's displacement alone, as an index, in two
                    // cases: reg is R0 and no MOV.B or MOV.W reaches src, or
                    // reg is another register and the base is R0.
                    if ((reg == SHC_REG_R0 &&
                         (src->labels != 0 ||
                          !SHCGEN_FITS_NARROW_DISP(value_type, src->disp))) ||
                        (reg != SHC_REG_R0 && src->base == SHC_REG_R0)) {
                        RECORD_AS_CONSTANT(src);
                    }
                }
#if SHC_VC4 && SHC_RELEASE == 5010
                break;
            }
            // fall through
        case SHC_EA_REG:
        case SHC_EA_INDIRECT:
        case SHC_EA_POSTINC:
        case SHC_EA_INDEXED:
            CHOOSE_NONE();
            break;
#else
            } else {
                CHOOSE_NONE();
            }
            break;
#endif
            CASES_AFTER_DISP
        default:
            report_stage_message(SHCGEN_MSG_BAD_MOVE_MODE, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
            break;
        }
        // A scratch that is dst's own register is overwritten by the load.
        if ((unsigned short)found == 1 && reg == (short)dst->base) {
            invalidate_register_contents(SHCGEN_REG_BIT(reg));
        }
        break;

    case SHCGEN_MACRO_LOAD_ADDRESS:
        // The address of @(disp,Rn) needs a scratch only where dst is Rn and
        // one ADD #imm can't add disp. A frame slot's address needs none. VC6
        // builds the originals of R04 and later only with that test first: with
        // the other arm the function has 3897 bytes for 3889. VC4.1 builds the
        // earlier ones from either.
        switch ((signed char)SHCGEN_EA_MODE(src)) {
        case SHC_EA_DISP:
#if SHC_VC6
            if (!SHCGEN_EA_IS_FRAME(src) &&
                (src->labels != 0 || src->disp < SHCGEN_MIN_ADD_IMMEDIATE ||
                 src->disp > SHCGEN_MAX_ADD_IMMEDIATE) &&
                src->base == dst->base) {
#else
            if (SHCGEN_EA_IS_FRAME(src) ||
                (src->labels == 0 && src->disp >= SHCGEN_MIN_ADD_IMMEDIATE &&
                 src->disp <= SHCGEN_MAX_ADD_IMMEDIATE) ||
                dst->base != src->base) {
                CHOOSE_NONE();
            } else {
#endif
                reg = choose_general_register(excluded, 0, 0);
                found = (reg != -1);
                if ((unsigned short)found == 1 && !SHCGEN_EA_IS_FRAME(src)) {
                    RECORD_AS_CONSTANT(src);
                }
#if SHC_VC6
            } else {
                CHOOSE_NONE();
#endif
            }
            break;
        case SHCGEN_EA_DIRECT_MEMORY:
            reg = (short)dst->base;
            RECORD_AS_CONSTANT(src);
            // fall through
        case SHC_EA_INDEXED:
            CHOOSE_NONE();
            break;
        default:
            report_stage_message(SHCGEN_MSG_BAD_MOVE_MODE, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
            break;
        }
        if ((unsigned short)found == 1 && reg == (short)dst->base) {
            invalidate_register_contents(SHCGEN_REG_BIT(reg));
        }
        break;

    case SHCGEN_MACRO_STORE_REGISTER:
    case SHCGEN_MACRO_STORE_POINTER:
    case SHCGEN_MACRO_STORE_ALIGNED:
        // dst's registers hold the address. src's, which hold the value, are
        // excluded already.
        excluded |= ea_register_mask(dst);
        switch ((signed char)SHCGEN_EA_MODE(dst)) {
#if !SHC_VC4 || SHC_RELEASE != 5010
            INDIRECT_CASES
#endif
        case SHC_EA_DISP:
            if (SHCGEN_LOAD_STORE_DOUBLE(value_type)) {
                CHOOSE_FROM_R0();
                break;
            }
            if (SHCGEN_LOAD_STORE_FLOAT(value_type)) {
                if (dst->base == SHCGEN_FRAME_BASE || dst->disp != 0 ||
                    dst->labels != 0) {
                    CHOOSE_FROM_R0();
                } else {
                    CHOOSE_NONE();
                }
                break;
            }
            if (dst->base == SHCGEN_FRAME_BASE || dst->labels != 0 ||
                (dst->disp != 0 && !FITS_LONG_DISP(value_type, dst->disp))) {
                if (dst->base == SHC_REG_R0) {
                    reg = choose_general_register(excluded, 0, 0);
                    found = (reg != -1);
                } else if (src->base == SHC_REG_R0 &&
                           dst->base != SHCGEN_FRAME_BASE && dst->labels == 0 &&
                           SHCGEN_FITS_NARROW_DISP(value_type, dst->disp)) {
                    // MOV.B and MOV.W store from R0, where the value is
                    // already. The slot gets R0, whatever excluded holds.
                    reg = SHC_REG_R0;
                    found = 1;
                } else {
                    CHOOSE_FROM_R0();
                    if ((unsigned short)found == 1 &&
                        !SHCGEN_EA_IS_FRAME(dst) && reg == SHC_REG_R0 &&
                        (dst->labels != 0 ||
                         !SHCGEN_FITS_NARROW_DISP(value_type, dst->disp))) {
                        RECORD_AS_CONSTANT(dst);
                    }
                }
                break;
            }
            // fall through
#if SHC_VC4 && SHC_RELEASE == 5010
        case SHC_EA_INDIRECT:
        case SHC_EA_INDEXED:
#endif
        case SHC_EA_REG:
        case SHC_EA_PREDEC:
            CHOOSE_NONE();
            break;
        case SHCGEN_EA_DIRECT_MEMORY:
            if (SHCGEN_EA_MODE(src) == SHC_EA_REG && src->base == SHC_REG_R0 &&
                SHCGEN_IN_GBR_SECTION(dst)) {
                CHOOSE_NONE();
                break;
            }
            if (SHCGEN_LOAD_STORE_FLOAT(value_type) ||
                SHCGEN_LOAD_STORE_DOUBLE(value_type)) {
                preferred_mask = 0;
                ascending = 0;
            } else if (SHCGEN_IN_GBR_SECTION(dst)) {
                preferred_mask = SHCGEN_R0_MASK;
                ascending = 1;
            } else {
                preferred_mask = 0;
                ascending = 0;
            }
            reg = choose_general_register(excluded, (int)preferred_mask,
                                          (int)ascending);
            found = (reg != -1);
            if ((unsigned short)found == 1) {
                if (!SHCGEN_IN_GBR_SECTION(dst) ||
                    (reg != SHC_REG_R0 && (SHCGEN_EA_MODE(src) != SHC_EA_REG ||
                                           src->base != SHC_REG_R0))) {
                    RECORD_AS_CONSTANT(dst);
                }
            }
            break;
        default:
            report_stage_message(SHCGEN_MSG_BAD_MOVE_MODE, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
            break;
        }
        break;

    case SHCGEN_MACRO_PUSH_RESULT_ADDRESS:
        if ((node->desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
            reg = choose_general_register(excluded, 0, 0);
            found = (reg != -1);
            break;
        }
        // fall through
    case SHCGEN_MACRO_PUSH_ADDRESS:
        if (!SHCGEN_EA_IS_FRAME(src) &&
            (SHCGEN_EA_MODE(src) == SHC_EA_INDIRECT ||
             (SHCGEN_EA_MODE(src) == SHC_EA_DISP && src->disp == 0 &&
              src->labels == 0))) {
            CHOOSE_NONE();
        } else {
            // The push computes an indexed src's address into its index where
            // the caller left that free, or else into its base where that is
            // free and no variable holds it. From R31 on, the cache forgets the
            // register reused.
            if (SHCGEN_EA_MODE(src) == SHC_EA_INDEXED &&
                (original_exclusions & SHCGEN_REG_BIT(src->index)) == 0) {
                reg = (short)src->index;
#if SHC_RELEASE >= 5031
                invalidate_register_contents(SHCGEN_REG_BIT(reg));
#endif
            } else if (SHCGEN_EA_MODE(src) == SHC_EA_INDEXED &&
                       IS_SCRATCH_BASE(src->base, value_type) &&
                       (original_exclusions & SHCGEN_REG_BIT(src->base)) == 0) {
                reg = (short)PUSHED_BASE(src->base, value_type);
#if SHC_RELEASE >= 5031
                invalidate_register_contents(SHCGEN_REG_BIT(reg));
#endif
            } else {
                reg = choose_general_register(excluded, 0, 0);
            }
            found = (reg != -1);
        }
        break;

    default:
        report_stage_message(SHCGEN_MSG_BAD_REGISTER_SPEC, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        break;
    }

    if (reg != -1) {
        // VC4.1 builds R28's original only through a local.
#if SHC_VC4 && SHC_RELEASE == 5028
        shcgen_node_desc *desc;

        desc = account_node->desc;
        desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
#else
        account_node->desc->temp_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
#endif
    }
    if ((unsigned short)found == 1) {
        switch (slot & SHCGEN_SLOT_GROUP_MASK) {
        case SHCGEN_SLOT_TEMPLATE:
            node->desc->template_regs[(int)(signed char)slot &
                                      SHCGEN_SLOT_INDEX_MASK] =
                (signed char)reg;
            break;
        case SHCGEN_SLOT_TEMPLATE_MOVE:
            node->desc->template_move_regs[(int)(signed char)slot &
                                           SHCGEN_SLOT_INDEX_MASK] =
                (signed char)reg;
            break;
        case SHCGEN_SLOT_TRANSFER:
            node->desc->transfer_regs[(int)(signed char)slot &
                                      SHCGEN_SLOT_INDEX_MASK] =
                (signed char)reg;
            break;
        case SHCGEN_SLOT_TRANSFER_MOVE:
            node->desc->transfer_move_regs[(int)(signed char)slot &
                                           SHCGEN_SLOT_INDEX_MASK] =
                (signed char)reg;
            break;
        case SHCGEN_SLOT_ADDRESS:
            node->desc->addr_reg = (signed char)reg;
            break;
        case SHCGEN_SLOT_FORCED_PUSH:
            node->desc->forced_push_regs[(int)(signed char)slot &
                                         SHCGEN_SLOT_INDEX_MASK] =
                (signed char)reg;
            break;
        case SHCGEN_SLOT_SAVED_MOVE:
            node->desc->saved_move_reg = (signed char)reg;
            break;
        case SHCGEN_SLOT_CONDITION:
            node->desc
                ->cond_regs[(int)(signed char)slot & SHCGEN_SLOT_INDEX_MASK] =
                (signed char)reg;
            break;
        default:
            report_stage_message(SHCGEN_MSG_BAD_REGISTER_SPEC, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
            break;
        }
    }
    return (unsigned short)found;
}
