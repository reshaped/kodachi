// The IL tree, and what planning adds to it. shcgen_node is a node as ILB gives
// it, and shcgen_node_desc the descriptor that planning fills: its operands,
// registers and template. shcgen_ea is an operand, shcgen_reg_content a slot of
// the register cache, and shcgen_tmpl_header a template.
#ifndef SHCGEN_NODE_H
#define SHCGEN_NODE_H

#include "shc_backend.h"
#include "shcgen_request.h"

// Register n's bit in a mask, as an int or as an unsigned int. n can be -1, for
// no register, or past 31. The x86 shift takes only n's low five bits, and the
// native build masks n to give the same bit. The Windows build shifts by n
// unmasked, as the originals do: a mask there would add an AND.
#if !defined(_MSC_VER)
#define SHCGEN_REG_BIT(n) (1U << ((unsigned int)(n) & 31U))
#define SHCGEN_UNSIGNED_REG_BIT(n) SHCGEN_REG_BIT(n)
#else
#define SHCGEN_REG_BIT(n) (1 << (n))
#define SHCGEN_UNSIGNED_REG_BIT(n) (1U << (n))
#endif

// A Windows operand occupies three 32-bit words including its label
// pointer. The host copy paths account for a wider pointer.
#define SHCGEN_EA_WORDS 3

typedef struct shcgen_label_ref shcgen_label_ref;
typedef struct shcgen_ea shcgen_ea;
typedef struct shcgen_node shcgen_node;

// An ID's lreg for DR14 or FR15 where its type loads into FPRs, else SP.
#define SHCGEN_LREG_LAST_REGISTER 0x8000U
// A node of the IL tree read from ILB, SHCMDL's intermediate code. ILB puts
// a pointer constant's symbol in lreg; prepare_constant_node reads val2.
struct shcgen_node {
    unsigned char op;
    unsigned char bit_offset;
    short symx; // Symbol number, without SHCGEN_SYMBOL_BIAS.
    unsigned char bit_width;
    unsigned char type;
    // A CALL's prototype entries, counting a lone void but no ellipsis.
    short call_param_count;
    short filn;
    unsigned short line;
    shcgen_node *parent;
    shcgen_node *child;
    shcgen_node *next;
    int val;    // First constant word, or a size or stride in bytes.
    int val2;   // Second constant word, or a member's byte offset.
    int val3;   // Third word of a long double, CALL's flags or the FR0 flag.
    short lreg; // Logical register: a REG lreg, by its absolute value.
    short listno;
    // The node's instruction selection state, which the statement pass
    // attaches and free_node_descriptor_tree frees after emission. A pool
    // may allocate its nodes without this field.
    struct shcgen_node_desc *desc;
};

#if (defined(_M_IX86) || defined(__i386__))
SHC_STATIC_ASSERT(sizeof(shcgen_node) == 0x2c, node_size);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, symx) == 0x02, node_symx);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, type) == 0x05, node_type);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, call_param_count) == 0x06,
                  node_call_param_count);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, filn) == 0x08, node_filn);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, line) == 0x0a, node_line);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, parent) == 0x0c, node_parent);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, child) == 0x10, node_child);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, next) == 0x14, node_next);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, val) == 0x18, node_val);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, val2) == 0x1c, node_val2);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, val3) == 0x20, node_val3);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, lreg) == 0x24, node_lreg);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, listno) == 0x26, node_listno);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_node, desc) == 0x28, node_desc);
#endif

// A node's type byte. Bits 0..2 hold SHCGEN_TY_CONST, VOLATILE and
// UNSIGNED. Bits 5..7 hold the kind, and bits 3..7 the base type, which
// includes the kind. FUNCTION and VOID have the pointer kind. UNQUALIFIED_MASK
// drops const and volatile, and keeps the signedness.
#define SHCGEN_TY_CONST 0x01
#define SHCGEN_TY_VOLATILE 0x02
#define SHCGEN_TY_UNSIGNED 0x04
#define SHCGEN_TY_KIND_MASK 0xe0
#define SHCGEN_TY_INTEGER 0x00
#define SHCGEN_TY_FLOATING 0x20
#define SHCGEN_TY_POINTER 0x40
#define SHCGEN_TY_STRUCT 0x60
#define SHCGEN_TY_ARRAY 0x80
#define SHCGEN_TY_BASE_MASK 0xf8
#define SHCGEN_TY_CHAR 0x00
#define SHCGEN_TY_SHORT 0x08
#define SHCGEN_TY_INT 0x10
#define SHCGEN_TY_LONG 0x18
#define SHCGEN_TY_FUNCTION 0x48
#define SHCGEN_TY_FLOAT 0x28
#define SHCGEN_TY_DOUBLE 0x30
#define SHCGEN_TY_LONG_DOUBLE 0x38
#define SHCGEN_TY_VOID 0x50
#define SHCGEN_TY_UNQUALIFIED_MASK 0xfc

// A struct's or an array's alignment, in bits 3 and 4 of its type byte. 0 is
// byte alignment.
#define SHCGEN_AGGREGATE_ALIGN_MASK 0x18
#define SHCGEN_AGGREGATE_ALIGN_2 0x08
#define SHCGEN_AGGREGATE_ALIGN_4 0x10

// SHCGEN_ALIGN_IS_n(t): whether type t aligns to n bytes. Every floating type
// aligns to 4 here, a double included. The _FROM macros read a struct's or an
// array's alignment from width instead of t.
#define SHCGEN_ALIGN_IS_1(t)                                                   \
    (((((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||                      \
       ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) &&                      \
      ((t) & SHCGEN_AGGREGATE_ALIGN_MASK) == 0) ||                             \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_CHAR)
#define SHCGEN_ALIGN_IS_2(t) SHCGEN_ALIGN_IS_2_FROM(t, t)
#define SHCGEN_ALIGN_IS_2_FROM(t, width)                                       \
    (((((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||                      \
       ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) &&                      \
      ((width) & SHCGEN_AGGREGATE_ALIGN_MASK) == SHCGEN_AGGREGATE_ALIGN_2) ||  \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_SHORT)
#define SHCGEN_ALIGN_IS_4(t) SHCGEN_ALIGN_IS_4_FROM(t, t)
#define SHCGEN_ALIGN_IS_4_FROM(t, width)                                       \
    (((((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||                      \
       ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) &&                      \
      ((width) & SHCGEN_AGGREGATE_ALIGN_MASK) == SHCGEN_AGGREGATE_ALIGN_4) ||  \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_INT ||                           \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG ||                          \
     ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_FLOATING ||                      \
     ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER)

// Pointers and arrays take unsigned operations, with or without
// SHCGEN_TY_UNSIGNED.
#define SHCGEN_SIGNED_OPERAND(t)                                               \
    (((t) & SHCGEN_TY_UNSIGNED) == 0 &&                                        \
     ((t) & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY &&                         \
     ((t) & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_POINTER)

#define SHCGEN_UNSIGNED_OPERAND(t)                                             \
    (((t) & SHCGEN_TY_UNSIGNED) != 0 ||                                        \
     ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY ||                         \
     ((t) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER)

// The ILB reader builds the tree depth by depth. g_ilb_operand_counts[d]
// counts the children linked to the node at depth d. A count stops rising at
// SHCGEN_ILB_COUNT_MAX while children still link. An end record sets its
// list's count to -1, which closes the list.
#define SHCGEN_ILB_LEVELS 2048
#define SHCGEN_ILB_COUNT_MAX 127

// read_ilb_node's result at the end of the file, before an opcode: a
// pointer to no node. E_FILE comes as a node, and a null result means that
// allocating or attaching the node failed.
#define SHCGEN_ILB_EOF ((shcgen_node *)(-1))

// SHCMDL appends the FR0 flag, a byte, to these operators' records after
// the source position. An ID's record has it after the register number.
// The reader puts it in val3. A multiply-add whose left factor has it set
// gives that factor FR0.
#define SHCGEN_ILB_HAS_FR0_FLAG(op)                                            \
    ((op) == SHCGEN_IL_COMMA || (op) == SHCGEN_IL_ASSIGN ||                    \
     (op) == SHCGEN_IL_A_ADD || (op) == SHCGEN_IL_A_SUB ||                     \
     (op) == SHCGEN_IL_A_MUL || (op) == SHCGEN_IL_A_DIV)

// A node's op: the IL operators of ILB.
#define SHCGEN_IL_FILE 0x00
#define SHCGEN_IL_E_FILE 0x01
#define SHCGEN_IL_FUNC 0x04
#define SHCGEN_IL_ASM 0x05
#define SHCGEN_IL_BLOCK 0x08
#define SHCGEN_IL_E_BLOCK 0x09
#define SHCGEN_IL_EMPTY 0x0f
#define SHCGEN_IL_SWITCH 0x10
#define SHCGEN_IL_IF 0x12
#define SHCGEN_IL_FOR 0x14
#define SHCGEN_IL_WHILE 0x16
#define SHCGEN_IL_DO 0x17
#define SHCGEN_IL_RETURN 0x18
#define SHCGEN_IL_BREAK 0x19
#define SHCGEN_IL_CONTINUE 0x1a
#define SHCGEN_IL_GOTO 0x1b
#define SHCGEN_IL_GLABEL 0x1c
#define SHCGEN_IL_CLABEL 0x1d
#define SHCGEN_IL_DLABEL 0x1e
#define SHCGEN_IL_CAST 0x20
#define SHCGEN_IL_PLUS 0x24
#define SHCGEN_IL_MINUS 0x25
#define SHCGEN_IL_ASTER 0x28
#define SHCGEN_IL_AMPER 0x29
#define SHCGEN_IL_NOT 0x2c
#define SHCGEN_IL_CMPL 0x2d
#define SHCGEN_IL_CALL 0x30
#define SHCGEN_IL_QUALIFY 0x34
#define SHCGEN_IL_B_QUALIFY 0x35
#define SHCGEN_IL_PRI 0x38
#define SHCGEN_IL_PRD 0x39
#define SHCGEN_IL_POI 0x3c
#define SHCGEN_IL_POD 0x3d
#define SHCGEN_IL_ADD 0x40
#define SHCGEN_IL_SUB 0x41
#define SHCGEN_IL_MUL 0x44
#define SHCGEN_IL_DIV 0x46
#define SHCGEN_IL_MOD 0x47
#define SHCGEN_IL_SL 0x48
#define SHCGEN_IL_SR 0x49
#define SHCGEN_IL_B_AND 0x4c
#define SHCGEN_IL_B_XOR 0x4d
#define SHCGEN_IL_B_OR 0x4e
#define SHCGEN_IL_A_ADD 0x50
#define SHCGEN_IL_A_SUB 0x51
#define SHCGEN_IL_A_MUL 0x54
#define SHCGEN_IL_A_DIV 0x56
#define SHCGEN_IL_A_MOD 0x57
#define SHCGEN_IL_A_SL 0x58
#define SHCGEN_IL_A_SR 0x59
#define SHCGEN_IL_A_AND 0x5c
#define SHCGEN_IL_A_XOR 0x5d
#define SHCGEN_IL_A_OR 0x5e
#define SHCGEN_IL_ASSIGN 0x5f
#define SHCGEN_IL_EQ 0x60
#define SHCGEN_IL_NE 0x61
#define SHCGEN_IL_LT 0x64
#define SHCGEN_IL_LE 0x65
#define SHCGEN_IL_GT 0x66
#define SHCGEN_IL_GE 0x67
#define SHCGEN_IL_AND 0x68
#define SHCGEN_IL_OR 0x69
#define SHCGEN_IL_COMMA 0x6c
#define SHCGEN_IL_NULL 0x6f
#define SHCGEN_IL_ID 0x70
#define SHCGEN_IL_CONST 0x71
#define SHCGEN_IL_ARG 0x78
#define SHCGEN_IL_E_ARG 0x79
#define SHCGEN_IL_COND 0x7f

// A CALL's flags, in val3's low byte. With SHCGEN_CALL_LIMIT_ARGS and a
// nonzero call_param_count, the last named argument and those after it go
// on the stack. SHCMDL sets SHCGEN_CALL_TAIL_CANDIDATE, and emit_call_node
// makes the call a jump only where its own tests pass as well.
#define SHCGEN_CALL_LIMIT_ARGS 0x01
#define SHCGEN_CALL_VARIADIC 0x02
#define SHCGEN_CALL_TAIL_CANDIDATE 0x04

// A list of label terms, two to a node, that an operand adds to its disp.
// A positive term adds label n's address, and a negative one subtracts
// label -n's. Cancelling terms can leave a 0, where the SUA writer stops.
// SHCGEN_LABEL_MAX is the highest label number.
#define SHCGEN_LABEL_MAX 0x7fff
struct shcgen_label_ref {
    shcgen_label_ref *next;
    short lab0;
    short lab1;
};

// A GBR reference holds the symbol in lab0 and SHC_LABEL_GBR_BASE in lab1.
// That marker stands for minus the start of $G0. A symbol's attr places it in
// $G0 with SHCGEN_ATTR_GBR_BASE or in $G1 with SHCGEN_ATTR_GBR_BASE1. Either
// way the reference subtracts the start of $G0.

// An operand. type's low five bits hold the addressing mode, and the bits
// above them flags. base and index are registers, -1 for none. disp is a
// byte offset into memory, or an immediate's value or first word.
struct shcgen_ea {
    unsigned char type;
    signed char base;
    signed char index;
    signed char misc;
    int disp;
    shcgen_label_ref *labels; // Label terms, or a double's second word.
};

// type with another mode in its low four bits. Bit 4 stays as type has it,
// though SHC_EA_MODE_MASK reads it as part of the mode.
#define SHCGEN_EA_KEEP_HIGH_NIBBLE 0xf0
#define SHCGEN_EA_WITH_MODE(type, mode)                                        \
    ((unsigned char)(((type) & SHCGEN_EA_KEEP_HIGH_NIBBLE) | (mode)))

// The flags of an operand's type, and its modes. An operand with
// SHCGEN_EA_ADDRESS is the address it names. @(disp,Rn) with that flag
// means Rn + disp, not the memory there.
#define SHCGEN_EA_DIRECT_MEMORY 0x0d
#define SHCGEN_EA_DOUBLE_IMMEDIATE 0x0e
#define SHCGEN_EA_ADDRESS 0x40

// Register numbers: Rn is n, FRn is 0x10 + n and DRn is 0x20 + n. XDn is
// 0x50 + n, and XD14 the last.
#define SHCGEN_REG_XD14 0x5e

// FRn for lane 0 of DRn and FR(n+1) for lane 1, DRn being 16 past FRn.
#define SHCGEN_FR_IN_PAIR(dr, lane)                                            \
    ((signed char)((dr) - (SHC_REG_DR0 - SHC_REG_FR0 - (lane))))

// DRn's bits, n and n + 1, in a mask of FPRs. Shift it left 16 for a mask
// that holds the GPRs in its low half.
#define SHCGEN_DR_PAIR_BITS(reg)                                               \
    (SHCGEN_REG_BIT((reg) - (SHC_REG_DR0 - 1)) |                               \
     SHCGEN_REG_BIT((reg) - SHC_REG_DR0))

// Register r's bits in a mask that holds the GPRs in its low half and the FPRs
// in its high half, a DR as its two FRs. -1, for no register, counts as a DR
// and gives FR0's bit. The shifts by -32 and -33 give bits 0 and 31, and the
// shift left drops bit 31.
#define SHCGEN_BANK_BITS(r)                                                    \
    (((r) <= SHC_REG_FR15 && (r) >= 0)                                         \
         ? SHCGEN_REG_BIT(r)                                                   \
         : ((unsigned int)SHCGEN_DR_PAIR_BITS(r) << 16))

// The size of a double's access, after shc_backend.h's SHC_SIZE_LONG. Each is
// the shift that turns a count of accesses into bytes.
#define SHCGEN_SIZE_DOUBLE 3

// A frame slot's base register, which names no machine register.
// @(disp,SHCGEN_FRAME_BASE) is the local or parameter at disp in the frame.
#define SHCGEN_FRAME_BASE SHC_REG_FRAME

// The first displacement a frame slot can have, where g_frame_end starts. Each
// slot lies below the last. An argument's displacement is 0 or more.
#define SHCGEN_FRAME_START (-4)

// An absent label pair contributes zero for each symbol. The frame
// forms use the virtual frame base until the final stack adjustment.
// Pass stable expressions because these tests can read ea more than once.
#define SHCGEN_EA_LAB0(ea) (((ea)->labels != 0) ? (int)(ea)->labels->lab0 : 0)
#define SHCGEN_EA_LAB1(ea) (((ea)->labels != 0) ? (int)(ea)->labels->lab1 : 0)
#define SHCGEN_EA_MODE(ea) ((ea)->type & SHC_EA_MODE_MASK)
// Whether kind, an addressing mode or 0, is mode. The originals reject 0 before
// comparing kind with mode. VC4.1 and VC6 need that test. Without it, R32's
// prepare_logical_and_node has 865 bytes, not 852. In R04, 370 of its 848 bytes
// differ.
#define SHCGEN_MODE_IS(kind, mode) ((kind) != 0 && (kind) == (mode))
#define SHCGEN_EA_MODE_IS(ea, mode) SHCGEN_MODE_IS(SHCGEN_EA_MODE(ea), mode)
#define SHCGEN_EA_IS_FRAME(ea)                                                 \
    ((SHCGEN_EA_MODE(ea) == SHC_EA_INDIRECT &&                                 \
      (ea)->base == SHCGEN_FRAME_BASE) ||                                      \
     (SHCGEN_EA_MODE(ea) == SHC_EA_DISP && (ea)->base == SHCGEN_FRAME_BASE))

// Whether ea is @Rn or @(disp,Rn), which both allow a fixed offset from the
// base.
#define SHCGEN_EA_IS_BASE_RELATIVE(ea)                                         \
    (((ea)->type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||                     \
     ((ea)->type & SHC_EA_MODE_MASK) == SHC_EA_DISP)

// The second operand, or null if the list is shorter. n must exist.
#define SHCGEN_SECOND_CHILD(n) (((n)->child != 0) ? (n)->child->next : 0)

// classify_address_operand's classes of an address operand. FRAME and
// SYMBOL are a frame slot's or a symbol's address, and CONSTANT a number.
// The R0 and REG classes are an address in a register, with or without a
// displacement. MEMORY is a value read from memory, an operand without
// SHCGEN_EA_ADDRESS. R0 has classes of its own, as the one index register
// of @(R0,Rn).
#define SHCGEN_ADDR_NONE 0
#define SHCGEN_ADDR_SYMBOL 1
#define SHCGEN_ADDR_FRAME 2
#define SHCGEN_ADDR_CONSTANT 3
#define SHCGEN_ADDR_R0_DISP 4
#define SHCGEN_ADDR_REG_DISP 5
#define SHCGEN_ADDR_R0 6
#define SHCGEN_ADDR_REG 7
#define SHCGEN_ADDR_MEMORY 8

// The largest byte offset @(disp,Rn) reaches for each access size, and
// the range of ADD #imm's signed byte.
#define SHCGEN_MAX_DISP_BYTE 15
#define SHCGEN_MAX_DISP_WORD 30
#define SHCGEN_MAX_DISP_LONG 60
#define SHCGEN_MIN_ADD_IMMEDIATE (-128)
#define SHCGEN_MAX_ADD_IMMEDIATE 127

// The addressing mode of ea, or 0 when ea is null or has none.
#define SHCGEN_EA_MODE_OR_NONE(ea)                                             \
    ((ea) != 0 ? ((signed char)(ea)->type & SHC_EA_MODE_MASK) : 0)
typedef struct shcgen_reg_range shcgen_reg_range;
typedef struct shcgen_reg_content shcgen_reg_content;
typedef struct shcgen_tmpl_entry shcgen_tmpl_entry;
typedef struct shcgen_tmpl_header shcgen_tmpl_header;
typedef struct shcgen_node_desc shcgen_node_desc;

// A range of expression serials, start to end inclusive. A serial numbers
// a function's top-level expressions from 1, as g_stmt_serial counts them.
// A for loop's initializer, test and step each have one. An end of 0 leaves
// a register cache slot's last range open.
struct shcgen_reg_range {
    shcgen_reg_range *next;
    unsigned int start;
    unsigned int end;
};

// The register cache: what R0..R3, and FR0..FR3, are known to hold, slot n for
// register n. A CONSTANT slot holds the value and its own copy of the label
// list. A variable's slot holds its symx in value and its logical register's
// absolute value in u.lreg. stamp is the serial of the expression that wrote
// the slot. free_ranges lists the serials over which the register is free.
// IN_USE marks a slot the current expression has reused. R0_CANDIDATE marks R0
// holding g_r0_candidate's variable.
#define SHCGEN_CACHE_SLOTS 4
#define SHCGEN_CACHE_R0_CANDIDATE 0x20
#define SHCGEN_CACHE_CONSTANT 0x40
#define SHCGEN_CACHE_IN_USE 0x80

struct shcgen_reg_content {
    int value;
    union {
        short lreg;
        shcgen_label_ref *labels;
    } u;
    unsigned char type;
    unsigned char flags;
    unsigned char pad_0a[2];
    unsigned int stamp;
    shcgen_reg_range *free_ranges;
    shcgen_reg_range *free_ranges_tail;
};

// Whether a slot holds a value. A constant can be 0, so its flag says so. A
// variable's value is its symbol number, which never is.
#define SHCGEN_CACHE_OCCUPIED(slot)                                            \
    (((slot).flags & SHCGEN_CACHE_CONSTANT) != 0 || (slot).value != 0)

// Whether slot's label list is ea's. A slot with no list matches an ea whose
// list is absent or starts with 0. Lists compare term by term, since a slot
// holds its own copy.
#define SHCGEN_CACHE_LABELS_MATCH(slot, ea)                                    \
    (((slot).u.labels == 0 &&                                                  \
      ((ea)->labels != 0 ? (ea)->labels->lab0 : 0) == 0) ||                    \
     label_lists_equal((slot).u.labels, (ea)->labels) != 0)

// Whether slot holds the constant ea, labels included.
#define SHCGEN_CACHE_MATCHES_CONSTANT(slot, ea)                                \
    (((slot).flags & SHCGEN_CACHE_CONSTANT) != 0 &&                            \
     (slot).value == (ea)->disp && SHCGEN_CACHE_LABELS_MATCH(slot, ea))

// Whether slot holds the ID id: symx, type and lreg must all agree. number
// is id's lreg by its absolute value. The caller picks the bank by id's
// type.
#define SHCGEN_CACHE_MATCHES_VARIABLE(slot, id, number)                        \
    ((slot).u.lreg == (number) &&                                              \
     ((slot).flags & SHCGEN_CACHE_CONSTANT) == 0 &&                            \
     (slot).value == (int)(id)->symx && (slot).type == (id)->type)

// Whether a cache hit on reg cuts reg's free ranges at the slot's stamp. Only a
// hit on R0 holding the current R0 candidate keeps them. The R0_CANDIDATE flag
// can remain from an earlier candidate, so the symbol and the lreg are compared
// too.
#define SHCGEN_CACHE_TRIMS_RANGE(bank, reg, id, number)                        \
    (g_r0_candidate == 0 || (id)->symx != g_r0_candidate->symx ||              \
     (number) != g_r0_candidate->lreg || (reg) != 0 ||                         \
     ((bank)[0].flags & SHCGEN_CACHE_R0_CANDIDATE) == 0)

// The registers mask leaves free, as an int with bit 15 extended. Both
// arms give the same value, each in the form its compiler needs.
#if SHC_VC6
#define SHCGEN_AVAILABLE_REGS(mask) (~(int)(short)(mask))
#else
#define SHCGEN_AVAILABLE_REGS(mask) ((short)~(mask))
#endif

// An operand code, each of a template entry's three opnd. R10's code is
// the operand word itself, and 0 means no operand. From R26 on, the code
// indexes g_operand_desc_table, whose 32-bit words have wider fields.
// There code 0 is runtime routine 1's word, and a code whose word is 0
// means no operand. The word's fields, by bit:
//
//                        R10       R26 and later
//   role                15..13       31..26
//   source or offset    12..10       25..20
//   register slot        9..7        19..14
//   selector             6..0        13..0
//
// A FIXED operand's bits below the role index g_fixed_operands. A computed
// constant's selector says how to compute it. An address's selector holds a
// change of addressing mode in its high bits and a change of displacement
// in its low bits.

#if SHC_RELEASE == 5010
#define SHCGEN_OPERAND_DESC(code) (code)
#define SHCGEN_ROLE_MASK 0xe000
#define SHCGEN_ROLE(n) ((n) << 13)
#define SHCGEN_SOURCE_MASK 0x1c00
#define SHCGEN_SOURCE_SHIFT 10
#define SHCGEN_REG_SLOT(word) (((word) & 0x380) >> 7)
#define SHCGEN_OPERAND_INDEX_MASK 0x1fff
#define SHCGEN_SELECTOR_MASK 0x7f
#define SHCGEN_OPERAND_FPUL 0x401c
#define SHCGEN_OPERAND_LEFT_VALUE 0x8400
#define SHCGEN_OPERAND_RIGHT_VALUE 0xa400
#else
#define SHCGEN_OPERAND_DESC(code) g_operand_desc_table[code]
#define SHCGEN_ROLE_MASK 0xfc000000U
#define SHCGEN_ROLE(n) ((unsigned int)(n) << 26)
#define SHCGEN_SOURCE_MASK 0x03f00000U
#define SHCGEN_SOURCE_SHIFT 20
#define SHCGEN_REG_SLOT(word) (((word) & 0xfc000U) >> 14)
#define SHCGEN_OPERAND_INDEX_MASK 0x03ffffffU
#define SHCGEN_SELECTOR_MASK 0x3fffU
#define SHCGEN_OPERAND_FPUL 0x93
#define SHCGEN_OPERAND_NODE_VALUE 0xa8
#define SHCGEN_OPERAND_LEFT_VALUE 0xa9
#define SHCGEN_OPERAND_RIGHT_VALUE 0xaa
#endif

#define SHCGEN_ROLE_ROUTINE SHCGEN_ROLE(1)
#define SHCGEN_ROLE_FIXED SHCGEN_ROLE(2)
#define SHCGEN_ROLE_NODE SHCGEN_ROLE(3)
#define SHCGEN_ROLE_LEFT SHCGEN_ROLE(4)
#define SHCGEN_ROLE_RIGHT SHCGEN_ROLE(5)
#define SHCGEN_ROLE_EXTRA SHCGEN_ROLE(6)
#define SHCGEN_ROLE_CHILD SHCGEN_ROLE(7)

// A CHILD operand names the node's child SHCGEN_CHILD_NUMBER, counting from 1:
// its source field plus 2. The selectors PENULTIMATE and THIRD_FROM_LAST count
// back from the last child instead. An ARG list holds the arguments last
// first, then E_ARG. There they name the call's first two arguments.
#define SHCGEN_CHILD_NUMBER(word)                                              \
    ((int)(((word) & SHCGEN_SOURCE_MASK) >> SHCGEN_SOURCE_SHIFT) + 2)
#define SHCGEN_OPERAND_PENULTIMATE 0x0f
#define SHCGEN_OPERAND_THIRD_FROM_LAST 0x10

struct shcgen_tmpl_entry {
    unsigned short op;
    unsigned short flags;
    unsigned short opnd[3];
    unsigned short pad_0a;
};

// The op of the entry that ends a template's entries. No operand value
// ends them, as an R10 operand can be 0.
#define SHCGEN_TEMPLATE_END 0xff00

// In an entry's flags: one of two moves into slot registers. Where one
// move's destination is a register the other's source uses, the two slots
// swap registers.
#define SHCGEN_ENTRY_PAIR_MOVE 0x04

// shcgen_tmpl_header.flags. An EMITS_OPERANDS template evaluates its own
// children, by entries among its instructions. Without the flag, the
// children are evaluated before the template.
#define SHCGEN_TMPL_POST_UPDATE 0x01
#define SHCGEN_TMPL_NEEDS_LABELS 0x02
#define SHCGEN_TMPL_SETS_CONDITION 0x04
#define SHCGEN_TMPL_CHECK_PAIR_OVERLAP 0x08
#define SHCGEN_TMPL_DISCARD_STACK_8 0x10
#define SHCGEN_TMPL_BIT_FIELD_R2 0x20
#define SHCGEN_TMPL_EMITS_OPERANDS 0x80

// shcgen_tmpl_header.flags2. A KEEP_ flag keeps the constant at that operand
// position an immediate. It does so even where the register cache holds the
// value. PENULTIMATE is the child before the last, and the last child of an
// ARG list is E_ARG.
#define SHCGEN_TMPL_PR_DOUBLE 0x02
#define SHCGEN_TMPL_PR_SINGLE 0x04
#define SHCGEN_TMPL_FORWARD_CONSTANT_RHS 0x08
#define SHCGEN_TMPL_KEEP_PENULTIMATE_CONSTANT 0x10
#define SHCGEN_TMPL_KEEP_SECOND_CONSTANT 0x20
#define SHCGEN_TMPL_KEEP_FIRST_CONSTANT 0x40
#define SHCGEN_TMPL_NO_DEFER_POST 0x80

// A register request: the word in reg_spec and move_reg_spec. Its low nibble
// is the register of a FIXED request. For an OPERAND request it is the
// operand, as a SHCGEN_SPEC_FROM_ code. For any other kind, each bit keeps
// the register off one of R0..R3. From R31 on, a floating-point request's bits
// mean FR0..FR3. An EXCLUDE_ bit keeps it off the registers that operand
// uses.
#define SHCGEN_SPEC_LOW_MASK 0x00fU
#define SHCGEN_SPEC_FROM_LEFT 1
#define SHCGEN_SPEC_FROM_RIGHT 2
#define SHCGEN_SPEC_FROM_THIRD 3
#define SHCGEN_SPEC_FROM_FOURTH 4
#define SHCGEN_SPEC_FROM_EXTRA0 5
#define SHCGEN_SPEC_FROM_EXTRA1 6
#define SHCGEN_SPEC_EXCLUDE_FOURTH 0x010U
#define SHCGEN_SPEC_EXCLUDE_THIRD 0x020U
#define SHCGEN_SPEC_EXCLUDE_RIGHT 0x040U
#define SHCGEN_SPEC_EXCLUDE_LEFT 0x080U
#define SHCGEN_SPEC_EXCLUDE_EXTRA1 0x100U
#define SHCGEN_SPEC_EXCLUDE_EXTRA0 0x200U

// The reuse selector, in SOURCE_MASK: the operand whose base register the
// request may take. It numbers the operands as the FROM_ codes do.
#define SHCGEN_SPEC_SOURCE_MASK 0x1c00U
#define SHCGEN_SPEC_LEFT 0x0400U
#define SHCGEN_SPEC_RIGHT 0x0800U
#define SHCGEN_SPEC_THIRD 0x0c00U
#define SHCGEN_SPEC_FOURTH 0x1000U
#define SHCGEN_SPEC_EXTRA0 0x1400U
#define SHCGEN_SPEC_EXTRA1 0x1800U
#define SHCGEN_SPEC_REUSE_OPERAND 0x2000U

// With EXCLUDE_SLOTS, SLOTS says which earlier slots' registers the request
// avoids. A SLOTS of 0 means every register chosen so far. In R10, SLOTS
// holds a count n, as SHCGEN_SPEC_PREFIX(n). The request then avoids the
// first n slots. From R26 on, each of the first four slots has a bit,
// SHCGEN_SPEC_SLOT_BIT(n). SLOTS is one bit wider there. EXCLUDE_SLOTS and
// each field defined after it sit one bit higher than in R10.
// REUSE_FIXED lets the request take a FIXED operand's base as it takes a
// TEMP's. A result that takes it is FIXED too.
#if SHC_RELEASE == 5010
#define SHCGEN_SPEC_SLOTS 0x01c000U
#define SHCGEN_SPEC_PREFIX(n) ((n) << 14)
#define SHCGEN_SPEC_EXCLUDE_SLOTS 0x020000U
#define SHCGEN_SPEC_KIND_MASK 0x1c0000U
#define SHCGEN_SPEC_FIXED 0x040000U
#define SHCGEN_SPEC_OPERAND 0x080000U
#define SHCGEN_SPEC_DESCENDING 0x0c0000U
#define SHCGEN_SPEC_REUSE_FIXED 0x200000U
#define SHCGEN_SPEC_BLOCK_INDIRECT 0x400000U
#define SHCGEN_SPEC_FLOAT 0x800000U
#define SHCGEN_SPEC_FLOAT_MASK SHCGEN_SPEC_FLOAT
#else
#define SHCGEN_SPEC_SLOTS 0x003c000U
#define SHCGEN_SPEC_SLOT_BIT(n) (0x4000U << (n))
#define SHCGEN_SPEC_EXCLUDE_SLOTS 0x0040000U
#define SHCGEN_SPEC_KIND_MASK 0x0380000U
#define SHCGEN_SPEC_FIXED 0x0080000U
#define SHCGEN_SPEC_OPERAND 0x0100000U
#define SHCGEN_SPEC_DESCENDING 0x0180000U
#define SHCGEN_SPEC_REUSE_FIXED 0x0400000U
#define SHCGEN_SPEC_BLOCK_INDIRECT 0x0800000U
#define SHCGEN_SPEC_FLOAT 0x1000000U
#define SHCGEN_SPEC_FLOAT_PAIR 0x2000000U
#define SHCGEN_SPEC_FLOAT_MASK (SHCGEN_SPEC_FLOAT | SHCGEN_SPEC_FLOAT_PAIR)
#endif

// A slot's state in slot assignment: SCRATCH, REUSED from an operand, or
// RESULT. Only a RESULT slot may reuse the destination's register.
#define SHCGEN_SLOT_STATE_SCRATCH 0
#define SHCGEN_SLOT_STATE_REUSED 1
#define SHCGEN_SLOT_STATE_RESULT 2

// shcgen_tmpl_header.result: where a template leaves its value once its
// registers are assigned. SLOTn is template_regs[n]. From R26 on, SLOT3 and
// SLOT4 take 12 and 13, and FR3 moves from R10's 12 to 14.
#define SHCGEN_RESULT_NONE 0
#define SHCGEN_RESULT_LEFT 1
#define SHCGEN_RESULT_RIGHT 2
#define SHCGEN_RESULT_SLOT0 3
#define SHCGEN_RESULT_SLOT1 4
#define SHCGEN_RESULT_R0 5
#define SHCGEN_RESULT_FIELD_CONSTANT 6
#define SHCGEN_RESULT_MEMORY_R2 7
#define SHCGEN_RESULT_ADDRESS_SLOT0 8
#define SHCGEN_RESULT_MEMORY_SLOT0 9
#define SHCGEN_RESULT_SLOT2 10
#define SHCGEN_RESULT_FR0 11
#if SHC_RELEASE == 5010
#define SHCGEN_RESULT_FR3 12
#else
#define SHCGEN_RESULT_SLOT3 12
#define SHCGEN_RESULT_SLOT4 13
#define SHCGEN_RESULT_FR3 14
#endif

// shcgen_tmpl_header.push_mode: the children that go on the stack, which
// get SHCGEN_PUSH_RESULT before they are evaluated. LEFT_VALUE gives the
// left SHCGEN_FORCE_VALUE_PUSH instead. That pushes the old value of an
// assignment's or increment's target, and keeps its address for the store.
// 0 pushes neither.
#define SHCGEN_TMPL_PUSH_BOTH 1
#define SHCGEN_TMPL_PUSH_LEFT_VALUE_AND_RIGHT 2
#define SHCGEN_TMPL_PUSH_LEFT 3
#define SHCGEN_TMPL_PUSH_LEFT_VALUE 4
#define SHCGEN_TMPL_PUSH_RIGHT 5

#define SHCGEN_TEMPLATE_REG_COUNT 5
#define SHCGEN_TEMPLATE_MOVE_COUNT 4
#define SHCGEN_TRANSFER_MOVE_COUNT 2
#define SHCGEN_FORCED_PUSH_COUNT 2

struct shcgen_tmpl_header {
    unsigned char flags;
    unsigned char result;
    unsigned char flags2;
    unsigned char pad_03;
    // One request per slot, up to the first 0 or the end of the array.
    unsigned int reg_spec[SHCGEN_TEMPLATE_REG_COUNT];
    unsigned int move_reg_spec[SHCGEN_TEMPLATE_MOVE_COUNT];
    // The entry each move_reg_spec serves, or -1.
    signed char move_entry_index[SHCGEN_TEMPLATE_MOVE_COUNT];
    unsigned short pref_left;
    unsigned short pref_right;
    unsigned char push_mode; // SHCGEN_TMPL_PUSH_, or 0.
    unsigned char clobbers;
    // Where the template leaves copies of the left and the right operand's
    // values, for the register cache. Each is SHCGEN_RESULT_SLOT0, SLOT1, R0
    // or FR0, or 0 for no copy.
    unsigned char copy_left;
    unsigned char copy_right;
    unsigned char left_excluded;  // GPRs the left operand must vacate.
    unsigned char right_excluded; // GPRs the right operand must vacate.
    unsigned char pad_36[2];
    shcgen_tmpl_entry *entries;
    unsigned short fpref_left;
    unsigned short fpref_right;
    unsigned char
        fexcluded[2]; // FPR exclusions for the left and right operands.
    unsigned char fclobbers;
    unsigned char pad_43[5];
};

// The slots of cond_regs, which assign_condition_value_registers fills for the
// test of a condition. BRANCH is the GPR that the branch's records carry. On
// the GPR path, a value that the test loads goes into BRANCH too, and a double
// tested by a runtime routine has its result there, in R0. LOAD is the scratch
// of that load, or of the value's load into the FPU. A test in the FPU compares
// VALUE, the value's FR or DR, with ZERO. From R26 on, PR_TEMP is the GPR that
// a change of FPSCR.PR needs.
#define SHCGEN_COND_BRANCH 0
#define SHCGEN_COND_LOAD 1
#define SHCGEN_COND_VALUE 2
#define SHCGEN_COND_ZERO 3
#define SHCGEN_COND_PR_TEMP 4

// An FMAC's slots past its three operands. The store of a +='s sum has a slot
// in template_move_regs. The FPRSET that clears FPSCR.PR has this slot of
// template_regs and the next.
#define SHCGEN_FMAC_STORE_SLOT 3
#define SHCGEN_FMAC_FPRSET_SLOT 3

// SHCGEN_DESC_OFFSET(r26): a descriptor offset as R26 lays the record out,
// moved to the release's own. R10's record lacks the four bytes from mode_flags
// through pad_0a. cond_regs has four slots in R10 and five from R26.
// transfer_regs has four in R10 and from R03 on, and three in the releases
// between. From R03 on, pad_3f gives up the extra byte, so transfer_move_regs
// keeps its offset.
#if SHC_RELEASE == 5010
#define SHCGEN_DESC_OFFSET(r26) ((r26) - 4)
#define SHCGEN_COND_REG_COUNT 4
#define SHCGEN_TRANSFER_REG_COUNT 4
#else
#define SHCGEN_DESC_OFFSET(r26) (r26)
#define SHCGEN_COND_REG_COUNT 5
#if SHC_RELEASE >= 5103
#define SHCGEN_TRANSFER_REG_COUNT 4
#else
#define SHCGEN_TRANSFER_REG_COUNT 3
#endif
#endif

// A descriptor's usage: what the parent does with the node's result.
// DISCARD drops the value but keeps the side effects. CONDITION branches on
// it and VALUE takes it. LOCATION takes its address, as for an assignment's
// left operand, &'s operand and a call's target.
#define SHCGEN_USE_DISCARD 0
#define SHCGEN_USE_CONDITION 1
#define SHCGEN_USE_VALUE 2
#define SHCGEN_USE_LOCATION 3

// A descriptor's opnd_class: where the node's result is. TEMP is a
// temporary register, which a register request may reuse. FIXED is a
// register it reuses as freely only with SHCGEN_SPEC_REUSE_FIXED. CONSTANT
// is a value known now. OTHER is memory or a symbolic constant.
#define SHCGEN_OPND_TEMP 0
#define SHCGEN_OPND_FIXED 1
#define SHCGEN_OPND_CONSTANT 2
#define SHCGEN_OPND_OTHER 3
#define SHCGEN_OPND_CLASS_COUNT 4

// A descriptor's eval_flags. FORCE_VALUE_PUSH pushes the node's value even
// where the destination still needs its address.
#define SHCGEN_WIDE_COPY 0x01
#define SHCGEN_HAS_DEREF 0x02
#define SHCGEN_FORCE_VALUE_PUSH 0x04
#define SHCGEN_PUSH_RESULT 0x08
#define SHCGEN_BIT_FIELD_CONTEXT 0x10
#define SHCGEN_CONDITION_READY 0x20
#define SHCGEN_HAS_SIDE_EFFECTS 0x40
#define SHCGEN_RIGHT_FIRST 0x80

// A descriptor's emit_flags. SKIP_TEMPLATE emits nothing for the node
// itself. FORCE_OPERANDS still evaluates its children for their side
// effects, as a folded node needs. Either can be set without the other.
// Neither stops a move of the result, or a branch on it, after the handler.
#define SHCGEN_NO_DEFER_POST 0x01
#define SHCGEN_MOVE_AS_PARENT_TYPE 0x02
#define SHCGEN_SKIP_DEST_MOVE 0x04
#define SHCGEN_FORCE_OPERANDS 0x08
#define SHCGEN_PUSH_SAVED 0x10
#define SHCGEN_INDIRECT_RESULT 0x20
#define SHCGEN_SKIP_TEMPLATE 0x80

// A descriptor's selection_flags. HAS_NESTED_CALL and MAY_CLOBBER_R0 pass
// up to each ancestor. GBR_R0_CHECKED records that the GBR offset was
// looked for in R0, hit or miss. GBR_OFFSET_IN_R0 records that R0 holds it.
#define SHCGEN_USE_TST 0x01
#define SHCGEN_SKIP_OPTIONAL_EXT 0x02
#define SHCGEN_GBR_R0_CHECKED 0x04
#define SHCGEN_GBR_OFFSET_IN_R0 0x08
#define SHCGEN_HAS_NESTED_CALL 0x10
#define SHCGEN_MAY_CLOBBER_R0 0x20
#define SHCGEN_NO_CONST_REUSE 0x40
#define SHCGEN_FMAC_PAIR 0x80
// In a descriptor's mode_flags, set from R03 on: the node's type was volatile
// before a parent could rewrite it.
#define SHCGEN_FIELD_WAS_VOLATILE 0x08
// A node's instruction selection state, which the statement pass gives each
// node of an expression.
struct shcgen_node_desc {
    signed char usage;
    signed char opnd_class;
    unsigned char eval_flags;
    unsigned char emit_flags;
    signed char bit_offset;
    signed char bit_width;
    signed char builtin;
    unsigned char selection_flags;
#if SHC_RELEASE != 5010
    unsigned char mode_flags;
    signed char fpscr_pr;
    unsigned char pad_0a[2];
#endif
    short true_label;
    short false_label;
    unsigned short saved_regs;
    unsigned short pref_regs;
    unsigned short target_regs;
    // fbusy_regs to freused_regs below are the FPR masks of busy_regs to
    // reused_regs. busy_regs passes to the next operand. Dispatch merges
    // the other three into the parent's.
    unsigned short busy_regs;
    unsigned short temp_regs;   // Claimed for this subtree's evaluation.
    unsigned short cached_regs; // Values written into the register cache.
    unsigned short reused_regs; // Reads satisfied by the register cache.
    unsigned char pad_1e[2];
    unsigned short fpref_regs;
    unsigned short ftarget_regs;
    unsigned short fbusy_regs;
    unsigned short ftemp_regs;
    unsigned short fcached_regs;
    unsigned short freused_regs;
    // The register slots, each a register number or -1 for none. A slot
    // kind's high four bits name the array: SHCGEN_SLOT_ and the name beside
    // it. Its low four bits index the array.
    signed char template_regs[SHCGEN_TEMPLATE_REG_COUNT]; // TEMPLATE
    unsigned char pad_31;
    unsigned short need_regs;
    signed char
        template_move_regs[SHCGEN_TEMPLATE_MOVE_COUNT];     // TEMPLATE_MOVE
    signed char cond_regs[SHCGEN_COND_REG_COUNT];           // CONDITION
    signed char forced_push_regs[SHCGEN_FORCED_PUSH_COUNT]; // FORCED_PUSH
    unsigned char
        pad_3f[10 - SHCGEN_COND_REG_COUNT - SHCGEN_TRANSFER_REG_COUNT];
    signed char transfer_regs[SHCGEN_TRANSFER_REG_COUNT]; // TRANSFER
    signed char
        transfer_move_regs[SHCGEN_TRANSFER_MOVE_COUNT]; // TRANSFER_MOVE
    signed char addr_reg;                               // ADDRESS
    signed char saved_move_reg;                         // SAVED_MOVE
    int frame_top;
    int frame_low;
    shcgen_label_ref *template_labels;
    // The descriptor owns these five optional address records.
    shcgen_ea *pic_function_ea; // Symbol before PIC address materialization.
    shcgen_ea
        *addr_reg_ea; // Register holding the address for an indirect access.
    shcgen_ea *mem_ea;   // Memory addressed through the chosen base.
    shcgen_ea *saved_ea; // Original operand before a later move or spill.
    shcgen_ea *saved_reg_ea; // Register or frame slot for the saved value.
    shcgen_ea value;
    shcgen_ea dest;
    shcgen_tmpl_header *tmpl;
};

// SHCGEN_EMIT_FLAGS(desc): emit_flags as an lvalue. VC6 builds the originals'
// planning code only where it reads them as a signed char.
#if SHC_VC6
#define SHCGEN_EMIT_FLAGS(desc) (*(signed char *)&(desc)->emit_flags)
#else
#define SHCGEN_EMIT_FLAGS(desc) ((desc)->emit_flags)
#endif

// Start d's operand from src, its parent's descriptor or the preceding
// operand's. d takes busy_regs, fbusy_regs and frame_top, and of the
// selection flags only SHCGEN_NO_CONST_REUSE. Pass descriptors without side
// effects, since each is read more than once.
#define SHCGEN_BEGIN_OPERAND(d, src)                                           \
    {                                                                          \
        (d)->busy_regs = (src)->busy_regs;                                     \
        (d)->fbusy_regs = (src)->fbusy_regs;                                   \
        (d)->frame_top = (src)->frame_top;                                     \
        (d)->selection_flags |=                                                \
            (unsigned char)((src)->selection_flags & SHCGEN_NO_CONST_REUSE);   \
    }

// SHCGEN_BEGIN_OPERAND, and src's preferred registers too when d prefers
// none in either bank. Children that each begin from the parent share its
// frame top, and so can share frame space.
#define SHCGEN_BEGIN_SIBLING(d, src)                                           \
    {                                                                          \
        SHCGEN_BEGIN_OPERAND(d, src);                                          \
        if ((d)->pref_regs == 0 && (d)->fpref_regs == 0) {                     \
            (d)->pref_regs = (src)->pref_regs;                                 \
            (d)->fpref_regs = (src)->fpref_regs;                               \
        }                                                                      \
    }

// Give d the busy registers of src, the operand whose result d takes over.
// bits is d's emit flags, and cls src's class. When cls is CONSTANT, bits
// gets SHCGEN_FORCE_OPERANDS, so the children are still evaluated. It gets
// SHCGEN_SKIP_TEMPLATE too when d has no template to emit.
// SHCGEN_INHERIT_OPERAND also takes src's frame top.
//
// Pass descriptors without side effects. These are bare blocks, as a
// do-while wrapper changes VC4's branches. A use followed by else needs
// braces around it.
#define SHCGEN_INHERIT_REGS(d, src, cls, bits)                                 \
    {                                                                          \
        if ((cls) == SHCGEN_OPND_CONSTANT) {                                   \
            (bits) |= SHCGEN_FORCE_OPERANDS;                                   \
            if ((d)->tmpl == 0) {                                              \
                (bits) |= SHCGEN_SKIP_TEMPLATE;                                \
            }                                                                  \
        }                                                                      \
        (d)->busy_regs = (src)->busy_regs;                                     \
        (d)->fbusy_regs = (src)->fbusy_regs;                                   \
    }

#define SHCGEN_INHERIT_OPERAND(d, src)                                         \
    {                                                                          \
        SHCGEN_INHERIT_REGS(d, src, (src)->opnd_class, (d)->emit_flags);       \
        (d)->frame_top = (src)->frame_top;                                     \
    }

#define SHCGEN_INHERIT_OPERAND_SIGNED_FLAGS(d, src)                            \
    {                                                                          \
        SHCGEN_INHERIT_REGS(d, src, (src)->opnd_class, SHCGEN_EMIT_FLAGS(d));  \
        (d)->frame_top = (src)->frame_top;                                     \
    }

// The operand that holds d's result, and the one that holds its saved
// copy. Each is borrowed: an operand d owns, or g_ea_pop. Each macro reads
// its arguments more than once.
#define SHCGEN_RESULT_EA(d) SHCGEN_RESULT_FROM(d, (d)->mem_ea)
#define SHCGEN_SAVED_EA(d) SHCGEN_SAVED_FROM(d, (d)->saved_reg_ea)

// Whether d's result is a label alone: disp 0, and a first label pair
// holding only lab0. Such a callee can name a builtin, which the call
// emitter and the register recorder test for.
#define SHCGEN_SINGLE_CALL_LABEL(d)                                            \
    (SHCGEN_RESULT_EA(d)->disp == 0 && SHCGEN_RESULT_EA(d)->labels != 0 &&     \
     SHCGEN_RESULT_EA(d)->labels->lab1 == 0)

// SHCGEN_RESULT_FROM(d, mem) gives mem if it has a mode. Next it tries d's
// dest, if that has a mode, then g_ea_pop, if d's result was pushed. Last comes
// d's value. mem wins even when its base is the destination's register.
// SHCGEN_SELECT_RESULT takes mem's mode too, for a caller that has it
// already.
#define SHCGEN_RESULT_FROM(d, mem)                                             \
    SHCGEN_SELECT_RESULT(d, mem, SHCGEN_EA_MODE_OR_NONE(mem))
#define SHCGEN_SELECT_RESULT(d, mem, mode)                                     \
    ((mode) != 0                                   ? (mem)                     \
     : ((d)->dest.type & SHC_EA_MODE_MASK) != 0    ? &(d)->dest                \
     : ((d)->eval_flags & SHCGEN_PUSH_RESULT) != 0 ? &g_ea_pop                 \
                                                   : &(d)->value)

// SHCGEN_SAVED_FROM(d, saved) gives saved if it has a mode. Next comes
// g_ea_pop, if SHCGEN_PUSH_SAVED pushed the copy. Last comes d's saved_ea,
// which can be null. A template operand's source 3 reads this, as its source
// 1 reads SHCGEN_RESULT_EA.
#define SHCGEN_SAVED_FROM(d, saved)                                            \
    (SHCGEN_EA_MODE_OR_NONE(saved) != 0           ? (saved)                    \
     : ((d)->emit_flags & SHCGEN_PUSH_SAVED) != 0 ? &g_ea_pop                  \
                                                  : (d)->saved_ea)

#endif // SHCGEN_NODE_H
