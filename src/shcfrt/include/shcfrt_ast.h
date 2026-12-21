// Unified AST and statement node layout, .ila opcode constants, folded
// constant values, initializer stack frames, string literal pool records,
// switch case binary search trees, and the fixed 2048-node AST pool.
#ifndef SHCFRT_AST_H
#define SHCFRT_AST_H

#include "shcfrt_sym.h"

// AST pool capacity, cursor stack depth and string literal hash buckets.
#define SHCFRT_AST_POOL_NODES 0x800
#define SHCFRT_AST_CURSOR_SLOTS 0x800
#define SHCFRT_STRING_BUCKETS 211

// Translation-unit, statement, and expression opcodes stored in shcfrt_expr.op
// and serialized directly as the leading opcode byte of each .ila record.
#define AST_UNIT_BEGIN 0x00
#define AST_UNIT_END 0x01
#define AST_FUNCTION 0x04
#define AST_ASM 0x05
#define AST_BLOCK 0x08
#define AST_END_BLOCK 0x09
#define AST_EMPTY_STMT 0x0f
#define AST_SWITCH 0x10
#define AST_IF 0x12
#define AST_FOR 0x14
#define AST_WHILE 0x16
#define AST_DO 0x17
#define AST_RETURN 0x18
#define AST_BREAK 0x19
#define AST_CONTINUE 0x1a
#define AST_GOTO 0x1b
#define AST_LABEL 0x1c
#define AST_CASE 0x1d
#define AST_DEFAULT 0x1e
#define AST_CAST 0x20
#define AST_UNARY_PLUS 0x24
#define AST_UNARY_MINUS 0x25
#define AST_DEREF 0x28
#define AST_ADDRESS 0x29
#define AST_LOGICAL_NOT 0x2c
#define AST_BIT_NOT 0x2d
#define AST_CALL 0x30
#define AST_MEMBER 0x34
#define AST_BIT_FIELD 0x35
#define AST_PRE_INC 0x38
#define AST_PRE_DEC 0x39
#define AST_POST_INC 0x3c
#define AST_POST_DEC 0x3d
#define AST_ADD 0x40
#define AST_SUB 0x41
#define AST_MUL 0x44
#define AST_DIV 0x46
#define AST_MOD 0x47
#define AST_SHL 0x48
#define AST_SHR 0x49
#define AST_BIT_AND 0x4c
#define AST_BIT_XOR 0x4d
#define AST_BIT_OR 0x4e
#define AST_ADD_ASSIGN 0x50
#define AST_SUB_ASSIGN 0x51
#define AST_MUL_ASSIGN 0x54
#define AST_DIV_ASSIGN 0x56
#define AST_MOD_ASSIGN 0x57
#define AST_SHL_ASSIGN 0x58
#define AST_SHR_ASSIGN 0x59
#define AST_AND_ASSIGN 0x5c
#define AST_XOR_ASSIGN 0x5d
#define AST_OR_ASSIGN 0x5e
#define AST_ASSIGN 0x5f
#define AST_EQ 0x60
#define AST_NE 0x61
#define AST_LT 0x64
#define AST_LE 0x65
#define AST_GT 0x66
#define AST_GE 0x67
#define AST_LOGICAL_AND 0x68
#define AST_LOGICAL_OR 0x69
#define AST_COMMA 0x6c
#define AST_EMPTY_EXPR 0x6f
#define AST_SYMBOL 0x70
#define AST_CONSTANT 0x71
#define AST_ARGUMENTS 0x78
#define AST_END_ARGUMENTS 0x79
#define AST_CONDITIONAL 0x7f

// Lvalue, designator, pending implicit-call, and interrupt-function bits in
// shcfrt_expr.flags_01. Before R13, EXPR_PENDING_CALL on a parenthesized
// undeclared identifier inside if ((f)) or while ((f)) is bypassed by ')',
// silently importing extern int f().
#define EXPR_MODIFIABLE 0x01
#define EXPR_LVALUE 0x02
#define EXPR_FUNCTION 0x04
#define EXPR_ADDRESSABLE 0x06
#define EXPR_STRING 0x10
#define EXPR_PENDING_CALL 0x20
#define EXPR_INTERRUPT_FN 0x40

// Initializer frame flags in shcfrt_init_frame.flags.
#define SHCFRT_INIT_ARRAY_STRING 0x40
#define SHCFRT_INIT_BRACED_SCALAR 0x80

// Half-pointer width used by ast_pool_free_node when zeroing node->typep in
// two half-pointer stores.
#if defined(_M_IX86) || defined(__i386__)
typedef unsigned short shcfrt_ast_halfslot;
#else
typedef unsigned int shcfrt_ast_halfslot;
#endif

// Second pointer-aligned slot inside shcfrt_expr_data.value. Holds 32-bit
// integer fields or a host pointer while keeping 64-bit pointer alignment.
typedef union shcfrt_expr_slot {
    int base;
    char *text;
    int size;
    int bytes;
} shcfrt_expr_slot;

// Symbol-plus-offset or label-plus-base reference stored in data.value.ref.
typedef struct shcfrt_expr_reference {
    int offset;
    shcfrt_expr_slot high;
} shcfrt_expr_reference;

// Payload and source location of an AST node. Numeric constants store words
// most-significant-word first in value.words (on 32-bit x86 a 12-byte long
// double extends into extra). String literal length sits at +0x22 (short)
// through R32, +0x20 (int) in R01, and +0x24 (int) from R03 on, keeping the
// full node 0x28 bytes through R01 and expanding it to 0x2c bytes from R03
// on.
typedef struct shcfrt_expr_data {
    union {
        int integer;
        float single;
        unsigned int words[2];
        shcfrt_expr_reference ref;
        struct {
            int file_offset;
            shcfrt_expr_slot block;
        } assembly;
        struct {
            int number;
            shcfrt_sym *symbol;
        } variable;
        struct {
            shcfrt_proto_arg *prototype;
            shcfrt_type *function_type;
        } arguments;
        struct {
            unsigned char count;
            unsigned char flags;
        } call;
        struct {
            unsigned short pad;
            unsigned char bit_offset;
            unsigned char bit_size;
            shcfrt_expr_slot offset;
        } member;
    } value;
    union {
        unsigned char symbol_flag;
        struct {
            unsigned char unreachable;
            signed char variable_mode;
            unsigned char has_return;
        } flags;
        struct {
#if SHC_RELEASE == 5101
            int length;
#elif SHC_RELEASE >= 5103
            int pad_20;
            int length;
#else
            short pad_20;
            short length;
#endif
        } string;
    } extra;
    short file_no;
    unsigned short line_no;
} shcfrt_expr_data;

// Canonical AST node shared by statements and expressions (allocated from the
// fixed 2048-node free list headed by g_ast_pool_head).
typedef struct shcfrt_expr shcfrt_expr;
struct shcfrt_expr {
    signed char op;
    unsigned char flags_01;
    unsigned short flags_02;
    unsigned char byte_04;
    signed char tbtype;
    short list_no;
    shcfrt_type *typep;
    shcfrt_expr *parent;
    shcfrt_expr *first_child;
    shcfrt_expr *next_sib;
    shcfrt_expr_data data;
};

// Folded constant value produced by sm_cnst for static initializers: an
// integer, a symbol number plus byte offset, or up to three IEEE words
// stored most-significant-word first.
typedef struct shcfrt_const_value {
    unsigned char tbtype;
    unsigned char pad_01[3];
    union {
        int integer;
        struct {
            short symbol;
            short pad_06;
            int offset;
        } address;
        unsigned int words[3];
    } value;
} shcfrt_const_value;

// Active aggregate or scalar initializer stack frame in g_inbt_top (0x1c bytes
// on x86), tracking unbraced and braced subaggregates and trailing union
// padding.
typedef struct shcfrt_init_frame shcfrt_init_frame;
struct shcfrt_init_frame {
    int remaining_bytes;
    shcfrt_type *typep;
    int elements;
    short dimensions;
    unsigned char braced;
    unsigned char flags;
    shcfrt_init_frame *child;
    shcfrt_init_frame *parent;
    int union_padding;
};

// Pooled string literal bucket node in g_str_hash_tbl[211] (0x10 bytes on
// x86). str owns len bytes (embedded NULs included).
typedef struct shcfrt_string_node shcfrt_string_node;
struct shcfrt_string_node {
    short sym_no;
    short label_no;
    short sec_no;
    short len;
    char *str;
    shcfrt_string_node *next;
};

// Binary search tree node for one case value in a switch statement (0x10 bytes
// on x86), ordered by signed 32-bit value.
typedef struct shcfrt_switch_case shcfrt_switch_case;
struct shcfrt_switch_case {
    int value;
    short label_no;
    unsigned char pad_06[2];
    shcfrt_switch_case *left;
    shcfrt_switch_case *right;
};

// Switch statement case-table descriptor on g_switch_stack[16] (0x0c bytes on
// x86). default_label is tracked outside root and excluded from case_count.
typedef struct shcfrt_switch_table {
    short table_no;
    short has_default;
    short default_label;
    short case_count;
    shcfrt_switch_case *root;
} shcfrt_switch_table;

// Callback invoked by ast_pool_alloc_node when only the permanent tail
// sentinel remains on the AST free list.
typedef void(SHC_CDECL *shcfrt_ast_oom_fn)(void);

// AST pool and tree-cursor globals defined in shcfrt_data.c.
extern int g_ast_node_size;
#if SHC_RELEASE == 5010
extern shcfrt_expr *g_ast_pool_head;
extern shcfrt_expr *g_ast_free_tail;
#else
extern shcfrt_expr *g_ast_free_tail;
extern shcfrt_expr *g_ast_pool_head;
#endif
extern shcfrt_expr *g_ast_cursor;
extern shcfrt_ast_oom_fn g_ast_oom_cb;
extern int g_ast_depth;
extern shcfrt_expr *g_ast_tmp_parent;
extern shcfrt_expr **g_ast_cursor_stack;

// Allocate count zeroed AST nodes of node_size bytes onto the free list (whose
// final node acts as a permanent sentinel) plus the 2048-slot cursor stack,
// and return 0. Returns -1 if node_size is smaller than a node's cleared
// prefix, count <= 0, or any stock_calloc fails (leaving earlier allocations
// live).
short SHC_CDECL ast_pool_init(short node_size, short count);

// Free every node currently on the AST free list except its tail sentinel and
// return 0, or -1 if the pool was never initialized. The sentinel, cursor
// stack, and any nodes still attached to trees remain allocated.
short SHC_CDECL ast_pool_term(void);

// Register fn as the out-of-nodes callback for ast_pool_alloc_node and return
// 0. A null fn leaves g_ast_oom_cb unchanged and returns -1.
short SHC_CDECL ast_set_oom_handler(shcfrt_ast_oom_fn fn);

// Pop and return one node from g_ast_pool_head with node->op set to the low
// byte of op. When g_ast_pool_head has reached the permanent sentinel
// g_ast_free_tail, calls g_ast_oom_cb (which reports 3027 and exits) and
// returns null if the callback returns.
shcfrt_expr *SHC_CDECL ast_pool_alloc_node(int op);

// Clear node's g_ast_node_size bytes and append it to g_ast_free_tail.
void SHC_CDECL ast_pool_free_node(shcfrt_expr *node);

// Recursively return node and all of its descendants to the AST free list.
// Freeing a root AST_UNIT_BEGIN clears g_ast_cursor; freeing g_ast_cursor
// moves g_ast_cursor to g_ast_tmp_parent.
void SHC_CDECL ast_free_subtree_rec(shcfrt_expr *node);

// Unlink node from its parent's child list, return node's entire subtree to
// the pool, and update g_ast_cursor and g_ast_depth if the cursor sat on node.
// A null node is ignored.
void SHC_CDECL ast_delete_subtree(shcfrt_expr *node);

// Adjust g_ast_cursor_stack and g_ast_depth when ast_unlink_splice_node removes
// a node whose rightmost leaf is g_ast_cursor. Does nothing if node is null or
// has a next sibling.
void SHC_CDECL ast_cursor_fixup_on_remove(shcfrt_expr *node);

// Splice node's children into node's position in its parent, free node, and
// return 0. Returns -1 if node is null or if node has both a next sibling and
// more than one child; even on that failure g_ast_cursor moves from node to
// node->parent, and a root node failing that check still clears its children's
// parent pointers.
short SHC_CDECL ast_unlink_splice_node(shcfrt_expr *node);

// Return node's 1-based position among node->parent->first_child, or -1 if
// node is null, has no parent, or is absent from its parent's child list.
int SHC_CDECL ast_child_index(shcfrt_expr *node);

// Return the number of direct children attached to parent.
int SHC_CDECL ast_count_children(shcfrt_expr *parent);

// Return parent's rightmost direct child, or null when parent has none.
shcfrt_expr *SHC_CDECL ast_last_child(shcfrt_expr *parent);

// Return the sibling immediately preceding node in node->parent's child list,
// or null if node is null, a root, the first child, or not found. Assumes
// node->parent->first_child is non-null whenever node->parent is non-null.
shcfrt_expr *SHC_CDECL ast_prev_sibling(shcfrt_expr *node);

// Prepend node as parent's first child and return 0. Returns -1 without
// mutating the tree if parent is null, node is null, or node->next_sib is
// non-null.
short SHC_CDECL ast_prepend_child(shcfrt_expr *parent,
                                  shcfrt_expr *node);

// Prepend child as parent's first child and return 0, or -1 if child already
// has a next sibling. Does not check whether child->parent is already set.
short SHC_CDECL ast_insert_first_child(shcfrt_expr *parent,
                                       shcfrt_expr *child);

// Insert child immediately after parent's existing first child and return 0,
// or -1 if child already has a next sibling. Requires parent->first_child to
// be non-null.
short SHC_CDECL ast_insert_second_child(shcfrt_expr *parent,
                                        shcfrt_expr *child);

// Insert child at 1-based position among parent's children (position == count
// + 1 appends) and return 0, or -1 if position <= 0, position exceeds count +
// 1, or child->next_sib is non-null.
short SHC_CDECL ast_insert_nth_child(shcfrt_expr *parent,
                                     int position,
                                     shcfrt_expr *child);

// Append child after parent's last child and return 0. Unlike the insert
// helpers, does not check whether child->next_sib is non-null.
short SHC_CDECL ast_append_child(shcfrt_expr *parent,
                                 shcfrt_expr *child);

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5103
#define SHCFRT_EXPR_EXPECTED_SIZE 0x2c
#define SHCFRT_EXPR_FILE_OFFSET 0x28
#define SHCFRT_EXPR_LINE_OFFSET 0x2a
#else
#define SHCFRT_EXPR_EXPECTED_SIZE 0x28
#define SHCFRT_EXPR_FILE_OFFSET 0x24
#define SHCFRT_EXPR_LINE_OFFSET 0x26
#endif
SHC_STATIC_ASSERT(2 * sizeof(shcfrt_ast_halfslot) == sizeof(void *) &&
                      sizeof(shcfrt_expr) == SHCFRT_EXPR_EXPECTED_SIZE &&
                      SHC_OFFSETOF(shcfrt_expr, tbtype) == 0x05 &&
                      SHC_OFFSETOF(shcfrt_expr, list_no) == 0x06 &&
                      SHC_OFFSETOF(shcfrt_expr, typep) == 0x08 &&
                      SHC_OFFSETOF(shcfrt_expr, parent) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_expr, first_child) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_expr, next_sib) == 0x14 &&
                      SHC_OFFSETOF(shcfrt_expr, data) == 0x18 &&
                      SHC_OFFSETOF(shcfrt_expr_reference, high) == 0x04 &&
                      SHC_OFFSETOF(shcfrt_expr, data) +
                              SHC_OFFSETOF(shcfrt_expr_data, file_no) ==
                          SHCFRT_EXPR_FILE_OFFSET &&
                      SHC_OFFSETOF(shcfrt_expr, data) +
                              SHC_OFFSETOF(shcfrt_expr_data, line_no) ==
                          SHCFRT_EXPR_LINE_OFFSET &&
                      sizeof(shcfrt_const_value) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_const_value, value) == 0x04 &&
                      sizeof(shcfrt_init_frame) == 0x1c &&
                      SHC_OFFSETOF(shcfrt_init_frame, parent) == 0x14 &&
                      sizeof(shcfrt_string_node) == 0x10 &&
                      SHC_OFFSETOF(shcfrt_string_node, str) == 0x08 &&
                      sizeof(shcfrt_switch_case) == 0x10 &&
                      sizeof(shcfrt_switch_table) == 0x0c,
                  shcfrt_ast_layout);
#undef SHCFRT_EXPR_EXPECTED_SIZE
#undef SHCFRT_EXPR_FILE_OFFSET
#undef SHCFRT_EXPR_LINE_OFFSET
#endif

#endif // SHCFRT_AST_H
