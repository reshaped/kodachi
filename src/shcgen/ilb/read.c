// Read ILB, the IL tree SHCMDL writes for SHCGEN, a record at a time. Records
// come in prefix order, each node before its operands. A record starts with an
// opcode byte and, for most operators, a type byte. The fields that the opcode
// and the type select follow, and then the source position. Last come the
// bytes that only a later phase adds: outside the MDL phase a BLOCK's or an
// E_BLOCK's flags or an ID's lreg, and in the GEN phase an FR0 flag. Fields are
// little-endian and can start at odd offsets.
#include "shcgen_crt.h"
#include "shcgen_ilb.h"
#include "shcgen_request.h"
#include "shcgen_tree.h"

#include "shc_cmn_phase.h"

// The bytes of each record that read_ilb_node reads, and skip_ilb_function
// skips, after its opcode. A record whose type byte sets its size is read past
// that byte, so its size leaves the type byte out.
#define POSITION_BYTES 6 // filn, line and listno, two bytes each.
#define FLAG_BYTES 1     // A block's flags, or an FR0 flag.
#define SYMBOL_BYTES (2 + POSITION_BYTES)
#define BLOCK_BYTES (SYMBOL_BYTES + FLAG_BYTES)
#define ID_BYTES (SYMBOL_BYTES + 2)
#define AGGREGATE_BYTES (4 + POSITION_BYTES)
#define CALL_BYTES (1 + 1 + POSITION_BYTES)
#define AGGREGATE_CALL_BYTES (4 + CALL_BYTES)
#define QUALIFY_BYTES (4 + POSITION_BYTES)
#define AGGREGATE_QUALIFY_BYTES (4 + QUALIFY_BYTES)
#define BIT_QUALIFY_BYTES (1 + 4 + 1 + 1 + POSITION_BYTES)
#define WORD_CONST_BYTES (4 + POSITION_BYTES)
#define DOUBLE_CONST_BYTES (8 + POSITION_BYTES)
#define LONG_DOUBLE_CONST_BYTES (12 + POSITION_BYTES)
#define POINTER_CONST_BYTES (2 + 4 + POSITION_BYTES)
#define INCDEC_BYTES (1 + 4 + POSITION_BYTES)
#define ASM_BYTES (8 + POSITION_BYTES)

// Report a failed read and end the run.
#define READ_FAILURE()                                                         \
    do {                                                                       \
        report_message_by_code(0, 0, SHCGEN_MSG_READ_FAILED, 0);               \
        stock_exit(SHCGEN_EXIT_FATAL);                                         \
    } while (0)

// Read the record's next bytes into g_ilb_record_buffer, and say whether all
// of them came.
#define READ_FIELDS(in, bytes)                                                 \
    (read_file_bytes((in), g_ilb_record_buffer, (bytes)) == (bytes))

// Copy a field of one, two or four bytes, or the source position, from offset
// off of g_ilb_record_buffer, a byte at a time. The pool hands out zeroed
// nodes, so a one-byte copy into val or val3 leaves its upper bytes 0.
#define COPY_U8(field, off)                                                    \
    (((unsigned char *)&(field))[0] = g_ilb_record_buffer[off])
#define COPY_U16(field, off)                                                   \
    (((unsigned char *)&(field))[0] = g_ilb_record_buffer[(off)],              \
     ((unsigned char *)&(field))[1] = g_ilb_record_buffer[(off) + 1])
#define COPY_U32(field, off)                                                   \
    (((unsigned char *)&(field))[0] = g_ilb_record_buffer[(off)],              \
     ((unsigned char *)&(field))[1] = g_ilb_record_buffer[(off) + 1],          \
     ((unsigned char *)&(field))[2] = g_ilb_record_buffer[(off) + 2],          \
     ((unsigned char *)&(field))[3] = g_ilb_record_buffer[(off) + 3])
#define COPY_POSITION(node, off)                                               \
    (COPY_U16((node)->filn, (off)), COPY_U16((node)->line, (off) + 2),         \
     COPY_U16((node)->listno, (off) + 4))

shcgen_node *SHC_CDECL read_ilb_node(shcgen_file *in)
{
    signed char tag; // The opcode, and then the type byte.
    int got;
    shcgen_node *node;

    got = read_file_bytes(in, &tag, 1);
    if (got != 1) {
        if (got == 0) {
            return SHCGEN_ILB_EOF;
        }
        READ_FAILURE();
    }
    node = alloc_node(tag);
    if (node == 0) {
        return 0;
    }
    memset(g_ilb_record_buffer, 0, sizeof(g_ilb_record_buffer));
    switch (tag) {
    case SHCGEN_IL_FILE:
    case SHCGEN_IL_E_FILE:
    case SHCGEN_IL_E_BLOCK:
    case SHCGEN_IL_EMPTY:
    case SHCGEN_IL_IF:
    case SHCGEN_IL_FOR:
    case SHCGEN_IL_WHILE:
    case SHCGEN_IL_DO:
    case SHCGEN_IL_BREAK:
    case SHCGEN_IL_CONTINUE:
    case SHCGEN_IL_NULL:
    case SHCGEN_IL_ARG:
    case SHCGEN_IL_E_ARG:
        read_ilb_untyped_node(node, in);
        break;
    case SHCGEN_IL_RETURN:
    case SHCGEN_IL_CAST:
    case SHCGEN_IL_PLUS:
    case SHCGEN_IL_MINUS:
    case SHCGEN_IL_ASTER:
    case SHCGEN_IL_AMPER:
    case SHCGEN_IL_NOT:
    case SHCGEN_IL_CMPL:
    case SHCGEN_IL_ADD:
    case SHCGEN_IL_SUB:
    case SHCGEN_IL_MUL:
    case SHCGEN_IL_DIV:
    case SHCGEN_IL_MOD:
    case SHCGEN_IL_SL:
    case SHCGEN_IL_SR:
    case SHCGEN_IL_B_AND:
    case SHCGEN_IL_B_XOR:
    case SHCGEN_IL_B_OR:
    case SHCGEN_IL_A_ADD:
    case SHCGEN_IL_A_SUB:
    case SHCGEN_IL_A_MUL:
    case SHCGEN_IL_A_DIV:
    case SHCGEN_IL_A_MOD:
    case SHCGEN_IL_A_SL:
    case SHCGEN_IL_A_SR:
    case SHCGEN_IL_A_AND:
    case SHCGEN_IL_A_XOR:
    case SHCGEN_IL_A_OR:
    case SHCGEN_IL_ASSIGN:
    case SHCGEN_IL_EQ:
    case SHCGEN_IL_NE:
    case SHCGEN_IL_LT:
    case SHCGEN_IL_LE:
    case SHCGEN_IL_GT:
    case SHCGEN_IL_GE:
    case SHCGEN_IL_AND:
    case SHCGEN_IL_OR:
    case SHCGEN_IL_COMMA:
    case SHCGEN_IL_COND:
        if (read_file_bytes(in, &tag, 1) != 1) {
            READ_FAILURE();
        }
        node->type = (unsigned char)tag;
        {
            short kind = (short)((unsigned char)tag & SHCGEN_TY_KIND_MASK);
            if (kind == SHCGEN_TY_STRUCT || kind == SHCGEN_TY_ARRAY) {
                read_ilb_aggregate_node(node, in);
            } else {
                read_ilb_typed_node(node, in);
            }
        }
        break;
    case SHCGEN_IL_CALL:
        if (read_file_bytes(in, &tag, 1) != 1) {
            READ_FAILURE();
        }
        node->type = (unsigned char)tag;
        {
            short kind = (short)((unsigned char)tag & SHCGEN_TY_KIND_MASK);
            if (kind == SHCGEN_TY_STRUCT || kind == SHCGEN_TY_ARRAY) {
                read_ilb_aggregate_call_node(node, in);
            } else {
                read_ilb_call_node(node, in);
            }
        }
        break;
    case SHCGEN_IL_FUNC:
    case SHCGEN_IL_BLOCK:
    case SHCGEN_IL_SWITCH:
    case SHCGEN_IL_GOTO:
    case SHCGEN_IL_GLABEL:
    case SHCGEN_IL_CLABEL:
    case SHCGEN_IL_DLABEL:
    case SHCGEN_IL_ID:
        read_ilb_symbol_node(node, in);
        break;
    case SHCGEN_IL_QUALIFY:
        if (read_file_bytes(in, &tag, 1) != 1) {
            READ_FAILURE();
        }
        node->type = (unsigned char)tag;
        {
            short kind = (short)((unsigned char)tag & SHCGEN_TY_KIND_MASK);
            if (kind == SHCGEN_TY_STRUCT || kind == SHCGEN_TY_ARRAY) {
                read_ilb_aggregate_qualify_node(node, in);
            } else {
                read_ilb_qualify_node(node, in);
            }
        }
        break;
    case SHCGEN_IL_B_QUALIFY:
        read_ilb_bit_qualify_node(node, in);
        break;
    case SHCGEN_IL_CONST:
        if (read_file_bytes(in, &tag, 1) != 1) {
            READ_FAILURE();
        }
        node->type = (unsigned char)tag;
        switch (tag & SHCGEN_TY_KIND_MASK) {
        case SHCGEN_TY_INTEGER:
            read_ilb_word_const_node(node, in);
            break;
        case SHCGEN_TY_FLOATING:
            switch (tag & SHCGEN_TY_BASE_MASK) {
            case SHCGEN_TY_FLOAT:
                read_ilb_word_const_node(node, in);
                break;
            case SHCGEN_TY_DOUBLE:
                read_ilb_double_const_node(node, in);
                break;
            case SHCGEN_TY_LONG_DOUBLE:
                read_ilb_long_double_const_node(node, in);
                break;
            default:
                break;
            }
            break;
        case SHCGEN_TY_POINTER:
            read_ilb_pointer_const_node(node, in);
            break;
        default:
            break;
        }
        break;
    case SHCGEN_IL_PRI:
    case SHCGEN_IL_PRD:
    case SHCGEN_IL_POI:
    case SHCGEN_IL_POD:
        read_ilb_incdec_node(node, in);
        break;
    case SHCGEN_IL_ASM:
        read_ilb_asm_node(node, in);
        break;
    default:
        report_message_by_code(0, 0, SHCGEN_MSG_BAD_ILB_OPCODE, 0);
        stock_exit(SHCGEN_EXIT_INTERNAL);
        break;
    }
    // The null test changes no value, but VC4.1 emits the original's return
    // only with it.
    node = attach_ilb_node(node);
    return node != 0 ? node : 0;
}

// READ_FAILURE never returns, but the originals return after it here and in
// read_ilb_typed_node. Without this return, VC4.1's function has 253 bytes, not
// 250, in R26. Without the other return, read_ilb_typed_node has 216 bytes, not
// 219.
void SHC_CDECL read_ilb_untyped_node(shcgen_node *node, shcgen_file *in)
{
    if (g_installed_cmn_info->phase_mode != SHC_CMN_MDL &&
        node->op == SHCGEN_IL_E_BLOCK) {
        if (READ_FIELDS(in, POSITION_BYTES + FLAG_BYTES)) {
            COPY_POSITION(node, 0);
            COPY_U8(node->val, POSITION_BYTES);
            return;
        }
        READ_FAILURE();
        return;
    }
    if (!READ_FIELDS(in, POSITION_BYTES)) {
        READ_FAILURE();
    }
    COPY_POSITION(node, 0);
}

// Copy the fields that every symbol's record starts with.
#define COPY_SYMBOL_FIELDS(node)                                               \
    (COPY_U16((node)->symx, 0), COPY_POSITION(node, 2))

void SHC_CDECL read_ilb_symbol_node(shcgen_node *node, shcgen_file *in)
{
    unsigned char op;

    // If this whole condition is false, op already holds node->op. VC6 builds
    // R04 and later only with node->op read again in the next test. Using op
    // there changes 484 of the function's 520 bytes.
    if (g_installed_cmn_info->phase_mode == SHC_CMN_MDL ||
        ((op = node->op) != SHCGEN_IL_ID && op != SHCGEN_IL_BLOCK)) {
        if (READ_FIELDS(in, SYMBOL_BYTES)) {
            COPY_SYMBOL_FIELDS(node);
        } else {
            READ_FAILURE();
        }
    } else if (node->op == SHCGEN_IL_BLOCK) {
        if (READ_FIELDS(in, BLOCK_BYTES)) {
            COPY_SYMBOL_FIELDS(node);
            COPY_U8(node->val, SYMBOL_BYTES);
        } else {
            READ_FAILURE();
        }
    } else {
        if (READ_FIELDS(in, ID_BYTES)) {
            COPY_SYMBOL_FIELDS(node);
            COPY_U16(node->lreg, SYMBOL_BYTES);
            if (g_installed_cmn_info->phase_mode == SHC_CMN_GEN) {
                if (READ_FIELDS(in, FLAG_BYTES)) {
                    COPY_U8(node->val3, 0);
                } else {
                    READ_FAILURE();
                }
            }
        } else {
            READ_FAILURE();
        }
    }
}

void SHC_CDECL read_ilb_typed_node(shcgen_node *node, shcgen_file *in)
{
    unsigned char op;

    if (!READ_FIELDS(in, POSITION_BYTES)) {
        READ_FAILURE();
        return;
    }
    COPY_POSITION(node, 0);
    if (g_installed_cmn_info->phase_mode == SHC_CMN_GEN) {
        op = node->op;
        if (SHCGEN_ILB_HAS_FR0_FLAG(op)) {
            if (READ_FIELDS(in, FLAG_BYTES)) {
                COPY_U8(node->val3, 0);
                return;
            }
            READ_FAILURE();
        }
    }
}

void SHC_CDECL read_ilb_aggregate_node(shcgen_node *node, shcgen_file *in)
{
    unsigned char op;

    if (READ_FIELDS(in, AGGREGATE_BYTES)) {
        COPY_U32(node->val, 0);
        COPY_POSITION(node, 4);
    } else {
        READ_FAILURE();
    }
    if (g_installed_cmn_info->phase_mode == SHC_CMN_GEN) {
        op = node->op;
        if (SHCGEN_ILB_HAS_FR0_FLAG(op)) {
            if (READ_FIELDS(in, FLAG_BYTES)) {
                COPY_U8(node->val3, 0);
                return;
            }
            READ_FAILURE();
        }
    }
}

void SHC_CDECL read_ilb_call_node(shcgen_node *node, shcgen_file *in)
{
    if (READ_FIELDS(in, CALL_BYTES)) {
        node->call_param_count = (short)(signed char)g_ilb_record_buffer[0];
        COPY_U8(node->val3, 1);
        COPY_POSITION(node, 2);
        return;
    }
    READ_FAILURE();
}

void SHC_CDECL read_ilb_aggregate_call_node(shcgen_node *node, shcgen_file *in)
{
    if (READ_FIELDS(in, AGGREGATE_CALL_BYTES)) {
        COPY_U32(node->val, 0);
        node->call_param_count = (short)(signed char)g_ilb_record_buffer[4];
        COPY_U8(node->val3, 5);
        COPY_POSITION(node, 6);
        return;
    }
    READ_FAILURE();
}

void SHC_CDECL read_ilb_qualify_node(shcgen_node *node, shcgen_file *in)
{
    if (!READ_FIELDS(in, QUALIFY_BYTES)) {
        READ_FAILURE();
    }
    COPY_U32(node->val2, 0);
    COPY_POSITION(node, 4);
}

void SHC_CDECL read_ilb_aggregate_qualify_node(shcgen_node *node,
                                               shcgen_file *in)
{
    if (READ_FIELDS(in, AGGREGATE_QUALIFY_BYTES)) {
        COPY_U32(node->val, 0);
        COPY_U32(node->val2, 4);
        COPY_POSITION(node, 8);
        return;
    }
    READ_FAILURE();
}

void SHC_CDECL read_ilb_bit_qualify_node(shcgen_node *node, shcgen_file *in)
{
    if (READ_FIELDS(in, BIT_QUALIFY_BYTES)) {
        node->type = g_ilb_record_buffer[0];
        COPY_U32(node->val2, 1);
        node->bit_offset = g_ilb_record_buffer[5];
        node->bit_width = g_ilb_record_buffer[6];
        COPY_POSITION(node, 7);
        return;
    }
    READ_FAILURE();
}

void SHC_CDECL read_ilb_word_const_node(shcgen_node *node, shcgen_file *in)
{
    if (!READ_FIELDS(in, WORD_CONST_BYTES)) {
        READ_FAILURE();
    }
    COPY_U32(node->val, 0);
    COPY_POSITION(node, 4);
}

void SHC_CDECL read_ilb_double_const_node(shcgen_node *node, shcgen_file *in)
{
    if (!READ_FIELDS(in, DOUBLE_CONST_BYTES)) {
        READ_FAILURE();
    }
    COPY_U32(node->val, 0);
    COPY_U32(node->val2, 4);
    COPY_POSITION(node, 8);
}

void SHC_CDECL read_ilb_long_double_const_node(shcgen_node *node,
                                               shcgen_file *in)
{
    if (!READ_FIELDS(in, LONG_DOUBLE_CONST_BYTES)) {
        READ_FAILURE();
    }
    COPY_U32(node->val, 0);
    COPY_U32(node->val2, 4);
    COPY_U32(node->val3, 8);
    COPY_POSITION(node, 12);
}

void SHC_CDECL read_ilb_pointer_const_node(shcgen_node *node, shcgen_file *in)
{
    if (!READ_FIELDS(in, POINTER_CONST_BYTES)) {
        READ_FAILURE();
    }
    COPY_U16(node->lreg, 0);
    COPY_U32(node->val, 2);
    COPY_POSITION(node, 6);
}

void SHC_CDECL read_ilb_incdec_node(shcgen_node *node, shcgen_file *in)
{
    if (!READ_FIELDS(in, INCDEC_BYTES)) {
        READ_FAILURE();
    }
    node->type = g_ilb_record_buffer[0];
    COPY_U32(node->val, 1);
    COPY_POSITION(node, 5);
}

void SHC_CDECL read_ilb_asm_node(shcgen_node *node, shcgen_file *in)
{
    if (!READ_FIELDS(in, ASM_BYTES)) {
        READ_FAILURE();
    }
    COPY_U32(node->val, 0);
    COPY_U32(node->val2, 4);
    COPY_POSITION(node, 8);
}

shcgen_node *SHC_CDECL read_ilb_tree(shcgen_node *node, shcgen_file *in)
{
    shcgen_node *cur;
    shcgen_node *root;
    int depth;
    shcgen_node *last_read;

    root = node != 0 ? node : read_ilb_node(in);
    // depth counts from the tree's root, as g_ilb_depth does, even where root
    // is a subtree's.
    depth = 0;
    cur = root;
    while (cur->parent != 0) {
        cur = cur->parent;
        depth++;
    }
    // ILB is in prefix order, so below a full node only the last operand can
    // still be incomplete. The walk reads records while cur can take more
    // operands, and then descends to cur's last operand.
    last_read = root;
    cur = root;
    while (depth <= g_ilb_depth && cur != 0) {
        if (last_read == 0) {
            break;
        }
        if (last_read == SHCGEN_ILB_EOF) {
            break;
        }
        if (ilb_node_operands_full(cur, depth) == 0) {
            last_read = read_ilb_node(in);
        } else {
            cur = last_operand(cur);
            depth++;
        }
    }
    if (last_read == 0) {
        return 0;
    }
    return (last_read == SHCGEN_ILB_EOF) ? SHCGEN_ILB_EOF : root;
}

// Read the record's next bytes into record, or end the run. skip_ilb_function
// reads each record in the pieces that read_ilb_node reads it in, the type
// byte alone first where it sets the size of the rest.
#define SKIP_BYTES(bytes)                                                      \
    do {                                                                       \
        if (read_file_bytes(in, record, (bytes)) != (bytes)) {                 \
            READ_FAILURE();                                                    \
        }                                                                      \
    } while (0)

shcgen_file *SHC_CDECL skip_ilb_function(shcgen_file *in)
{
    unsigned char type_byte;
    signed char op_byte;
    unsigned char record[SHCGEN_ILB_BUFFER_BYTES];
    int got;
    signed char done;

    done = 0;
    while (!done) {
        got = read_file_bytes(in, &op_byte, 1);
        if (got != 1) {
            if (got == 0) {
                report_message_by_code(0, 0, SHCGEN_MSG_ILB_ENDS_IN_FUNCTION,
                                       0);
                stock_exit(SHCGEN_EXIT_INTERNAL);
            }
            READ_FAILURE();
        }
        memset(record, 0, sizeof(record));
        switch (op_byte) {
        case SHCGEN_IL_FILE:
        case SHCGEN_IL_E_BLOCK:
        case SHCGEN_IL_EMPTY:
        case SHCGEN_IL_IF:
        case SHCGEN_IL_FOR:
        case SHCGEN_IL_WHILE:
        case SHCGEN_IL_DO:
        case SHCGEN_IL_BREAK:
        case SHCGEN_IL_CONTINUE:
        case SHCGEN_IL_NULL:
        case SHCGEN_IL_ARG:
        case SHCGEN_IL_E_ARG:
            if (g_installed_cmn_info->phase_mode == SHC_CMN_MDL ||
                op_byte != SHCGEN_IL_E_BLOCK) {
                SKIP_BYTES(POSITION_BYTES);
            } else {
                SKIP_BYTES(POSITION_BYTES + FLAG_BYTES);
            }
            break;
        case SHCGEN_IL_E_FILE:
        case SHCGEN_IL_FUNC:
        case SHCGEN_IL_ASM:
            done = 1;
            break;
        case SHCGEN_IL_RETURN:
        case SHCGEN_IL_CAST:
        case SHCGEN_IL_PLUS:
        case SHCGEN_IL_MINUS:
        case SHCGEN_IL_ASTER:
        case SHCGEN_IL_AMPER:
        case SHCGEN_IL_NOT:
        case SHCGEN_IL_CMPL:
        case SHCGEN_IL_ADD:
        case SHCGEN_IL_SUB:
        case SHCGEN_IL_MUL:
        case SHCGEN_IL_DIV:
        case SHCGEN_IL_MOD:
        case SHCGEN_IL_SL:
        case SHCGEN_IL_SR:
        case SHCGEN_IL_B_AND:
        case SHCGEN_IL_B_XOR:
        case SHCGEN_IL_B_OR:
        case SHCGEN_IL_A_ADD:
        case SHCGEN_IL_A_SUB:
        case SHCGEN_IL_A_MUL:
        case SHCGEN_IL_A_DIV:
        case SHCGEN_IL_A_MOD:
        case SHCGEN_IL_A_SL:
        case SHCGEN_IL_A_SR:
        case SHCGEN_IL_A_AND:
        case SHCGEN_IL_A_XOR:
        case SHCGEN_IL_A_OR:
        case SHCGEN_IL_ASSIGN:
        case SHCGEN_IL_EQ:
        case SHCGEN_IL_NE:
        case SHCGEN_IL_LT:
        case SHCGEN_IL_LE:
        case SHCGEN_IL_GT:
        case SHCGEN_IL_GE:
        case SHCGEN_IL_AND:
        case SHCGEN_IL_OR:
        case SHCGEN_IL_COMMA:
        case SHCGEN_IL_COND:
            SKIP_BYTES(1);
            {
                short kind = (short)(record[0] & SHCGEN_TY_KIND_MASK);
                if (kind == SHCGEN_TY_STRUCT || kind == SHCGEN_TY_ARRAY) {
                    SKIP_BYTES(AGGREGATE_BYTES);
                    if (g_installed_cmn_info->phase_mode == SHC_CMN_GEN &&
                        SHCGEN_ILB_HAS_FR0_FLAG(op_byte)) {
                        SKIP_BYTES(FLAG_BYTES);
                    }
                } else {
                    // VC4.1 builds the originals only with this read spelled
                    // out and the flag's read in the else arm. With SKIP_BYTES
                    // here and the flag's read under its own if, the function
                    // has 1708 bytes, not 1676.
                    if (read_file_bytes(in, record, POSITION_BYTES) !=
                        POSITION_BYTES) {
                        READ_FAILURE();
                    } else if (g_installed_cmn_info->phase_mode ==
                                   SHC_CMN_GEN &&
                               SHCGEN_ILB_HAS_FR0_FLAG(op_byte)) {
                        SKIP_BYTES(FLAG_BYTES);
                    }
                }
            }
            break;
        case SHCGEN_IL_CALL:
            SKIP_BYTES(1);
            {
                short kind = (short)(record[0] & SHCGEN_TY_KIND_MASK);
                if (kind == SHCGEN_TY_STRUCT || kind == SHCGEN_TY_ARRAY) {
                    SKIP_BYTES(AGGREGATE_CALL_BYTES);
                } else {
                    SKIP_BYTES(CALL_BYTES);
                }
            }
            break;
        case SHCGEN_IL_BLOCK:
        case SHCGEN_IL_SWITCH:
        case SHCGEN_IL_GOTO:
        case SHCGEN_IL_GLABEL:
        case SHCGEN_IL_CLABEL:
        case SHCGEN_IL_DLABEL:
        case SHCGEN_IL_ID:
            if (g_installed_cmn_info->phase_mode == SHC_CMN_MDL ||
                (op_byte != SHCGEN_IL_ID && op_byte != SHCGEN_IL_BLOCK)) {
                SKIP_BYTES(SYMBOL_BYTES);
            } else if (op_byte == SHCGEN_IL_BLOCK) {
                SKIP_BYTES(BLOCK_BYTES);
            } else {
                if (read_file_bytes(in, record, ID_BYTES) == ID_BYTES) {
                    if (g_installed_cmn_info->phase_mode == SHC_CMN_GEN) {
                        SKIP_BYTES(FLAG_BYTES);
                    }
                } else {
                    READ_FAILURE();
                }
            }
            break;
        case SHCGEN_IL_QUALIFY:
            SKIP_BYTES(1);
            {
                short kind = (short)(record[0] & SHCGEN_TY_KIND_MASK);
                if (kind == SHCGEN_TY_STRUCT || kind == SHCGEN_TY_ARRAY) {
                    SKIP_BYTES(AGGREGATE_QUALIFY_BYTES);
                } else {
                    SKIP_BYTES(QUALIFY_BYTES);
                }
            }
            break;
        case SHCGEN_IL_B_QUALIFY:
            SKIP_BYTES(BIT_QUALIFY_BYTES);
            break;
        case SHCGEN_IL_CONST:
            SKIP_BYTES(1);
            type_byte = record[0];
            switch (type_byte & SHCGEN_TY_KIND_MASK) {
            case SHCGEN_TY_INTEGER:
                SKIP_BYTES(WORD_CONST_BYTES);
                break;
            case SHCGEN_TY_FLOATING:
                switch (type_byte & SHCGEN_TY_BASE_MASK) {
                case SHCGEN_TY_FLOAT:
                    SKIP_BYTES(WORD_CONST_BYTES);
                    break;
                case SHCGEN_TY_DOUBLE:
                    SKIP_BYTES(DOUBLE_CONST_BYTES);
                    break;
                case SHCGEN_TY_LONG_DOUBLE:
                    SKIP_BYTES(LONG_DOUBLE_CONST_BYTES);
                    break;
                }
                break;
            case SHCGEN_TY_POINTER:
                SKIP_BYTES(POINTER_CONST_BYTES);
                break;
            }
            break;
        case SHCGEN_IL_PRI:
        case SHCGEN_IL_PRD:
        case SHCGEN_IL_POI:
        case SHCGEN_IL_POD:
            SKIP_BYTES(INCDEC_BYTES);
            break;
        default:
            report_message_by_code(0, 0, SHCGEN_MSG_BAD_ILB_OPCODE, 0);
            stock_exit(SHCGEN_EXIT_INTERNAL);
            break;
        }
    }
    if (stock_fseek(in, -1, SEEK_CUR) != 0) {
        report_message_by_code(0, 0, SHCGEN_MSG_ILB_SEEK_FAILED, 0);
        stock_exit(SHCGEN_EXIT_INTERNAL);
    }
    return in;
}
