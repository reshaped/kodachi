// The rules by which a matrix's row or column is chosen from what is known of
// an operand.
#include "shcgen_crt.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"

// A rule is a test byte, an SHCGEN_RULE_, and the index it gives.
#define RULE_BYTES 2

// Whether n's value is known now: an SHCGEN_IL_CONST node's, or the constant
// an operand was folded to. A pointer qualifies only with val2 0. A floating
// constant qualifies too, though const_value holds one word of it. Every
// rule that reads const_value tests for a floating type first.
#define HAS_CONSTANT_WORD(n)                                                   \
    (((n)->desc->opnd_class == SHCGEN_OPND_CONSTANT ||                         \
      (n)->op == SHCGEN_IL_CONST) &&                                           \
     (((n)->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_POINTER ||                \
      (n)->val2 == 0))

#define IS_FLOATING(n) (((n)->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING)

// HAS_CONSTANT_WORD, for a type that isn't floating-point. Some rules test
// the parent's type between IS_INT_CONST's two tests, as the original does,
// and so spell it out.
#define IS_INT_CONST(n) (!IS_FLOATING(n) && HAS_CONSTANT_WORD(n))

#define IS_SIGNED_CONSTANT(n)                                                  \
    (!IS_FLOATING(n) && SHCGEN_SIGNED_OPERAND((n)->type) &&                    \
     HAS_CONSTANT_WORD(n))

#define IS_NARROW(t)                                                           \
    (((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR ||                          \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT)
#define IS_INT_OR_LONG(t)                                                      \
    (((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_INT ||                           \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG)

// Whether t is a pointer, or an unsigned int or long, and whether ea's symbol
// is in GBR's sections. VC4.1 builds the originals before R04 only where
// class_code keeps t's base type, or for an unsigned long field in R03
// type_code its kind, and where the symbol's number is a local that SYMBOL_ID
// declares. VC6 builds the later ones only without those.
#if SHC_VC4
#define IS_UNSIGNED_LONG(t)                                                    \
    (((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER ||                       \
     (!SHCGEN_SIGNED_OPERAND(t) &&                                             \
      ((class_code = (t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_INT ||            \
       class_code == SHCGEN_TY_LONG)))
#define SYMBOL_ID(ea) int sym_id = SHCGEN_EA_LAB0(ea);
#define HAS_GBR_SYMBOL(ea)                                                     \
    ((g_symbol_table[SHCGEN_ABS_INDEX(sym_id)].attr & SHCGEN_ATTR_GBR_MASK) != \
     0)
#else
#define IS_UNSIGNED_LONG(t)                                                    \
    (((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER ||                       \
     (!SHCGEN_SIGNED_OPERAND(t) && IS_INT_OR_LONG(t)))
#define SYMBOL_ID(ea)
#define HAS_GBR_SYMBOL(ea) SHCGEN_IN_GBR_SECTION(ea)
#endif
#if SHC_VC4 && SHC_RELEASE == 5103
#define IS_UNSIGNED_LONG_FIELD(t)                                              \
    ((type_code = (t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER ||           \
     ((((t) & SHCGEN_TY_UNSIGNED) != 0 || type_code == SHCGEN_TY_ARRAY ||      \
       type_code == SHCGEN_TY_POINTER) &&                                      \
      IS_INT_OR_LONG(t)))
#else
#define IS_UNSIGNED_LONG_FIELD(t) IS_UNSIGNED_LONG(t)
#endif

// Whether the right shift p can shift in zeros. p's type must be unsigned,
// or p's operand a cast of an unsigned char or short, which is never
// negative.
#define LOGICAL_SHIFT(p)                                                       \
    (!SHCGEN_SIGNED_OPERAND((p)->type) ||                                      \
     ((p)->child->op == SHCGEN_IL_CAST && (p)->child->child != 0 &&            \
      !SHCGEN_SIGNED_OPERAND((p)->child->child->type) &&                       \
      IS_NARROW((p)->child->child->type)))

// Whether a count n from 0 to 31 takes at most three logical shifts, of 16, 8,
// 2 or 1 bits each. is_short_constant_shift
// tests the same for such a count.
#define FITS_THREE_LOGICAL_SHIFTS(n)                                           \
    (((n) >= 0 && (n) <= 6) || ((n) >= 8 && (n) <= 12) ||                      \
     ((n) >= 16 && (n) <= 20) || ((n) >= 24 && (n) <= 26))

// The counts that one SHLL, SHLL2, SHLL8 or SHLL16 shifts by, as bits.
#define SINGLE_SHIFT_BITS ((1U << 1) | (1U << 2) | (1U << 8) | (1U << 16))

// From R04 on, the original's code has these rules' cases out of number order.
// A matrix's rules order the tests, so the cases' order changes no result.
#define GBR_BYTE_RULES                                                         \
    case SHCGEN_RULE_GBR_BYTE_TEST:                                            \
        if (parent != 0 && parent->op == SHCGEN_IL_B_AND &&                    \
            parent->desc->usage == SHCGEN_USE_CONDITION && result_ea != 0) {   \
            SYMBOL_ID(result_ea)                                               \
                                                                               \
            if (HAS_GBR_SYMBOL(result_ea) &&                                   \
                (operand->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR) {     \
                matched = 1;                                                   \
            }                                                                  \
        }                                                                      \
        break;                                                                 \
    case SHCGEN_RULE_GBR_BYTE:                                                 \
        if ((operand->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR &&         \
            result_ea != 0) {                                                  \
            SYMBOL_ID(result_ea)                                               \
            if (HAS_GBR_SYMBOL(result_ea)) {                                   \
                matched = 1;                                                   \
            }                                                                  \
        }                                                                      \
        break;

// With emit 0, expand_multiply_by_constant only counts. The template that the
// rule gives, amul038, emits.
#define MULTIPLY_RULE                                                          \
    case SHCGEN_RULE_MULTIPLY_EXPANDS:                                         \
        if (IS_INT_CONST(operand) &&                                           \
            expand_multiply_by_constant((unsigned int)const_value, 0, 0, 0) != \
                0) {                                                           \
            matched = 1;                                                       \
        }                                                                      \
        break;

#define TWO_SINGLE_SHIFTS_RULE                                                 \
    case SHCGEN_RULE_TWO_SINGLE_SHIFTS:                                        \
        if (IS_INT_CONST(operand) && const_value != 0 &&                       \
            ((unsigned int)const_value & ~SINGLE_SHIFT_BITS) == 0 &&           \
            two_bit_mask_bit_position(const_value, 1) != -1) {                 \
            matched = 1;                                                       \
        }                                                                      \
        break;

#define SIGNED_VALUE_RULE(rule, value)                                         \
    case rule:                                                                 \
        if (IS_SIGNED_CONSTANT(operand) && const_value == (value)) {           \
            matched = 1;                                                       \
        }                                                                      \
        break;

short SHC_CDECL scan_matrix_rules(shcgen_node *operand, unsigned char *rules,
                                  signed char first)
{
    unsigned char type_code;
    const shcgen_node *parent;
    short matched;
    shcgen_ea *result_ea;
    unsigned char class_code;
    int const_value;
    shcgen_node_desc *desc;

    SHCGEN_HOST_INIT(const_value, 0);
    parent = operand->parent;
    desc = operand->desc;
    matched = 0;
    // SHCGEN_RESULT_EA never gives null, but the originals test result_ea
    // before the rules read it. Without seven of those tests, the function is
    // 76 to 80 bytes shorter in VC4.1's releases. It is 55 bytes shorter in
    // VC6's.
    result_ea = SHCGEN_RESULT_EA(desc);
    // A rule reads const_value only once HAS_CONSTANT_WORD holds.
    if (operand->op == SHCGEN_IL_CONST) {
        const_value = operand->val;
    } else if (desc->opnd_class == SHCGEN_OPND_CONSTANT) {
        const_value = result_ea->disp;
    }

    do {
        switch (rules[first * RULE_BYTES]) {
            SHCGEN_VC6_CASES(GBR_BYTE_RULES)
        case SHCGEN_RULE_PARENT_HAS_DEST:
            if ((parent->desc->dest.type & SHC_EA_MODE_MASK) != 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_BIT_FIELD:
            if (operand->op == SHCGEN_IL_B_QUALIFY) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_STEP_TO_127:
            if ((IS_INT_CONST(operand) &&
                 const_value <= SHCGEN_MAX_ADD_IMMEDIATE) ||
                (parent != 0 && (signed char)parent->op >= SHCGEN_IL_PRI &&
                 (signed char)parent->op <= SHCGEN_IL_POD &&
                 (parent->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER &&
                 parent->val <= SHCGEN_MAX_ADD_IMMEDIATE)) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_STEP_TO_128:
            if ((IS_INT_CONST(operand) &&
                 const_value <= -SHCGEN_MIN_ADD_IMMEDIATE) ||
                (parent != 0 && (signed char)parent->op >= SHCGEN_IL_PRI &&
                 (signed char)parent->op <= SHCGEN_IL_POD &&
                 (parent->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER &&
                 parent->val <= -SHCGEN_MIN_ADD_IMMEDIATE)) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_ADD_IMMEDIATE:
            if (IS_INT_CONST(operand) &&
                const_value <= SHCGEN_MAX_ADD_IMMEDIATE &&
                const_value >= SHCGEN_MIN_ADD_IMMEDIATE) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_ADD_OR_SUB_IMMEDIATE:
            if (IS_INT_CONST(operand) &&
                const_value <= SHCGEN_MAX_ADD_IMMEDIATE &&
                const_value >= -SHCGEN_MAX_ADD_IMMEDIATE) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_POWER_OF_2:
            if (IS_INT_CONST(operand) &&
                single_bit_position(const_value) != -1) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_POWER_OF_2_PLUS_1:
            if (IS_INT_CONST(operand) &&
                single_bit_position((int)((unsigned int)const_value - 1U)) !=
                    -1) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_POWER_OF_2_MINUS_1:
            if (IS_INT_CONST(operand) &&
                single_bit_position((int)((unsigned int)const_value + 1U)) !=
                    -1) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_TWO_BITS:
            if (IS_INT_CONST(operand) &&
                two_bit_mask_bit_position(const_value, 1) != -1) {
                matched = 1;
            }
            break;
            SHCGEN_VC6_CASES(TWO_SINGLE_SHIFTS_RULE MULTIPLY_RULE)
        case SHCGEN_RULE_SHORT_SHIFT:
            if (IS_INT_CONST(operand) && const_value <= 29 &&
                const_value >= 0 && is_short_constant_shift(const_value) != 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_COUNT_30:
            if (IS_INT_CONST(operand) && const_value == 30) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_COUNT_31:
            if (IS_INT_CONST(operand) && const_value == 31) {
                matched = 1;
            }
            break;
            SHCGEN_VC6_CASES(SIGNED_VALUE_RULE(SHCGEN_RULE_SIGNED_2, 2))
        case SHCGEN_RULE_SAVED_FIELD_IN_REG:
            if (operand->op == SHCGEN_IL_B_QUALIFY) {
                desc = operand->desc;
                if (SHCGEN_EA_MODE_OR_NONE(desc->saved_ea) != 0 &&
                    SHCGEN_EA_MODE(SHCGEN_SAVED_EA(desc)) == SHC_EA_REG) {
                    matched = 1;
                }
            }
            break;
        case SHCGEN_RULE_ARITHMETIC_0_TO_4:
            if (!IS_FLOATING(operand) &&
                (((type_code = parent->type) & SHCGEN_TY_UNSIGNED) == 0 &&
                 (type_code & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY &&
                 (type_code & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_POINTER) &&
                HAS_CONSTANT_WORD(operand) && const_value <= 4 &&
                const_value >= 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_LOGICAL_SHORT_SHIFT:
            if (!IS_FLOATING(operand) &&
                (!SHCGEN_SIGNED_OPERAND(parent->type) ||
                 (parent->child->op == SHCGEN_IL_CAST &&
                  parent->child->child != 0 &&
                  ((parent->child->child->type & SHCGEN_TY_UNSIGNED) != 0 ||
                   (class_code = parent->child->child->type &
                                 SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||
                   class_code == SHCGEN_TY_POINTER) &&
                  IS_NARROW(parent->child->child->type))) &&
                HAS_CONSTANT_WORD(operand) && const_value <= 29 &&
                const_value >= 0 && is_short_constant_shift(const_value) != 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_IN_R0:
            if (result_ea != 0 && SHCGEN_EA_MODE(result_ea) == SHC_EA_REG &&
                result_ea->base == SHC_REG_R0) {
                matched = 1;
            }
            break;
        // Under a signed char parent, -128 to -1 pass too. Their low bytes are
        // those of 128 to 255.
        case SHCGEN_RULE_LOGIC_IMMEDIATE:
            if (IS_INT_CONST(operand) &&
                ((const_value <= SHCGEN_MAX_LOGIC_IMMEDIATE &&
                  const_value >= 0) ||
                 ((parent->type & (SHCGEN_TY_BASE_MASK | SHCGEN_TY_UNSIGNED)) ==
                      SHCGEN_TY_CHAR &&
                  (parent->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY &&
                  (parent->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_POINTER &&
                  const_value <= SHCGEN_MAX_ADD_IMMEDIATE &&
                  const_value >= SHCGEN_MIN_ADD_IMMEDIATE))) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_CLEAR_OF_R0:
            if (result_ea != 0 &&
                (ea_register_mask(result_ea) & SHCGEN_R0_MASK) == 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_LOGICAL_30:
            if (!IS_FLOATING(operand) && LOGICAL_SHIFT(parent) &&
                HAS_CONSTANT_WORD(operand) && const_value == 30) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_LOGICAL_31:
            if (!IS_FLOATING(operand) && LOGICAL_SHIFT(parent) &&
                HAS_CONSTANT_WORD(operand) && const_value == 31) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_ZERO:
            if (IS_INT_CONST(operand) && const_value == 0) {
                matched = 1;
            }
            break;
            SHCGEN_VC6_CASES(SIGNED_VALUE_RULE(SHCGEN_RULE_SIGNED_ZERO, 0))
        case SHCGEN_RULE_SYMBOL:
            if (result_ea != 0 &&
                SHCGEN_EA_MODE(result_ea) == SHCGEN_EA_DIRECT_MEMORY) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_FRAME:
            if (result_ea != 0 && SHCGEN_EA_IS_FRAME(result_ea)) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_AT_REGISTER:
            if (result_ea != 0 &&
                (SHCGEN_EA_MODE(result_ea) == SHC_EA_INDIRECT ||
                 (SHCGEN_EA_MODE(result_ea) == SHC_EA_DISP &&
                  result_ea->disp == 0 && result_ea->labels == 0))) {
                matched = 1;
            }
            break;
        // A double's words are at disp and disp + 4.
        case SHCGEN_RULE_DOUBLE_DISP:
            if (result_ea != 0 && result_ea->disp > 0 &&
                result_ea->disp <= SHCGEN_MAX_DISP_LONG - 4 &&
                (result_ea->disp % 4) == 0 && result_ea->labels == 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_ADD_OR_SUB_DISP:
            if (result_ea != 0 && result_ea->labels == 0 &&
                result_ea->disp > SHCGEN_MIN_ADD_IMMEDIATE &&
                result_ea->disp <= SHCGEN_MAX_ADD_IMMEDIATE) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_PUSHED_DOUBLE:
            if ((operand->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
                (operand->desc->eval_flags & SHCGEN_PUSH_RESULT) != 0) {
                matched = 1;
            }
            break;
            SHCGEN_OTHER_CASES(SIGNED_VALUE_RULE(SHCGEN_RULE_SIGNED_ZERO, 0))
        case SHCGEN_RULE_COUNT_0_TO_31:
            if (IS_INT_CONST(operand) && const_value <= 31 &&
                const_value >= 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_COUNT_0_TO_28:
            if (IS_INT_CONST(operand) && const_value <= 28 &&
                const_value >= 0) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_COUNT_29:
            if (IS_INT_CONST(operand) && const_value == 29) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_LOGICAL_29_TO_31:
            if (!IS_FLOATING(operand) && LOGICAL_SHIFT(parent) &&
                HAS_CONSTANT_WORD(operand) && const_value <= 31 &&
                const_value >= 29) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_ARITHMETIC_29_OR_30:
            if (!IS_FLOATING(operand) && SHCGEN_SIGNED_OPERAND(parent->type) &&
                HAS_CONSTANT_WORD(operand) && const_value <= 30 &&
                const_value >= 29) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_ARITHMETIC_31:
            if (!IS_FLOATING(operand) && SHCGEN_SIGNED_OPERAND(parent->type) &&
                HAS_CONSTANT_WORD(operand) && const_value == 31) {
                matched = 1;
            }
            break;
            SHCGEN_OTHER_CASES(
                MULTIPLY_RULE SIGNED_VALUE_RULE(SHCGEN_RULE_SIGNED_2, 2))
        case SHCGEN_RULE_THREE_SHIFTS:
            if (IS_INT_CONST(operand) &&
                FITS_THREE_LOGICAL_SHIFTS(const_value)) {
                matched = 1;
            }
            break;
        // An arithmetic right shift by c takes c SHARs below 16. From 16 it
        // takes c - 16 SHARs, then SHLR16 and EXTS.W. From 24 to 28 it takes
        // c - 24 SHARs, then SHLR16, SHLR8 and EXTS.B.
        case SHCGEN_RULE_THREE_RIGHT_SHIFTS:
            if (IS_INT_CONST(operand) &&
                ((LOGICAL_SHIFT(parent) &&
                  FITS_THREE_LOGICAL_SHIFTS(const_value)) ||
                 ((const_value >= 0 && const_value <= 3) || const_value == 16 ||
                  const_value == 17 || const_value == 24))) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_SIX_ARITHMETIC_SHIFTS:
            if (!IS_FLOATING(operand) && SHCGEN_SIGNED_OPERAND(parent->type) &&
                HAS_CONSTANT_WORD(operand) &&
                ((const_value <= 6 && const_value >= 0) ||
                 (const_value <= 20 && const_value >= 16) ||
                 (const_value <= 27 && const_value >= 24))) {
                matched = 1;
            }
            break;
            SHCGEN_OTHER_CASES(TWO_SINGLE_SHIFTS_RULE)
        case SHCGEN_RULE_LOGICAL_0_TO_28:
            if (!IS_FLOATING(operand) && LOGICAL_SHIFT(parent) &&
                HAS_CONSTANT_WORD(operand) && const_value <= 28 &&
                const_value >= 0) {
                matched = 1;
            }
            break;
            SHCGEN_OTHER_CASES(GBR_BYTE_RULES)
        case SHCGEN_RULE_LOGICAL_30_OR_31:
            if (!IS_FLOATING(operand) &&
                (((parent->type & SHCGEN_TY_UNSIGNED) != 0 ||
                  (type_code = parent->type & SHCGEN_TY_KIND_MASK) ==
                      SHCGEN_TY_ARRAY ||
                  type_code == SHCGEN_TY_POINTER) ||
                 (parent->child->op == SHCGEN_IL_CAST &&
                  parent->child->child != 0 &&
                  (((type_code = parent->child->child->type) &
                    SHCGEN_TY_UNSIGNED) != 0 ||
                   (type_code & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||
                   (type_code & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER) &&
                  IS_NARROW(type_code))) &&
                HAS_CONSTANT_WORD(operand) && const_value <= 31 &&
                const_value >= 30) {
                matched = 1;
            }
            break;
        // These four rules call single_bit_position twice, as the originals do.
        // With one call, the function is 16 to 20 bytes shorter in VC4.1's
        // releases. In VC6's, it is 7 bytes shorter.
        case SHCGEN_RULE_SIGNED_POWER_SHORT:
            if (IS_SIGNED_CONSTANT(operand) &&
                single_bit_position(const_value) != -1) {
                int bit = single_bit_position(const_value);
                if ((bit >= 2 && bit <= 3) || (bit >= 16 && bit <= 17) ||
                    bit == 24) {
                    matched = 1;
                }
            }
            break;
        case SHCGEN_RULE_SIGNED_POWER_4_TO_30:
            if (IS_SIGNED_CONSTANT(operand) &&
                single_bit_position(const_value) != -1) {
                int bit = single_bit_position(const_value);
                if (bit != 31 && bit >= 4) {
                    matched = 1;
                }
            }
            break;
        case SHCGEN_RULE_SIGNED_POWER_2_TO_28:
            if (IS_SIGNED_CONSTANT(operand) &&
                single_bit_position(const_value) != -1) {
                int bit = single_bit_position(const_value);
                if (bit >= 2 && bit <= 28) {
                    matched = 1;
                }
            }
            break;
        case SHCGEN_RULE_SIGNED_POWER_29_OR_30:
            if (IS_SIGNED_CONSTANT(operand) &&
                single_bit_position(const_value) != -1) {
                int bit = single_bit_position(const_value);
                if (bit >= 29 && bit <= 30) {
                    matched = 1;
                }
            }
            break;
        case SHCGEN_RULE_UNSIGNED_LONG:
            if ((!SHCGEN_SIGNED_OPERAND(operand->type) &&
                 IS_INT_OR_LONG(operand->type)) ||
                (operand->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_FLOAT_TO_UNSIGNED:
            if (parent != 0 && parent->op == SHCGEN_IL_CAST &&
                (operand->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
                IS_UNSIGNED_LONG(parent->type)) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_UNSIGNED_LONG_FIELD:
            if (operand->op == SHCGEN_IL_B_QUALIFY &&
                IS_UNSIGNED_LONG_FIELD(operand->type)) {
                matched = 1;
            }
            break;
#if SHC_RELEASE != 5010
        case SHCGEN_RULE_DOUBLE_TO_UNSIGNED:
            if (parent != 0 && parent->op == SHCGEN_IL_CAST &&
                (operand->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE &&
                IS_UNSIGNED_LONG(parent->type)) {
                matched = 1;
            }
            break;
#endif
#if SHC_RELEASE >= 5103
        case SHCGEN_RULE_SIGNED_2_TO_64:
            if (IS_SIGNED_CONSTANT(operand) &&
                single_bit_position(const_value) != -1 && const_value >= 2 &&
                const_value <= SHCGEN_MAX_ADD_IMMEDIATE) {
                matched = 1;
            }
            break;
        case SHCGEN_RULE_SIGNED_POWER_FROM_128:
            if (IS_SIGNED_CONSTANT(operand) &&
                single_bit_position(const_value) != -1 &&
                const_value >= -SHCGEN_MIN_ADD_IMMEDIATE) {
                matched = 1;
            }
            break;
#endif
        case SHCGEN_RULE_DEFAULT:
            matched = 1;
            break;
        }
        first++;
    } while (matched == 0);
    return (short)rules[first * RULE_BYTES - 1];
}
