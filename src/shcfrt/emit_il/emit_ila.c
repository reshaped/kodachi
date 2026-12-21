// Write a statement's tree to the .ila file in preorder, and trace each node
// to stdout under SHCFRT_DBG_ILA_DB1.
#include "shcfrt/trace.h"
#include "shcfrt_debug.h"
#include "shcfrt_emit.h"
#include "shcfrt_io.h"
#include "shcfrt_parser.h"

#define LDOUBLE_BYTES 12

#if SHC_RELEASE == 5010
#define NORMALIZE_IL_FP_KIND(m, k)                                             \
    do {                                                                       \
        if ((k) == TB_LDOUBLE) {                                               \
            (m) = (signed char)(((m) & 0x07) | TB_DOUBLE);                     \
        } else if ((g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) !=   \
                       0 &&                                                    \
                   (k) == TB_DOUBLE) {                                         \
            (m) = (signed char)(((m) & 0x07) | TB_FLOAT);                      \
        }                                                                      \
    } while (0)
#define NORMALIZE_IL_FP_MODE(m) NORMALIZE_IL_FP_KIND(m, TB_BASE(m))
#else
#define NORMALIZE_IL_FP_MODE(m)                                                \
    do {                                                                       \
        if (TB_BASE(m) == TB_LDOUBLE) {                                        \
            if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {        \
                (m) = (signed char)(((m) & 0x07) | TB_FLOAT);                  \
            } else {                                                           \
                (m) = (signed char)(((m) & 0x07) | TB_DOUBLE);                 \
            }                                                                  \
        } else if (TB_BASE(m) == TB_DOUBLE) {                                  \
            if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE ||        \
                (g_cmn_info->double_as_float & SHCFRT_DOUBLE_AS_FLOAT) != 0) { \
                (m) = (signed char)(((m) & 0x07) | TB_FLOAT);                  \
            }                                                                  \
        } else if (TB_BASE(m) == TB_FLOAT) {                                   \
            if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {        \
                (m) = (signed char)(((m) & 0x07) | TB_DOUBLE);                 \
            }                                                                  \
        }                                                                      \
    } while (0)
#endif

#define WRITE_IL(field) buf_write(g_buf_ila, &(field), (int)sizeof(field))

void SHC_CDECL emit_ast_expr_stmt(shcfrt_expr *node)
{
    g_ast_emit_count = 0;
    emit_ast_preorder(node);
}

void SHC_CDECL emit_ast_preorder(shcfrt_expr *node)
{
    while (node != 0) {
        g_ast_emit_count++;
        if (g_ast_emit_count > SHCFRT_MAX_STATEMENT_NODES) {
            emit_diag_by_file_id(
                (int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                SHCFRT_MSG_EXPRESSION_TOO_COMPLEX, (const char *)0);
            fatal_exit(SHC_STAGE_STATUS_FATAL);
        }
        track_inline_func_ast(node);
        emit_il_node(node);
        emit_ast_preorder(node->first_child);
        node = node->next_sib;
    }
}

#if !defined(_MSC_VER)
// The value of a double or long double constant as a host double, for the
// native trace. A node holds the words most significant first, so a
// little-endian host swaps them. The original's trace prints no such value:
// for a double it passes the words' address where %f takes a double, and for
// a long double the converted words unswapped.
static double il_debug_double(const shcfrt_expr *node, int extended)
{
    const unsigned int one = 1;
    unsigned int words[3];
    unsigned int converted[2];
    unsigned int tmp;
    double value;

    memcpy(words, &node->data, extended ? LDOUBLE_BYTES : 8);
    if (extended) {
        convert_ldouble_to_double(words, converted);
    } else {
        converted[0] = words[0];
        converted[1] = words[1];
    }
    if (*(const unsigned char *)&one != 0) {
        tmp = converted[0];
        converted[0] = converted[1];
        converted[1] = tmp;
    }
    memcpy(&value, converted, sizeof(value));
    return value;
}
#endif

void SHC_CDECL emit_il_node(shcfrt_expr *node)
{
    short number;
    int size;
#if defined(_MSC_VER)
    double converted;
#endif
    const char *op_name SHCFRT_NATIVE_INIT(0);
    shcfrt_expr *child;
    shcfrt_expr *rhs;
    shcfrt_expr *stripped;
#if SHC_RELEASE >= 5101
    unsigned char base_type;
#endif
    int skip_addr_check;

    skip_addr_check = 0;
    if ((g_debug_flags & SHCFRT_DBG_ILA_DB1) != 0) {
        if (node->op == AST_CAST && TB_BASE(node->tbtype) == TB_VOID) {
            return;
        }
        SHCFRT_PUTCHAR('\n');
        stock_printf(TRACE_NODE_RULE);
        stock_printf(TRACE_IL_ADDRESS, (unsigned long)node);
        stock_printf(TRACE_IL_FATHER_PTR, (unsigned long)node->parent);
        stock_printf(TRACE_IL_CHILD_PTR, (unsigned long)node->first_child);
        stock_printf(TRACE_IL_BROTHER_PTR, (unsigned long)node->next_sib);
        stock_printf(TRACE_IL_NODE_NAME, (unsigned int)node->op);
        switch (node->op) {
        case AST_UNIT_BEGIN:
        case AST_UNIT_END:
        case AST_END_BLOCK:
        case AST_EMPTY_STMT:
        case AST_IF:
        case AST_FOR:
        case AST_WHILE:
        case AST_DO:
        case AST_BREAK:
        case AST_CONTINUE:
        case AST_EMPTY_EXPR:
        case AST_ARGUMENTS:
        case AST_END_ARGUMENTS:
            break;
        case AST_FUNCTION:
        case AST_BLOCK:
        case AST_GOTO:
        case AST_LABEL:
        case AST_SYMBOL:
            number = (short)node->data.value.integer;
            stock_printf(TRACE_IL_SYMBOL_TABLE_NO, (int)number);
            break;
            // The cases come in two orders here and in the writer's switch
            // below, with the same bodies. VC4.1 builds R10's emit_il_node
            // only from the order of these arms: from the other, 1299 of its
            // 3456 bytes differ. VC6 lays the bodies out as R04's original
            // does only from the other order, and R26's to R03's originals
            // build from either.
#if SHC_VC4 && SHC_RELEASE == 5010
        case AST_ASM:
            stock_printf(TRACE_IL_ASM_INDICATE_NO,
                         node->data.value.assembly.file_offset);
            stock_printf(TRACE_IL_ASM_SIZE,
                         node->data.value.assembly.block.size);
            break;
#endif
        case AST_SWITCH:
            number = (short)node->data.value.integer;
            stock_printf(TRACE_IL_SWITCH_TABLE_NO, (int)number);
            break;
#if SHC_VC4 && SHC_RELEASE == 5010
        case AST_RETURN:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            if (TB_IS_RECORD(node->tbtype)) {
                size = get_type_size(node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            }
            break;
#endif
        case AST_CASE:
        case AST_DEFAULT:
            number = (short)node->data.value.integer;
            stock_printf(TRACE_IL_INTERNAL_LABEL_NO, (int)number);
            break;
#if SHC_VC4 && SHC_RELEASE == 5010
        case AST_CAST:
        case AST_UNARY_PLUS:
        case AST_UNARY_MINUS:
        case AST_DEREF:
        case AST_ADDRESS:
        case AST_LOGICAL_NOT:
        case AST_BIT_NOT:
        case AST_ADD:
        case AST_SUB:
        case AST_MUL:
        case AST_DIV:
        case AST_MOD:
        case AST_SHL:
        case AST_SHR:
        case AST_BIT_AND:
        case AST_BIT_XOR:
        case AST_BIT_OR:
        case AST_ADD_ASSIGN:
        case AST_SUB_ASSIGN:
        case AST_MUL_ASSIGN:
        case AST_DIV_ASSIGN:
        case AST_MOD_ASSIGN:
        case AST_SHL_ASSIGN:
        case AST_SHR_ASSIGN:
        case AST_AND_ASSIGN:
        case AST_XOR_ASSIGN:
        case AST_OR_ASSIGN:
        case AST_ASSIGN:
        case AST_EQ:
        case AST_NE:
        case AST_LT:
        case AST_LE:
        case AST_GT:
        case AST_GE:
        case AST_LOGICAL_AND:
        case AST_LOGICAL_OR:
        case AST_COMMA:
        case AST_CONDITIONAL:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            if (TB_IS_RECORD(node->tbtype)) {
                size = get_type_size(node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            } else if (TB_IS_ARRAY(node->tbtype)) {
                SHCFRT_SET_ARRAY_BYTES(size, node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            }
            break;
        case AST_CALL:
            if (node->first_child != 0 &&
                (node->first_child->flags_01 & EXPR_INTERRUPT_FN) != 0) {
                emit_diag_by_file_id(
                    (int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                    SHCFRT_MSG_INTERRUPT_CALL, (const char *)0);
            }
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            stock_printf(TRACE_IL_TOTAL_ARGUMENT,
                         (signed char)node->data.value.call.count);
            stock_printf(
                TRACE_IL_FLAGS_ARGUMENT,
                (unsigned int)(signed char)node->data.value.call.flags);
            break;
        case AST_MEMBER:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            if (TB_IS_RECORD(node->tbtype) || TB_IS_ARRAY(node->tbtype)) {
                size = get_type_size(node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            }
            stock_printf(TRACE_IL_STRUCT_OFFSET,
                         node->data.value.member.offset.bytes);
            break;
#endif
        case AST_BIT_FIELD:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            stock_printf(TRACE_IL_STRUCT_OFFSET,
                         node->data.value.member.offset.bytes);
            stock_printf(TRACE_IL_BIT_OFFSET,
                         (signed char)node->data.value.member.bit_offset);
            stock_printf(TRACE_IL_BIT_SIZE,
                         (signed char)node->data.value.member.bit_size);
            break;
        case AST_PRE_INC:
        case AST_PRE_DEC:
        case AST_POST_INC:
        case AST_POST_DEC:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            stock_printf(TRACE_IL_INCREMENT_SIZE, node->data.value.integer);
            break;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
        case AST_MEMBER:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            if (TB_IS_RECORD(node->tbtype) || TB_IS_ARRAY(node->tbtype)) {
                size = get_type_size(node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            }
            stock_printf(TRACE_IL_STRUCT_OFFSET,
                         node->data.value.member.offset.bytes);
            break;
#endif
        case AST_CONSTANT: {
#if SHC_RELEASE < 5101
            unsigned char base_type;
#endif
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            base_type = (unsigned char)TB_BASE(node->tbtype);
#if !defined(_MSC_VER)
            if (base_type == TB_DOUBLE || base_type == TB_LDOUBLE) {
                stock_printf(TRACE_IL_FLOAT,
                             il_debug_double(node, base_type == TB_LDOUBLE));
#else
            if (base_type == TB_DOUBLE) {
                stock_printf(TRACE_IL_FLOAT, node->data.value.words);
            } else if (base_type == TB_LDOUBLE) {
                convert_ldouble_to_double((const unsigned int *)&node->data,
                                          (unsigned int *)&converted);
                stock_printf(TRACE_IL_FLOAT, converted);
#endif
            } else if (base_type == TB_FLOAT) {
                stock_printf(TRACE_IL_FLOAT, (double)node->data.value.single);
            } else if (TB_IS_INTEGER(node->tbtype)) {
                stock_printf(TRACE_IL_INTEGER, (long)node->data.value.integer);
            } else if (base_type == TB_POINTER) {
                number = (short)node->data.value.ref.high.base;
                stock_printf(TRACE_IL_SYMBOL_TABLE_NO, (int)number);
                stock_printf(TRACE_IL_PTR_OFFSET, node->data.value.ref.offset);
            }
            break;
        }
#if !(SHC_VC4 && SHC_RELEASE == 5010)
        case AST_CALL:
            if (node->first_child != 0 &&
                (node->first_child->flags_01 & EXPR_INTERRUPT_FN) != 0) {
                emit_diag_by_file_id(
                    (int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                    SHCFRT_MSG_INTERRUPT_CALL, (const char *)0);
            }
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            stock_printf(TRACE_IL_TOTAL_ARGUMENT,
                         (signed char)node->data.value.call.count);
            stock_printf(
                TRACE_IL_FLAGS_ARGUMENT,
                (unsigned int)(signed char)node->data.value.call.flags);
            break;
        case AST_RETURN:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            if (TB_IS_RECORD(node->tbtype)) {
                size = get_type_size(node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            }
            break;
        case AST_CAST:
        case AST_UNARY_PLUS:
        case AST_UNARY_MINUS:
        case AST_DEREF:
        case AST_ADDRESS:
        case AST_LOGICAL_NOT:
        case AST_BIT_NOT:
        case AST_ADD:
        case AST_SUB:
        case AST_MUL:
        case AST_DIV:
        case AST_MOD:
        case AST_SHL:
        case AST_SHR:
        case AST_BIT_AND:
        case AST_BIT_XOR:
        case AST_BIT_OR:
        case AST_ADD_ASSIGN:
        case AST_SUB_ASSIGN:
        case AST_MUL_ASSIGN:
        case AST_DIV_ASSIGN:
        case AST_MOD_ASSIGN:
        case AST_SHL_ASSIGN:
        case AST_SHR_ASSIGN:
        case AST_AND_ASSIGN:
        case AST_XOR_ASSIGN:
        case AST_OR_ASSIGN:
        case AST_ASSIGN:
        case AST_EQ:
        case AST_NE:
        case AST_LT:
        case AST_LE:
        case AST_GT:
        case AST_GE:
        case AST_LOGICAL_AND:
        case AST_LOGICAL_OR:
        case AST_COMMA:
        case AST_CONDITIONAL:
            stock_printf(TRACE_IL_TYPE_NAME, (unsigned char)node->tbtype);
            if (TB_IS_RECORD(node->tbtype)) {
                size = get_type_size(node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            } else if (TB_IS_ARRAY(node->tbtype)) {
                SHCFRT_SET_ARRAY_BYTES(size, node->typep);
                stock_printf(TRACE_IL_ATTRIBUTE_SIZE, size);
            }
            break;
        case AST_ASM:
            stock_printf(TRACE_IL_ASM_INDICATE_NO,
                         node->data.value.assembly.file_offset);
            stock_printf(TRACE_IL_ASM_SIZE,
                         node->data.value.assembly.block.size);
            break;
#endif
        default:
            emit_diag_by_file_id((int)g_cur_tok->file_no,
                                 (int)g_cur_tok->line_no,
                                 SHCFRT_MSG_UNKNOWN_IL_OP, (const char *)0);
            fatal_exit(SHC_STAGE_STATUS_INTERNAL);
            break;
        }
        stock_printf(TRACE_IL_FILE_NO, (int)node->data.file_no);
        stock_printf(TRACE_IL_LINE_NO, (int)node->data.line_no);
        stock_printf(TRACE_IL_LIST_NO, (int)node->list_no);
        stock_printf(TRACE_NODE_RULE);
        SHCFRT_PUTCHAR('\n');
        return;
    }

    if (node->op == AST_CAST && TB_BASE(node->tbtype) == TB_VOID) {
        return;
    }
    WRITE_IL(node->op);
    switch (node->op) {
    case AST_UNIT_BEGIN:
    case AST_UNIT_END:
    case AST_END_BLOCK:
    case AST_EMPTY_STMT:
    case AST_IF:
    case AST_FOR:
    case AST_WHILE:
    case AST_DO:
    case AST_BREAK:
    case AST_CONTINUE:
    case AST_EMPTY_EXPR:
    case AST_ARGUMENTS:
    case AST_END_ARGUMENTS:
        break;
    case AST_FUNCTION:
    case AST_BLOCK:
    case AST_GOTO:
    case AST_LABEL:
    case AST_SYMBOL:
        number = (short)node->data.value.integer;
        WRITE_IL(number);
        break;
#if SHC_VC4 && SHC_RELEASE == 5010
    case AST_ASM:
        WRITE_IL(node->data.value.assembly.file_offset);
        WRITE_IL(node->data.value.assembly.block.size);
        break;
#endif
    case AST_SWITCH:
        number = (short)node->data.value.integer;
        WRITE_IL(number);
        break;
#if SHC_VC4 && SHC_RELEASE == 5010
    case AST_RETURN:
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype) || TB_IS_ARRAY(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        }
        break;
#endif
    case AST_CASE:
    case AST_DEFAULT:
        number = (short)node->data.value.integer;
        WRITE_IL(number);
        break;
#if SHC_VC4 && SHC_RELEASE == 5010
    case AST_CALL:
        if (node->first_child != 0 &&
            (node->first_child->flags_01 & EXPR_INTERRUPT_FN) != 0) {
            emit_diag_by_file_id((int)g_cur_tok->file_no,
                                 (int)g_cur_tok->line_no,
                                 SHCFRT_MSG_INTERRUPT_CALL, (const char *)0);
        }
        {
            // R10's original keeps the type's kind in a local here. With
            // NORMALIZE_IL_FP_MODE, VC4.1 emits 3460 bytes instead of 3456.
            unsigned char kind = (unsigned char)TB_BASE(node->tbtype);
            NORMALIZE_IL_FP_KIND(node->tbtype, kind);
        }
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        }
        WRITE_IL(node->data.value.call.count);
        WRITE_IL(node->data.value.call.flags);
        break;
    case AST_MEMBER:
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype) || TB_IS_ARRAY(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        }
        WRITE_IL(node->data.value.member.offset.bytes);
        break;
#endif
    case AST_BIT_FIELD:
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        WRITE_IL(node->data.value.member.offset.bytes);
        WRITE_IL(node->data.value.member.bit_offset);
        WRITE_IL(node->data.value.member.bit_size);
        break;
    case AST_PRE_INC:
    case AST_PRE_DEC:
    case AST_POST_INC:
    case AST_POST_DEC:
        child = node->first_child;
        if (child->op == AST_CAST && (child->flags_01 & EXPR_MODIFIABLE) != 0) {
            switch (node->op) {
            case AST_PRE_INC:
            case AST_POST_INC:
                op_name = "++";
                break;
            case AST_PRE_DEC:
            case AST_POST_DEC:
                op_name = "--";
                break;
            }
            emit_diag_by_file_id((int)g_cur_tok->file_no,
                                 (int)g_cur_tok->line_no,
                                 SHCFRT_MSG_CAST_LVALUE, op_name);
            stripped = strip_cast_nodes(child, EXPR_MODIFIABLE);
            node->first_child = 0;
            stripped->next_sib = 0;
            link_ast_children(1, node, stripped, 0, 0);
        }
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        // A pointer's step is in bytes, and the op gives its direction. --p
        // for int (*p)[65] writes 260.
        WRITE_IL(node->data.value.integer);
        break;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    case AST_MEMBER:
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype) || TB_IS_ARRAY(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        }
        WRITE_IL(node->data.value.member.offset.bytes);
        break;
    case AST_CONSTANT: {
#if SHC_RELEASE < 5101
        unsigned char base_type;
#endif
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        base_type = (unsigned char)TB_BASE(node->tbtype);
        if (base_type == TB_DOUBLE) {
            WRITE_IL(node->data.value.words);
        } else if (base_type == TB_LDOUBLE) {
            buf_write(g_buf_ila, &node->data, LDOUBLE_BYTES);
        } else if (base_type == TB_FLOAT) {
            WRITE_IL(node->data.value.single);
        } else if (TB_IS_INTEGER(node->tbtype)) {
            WRITE_IL(node->data.value.integer);
        } else if (base_type == TB_POINTER) {
            number = (short)node->data.value.ref.high.base;
            WRITE_IL(number);
            WRITE_IL(node->data.value.ref.offset);
        }
        break;
    }
    case AST_CALL:
        if (node->first_child != 0 &&
            (node->first_child->flags_01 & EXPR_INTERRUPT_FN) != 0) {
            emit_diag_by_file_id((int)g_cur_tok->file_no,
                                 (int)g_cur_tok->line_no,
                                 SHCFRT_MSG_INTERRUPT_CALL, (const char *)0);
        }
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        }
        WRITE_IL(node->data.value.call.count);
        WRITE_IL(node->data.value.call.flags);
        break;
    case AST_RETURN:
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype) || TB_IS_ARRAY(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        }
        break;
#endif
    case AST_ADD_ASSIGN:
    case AST_SUB_ASSIGN:
    case AST_MUL_ASSIGN:
    case AST_DIV_ASSIGN:
    case AST_MOD_ASSIGN:
    case AST_SHL_ASSIGN:
    case AST_SHR_ASSIGN:
    case AST_AND_ASSIGN:
    case AST_XOR_ASSIGN:
    case AST_OR_ASSIGN:
    case AST_ASSIGN:
        child = node->first_child;
        if (child->op == AST_CAST && (child->flags_01 & EXPR_MODIFIABLE) != 0) {
            switch (node->op) {
            case AST_ADD_ASSIGN:
                op_name = "+=";
                break;
            case AST_SUB_ASSIGN:
                op_name = "-=";
                break;
            case AST_MUL_ASSIGN:
                op_name = "*=";
                break;
            case AST_DIV_ASSIGN:
                op_name = "/=";
                break;
            case AST_MOD_ASSIGN:
                op_name = "%=";
                break;
            case AST_SHL_ASSIGN:
                op_name = "<<=";
                break;
            case AST_SHR_ASSIGN:
                op_name = ">>=";
                break;
            case AST_AND_ASSIGN:
                op_name = "&=";
                break;
            case AST_XOR_ASSIGN:
                op_name = "^=";
                break;
            case AST_OR_ASSIGN:
                op_name = "|=";
                break;
            case AST_ASSIGN:
                op_name = "=";
                break;
            }
            emit_diag_by_file_id((int)g_cur_tok->file_no,
                                 (int)g_cur_tok->line_no,
                                 SHCFRT_MSG_CAST_LVALUE, op_name);
            rhs = child->next_sib;
            stripped = strip_cast_nodes(child, EXPR_MODIFIABLE);
            node->first_child = 0;
            stripped->next_sib = 0;
            link_ast_children(2, node, stripped, rhs, 0);
        }
        skip_addr_check = 1;
        // FALLTHROUGH
    case AST_ADDRESS:
        child = node->first_child;
        if (skip_addr_check == 0 && child->op == AST_CAST &&
            (child->flags_01 & EXPR_LVALUE) != 0) {
            emit_diag_by_file_id((int)g_cur_tok->file_no,
                                 (int)g_cur_tok->line_no,
                                 SHCFRT_MSG_CAST_LVALUE, "&");
            stripped = strip_cast_nodes(child, EXPR_LVALUE);
            node->first_child = 0;
            stripped->next_sib = 0;
            link_ast_children(1, node, stripped, 0, 0);
        }
        // FALLTHROUGH
    case AST_CAST:
    case AST_UNARY_PLUS:
    case AST_UNARY_MINUS:
    case AST_DEREF:
    case AST_LOGICAL_NOT:
    case AST_BIT_NOT:
    case AST_ADD:
    case AST_SUB:
    case AST_MUL:
    case AST_DIV:
    case AST_MOD:
    case AST_SHL:
    case AST_SHR:
    case AST_BIT_AND:
    case AST_BIT_XOR:
    case AST_BIT_OR:
    case AST_EQ:
    case AST_NE:
    case AST_LT:
    case AST_LE:
    case AST_GT:
    case AST_GE:
    case AST_LOGICAL_AND:
    case AST_LOGICAL_OR:
    case AST_COMMA:
    case AST_CONDITIONAL:
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        if (TB_IS_RECORD(node->tbtype)) {
            size = get_type_size(node->typep);
            WRITE_IL(size);
        } else if (TB_IS_ARRAY(node->tbtype)) {
            SHCFRT_SET_ARRAY_BYTES(size, node->typep);
            WRITE_IL(size);
        }
        break;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    case AST_ASM:
        WRITE_IL(node->data.value.assembly.file_offset);
        WRITE_IL(node->data.value.assembly.block.size);
        break;
#else
    case AST_CONSTANT: {
#if SHC_RELEASE < 5101
        unsigned char base_type;
#endif
        NORMALIZE_IL_FP_MODE(node->tbtype);
        WRITE_IL(node->tbtype);
        base_type = (unsigned char)TB_BASE(node->tbtype);
        if (base_type == TB_DOUBLE) {
            WRITE_IL(node->data.value.words);
        } else if (base_type == TB_LDOUBLE) {
            buf_write(g_buf_ila, &node->data, LDOUBLE_BYTES);
        } else if (base_type == TB_FLOAT) {
            WRITE_IL(node->data.value.single);
        } else if (TB_IS_INTEGER(node->tbtype)) {
            WRITE_IL(node->data.value.integer);
        } else if (base_type == TB_POINTER) {
            number = (short)node->data.value.ref.high.base;
            WRITE_IL(number);
            WRITE_IL(node->data.value.ref.offset);
        }
        break;
    }
#endif
    default:
        emit_diag_by_file_id((int)g_cur_tok->file_no, (int)g_cur_tok->line_no,
                             SHCFRT_MSG_UNKNOWN_IL_OP, (const char *)0);
        fatal_exit(SHC_STAGE_STATUS_INTERNAL);
        break;
    }
    WRITE_IL(node->data.file_no);
    WRITE_IL(node->data.line_no);
    WRITE_IL(node->list_no);
}
