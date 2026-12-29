// The choice of the registers that a template's reg_spec requests for its
// slots.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_crt.h"
#include "shcgen_emit.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// The operand codes of template_regs[0] to [4] as plain registers. Other codes
// name the same slots in another mode or with a displacement.
#define OPERAND_SLOT0_REG 0x5e
#define OPERAND_SLOT1_REG 0x5f
#define OPERAND_SLOT2_REG 0x60
#define OPERAND_SLOT3_REG 0x61
#define OPERAND_SLOT4_REG 0x62
#define IS_TEMPLATE_REGISTER(code)                                             \
    ((code) == OPERAND_SLOT0_REG || (code) == OPERAND_SLOT1_REG ||             \
     (code) == OPERAND_SLOT2_REG || (code) == OPERAND_SLOT3_REG ||             \
     (code) == OPERAND_SLOT4_REG)
#define TEMPLATE_SLOT(code) SHCGEN_REG_SLOT(SHCGEN_OPERAND_DESC(code))

// Whether a request is for a GPR. VC4.1 and VC6 build the originals of R32 and
// later only where it tests the two floating-point bits apart.
#if SHC_RELEASE >= 5031
#define SLOT_USES_GPR(spec)                                                    \
    (((spec) & SHCGEN_SPEC_FLOAT) == 0 &&                                      \
     ((spec) & SHCGEN_SPEC_FLOAT_PAIR) == 0)
#else
#define SLOT_USES_GPR(spec) (((spec) & SHCGEN_SPEC_FLOAT_MASK) == 0)
#endif

// Prefer gprs for a GPR, and fprs for an FPR. VC4.1 builds R10's original only
// where the FPR comes first.
#if SHC_VC4 && SHC_RELEASE == 5010
#define PREFER(spec, gprs, fprs)                                               \
    if (!SLOT_USES_GPR(spec)) {                                                \
        pref_mask = (fprs);                                                    \
    } else {                                                                   \
        pref_mask = (gprs);                                                    \
    }
#else
#define PREFER(spec, gprs, fprs)                                               \
    if (SLOT_USES_GPR(spec)) {                                                 \
        pref_mask = (gprs);                                                    \
    } else {                                                                   \
        pref_mask = (fprs);                                                    \
    }
#endif

// A request's kind.
#define SPEC_KIND(spec) SHCGEN_KEPT(spec_kind, (spec) & SHCGEN_SPEC_KIND_MASK)

// Four ways to give the slot the base register of n's result, and four to keep
// the request off that result's registers. They differ in the locals that they
// go through.
#define BASE_BY_RESULT(n) slot_regs[slot] = SHCGEN_RESULT_EA((n)->desc)->base
#define BASE_BY_DESC(n)                                                        \
    desc = (n)->desc;                                                          \
    slot_regs[slot] = SHCGEN_RESULT_EA(desc)->base
#define BASE_BY_EA(n)                                                          \
    opnd_ea = (n)->desc->mem_ea;                                               \
    slot_regs[slot] = SHCGEN_RESULT_FROM((n)->desc, opnd_ea)->base
#define BASE_BY_DESC_AND_EA(n)                                                 \
    desc = (n)->desc;                                                          \
    opnd_ea = SHCGEN_RESULT_EA(desc);                                          \
    slot_regs[slot] = opnd_ea->base
#define EXCLUDE_BY_RESULT(n)                                                   \
    excl_mask |= ea_register_mask(SHCGEN_RESULT_EA((n)->desc))
#define EXCLUDE_BY_DESC(n)                                                     \
    desc = (n)->desc;                                                          \
    excl_mask |= ea_register_mask(SHCGEN_RESULT_EA(desc))
#define EXCLUDE_BY_EA(n)                                                       \
    opnd_ea = (n)->desc->mem_ea;                                               \
    excl_mask |= ea_register_mask(SHCGEN_RESULT_FROM((n)->desc, opnd_ea))
#define EXCLUDE_BY_EXTRA_MEM(n)                                                \
    extra_mem = (n)->desc->mem_ea;                                             \
    excl_mask |= ea_register_mask(SHCGEN_RESULT_FROM((n)->desc, extra_mem))

// Which way each operand takes. VC4.1 builds each original before R04 only with
// its own ways, and VC6 the later ones with any.
#if SHC_VC4 && SHC_RELEASE == 5101
#define LEFT_BASE BASE_BY_DESC
#define RIGHT_BASE BASE_BY_RESULT
#define THIRD_BASE BASE_BY_DESC
#define FOURTH_BASE BASE_BY_EA
#define EXCLUDE_LEFT(n)                                                        \
    left_source = (n);                                                         \
    desc = (n)->desc;                                                          \
    opnd_ea = left_source->desc->mem_ea;                                       \
    excl_mask |= ea_register_mask(SHCGEN_RESULT_FROM(desc, opnd_ea))
#define EXCLUDE_RIGHT EXCLUDE_BY_RESULT
#define EXCLUDE_THIRD EXCLUDE_BY_RESULT
#define EXCLUDE_FOURTH EXCLUDE_BY_EA
#elif SHC_VC4 && SHC_RELEASE == 5010
#define LEFT_BASE BASE_BY_DESC
#define RIGHT_BASE BASE_BY_EA
#define THIRD_BASE BASE_BY_EA
#define FOURTH_BASE(n)                                                         \
    opnd_ea = (n)->desc->mem_ea;                                               \
    opnd_ea = SHCGEN_RESULT_FROM((n)->desc, opnd_ea);                          \
    slot_regs[slot] = opnd_ea->base
#define EXCLUDE_LEFT EXCLUDE_BY_DESC
#define EXCLUDE_RIGHT EXCLUDE_BY_EA
#define EXCLUDE_THIRD EXCLUDE_BY_EXTRA_MEM
#define EXCLUDE_FOURTH EXCLUDE_BY_EA
#elif SHC_VC4 && SHC_RELEASE >= 5031
#define LEFT_BASE BASE_BY_DESC
#define RIGHT_BASE BASE_BY_DESC
#define THIRD_BASE BASE_BY_RESULT
#define FOURTH_BASE BASE_BY_EA
#define EXCLUDE_LEFT EXCLUDE_BY_EA
#define EXCLUDE_RIGHT EXCLUDE_BY_EA
#define EXCLUDE_THIRD EXCLUDE_BY_EXTRA_MEM
#define EXCLUDE_FOURTH EXCLUDE_BY_EXTRA_MEM
#else
#define LEFT_BASE BASE_BY_DESC_AND_EA
#define RIGHT_BASE BASE_BY_DESC_AND_EA
#define THIRD_BASE BASE_BY_DESC_AND_EA
#define FOURTH_BASE BASE_BY_DESC_AND_EA
#define EXCLUDE_LEFT EXCLUDE_BY_DESC
#if SHC_VC4 && SHC_RELEASE == 5028
#define EXCLUDE_RIGHT EXCLUDE_BY_DESC
#else
#define EXCLUDE_RIGHT EXCLUDE_BY_EA
#endif
#define EXCLUDE_THIRD EXCLUDE_BY_EXTRA_MEM
#define EXCLUDE_FOURTH EXCLUDE_BY_EA
#endif

// FIRST_SPEC holds the request while it is tested for zero and for a reuse.
// INDEX_LOCAL holds the operand that an OPERAND request names. EXCLUDE_SLOT
// keeps the request off slot n's register. VC4.1 stores spec to the frame and
// tests spec_kind in its register, as the originals of R32 to R03 do, only by a
// volatile store.
#if SHC_VC4 && SHC_RELEASE >= 5031
#define FIRST_SPEC spec_kind
#define STORE_SPEC() *(volatile unsigned int *)&spec = spec_kind
#define INDEX_LOCAL named_operand
#define NTH_OPERAND_INDEX(spec) named_operand
#define EXCLUDE_SLOT(n)                                                        \
    reg_byte = slot_regs[n];                                                   \
    excl_mask |= SHCGEN_REG_MASK32(reg_byte)
#define ADD_CHOSEN(r) chosen_mask |= SHCGEN_REG_MASK32(r)
#else
#define FIRST_SPEC spec
#define STORE_SPEC()
#define INDEX_LOCAL selector_or_mask
#if SHC_VC4 && SHC_RELEASE == 5010
#define NTH_OPERAND_INDEX(spec) selector_or_mask
#else
#define NTH_OPERAND_INDEX(spec) ((spec) & SHCGEN_SPEC_LOW_MASK)
#endif
#define EXCLUDE_SLOT(n) excl_mask |= SHCGEN_REG_MASK32(slot_regs[n])
#define ADD_CHOSEN(r)                                                          \
    used = SHCGEN_REG_MASK32(r);                                               \
    chosen_mask |= used
#endif
#define OPERAND_INDEX(spec)                                                    \
    SHCGEN_KEPT(INDEX_LOCAL, (spec) & SHCGEN_SPEC_LOW_MASK)

// The groups that the two compilers need in different places.
#define TEMPLATE_MOVE_CASE                                                     \
    case SHCGEN_SLOT_TEMPLATE_MOVE:                                            \
        slot_regs = node->desc->template_move_regs;                            \
        break;
#define TRANSFER_MOVE_CASE                                                     \
    case SHCGEN_SLOT_TRANSFER_MOVE:                                            \
        slot_regs = node->desc->transfer_move_regs;                            \
        break;

void SHC_CDECL assign_template_slot_registers(
    shcgen_node *node, shcgen_tmpl_header *tmpl, unsigned char slot_kind,
    shcgen_ea *extra0, shcgen_ea *extra1, int operand_regs,
    shcgen_node *account_node)
{
    // VC4.1 builds the originals before R04 only with these locals in five
    // orders.
#if SHC_VC4 && SHC_RELEASE == 5101
    short first_slot;
    unsigned short second_mask;
    short slot_idx;
    unsigned short first_reg_bit;
    signed char swap;
    unsigned short first_mask;
    short second_slot;
    short found_pair;
    unsigned short second_reg_bit;
    shcgen_node *left_opnd;
    shcgen_node *extra_opnd;
    signed char *slot_regs;
    short result_slot;
    unsigned char result;
    short target_reg;
    shcgen_tmpl_entry *entry;
    const volatile shcgen_node *left_source;
    short result_slot_known;
    unsigned int chosen_mask;
    shcgen_node *right_opnd;
    int target_mask;
    shcgen_node_desc *desc;
    unsigned short opnd_idx;
    short slot;
    short i;
    int selector_or_mask;
    unsigned int spec;
    int spec_kind;
    unsigned int excl_mask;
    int named_operand;
    short pref_mask;
    short chosen_reg;
    unsigned int used;
    signed char reg_byte;
    shcgen_ea *opnd_ea;
    unsigned int ascending;
    int float_all;
    int float_mask;
#elif SHC_VC4 && SHC_RELEASE >= 5031
    short first_slot;
    short slot_idx;
    unsigned short second_mask;
    unsigned short first_reg_bit;
    signed char swap;
    unsigned short first_mask;
    short second_slot;
    short found_pair;
    unsigned short second_reg_bit;
    shcgen_node *left_opnd;
    shcgen_node *extra_opnd;
    signed char *slot_regs;
    short result_slot;
    unsigned char result;
    short target_reg;
    int target_mask;
    shcgen_ea *extra_mem;
    short result_slot_known;
    unsigned int chosen_mask;
    shcgen_node *right_opnd;
    shcgen_tmpl_entry *entry;
    shcgen_ea *opnd_ea;
    unsigned short opnd_idx;
    short slot;
    short i;
    int selector_or_mask;
    unsigned int spec;
    int spec_kind;
    unsigned int excl_mask;
    int named_operand;
    short pref_mask;
    short chosen_reg;
    unsigned int used;
    signed char reg_byte;
    shcgen_node_desc *desc;
    unsigned int ascending;
    int float_all;
    int float_mask;
#elif SHC_VC4 && SHC_RELEASE == 5028
    shcgen_node *right_opnd;
    shcgen_ea *opnd_ea;
    unsigned int ascending;
    short chosen_reg;
    shcgen_node *left_opnd;
    short target_reg;
    unsigned int float_all;
    unsigned int spec_kind;
    unsigned int excl_mask;
    shcgen_tmpl_entry *entry;
    unsigned short opnd_idx;
    short result_slot_known;
    shcgen_ea *extra_mem;
    unsigned int chosen_mask;
    short slot;
    int float_mask;
    int selector_or_mask;
    signed char *slot_regs;
    signed char reg_byte;
    unsigned int spec;
    int target_mask;
    shcgen_node *extra_opnd;
    unsigned char result;
    short pref_mask;
    shcgen_node_desc *desc;
    short i;
    short result_slot;
    unsigned int used;
#elif SHC_VC4 && SHC_RELEASE == 5026
    shcgen_node *left_opnd;
    shcgen_node *right_opnd;
    shcgen_node *extra_opnd;
    short result_slot;
    unsigned char result;
    short target_reg;
    int target_mask;
    short result_slot_known;
    unsigned int chosen_mask;
    signed char *slot_regs;
    shcgen_tmpl_entry *entry;
    unsigned short opnd_idx;
    short slot;
    short i;
    int selector_or_mask;
    unsigned int spec;
    shcgen_ea *extra_mem;
    unsigned int spec_kind;
    short pref_mask;
    short chosen_reg;
    unsigned int used;
    unsigned int excl_mask;
    shcgen_node_desc *desc;
    shcgen_ea *opnd_ea;
    unsigned int ascending;
    int float_all;
    signed char reg_byte;
    int float_mask;
#else
    shcgen_node *left_opnd;
    shcgen_node *right_opnd;
    shcgen_node *extra_opnd;
    signed char *slot_regs;
    short result_slot;
    unsigned char result;
    short target_reg;
#if !defined(_MSC_VER)
    unsigned int target_mask;
#else
    int target_mask;
#endif
    short result_slot_known;
    unsigned int chosen_mask;
    shcgen_tmpl_entry *entry;
#if SHC_RELEASE != 5010
    unsigned short opnd_idx;
#endif
    short slot;
    short i;
    unsigned int spec;
    unsigned int spec_kind;
    unsigned int excl_mask;
    int selector_or_mask;
    short pref_mask;
    short chosen_reg;
    shcgen_ea *extra_mem;
    unsigned int used;
    signed char reg_byte;
    shcgen_node_desc *desc;
    shcgen_ea *opnd_ea;
    unsigned int ascending;
#if SHC_RELEASE != 5010
    int float_all;
#endif
    int float_mask;
#endif
    // The EXCLUDE_EXTRA tests below read extra0 and extra1 through these. VC6
    // then loads each once there and passes that register on, as the originals
    // of R04 and later do. Without them the function is 4 bytes longer.
#if SHC_VC6
    shcgen_ea *volatile *first_extra = &extra0;
    shcgen_ea *volatile *second_extra = &extra1;
#endif
#if SHC_RELEASE != 5010
    signed char slot_uses[SHCGEN_TEMPLATE_REG_COUNT];
#endif
    signed char slot_state[SHCGEN_TEMPLATE_REG_COUNT];

    SHCGEN_HOST_INIT(slot_regs, 0);
    SHCGEN_HOST_INIT(chosen_reg, -1);
    left_opnd = node->child;
    right_opnd = node->child != 0 ? node->child->next : 0;
    for (i = 0; i < SHCGEN_TEMPLATE_REG_COUNT; i++) {
        slot_state[i] = SHCGEN_SLOT_STATE_SCRATCH;
    }
    chosen_mask = 0;
    target_reg = -1;
    target_mask = 0;
    result_slot_known = 0;

#if SHC_RELEASE != 5010
    // A TEMPLATE that needs a precision has FPRSET entries, which emit nothing
    // unless FPSCR.PR must change. Where it needn't, a slot that no other entry
    // uses is skipped, and keeps its register. slot_uses counts the operands
    // that name each slot as a plain register, in opnd[0] and opnd[1] alone. So
    // a slot that entries name only as @Rn or in opnd[2] is skipped too. -1
    // stands for no count, and skips nothing.
    if (((tmpl->flags2 & SHCGEN_TMPL_PR_DOUBLE) != 0 ||
         (tmpl->flags2 & SHCGEN_TMPL_PR_SINGLE) != 0) &&
        (node->desc->mode_flags & SHCGEN_SET_FPSCR_PR) == 0 &&
        (slot_kind & SHCGEN_SLOT_GROUP_MASK) == SHCGEN_SLOT_TEMPLATE) {
        for (i = 0; i < SHCGEN_TEMPLATE_REG_COUNT; i++) {
            slot_uses[i] = 0;
        }
        for (entry = tmpl->entries; entry->op != SHCGEN_TEMPLATE_END; entry++) {
            if (entry->op != SHCGEN_MACRO_FPRSET_SINGLE &&
                entry->op != SHCGEN_MACRO_FPRSET_DOUBLE) {
                opnd_idx = entry->opnd[0];
                if (IS_TEMPLATE_REGISTER(opnd_idx)) {
                    slot_uses[TEMPLATE_SLOT(opnd_idx)]++;
                }
                opnd_idx = entry->opnd[1];
                if (IS_TEMPLATE_REGISTER(opnd_idx)) {
                    slot_uses[TEMPLATE_SLOT(opnd_idx)]++;
                }
            }
        }
    } else {
        for (i = 0; i < SHCGEN_TEMPLATE_REG_COUNT; i++) {
            slot_uses[i] = -1;
        }
    }

#endif
    switch (slot_kind & SHCGEN_SLOT_GROUP_MASK) {
    case SHCGEN_SLOT_TEMPLATE:
        // Only a result in slot 0, 1 or 2, or an address in slot 0, makes that
        // slot the RESULT slot, which takes node's target register without the
        // chooser. A result in slot 3 or 4, and a memory result's base, are
        // chosen as scratch.
        result_slot = -1;
        result = tmpl->result;
        if (result == SHCGEN_RESULT_SLOT0) {
            result_slot = 0;
        } else if (result == SHCGEN_RESULT_SLOT1) {
            result_slot = 1;
        } else if (result == SHCGEN_RESULT_ADDRESS_SLOT0) {
            result_slot = 0;
        } else if (result == SHCGEN_RESULT_SLOT2) {
            result_slot = 2;
        }
        if (result_slot != -1) {
            // node's target register is its destination's, if that is a
            // register, or else the lowest that target_regs, or else
            // ftarget_regs, names. Without a target, the RESULT slot follows
            // node's preference for R0.
            if (r0_result_left_to_chooser(node, tmpl) == 0) {
#if SHC_VC4 && SHC_RELEASE == 5101
                // VC4.1 builds R01's original only with this unused local.
                int kind;

#endif
                desc = node->desc;
                opnd_ea = &desc->dest;
                if (SHCGEN_EA_MODE(opnd_ea) == SHC_EA_REG) {
                    target_reg = desc->dest.base;
                    target_mask = ea_register_mask(opnd_ea);
                } else if (node->desc->target_regs != 0) {
                    target_reg =
                        mask_to_register((int)(short)node->desc->target_regs);
                    // The sign extension makes R15's bit set every FPR bit of
                    // target_mask too.
                    target_mask = (int)(short)node->desc->target_regs;
                } else if (node->desc->ftarget_regs != 0) {
                    target_reg = float_mask_to_register(
                        (int)(short)node->desc->ftarget_regs);
#if !defined(_MSC_VER)
                    // The original shifts (int)(short)ftarget_regs left,
                    // which C leaves undefined where FR15's bit makes it
                    // negative. This unsigned shift gives the same bits.
                    target_mask = (unsigned int)node->desc->ftarget_regs << 16;
#else
                    target_mask = (int)(short)node->desc->ftarget_regs << 16;
#endif
                }
                // A target seeds node's preferences only while node prefers no
                // register.
                if (target_mask != 0) {
                    desc = node->desc;
                    if (desc->pref_regs == 0 && desc->fpref_regs == 0) {
                        desc->fpref_regs = (unsigned short)(target_mask >> 16);
                        node->desc->pref_regs = (unsigned short)target_mask;
                    }
                }
            }
            result_slot_known = 1;
            slot_state[result_slot] = SHCGEN_SLOT_STATE_RESULT;
        }
        slot_regs = node->desc->template_regs;
        break;
        SHCGEN_OTHER_CASES(TEMPLATE_MOVE_CASE)
    case SHCGEN_SLOT_TRANSFER:
        slot_regs = node->desc->transfer_regs;
        break;
        SHCGEN_OTHER_CASES(TRANSFER_MOVE_CASE)
    case SHCGEN_SLOT_ADDRESS:
        slot_regs = &node->desc->addr_reg;
        break;
    case SHCGEN_SLOT_FORCED_PUSH:
        slot_regs = node->desc->forced_push_regs;
        break;
    case SHCGEN_SLOT_SAVED_MOVE:
        slot_regs = &node->desc->saved_move_reg;
        break;
        SHCGEN_VC6_CASES(TEMPLATE_MOVE_CASE TRANSFER_MOVE_CASE)
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
        break;
    }

    for (slot = 0; slot < SHCGEN_TEMPLATE_REG_COUNT; slot++) {
        FIRST_SPEC = tmpl->reg_spec[slot];
        if (FIRST_SPEC == 0) {
            break;
        }
#if SHC_RELEASE != 5010
        if (slot_uses[slot] == 0) {
            continue;
        }
#endif
        excl_mask = 0;
        STORE_SPEC();
        // A REUSE_OPERAND request first tries the base register of the operand
        // that its reuse selector names. A miss leaves -1 in the slot, and the
        // request goes on as its kind says. VC4.1 builds R10's original only
        // with the slot stored first and read back: otherwise 1773 of 2609
        // bytes differ. It builds the later ones only with the result in
        // reg_byte.
        if ((FIRST_SPEC & SHCGEN_SPEC_REUSE_OPERAND) != 0) {
#if SHC_VC4 && SHC_RELEASE == 5010
            slot_regs[slot] = (signed char)reusable_operand_register(
                node, extra0, extra1, spec, target_reg, slot_state[slot]);
            reg_byte = slot_regs[slot];
#else
            reg_byte = (signed char)reusable_operand_register(
                node, extra0, extra1, spec, target_reg, slot_state[slot]);
            slot_regs[slot] = reg_byte;
#endif
            if (reg_byte != -1) {
                invalidate_register_contents(SHCGEN_REG_MASK32(reg_byte));
                slot_state[slot] = SHCGEN_SLOT_STATE_REUSED;
            }
        }
        spec_kind = spec & SHCGEN_SPEC_KIND_MASK;
        if (SPEC_KIND(spec) == SHCGEN_SPEC_FIXED ||
            slot_state[slot] == SHCGEN_SLOT_STATE_REUSED ||
            SPEC_KIND(spec) == SHCGEN_SPEC_OPERAND) {
            if (SPEC_KIND(spec) == SHCGEN_SPEC_FIXED) {
                slot_regs[slot] = (signed char)(spec & SHCGEN_SPEC_LOW_MASK);
                chosen_reg = slot_regs[slot];
                goto slot_chosen;
            } else if (SPEC_KIND(spec) == SHCGEN_SPEC_OPERAND) {
                // An OPERAND request takes the base register of the operand
                // that it names, busy or not. An absent operand leaves the slot
                // as it was.
                INDEX_LOCAL = spec & SHCGEN_SPEC_LOW_MASK;
                if (OPERAND_INDEX(spec) == SHCGEN_SPEC_FROM_LEFT &&
                    left_opnd != 0) {
                    LEFT_BASE(left_opnd);
                } else if (OPERAND_INDEX(spec) == SHCGEN_SPEC_FROM_RIGHT &&
                           right_opnd != 0) {
                    RIGHT_BASE(right_opnd);
                } else if (OPERAND_INDEX(spec) == SHCGEN_SPEC_FROM_EXTRA0 &&
                           extra0 != 0) {
                    opnd_ea = extra0;
                    slot_regs[slot] = opnd_ea->base;
                } else if (OPERAND_INDEX(spec) == SHCGEN_SPEC_FROM_EXTRA1 &&
                           extra1 != 0) {
                    opnd_ea = extra1;
                    slot_regs[slot] = opnd_ea->base;
                } else if (NTH_OPERAND_INDEX(spec) == SHCGEN_SPEC_FROM_THIRD &&
                           (extra_opnd = nth_operand(node, 3)) != 0) {
                    THIRD_BASE(extra_opnd);
                } else if (NTH_OPERAND_INDEX(spec) == SHCGEN_SPEC_FROM_FOURTH &&
                           (extra_opnd = nth_operand(node, 4)) != 0) {
                    FOURTH_BASE(extra_opnd);
                }
                chosen_reg = slot_regs[slot];
                invalidate_register_contents(SHCGEN_REG_MASK32(chosen_reg));
            } else if (slot_state[slot] == SHCGEN_SLOT_STATE_REUSED) {
                chosen_reg = slot_regs[slot];
            }
        } else {
            // A zero SLOTS field keeps the request off every register chosen so
            // far. Otherwise it names slots to keep off. R10 adds an empty one
            // as FR15's bit, and the later releases leave it out.
            if ((spec & SHCGEN_SPEC_EXCLUDE_SLOTS) != 0) {
                if ((spec & SHCGEN_SPEC_SLOTS) == 0) {
                    excl_mask = chosen_mask;
#if SHC_RELEASE != 5010
                } else {
                    if ((spec & SHCGEN_SPEC_SLOT_BIT(0)) != 0 &&
                        slot_regs[0] != -1) {
                        EXCLUDE_SLOT(0);
                    }
                    if ((spec & SHCGEN_SPEC_SLOT_BIT(1)) != 0 &&
                        slot_regs[1] != -1) {
                        EXCLUDE_SLOT(1);
                    }
                    if ((spec & SHCGEN_SPEC_SLOT_BIT(2)) != 0 &&
                        slot_regs[2] != -1) {
                        EXCLUDE_SLOT(2);
                    }
                    if ((spec & SHCGEN_SPEC_SLOT_BIT(3)) != 0 &&
                        slot_regs[3] != -1) {
                        EXCLUDE_SLOT(3);
                    }
                }
#else
                } else if ((spec & SHCGEN_SPEC_SLOTS) ==
                           SHCGEN_SPEC_PREFIX(1)) {
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[0]);
                } else if ((spec & SHCGEN_SPEC_SLOTS) ==
                           SHCGEN_SPEC_PREFIX(2)) {
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[0]);
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[1]);
                } else if ((spec & SHCGEN_SPEC_SLOTS) ==
                           SHCGEN_SPEC_PREFIX(3)) {
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[0]);
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[1]);
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[2]);
                } else if ((spec & SHCGEN_SPEC_SLOTS) ==
                           SHCGEN_SPEC_PREFIX(4)) {
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[0]);
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[1]);
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[2]);
                    excl_mask |= SHCGEN_REG_BIT(slot_regs[3]);
                }
#endif
            }
            if ((spec & SHCGEN_SPEC_EXCLUDE_LEFT) != 0 && left_opnd != 0) {
                EXCLUDE_LEFT(left_opnd);
            }
#if SHC_VC6
            if ((spec & SHCGEN_SPEC_EXCLUDE_EXTRA0) != 0 &&
                (opnd_ea = *first_extra) != 0) {
                excl_mask |= ea_register_mask(opnd_ea);
#else
            if ((spec & SHCGEN_SPEC_EXCLUDE_EXTRA0) != 0 && extra0 != 0) {
                excl_mask |= ea_register_mask(extra0);
#endif
            }
            if ((spec & SHCGEN_SPEC_EXCLUDE_RIGHT) != 0 && right_opnd != 0) {
                EXCLUDE_RIGHT(right_opnd);
            }
#if SHC_VC6
            if ((spec & SHCGEN_SPEC_EXCLUDE_EXTRA1) != 0 &&
                (opnd_ea = *second_extra) != 0) {
                excl_mask |= ea_register_mask(opnd_ea);
#else
            if ((spec & SHCGEN_SPEC_EXCLUDE_EXTRA1) != 0 && extra1 != 0) {
                excl_mask |= ea_register_mask(extra1);
#endif
            }
            if ((spec & SHCGEN_SPEC_EXCLUDE_THIRD) != 0 &&
                (extra_opnd = nth_operand(node, 3)) != 0) {
                EXCLUDE_THIRD(extra_opnd);
            }
            if ((spec & SHCGEN_SPEC_EXCLUDE_FOURTH) != 0 &&
                (extra_opnd = nth_operand(node, 4)) != 0) {
                EXCLUDE_FOURTH(extra_opnd);
            }
            // Before R31, a floating request's low four bits land in
            // excl_mask's GPR half, where no floating choice looks.
#if SHC_RELEASE >= 5031
            if (SLOT_USES_GPR(spec)) {
                excl_mask |= spec & SHCGEN_SPEC_LOW_MASK;
            } else {
                excl_mask |= (spec & SHCGEN_SPEC_LOW_MASK) << 16;
            }
#else
            excl_mask |= (int)(spec & SHCGEN_SPEC_LOW_MASK);
#endif
            selector_or_mask = operand_regs | excl_mask;
            // The RESULT slot prefers what node prefers. Where tmpl has a
            // RESULT slot, each other slot prefers the scratch registers,
            // R0..R3 or FR0..FR3, that node doesn't. Every request but a
            // DESCENDING one, which scans from R3 down, also prefers R0 or FR0.
            // A DR counts as preferred only with both its FRs, so FR0's bit
            // alone prefers none.
            if (slot_state[slot] == SHCGEN_SLOT_STATE_RESULT) {
                PREFER(spec, node->desc->pref_regs, node->desc->fpref_regs)
            } else if (result_slot_known != 0) {
                PREFER(
                    spec,
                    (short)(~node->desc->pref_regs & SHCGEN_SCRATCH_GPR_MASK),
                    (short)(~node->desc->fpref_regs & SHCGEN_SCRATCH_FPR_MASK))
            } else {
                pref_mask = 0;
            }
            if (SPEC_KIND(spec) != SHCGEN_SPEC_DESCENDING) {
                pref_mask |= SHCGEN_R0_MASK;
            }
#if defined(SHC_SATURN) || defined(SHC_SF3)
            {
                short shcgen_r0var_slot_pref(shcgen_node * n, short pref);
                pref_mask = shcgen_r0var_slot_pref(node, pref_mask);
            }
#endif
            // node's target is taken even where operand_regs holds it. Only
            // tmpl's clobbers and this request's exclusions rule it out.
            if (slot_state[slot] == SHCGEN_SLOT_STATE_RESULT &&
                target_reg != -1) {
                if (((unsigned int)target_mask &
                     (((unsigned int)tmpl->fclobbers << 16) |
                      (unsigned int)tmpl->clobbers |
                      (unsigned int)excl_mask)) == 0) {
                    slot_regs[slot] = (signed char)target_reg;
                    chosen_reg = slot_regs[slot];
                    goto slot_chosen;
                }
            }
            // Each choice is tried again without operand_regs.
#if SHC_RELEASE != 5010
            if ((spec & SHCGEN_SPEC_FLOAT_PAIR) != 0) {
                float_all = selector_or_mask >> 16;
                float_mask = (int)excl_mask >> 16;
                chosen_reg = choose_float_register_pair(float_all, pref_mask);
                if (chosen_reg != -1) {
                    slot_regs[slot] = (signed char)chosen_reg;
                } else {
                    chosen_reg =
                        choose_float_register_pair(float_mask, pref_mask);
                    if (chosen_reg != -1) {
                        slot_regs[slot] = (signed char)chosen_reg;
                    } else {
                        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
                    }
                }
            } else if ((spec & SHCGEN_SPEC_FLOAT) != 0) {
                float_all = selector_or_mask >> 16;
                float_mask = (int)excl_mask >> 16;
                chosen_reg = choose_float_register(float_all, pref_mask);
#else
            if ((spec & SHCGEN_SPEC_FLOAT) != 0) {
                selector_or_mask >>= 16;
                float_mask = (int)excl_mask >> 16;
                chosen_reg = choose_float_register(selector_or_mask, pref_mask);
#endif
                if (chosen_reg != -1) {
                    slot_regs[slot] = (signed char)chosen_reg;
                } else {
                    chosen_reg = choose_float_register(float_mask, pref_mask);
                    if (chosen_reg != -1) {
                        slot_regs[slot] = (signed char)chosen_reg;
                    } else {
                        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
                    }
                }
            } else {
#if defined(SHC_SF3)
                int shcgen_last_idx_keep(const shcgen_node *n, int chosen,
                                         unsigned int excluded);
                signed char last_before = g_last_chosen_reg;
#endif
                ascending = (SPEC_KIND(spec) != SHCGEN_SPEC_DESCENDING);
                chosen_reg = choose_general_register(selector_or_mask,
                                                     pref_mask, ascending);
#if defined(SHC_SF3)
                if (shcgen_last_idx_keep(node, chosen_reg,
                                         (unsigned int)selector_or_mask &
                                             0xffffU)) {
                    g_last_chosen_reg = last_before;
                }
#endif
                if (chosen_reg != -1) {
                    slot_regs[slot] = (signed char)chosen_reg;
                } else {
                    chosen_reg = choose_general_register(excl_mask, pref_mask,
                                                         ascending);
                    if (chosen_reg != -1) {
                        slot_regs[slot] = (signed char)chosen_reg;
                    } else {
                        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_REGISTER_SPEC);
                    }
                }
            }
        }
    slot_chosen:
        // Before R11, only choose_general_register's choice of R0 sets
        // g_r0_used.
#if SHC_RELEASE >= 5111
        if (chosen_reg == SHC_REG_R0) {
            g_r0_used = 1;
        }
#endif
        ADD_CHOSEN(chosen_reg);
#if SHC_RELEASE != 5010
        if (chosen_reg >= 0 && chosen_reg <= SHC_REG_SP) {
            account_node->desc->temp_regs |= (unsigned short)(1 << chosen_reg);
        } else if (chosen_reg >= SHC_REG_FR0 && chosen_reg <= SHC_REG_FR15) {
            account_node->desc->ftemp_regs |=
                (unsigned short)(1 << (chosen_reg - SHC_REG_FR0));
        } else if (chosen_reg >= SHC_REG_DR0 && chosen_reg <= SHC_REG_DR14) {
            account_node->desc->ftemp_regs |=
                (unsigned short)SHCGEN_DR_PAIR_BITS(chosen_reg);
        }
#else
        // Cut to 16 bits, only the mask of chosen_reg's own bank keeps its bit.
        // -1, a slot with no register, charges FR15.
        account_node->desc->temp_regs |=
            (unsigned short)SHCGEN_REG_BIT(chosen_reg);
        account_node->desc->ftemp_regs |=
            (unsigned short)SHCGEN_REG_BIT(chosen_reg - SHC_REG_FR0);
#endif
    }

    // Where one pair move's destination is a register that the other's source
    // uses, their slots swap registers. The masks keep 16 bits, so only GPRs
    // count. The slots are template_regs whatever group slot_kind names.
    if ((tmpl->flags & SHCGEN_TMPL_CHECK_PAIR_OVERLAP) != 0) {
#if !SHC_VC4 || SHC_RELEASE < 5031
        short second_slot;
        unsigned short second_mask;
        short first_slot;
        signed char swap;
        unsigned short first_mask;
        short slot_idx;
        short found_pair;
        unsigned short first_reg_bit;
        unsigned short second_reg_bit;
#endif

        SHCGEN_HOST_INIT(second_slot, 0);
        SHCGEN_HOST_INIT(first_mask, 0);
        SHCGEN_HOST_INIT(second_mask, 0);
        SHCGEN_HOST_INIT(first_reg_bit, 0);
        SHCGEN_HOST_INIT(second_reg_bit, 0);
        found_pair = 0;
        first_slot = -1;
        for (entry = tmpl->entries;
             entry->op != SHCGEN_TEMPLATE_END && found_pair == 0; entry++) {
            if ((entry->flags & SHCGEN_ENTRY_PAIR_MOVE) != 0) {
                SHCGEN_CLEAR_EXTRA_OPERANDS();
                g_template_extra_operands[0] = extra0;
                g_template_extra_operands[1] = extra1;
                // extra0 is reused for each move's source, freed below. So for
                // the second move g_template_extra_operands[0] is the freed
                // first source. No template reads it: their pair moves read a
                // child's value or saved value.
                extra0 = make_template_operand(node, entry->opnd[0],
                                               g_template_extra_operands);
                slot_idx =
                    (short)SHCGEN_REG_SLOT(SHCGEN_OPERAND_DESC(entry->opnd[1]));
                if (first_slot == -1) {
                    first_mask = (unsigned short)ea_register_mask(extra0);
                    first_reg_bit = (unsigned short)SHCGEN_REG_BIT(
                        node->desc->template_regs[slot_idx]);
                    first_slot = slot_idx;
                } else {
                    second_mask = (unsigned short)ea_register_mask(extra0);
                    second_reg_bit = (unsigned short)SHCGEN_REG_BIT(
                        node->desc->template_regs[slot_idx]);
                    second_slot = slot_idx;
                    found_pair = 1;
                }
                free_ea(extra0);
                if (found_pair != 0 && ((first_mask & second_reg_bit) != 0 ||
                                        (second_mask & first_reg_bit) != 0)) {
                    // VC6 builds the originals of R04 and later only with the
                    // swap through chosen_reg: through a signed char, 74 bytes
                    // differ. VC4.1 builds the earlier ones from either.
#if SHC_VC6
                    chosen_reg = node->desc->template_regs[first_slot];
                    node->desc->template_regs[first_slot] =
                        node->desc->template_regs[second_slot];
                    node->desc->template_regs[second_slot] =
                        (signed char)chosen_reg;
#else
                    swap = node->desc->template_regs[first_slot];
                    node->desc->template_regs[first_slot] =
                        node->desc->template_regs[second_slot];
                    node->desc->template_regs[second_slot] = swap;
#endif
                }
            }
        }
    }
}
