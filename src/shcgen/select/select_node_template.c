// The choice of a node's template, by its type, the CPU and the classes of its
// operands.
#include "shcgen_call.h"
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_select.h"
#include "shcgen_template_plan.h"

// The index of a matrix axis whose row or column scan_matrix_rules finds.
#define SCAN_RULES (-1)
// The size of a matrix cell in the original's tables, a Win32 pointer.
#define WIN32_CELL_BYTES 4

// A pair selector's choice for a left and a right type class. Each use
// indexes it afresh, since a pointer to it changes the code of VC4 and VC6.
#define PAIR_CHOICE(table, left, right)                                        \
    ((table)->choice[(left) * SHCGEN_CLASS_COUNT + (right)])

short SHC_CDECL operand_type_class(shcgen_node *node)
{
    short type_class;

    SHCGEN_HOST_INIT(type_class, SHCGEN_CLASS_SMALL_INT);
    switch (node->type & SHCGEN_TY_BASE_MASK) {
    case SHCGEN_TY_CHAR:
    case SHCGEN_TY_SHORT:
        type_class = SHCGEN_CLASS_SMALL_INT;
        break;
    case SHCGEN_TY_INT:
    case SHCGEN_TY_LONG:
        type_class = SHCGEN_CLASS_INT;
        break;
    case SHCGEN_TY_POINTER:
    case SHCGEN_TY_FUNCTION:
    case SHCGEN_TY_ARRAY:
    case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_2:
    case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_4:
        type_class = SHCGEN_CLASS_ADDRESS;
        break;
    case SHCGEN_TY_FLOAT:
        type_class = SHCGEN_CLASS_FLOAT;
        break;
    case SHCGEN_TY_DOUBLE:
    case SHCGEN_TY_LONG_DOUBLE:
        type_class = SHCGEN_CLASS_DOUBLE;
        break;
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_OPERAND_TYPE);
        break;
    }
    return type_class;
}

short SHC_CDECL template_copy_register(shcgen_node *node,
                                       unsigned char result_code)
{
    short reg;

    reg = -1;
    switch (result_code) {
    case SHCGEN_RESULT_SLOT0:
        reg = node->desc->template_regs[0];
        break;
    case SHCGEN_RESULT_SLOT1:
        reg = node->desc->template_regs[1];
        break;
    case SHCGEN_RESULT_R0:
        reg = SHC_REG_R0;
        break;
    case SHCGEN_RESULT_FR0:
        reg = SHC_REG_FR0;
        break;
    }
    if ((reg < SHC_REG_R0 || reg > SHC_REG_R3) &&
        (reg < SHC_REG_FR0 || reg > SHC_REG_FR3)) {
        reg = -1;
    }
    return reg;
}

int SHC_CDECL r0_result_left_to_chooser(shcgen_node *node,
                                        shcgen_tmpl_header *tmpl)
{
    signed char op;

    if (node->desc->pref_regs != SHCGEN_R0_MASK) {
        return 0;
    }
    op = (signed char)node->op;
    if (op == SHCGEN_IL_MUL) {
        return tmpl != &g_tmpl_amul005 && tmpl != &g_tmpl_amul007 &&
               tmpl != &g_tmpl_amul008;
    }
    return SHCGEN_WRITES_LEFT(op) &&
           ((node->type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
            (node->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_POINTER);
}

short SHC_CDECL select_by_predicate(shcgen_node *node,
                                    const shcgen_tmpl_cond *entries,
                                    shcgen_tmpl_header **tmpl_out,
                                    shcgen_tmpl_matrix **matrix_out,
                                    short reselect)
{
    int i;
    int selected;

    // Put row's target in its output, and end the search. VC4.1 and VC6 build
    // the originals' branches only with the stores in each case.
#define SELECT_TARGET(row)                                                     \
    do {                                                                       \
        if ((row).target_kind == SHCGEN_CHOICE_DIRECT) {                       \
            *tmpl_out = (row).target;                                          \
            reselect = 0;                                                      \
        } else {                                                               \
            *matrix_out = (row).target;                                        \
        }                                                                      \
        selected = 1;                                                          \
    } while (0)

    selected = 0;
    for (i = 0; !selected; i++) {
        switch (entries[i].predicate) {
        case SHCGEN_WHEN_MUL16:
            if (node->op == SHCGEN_IL_MUL &&
                mul_fits_16bit_multiply(node) != 0) {
                SELECT_TARGET(entries[i]);
            }
            break;
        case SHCGEN_WHEN_FPU:
            if (SHCGEN_FPU_LEVEL() != 0) {
                SELECT_TARGET(entries[i]);
            }
            break;
#if SHC_RELEASE != 5010
        case SHCGEN_WHEN_SH4:
            if (g_request->cpu == SHCGEN_CPU_SH4) {
                SELECT_TARGET(entries[i]);
            }
            break;
#endif
        case SHCGEN_WHEN_DEFAULT:
            SELECT_TARGET(entries[i]);
            break;
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_TEMPLATE_PREDICATE);
            break;
        }
    }
#undef SELECT_TARGET
    return reselect;
}

// RESELECT_SO_FAR holds the result until a matrix is looked up. VC6 builds the
// originals of R04 and later only where the parameter layout, as an int, holds
// it.
#if SHC_VC6
#define RESELECT_SO_FAR layout
#else
#define RESELECT_SO_FAR reselect
#endif

short SHC_CDECL select_node_template(shcgen_node *node, const void *table,
                                     signed char layout,
                                     signed char by_constness,
                                     shcgen_tmpl_header **out)
{
    shcgen_tmpl_matrix *matrix;
    void *const *targets;
    shcgen_node *left_opnd;
    unsigned char *rules;
    short left_index;
    shcgen_node *right_opnd;
    short right_index;
    short reselect;
    signed char left_opnd_class;
    signed char right_opnd_class;

    // select_by_predicate takes RESELECT_SO_FAR unset, and gives it back only
    // with a matrix, whose lookup sets it. The native build sets it first, so
    // as to read no unset value.
    SHCGEN_HOST_INIT(reselect, 0);
    matrix = 0;
    if ((signed char)layout == SHCGEN_SELECT_TYPE) {
        const shcgen_type_select *select = table;

        targets = select->targets;
        if (node->op == SHCGEN_IL_NOT || SHCGEN_IS_COMPARISON(node->op)) {
            left_index = operand_type_class(node->child);
        } else {
            left_index = operand_type_class(node);
        }
        if (select->choice[left_index].target_kind == SHCGEN_CHOICE_DIRECT) {
            *out = targets[select->choice[left_index].index];
            reselect = 0;
        } else {
            if (select->choice[left_index].index == SHCGEN_CHOICE_UNAVAILABLE) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_TEMPLATE_CHOICE);
            }
            if (select->choice[left_index].target_kind ==
                SHCGEN_CHOICE_CONDITION) {
                const shcgen_tmpl_cond *list =
                    targets[select->choice[left_index].index];

                reselect = select_by_predicate(node, list, out, &matrix,
                                               (short)RESELECT_SO_FAR);
            } else {
                matrix = targets[select->choice[left_index].index];
                reselect = (short)RESELECT_SO_FAR;
            }
        }
    } else {
        const shcgen_pair_select *select = table;

        targets = select->targets;
        left_index = operand_type_class(node->child);
        if (node->op == SHCGEN_IL_CAST) {
            right_index = operand_type_class(node);
        } else {
            right_index =
                operand_type_class((node->child != 0) ? node->child->next : 0);
        }
        if (PAIR_CHOICE(select, left_index, right_index).target_kind ==
            SHCGEN_CHOICE_DIRECT) {
            *out = targets[PAIR_CHOICE(select, left_index, right_index).index];
            reselect = 0;
        } else {
            if (PAIR_CHOICE(select, left_index, right_index).index ==
                SHCGEN_CHOICE_UNAVAILABLE) {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_TEMPLATE_CHOICE);
            }
            if (PAIR_CHOICE(select, left_index, right_index).target_kind ==
                SHCGEN_CHOICE_CONDITION) {
                const shcgen_tmpl_cond *list =
                    targets[PAIR_CHOICE(select, left_index, right_index).index];

                reselect = select_by_predicate(node, list, out, &matrix,
                                               (short)RESELECT_SO_FAR);
            } else {
                matrix =
                    targets[PAIR_CHOICE(select, left_index, right_index).index];
                reselect = (short)RESELECT_SO_FAR;
            }
        }
    }
    if (matrix != 0) {
        left_opnd = node->child;
        right_opnd = (left_opnd != 0) ? left_opnd->next : 0;
        rules = matrix->rules;
        if (by_constness == 1) {
            RESELECT_SO_FAR = 1;
            left_opnd_class =
                (left_opnd != 0 && left_opnd->op == SHCGEN_IL_CONST)
                    ? SHCGEN_OPND_CONSTANT
                    : SHCGEN_OPND_OTHER;
            right_opnd_class =
                (right_opnd != 0 && right_opnd->op == SHCGEN_IL_CONST)
                    ? SHCGEN_OPND_CONSTANT
                    : SHCGEN_OPND_OTHER;
        } else {
            RESELECT_SO_FAR = 0;
            left_opnd_class =
                left_opnd ? left_opnd->desc->opnd_class : SHCGEN_OPND_OTHER;
            right_opnd_class =
                right_opnd ? right_opnd->desc->opnd_class : SHCGEN_OPND_OTHER;
        }
        left_index = matrix->left[left_opnd_class].index;
        if (left_index == SCAN_RULES) {
            left_index = scan_matrix_rules(
                left_opnd, rules, matrix->left[left_opnd_class].first_rule);
        }
        right_index = matrix->right[right_opnd_class].index;
        if (right_index == SCAN_RULES) {
            right_index = scan_matrix_rules(
                right_opnd, rules, matrix->right[right_opnd_class].first_rule);
        }
        if (left_index < 0 || right_index < 0) {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_TEMPLATE_CHOICE);
        }
        // row_bytes and WIN32_CELL_BYTES count the original's bytes. A
        // native cell can be wider, so the offset scales by its size.
        *out = *(shcgen_tmpl_header *const *)((const char *)matrix->cells +
                                              (matrix->row_bytes * left_index +
                                               WIN32_CELL_BYTES * right_index) *
                                                  (sizeof *matrix->cells /
                                                   WIN32_CELL_BYTES));
        reselect = (short)RESELECT_SO_FAR;
    }
    return reselect;
}

#undef RESELECT_SO_FAR

void SHC_CDECL reselect_value_template(shcgen_node *node)
{
    void *type_select;
    void *pair_select;
    int handler_index;
    unsigned char node_type;
    signed char handler_kind;

    node->desc->tmpl = 0;
    handler_index = prepare_handler_index((signed char)node->op);
    // node_type takes node's type inside the test, after handler_index is
    // tested, as in the originals. With node_type taken before the if, 12 of
    // VC4.1's 487 bytes differ. In VC6's, 259 of its 501 differ.
    if (handler_index != -1 &&
        ((node_type = node->type,
          (node_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) ||
         (node_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
         (node_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY)) {
        handler_kind = g_prepare_handler_kind[handler_index];
        if (handler_kind == SHCGEN_SELECT_TYPE) {
            select_node_template(node, g_prepare_handler_table[handler_index],
                                 SHCGEN_SELECT_TYPE, 0, &node->desc->tmpl);
        } else if (handler_kind == SHCGEN_SELECT_PAIR) {
            select_node_template(node, g_prepare_handler_table[handler_index],
                                 SHCGEN_SELECT_PAIR, 0, &node->desc->tmpl);
        } else if (handler_kind == SHCGEN_HANDLER_VARIANT) {
            if (select_cpu_variant((shcgen_cpu_variant_row *)
                                       g_prepare_handler_table[handler_index],
                                   &type_select, &pair_select) != 0) {
                select_node_template(node, type_select, SHCGEN_SELECT_TYPE, 0,
                                     &node->desc->tmpl);
            } else {
                select_node_template(node, pair_select, SHCGEN_SELECT_PAIR, 0,
                                     &node->desc->tmpl);
            }
        } else if (node->op == SHCGEN_IL_ASSIGN) {
            if ((node_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
                (node_type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
                node->desc->tmpl = select_aggregate_assign_template(node, 1);
            } else if (g_request->little_endian == 0) {
                select_node_template(node, &g_assign_big_endian_select,
                                     SHCGEN_SELECT_TYPE, 0, &node->desc->tmpl);
            } else {
                select_node_template(node, &g_assign_little_endian_select,
                                     SHCGEN_SELECT_TYPE, 0, &node->desc->tmpl);
            }
        } else if (node->op == SHCGEN_IL_CAST) {
            select_node_template(node, &g_cast_select, SHCGEN_SELECT_PAIR, 0,
                                 &node->desc->tmpl);
        } else if (node->op == SHCGEN_IL_CALL) {
            choose_call_registers(node, -1, 0);
        } else {
            report_stage_message(SHCGEN_MSG_BAD_PREPARE_HANDLER, g_msg_filn,
                                 g_msg_line, g_msg_listno, 0);
        }
    } else {
        report_stage_message(SHCGEN_MSG_BAD_PREPARE_HANDLER, g_msg_filn,
                             g_msg_line, g_msg_listno, 0);
    }
    if (node->desc->tmpl != 0) {
        apply_template_to_node(node, node->desc->tmpl, SHCGEN_SLOT_TEMPLATE, 0,
                               0, result_reg_exclusion_mask(node), node);
    }
}

short SHC_CDECL select_cpu_variant(shcgen_cpu_variant_row *variants,
                                   void **type_out, void **pair_out)
{
    signed char variant_index;
    signed char bit;
    signed char matched;
    signed char bits_set;
    signed char failed;
    signed char row_flags;
    int flag_bit;
    short result;

    variant_index = 0;
    row_flags = variants[0].flags;
    while (row_flags != 0) {
        bit = 0;
        bits_set = 0;
        matched = 0;
        failed = 0;
        while (bit < 8) {
            flag_bit = (1 << bit) & (int)row_flags;
            if (flag_bit != 0) {
                bits_set++;
                switch (flag_bit) {
#define CPU_CASE(mask, test)                                                   \
    case mask:                                                                 \
        if (test) {                                                            \
            matched++;                                                         \
        } else {                                                               \
            failed = 1;                                                        \
        }                                                                      \
        break;
                    CPU_CASE(SHCGEN_VARIANT_SH1,
                             g_request->cpu == SHCGEN_CPU_SH1)
                    CPU_CASE(SHCGEN_VARIANT_NOT_SH1,
                             g_request->cpu != SHCGEN_CPU_SH1)
                    CPU_CASE(SHCGEN_VARIANT_SH3_UP,
                             g_request->cpu >= SHCGEN_CPU_SH3)
                    CPU_CASE(SHCGEN_VARIANT_SPEED, g_request->speed != 0)
#undef CPU_CASE
                default:
                    failed = 1;
                    break;
                }
                if (failed == 1) {
                    break;
                }
            }
            bit++;
        }
        if (bit == 8 && matched == bits_set) {
            break;
        }
        variant_index++;
        row_flags = variants[variant_index].flags;
    }
    if (variants[variant_index].layout == SHCGEN_SELECT_TYPE) {
        *type_out = variants[variant_index].target;
        result = 1;
    } else {
        *pair_out = variants[variant_index].target;
        result = 0;
    }
    return result;
}
