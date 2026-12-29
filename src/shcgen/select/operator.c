// The plan of an operator that a template emits: its operands, the moves that
// keep them apart, its template and its registers.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_crt.h"
#include "shcgen_expr.h"
#include "shcgen_fold.h"
#include "shcgen_memory.h"
#include "shcgen_r0.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_move.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// Whether ea, a cast's operand, may go unextended. Any ea but a register or
// an immediate may, one with no mode included.
#define MAY_SKIP_CAST_EXTENSION(ea)                                            \
    (SHCGEN_EA_MODE(ea) != SHC_EA_REG && SHCGEN_EA_MODE(ea) != SHC_EA_IMMEDIATE)

// The operators whose operands may trade places: the commutative ones and
// every comparison, < and > included. Either operand of these may take
// node's preferred or target register.
#define CAN_PREFER_EITHER(op)                                                  \
    ((op) == SHCGEN_IL_ADD || (op) == SHCGEN_IL_MUL ||                         \
     SHCGEN_IS_COMPARISON(op) || (op) == SHCGEN_IL_B_AND ||                    \
     (op) == SHCGEN_IL_B_XOR || (op) == SHCGEN_IL_B_OR)

// The operators whose right operand's access is checked for R0, as the
// left's always is. The shifts join them on an SH-3 or later.
#define CHECK_RIGHT_FOR_R0(op)                                                 \
    ((op) == SHCGEN_IL_ADD || (op) == SHCGEN_IL_SUB ||                         \
     (op) == SHCGEN_IL_MUL || (op) == SHCGEN_IL_B_AND ||                       \
     (op) == SHCGEN_IL_B_OR || (op) == SHCGEN_IL_B_XOR ||                      \
     (op) == SHCGEN_IL_A_ADD || (op) == SHCGEN_IL_A_SUB ||                     \
     (op) == SHCGEN_IL_A_MUL || SHCGEN_IS_COMPARISON(op) ||                    \
     (g_request->cpu >= SHCGEN_CPU_SH3 &&                                      \
      ((op) == SHCGEN_IL_SL || (op) == SHCGEN_IL_SR ||                         \
       (op) == SHCGEN_IL_A_SL || (op) == SHCGEN_IL_A_SR)) ||                   \
     (op) == SHCGEN_IL_A_AND || (op) == SHCGEN_IL_A_OR ||                      \
     (op) == SHCGEN_IL_A_XOR)

// Register r's bits, GPRs low and FPRs high. From R32 on, a DR gives its two
// FRs' bits. This is SHCGEN_REG_MASK32 with those bits in the other order, and
// VC4.1 and VC6 build these originals only so.
#if SHC_RELEASE >= 5032
#define PREFERRED_REG_MASK(r)                                                  \
    (((r) <= SHC_REG_FR15 && (r) >= 0)                                         \
         ? SHCGEN_REG_BIT(r)                                                   \
         : ((SHCGEN_REG_BIT((r) - SHC_REG_DR0) |                               \
             SHCGEN_REG_BIT((r) - SHC_REG_DR0 + 1))                            \
            << 16))
#else
#define PREFERRED_REG_MASK(r) SHCGEN_REG_BIT(r)
#endif

// The GPRs that no variable holds. VC4.1 loads the mask a second time in the R0
// tests below, as the originals of R31 to R03 do, only through a volatile
// pointer.
#if SHC_VC4 && SHC_RELEASE >= 5031
#define NON_VARIABLE_REGS ((short)~*(volatile unsigned short *)&g_var_gpr_mask)
#else
#define NON_VARIABLE_REGS SHCGEN_AVAILABLE_REGS(g_var_gpr_mask)
#endif

// A symbol's type made an immediate's, by clearing bit 3 of its mode. The
// original masks 0xf7 here, where SHCGEN_EA_WITH_MODE masks 0xf0. The two give
// the same type.
#define SYMBOL_AS_IMMEDIATE(type)                                              \
    ((unsigned char)(((type) & 0xf7) | SHC_EA_IMMEDIATE))

// n's template, and the GPRs that it makes the left operand vacate, each kept
// in var.
#define TEMPLATE_OF(n, var) SHCGEN_KEPT(var, (n)->desc->tmpl)
#define LEFT_EXCLUSIONS(n, var) SHCGEN_KEPT(var, (n)->desc->tmpl->left_excluded)

// Four ways to make mask the registers of n's result. They differ in the locals
// that they go through.
#define MASK_BY_DESC(mask, n)                                                  \
    desc = (n)->desc;                                                          \
    mask = ea_register_mask(SHCGEN_RESULT_EA(desc))
#define MASK_BY_RESULT_EA(mask, n)                                             \
    desc = (n)->desc;                                                          \
    result_ea = SHCGEN_RESULT_EA(desc);                                        \
    mask = ea_register_mask(result_ea)
#define MASK_BY_MEM_ACCESS(mask, n)                                            \
    mem_access = (n)->desc->mem_ea;                                            \
    mask = ea_register_mask(SHCGEN_RESULT_FROM((n)->desc, mem_access))
#define MASK_THROUGH(mask, n, d, ea)                                           \
    d = (n)->desc;                                                             \
    ea = d->mem_ea;                                                            \
    mask = ea_register_mask(SHCGEN_RESULT_FROM(d, ea))

// Whether t is unsigned, as SHCGEN_UNSIGNED_OPERAND tells. first gives t the
// first time, and may load it.
#define IS_UNSIGNED_TYPE(first, t)                                             \
    (((first) & SHCGEN_TY_UNSIGNED) != 0 ||                                    \
     ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||                         \
     ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER)

// Whether two types are both char or both short, whatever their signs.
#define SAME_NARROW_BASE(t1, t2)                                               \
    ((((t1) & SHCGEN_TY_BASE_MASK) == ((t2) & SHCGEN_TY_BASE_MASK)) &&         \
     (((t1) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||                        \
      ((t1) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT))

// VC4 builds each original before R04 only with its own locals for these:
//
// - CAST_LOCALS: the locals of the test of two casts
// - LEFT_TYPE and RIGHT_TYPE: the types of the two casts' operands, which
//   TAKE_LEFT_TYPE and TAKE_RIGHT_TYPE load
// - LEFT_CHILD: the left cast's operand
// - LEFT_EA and RIGHT_EA: the two operands' results, which HOLD_LEFT_EA and
//   HOLD_RIGHT_EA load
// - RIGHT_MASK and RETRY_MASK: the registers of the right operand's result,
//   for the choice of an update's address register and for its retry
// - CHECKED_OP: node's operator, where it asks for the right operand's check
// - TAKE_LEFT_RESULT: the left operand's result, for the last of the R0 tests
// - DEMOTED_LEFT and DEMOTED_RIGHT: the operands' descriptors where node's
//   target makes them FIXED
// - R0_LEFT: the left operand's descriptor in the R0 tests
//
// VC6 builds the later ones with the last arm of each.
#if SHC_VC4 && SHC_RELEASE <= 5026
#define CAST_LOCALS                                                            \
    unsigned char right_type;                                                  \
    shcgen_node *operand;
#define TAKE_LEFT_TYPE (operand = left_opnd->child)->type
#define LEFT_TYPE operand->type
#define TAKE_RIGHT_TYPE (right_type = right->child->type)
#define RIGHT_TYPE right_type
#define HOLD_LEFT_EA() opnd_ea = left_desc->mem_ea
#define LEFT_EA SHCGEN_RESULT_FROM(left_desc, opnd_ea)
#define TAKE_LEFT_RESULT()                                                     \
    left_desc = left_opnd->desc;                                               \
    result_ea = SHCGEN_RESULT_EA(left_desc)
#elif SHC_VC4 && SHC_RELEASE == 5028
#define CAST_LOCALS shcgen_node *operand;
#define TAKE_LEFT_TYPE (op = left_opnd->child->type)
#define LEFT_TYPE op
#define TAKE_RIGHT_TYPE (operand = right->child)->type
#define RIGHT_TYPE operand->type
#define HOLD_LEFT_EA() mem_access = left_desc->mem_ea
#define LEFT_EA SHCGEN_RESULT_FROM(left_desc, mem_access)
#define TAKE_LEFT_RESULT()                                                     \
    mem_access = left_opnd->desc->mem_ea;                                      \
    result_ea = SHCGEN_RESULT_FROM(left_opnd->desc, mem_access)
#else
#define TAKE_LEFT_TYPE LEFT_TYPE
#define LEFT_TYPE left_opnd->child->type
#define TAKE_RIGHT_TYPE RIGHT_TYPE
#define RIGHT_TYPE right->child->type
#if SHC_VC4 && SHC_RELEASE == 5103
#define CAST_LOCALS shcgen_ea *right_ea;
#else
#define CAST_LOCALS
#endif
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5103)
#define HOLD_LEFT_EA() mem_access = left_desc->mem_ea
#define LEFT_EA SHCGEN_RESULT_FROM(left_desc, mem_access)
#else
#define HOLD_LEFT_EA()
#define LEFT_EA SHCGEN_RESULT_EA(left_desc)
#endif
#define TAKE_LEFT_RESULT() result_ea = SHCGEN_RESULT_EA(left_opnd->desc)
#endif

#if SHC_VC4 && SHC_RELEASE == 5026
#define LEFT_CHILD operand
#else
#define LEFT_CHILD left_opnd->child
#endif

#if SHC_VC4 && SHC_RELEASE == 5010
#define HOLD_RIGHT_EA() opnd_ea = right->child->desc->mem_ea
#define RIGHT_EA SHCGEN_RESULT_FROM(right->child->desc, opnd_ea)
#elif SHC_VC4 && SHC_RELEASE == 5103
#define HOLD_RIGHT_EA() right_ea = right->child->desc->mem_ea
#define RIGHT_EA SHCGEN_RESULT_FROM(right->child->desc, right_ea)
#elif SHC_VC4 && SHC_RELEASE == 5028
#define HOLD_RIGHT_EA() opnd_ea = operand->desc->mem_ea
#define RIGHT_EA SHCGEN_RESULT_FROM(operand->desc, opnd_ea)
#else
#define HOLD_RIGHT_EA()
#define RIGHT_EA SHCGEN_RESULT_EA(right->child->desc)
#endif

#if SHC_VC4 && SHC_RELEASE >= 5026 && SHC_RELEASE <= 5031
#define RIGHT_MASK MASK_BY_DESC
#define CHECKED_OP node->op
#else
#define RIGHT_MASK(mask, n) MASK_THROUGH(mask, n, desc, right_mem)
#define CHECKED_OP op
#endif

#if SHC_VC4 && SHC_RELEASE == 5010
#define RETRY_MASK(mask, n) MASK_THROUGH(mask, n, desc, right_mem)
#elif SHC_VC4 && SHC_RELEASE == 5026
#define RETRY_MASK MASK_BY_DESC
#elif SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5031)
#define RETRY_MASK MASK_BY_MEM_ACCESS
#elif SHC_VC4 && SHC_RELEASE == 5032
#define RETRY_MASK(mask, n) MASK_THROUGH(mask, n, right_desc, right_mem)
#elif SHC_VC4 && SHC_RELEASE == 5101
#define RETRY_MASK(mask, n) MASK_THROUGH(mask, n, right_desc, mem_access)
#else
#define RETRY_MASK MASK_BY_RESULT_EA
#endif

#if SHC_VC4 && SHC_RELEASE == 5028
#define HOLD_DEMOTED_LEFT()
#define DEMOTED_LEFT (left_opnd)->desc
#else
#define HOLD_DEMOTED_LEFT() desc = (left_opnd)->desc
#define DEMOTED_LEFT desc
#endif

#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5031)
#define HOLD_DEMOTED_RIGHT()
#define DEMOTED_RIGHT (right)->desc
#else
#define HOLD_DEMOTED_RIGHT() desc = (right)->desc
#define DEMOTED_RIGHT desc
#endif

#if SHC_VC4 && SHC_RELEASE == 5031
#define R0_LEFT desc
#else
#define R0_LEFT left_desc
#endif

// The right operand's result, where the R0 tests read it. VC4.1 builds R01's
// original only where result_ea and desc serve other_ea and right_desc here,
// and the other way round in the load of the left operand into R0.
#if SHC_VC4 && SHC_RELEASE == 5101
#define RIGHT_RESULT result_ea
#else
#define RIGHT_RESULT other_ea
#endif

// node's preferred registers. VC4.1 builds the originals before R03 only where
// reg_mask holds them.
#if SHC_VC4 && SHC_RELEASE == 5103
#define PREFERRED preferred_mask
#else
#define PREFERRED reg_mask
#endif

void SHC_CDECL prepare_operator_by_template(shcgen_node *node,
                                            const void *select,
                                            signed char layout)
{
    // VC4.1 builds the originals of R28 and R03 only with these locals in an
    // order of their own.
#if SHC_VC4 && SHC_RELEASE == 5103
    shcgen_node *left_opnd;
    shcgen_node *right;
    unsigned short preferred_mask;
    shcgen_node *parent_node;
    shcgen_ea *result_ea;
    shcgen_ea *mem_access;
    shcgen_ea *right_mem;
#else
    shcgen_ea *right_mem;
    shcgen_node *left_opnd;
    shcgen_node *right;
    shcgen_node *parent_node;
    shcgen_ea *result_ea;
    shcgen_ea *mem_access;
#endif
#if SHC_VC4 && SHC_RELEASE == 5028
    shcgen_node_desc *left_desc;
    shcgen_node_desc *right_desc;
#else
    shcgen_node_desc *right_desc;
    shcgen_node_desc *left_desc;
#endif
    shcgen_node_desc *desc;
    shcgen_tmpl_header *tmpl;
    shcgen_ea *opnd_ea;
    short prefer_r0;
    short left_address_in_reg;
    short left_needs_r0;
    short right_needs_r0;
    int left_demoted;
    int right_demoted;
    short borrowed_left_reg;
    short borrowed_right_reg;
    short reselect;
    short reg;
    unsigned short reg_mask;
    int saved_cache_hit;
    unsigned char op;

    borrowed_left_reg = -1;
    borrowed_right_reg = -1;
    prefer_r0 = 0;
    left_address_in_reg = 0;

    desc = node->desc;
    if (desc->tmpl == 0 &&
        select_node_template(node, select, layout, 1, &desc->tmpl) != 0) {
        reselect = 1;
    } else {
        reselect = 0;
    }

    left_opnd = node->child;
    // VC4.1 builds R10's original only with the conditional expression, and
    // R32's and R01's only with the if.
#if SHC_VC4 && SHC_RELEASE == 5010
    right = (left_opnd == 0) ? 0 : left_opnd->next;
#else
    if (left_opnd != 0) {
        right = left_opnd->next;
    } else {
        right = 0;
    }
#endif

    apply_template_operand_constraints(node);

    // An ADD or SUB under a * of integer, pointer or float type prefers R0
    // for an operand, so that the * can read @(R0,Rn). The statement must have
    // no R0 candidate, and neither operand may be a constant or an ID with
    // need_regs 0. Where the * is the location of a store that may clobber R0,
    // the preference is dropped. Such a store is an = marked
    // SHCGEN_MAY_CLOBBER_R0, or one whose template bars R0 from its target.
    parent_node = node->parent;
    if (g_r0_candidate == 0 &&
        (node->op == SHCGEN_IL_ADD || node->op == SHCGEN_IL_SUB) &&
        parent_node != 0 && parent_node->op == SHCGEN_IL_ASTER) {
        if (parent_node->desc->usage == SHCGEN_USE_LOCATION) {
            op = parent_node->parent->op;
            if ((op == SHCGEN_IL_ASSIGN &&
                 (parent_node->parent->desc->selection_flags &
                  SHCGEN_MAY_CLOBBER_R0) != 0) ||
                (SHCGEN_WRITES_LEFT(SHCGEN_KEPT(op, parent_node->parent->op)) &&
                 parent_node->parent->desc->tmpl != 0 &&
                 (parent_node->parent->desc->tmpl->left_excluded &
                  SHCGEN_R0_MASK) != 0)) {
                goto plan_operands;
            }
        }
        if (((parent_node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
             (parent_node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||
             (parent_node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) &&
            (left_opnd == 0 || (left_opnd->op != SHCGEN_IL_CONST &&
                                (left_opnd->op != SHCGEN_IL_ID ||
                                 left_opnd->desc->need_regs != 0))) &&
            (right == 0 ||
             (right->op != SHCGEN_IL_CONST &&
              (right->op != SHCGEN_IL_ID || right->desc->need_regs != 0)))) {
            prefer_r0 = 1;
        }
    }

plan_operands:
    if (left_opnd != 0) {
        SHCGEN_BEGIN_SIBLING(left_opnd->desc, node->desc);
        tmpl = node->desc->tmpl;
        if (tmpl != 0) {
            left_opnd->desc->busy_regs &=
                (unsigned short)~(unsigned short)tmpl->clobbers;
        }
        if (prefer_r0) {
            left_opnd->desc->pref_regs = SHCGEN_R0_MASK;
        }
        prepare_node(left_opnd);

        if (right != 0) {
            SHCGEN_BEGIN_OPERAND(right->desc, left_opnd->desc);
            // Where the operands may trade places, a right operand with no
            // GPR preference takes both of node's preferences, unless the left,
            // as planned, prefers an FPR.
            if (CAN_PREFER_EITHER(node->op) && right->desc->pref_regs == 0 &&
                left_opnd->desc->fpref_regs == 0) {
                right->desc->pref_regs = node->desc->pref_regs;
                right->desc->fpref_regs = node->desc->fpref_regs;
            }
            if (prefer_r0 &&
                SHCGEN_EA_MODE(&left_opnd->desc->value) == SHC_EA_REG &&
                left_opnd->desc->value.base != SHC_REG_R0) {
                right->desc->pref_regs = SHCGEN_R0_MASK;
            }
            prepare_node(right);
        }
    }

    // Two casts from the same unsigned char or short type are compared
    // without their extensions, unless either's operand is a register or an
    // immediate. Both casts become unsigned.
    if (SHCGEN_IS_COMPARISON(node->op) && left_opnd->op == SHCGEN_IL_CAST &&
        right->op == SHCGEN_IL_CAST) {
        CAST_LOCALS

        if (IS_UNSIGNED_TYPE(TAKE_LEFT_TYPE, LEFT_TYPE) &&
            IS_UNSIGNED_TYPE(TAKE_RIGHT_TYPE, RIGHT_TYPE) &&
            SAME_NARROW_BASE(LEFT_TYPE, RIGHT_TYPE)) {
            left_desc = LEFT_CHILD->desc;
            HOLD_LEFT_EA();
            if (MAY_SKIP_CAST_EXTENSION(LEFT_EA)) {
                HOLD_RIGHT_EA();
                if (MAY_SKIP_CAST_EXTENSION(RIGHT_EA)) {
                    left_opnd->desc->selection_flags |=
                        SHCGEN_SKIP_OPTIONAL_EXT;
                    right->desc->selection_flags |= SHCGEN_SKIP_OPTIONAL_EXT;
                    left_opnd->type |= SHCGEN_TY_UNSIGNED;
                    right->type |= SHCGEN_TY_UNSIGNED;
                }
            }
        }
    }

    if (left_opnd != 0 && left_opnd->desc->opnd_class == SHCGEN_OPND_CONSTANT &&
        (right == 0 || right->desc->opnd_class == SHCGEN_OPND_CONSTANT)) {
        fold_constant_node(node);
        return;
    }

    if (node->op == SHCGEN_IL_CAST &&
        (node->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_FLOATING &&
        reuse_operand_value_for_cast(node) != 0) {
        return;
    }

    // The new cell can be empty, as for two calls that both return in R0.
    // resolve_operand_register_conflicts then moves an operand, and its nonzero
    // result calls for another choice.
    if (reselect == 1) {
        select_node_template(node, select, layout, 0, &node->desc->tmpl);
    }

#if defined(SHC_SF3)
    SHCGEN_RIGHT_FIRST_IN_OPERATOR(1);
#endif
    reselect = resolve_operand_register_conflicts(node, left_opnd, right);
#if defined(SHC_SF3)
    SHCGEN_RIGHT_FIRST_IN_OPERATOR(0);
#endif

    // An update reads its left operand and writes it. Where that is an integer,
    // pointer or float symbol outside GBR's sections, both accesses go through
    // a register that holds its address. opnd_ea, an immediate copy of the
    // operand with labels of its own, finds one that does already.
    op = node->op;
    if (SHCGEN_WRITES_LEFT(op) && op != SHCGEN_IL_ASSIGN &&
        left_opnd->op != SHCGEN_IL_B_QUALIFY &&
        ((left_opnd->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
         (left_opnd->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER ||
         (left_opnd->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) &&
        SHCGEN_EA_MODE(&left_opnd->desc->value) == SHCGEN_EA_DIRECT_MEMORY) {
        // VC6 builds the originals of R04 and later only with the operand read
        // afresh here: from the other arm, 4068 of 5436 bytes differ. VC4.1
        // builds the earlier ones only with its descriptor and its labels in
        // locals.
#if SHC_VC6
        mem_access = &left_opnd->desc->value;
        if (!SHCGEN_IN_GBR_SECTION(&left_opnd->desc->value)) {
#else
        const shcgen_label_ref *labels;

        desc = left_opnd->desc;
        labels = desc->value.labels;
        if ((g_symbol_table[SHCGEN_ABS_INDEX(labels != 0 ? (int)labels->lab0
                                                         : 0)]
                 .attr &
             SHCGEN_ATTR_GBR_MASK) == 0) {
            mem_access = &desc->value;
#endif
            opnd_ea = copy_ea(mem_access);
            opnd_ea->type = SYMBOL_AS_IMMEDIATE(opnd_ea->type);
            saved_cache_hit = g_content_hit;
            reg = reuse_register_holding_constant(opnd_ea, SHCGEN_TY_POINTER);
            if (reg == -1 ||
                ((1U << reg) & (unsigned int)node->desc->tmpl->left_excluded) !=
                    0) {
                unsigned int right_mask;

                // No usable register holds the address. value is marked as
                // the symbol's address. dest takes a copy with labels of its
                // own, as the source of the address's load into a new register.
                // mem_ea is @(0,Rn) through that register.
                left_opnd->desc->value.type |= SHCGEN_EA_ADDRESS;
                copy_ea_into(&left_opnd->desc->dest, &left_opnd->desc->value);
                if (right != 0) {
                    RIGHT_MASK(right_mask, right);
                } else {
                    right_mask = 0;
                }
                tmpl = node->desc->tmpl;
                reg = choose_general_register(
                    result_reg_exclusion_mask(node) |
                        TEMPLATE_OF(node, tmpl)->left_excluded | right_mask,
                    (short)TEMPLATE_OF(node, tmpl)->pref_left, 0);
                if (reg == -1) {
                    // The retry drops only the exclusions of node's result.
                    if (right != 0) {
                        RETRY_MASK(right_mask, right);
                    } else {
                        right_mask = 0;
                    }
                    tmpl = node->desc->tmpl;
                    reg = choose_general_register(
                        TEMPLATE_OF(node, tmpl)->left_excluded | right_mask,
                        (short)TEMPLATE_OF(node, tmpl)->pref_left, 0);
                }
                left_opnd->desc->addr_reg_ea =
                    (shcgen_ea *)alloc_zeroed((unsigned int)sizeof(shcgen_ea));
                fill_ea(left_opnd->desc->addr_reg_ea, SHC_EA_REG, reg, -1, 0, 0,
                        0);
                left_opnd->desc->mem_ea = copy_ea(left_opnd->desc->addr_reg_ea);
                left_opnd->desc->mem_ea->type =
                    SHCGEN_DEREF_REGISTER(left_opnd->desc->mem_ea->type);
                left_opnd->desc->emit_flags |= SHCGEN_SKIP_DEST_MOVE;
                left_opnd->desc->busy_regs |=
                    (unsigned short)SHCGEN_REG_BIT(reg);
                g_used_gpr_mask |= left_opnd->desc->busy_regs;
                left_opnd->desc->temp_regs |=
                    (unsigned short)SHCGEN_REG_BIT(reg);
            } else {
                // The value becomes @(0,Rn) through the register that holds
                // the address. saved_cache_hit is taken again, after the
                // lookup, so that g_content_hit keeps this hit.
                saved_cache_hit = g_content_hit;
                free_label_ref_list(left_opnd->desc->value.labels);
                fill_ea(&left_opnd->desc->value, SHC_EA_DISP, reg, -1, 0, 0, 0);
                if ((g_gpr_contents[reg].flags & SHCGEN_CACHE_IN_USE) != 0) {
                    left_opnd->desc->busy_regs |=
                        (unsigned short)SHCGEN_REG_BIT(reg);
                    g_used_gpr_mask |= left_opnd->desc->busy_regs;
                } else {
                    left_opnd->desc->busy_regs |=
                        (unsigned short)SHCGEN_REG_BIT(reg);
                    g_used_gpr_mask |= left_opnd->desc->busy_regs;
                    left_opnd->desc->temp_regs |=
                        (unsigned short)SHCGEN_REG_BIT(reg);
                    g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
                }
                left_opnd->desc->reused_regs |=
                    (unsigned short)SHCGEN_REG_BIT(reg);
                node->desc->reused_regs |= (unsigned short)SHCGEN_REG_BIT(reg);
            }
            // A miss, or a hit that the template excludes, restores
            // g_content_hit from before the lookup. The hit's cut of the
            // register's free ranges stays.
            g_content_hit = saved_cache_hit;
            free_ea(opnd_ea);
            select_node_template(node, select, layout, 0, &node->desc->tmpl);
            left_address_in_reg = 1;
        }
    }

    if ((node->op == SHCGEN_IL_ADD || node->op == SHCGEN_IL_SUB) &&
        fold_address_add_sub(node, left_opnd, right) != 0) {
#if defined(SHC_SF3)
        SHCGEN_RIGHT_FIRST_DROP_PENDING();
#endif
        return;
    }

    // Some accesses go through R0, as a byte's or word's at a displacement
    // does. While the statement has no R0 candidate, an operand whose access
    // needs R0 is moved into it, or another out of its way. The result's
    // register is planned after that.
    if (g_r0_candidate == 0) {
        right_needs_r0 = 0;
        desc = left_opnd->desc;
        left_needs_r0 = 0;
        if (operand_access_needs_r0(SHCGEN_RESULT_EA(desc),
                                    (signed char)left_opnd->type) != 0) {
            left_needs_r0 = 1;
        }
        op = node->op;
        if (CHECK_RIGHT_FOR_R0(CHECKED_OP)) {
            desc = right->desc;
            right_mem = desc->mem_ea;
            if (operand_access_needs_r0(SHCGEN_RESULT_FROM(desc, right_mem),
                                        (signed char)right->type) != 0) {
                right_needs_r0 = 1;
            }
        }
        if ((left_needs_r0 || right_needs_r0) && CHECK_RIGHT_FOR_R0(node->op) &&
            (left_opnd->desc->usage != SHCGEN_USE_LOCATION ||
             left_opnd->op != SHCGEN_IL_B_QUALIFY) &&
            reselect == 0 &&
            (node->desc->eval_flags & SHCGEN_RIGHT_FIRST) == 0 &&
            (left_opnd->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_DOUBLE &&
            (right->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_DOUBLE &&
            !SHCGEN_LOAD_STORE_FLOAT(right->type)) {
            shcgen_ea *other_ea;

            opnd_ea = SHCGEN_RESULT_EA(left_opnd->desc);
            if (right_needs_r0 && !left_address_in_reg) {
                op = node->op;
                if ((CAN_PREFER_EITHER(op) ||
                     (node->desc->pref_regs & SHCGEN_R0_MASK) == 0) &&
                    ((op == SHCGEN_IL_MUL && left_needs_r0) ||
                     (SHCGEN_IS_COMPARISON(SHCGEN_KEPT(op, node->op)) &&
                      left_needs_r0) ||
                     (ea_register_mask(opnd_ea) & SHCGEN_R0_MASK) != 0)) {
                    // The two arms test alike whether a GPR is free. VC6 builds
                    // the originals of R04 and later only from the first: from
                    // the other, 2629 of 5436 bytes differ. VC4.1 takes the
                    // second, whose locals it needs.
#if SHC_VC6
                    if (((unsigned short)~(right->desc->temp_regs |
                                           right->desc->reused_regs |
                                           node->desc->tmpl->left_excluded |
                                           g_var_gpr_mask | SHCGEN_R0_SP_MASK) &
                         NON_VARIABLE_REGS) != 0) {
#else
                    unsigned char left_excluded;
                    short busy;

                    left_excluded = node->desc->tmpl->left_excluded;
                    busy = (short)(right->desc->temp_regs |
                                   right->desc->reused_regs);
                    if ((~((((int)busy | left_excluded |
                             (short)SHCGEN_R0_SP_MASK) &
                            NON_VARIABLE_REGS) ^
                           (short)g_var_gpr_mask) &
                         0xffff) != 0) {
#endif
                        if (left_opnd->desc->usage == SHCGEN_USE_LOCATION) {
                            load_operand_address_into_new_register(
                                node, left_opnd, right,
                                (unsigned short)(LEFT_EXCLUSIONS(
                                                     node, left_excluded) |
                                                 SHCGEN_R0_MASK));
                        } else {
                            move_operand_to_new_general_register(
                                node, left_opnd, right, 0,
                                (unsigned short)(LEFT_EXCLUSIONS(
                                                     node, left_excluded) |
                                                 SHCGEN_R0_MASK));
                        }
                        reselect = 1;
                        left_needs_r0 = 0;
                    }
                }
            }

#if SHC_VC4 && SHC_RELEASE == 5101
            desc = right->desc;
            result_ea = SHCGEN_RESULT_EA(desc);
#else
            right_desc = right->desc;
            other_ea = SHCGEN_RESULT_EA(right_desc);
#endif
            if (left_needs_r0) {
                if ((ea_register_mask(RIGHT_RESULT) & SHCGEN_R0_MASK) != 0) {
                    // VC6 builds the originals of R04 and later only with
                    // g_var_gpr_mask joined by |: with ^ the function has 5438
                    // bytes for 5436. VC4.1 builds the earlier ones only with
                    // ^, and R10's to R31's only through the two locals.
#if SHC_VC6
                    if ((~(ea_register_mask(SHCGEN_RESULT_EA(left_opnd->desc)) |
                           (short)g_var_gpr_mask | (short)SHCGEN_R0_SP_MASK) &
                         NON_VARIABLE_REGS & 0xffff) != 0) {
#else
#if SHC_VC4 && (SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
                    if ((~((((ea_register_mask(
                                  SHCGEN_RESULT_EA(left_opnd->desc)) |
#else
                    R0_LEFT = left_opnd->desc;
                    mem_access = R0_LEFT->mem_ea;
                    if ((~((((ea_register_mask(
                                  SHCGEN_RESULT_FROM(R0_LEFT, mem_access)) |
#endif
                              (short)SHCGEN_R0_SP_MASK) &
                             NON_VARIABLE_REGS) ^
                            (short)g_var_gpr_mask)) &
                         0xffff) != 0) {
#endif
                        move_operand_to_new_general_register(
                            node, left_opnd, right, 1,
                            (unsigned short)(node->desc->tmpl->right_excluded |
                                             SHCGEN_R0_MASK));
                        reselect = 1;
                    }
                }
            }
            if (!left_needs_r0 && right_needs_r0 &&
                (node->desc->pref_regs & SHCGEN_R0_MASK) == 0) {
                TAKE_LEFT_RESULT();
                if (((ea_register_mask(result_ea) & SHCGEN_R0_MASK) |
                     (g_var_gpr_mask & SHCGEN_R0_MASK)) != SHCGEN_R0_MASK) {
                    // The exclusions leave only R0 to move to, and the
                    // template's right_excluded can exclude R0 too.
                    move_operand_to_new_general_register(
                        node, left_opnd, right, 1,
                        (node->desc->tmpl->right_excluded | ~SHCGEN_R0_MASK));
                    reselect = 1;
                }
            }
            if (left_needs_r0 && !right_needs_r0 &&
                (node->op == SHCGEN_IL_MUL || SHCGEN_IS_COMPARISON(node->op))) {
                // A multiply or a comparison loads such a left operand into R0
                // now. dest takes a copy of the operand as the load's source.
                // mem_ea is R0 itself, not @(0,Rn) as for an update above.
                copy_ea_into(&left_opnd->desc->dest, &left_opnd->desc->value);
                left_opnd->desc->addr_reg_ea =
                    (shcgen_ea *)alloc_zeroed((unsigned int)sizeof(shcgen_ea));
                fill_ea(left_opnd->desc->addr_reg_ea, SHC_EA_REG, SHC_REG_R0,
                        -1, 0, 0, 0);
                left_opnd->desc->mem_ea = copy_ea(left_opnd->desc->addr_reg_ea);
#if SHC_VC4 && SHC_RELEASE == 5101
                right_desc = right->desc;
                other_ea = right_desc->mem_ea;
                plan_operand_transfer(
                    &left_opnd->desc->dest, left_opnd->desc->addr_reg_ea,
                    SHCGEN_SLOT_ADDRESS, left_opnd, SHCGEN_MACRO_LOAD_REGISTER,
                    (signed char)left_opnd->type,
                    ea_register_mask(SHCGEN_RESULT_FROM(right_desc, other_ea)),
                    ea_register_mask(SHCGEN_RESULT_FROM(right_desc, other_ea)),
                    left_opnd);
#else
                desc = right->desc;
                plan_operand_transfer(
                    &left_opnd->desc->dest, left_opnd->desc->addr_reg_ea,
                    SHCGEN_SLOT_ADDRESS, left_opnd, SHCGEN_MACRO_LOAD_REGISTER,
                    (signed char)left_opnd->type,
                    ea_register_mask(SHCGEN_RESULT_EA(desc)),
                    ea_register_mask(SHCGEN_RESULT_EA(desc)), left_opnd);
#endif
                left_opnd->desc->emit_flags |= SHCGEN_SKIP_DEST_MOVE;
                left_opnd->desc->opnd_class = SHCGEN_OPND_TEMP;
                left_opnd->desc->busy_regs |= SHCGEN_R0_MASK;
                g_used_gpr_mask |= left_opnd->desc->busy_regs;
                left_opnd->desc->temp_regs |= SHCGEN_R0_MASK;
                left_needs_r0 = 0;
                reselect = 1;
            }
        }

        if (!SHCGEN_IS_COMPARISON(node->op) &&
            (left_needs_r0 ||
             (right_needs_r0 && CAN_PREFER_EITHER(node->op)))) {
            node->desc->pref_regs = SHCGEN_R0_MASK;
        }

        if (!SHCGEN_WRITES_LEFT(node->op) && !SHCGEN_IS_COMPARISON(node->op)) {
            desc = node->desc;
            reg_mask = desc->target_regs;
            // node's result needs reg, its target register or its dest's. The
            // template may write its result over a TEMP operand, so a left
            // operand in another temporary becomes FIXED. Where the operands
            // may trade places, a right one does too. There, a FIXED operand
            // already in reg is also borrowed as TEMP, the right one first, so
            // that the result can take reg over it.
            if (reg_mask != 0 || desc->ftarget_regs != 0 ||
                SHCGEN_EA_MODE_IS(&desc->dest, SHC_EA_REG)) {
                if (SHCGEN_KEPT(reg_mask, desc->target_regs) != 0) {
                    reg = mask_to_register((int)(short)reg_mask);
                } else if (desc->ftarget_regs != 0) {
                    reg = float_mask_to_register((short)desc->ftarget_regs);
                } else {
                    reg = (short)desc->dest.base;
                }
                right_demoted = 0;
                left_demoted = 0;
                if (left_opnd != 0 &&
                    left_opnd->desc->opnd_class == SHCGEN_OPND_TEMP) {
                    HOLD_DEMOTED_LEFT();
                    if (SHCGEN_RESULT_EA(DEMOTED_LEFT)->base != reg) {
                        DEMOTED_LEFT->opnd_class = SHCGEN_OPND_FIXED;
                        left_demoted = 1;
                    }
                }
                if (CAN_PREFER_EITHER(node->op)) {
                    if (right != 0 &&
                        right->desc->opnd_class == SHCGEN_OPND_TEMP) {
                        HOLD_DEMOTED_RIGHT();
                        if (SHCGEN_RESULT_EA(DEMOTED_RIGHT)->base != reg) {
                            DEMOTED_RIGHT->opnd_class = SHCGEN_OPND_FIXED;
                            right_demoted = 1;
                        }
                    }
                    if (!right_demoted &&
                        right->desc->opnd_class == SHCGEN_OPND_FIXED) {
                        desc = right->desc;
                        if (SHCGEN_RESULT_EA(desc)->base == reg) {
                            desc->opnd_class = SHCGEN_OPND_TEMP;
                            borrowed_right_reg = reg;
                            goto reselect_target;
                        }
                    }
                    if (!left_demoted &&
                        left_opnd->desc->opnd_class == SHCGEN_OPND_FIXED) {
                        desc = left_opnd->desc;
                        if (SHCGEN_RESULT_EA(desc)->base == reg) {
                            desc->opnd_class = SHCGEN_OPND_TEMP;
                            borrowed_left_reg = reg;
                        }
                    }
                }
            reselect_target:
                reselect = 1;
                // VC6 builds the originals of R04 and later only from
                // busy_regs' complement as an int: as a short, the function has
                // 5438 bytes for 5436. VC4.1 builds the earlier ones only from
                // the short.
            } else if ((PREFERRED = desc->pref_regs) != 0 &&
#if SHC_VC6
                       ((short)PREFERRED &
                        SHCGEN_AVAILABLE_REGS(desc->busy_regs)) != 0) {
#else
                       (PREFERRED & (unsigned short)~desc->busy_regs) != 0) {
#endif
                // node prefers a register that isn't busy. An operand in a
                // temporary outside the preference becomes FIXED, so that the
                // result doesn't take that temporary. Where the operands can't
                // trade places, only the left one does, and only where node
                // prefers several registers.
                if (CAN_PREFER_EITHER(node->op) || right == 0) {
                    desc = left_opnd->desc;
                    if (desc->opnd_class == SHCGEN_OPND_TEMP &&
                        ((short)PREFERRED &
                         PREFERRED_REG_MASK(SHCGEN_RESULT_EA(desc)->base)) ==
                            0) {
                        desc->opnd_class = SHCGEN_OPND_FIXED;
                        reselect = 1;
                    }
                    if (right != 0) {
                        desc = right->desc;
                        if (desc->opnd_class == SHCGEN_OPND_TEMP &&
                            (PREFERRED_REG_MASK(SHCGEN_RESULT_EA(desc)->base) &
                             (short)node->desc->pref_regs) == 0) {
                            desc->opnd_class = SHCGEN_OPND_FIXED;
                            reselect = 1;
                        }
                    }
                } else if (single_bit_position((int)(short)PREFERRED) == -1) {
                    desc = left_opnd->desc;
                    if (desc->opnd_class == SHCGEN_OPND_TEMP &&
                        (PREFERRED_REG_MASK(SHCGEN_RESULT_EA(desc)->base) &
                         (short)node->desc->pref_regs) == 0) {
                        desc->opnd_class = SHCGEN_OPND_FIXED;
                        reselect = 1;
                    }
                }
            } else if ((PREFERRED & SHCGEN_R0_MASK) != 0) {
                // node prefers R0, and every register it prefers is busy.
                // Where the left operand's access needs R0, the result may
                // take it after that access.
                desc = left_opnd->desc;
                if (operand_access_needs_r0(SHCGEN_RESULT_EA(desc),
                                            (signed char)left_opnd->type) !=
                    0) {
                    // The originals clear R0's bit by an AND on busy_regs' low
                    // byte, which comes first only on a little-endian host.
#if !defined(_MSC_VER)
                    node->desc->busy_regs &= (unsigned short)~SHCGEN_R0_MASK;
#else
                    *((unsigned char *)&node->desc->busy_regs) &=
                        (unsigned char)~SHCGEN_R0_MASK;
#endif
                }
            }
        }
    }

    if (reselect == 1) {
        select_node_template(node, select, layout, 0, &node->desc->tmpl);
    }
#if defined(SHC_SF3)
    shcgen_narrow_normalize(node);
#endif

    apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE, 0, 0,
                           result_reg_exclusion_mask(node), node);
#if defined(SHC_SF3)
    SHCGEN_RIGHT_FIRST_DROP_PENDING();
#endif

    if (node->op == SHCGEN_IL_B_AND && node->desc->usage == SHCGEN_USE_CONDITION
#if defined(SHC_SF3)
        && !shcgen_and_test()
#endif
    ) {
        node->desc->eval_flags |= SHCGEN_CONDITION_READY;
        node->desc->selection_flags |= SHCGEN_USE_TST;
    }

    // A result in a borrowed register becomes FIXED, as the operand was, so
    // that node's parent doesn't reuse the register as a temporary.
    if (borrowed_left_reg != -1 && node->desc->opnd_class == SHCGEN_OPND_TEMP &&
        node->desc->value.base == borrowed_left_reg) {
        node->desc->opnd_class = SHCGEN_OPND_FIXED;
    }
    if (borrowed_right_reg != -1 &&
        node->desc->opnd_class == SHCGEN_OPND_TEMP &&
        node->desc->value.base == borrowed_right_reg) {
        node->desc->opnd_class = SHCGEN_OPND_FIXED;
    }
}
