// SHCMDL's intermediate representation: the IL's operators and types, the IL
// node, the symbol table's records and the switch tables as the files hold
// them, and the passes' blocks, loops, leaves, def-use records and logical
// registers. The tables declared at the end are defined in
// standalone/shcmdl_data.c.
#ifndef SHCMDL_IL_H
#define SHCMDL_IL_H

#include "shcmdl_types.h"

// The IL operators, in il_node.op.
#define IL_OP_CODES 128
#define IL_FILE 0x00
#define IL_E_FILE 0x01
#define IL_FUNC 0x04
#define IL_ASM 0x05
#define IL_BLOCK 0x08
#define IL_E_BLOCK 0x09
#define IL_EMPTY 0x0f
#define IL_SWITCH 0x10
#define IL_IF 0x12
#define IL_FOR 0x14
#define IL_WHILE 0x16
#define IL_DO 0x17
#define IL_RETURN 0x18
#define IL_BREAK 0x19
#define IL_CONTINUE 0x1a
#define IL_GOTO 0x1b
#define IL_GLABEL 0x1c
#define IL_CLABEL 0x1d
#define IL_DLABEL 0x1e
#define IL_CAST 0x20
#define IL_PLUS 0x24
#define IL_MINUS 0x25
#define IL_ASTER 0x28
#define IL_AMPER 0x29
#define IL_NOT 0x2c
#define IL_CMPL 0x2d
#define IL_CALL 0x30
#define IL_QUALIFY 0x34
#define IL_B_QUALIFY 0x35
#define IL_PRI 0x38
#define IL_PRD 0x39
#define IL_POI 0x3c
#define IL_POD 0x3d
#define IL_ADD 0x40
#define IL_SUB 0x41
#define IL_MUL 0x44
#define IL_DIV 0x46
#define IL_MOD 0x47
#define IL_SL 0x48
#define IL_SR 0x49
#define IL_B_AND 0x4c
#define IL_B_XOR 0x4d
#define IL_B_OR 0x4e
#define IL_A_ADD 0x50
#define IL_A_SUB 0x51
#define IL_A_MUL 0x54
#define IL_A_DIV 0x56
#define IL_A_MOD 0x57
#define IL_A_SL 0x58
#define IL_A_SR 0x59
#define IL_A_AND 0x5c
#define IL_A_XOR 0x5d
#define IL_A_OR 0x5e
#define IL_ASSIGN 0x5f
#define IL_EQ 0x60
#define IL_NE 0x61
#define IL_LT 0x64
#define IL_LE 0x65
#define IL_GT 0x66
#define IL_GE 0x67
#define IL_AND 0x68
#define IL_OR 0x69
#define IL_COMMA 0x6c
#define IL_NULL 0x6f
#define IL_ID 0x70
#define IL_CONST 0x71
#define IL_ARG 0x78
#define IL_E_ARG 0x79
#define IL_COND 0x7f

// An assignment, plain or compound, is IL_A_ADD to IL_ASSIGN, and an
// increment or decrement IL_PRI to IL_POD.
#define IL_GROUP_MASK 0xf0
#define IS_ASSIGNMENT(op)                                                      \
    (((op) & IL_GROUP_MASK) == (IL_ASSIGN & IL_GROUP_MASK))
#define IS_INC_DEC(op) (((op) & 0xf8) == (IL_PRI & 0xf8))
// A comparison is IL_EQ to IL_GE.
#define IS_COMPARISON(op) (((op) & 0xf8) == IL_EQ)
// IL_A_ADD to IL_A_OR stand this far above IL_ADD to IL_B_OR.
#define COMPOUND_OP_OFFSET (IL_A_ADD - IL_ADD)

// The results of fold_and_check_overflow and check_arith_overflow. FOLD_OK
// means no constant arithmetic overflowed, not that anything folded: a leaf
// gives it too.
#define FOLD_OK 0
#define FOLD_OVERFLOW 1
#define FOLD_UNDERFLOW 2
#define FOLD_NONCONSTANT 3

// classify_size_conversion's results for (dst)(mid)src. A src of -1 counts as
// dst's width. Each even code is the odd one before it with dst, mid and src
// of one signedness.
#define NARROW_SAME_WIDTH_MIXED 1
#define NARROW_SAME_WIDTH 2
#define NARROW_SHORT_TO_CHAR_MIXED 3
#define NARROW_SHORT_TO_CHAR 4
#define NARROW_CHAR_TO_SHORT_MIXED 5
#define NARROW_CHAR_TO_SHORT 6

// The classes type_arith_class returns. They index g_convert_table both ways,
// and each row of g_fold_op_table.
#define ARITH_INT 0
#define ARITH_UINT 1
#define ARITH_FLOAT 2
#define ARITH_DOUBLE 3
#define ARITH_LDOUBLE 4

// A type byte, in il_node.type and symbol_rec.type: two qualifier bits, an
// unsigned bit, two size bits and three kind bits. A structure's or an
// array's size bits give its alignment.
#define TY_CONST 0x01
#define TY_VOLATILE 0x02
#define TY_UNSIGNED 0x04
#define TY_SIZE_MASK 0x18
#define TY_KIND_MASK 0xe0
#define TY_INTEGER 0x00
#define TY_FLOATING 0x20
#define TY_POINTER 0x40
#define TY_FUNCTION 0x48
#define TY_VOID 0x50
#define TY_STRUCT 0x60
#define TY_ARRAY 0x80
#define TY_AGGREGATE_ALIGN4 0x10
#define TY_STRUCT_ALIGN2 0x68
#define TY_ARRAY_ALIGN2 0x88
#define TY_STRUCT_ALIGN4 (TY_STRUCT | TY_AGGREGATE_ALIGN4)
#define TY_ARRAY_ALIGN4 (TY_ARRAY | TY_AGGREGATE_ALIGN4)

// A type's kind and its TY_AGGREGATE_ALIGN4 bit. Under this mask a structure
// or array aligned on 1 or 2 bytes reads as TY_STRUCT or TY_ARRAY, and one on
// 4 bytes as TY_STRUCT_ALIGN4 or TY_ARRAY_ALIGN4.
#define TY_ALIGNED_KIND_MASK (TY_KIND_MASK | TY_AGGREGATE_ALIGN4)
#define TY_IS_STRUCT(t)                                                        \
    (((t) & TY_ALIGNED_KIND_MASK) == TY_STRUCT ||                              \
     ((t) & TY_ALIGNED_KIND_MASK) == TY_STRUCT_ALIGN4)
#define TY_IS_ARRAY(t)                                                         \
    (((t) & TY_ALIGNED_KIND_MASK) == TY_ARRAY ||                               \
     ((t) & TY_ALIGNED_KIND_MASK) == TY_ARRAY_ALIGN4)

// A type without its qualifiers, and without its unsigned bit too.
#define TY_UNQUALIFIED_MASK 0xfc
#define TY_BASE_MASK 0xf8
#define TY_CHAR 0x00
#define TY_UCHAR 0x04
#define TY_SHORT 0x08
#define TY_USHORT 0x0c
#define TY_INT 0x10
#define TY_UINT 0x14
#define TY_LONG 0x18
#define TY_ULONG 0x1c
#define TY_FLOAT 0x28
#define TY_DOUBLE 0x30
#define TY_LDOUBLE 0x38

#define IS_UNSIGNED_INTEGER(t)                                                 \
    (((t) & TY_KIND_MASK) == TY_INTEGER && ((t) & TY_UNSIGNED) != 0)

// True when the DAG and CSE may number two types' values alike: the same type
// but for its qualifiers, or two 32-bit integers of the same signedness.
#define SAME_VALUE_TYPE(a, b)                                                  \
    ((((b) ^ (a)) & TY_UNQUALIFIED_MASK) == 0 ||                               \
     (((a) & TY_KIND_MASK) == TY_INTEGER &&                                    \
      ((b) & TY_KIND_MASK) == TY_INTEGER && ((a) & TY_BASE_MASK) != TY_CHAR && \
      ((b) & TY_BASE_MASK) != TY_CHAR && ((a) & TY_BASE_MASK) != TY_SHORT &&   \
      ((b) & TY_BASE_MASK) != TY_SHORT && (((b) ^ (a)) & TY_UNSIGNED) == 0))

// True for a cast to an integer of a char or short identifier, as an operand
// of IL_MUL or IL_A_MUL. SHCGEN makes a 16-bit multiply of it.
#define MULTIPLY_CAST(node)                                                    \
    ((node)->op == IL_CAST && ((node)->type & TY_KIND_MASK) == TY_INTEGER &&   \
     (node)->child->op == IL_ID &&                                             \
     (((node)->child->type & TY_BASE_MASK) == TY_SHORT ||                      \
      ((node)->child->type & TY_BASE_MASK) == TY_CHAR) &&                      \
     ((node)->parent->op == IL_MUL || (node)->parent->op == IL_A_MUL))

// The ranks node_type_rank returns. int, long and pointers share WORD_RANK,
// and a qualified type is NO_RANK.
#define NO_RANK 0
#define CHAR_RANK 1
#define SHORT_RANK 2
#define WORD_RANK 3
#define FLOAT_RANK 4
#define DOUBLE_RANK 5
#define LDOUBLE_RANK 6

// The size bits of each floating type.
#define TY_SIZE_FLOAT (TY_FLOAT & TY_SIZE_MASK)
#define TY_SIZE_DOUBLE (TY_DOUBLE & TY_SIZE_MASK)
#define TY_SIZE_LDOUBLE (TY_LDOUBLE & TY_SIZE_MASK)

// Physical registers, as global_reg_mask and the allocation orders number
// them: R0 to R15 are 0 to 15, and FR0 to FR15 are 16 to 31.
#define SHCMDL_REG_R4 4
#define SHCMDL_REG_R8 8
#define SHCMDL_REG_R14 14
#define SHCMDL_REG_FR4 20
#define SHCMDL_REG_FR15 31

// The argument registers R4 to R7, and one past their count.
#define SHCMDL_GPR_ARG_REGS (SHCMDL_REG_R8 - SHCMDL_REG_R4)
#define SHCMDL_GPR_ARG_LIMIT (SHCMDL_GPR_ARG_REGS + 1)

// True for an argument type passed in R4 to R7 on a target without an FPU:
// an integer, a pointer or a float.
#define SHCMDL_SOFT_FLOAT_GPR_ARG(type)                                        \
    (((type) & TY_KIND_MASK) == TY_INTEGER ||                                  \
     ((type) & TY_BASE_MASK) == TY_POINTER ||                                  \
     ((type) & TY_BASE_MASK) == TY_FLOAT)

// The storage classes and record kinds of symbol_rec.sclass.
#define SYM_GLOBAL 1
#define SYM_EXTERN 2
#define SYM_FILE_STATIC 3
#define SYM_BLOCK_STATIC 4
#define SYM_AUTO 5
#define SYM_REGISTER 6
#define SYM_PARAM 7
#define SYM_REG_PARAM 8
#define SYM_STRING 9
#define SYM_SCOPE 10
#define SYM_LABEL 11

// symbol_rec.attr's GBR bits: 1 for #pragma gbr_base, 2 for gbr_base1.
#define SYM_GBR_MASK 0x03
// The register pragmas take three more bits of attr. The allocator compares
// all three with ATTR_REGSAVE to test for regsave alone, so noregsave is in
// the mask too.
#define ATTR_NOREGSAVE 0x04
#define ATTR_NOREGALLOC 0x08
#define ATTR_REGSAVE 0x10
#define ATTR_REGISTER_PRAGMAS (ATTR_NOREGSAVE | ATTR_NOREGALLOC | ATTR_REGSAVE)
// The other bits of attr. SHCFRT sets ATTR_SKIP_BODY on each file-static
// function. A reference can make SHCGEN emit the body after all:
// mark_referenced_functions_in_tree clears the bit on a function the tree
// references, and sets g_symbol_table_modified so that the .sym file carries
// it.
#define ATTR_ABS16 0x20
#define ATTR_ALIGN8 0x40
#define ATTR_SKIP_BODY 0x80

// symbol_rec.function_flags. SHCFRT sets SYM_VARIADIC for an ellipsis, and a
// function without a prototype has a nonfixed list too. SYM_INTERRUPT marks
// a record that carries interrupt options. #pragma inline_asm sets
// SYM_INLINE_ASM, and SHCGEN copies such a function's body into each call.
#define SYM_NONFIXED 0x01
#define SYM_VARIADIC 0x02
#define SYM_INTERRUPT 0x10
#define SYM_INLINE_ASM 0x40

// symbol_rec.interrupt_options. The stack's field comes before the trap
// number's in the .sym record, though tn= has the low bit.
#define INTERRUPT_TN 0x01
#define INTERRUPT_SP 0x02
#define INTERRUPT_SP_SYMBOL 0x04

// symbol_rec.extra_flags, from R01 on. The inliner marks a caller
// SYM_INLINE_EXPANDED. From R03 on mark_address_taken_symbols sets
// SYM_ADDRESS_TAKEN, apart from the front end's address_taken byte.
#define SYM_INLINE_EXPANDED 0x01
#define SYM_ADDRESS_TAKEN 0x02
#define SYM_ALIGN32 0x04
// SHCFRT allows a local float structure both. Taking its address can rule
// out its fields' temporaries while a whole copy can still split into one
// assignment per float.
#define SPLIT_COPY 0x08
#define SPLIT_FIELDS 0x10

// il_node.flag. While expressions are optimized, the parent decides
// IL_VALUE_USED, and IL_HAS_SIDE_EFFECT, IL_HAS_VOLATILE and IL_HAS_CALL pass
// up from the operands. A result nobody reads can still need its call, store
// or volatile access.
#define IL_HAS_SIDE_EFFECT 0x0002
#define IL_VALUE_USED 0x0020
#define IL_HAS_VOLATILE 0x0040
#define IL_HAS_CALL 0x0800
// The DAG sets IL_REDEFINITION when the leaf's previous value came from a
// store in the same block. The loop passes don't take such a node as the
// counter's definition.
#define IL_REDEFINITION 0x1000
// The register allocator's bits. IL_LAST_LOCAL_USE marks a leaf's last use in
// its block, and IL_LAST_USE a use after which no register is read for the
// leaf's value. IL_PARAM_SELF_ASSIGN marks a parameter's copy to itself in
// the entry block.
#define IL_WEB_MARKED 0x0004
#define IL_PARAM_SELF_ASSIGN 0x0010
#define IL_LAST_LOCAL_USE 0x0080
#define IL_LAST_USE 0x0100
#define IL_STATEMENT_ROOT 0x0200
#define IL_ARGUMENT_REGISTER 0x8000

// il_node.flag2. CSE_SKIPPED keeps a subtree from being numbered.
// CSE_MEMORY_DEPENDENT marks a value a call or a store can change. CSE_COMMA
// marks an assignment inserted before a test, of which the path check reads
// only the test, and CSE_TEMP a temporary holding a common value. The loop
// passes mark a step whose value is unused, and a multiply by zero.
// IL_AGGREGATE_TEMP marks a structure field's temporary, which the register
// allocator takes even where no definition reaches the use.
#define CSE_SKIPPED 0x0001
#define IL_UNUSED_STEP_RESULT 0x0002
#define IL_IV_ZERO_FACTOR 0x0004
#define CSE_MEMORY_DEPENDENT 0x0008U
#define CSE_COMMA 0x0010
#define CSE_TEMP 0x0020
#define IL_AGGREGATE_TEMP 0x0100

// The IL file's byte of call flags sits in call_flags' high byte, beside
// IL_CALL_TAIL_CANDIDATE.
#define IL_CALL_FLAGS_SHIFT 8
#define IL_CALL_TAIL_CANDIDATE (0x04 << IL_CALL_FLAGS_SHIFT)
// fr0set's value for an FMAC factor that must be in FR0.
#define FR0_FACTOR 0x01
// The bit of an IL_BLOCK's val that leaves out its block markers.
#define IL_BLOCK_OMITS_MARKERS 1
// il_node.lreg where no definition reaches the use.
#define LREG_NO_DEF ((short)-32768)

// bblock.flag. link_blocks_reverse_postorder's first visit to a block sets
// flag to BB_RPO_VISITED alone, and each later walk owns its bit.
// BB_HAS_REGALLOC_CALL marks a call on g_call_list. WEB_VISITED takes in the
// blocks between a web's members as well.
#define BB_RPO_VISITED 0x001
#define BB_HAS_REGALLOC_CALL 0x002
#define WEB_VISITED 0x008
#define WEB_MEMBER 0x010
#define CSE_PATH_VISITED 0x040
#define CSE_EXPR_KILLED 0x080
#define BB_TAIL_MATCH 0x100
#define CONST_VISITED 0x200
#define BB_BYPASS_VISITED 0x400

// The label of a jump to the function's entry, a tail call to itself.
#define CFG_ENTRY_LABEL (-1)
#define CFG_NO_FALL_THROUGH 0
#define CFG_FALL_THROUGH 1
#define CFG_BLOCK_LIMIT 256
#define DOMINATOR_WORDS (CFG_BLOCK_LIMIT / 32)
// The buckets of tail merging's tables.
#define MERGE_BUCKETS 16

// What tail merging's backward walk found: both walks at the same kind of
// boundary, no common end, or a shared suffix only.
#define MATCH_WHOLE 0
#define MATCH_NONE 1
#define MATCH_TAIL 2

// loop_rec.flag. The first two give the test's place, which loop inversion
// can change, and later passes add what they learn of the counter and its
// bounds. LOOP_IV_SCAN_LIMIT stays signed because VC6 tests it as a signed
// int.
#define LOOP_TEST_AT_ENTRY 0x0001U
#define LOOP_TEST_AT_EXIT 0x0002U
#define LOOP_HAS_LABEL 0x0004U
#define LOOP_HAS_GOTO 0x0008U
#define LOOP_HAS_BREAK 0x0010U
#define LOOP_HAS_CONTINUE 0x0020U
#define LOOP_HAS_RETURN 0x0040U
#define LOOP_IV_SCAN_LIMIT 0x0080
#define LOOP_SKIP_COUNTED_UNROLL 0x0100U
#define LOOP_IV_TEST_REPLACED 0x0200U
#define LOOP_DO_CONVERSION 0x0400U
#define LOOP_HAS_CASE_LABEL 0x0800U
#define LOOP_INIT_BEFORE_PARENT 0x1000U
#define LOOP_LICM_MEMORY_EFFECT 0x2000U
#define LOOP_HAS_SWITCH 0x4000U
#define LOOP_NE_STEP_REMAINDER 0x8000U

// The flags a loop passes to its parent: the low 16 bits but for its test's
// place, its breaks and its continues.
#define LOOP_CHILD_FLAGS 0xffccU
#define LOOP_TRIP_BARRIERS                                                     \
    (LOOP_HAS_LABEL | LOOP_HAS_CONTINUE | LOOP_HAS_SWITCH)
#define LOOP_COUNT_BARRIERS                                                    \
    (LOOP_HAS_LABEL | LOOP_HAS_GOTO | LOOP_HAS_BREAK | LOOP_HAS_CONTINUE |     \
     LOOP_HAS_RETURN | LOOP_SKIP_COUNTED_UNROLL | LOOP_HAS_CASE_LABEL)

// COUNTDOWN_RESTORE leaves the counter's final value for its uses after the
// loop.
#define COUNTDOWN_REJECT 0
#define COUNTDOWN_LOCAL 1
#define COUNTDOWN_RESTORE 2
// Unrolling groups four iterations, or two or three for a small body.
#define LOOP_UNROLL_FACTOR 4

// The modes of build_dag_chains and compute_dataflow.
#define DAG_WITH_DEF_USE 1
#define DATAFLOW_REACHING_DEFS 1
#define DATAFLOW_WITH_LIVENESS 3

// An operator's class in g_op_class, which has one class or none for each
// code. OP_ORDERED and OP_COMMUTATIVE both number an expression by its
// operands, and only the second matches them reversed. OP_MEMORY is a
// dereference, a field or a bit field, and OP_DEFINES_LEAF stores to its first
// operand. Test OP_CONDITIONAL, &&, || and ?:, before visiting the operands:
// only the first is sure to run.
#define OP_CONSTANT 0x01
#define OP_VARIABLE 0x02
#define OP_ORDERED 0x04
#define OP_COMMUTATIVE 0x08
#define OP_MEMORY 0x10
#define OP_DEFINES_LEAF 0x20
#define OP_CALL 0x40
#define OP_CONDITIONAL 0x80

// The sets over definition sites and over use sites, which are numbered
// apart. Site 0 is bit 31 of words[0], and a leaf can own several sites.
#define REACH_DEF_WORDS 8
#define LIVE_USE_WORDS 16
#define MAX_DEFINITIONS (32 * REACH_DEF_WORDS)
#define MAX_USES (32 * LIVE_USE_WORDS)

// The buckets of the DAG's and CSE's constant and expression tables. A
// constant's three words add as unsigned, and its bucket is their signed
// remainder, which the caller negates when it is negative.
#define CONST_HASH_BUCKETS 16
#define EXPR_HASH_BUCKETS 128
#define SHCMDL_CONST_HASH_REMAINDER(a, b, c)                                   \
    ((int)((unsigned int)(a) + (unsigned int)(b) + (unsigned int)(c)) %        \
     CONST_HASH_BUCKETS)

// leaf_rec.flag. assign_leaf_numbers sets LF_STATIC for a global, extern or
// static symbol, LF_EXPVOL for a volatile type, LF_IMPVOL for a symbol whose
// address_taken byte is set, and LF_CNDASS for a leaf assigned in an arm of ?:
// or the right operand of && or ||. The register allocator sets LF_NODEF for a
// leaf read where no definition reaches. Nothing sets LF_INDVAR or
// LF_NO_BLOCK_REGISTER, which the block allocator would skip.
#define LF_STATIC 0x01
#define LF_CNDASS 0x02
#define LF_IMPVOL 0x04
#define LF_EXPVOL 0x08
#define LF_INDVAR 0x10
#define LF_NODEF 0x20
#define LF_NO_BLOCK_REGISTER 0x40

// dutbl.kind.
#define DU_USE 1
#define DU_DEFINITION 2

// lreg.set: which member of lreg.chain an lreg holds. The allocator skips
// an LREG_INACTIVE lreg: a little-used stack parameter or a merged copy's
// source.
#define LREG_EXPRESSION 0
#define LREG_WEB 1
#define LREG_MEMORY 2
#define LREG_INACTIVE 3

// const_data.contents of an LREG_EXPRESSION. A literal's key is its first IL
// word, and an address's its symbol's leaf. An LREG_MEMORY keys by its leaf
// too, with contents 0.
#define CONST_LITERAL 0
#define CONST_AGGREGATE_OR_FUNCTION 1
#define CONST_STATIC_ADDRESS 4
#define CONST_BLOCK_TEMP 8

// g_lifehash_buckets' buckets, by a range's first program point.
#define LIFE_BUCKETS 8193

// const_data.dom_type, where a value is loaded: at function entry, in the
// common dominator or a loop's preheader, or before the first use in the one
// block that uses it. An empty dominator has no dom_node, so dom_type tells it
// from the function's entry.
#define NO_DOM 0
#define EX_DOM 1
#define SELF_DOM 2

// The buckets of g_mem_object_lists, by leaf. add_memory_lregs empties them.
#define MEMORY_BUCKETS 128
// const_use.flag: the value stays live past this use.
#define USE_LIVE_AFTER 0x01

struct inline_body;
struct life_link;
struct exp_range;

typedef struct definition_bits definition_bits;
typedef struct use_bits use_bits;
typedef struct il_node il_node;
typedef struct node_list node_list;
typedef struct node_cell node_cell;
typedef struct block_list block_list;
typedef struct bblock_sets bblock_sets;
typedef struct bblock bblock;
typedef struct loop_rec loop_rec;
typedef struct leaf_rec leaf_rec;
typedef struct symbol_rec symbol_rec;
typedef struct func_info func_info;
typedef struct scope_info scope_info;
typedef union symbol_info symbol_info;
typedef struct dutbl dutbl;
typedef struct lreg lreg;
typedef struct lreg_cell lreg_cell;
typedef struct lifetbl lifetbl;
typedef struct const_data const_data;
typedef struct const_use const_use;
typedef struct switch_case switch_case;
typedef struct switch_table switch_table;
typedef struct shcmdl_leafed_symbol shcmdl_leafed_symbol;
typedef struct leaf_id_cell leaf_id_cell;

struct definition_bits {
    unsigned int words[REACH_DEF_WORDS];
};

struct use_bits {
    unsigned int words[LIVE_USE_WORDS];
};

// A node of an IL tree, 0x68 bytes on 32-bit x86. From R01 on field_next
// follows pp, which moves cse_head to fr0set four bytes on, and the spare
// bytes at the end shrink from five to one.
struct il_node {
    // An IL_ operator.
    char op;
    // An IL_B_QUALIFY's first bit and its width in bits.
    unsigned char boff;
    unsigned char bsiz;
    // The value's type byte.
    unsigned char type;
    // A symbol, negative for a temporary, or a label.
    short symx;
    // The number of parameters in the callee's prototype. (void) counts as one
    // and an ellipsis as none.
    signed char call_param_count;
    // The IL file's byte of call flags, in the high byte.
    short call_flags;
    // The source file's tag and line.
    short filn;
    unsigned short line;
    // The node this one is an operand of, its first operand, and the next
    // operand of the same parent.
    il_node *parent;
    il_node *child;
    il_node *next;
    long unknown_1c;
    // A value, a byte size, an .asl offset or block flags. A pointer constant
    // holds its signed byte offset here.
    int val;
    // The next word of a value, a pointer constant's base symbol as a signed
    // 16-bit number, 0 for an absolute address, a member's byte offset or an
    // asm block's size.
    int val2;
    union {
        // A constant's third word.
        int word;
        // On a definition, the web that received it.
        lreg *reg;
    } val3;
    int unknown_2c;
    // Its lreg's lregno, negated where a lifetime ends, or LREG_NO_DEF.
    short lreg;
    short listno;
    int unknown_34;
    // The def-use record.
    dutbl *duptr;
    // The representative of an expression in the block's DAG, and the next
    // occurrence of it.
    il_node *cmnexp;
    il_node *refchn;
    // A program point or a value number.
    unsigned short pp;
#if SHC_RELEASE >= 5101
    // The next recorded access to the same structure field.
    il_node *field_next;
#else
    unsigned char pad_46[2];
#endif
    // The head of its class of equal expressions, the next node of the class,
    // and the block the expression was numbered in.
    il_node *cse_head;
    il_node *cse_next;
    bblock *cse_block;
    // The number of the enclosing expression.
    unsigned short expp;
    // Its slot of the induction table, or 0.
    short ivno;
    // An identifier's leaf.
    short nleaf;
    // Invariant in each loop numbered up to this one, or 0.
    char invno;
    // The nodes of its subtree, counted in 8 bits.
    unsigned char nodes;
    // Its uses, counted on the DAG's representative.
    unsigned short refcnt;
    // IL_ bits.
    short flag;
    // CSE_ and IL_ bits.
    unsigned short flag2;
    // FR0_FACTOR for an FMAC factor.
    char fr0set;
#if SHC_RELEASE >= 5101
    unsigned char pad_67;
#else
    unsigned char pad_63[5];
#endif
};

// A list of IL nodes, such as a block's statements or a record's def-use
// links.
struct node_list {
    il_node *node;
    node_list *next;
};

// A list cell with its link first, as in the constant buckets and the call
// list.
struct node_cell {
    node_cell *next;
    il_node *node;
};

// A list of blocks, such as a block's predecessors or successors.
struct block_list {
    bblock *block;
    block_list *next;
};

// The sets compute_dataflow works with, and clears once it has built the
// links.
struct bblock_sets {
    // The definitions made here.
    definition_bits *gen;
    // ~KILL: the incoming definitions that survive the block.
    definition_bits *keep_defs;
    definition_bits *reach_out;
    // The uses before a definition in the block.
    use_bits *use;
    // ~DEF: the uses still visible at the block's entry.
    use_bits *keep_uses;
};

// A block of the control flow graph, 0x68 bytes on 32-bit x86.
struct bblock {
    short number;
    // Its statements and their count.
    short tcount;
    node_list *ilnode;
    // Its predecessors and successors.
    block_list *prelst;
    block_list *suclst;
    // The definitions that reach its entry, and the uses reachable from its
    // exit and its entry.
    definition_bits *reach_in;
    use_bits *live_out;
    use_bits *live_in;
    bblock_sets *sets;
    // The next block in reverse postorder, in postorder and in the order of
    // creation.
    bblock *f_next;
    bblock *b_next;
    bblock *bn_next;
    // The next candidate for tail merging, by falling block number.
    bblock *merge_next;
    // The innermost loop it is in.
    loop_rec *lptbl;
    // Its local statics, or its register candidates.
    node_list *statics;
    // Bit b - 1, from domlst[0]'s low bit up, is set when block b dominates
    // this one.
    unsigned int domlst[DOMINATOR_WORDS];
    // The DAG keeps [startpp, endpp) in definition numbers. Register setup
    // reuses both for inclusive program points.
    unsigned short startpp;
    unsigned short endpp;
    // Bit n is set when general or floating register n is taken here.
    unsigned int usepreg;
    unsigned int usefreg;
    // BB_ bits and the other walks' bits.
    short flag;
};

// A loop of g_loop_tree, 0x3c bytes on 32-bit x86.
struct loop_rec {
    short lpnumber;
    // The height of its subtree of loops, 0 for an innermost loop.
    short nestcnt;
    // LOOP_ bits.
    unsigned int flag;
    // The loop statement.
    il_node *node;
    // The counter's initializer and step.
    il_node *init_def;
    il_node *step_def;
    // The enclosing loop, the first inner loop, and the previous and next
    // loops at its level.
    loop_rec *fath;
    loop_rec *child;
    loop_rec *front;
    loop_rec *next;
    // Its first block in the order of creation, its last block, which is in
    // the loop, and its preheader.
    bblock *start;
    bblock *exit;
    bblock *pre;
    // The counter's signed step, and the trip count or 0 if unknown.
    int lstep;
    int repet;
    // The outermost number on a chain of single inner loops.
    short brc;
};

// An entry of g_leaf_table, which il_node.nleaf indexes from 1.
struct leaf_rec {
    // The leaf's definition and use sites, allocated on the first one and
    // freed by free_du_tables.
    definition_bits *definitions;
    use_bits *uses;
    // The head of its current chain in the DAG, or null.
    il_node *lastnd;
    // Its symbol, 0 or less for a temporary.
    short symno;
    // LF_ bits.
    short flag;
};

// A symbol of g_symtab, 0x3c bytes on 32-bit x86: its .sym record, and the
// optimizer's state for it.
struct symbol_rec {
    // A SYM_ storage class or record kind.
    char sclass;
    unsigned char type;
    unsigned char name_len;
    // The front end's byte for a parameter or a scope member.
    unsigned char address_taken;
    // From the label counter, for a static, a string or a label.
    short internal_number;
    unsigned char has_initializer;
    // SYM_ bits.
    unsigned char function_flags;
    // A structure's or an array's size in bytes.
    int size;
    char *name;
    // The function or scope record read_symbol_table read, or the inliner
    // committed.
    symbol_info *info;
    // Its leaf, or 0.
    short ms_leaf;
    short section_id;
    // A string's bytes through its first NUL, the NUL included.
    int string_length;
    struct inline_body *inline_body;
    // The inliner's pending record, or null.
    symbol_info *new_info;
    // The symbols and labels one expansion of it adds.
    int inline_symbols;
    int inline_labels;
    // INLINE_AUTOMATIC for a candidate the compiler chose.
    unsigned char inline_flags;
    // INTERRUPT_ bits.
    unsigned char interrupt_options;
    // SYM_GBR_MASK and ATTR_ bits.
    unsigned char attr;
    // 1 when a body #pragma inline asked for didn't load.
    unsigned char inline_load_failed;
    // sp=, a 2-byte symbol in the first two bytes or a 4-byte address.
    int interrupt_stack;
    // tn=.
    int trap_number;
    // -1 when no register is asked for.
    signed char reg_hint;
#if SHC_RELEASE >= 5101
    // SYM_ and SPLIT_ bits.
    unsigned char extra_flags;
    unsigned char pad_3a[2];
#else
    unsigned char pad_39[3];
#endif
};

// A global or file-static function's record. Both lists run in reverse .sym
// order.
struct func_info {
    int ret_size;
    unsigned char ret_type;
    // The prototype's parameters, or 0 without a prototype.
    unsigned char prototype_count;
    // The parameters' symbols.
    char nparams;
    short nlabels;
    short *params;
    // The internal numbers of the labels no goto names.
    short *labels;
};

// A SYM_SCOPE's record: its child scopes' and its members' symbols. Both
// lists run in reverse .sym order.
struct scope_info {
    short nchildren;
    short nmembers;
    short *children;
    short *members;
    // Both kinds of record take the union's whole size.
    unsigned char unused[8];
};

// read_symbol_table fills function for a global or file-static function and
// scope for a SYM_SCOPE. The inliner copies the same kind into new_info.
union symbol_info {
    func_info function;
    scope_info scope;
};

// A definition or a use, 0x20 bytes on 32-bit x86.
struct dutbl {
    // DU_USE or DU_DEFINITION.
    int kind;
    // On a use, the definitions that reach it, and on a definition the uses it
    // reaches.
    node_list *links;
    // The next record of the same web.
    dutbl *next;
    bblock *block;
    il_node *node;
    // The next record of the function.
    dutbl *all_next;
    // The web it is in, once copies are merged.
    lreg *lreg;
    // On a use, the definitions that reach it.
    short count;
};

// A logical register: a web, an expression candidate or a memory object,
// 0x2c bytes on 32-bit x86.
struct lreg {
    // A register's slot in its bank, counted from 1, 0 when unassigned, or a
    // negative stack slot.
    short pregno;
    // LREG_ kind.
    short set;
    // The allocation priority. A block temporary keeps its lregno here.
    int priori;
    // The priority less the mean priority of what clashes with it.
    int profit;
    // Its program point ranges, one link for each.
    struct life_link *life;
    // The registers it interferes with.
    lreg_cell *clashed;
    lreg *next;
    // The web a copy reads, or null. A root points to itself.
    lreg *bind;
    // Its ranges in expression numbers.
    struct exp_range *exp_area;
    union {
        // An LREG_WEB's or LREG_INACTIVE's web.
        dutbl *web;
        // An LREG_EXPRESSION's or LREG_MEMORY's candidate.
        const_data *data;
    } chain;
    // A root's first bound member, and a member's next.
    lreg *bakbind;
    // Its number in the .reg file, which a spill doesn't change.
    short lregno;
};

// A cell of a list of logical registers, such as a clash list.
struct lreg_cell {
    lreg_cell *next;
    lreg *lreg;
};

// A program point range, [st, en], which the registers on lregs share. Its
// bucket of g_lifehash_buckets is st's.
struct lifetbl {
    lifetbl *next;
    lreg_cell *lregs;
    unsigned short st;
    unsigned short en;
};

// A literal, a symbol's address or a memory object that a register may
// hold.
struct const_data {
    // CONST_ kind for an expression, 0 for a memory object.
    short contents;
    // NO_DOM, EX_DOM or SELF_DOM.
    short dom_type;
    // A literal's first word, or a leaf.
    int value;
#if SHC_RELEASE >= 5031
    // IL puts a double's high word in value for either target byte order,
    // and from R31 on its low word here.
    int low_word;
#endif
    const_use *uses;
    // The next candidate in its bucket, and on the allocation list.
    const_data *hash_next;
    const_data *next;
    // Where the value is loaded: the block, and the first use there, else
    // its last statement or null.
    bblock *dom_block;
    il_node *dom_node;
};

// A use of a const_data.
struct const_use {
    const_use *next;
    bblock *block;
    il_node *node;
    // The last occurrence in the block, which can be on node's refchn.
    il_node *latest;
    // USE_LIVE_AFTER.
    unsigned char flag;
};

// A case of a switch table, its value and label: 6 bytes in the .swi file and
// 8 in memory.
struct switch_case {
    int value;
    short label;
    short pad_06;
};

// A switch table on g_switch_tables. In the .swi file a table is its number,
// a default flag, the default label if the flag is set, the case count and
// the cases.
struct switch_table {
    switch_table *next;
    short switch_no;
    char has_default;
    char pad_07;
    short default_label;
    short case_count;
    switch_case *cases;
};

// A symbol on g_leafed_symbols, whose ms_leaf reset_symbol_leaf_numbers
// clears.
struct shcmdl_leafed_symbol {
    shcmdl_leafed_symbol *next;
    short sym_index;
    unsigned char pad_06[2];
};

// A list of leaves, such as g_defined_leaves while the DAG is built.
struct leaf_id_cell {
    leaf_id_cell *next;
    short nleaf;
    short pad;
};

// Each operator's name. g_op_names_upper has it in capitals for the pass
// traces, and null for an unused code. g_op_names has it in lower case for the
// tree dump, and "" for an unused code, and only it names IL_ASM.
extern char *g_op_names_upper[IL_OP_CODES];
extern char *g_op_names[IL_OP_CODES];
// Each operator's operand count, -1 for IL_BLOCK and IL_ARG, whose lists end
// at IL_E_BLOCK and IL_E_ARG.
extern short g_il_op_operand_count[IL_OP_CODES];
// Each operator's OP_ class.
extern unsigned char g_op_class[IL_OP_CODES];
// The symbol table, indexed by symbol number up to g_symbol_limit.
extern symbol_rec *g_symtab;
// The switch tables the inliner read for the function's expansions, which
// write_function_and_free appends to the .swi file.
extern switch_table *g_switch_tables;
// The symbols assign_leaf_numbers gave a leaf.
extern shcmdl_leafed_symbol *g_leafed_symbols;
// The leaves whose chains the DAG has started in the current block.
extern struct leaf_id_cell *g_defined_leaves;

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5101
#define SHCMDL_IL_NODE_TAIL_LAYOUT                                             \
    (SHC_OFFSETOF(il_node, field_next) == 0x48 &&                              \
     SHC_OFFSETOF(il_node, cse_head) == 0x4c &&                                \
     SHC_OFFSETOF(il_node, expp) == 0x58 &&                                    \
     SHC_OFFSETOF(il_node, nleaf) == 0x5c &&                                   \
     SHC_OFFSETOF(il_node, refcnt) == 0x60 &&                                  \
     SHC_OFFSETOF(il_node, flag) == 0x62 &&                                    \
     SHC_OFFSETOF(il_node, flag2) == 0x64 &&                                   \
     SHC_OFFSETOF(il_node, fr0set) == 0x66 &&                                  \
     SHC_OFFSETOF(symbol_rec, extra_flags) == 0x39)
#else
#define SHCMDL_IL_NODE_TAIL_LAYOUT                                             \
    (SHC_OFFSETOF(il_node, cse_head) == 0x48 &&                                \
     SHC_OFFSETOF(il_node, expp) == 0x54 &&                                    \
     SHC_OFFSETOF(il_node, nleaf) == 0x58 &&                                   \
     SHC_OFFSETOF(il_node, refcnt) == 0x5c &&                                  \
     SHC_OFFSETOF(il_node, flag) == 0x5e &&                                    \
     SHC_OFFSETOF(il_node, flag2) == 0x60 &&                                   \
     SHC_OFFSETOF(il_node, fr0set) == 0x62)
#endif

#if SHC_RELEASE >= 5031
#define SHCMDL_CONST_DATA_LAYOUT                                               \
    (sizeof(const_data) == 0x20 &&                                             \
     SHC_OFFSETOF(const_data, low_word) == 0x08 &&                             \
     SHC_OFFSETOF(const_data, uses) == 0x0c &&                                 \
     SHC_OFFSETOF(const_data, hash_next) == 0x10 &&                            \
     SHC_OFFSETOF(const_data, next) == 0x14 &&                                 \
     SHC_OFFSETOF(const_data, dom_block) == 0x18 &&                            \
     SHC_OFFSETOF(const_data, dom_node) == 0x1c)
#else
#define SHCMDL_CONST_DATA_LAYOUT                                               \
    (sizeof(const_data) == 0x1c && SHC_OFFSETOF(const_data, uses) == 0x08 &&   \
     SHC_OFFSETOF(const_data, dom_node) == 0x18)
#endif

SHC_STATIC_ASSERT(
    sizeof(definition_bits) == 0x20 && sizeof(use_bits) == 0x40 &&
        sizeof(il_node) == 0x68 && SHC_OFFSETOF(il_node, op) == 0x00 &&
        SHC_OFFSETOF(il_node, symx) == 0x04 &&
        SHC_OFFSETOF(il_node, call_flags) == 0x08 &&
        SHC_OFFSETOF(il_node, filn) == 0x0a &&
        SHC_OFFSETOF(il_node, line) == 0x0c &&
        SHC_OFFSETOF(il_node, parent) == 0x10 &&
        SHC_OFFSETOF(il_node, child) == 0x14 &&
        SHC_OFFSETOF(il_node, next) == 0x18 &&
        SHC_OFFSETOF(il_node, val) == 0x20 &&
        SHC_OFFSETOF(il_node, val2) == 0x24 &&
        SHC_OFFSETOF(il_node, val3) == 0x28 &&
        SHC_OFFSETOF(il_node, lreg) == 0x30 &&
        SHC_OFFSETOF(il_node, listno) == 0x32 &&
        SHC_OFFSETOF(il_node, duptr) == 0x38 &&
        SHC_OFFSETOF(il_node, cmnexp) == 0x3c &&
        SHC_OFFSETOF(il_node, refchn) == 0x40 &&
        SHC_OFFSETOF(il_node, pp) == 0x44 && SHCMDL_IL_NODE_TAIL_LAYOUT &&
        sizeof(node_list) == 0x08 && sizeof(node_cell) == 0x08 &&
        sizeof(block_list) == 0x08 && sizeof(bblock_sets) == 0x14 &&
        sizeof(bblock) == 0x68 && SHC_OFFSETOF(bblock, reach_in) == 0x10 &&
        SHC_OFFSETOF(bblock, live_out) == 0x14 &&
        SHC_OFFSETOF(bblock, live_in) == 0x18 &&
        SHC_OFFSETOF(bblock, sets) == 0x1c &&
        SHC_OFFSETOF(bblock, lptbl) == 0x30 &&
        SHC_OFFSETOF(bblock, domlst) == 0x38 &&
        SHC_OFFSETOF(bblock, startpp) == 0x58 &&
        SHC_OFFSETOF(bblock, endpp) == 0x5a &&
        SHC_OFFSETOF(bblock, flag) == 0x64 && sizeof(loop_rec) == 0x3c &&
        SHC_OFFSETOF(loop_rec, start) == 0x24 &&
        SHC_OFFSETOF(loop_rec, brc) == 0x38 && sizeof(leaf_rec) == 0x10 &&
        SHC_OFFSETOF(leaf_rec, symno) == 0x0c && sizeof(symbol_rec) == 0x3c &&
        SHC_OFFSETOF(symbol_rec, address_taken) == 0x03 &&
        SHC_OFFSETOF(symbol_rec, internal_number) == 0x04 &&
        SHC_OFFSETOF(symbol_rec, function_flags) == 0x07 &&
        SHC_OFFSETOF(symbol_rec, size) == 0x08 &&
        SHC_OFFSETOF(symbol_rec, name) == 0x0c &&
        SHC_OFFSETOF(symbol_rec, info) == 0x10 &&
        SHC_OFFSETOF(symbol_rec, ms_leaf) == 0x14 &&
        SHC_OFFSETOF(symbol_rec, section_id) == 0x16 &&
        SHC_OFFSETOF(symbol_rec, string_length) == 0x18 &&
        SHC_OFFSETOF(symbol_rec, new_info) == 0x20 &&
        SHC_OFFSETOF(symbol_rec, inline_flags) == 0x2c &&
        SHC_OFFSETOF(symbol_rec, interrupt_options) == 0x2d &&
        SHC_OFFSETOF(symbol_rec, attr) == 0x2e &&
        SHC_OFFSETOF(symbol_rec, interrupt_stack) == 0x30 &&
        SHC_OFFSETOF(symbol_rec, trap_number) == 0x34 &&
        SHC_OFFSETOF(symbol_rec, reg_hint) == 0x38 &&
        sizeof(func_info) == 0x14 && SHC_OFFSETOF(func_info, params) == 0x0c &&
        SHC_OFFSETOF(func_info, labels) == 0x10 && sizeof(scope_info) == 0x14 &&
        SHC_OFFSETOF(scope_info, children) == 0x04 &&
        SHC_OFFSETOF(scope_info, members) == 0x08 &&
        sizeof(symbol_info) == 0x14 && sizeof(dutbl) == 0x20 &&
        SHC_OFFSETOF(dutbl, kind) == 0x00 &&
        SHC_OFFSETOF(dutbl, links) == 0x04 &&
        SHC_OFFSETOF(dutbl, next) == 0x08 &&
        SHC_OFFSETOF(dutbl, block) == 0x0c &&
        SHC_OFFSETOF(dutbl, node) == 0x10 &&
        SHC_OFFSETOF(dutbl, all_next) == 0x14 && sizeof(lreg) == 0x2c &&
        SHC_OFFSETOF(lreg, life) == 0x0c &&
        SHC_OFFSETOF(lreg, exp_area) == 0x1c &&
        SHC_OFFSETOF(lreg, chain) == 0x20 &&
        SHC_OFFSETOF(lreg, bakbind) == 0x24 &&
        SHC_OFFSETOF(lreg, lregno) == 0x28 && sizeof(lreg_cell) == 0x08 &&
        sizeof(lifetbl) == 0x0c && SHCMDL_CONST_DATA_LAYOUT &&
        sizeof(const_use) == 0x14 && sizeof(switch_case) == 0x08 &&
        sizeof(switch_table) == 0x10 &&
        SHC_OFFSETOF(switch_table, switch_no) == 0x04 &&
        SHC_OFFSETOF(switch_table, has_default) == 0x06 &&
        SHC_OFFSETOF(switch_table, default_label) == 0x08 &&
        SHC_OFFSETOF(switch_table, case_count) == 0x0a &&
        SHC_OFFSETOF(switch_table, cases) == 0x0c &&
        sizeof(shcmdl_leafed_symbol) == 0x08 &&
        SHC_OFFSETOF(shcmdl_leafed_symbol, next) == 0x00 &&
        SHC_OFFSETOF(shcmdl_leafed_symbol, sym_index) == 0x04 &&
        sizeof(struct leaf_id_cell) == 0x08 &&
        SHC_OFFSETOF(struct leaf_id_cell, nleaf) == 0x04,
    shcmdl_il_layout);

#undef SHCMDL_IL_NODE_TAIL_LAYOUT
#undef SHCMDL_CONST_DATA_LAYOUT
#endif

#endif // SHCMDL_IL_H
