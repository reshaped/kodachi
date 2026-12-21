// The label of the runtime routine that a CALL entry of a template names.
#include "shcgen_addr.h"
#include "shcgen_io.h"
#include "shcgen_select.h"

// A template entry stores its operand code in the low word.
#define OPERAND_CODE_MASK 0xffff

#define LEFT_TO_RIGHT_CASE                                                     \
    case SHCGEN_ROUTINE_LEFT_TO_RIGHT:                                         \
        labno = select_conversion_routine(left, right);                        \
        break;

// R10 reads only the low word of opnd_code. Matching VC4.1 requires
// the original parameter promotion to int.
#if SHC_RELEASE == 5010
shcgen_ea *SHC_CDECL make_call_routine_operand(unsigned short opnd_code,
                                               shcgen_node *node)
#else
shcgen_ea *SHC_CDECL make_call_routine_operand(int opnd_code, shcgen_node *node)
#endif
{
    shcgen_node *left;
    shcgen_node *right;
    short labno;
#if SHC_RELEASE == 5010
    unsigned short code;

    // R10's operand code is its own descriptor word.
    left = node->child;
    right = (left != 0) ? left->next : 0;
    code = (unsigned short)opnd_code & SHCGEN_OPERAND_INDEX_MASK;
    labno = (short)code;
    switch (code) {
#else
    unsigned int descriptor;

    descriptor = SHCGEN_OPERAND_DESC(opnd_code & OPERAND_CODE_MASK);
    left = node->child;
    right = (left != 0) ? left->next : 0;
    labno = (short)descriptor;
    switch (opnd_code & OPERAND_CODE_MASK) {
#endif
    case SHCGEN_ROUTINE_ARITHMETIC:
        labno = select_arithmetic_routine(node);
        break;
    case SHCGEN_ROUTINE_LEFT_TO_RESULT:
        labno = select_conversion_routine(left, node);
        break;
    case SHCGEN_ROUTINE_RIGHT_TO_LEFT:
        labno = select_conversion_routine(right, left);
        break;
        SHCGEN_VC6_CASES(LEFT_TO_RIGHT_CASE)
    case SHCGEN_ROUTINE_BIT_FIELD_STORE:
        labno = select_bit_field_routine(SHCGEN_ROUTINE_BIT_FIELD_STORE,
                                         (signed char)left->type);
        break;
    case SHCGEN_ROUTINE_BIT_FIELD_EXTRACT:
        labno = select_bit_field_routine(SHCGEN_ROUTINE_BIT_FIELD_EXTRACT,
                                         (signed char)node->type);
        break;
    case SHCGEN_ROUTINE_COPY:
        labno = select_copy_routine(node);
        break;
        SHCGEN_OTHER_CASES(LEFT_TO_RIGHT_CASE)
    case SHCGEN_ROUTINE_SHIFT:
        labno = select_shift_routine(node);
        break;
    }
    return new_label_operand(labno);
}

short SHC_CDECL select_shift_routine(shcgen_node *node)
{
    shcgen_node *left;
    shcgen_node *right;
    int shift;
    short routine;

    SHCGEN_HOST_INIT(routine, 0);
    left = node->child;
    right = (left != 0) ? left->next : 0;
    shift = right->desc->value.disp;
    switch (node->op) {
    case SHCGEN_IL_SL:
    case SHCGEN_IL_A_SL:
        routine = (short)(shift + SHCGEN_RT_STA_SFTL0);
        break;
    case SHCGEN_IL_SR:
    case SHCGEN_IL_A_SR:
        if (SHCGEN_SIGNED_OPERAND(left->type)) {
            routine = (short)(shift + SHCGEN_RT_STA_SFTRA0);
        } else {
            routine = (short)(shift + SHCGEN_RT_STA_SFTRL0);
        }
        break;
    default:
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn, g_msg_line,
                             g_msg_listno, 0);
        break;
    }
    return routine;
}

// The most bytes _quick_evn_mvn and _quick_odd_mvn move.
#define SHORT_MVN_LIMIT 64

short SHC_CDECL select_copy_routine(shcgen_node *node)
{
    short label;
    shcgen_node_desc *desc;

    SHCGEN_HOST_INIT(label, 0);
    if (node->op == SHCGEN_IL_ARG) {
        desc = node->desc;
        switch (desc->builtin) {
        case SHCGEN_BUILTIN_STRCPY:
            label = (short)(((desc->eval_flags & SHCGEN_WIDE_COPY) == 0)
                                ? SHCGEN_RT_SLOW_STRCPY
                                : SHCGEN_RT_QUICK_STRCPY);
            break;
        case SHCGEN_BUILTIN_STRCMP:
            label = (short)(((desc->eval_flags & SHCGEN_WIDE_COPY) == 0)
                                ? SHCGEN_RT_SLOW_STRCMP1
                                : SHCGEN_RT_QUICK_STRCMP1);
            break;
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
            break;
        }
    } else if ((node->desc->eval_flags & SHCGEN_WIDE_COPY) != 0) {
        // node->val counts bytes, a multiple of four here. Up to
        // SHORT_MVN_LIMIT, _quick_evn_mvn moves an even number of longwords
        // and _quick_odd_mvn an odd number.
        if (node->val <= SHORT_MVN_LIMIT) {
            label = (short)(((node->val & 7) == 0) ? SHCGEN_RT_QUICK_EVN_MVN
                                                   : SHCGEN_RT_QUICK_ODD_MVN);
        } else {
            label = SHCGEN_RT_QUICK_MVN;
        }
    } else {
        label = SHCGEN_RT_SLOW_MVN;
    }
    return label;
}

// The bits of a type that tell its size and its signedness apart.
#define BIT_FIELD_TYPE_MASK (SHCGEN_TY_LONG | SHCGEN_TY_UNSIGNED)
#define BIT_FIELD_TYPE_SHIFT 2

short SHC_CDECL select_bit_field_routine(short selector, unsigned char type)
{
    short type_index;

    type_index =
        (signed char)(type & BIT_FIELD_TYPE_MASK) >> BIT_FIELD_TYPE_SHIFT;
    if (selector == SHCGEN_ROUTINE_BIT_FIELD_EXTRACT) {
        return (short)g_bit_field_extract_routines[type_index];
    }
    return (short)g_bit_field_store_routines[type_index];
}

short SHC_CDECL select_conversion_routine(shcgen_node *from, shcgen_node *to)
{
    short label;
    unsigned char type_bits;

    SHCGEN_HOST_INIT(label, 0);
    type_bits = from->type;
    if ((type_bits & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
        if (SHCGEN_SIGNED_OPERAND(to->type)) {
            label = SHCGEN_RT_DTOI;
        } else {
            label = SHCGEN_RT_DTOU;
        }
    } else if ((type_bits & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
        if (SHCGEN_SIGNED_OPERAND(to->type)) {
            label = SHCGEN_RT_STOI;
        } else {
            label = SHCGEN_RT_STOU;
        }
    } else if (SHCGEN_SIGNED_OPERAND(type_bits)) {
        if ((to->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
            label = SHCGEN_RT_ITOD;
        } else if ((to->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
            label = SHCGEN_RT_ITOS;
        } else {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
        }
    } else {
        if ((to->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
            label = SHCGEN_RT_UTOD;
        } else if ((to->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
            label = SHCGEN_RT_UTOS;
        } else {
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_ROUTINE);
        }
    }
    return label;
}

// g_request->division, from -division=cpu, peripheral or nomask. It picks the
// routine of a signed 32-bit / or % alone.
#define DIVISION_CPU 0
#define DIVISION_PERIPHERAL 1
#define DIVISION_NOMASK 2

SHCGEN_ARITHMETIC_RESULT SHC_CDECL select_arithmetic_routine(shcgen_node *node)
{
    // VC4 builds the originals before R04 only with these locals, in an order
    // for each but R26's. From R26's, R28's to R03's have 2424 bytes for 2416.
    // GREATER_OPERANDS and LESS_OPERANDS below go through them.
#if SHC_RELEASE == 5028
    shcgen_node_desc *left_desc;
    shcgen_ea *left_ea;
    shcgen_node *left;
    SHCGEN_ARITHMETIC_RESULT result;
    shcgen_ea *mem;
    shcgen_node *right;
    unsigned char mod_type;
    unsigned char type_bits;
    int kind;
    shcgen_node_desc *right_desc;
    shcgen_ea *right_ea;
#elif SHC_RELEASE >= 5031 && SHC_RELEASE < 5104
    shcgen_node *left;
    unsigned char type_bits;
    shcgen_node *right;
    unsigned char mod_type;
#if SHC_RELEASE >= 5103
    int kind;
    shcgen_node_desc *right_desc;
    shcgen_ea *mem;
    shcgen_ea *left_ea;
    shcgen_ea *right_ea;
#elif SHC_RELEASE == 5101
    shcgen_ea *right_ea;
    shcgen_ea *left_ea;
    shcgen_ea *mem;
    int kind;
#else
    shcgen_ea *right_ea;
    shcgen_node_desc *right_desc;
    shcgen_ea *mem;
    shcgen_ea *left_ea;
    int kind;
#endif
    SHCGEN_ARITHMETIC_RESULT result;
#elif SHC_RELEASE == 5010
    shcgen_ea *right_ea;
    shcgen_node *left;
    unsigned char type_bits;
    shcgen_node *right;
    unsigned char mod_type;
    shcgen_ea *left_ea;
    SHCGEN_ARITHMETIC_RESULT result;
#else
    shcgen_node *left;
    shcgen_node *right;
    unsigned char type_bits;
    unsigned char mod_type;
    SHCGEN_ARITHMETIC_RESULT result;
#endif

    // SHCGEN_MSG_BAD_ROUTINE ends the run, so the original never returns result
    // unset. The native build sets it to 0 for a test whose report returns.
    SHCGEN_HOST_INIT(result, 0);
    // VC4.1 builds R26's original only from the if. With a conditional
    // expression, 26 of its 2416 bytes differ. No count of names above the
    // function makes it match.
    left = node->child;
    if (left != 0) {
        right = left->next;
    } else {
        right = 0;
    }
    // A double - or / takes the _DR routine when its left operand was
    // evaluated first. A -= or /= whose left operand isn't a double never
    // takes it.
    switch (node->op) {
    case SHCGEN_IL_ADD:
    case SHCGEN_IL_A_ADD:
        type_bits = (unsigned char)(right->type & SHCGEN_TY_BASE_MASK);
        if (type_bits == SHCGEN_TY_DOUBLE) {
            return SHCGEN_RT_ADDD;
        }
        if (type_bits == SHCGEN_TY_FLOAT) {
            return SHCGEN_RT_ADDS;
        }
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        return result;
    case SHCGEN_IL_SUB:
    case SHCGEN_IL_A_SUB:
        type_bits = (unsigned char)(right->type & SHCGEN_TY_BASE_MASK);
        if (type_bits == SHCGEN_TY_DOUBLE) {
            if (node->op == SHCGEN_IL_A_SUB &&
                (left->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_DOUBLE) {
                return SHCGEN_RT_SUBD;
            }
            return (SHCGEN_ARITHMETIC_RESULT)((node->desc->eval_flags &
                                               SHCGEN_RIGHT_FIRST) != 0
                                                  ? SHCGEN_RT_SUBD
                                                  : SHCGEN_RT_SUBDR);
        }
        if (type_bits == SHCGEN_TY_FLOAT) {
            return SHCGEN_RT_SUBS;
        }
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        return result;
    case SHCGEN_IL_MUL:
    case SHCGEN_IL_A_MUL:
        type_bits = (unsigned char)(right->type & SHCGEN_TY_BASE_MASK);
        if (type_bits == SHCGEN_TY_DOUBLE) {
            return SHCGEN_RT_MULD;
        }
        if (type_bits == SHCGEN_TY_FLOAT) {
            return SHCGEN_RT_MULS;
        }
        if (type_bits == SHCGEN_TY_INT || type_bits == SHCGEN_TY_LONG) {
            return SHCGEN_RT_MULI;
        }
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        return result;
    case SHCGEN_IL_DIV:
    case SHCGEN_IL_A_DIV:
        type_bits = right->type;
        if ((type_bits & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE) {
            if (node->op == SHCGEN_IL_A_DIV &&
                (left->type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_DOUBLE) {
                return SHCGEN_RT_DIVD;
            }
            return (SHCGEN_ARITHMETIC_RESULT)((node->desc->eval_flags &
                                               SHCGEN_RIGHT_FIRST) != 0
                                                  ? SHCGEN_RT_DIVD
                                                  : SHCGEN_RT_DIVDR);
        }
        if ((type_bits & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
            return SHCGEN_RT_DIVS;
        }
        if ((type_bits & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_LONG &&
            (type_bits & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_INT) {
            if ((type_bits & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
                if (SHCGEN_SIGNED_OPERAND(type_bits)) {
                    return SHCGEN_RT_DIVWS;
                }
                return SHCGEN_RT_DIVWU;
            }
            if ((type_bits & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR) {
                if (SHCGEN_SIGNED_OPERAND(type_bits)) {
                    return SHCGEN_RT_DIVBS;
                }
                return SHCGEN_RT_DIVBU;
            }
            report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
            return result;
        }
        if (SHCGEN_SIGNED_OPERAND(type_bits)) {
            switch (g_request->division) {
            case DIVISION_CPU:
                return SHCGEN_RT_DIVLS;
            case DIVISION_PERIPHERAL:
                return SHCGEN_RT_DIVLSP;
            case DIVISION_NOMASK:
                return SHCGEN_RT_DIVLSPNM;
            default:
                report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                                     (unsigned int)g_msg_line,
                                     (int)g_msg_listno, 0);
                return result;
            }
        }
        return SHCGEN_RT_DIVLU;
    case SHCGEN_IL_MOD:
    case SHCGEN_IL_A_MOD:
        mod_type = right->type;
        if ((mod_type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_LONG &&
            (mod_type & SHCGEN_TY_BASE_MASK) != SHCGEN_TY_INT) {
            if ((mod_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT) {
                if (SHCGEN_SIGNED_OPERAND(mod_type)) {
                    return SHCGEN_RT_MODWS;
                }
                return SHCGEN_RT_MODWU;
            }
            if ((mod_type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR) {
                if (SHCGEN_SIGNED_OPERAND(mod_type)) {
                    return SHCGEN_RT_MODBS;
                }
                return SHCGEN_RT_MODBU;
            }
            report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                                 (unsigned int)g_msg_line, (int)g_msg_listno,
                                 0);
            return result;
        }
        if (SHCGEN_SIGNED_OPERAND(mod_type)) {
            switch (g_request->division) {
            case DIVISION_CPU:
                return SHCGEN_RT_MODLS;
            case DIVISION_PERIPHERAL:
                return SHCGEN_RT_MODLSP;
            case DIVISION_NOMASK:
                return SHCGEN_RT_MODLSPNM;
            default:
                report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                                     (unsigned int)g_msg_line,
                                     (int)g_msg_listno, 0);
                return result;
            }
        }
        return SHCGEN_RT_MODLU;
    case SHCGEN_IL_SR:
    case SHCGEN_IL_A_SR:
        type_bits = node->type;
        if (SHCGEN_SIGNED_OPERAND(type_bits)) {
            return SHCGEN_RT_SFTRA;
        }
        return SHCGEN_RT_SFTRL;
    case SHCGEN_IL_A_SL:
        return SHCGEN_RT_SFTL;
    // With a false label, == and != each call the other's routine.
    case SHCGEN_IL_EQ:
        type_bits = (unsigned char)(right->type & SHCGEN_TY_BASE_MASK);
        if (type_bits == SHCGEN_TY_DOUBLE) {
            if (node->desc->false_label == 0) {
                result = SHCGEN_RT_EQD;
            } else {
                result = SHCGEN_RT_NED;
            }
            return result;
        }
        if (type_bits == SHCGEN_TY_FLOAT) {
            if (node->desc->false_label == 0) {
                result = SHCGEN_RT_EQS;
            } else {
                result = SHCGEN_RT_NES;
            }
            return result;
        }
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        return result;
    case SHCGEN_IL_NE:
        type_bits = (unsigned char)(right->type & SHCGEN_TY_BASE_MASK);
        if (type_bits == SHCGEN_TY_DOUBLE) {
            if (node->desc->false_label == 0) {
                result = SHCGEN_RT_NED;
            } else {
                result = SHCGEN_RT_EQD;
            }
            return result;
        }
        if (type_bits == SHCGEN_TY_FLOAT) {
            if (node->desc->false_label == 0) {
                result = SHCGEN_RT_NES;
            } else {
                result = SHCGEN_RT_EQS;
            }
            return result;
        }
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        return result;

        // GREATER_OPERANDS and LESS_OPERANDS set left_ea and right_ea alike.
        // Their spellings differ by release, as each original's allocation of
        // right_desc, mem and kind needs.
#if SHC_RELEASE == 5028
#define GREATER_OPERANDS()                                                     \
    left_desc = left->desc;                                                    \
    left_ea = SHCGEN_RESULT_EA(left_desc);                                     \
    right_desc = right->desc;                                                  \
    mem = right_desc->mem_ea;                                                  \
    kind = SHCGEN_EA_MODE_OR_NONE(mem);                                        \
    right_ea = SHCGEN_SELECT_RESULT(right_desc, mem, kind)
#define LESS_OPERANDS() GREATER_OPERANDS()
#elif SHC_RELEASE == 5101
#define LESS_OPERANDS()                                                        \
    left_ea = SHCGEN_RESULT_EA(left->desc);                                    \
    right_ea = SHCGEN_RESULT_EA(right->desc)
#define GREATER_OPERANDS()                                                     \
    left_ea = SHCGEN_RESULT_EA(left->desc);                                    \
    mem = right->desc->mem_ea;                                                 \
    kind = SHCGEN_EA_MODE_OR_NONE(mem);                                        \
    right_ea = SHCGEN_SELECT_RESULT(right->desc, mem, kind)
#elif SHC_RELEASE >= 5031 && SHC_RELEASE < 5104
#define LESS_OPERANDS()                                                        \
    left_ea = SHCGEN_RESULT_EA(left->desc);                                    \
    right_desc = right->desc;                                                  \
    right_ea = SHCGEN_RESULT_EA(right_desc)
#define GREATER_OPERANDS()                                                     \
    left_ea = SHCGEN_RESULT_EA(left->desc);                                    \
    right_desc = right->desc;                                                  \
    mem = right_desc->mem_ea;                                                  \
    kind = SHCGEN_EA_MODE_OR_NONE(mem);                                        \
    right_ea = SHCGEN_SELECT_RESULT(right_desc, mem, kind)
#elif SHC_RELEASE == 5010
#define LESS_OPERANDS()                                                        \
    left_ea = SHCGEN_RESULT_EA(left->desc);                                    \
    right_ea = SHCGEN_RESULT_EA(right->desc)
#define GREATER_OPERANDS() LESS_OPERANDS()
#else
#define LESS_OPERANDS()                                                        \
    shcgen_ea *left_ea = SHCGEN_RESULT_EA(left->desc);                         \
    shcgen_ea *right_ea = SHCGEN_RESULT_EA(right->desc)
#define GREATER_OPERANDS() LESS_OPERANDS()
#endif

        // COMPARE_CASE returns d for a double, or d_swap when the right
        // operand was evaluated first. A float returns f_swap where left_ea's
        // base is R0 or right_ea's is R1, and f otherwise. The tests don't
        // read the mode, so an operand addressed through R0 or R1 counts too.
        // Each _swap routine is the reversed relation, as LT for GT.
#define COMPARE_CASE(op, operands, d, d_swap, f, f_swap)                       \
    case op:                                                                   \
        type_bits = (unsigned char)(right->type & SHCGEN_TY_BASE_MASK);        \
        if (type_bits == SHCGEN_TY_DOUBLE) {                                   \
            if ((node->desc->eval_flags & SHCGEN_RIGHT_FIRST) == 0) {          \
                result = d;                                                    \
            } else {                                                           \
                result = d_swap;                                               \
            }                                                                  \
            return result;                                                     \
        }                                                                      \
        if (type_bits == SHCGEN_TY_FLOAT) {                                    \
            operands();                                                        \
            if (left_ea->base != SHC_REG_R0 && right_ea->base != SHC_REG_R1) { \
                return f;                                                      \
            }                                                                  \
            return f_swap;                                                     \
        }                                                                      \
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,               \
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);  \
        return result

        // From R04 on these cases go GT, LT, GE and LE, as VC6 needs. Before
        // R04 they go LT, LE, GT and GE, as VC4.1 needs for R26 and R01. R10,
        // R28, R32 and R03 build either order alike.
#if SHC_RELEASE >= 5104
        COMPARE_CASE(SHCGEN_IL_GT, GREATER_OPERANDS, SHCGEN_RT_GTD,
                     SHCGEN_RT_LTD, SHCGEN_RT_GTS, SHCGEN_RT_LTS);
        COMPARE_CASE(SHCGEN_IL_LT, LESS_OPERANDS, SHCGEN_RT_LTD, SHCGEN_RT_GTD,
                     SHCGEN_RT_LTS, SHCGEN_RT_GTS);
        COMPARE_CASE(SHCGEN_IL_GE, GREATER_OPERANDS, SHCGEN_RT_GED,
                     SHCGEN_RT_LED, SHCGEN_RT_GES, SHCGEN_RT_LES);
        COMPARE_CASE(SHCGEN_IL_LE, LESS_OPERANDS, SHCGEN_RT_LED, SHCGEN_RT_GED,
                     SHCGEN_RT_LES, SHCGEN_RT_GES);
#else
        COMPARE_CASE(SHCGEN_IL_LT, LESS_OPERANDS, SHCGEN_RT_LTD, SHCGEN_RT_GTD,
                     SHCGEN_RT_LTS, SHCGEN_RT_GTS);
        COMPARE_CASE(SHCGEN_IL_LE, LESS_OPERANDS, SHCGEN_RT_LED, SHCGEN_RT_GED,
                     SHCGEN_RT_LES, SHCGEN_RT_GES);
        COMPARE_CASE(SHCGEN_IL_GT, GREATER_OPERANDS, SHCGEN_RT_GTD,
                     SHCGEN_RT_LTD, SHCGEN_RT_GTS, SHCGEN_RT_LTS);
        COMPARE_CASE(SHCGEN_IL_GE, GREATER_OPERANDS, SHCGEN_RT_GED,
                     SHCGEN_RT_LED, SHCGEN_RT_GES, SHCGEN_RT_LES);
#endif
#undef COMPARE_CASE
#undef GREATER_OPERANDS
#undef LESS_OPERANDS

    default:
        report_stage_message(SHCGEN_MSG_BAD_ROUTINE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
        return result;
    }
}
