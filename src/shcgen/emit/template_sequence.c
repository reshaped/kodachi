// The interpreter of template entries, which expands them into PSD records.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_frame.h"
#include "shcgen_instructions.h"
#include "shcgen_psd.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"
#include "shcgen_tree.h"

// The operand of the current entry's code opnd[n], which the caller owns.
#define ENTRY_OPERAND(n) make_template_operand(node, entries->opnd[n], operands)

// An operand code's word, which in R10 is the 16-bit code itself. A template
// label's number is the word's low half.
#if SHC_RELEASE >= 5026
typedef unsigned int operand_word;
#define TEMPLATE_LABEL(code) ((short)SHCGEN_OPERAND_DESC(code))
#else
typedef unsigned short operand_word;
#define TEMPLATE_LABEL(code) (code)
// Whether R10's -extra=asm splits each move of a register pair. The original
// reads the option's whole word, and the native build the byte that holds the
// flag.
#if !defined(_MSC_VER)
#define SPLIT_FMOV                                                             \
    ((g_request->extra_assembler.bytes.lo & SHCGEN_R10_SPLIT_FMOV) != 0)
#else
#define SPLIT_FMOV                                                             \
    ((g_request->extra_assembler.mask & SHCGEN_R10_SPLIT_FMOV) != 0)
#endif
#endif

// The template operations that run a transfer template of their own, chosen for
// node or one of its children.
#define IS_NESTED_TRANSFER(code)                                               \
    ((code) == SHCGEN_MACRO_LOAD_REGISTER ||                                   \
     (code) == SHCGEN_MACRO_LOAD_ADDRESS ||                                    \
     (code) == SHCGEN_MACRO_LOAD_LONG ||                                       \
     (code) == SHCGEN_MACRO_LOAD_ALIGNED ||                                    \
     (code) == SHCGEN_MACRO_STORE_ALIGNED ||                                   \
     (code) == SHCGEN_MACRO_STORE_REGISTER ||                                  \
     (code) == SHCGEN_MACRO_STORE_POINTER ||                                   \
     (code) == SHCGEN_MACRO_PUSH_ADDRESS ||                                    \
     (code) == SHCGEN_MACRO_PUSH_RESULT_ADDRESS)
#define IS_NESTED_STORE(code)                                                  \
    ((code) == SHCGEN_MACRO_STORE_REGISTER ||                                  \
     (code) == SHCGEN_MACRO_STORE_POINTER ||                                   \
     (code) == SHCGEN_MACRO_STORE_ALIGNED)
#define IS_ALIGNED_TRANSFER(code)                                              \
    ((code) == SHCGEN_MACRO_LOAD_ALIGNED ||                                    \
     (code) == SHCGEN_MACRO_STORE_ALIGNED)

#define NOT_BYTE_OR_WORD(t)                                                    \
    (((t) & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_CHAR &&                          \
     ((t) & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_SHORT)

// Whether a right shift of n's value must copy the sign. The value is signed
// where n's type is, but an unsigned byte or word cast to it is never negative.
// For a cast to a signed type, the test loads its operand's type into the local
// operand_type.
#define SIGNED_SHIFT_INPUT(n)                                                  \
    (!SHCGEN_UNSIGNED_OPERAND((n)->type) &&                                    \
     ((n)->op != SHCGEN_IL_CAST || (n)->child == 0 ||                          \
      !(((operand_type = (n)->child->type) & SHCGEN_TY_UNSIGNED) != 0 ||       \
        (operand_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||             \
        (operand_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER) ||          \
      NOT_BYTE_OR_WORD(operand_type)))

// An aligned transfer moves longs where the type of what it moves is aligned to
// four bytes, and else words where its node's type is aligned to two. VC4.1
// builds each release's original only with the locals that the release has
// here. In R26, R32 and R01 the first test keeps two parts of its type, t, in
// locals. In R28 and R03 the second reads the alignment bits from node again,
// and in R10 it reuses the first's local.
#define KEEPS_TYPE_PARTS                                                       \
    (SHC_VC4 &&                                                                \
     (SHC_RELEASE == 5026 || SHC_RELEASE == 5031 ||                            \
      SHC_RELEASE == 5032 || SHC_RELEASE == 5101))
#if KEEPS_TYPE_PARTS
#define MOVES_LONGS(t)                                                         \
    (((type_kind == SHCGEN_TY_STRUCT || type_kind == SHCGEN_TY_ARRAY) &&       \
      ((t) & SHCGEN_AGGREGATE_ALIGN_MASK) == SHCGEN_AGGREGATE_ALIGN_4) ||      \
     (type_bits = (t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_INT ||               \
     type_bits == SHCGEN_TY_LONG || type_kind == SHCGEN_TY_FLOATING ||         \
     type_kind == SHCGEN_TY_POINTER)
#else
#define MOVES_LONGS(t) SHCGEN_ALIGN_IS_4(t)
#endif
#if SHC_VC4 && SHC_RELEASE == 5010
#define NODE_TYPE operand_type
#else
#define NODE_TYPE node_type
#endif
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5103)
#define NODE_WIDTH node->type
#else
#define NODE_WIDTH NODE_TYPE
#endif

// The local that holds a MAC loop's count. VC4.1 builds R10's original only
// with the count in entries_used, which that macro doesn't otherwise use.
#if SHC_VC4 && SHC_RELEASE == 5010
#define MAC_COUNT entries_used
#else
#define MAC_COUNT mac_count
#endif

// A macro can have two operands, but free_macro_operand_list frees only the
// first. The originals use a loop even for that one operand. With
// free_ea(list[0]) alone, VC4.1's function has 16 bytes, not 31. VC6 builds
// from either.
#define FREED_MACRO_OPERANDS 1

void SHC_CDECL free_macro_operand_list(shcgen_ea **list)
{
    int slot;

    for (slot = 0; slot < FREED_MACRO_OPERANDS; slot++) {
        free_ea(list[slot]);
    }
}

void SHC_CDECL emit_template_record_sequence_for_node(
    shcgen_node *node, shcgen_tmpl_entry *entries, shcgen_ea **operands,
    int unused_type)
{
#if SHC_RELEASE < 5026
    int split_fmov;
#endif
#if !SHC_VC4 || SHC_RELEASE != 5010
    int mac_count;
#endif
    shcgen_node *parent_node;
    shcgen_node *left_node;
    shcgen_node *right_node;
    shcgen_node *transfer_node;
    shcgen_ea *sub_opnds[SHCGEN_OPERAND_SLOTS];
    shcgen_ea *macro_operands[2];
    shcgen_ea *opnd;
    shcgen_tmpl_header *transfer_template;
    unsigned short op;
    unsigned char size_code;
    signed char saved_type;
    signed char saved_nested;
    signed char tmp_reg;
    unsigned int transfer_kind;
    signed char operand_type;
    operand_word type_descriptor;
#if !SHC_VC4 || SHC_RELEASE != 5010
    signed char node_type;
#endif
    short labno;
    short routine_id;
    signed char shift_kind;
    signed char t_is_value;
    int entries_used;
#if SHC_RELEASE >= 5026
    int emit_pr_change;
#endif
    operand_word opnd_code;

    (void)unused_type;
    SHCGEN_HOST_INIT(saved_type, 0);
    parent_node = node->parent;
    left_node = node->child;
    right_node = SHCGEN_SECOND_CHILD(node);

    while (entries->op != SHCGEN_TEMPLATE_END) {
        // An optional extension that isn't needed jumps to skip_entry, in the
        // else below, as in the originals. With entries++ and continue for each
        // goto, VC6's function is 16 or 24 bytes longer. In R26, VC4.1's
        // function is 4 bytes shorter.
        if ((entries->flags & SHCGEN_ENTRY_OPTIONAL_EXT) != 0) {
            if (entries->op == SHCGEN_MACRO_EXTEND_CAST &&
                left_node->desc->opnd_class != SHCGEN_OPND_FIXED &&
                left_node->desc->opnd_class != SHCGEN_OPND_TEMP &&
                !SHCGEN_UNSIGNED_OPERAND(left_node->type) &&
                node_value_size(left_node) < node_value_size(node)) {
                goto skip_entry;
            }
            if (entries->op == SHCGEN_MACRO_EXTEND_CAST &&
                (node->desc->selection_flags & SHCGEN_SKIP_OPTIONAL_EXT) != 0) {
                goto skip_entry;
            }
            if (entries->op == SHCGEN_MACRO_EXTEND_LEFT &&
                (NOT_BYTE_OR_WORD(left_node->type) ||
                 (!SHCGEN_UNSIGNED_OPERAND(left_node->type) &&
                  left_node->desc->opnd_class != SHCGEN_OPND_FIXED &&
                  left_node->desc->opnd_class != SHCGEN_OPND_TEMP))) {
                goto skip_entry;
            }
            if (entries->op == SHCGEN_MACRO_EXTEND_RESULT &&
                !SHCGEN_UNSIGNED_OPERAND(node->type)) {
                goto skip_entry;
            }
#if SHC_RELEASE >= 5026
            if (entries->op == SHCGEN_MACRO_EXTEND_NARROW_RESULT &&
                NOT_BYTE_OR_WORD(node->type)) {
                goto skip_entry;
            }
#endif
        }

        // SHCGEN_ENTRY_FOR_VALUE and SHCGEN_ENTRY_FOR_LOCATION keep an entry to
        // that usage, and the two together to either. An ARG node is judged by
        // its CALL's usage.
        if (((entries->flags & SHCGEN_ENTRY_UNSIGNED_ONLY) == 0 ||
             SHCGEN_UNSIGNED_OPERAND(node->type)) &&
            ((entries->flags & SHCGEN_ENTRY_SKIP_FULL_FIELD) == 0 ||
             node->desc->bit_width != 32) &&
            (((entries->flags & SHCGEN_ENTRY_FOR_VALUE) == 0 ||
              (entries->flags & SHCGEN_ENTRY_FOR_LOCATION) == 0) ||
             ((node->op == SHCGEN_IL_ARG) ? parent_node : node)->desc->usage ==
                 SHCGEN_USE_VALUE ||
             ((node->op == SHCGEN_IL_ARG) ? parent_node : node)->desc->usage ==
                 SHCGEN_USE_LOCATION) &&
            (((entries->flags & SHCGEN_ENTRY_FOR_VALUE) == 0 ||
              (entries->flags & SHCGEN_ENTRY_FOR_LOCATION) != 0) ||
             ((node->op == SHCGEN_IL_ARG) ? parent_node : node)->desc->usage ==
                 SHCGEN_USE_VALUE) &&
            (((entries->flags & SHCGEN_ENTRY_FOR_VALUE) != 0 ||
              (entries->flags & SHCGEN_ENTRY_FOR_LOCATION) == 0) ||
             ((node->op == SHCGEN_IL_ARG) ? parent_node : node)->desc->usage ==
                 SHCGEN_USE_LOCATION)) {
            op = entries->op;
            if (op == SHC_OP_CALL) {
                // R10's code is the operand word, whose role goes first.
#if SHC_RELEASE >= 5026
                opnd_code = entries->opnd[0];
                switch (opnd_code & SHCGEN_OPERAND_INDEX_MASK) {
#else
                opnd_code = entries->opnd[0] & SHCGEN_OPERAND_INDEX_MASK;
                switch (opnd_code) {
#endif
                case SHCGEN_ROUTINE_ARITHMETIC:
                    routine_id = select_arithmetic_routine(node);
                    break;
                case SHCGEN_ROUTINE_LEFT_TO_RESULT:
                    routine_id = select_conversion_routine(left_node, node);
                    break;
                case SHCGEN_ROUTINE_RIGHT_TO_LEFT:
                    routine_id =
                        select_conversion_routine(right_node, left_node);
                    break;
                case SHCGEN_ROUTINE_LEFT_TO_RIGHT:
                    routine_id =
                        select_conversion_routine(left_node, right_node);
                    break;
                case SHCGEN_ROUTINE_BIT_FIELD_STORE:
                    routine_id =
                        select_bit_field_routine(SHCGEN_ROUTINE_BIT_FIELD_STORE,
                                                 (signed char)left_node->type);
                    break;
                case SHCGEN_ROUTINE_BIT_FIELD_EXTRACT:
                    routine_id = select_bit_field_routine(
                        SHCGEN_ROUTINE_BIT_FIELD_EXTRACT,
                        (signed char)node->type);
                    break;
                case SHCGEN_ROUTINE_COPY:
                    routine_id = select_copy_routine(node);
                    break;
                case SHCGEN_ROUTINE_SHIFT:
                    routine_id = select_shift_routine(node);
                    break;
                default:
                    routine_id = (short)SHCGEN_OPERAND_DESC(opnd_code);
                    break;
                }
                sub_opnds[0] = new_label_operand(routine_id);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_psd_for_node(SHC_OP_CALL, sub_opnds[1]->base, 0,
                                  SHC_SIZE_LONG, sub_opnds[0], 0, node);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_EVAL_FIRST) {
                // A template that evaluates its own children has this entry and
                // the next. EVAL_FIRST emits the left child, or the right with
                // SHCGEN_RIGHT_FIRST. EVAL_SECOND emits the other, then loads
                // the first's address register.
                saved_nested = g_nested_operand_emit;
                g_nested_operand_emit = 1;
                if ((node->desc->eval_flags & SHCGEN_RIGHT_FIRST) == 0) {
                    emit_node_code(left_node);
                } else {
                    emit_node_code(right_node);
                }
                g_nested_operand_emit = saved_nested;
            } else if (op == SHCGEN_MACRO_EVAL_SECOND) {
                saved_nested = g_nested_operand_emit;
                g_nested_operand_emit = 1;
                if ((node->desc->eval_flags & SHCGEN_RIGHT_FIRST) == 0) {
                    emit_node_code(right_node);
                    load_node_address_register(left_node);
                } else {
                    emit_node_code(left_node);
                    load_node_address_register(right_node);
                }
                g_nested_operand_emit = saved_nested;
            } else if (op == SHCGEN_MACRO_SHIFT_LEFT_CONSTANT) {
                sub_opnds[1] = ENTRY_OPERAND(1);
                sub_opnds[0] = ENTRY_OPERAND(0);
                emit_constant_shift_steps(sub_opnds[1], SHCGEN_SHIFT_LEFT,
                                          sub_opnds[0]->disp);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_SHIFT_RIGHT_CONSTANT) {
                sub_opnds[1] = ENTRY_OPERAND(1);
                sub_opnds[0] = ENTRY_OPERAND(0);
                // From R03 on, a bit field's own type says whether its
                // extraction copies the sign.
#if SHC_RELEASE >= 5103
                if (node->op == SHCGEN_IL_A_DIV || node->op == SHCGEN_IL_DIV) {
                    shift_kind = SHCGEN_SHIFT_ARITH_RIGHT;
                } else if (node->op == SHCGEN_IL_B_QUALIFY &&
                           SHCGEN_UNSIGNED_OPERAND(node->type)) {
                    shift_kind = SHCGEN_SHIFT_LOGICAL_RIGHT;
                } else if (!SIGNED_SHIFT_INPUT(left_node)) {
#else
                if (!(node->op == SHCGEN_IL_A_DIV ||
                      node->op == SHCGEN_IL_DIV ||
                      SIGNED_SHIFT_INPUT(left_node))) {
#endif
                    shift_kind = SHCGEN_SHIFT_LOGICAL_RIGHT;
                } else {
                    shift_kind = SHCGEN_SHIFT_ARITH_RIGHT;
                }
                emit_right_shift_by_constant(sub_opnds[1], sub_opnds[0]->disp,
                                             shift_kind);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_SHIFT_R0_BY_ROTATION) {
                sub_opnds[1] = ENTRY_OPERAND(1);
                sub_opnds[0] = ENTRY_OPERAND(0);
                emit_shar_r0_by_rotation(sub_opnds[0]->disp, sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_MOVT_RESULT) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                labno = (node->op == SHCGEN_IL_ARG)
                            ? node->parent->desc->false_label
                            : node->desc->false_label;
                t_is_value = (signed char)(labno == 0);
                if (node->op == SHCGEN_IL_ARG &&
                    node->desc->builtin == SHCGEN_BUILTIN_GBR_TST_BYTE) {
                    t_is_value ^= 1;
                }
                emit_movt_result(node, t_is_value, sub_opnds[0]);
                free_ea(sub_opnds[0]);
            } else if (op == SHCGEN_MACRO_EXTEND_CAST ||
                       op == SHCGEN_MACRO_EXTEND_LEFT ||
                       op == SHCGEN_MACRO_EXTEND_RESULT ||
#if SHC_RELEASE >= 5026
                       op == SHCGEN_MACRO_EXTEND_NARROW_RESULT ||
#endif
                       op == SHCGEN_MACRO_MULTIPLY ||
                       op == SHCGEN_MACRO_BITWISE ||
                       op == SHCGEN_MACRO_COMPARE ||
                       op == SHCGEN_MACRO_COMPARE_ZERO ||
                       op == SHCGEN_MACRO_COMPARE_ZERO_REVERSED ||
                       op == SHCGEN_MACRO_NEGATE_OR_COMPLEMENT ||
                       op == SHCGEN_MACRO_VARIABLE_SHIFT) {
                op = resolve_macro_psd_op(node, op, &size_code);
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                if ((entries->flags & SHCGEN_ENTRY_SWAP_IF_R0) != 0 &&
                    sub_opnds[0]->base == SHC_REG_R0) {
                    opnd = sub_opnds[0];
                    sub_opnds[0] = sub_opnds[1];
                    sub_opnds[1] = opnd;
                }
                if (entries->op == SHCGEN_MACRO_BITWISE &&
                    (node->desc->builtin == SHCGEN_BUILTIN_GBR_AND_BYTE ||
                     node->desc->builtin == SHCGEN_BUILTIN_GBR_XOR_BYTE ||
                     node->desc->builtin == SHCGEN_BUILTIN_GBR_OR_BYTE) &&
                    (sub_opnds[1]->type & SHC_EA_MODE_MASK) ==
                        SHC_EA_GBR_INDEXED) {
                    sub_opnds[1]->type |= SHC_EA_VOLATILE;
                }
                emit_psd_for_node(op, -1, 0, size_code, sub_opnds[0],
                                  sub_opnds[1], node);
            } else if (op == SHCGEN_MACRO_STORE_BIT_BYTE ||
                       op == SHCGEN_MACRO_STORE_BIT_WORD ||
                       op == SHCGEN_MACRO_STORE_BIT_LONG) {
                opnd = ENTRY_OPERAND(0);
                entries_used =
                    emit_single_bit_field_store(node, entries, opnd, operands);
                entries += entries_used;
                free_ea(opnd);
            } else if (op == SHCGEN_MACRO_PUSH_DOUBLE_ONE) {
                entries_used = emit_push_double_one(node, entries, operands);
                entries += entries_used;
            } else if (op == SHCGEN_MACRO_FLOAT_ARITH) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_float_arith_op(node, sub_opnds[0], sub_opnds[1], 0);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_FLOAT_REVERSE_ADD_SUB) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_float_arith_op(node, sub_opnds[0], sub_opnds[1], 1);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_FLOAT_COMPARE) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_float_compare(node, sub_opnds[0], sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_UNSIGNED_TO_FLOAT) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                entries_used = emit_unsigned_to_float(
                    node, entries, operands, sub_opnds[0], sub_opnds[1]);
                entries += entries_used;
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_FLOAT_TO_UNSIGNED) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                entries_used = emit_float_to_unsigned(
                    node, entries, operands, sub_opnds[0], sub_opnds[1]);
                entries += entries_used;
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
#if SHC_RELEASE >= 5026
            } else if (op == SHCGEN_MACRO_UNSIGNED_TO_DOUBLE) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                entries_used = emit_unsigned_to_double(
                    node, entries, operands, sub_opnds[0], sub_opnds[1]);
                entries += entries_used;
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_DOUBLE_TO_UNSIGNED) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                entries_used = emit_double_to_unsigned(
                    node, entries, operands, sub_opnds[0], sub_opnds[1]);
                entries += entries_used;
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
#endif
            } else if (op == SHCGEN_MACRO_FABS_OR_FSQRT) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                emit_fabs_or_fsqrt(node, sub_opnds[0]);
                free_ea(sub_opnds[0]);
#if SHC_RELEASE < 5026
            } else if (op == SHCGEN_MACRO_R10_FMOV_DR) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                // VC4.1 builds R10's original only with split_fmov set in each
                // arm. With split_fmov = SPLIT_FMOV, here and for FMOV_XD, 74
                // of its 5318 bytes differ. No count of names above the
                // function makes it match.
                if (SPLIT_FMOV) {
                    split_fmov = 1;
                } else {
                    split_fmov = 0;
                }
                emit_dr_fmov(node, sub_opnds[0], sub_opnds[1], split_fmov);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_R10_FMOV_XD) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                if (SPLIT_FMOV) {
                    split_fmov = 1;
                } else {
                    split_fmov = 0;
                }
                emit_xd_fmov(node, sub_opnds[0], sub_opnds[1], split_fmov);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_R10_FSCHG_IF_SPLIT) {
                if (SPLIT_FMOV) {
                    emit_psd_for_node(SHC_OP_FSCHG, -1, 0, SHC_SIZE_LONG, 0, 0,
                                      node);
                }
            } else if (op == SHCGEN_MACRO_R10_FSCHG_IF_PAIRED) {
                if (!SPLIT_FMOV) {
                    emit_psd_for_node(SHC_OP_FSCHG, -1, 0, SHC_SIZE_LONG, 0, 0,
                                      node);
                }
            } else if (op == SHCGEN_MACRO_R10_FRCHG_IF_SPLIT) {
                if (SPLIT_FMOV) {
                    emit_psd_for_node(SHC_OP_FRCHG, -1, 0, SHC_SIZE_LONG, 0, 0,
                                      node);
                }
#endif
#if SHC_RELEASE >= 5103
            } else if (op == SHCGEN_MACRO_LOW_MASK_AND) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_low_mask_and(node, sub_opnds[0], sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_LOW_MASK_MOVE) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_low_mask_move(node, sub_opnds[0], sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
#endif
            } else if (IS_NESTED_TRANSFER(op)) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                sub_opnds[2] = ENTRY_OPERAND(2);
                // The swap changes the transfer's operands. transfer_node below
                // still comes from the codes as they stand.
                if ((entries->flags & SHCGEN_ENTRY_SWAP_IF_R0) != 0 &&
                    sub_opnds[0]->base == SHC_REG_R0) {
                    opnd = sub_opnds[0];
                    sub_opnds[0] = sub_opnds[1];
                    sub_opnds[1] = opnd;
                }
                if (IS_NESTED_STORE(entries->op)) {
                    type_descriptor = SHCGEN_OPERAND_DESC(entries->opnd[1]);
                } else {
                    type_descriptor = SHCGEN_OPERAND_DESC(entries->opnd[0]);
                }
                switch (type_descriptor & SHCGEN_ROLE_MASK) {
                case SHCGEN_ROLE_LEFT:
                    transfer_node = node->child;
                    break;
                case SHCGEN_ROLE_RIGHT:
                    transfer_node = SHCGEN_SECOND_CHILD(node);
                    break;
                case SHCGEN_ROLE_CHILD:
                    transfer_node =
                        nth_operand(node, SHCGEN_CHILD_NUMBER(type_descriptor));
                    break;
                default:
                    if ((type_descriptor & SHCGEN_SELECTOR_MASK) ==
                        SHCGEN_OPERAND_PENULTIMATE) {
                        transfer_node =
                            nth_operand(node, count_operands(node) - 1);
                    } else if ((type_descriptor & SHCGEN_SELECTOR_MASK) ==
                               SHCGEN_OPERAND_THIRD_FROM_LAST) {
                        transfer_node =
                            nth_operand(node, count_operands(node) - 2);
                    } else {
                        transfer_node = node;
                    }
                    break;
                }

                if (entries->op == SHCGEN_MACRO_PUSH_RESULT_ADDRESS &&
                    (node->desc->emit_flags & SHCGEN_INDIRECT_RESULT) != 0) {
                    transfer_template = &g_tmpl_apusha005;
                    SHCGEN_HOST_INIT(sub_opnds[2 + SHCGEN_TRANSFER_REG_COUNT],
                                     0);
                } else {
                    switch (entries->op) {
                    case SHCGEN_MACRO_LOAD_REGISTER:
                    case SHCGEN_MACRO_LOAD_ALIGNED:
                    case SHCGEN_MACRO_LOAD_LONG:
                        transfer_kind = SHCGEN_TRANSFER_LOAD;
                        break;
                    case SHCGEN_MACRO_STORE_REGISTER:
                    case SHCGEN_MACRO_STORE_POINTER:
                    case SHCGEN_MACRO_STORE_ALIGNED:
                        transfer_kind = SHCGEN_TRANSFER_STORE;
                        break;
                    case SHCGEN_MACRO_LOAD_ADDRESS:
                        transfer_kind = SHCGEN_TRANSFER_LOAD_ADDRESS;
                        break;
                    case SHCGEN_MACRO_PUSH_ADDRESS:
                    case SHCGEN_MACRO_PUSH_RESULT_ADDRESS:
                        transfer_kind = SHCGEN_TRANSFER_PUSH_ADDRESS;
                        break;
                    default:
                        transfer_kind = SHCGEN_TRANSFER_AUTO;
                        break;
                    }
                    // The nested template is chosen and emitted for
                    // transfer_node's type, which three kinds of operation
                    // replace until it is done. STORE_POINTER moves a pointer
                    // and LOAD_LONG a long. An aligned transfer moves the
                    // widest unit that its alignment allows.
                    if (entries->op == SHCGEN_MACRO_STORE_POINTER) {
                        saved_type = transfer_node->type;
                        transfer_node->type = SHCGEN_TY_POINTER;
                    } else if (entries->op == SHCGEN_MACRO_LOAD_LONG) {
                        saved_type = transfer_node->type;
                        transfer_node->type = SHCGEN_TY_LONG;
                    } else if (IS_ALIGNED_TRANSFER(entries->op)) {
#if KEEPS_TYPE_PARTS
                        unsigned char type_kind;
                        unsigned char type_bits;

#endif
                        // The four-byte test reads transfer_node's type, and
                        // the two-byte test node's.
                        saved_type = transfer_node->type;
                        operand_type = transfer_node->type;
#if KEEPS_TYPE_PARTS
                        type_kind = operand_type & SHCGEN_TY_KIND_MASK;
#endif
                        if (MOVES_LONGS(operand_type)) {
                            transfer_node->type = SHCGEN_TY_LONG;
                        } else {
                            NODE_TYPE = node->type;
                            if (SHCGEN_ALIGN_IS_2_FROM(NODE_TYPE, NODE_WIDTH)) {
                                transfer_node->type = SHCGEN_TY_SHORT;
                            } else {
                                transfer_node->type = SHCGEN_TY_CHAR;
                            }
                        }
                    }
                    sub_opnds[2 + SHCGEN_TRANSFER_REG_COUNT] = 0;
                    transfer_template = select_transfer_template(
                        0, transfer_kind, sub_opnds[0], sub_opnds[1],
                        sub_opnds[2], (signed char)transfer_node->type,
                        transfer_node->desc->usage, transfer_node);
                }
                if (transfer_template != 0) {
                    sub_opnds[3] = 0;
                    sub_opnds[4] = 0;
#if SHCGEN_TRANSFER_REG_COUNT == 4
                    sub_opnds[5] = 0;
#endif
                    sub_opnds[3 + SHCGEN_TRANSFER_REG_COUNT] = 0;
                    emit_template_record_sequence_for_node(
                        transfer_node, transfer_template->entries, sub_opnds,
                        (signed char)transfer_node->type);
                }
                // VC6 builds the originals of R04 and later only from three
                // tests: from one joined by ||, R04's has 5680 bytes for
                // 5690.
                if (entries->op == SHCGEN_MACRO_STORE_POINTER) {
                    transfer_node->type = saved_type;
                } else if (entries->op == SHCGEN_MACRO_LOAD_LONG) {
                    transfer_node->type = saved_type;
                } else if (IS_ALIGNED_TRANSFER(entries->op)) {
                    transfer_node->type = saved_type;
                }
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
                free_ea(sub_opnds[2]);
            } else if (op == SHC_OP_JUMPT || op == SHC_OP_JUMPF ||
                       op == SHC_OP_JUMP) {
                labno =
                    find_template_label(node, TEMPLATE_LABEL(entries->opnd[0]));
                sub_opnds[0] = make_label_operand(labno);
                opnd = ENTRY_OPERAND(2);
                tmp_reg = opnd->base;
                free_ea(opnd);
                emit_psd_for_node(entries->op, tmp_reg, 0, SHC_SIZE_LONG,
                                  sub_opnds[0], 0, node);
            } else if (op == SHC_OP_LABEL) {
                fill_label_record(
                    &g_psd_scratch, SHC_OP_LABEL,
                    find_template_label(node, TEMPLATE_LABEL(entries->opnd[0])),
                    (short)g_sptravel);
                emit_psd_record(&g_psd_scratch, 0);
            } else if (op == SHCGEN_MACRO_SCALE_MAC_COUNT) {
                // The count becomes bytes, two or four a product. The
                // template's next ADD turns them into the first input's end
                // address.
                sub_opnds[0] = ENTRY_OPERAND(0);
                if (SHCGEN_MAC_USES_WORDS(node->desc->builtin)) {
                    emit_psd_for_node(SHC_OP_SHLL, -1, 0, SHC_SIZE_LONG,
                                      sub_opnds[0], 0, node);
                } else {
                    emit_psd_for_node(SHC_OP_SHLL2, -1, 0, SHC_SIZE_LONG,
                                      sub_opnds[0], 0, node);
                }
            } else if (op == SHCGEN_MACRO_UNROLL_MAC) {
                // The template is chosen for an immediate count, which its
                // child's value.disp holds. That child is the first, or the
                // second where a mask precedes it.
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                sub_opnds[2] = ENTRY_OPERAND(2);
                if (SHCGEN_MAC_IS_UNMASKED(node->desc->builtin)) {
                    MAC_COUNT = node->child->desc->value.disp;
                } else {
                    MAC_COUNT = SHCGEN_SECOND_CHILD(node)->desc->value.disp;
                }
                emit_mac_builtin_records(node->desc->builtin, MAC_COUNT,
                                         sub_opnds[0], sub_opnds[1],
                                         sub_opnds[2]);
            } else if (op == SHCGEN_MACRO_MOVE_TRAP_ARGS) {
                emit_operand_moves_to_target_registers(node, 1);
            } else if (op == SHCGEN_MACRO_MULTIPLY_CONSTANT) {
                entries_used = collect_macro_operand_list(
                    node, entries + 1, macro_operands, operands);
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                // The 1 emits the expansion whatever its cost. sub_opnds[1]
                // becomes the product, and macro_operands[0] keeps the
                // input.
                expand_multiply_by_constant((unsigned int)sub_opnds[0]->disp,
                                            sub_opnds[1], macro_operands, 1);
                free_ea(sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_macro_operand_list(macro_operands);
                entries += entries_used;
            } else if (op == SHCGEN_MACRO_COPY_BLOCK ||
                       op == SHCGEN_MACRO_COPY_ALIGNED_WORDS ||
                       op == SHCGEN_MACRO_COPY_PREFIX ||
                       op == SHCGEN_MACRO_COPY_REMAINDER) {
                entries_used = collect_macro_operand_list(
                    node, entries + 1, macro_operands, operands);
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                if (operands[0] != 0) {
                    emit_block_copy_macro(entries->op, sub_opnds[0],
                                          sub_opnds[1], macro_operands,
                                          operands[0], node);
                } else {
                    emit_block_copy_macro(entries->op, sub_opnds[0],
                                          sub_opnds[1], macro_operands,
                                          &right_node->desc->value, node);
                }
                free_ea(sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_macro_operand_list(macro_operands);
                entries += entries_used;
            } else if (op == SHCGEN_MACRO_COPY_STRING_LITERAL) {
                entries_used = collect_macro_operand_list(
                    node, entries + 1, macro_operands, operands);
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_string_literal_copy(node, sub_opnds[0], sub_opnds[1],
                                         macro_operands);
                free_ea(sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_macro_operand_list(macro_operands);
                entries += entries_used;
            } else if (op == SHCGEN_MACRO_ADD_CONSTANT_MINUS_ONE) {
                entries_used = collect_macro_operand_list(
                    node, entries + 1, macro_operands, operands);
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_add_constant_minus_one(node, sub_opnds[0], sub_opnds[1],
                                            macro_operands);
                free_ea(sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_macro_operand_list(macro_operands);
                entries += entries_used;
            } else if (op == SHCGEN_MACRO_SHAD_RIGHT_CONSTANT) {
                entries_used = collect_macro_operand_list(
                    node, entries + 1, macro_operands, operands);
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_shad_right_by_constant(node, sub_opnds[0], sub_opnds[1],
                                            macro_operands);
                free_ea(sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_macro_operand_list(macro_operands);
                entries += entries_used;
#if SHC_RELEASE >= 5103
            } else if (op == SHCGEN_MACRO_SIGNED_SHIFT_SEQUENCE) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                entries_used = collect_macro_operand_list(
                    node, entries + 1, macro_operands, operands);
                // R03, R04 and R08 test the count against 8, but their upper
                // bound of 15 tests the shifted operand's disp. R11 and R13
                // test the count against both.
#if SHC_RELEASE >= 5111
                if (sub_opnds[0]->disp >= 8 && sub_opnds[0]->disp <= 15 &&
                    SIGNED_SHIFT_INPUT(left_node) && g_request->speed != 0) {
#else
                if (sub_opnds[0]->disp >= 8 && sub_opnds[1]->disp <= 15 &&
                    !SHCGEN_UNSIGNED_OPERAND(node->type) &&
                    g_request->speed != 0) {
#endif
                    emit_signed_right_shift(node, sub_opnds[0], sub_opnds[1],
                                            macro_operands);
                } else {
                    if (!(node->op == SHCGEN_IL_A_DIV ||
                          node->op == SHCGEN_IL_DIV ||
                          SIGNED_SHIFT_INPUT(left_node))) {
                        shift_kind = SHCGEN_SHIFT_LOGICAL_RIGHT;
                    } else {
                        shift_kind = SHCGEN_SHIFT_ARITH_RIGHT;
                    }
                    emit_right_shift_by_constant(
                        sub_opnds[1], sub_opnds[0]->disp, shift_kind);
                }
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
                free_macro_operand_list(macro_operands);
                entries += entries_used;
#endif
#if SHC_RELEASE >= 5026
            } else if (op == SHCGEN_MACRO_FPRSET_SINGLE ||
                       op == SHCGEN_MACRO_FPRSET_DOUBLE) {
                // A value's template needs the FPRSET with SHCGEN_SET_FPSCR_PR,
                // and a condition's test with SHCGEN_SET_CONDITION_PR.
                emit_pr_change = 0;
                if ((node->desc->mode_flags & SHCGEN_EMIT_CONDITION) != 0) {
                    if ((node->desc->mode_flags & SHCGEN_SET_CONDITION_PR) !=
                        0) {
                        emit_pr_change = 1;
                    }
                } else if ((node->desc->mode_flags & SHCGEN_SET_FPSCR_PR) !=
                           0) {
                    emit_pr_change = 1;
                }
                if (emit_pr_change != 0) {
                    sub_opnds[0] = ENTRY_OPERAND(0);
                    sub_opnds[1] = ENTRY_OPERAND(1);
                    if (entries->op == SHCGEN_MACRO_FPRSET_SINGLE) {
                        emit_psd_for_node(SHC_OP_FPRSET, -1, 0,
                                          SHCGEN_FPRSET_SINGLE, sub_opnds[0],
                                          sub_opnds[1], node);
                    } else {
                        emit_psd_for_node(SHC_OP_FPRSET, -1, 0,
                                          SHCGEN_FPRSET_DOUBLE, sub_opnds[0],
                                          sub_opnds[1], node);
                    }
                }
            } else if (op == SHCGEN_MACRO_STORE_DR_PAIR) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_dr_pair_store(node, sub_opnds[0], sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
            } else if (op == SHCGEN_MACRO_LOAD_DR_PAIR) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                emit_dr_pair_load(node, sub_opnds[0], sub_opnds[1]);
                free_ea(sub_opnds[0]);
                free_ea(sub_opnds[1]);
#endif
            } else {
                sub_opnds[0] = ENTRY_OPERAND(0);
                sub_opnds[1] = ENTRY_OPERAND(1);
                if ((entries->flags & SHCGEN_ENTRY_SWAP_IF_R0) != 0 &&
                    sub_opnds[0]->base == SHC_REG_R0) {
                    opnd = sub_opnds[0];
                    sub_opnds[0] = sub_opnds[1];
                    sub_opnds[1] = opnd;
                }
                opnd = ENTRY_OPERAND(2);
                if (opnd != 0) {
                    tmp_reg = opnd->base;
                    free_ea(opnd);
                } else {
                    tmp_reg = -1;
                }
                if (node->op == SHCGEN_IL_ARG && node->desc->builtin != 0) {
                    // A builtin's entries take its access width. In a MACWL
                    // loop the AND takes the word size too, which
                    // emit_psd_instruction makes long.
                    switch (node->desc->builtin) {
                    case SHCGEN_BUILTIN_GBR_READ_BYTE:
                    case SHCGEN_BUILTIN_GBR_WRITE_BYTE:
                    case SHCGEN_BUILTIN_GBR_AND_BYTE:
                    case SHCGEN_BUILTIN_GBR_OR_BYTE:
                    case SHCGEN_BUILTIN_GBR_XOR_BYTE:
                    case SHCGEN_BUILTIN_GBR_TST_BYTE:
                        size_code = SHC_SIZE_BYTE;
                        break;
                    case SHCGEN_BUILTIN_GBR_READ_WORD:
                    case SHCGEN_BUILTIN_GBR_WRITE_WORD:
                    case SHCGEN_BUILTIN_MACW:
                    case SHCGEN_BUILTIN_MACWL:
                        size_code = SHC_SIZE_WORD;
                        break;
                    case SHCGEN_BUILTIN_GBR_READ_LONG:
                    case SHCGEN_BUILTIN_GBR_WRITE_LONG:
                    case SHCGEN_BUILTIN_MACL:
                    case SHCGEN_BUILTIN_MACLL:
                        size_code = SHC_SIZE_LONG;
                        break;
                    default:
                        size_code = psd_size_code_of_node(node);
                        break;
                    }
                    switch (node->desc->builtin) {
                    case SHCGEN_BUILTIN_GBR_WRITE_BYTE:
                    case SHCGEN_BUILTIN_GBR_WRITE_WORD:
                    case SHCGEN_BUILTIN_GBR_WRITE_LONG:
                        if ((sub_opnds[1]->type & SHC_EA_MODE_MASK) ==
                            SHC_EA_GBR_REL) {
                            sub_opnds[1]->type |= SHC_EA_VOLATILE;
                        }
                        break;
                    case SHCGEN_BUILTIN_GBR_TST_BYTE:
                        if ((sub_opnds[1]->type & SHC_EA_MODE_MASK) ==
                            SHC_EA_GBR_INDEXED) {
                            sub_opnds[1]->type |= SHC_EA_VOLATILE;
                        }
                        break;
                    case SHCGEN_BUILTIN_GBR_READ_BYTE:
                    case SHCGEN_BUILTIN_GBR_READ_WORD:
                    case SHCGEN_BUILTIN_GBR_READ_LONG:
                        if ((sub_opnds[0]->type & SHC_EA_MODE_MASK) ==
                            SHC_EA_GBR_REL) {
                            sub_opnds[0]->type |= SHC_EA_VOLATILE;
                        }
                        break;
                    }
                } else {
                    size_code = psd_size_code_of_node(node);
                }
                emit_psd_for_node(entries->op, tmp_reg, 0, size_code,
                                  sub_opnds[0], sub_opnds[1], node);
            }

            // After a macro, entries is its last continuation, whose own flags
            // and first operand give the stack adjustment.
            if ((entries->flags & SHCGEN_ENTRY_STACK_DELTA) != 0) {
                sub_opnds[0] = ENTRY_OPERAND(0);
                update_stack_travel(1, sub_opnds[0]->disp, 0);
                free_ea(sub_opnds[0]);
            }
        } else {
        skip_entry:
            entries++;
            continue;
        }
        entries++;
    }
}
