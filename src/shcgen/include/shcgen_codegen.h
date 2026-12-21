// The numbers and records that planning and emission share: the operations of
// the templates, the runtime routines' labels, the kinds of the register slots,
// and the PSD record. shc_backend.h has the registers, addressing modes and
// opcodes that SHCPEP and SHCASM read too.
#ifndef SHCGEN_CODEGEN_H
#define SHCGEN_CODEGEN_H

#include "shcgen_symbol.h"

// The absolute value of a symbol or logical register index. VC6 builds the
// originals of R04 and later only from a sign test. It reads index twice, so
// pass no side effect.
#if SHC_VC6
#define SHCGEN_ABS_INDEX(index) ((index) < 0 ? -(index) : (index))
#else
#define SHCGEN_ABS_INDEX abs
#endif

// SHCGEN_SIGNED_REG_MASK reads mask through a signed short. VC4 and VC6
// need that where a variable's register bits are cleared. From R04 on, VC6
// needs it for the FPRs a call clobbers too. The masks' types stay unsigned.
#define SHCGEN_SIGNED_REG_MASK(mask) (*(short *)&(mask))
#if SHC_VC6
#define SHCGEN_CALL_FPR_MASK(mask) SHCGEN_SIGNED_REG_MASK(mask)
#else
#define SHCGEN_CALL_FPR_MASK(mask) (mask)
#endif

// A constant shift's kind, as emit_constant_shift_steps takes it.
#define SHCGEN_SHIFT_ARITH_RIGHT 0
#define SHCGEN_SHIFT_LOGICAL_RIGHT 1
#define SHCGEN_SHIFT_LEFT 2

// Transfer kinds. For AUTO, select_transfer_template infers the kind from
// the two operands. A forced transfer names one of the other six.
#define SHCGEN_TRANSFER_AUTO 0
#define SHCGEN_TRANSFER_LOAD 1
#define SHCGEN_TRANSFER_STORE 2
#define SHCGEN_TRANSFER_LOAD_ADDRESS 3
#define SHCGEN_TRANSFER_PUSH_ADDRESS 4
#define SHCGEN_TRANSFER_MOVE 5
#define SHCGEN_TRANSFER_PUSH 6

// Groups of a node's registers, which load_slot_register_operands makes
// template operands from position 2 on. TRANSFER adds two move registers.
#define SHCGEN_REGS_TRANSFER 1
#define SHCGEN_REGS_FORCED_PUSH 2
#define SHCGEN_REGS_SAVED_MOVE 3
#define SHCGEN_REGS_ADDRESS 4

// A slot kind: a register group in the high four bits, an index in the
// low four. Only TEMPLATE and TRANSFER have a _MOVE group, for moves.
#define SHCGEN_SLOT_GROUP_MASK 0xf0
#define SHCGEN_SLOT_INDEX_MASK 0x0f
#define SHCGEN_SLOT_TEMPLATE 0x10
#define SHCGEN_SLOT_TEMPLATE_MOVE 0x20
#define SHCGEN_SLOT_TRANSFER 0x30
#define SHCGEN_SLOT_TRANSFER_MOVE 0x40
#define SHCGEN_SLOT_ADDRESS 0x50
#define SHCGEN_SLOT_FORCED_PUSH 0x60
#define SHCGEN_SLOT_SAVED_MOVE 0x70
#define SHCGEN_SLOT_CONDITION 0x80

#define SHCGEN_MOVE_SLOT_OFFSET 0x10

// Template entry flags. A paired move also uses SHCGEN_ENTRY_PAIR_MOVE
// in shcgen_node.h. SWAP_IF_R0 exchanges the first two operands if the
// first has base R0. STACK_DELTA adds the first displacement to g_sptravel.
// The last four flags restrict when an entry runs. SKIP_FULL_FIELD excludes
// 32-bit fields. FOR_VALUE and FOR_LOCATION together accept either use.
#define SHCGEN_ENTRY_OPTIONAL_EXT 0x01
#define SHCGEN_ENTRY_SWAP_IF_R0 0x02
#define SHCGEN_ENTRY_STACK_DELTA 0x08
#define SHCGEN_ENTRY_UNSIGNED_ONLY 0x10
#define SHCGEN_ENTRY_SKIP_FULL_FIELD 0x20
#define SHCGEN_ENTRY_FOR_VALUE 0x40
#define SHCGEN_ENTRY_FOR_LOCATION 0x80

// An R26 template operation's number in this release. From R31 on, the
// operations 0x2a00 to 0x3a00 sit 0x100 lower, and 0x4100 to 0x4400 sit
// 0x700 lower. Apply it only to numbers in those two ranges.
#if SHC_RELEASE >= 5031
#define SHCGEN_TEMPLATE_OP(op) ((op) - ((op) >= 0x4100 ? 0x700 : 0x100))
#else
#define SHCGEN_TEMPLATE_OP(op) (op)
#endif

// The operations of a template's entries that name no PSD opcode, which
// emit_template_record_sequence_for_node expands. Each is a number from 1 up
// times 0x100, so none is an opcode.
//
// resolve_macro_psd_op turns the BITWISE, EXTEND_, MULTIPLY, VARIABLE_SHIFT,
// COMPARE and NEGATE_OR_COMPLEMENT ones into one PSD instruction and its size.
// A MOV_ or a MOV_LOC_ one is a MOV or a MOV_LOC of its width. A CONTINUATION
// after a macro's entry carries up to two more of the macro's operands, in
// opnd[0] and opnd[1].
#define SHCGEN_MACRO_PUSH_DOUBLE_ONE 0x0100
#define SHCGEN_MACRO_BITWISE 0x0200
#define SHCGEN_MACRO_EXTEND_CAST 0x0300
#define SHCGEN_MACRO_MULTIPLY 0x0400
#define SHCGEN_MACRO_NEGATE_OR_COMPLEMENT 0x0500
#define SHCGEN_MACRO_COMPARE 0x0600
#define SHCGEN_MACRO_COMPARE_ZERO 0x0700
#define SHCGEN_MACRO_COMPARE_ZERO_REVERSED 0x0800
#define SHCGEN_MACRO_SHIFT_LEFT_CONSTANT 0x0900
#define SHCGEN_MACRO_EVAL_FIRST 0x0a00
#define SHCGEN_MACRO_EVAL_SECOND 0x0b00
#define SHCGEN_MACRO_LOAD_REGISTER 0x0c00
#define SHCGEN_MACRO_LOAD_ADDRESS 0x0d00
#define SHCGEN_MACRO_PUSH_ADDRESS 0x0e00
#define SHCGEN_MACRO_STORE_REGISTER 0x0f00
#define SHCGEN_MACRO_MOVT_RESULT 0x1000
#define SHCGEN_MACRO_SHIFT_RIGHT_CONSTANT 0x1100
#define SHCGEN_MACRO_MOV_BYTE 0x1200
#define SHCGEN_MACRO_MOV_WORD 0x1300
#define SHCGEN_MACRO_MOV_LONG 0x1400
#define SHCGEN_MACRO_PUSH 0x1500
#define SHCGEN_MACRO_EXTEND_LEFT 0x1600
#define SHCGEN_MACRO_EXTEND_RESULT 0x1700
#define SHCGEN_MACRO_MOV_LOC_BYTE 0x1800
#define SHCGEN_MACRO_MOV_LOC_WORD 0x1900
#define SHCGEN_MACRO_MOV_LOC_LONG 0x1a00
#define SHCGEN_MACRO_PUSH_RESULT_ADDRESS 0x1b00
#define SHCGEN_MACRO_STORE_POINTER 0x1c00
#define SHCGEN_MACRO_SCALE_MAC_COUNT 0x1d00
#define SHCGEN_MACRO_UNROLL_MAC 0x1e00
#define SHCGEN_MACRO_MOVE_TRAP_ARGS 0x1f00
#define SHCGEN_MACRO_SHIFT_R0_BY_ROTATION 0x2000
#define SHCGEN_MACRO_MULTIPLY_CONSTANT 0x2100
#define SHCGEN_MACRO_CONTINUATION 0x2200
#define SHCGEN_MACRO_VARIABLE_SHIFT 0x2300
#define SHCGEN_MACRO_COPY_BLOCK 0x2400
#define SHCGEN_MACRO_COPY_PREFIX 0x2500
#define SHCGEN_MACRO_COPY_REMAINDER 0x2600
#define SHCGEN_MACRO_LOAD_ALIGNED 0x2700
#define SHCGEN_MACRO_STORE_ALIGNED 0x2800
#define SHCGEN_MACRO_COPY_ALIGNED_WORDS SHCGEN_TEMPLATE_OP(0x2a00)
#define SHCGEN_MACRO_LOAD_LONG SHCGEN_TEMPLATE_OP(0x2b00)
#define SHCGEN_MACRO_COPY_STRING_LITERAL SHCGEN_TEMPLATE_OP(0x2c00)
#define SHCGEN_MACRO_ADD_CONSTANT_MINUS_ONE SHCGEN_TEMPLATE_OP(0x2d00)
#define SHCGEN_MACRO_SHAD_RIGHT_CONSTANT SHCGEN_TEMPLATE_OP(0x2e00)
#define SHCGEN_MACRO_STORE_BIT_BYTE SHCGEN_TEMPLATE_OP(0x2f00)
#define SHCGEN_MACRO_STORE_BIT_WORD SHCGEN_TEMPLATE_OP(0x3000)
#define SHCGEN_MACRO_STORE_BIT_LONG SHCGEN_TEMPLATE_OP(0x3100)
#define SHCGEN_MACRO_FLOAT_ARITH SHCGEN_TEMPLATE_OP(0x3200)
#define SHCGEN_MACRO_UNSIGNED_TO_FLOAT SHCGEN_TEMPLATE_OP(0x3300)
#define SHCGEN_MACRO_FLOAT_TO_UNSIGNED SHCGEN_TEMPLATE_OP(0x3400)
#define SHCGEN_MACRO_FLOAT_REVERSE_ADD_SUB SHCGEN_TEMPLATE_OP(0x3500)
#define SHCGEN_MACRO_FLOAT_COMPARE SHCGEN_TEMPLATE_OP(0x3600)
#define SHCGEN_MACRO_FABS_OR_FSQRT SHCGEN_TEMPLATE_OP(0x3700)

// R10 and the later releases part here. R10's FMOV_DR moves a DR pair, and its
// FMOV_XD an XD pair. With SHCGEN_R10_SPLIT_FMOV set, each move takes two
// single FMOVs. From R26 on, STORE_DR_PAIR and LOAD_DR_PAIR always take two.
// FPRSET_SINGLE and FPRSET_DOUBLE emit the FPRSET that sets FPSCR.PR for that
// precision.
#if SHC_RELEASE == 5010
#define SHCGEN_MACRO_R10_FMOV_DR 0x3800
#define SHCGEN_MACRO_R10_FSCHG_IF_SPLIT 0x3900
#define SHCGEN_MACRO_R10_FSCHG_IF_PAIRED 0x3a00
#define SHCGEN_MACRO_R10_FRCHG_IF_SPLIT 0x4100
#define SHCGEN_MACRO_R10_FMOV_XD 0x4200
#define SHCGEN_R10_SPLIT_FMOV 0x80
#else
#define SHCGEN_MACRO_FPRSET_SINGLE SHCGEN_TEMPLATE_OP(0x3800)
#define SHCGEN_MACRO_FPRSET_DOUBLE SHCGEN_TEMPLATE_OP(0x3900)
#define SHCGEN_MACRO_STORE_DR_PAIR SHCGEN_TEMPLATE_OP(0x3a00)
#define SHCGEN_MACRO_LOAD_DR_PAIR SHCGEN_TEMPLATE_OP(0x4100)
#define SHCGEN_MACRO_EXTEND_NARROW_RESULT SHCGEN_TEMPLATE_OP(0x4200)
#define SHCGEN_MACRO_UNSIGNED_TO_DOUBLE SHCGEN_TEMPLATE_OP(0x4300)
#define SHCGEN_MACRO_DOUBLE_TO_UNSIGNED SHCGEN_TEMPLATE_OP(0x4400)
#endif
// These numbers are R03's own, which SHCGEN_TEMPLATE_OP doesn't move.
#if SHC_RELEASE >= 5103
#define SHCGEN_MACRO_LOW_MASK_AND 0x3e00
#define SHCGEN_MACRO_LOW_MASK_MOVE 0x3f00
#define SHCGEN_MACRO_SIGNED_SHIFT_SEQUENCE 0x4000
#endif

// No entry's operation: a move whose kind plan_operand_transfer settles by its
// two operands.
#define SHCGEN_MACRO_MOVE 5

// The operand code for no operand in a continuation. R10's code is the
// operand word itself, where 0 is none. From R26 on, the code indexes
// g_operand_desc_table. Its entry 0 names a routine, and its entry 0xfa
// holds the word 0.
#if SHC_RELEASE == 5010
#define SHCGEN_EMPTY_OPERAND 0
#else
#define SHCGEN_EMPTY_OPERAND 0xfa
#endif

// From R31 on, these codes name the left and right values, extra operand 0
// and node's value. Other codes name the same operands with the same
// descriptor words. Only these four keep a double immediate whole. Any
// other code makes a double immediate an immediate of its first word.
#define SHCGEN_DOUBLE_LEFT_VALUE 0x108
#define SHCGEN_DOUBLE_RIGHT_VALUE 0x109
#define SHCGEN_DOUBLE_EXTRA_0 0x10a
#define SHCGEN_DOUBLE_NODE_VALUE 0x10b

// Whether entry copies the value tag: a load names it first, a store second.
#define SHCGEN_COPIES_VALUE(entry, tag)                                        \
    (((entry)->op == SHCGEN_MACRO_LOAD_REGISTER &&                             \
      (entry)->opnd[0] == (tag)) ||                                            \
     ((entry)->op == SHCGEN_MACRO_STORE_REGISTER &&                            \
      (entry)->opnd[1] == (tag)) ||                                            \
     ((entry)->op == SHCGEN_MACRO_LOAD_ALIGNED &&                              \
      (entry)->opnd[0] == (tag)) ||                                            \
     ((entry)->op == SHCGEN_MACRO_STORE_ALIGNED &&                             \
      (entry)->opnd[1] == (tag)) ||                                            \
     ((entry)->op == SHCGEN_MACRO_LOAD_LONG && (entry)->opnd[0] == (tag)) ||   \
     ((entry)->op == SHCGEN_MACRO_STORE_POINTER && (entry)->opnd[1] == (tag)))

typedef struct shcgen_reg_content_saved_entry shcgen_reg_content_saved_entry;
typedef struct shcgen_reg_content_save shcgen_reg_content_save;
typedef struct shcgen_lreg_entry shcgen_lreg_entry;
typedef struct shcgen_deref_count shcgen_deref_count;
typedef struct shcgen_switch_case shcgen_switch_case;
typedef struct shcgen_fpscr_save shcgen_fpscr_save;
typedef struct shcgen_psd shcgen_psd;

// A snapshot of the register cache, each entry a shcgen_reg_content up to
// its free ranges. Saving and restoring both copy the labels, so a branch
// can restore the same snapshot more than once.
struct shcgen_reg_content_saved_entry {
    int value;
    union {
        short lreg;
        shcgen_label_ref *labels;
    } u;
    unsigned char type;
    unsigned char flags;
    unsigned char pad_0a[2];
    unsigned int stamp;
};

struct shcgen_reg_content_save {
    shcgen_reg_content_save *prev;
    shcgen_reg_content_saved_entry entry[SHCGEN_CACHE_SLOTS];
};

// A REG entry: logical register lreg and the register SHCMDL gave it.
struct shcgen_lreg_entry {
    short lreg; // Zero ends the function's REG table.
    short reg;  // Equal negative numbers share a frame slot.
    unsigned char type;
    unsigned char flags;
    unsigned short count;
    short *symbols; // count SYM numbers, without SHCGEN_SYMBOL_BIAS. Freed at
                    //                        the next REG read.
    unsigned int live_length; // Expressions the merged live_ranges cover.
    shcgen_reg_range *live_ranges;
    struct shcgen_serial_block *r0_serials;
    shcgen_ea storage;
};

struct shcgen_deref_count {
    short symx;
    short lreg;
    unsigned char count;
    unsigned char pad_05[3];
};

struct shcgen_switch_case {
    int value;
    short label;
    short pad_06;
};

struct shcgen_fpscr_save {
    shcgen_fpscr_save *prev;
    signed char fpscr_pr;
    unsigned char pad_05[3];
};

// A PSD record's operand: an address record or a scalar, as its op
// decides. A scalar keeps its width where a native pointer has eight.
union shcgen_psd_operand {
    struct shcgen_ea *operand;
    unsigned char state;
    int value;
    int body_offset; // ASM's first: a byte offset in .asl.
    int asm_size;    // ASM's second: the size in bytes, or 0 if unknown.
    short label;
};
// A PSD record as SHCGEN fills it in and writes it to .sua.
struct shcgen_psd {
    unsigned char op, flg;
    unsigned char misc;
    signed char tmp;
    SHCGEN_R03_FIELD(unsigned int field_04;) // Never set.
    int sptravel;
    unsigned int serial;
    short filno;
    unsigned short linno;
    union shcgen_psd_operand first;
    union shcgen_psd_operand second;
};

// Bits of a record's flg, beside the operands' size and SHC_EA_VOLATILE.
// NESTED_STACK_RELEASE marks for SHCPEP the release of a call's stack where the
// call is another's operand, a push is pending or the result stays there. An
// instruction in a delay slot adds no word to some size estimates.
#define SHCGEN_NESTED_STACK_RELEASE 0x20
#define SHCGEN_IN_DELAY_SLOT 0x40

// Bits of a record's misc. POST_UPDATE marks a post-increment or post-decrement
// whose value nothing uses, so that SHCPEP can defer it. A MOV_LOC loads
// without STORE, and UNSIGNED is its operand's type. A MOVI with ZERO_EXTEND
// extends with zeros. SHCPEP may turn a CALL with TAIL_CALL into its function's
// epilogue and a jump. The epilogue can restore R8 to R14, so a call through
// one of those never has the bit.
#define SHCGEN_POST_UPDATE 0x20
#define SHCGEN_MOV_LOC_UNSIGNED 0x40
#define SHCGEN_MOV_LOC_STORE 0x80
#define SHCGEN_ZERO_EXTEND 0x40
#define SHCGEN_TAIL_CALL 0x80

// VC6 tests the high flags in the full word of -extra=asm.
#define SHCGEN_ASM_FLAGS_LO(req) ((req)->extra_assembler.bytes.lo)
#if SHC_VC6
#define SHCGEN_ASM_FLAGS_HI(req) ((req)->extra_assembler.mask >> 8)
#else
#define SHCGEN_ASM_FLAGS_HI(req) ((req)->extra_assembler.bytes.hi)
#endif
// High-byte options reserve one additional instruction outside a
// delay slot. R10 also expands floating arithmetic under a low-byte flag.
#define SHCGEN_ASM_PAD_SHIFT 0x02
#define SHCGEN_ASM_PAD_MOV_R0 0x04
#define SHCGEN_ASM_EXPAND_FLOAT_OPS 0x40
// In the high byte, from R26 on: SHCASM pads a literal pool to align both its
// ends to 32 bytes.
#define SHCGEN_ASM_ALIGN32 0x08
// In the high byte, from R01 on: SHCASM builds 16-bit immediates, not
// literals.
#define SHCGEN_ASM_BUILD_IMMEDIATE 0x10

// CALL operand codes, by which make_call_routine_operand picks a runtime
// routine from the node.
#if SHC_RELEASE == 5010
#define SHCGEN_ROUTINE_FIRST 0xb5
#else
#define SHCGEN_ROUTINE_FIRST 0xfe
#endif
#define SHCGEN_ROUTINE_ARITHMETIC SHCGEN_ROUTINE_FIRST
#define SHCGEN_ROUTINE_LEFT_TO_RESULT (SHCGEN_ROUTINE_FIRST + 1)
#define SHCGEN_ROUTINE_RIGHT_TO_LEFT (SHCGEN_ROUTINE_FIRST + 2)
#define SHCGEN_ROUTINE_BIT_FIELD_STORE (SHCGEN_ROUTINE_FIRST + 3)
#define SHCGEN_ROUTINE_BIT_FIELD_EXTRACT (SHCGEN_ROUTINE_FIRST + 4)
#define SHCGEN_ROUTINE_COPY (SHCGEN_ROUTINE_FIRST + 5)
#define SHCGEN_ROUTINE_LEFT_TO_RIGHT (SHCGEN_ROUTINE_FIRST + 6)
#define SHCGEN_ROUTINE_SHIFT (SHCGEN_ROUTINE_FIRST + 7)

// The runtime routines' labels, each after its routine: label n is
// g_runtime_routine_names[n - 1], so 1 is _divbs. In the names, b, w and l are
// an operand's 8, 16 and 32 bits, and the s or u after them its signedness.
// After any other operation, s and d are single and double precision, and an r
// after d takes the operands in reverse order. In a conversion, i is a signed
// integer and u an unsigned one.
#define SHCGEN_RT_DIVBS 0x01
#define SHCGEN_RT_DIVWS 0x02
#define SHCGEN_RT_DIVLS 0x03
#define SHCGEN_RT_DIVBU 0x04
#define SHCGEN_RT_DIVWU 0x05
#define SHCGEN_RT_DIVLU 0x06
#define SHCGEN_RT_MODBS 0x07
#define SHCGEN_RT_MODWS 0x08
#define SHCGEN_RT_MODLS 0x09
#define SHCGEN_RT_MODBU 0x0a
#define SHCGEN_RT_MODWU 0x0b
#define SHCGEN_RT_MODLU 0x0c
#define SHCGEN_RT_MULI 0x0d
#define SHCGEN_RT_SFTL 0x0e
#define SHCGEN_RT_SFTRL 0x0f
#define SHCGEN_RT_SFTRA 0x10
#define SHCGEN_RT_QUICK_MVN 0x11
#define SHCGEN_RT_SLOW_MVN 0x12
#define SHCGEN_RT_BFXBS 0x13
#define SHCGEN_RT_BFXWS 0x14
#define SHCGEN_RT_BFXLS 0x15
#define SHCGEN_RT_BFXBU 0x16
#define SHCGEN_RT_BFXWU 0x17
#define SHCGEN_RT_BFXLU 0x18
#define SHCGEN_RT_BFSBS 0x19
#define SHCGEN_RT_BFSWS 0x1a
#define SHCGEN_RT_BFSLS 0x1b
#define SHCGEN_RT_BFSBU 0x1c
#define SHCGEN_RT_BFSWU 0x1d
#define SHCGEN_RT_BFSLU 0x1e
#define SHCGEN_RT_ADDS 0x1f
#define SHCGEN_RT_ADDD 0x20
#define SHCGEN_RT_SUBS 0x23
#define SHCGEN_RT_SUBD 0x24
#define SHCGEN_RT_SUBDR 0x25
#define SHCGEN_RT_MULS 0x28
#define SHCGEN_RT_MULD 0x29
#define SHCGEN_RT_DIVS 0x2a
#define SHCGEN_RT_DIVD 0x2b
#define SHCGEN_RT_DIVDR 0x2c
#define SHCGEN_RT_STOI 0x31
#define SHCGEN_RT_DTOI 0x32
#define SHCGEN_RT_STOU 0x33
#define SHCGEN_RT_DTOU 0x34
#define SHCGEN_RT_ITOS 0x35
#define SHCGEN_RT_ITOD 0x36
#define SHCGEN_RT_UTOS 0x37
#define SHCGEN_RT_UTOD 0x38
#define SHCGEN_RT_EQS 0x3b
#define SHCGEN_RT_EQD 0x3c
#define SHCGEN_RT_NES 0x3d
#define SHCGEN_RT_NED 0x3e
#define SHCGEN_RT_GTS 0x3f
#define SHCGEN_RT_GTD 0x40
#define SHCGEN_RT_LTS 0x41
#define SHCGEN_RT_LTD 0x42
#define SHCGEN_RT_GES 0x43
#define SHCGEN_RT_GED 0x44
#define SHCGEN_RT_LES 0x45
#define SHCGEN_RT_LED 0x46
#define SHCGEN_RT_QUICK_STRCPY 0x47
#define SHCGEN_RT_SLOW_STRCPY 0x48
#define SHCGEN_RT_QUICK_STRCMP1 0x49
#define SHCGEN_RT_SLOW_STRCMP1 0x4a
#define SHCGEN_RT_STA_SFTL0 0x4b
#define SHCGEN_RT_STA_SFTRL0 0x6b
#define SHCGEN_RT_STA_SFTRA0 0x8b
#define SHCGEN_RT_DIVLSP 0xab
#define SHCGEN_RT_DIVLSPNM 0xac
#define SHCGEN_RT_MODLSP 0xad
#define SHCGEN_RT_MODLSPNM 0xae
#define SHCGEN_RT_QUICK_EVN_MVN 0xaf
#define SHCGEN_RT_QUICK_ODD_MVN 0xb0

// Symbol and label numbers start past this many reserved entries.
#if SHC_RELEASE == 5010
#define SHCGEN_SYMBOL_BIAS 0xb4
#else
#define SHCGEN_SYMBOL_BIAS 0xb6
#endif

// shcgen_lreg_entry's flags. An argument register moves only to R0, and
// only for an R0 candidate. SHCPEP copies a PARAMETER moved so on entry.
#define SHCGEN_LREG_PARAMETER 0x40
#define SHCGEN_LREG_R0_CANDIDATE 0x80

#define SHCGEN_INDIRECT_DOUBLE(n)                                              \
    (!SHCGEN_DOUBLE_IN_REGS(g_request) &&                                      \
     ((n)->type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE)

// R0-R3 and FR0-FR3, the cache registers that paths may leave differing.
#define SHCGEN_BRANCH_CLOBBERS 0x000f000fU

// The precision that g_fpscr_pr says FPSCR.PR selects: single, double, or
// either where paths disagree.
#define SHCGEN_FPSCR_PR_SINGLE 0
#define SHCGEN_FPSCR_PR_DOUBLE 1
#define SHCGEN_FPSCR_PR_UNKNOWN 2

// At a && or || exit, FPSCR.PR is known only where both paths agree. VC6 builds
// the originals of R04 and later only with the two compared the other way.
#if SHC_VC6
#define SHCGEN_PR_DIFFERS(left, right) ((left)->fpscr_pr != (right)->fpscr_pr)
#else
#define SHCGEN_PR_DIFFERS(left, right) ((right)->fpscr_pr != (left)->fpscr_pr)
#endif

// Register remapping uses R0-R3 and FR0-FR3, the first four of each bank.
#define SHCGEN_REMAP_REG_COUNT SHCGEN_CACHE_SLOTS
#define SHCGEN_REMAP_REG_MASK 0x0f

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_reg_range, 0x0c);
SHC_STATIC_ASSERT_SIZEOF(shcgen_reg_content, 0x18);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_reg_content, flags, 0x09);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_reg_content, stamp, 0x0c);
SHC_STATIC_ASSERT_SIZEOF(shcgen_reg_content_saved_entry, 0x10);
SHC_STATIC_ASSERT_SIZEOF(shcgen_reg_content_save, 0x44);
SHC_STATIC_ASSERT(sizeof(shcgen_lreg_entry) == 0x24 &&
                      SHC_OFFSETOF(shcgen_lreg_entry, storage) == 0x18,
                  lreg_layout);
SHC_STATIC_ASSERT_SIZEOF(shcgen_tmpl_entry, 0x0c);
SHC_STATIC_ASSERT_SIZEOF(shcgen_tmpl_header, 0x48);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_tmpl_header, pref_left, 0x2c);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_tmpl_header, push_mode, 0x30);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_tmpl_header, entries, 0x38);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_tmpl_header, fpref_left, 0x3c);
SHC_STATIC_ASSERT_SIZEOF(shcgen_node_desc, SHCGEN_DESC_OFFSET(0x84));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, pref_regs,
                           SHCGEN_DESC_OFFSET(0x12));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, busy_regs,
                           SHCGEN_DESC_OFFSET(0x16));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, fpref_regs,
                           SHCGEN_DESC_OFFSET(0x20));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, fcached_regs,
                           SHCGEN_DESC_OFFSET(0x28));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, transfer_regs,
                           SHCGEN_DESC_OFFSET(0x44) -
                               SHCGEN_TRANSFER_REG_COUNT);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, frame_top,
                           SHCGEN_DESC_OFFSET(0x48));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, template_labels,
                           SHCGEN_DESC_OFFSET(0x50));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, mem_ea, SHCGEN_DESC_OFFSET(0x5c));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, value, SHCGEN_DESC_OFFSET(0x68));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, dest, SHCGEN_DESC_OFFSET(0x74));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_node_desc, tmpl, SHCGEN_DESC_OFFSET(0x80));
SHC_STATIC_ASSERT_SIZEOF(shcgen_deref_count, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_switch_case, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_fpscr_save, 0x08);
SHC_STATIC_ASSERT_SIZEOF(shcgen_psd, SHCGEN_FROM_R03(0x18, 0x1c));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_psd, first, SHCGEN_FROM_R03(0x10, 0x14));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_psd, second, SHCGEN_FROM_R03(0x14, 0x18));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, cpu, 0x18);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, speed, 0x20);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, section_list, 0x24);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, little_endian, 0x2a);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, fpu_flags,
                           SHCGEN_REQUEST_OFFSET(0x37));
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_cmn_info, symbol_count) ==
                          SHCGEN_REQUEST_OFFSET(0xb0) &&
                      SHC_OFFSETOF(shcgen_cmn_info, inline_list) ==
                          SHCGEN_REQUEST_OFFSET(0xb8) &&
                      SHC_OFFSETOF(shcgen_cmn_info, inlasm_list) ==
                          SHCGEN_REQUEST_OFFSET(0xbc) &&
                      SHC_OFFSETOF(shcgen_cmn_info, switch_positions) ==
                          SHCGEN_REQUEST_OFFSET(0xc0),
                  request_lists);
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_cmn_info, file_tags) ==
                          SHCGEN_REQUEST_OFFSET(0xec) &&
                      SHC_OFFSETOF(shcgen_cmn_info, extra_assembler) ==
                          SHCGEN_REQUEST_OFFSET(0x13c),
                  request_options);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, extra_reg,
                           SHCGEN_REQUEST_OFFSET(0x149));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, abs16,
                           SHCGEN_REQUEST_OFFSET(0x154));
SHC_STATIC_ASSERT_OFFSETOF(shcgen_cmn_info, fpu_precision,
                           SHCGEN_REQUEST_OFFSET(0x157));
#endif

// operand_type_class's classes of an IL type, whatever the operand's
// storage. A type selector has an entry for each class. A pair selector
// has a row for each left class, of an entry for each right class.
#define SHCGEN_CLASS_SMALL_INT 0
#define SHCGEN_CLASS_INT 1
#define SHCGEN_CLASS_ADDRESS 2
#define SHCGEN_CLASS_FLOAT 3
#define SHCGEN_CLASS_DOUBLE 4
#define SHCGEN_CLASS_COUNT 5

// A prepare handler's kind. SELECT_TYPE and SELECT_PAIR also name a selector's
// layout. FUNCTION is a function to call, and VARIANT a CPU variant table that
// picks the selector.
#define SHCGEN_SELECT_TYPE 1
#define SHCGEN_SELECT_PAIR 2
#define SHCGEN_HANDLER_FUNCTION 3
#define SHCGEN_HANDLER_VARIANT 4

// A second attempt keeps only the result's exclusions of registers 4 and
// up. R0 to R3 may then hold the result. The operands' exclusions still
// apply.
#define SHCGEN_RESULT_RETRY_MASK 0xfff0U

// type made displacement mode, with its bits from 0x08 up kept, such as
// SHC_EA_VOLATILE. The operand is then memory at displacement 0 from
// the register a transfer wrote the address to.
#define SHCGEN_DEREF_REGISTER(type)                                            \
    ((unsigned char)(((type) & 0xf8) | SHC_EA_DISP))

// The words of g_used_routine_bits, a bit for each runtime routine, which
// ASA's trailer writes.
#define SHCGEN_USED_ROUTINE_WORDS (SHC_AS_TRAILER_BYTES / 4)

// A callee keeps R8 to R14, and FR(4 + extra_reg) to FR15.
#define SHCGEN_CALLEE_GPR_MASK 0x7f00
#define SHCGEN_CALLEE_FPR_MASK()                                               \
    (((1 << (12 - g_request->extra_reg)) - 1) << (g_request->extra_reg + 4))

// Integer arguments start at R4. A call may use R0..R3 for temporaries
// while those arguments are live. ADD to R15 takes a signed byte.
#define SHCGEN_ARG_GPR_MASK 0x00f0
#define SHCGEN_ARG_GPR_COUNT 4
#define SHCGEN_MAX_SP_IMMEDIATE 0x7f

#define SHCGEN_R0_MASK 0x01
#define SHCGEN_R1_MASK 0x02
// The bytes of the address where a callee leaves a result in memory. The call
// pushes it after the arguments.
#define SHCGEN_RESULT_POINTER_BYTES 4

#define SHCGEN_SCRATCH_GPR_MASK 0x0f
#define SHCGEN_SCRATCH_FPR_MASK 0x0f
#define SHCGEN_FR0_MASK 0x01
#define SHCGEN_R0_SP_MASK 0x8001

// What an ordinary call charges as temporaries: R0 to R7, and FR0 to FR3 and
// the argument FRs from FR4, of which the request's extra_reg is n. The
// register cache forgets only R0..R3 and FR0..FR3.
#define SHCGEN_CALL_GPRS (SHCGEN_SCRATCH_GPR_MASK | SHCGEN_ARG_GPR_MASK)
#define SHCGEN_CALL_FPRS(n)                                                    \
    (((SHCGEN_UNSIGNED_REG_BIT(n) - 1U) << (SHC_REG_FR4 - SHC_REG_FR0)) |      \
     SHCGEN_SCRATCH_FPR_MASK)
#define SHCGEN_CALL_CACHE_MASK SHCGEN_BRANCH_CLOBBERS

// Bits of a descriptor's mode_flags. SET_FPSCR_PR asks the value's template for
// its FPRSET, with two temporary registers. The FPRSET's size code,
// FPRSET_SINGLE or FPRSET_DOUBLE, selects the precision.
#define SHCGEN_SET_FPSCR_PR 0x01
// A condition's template shares the descriptor, and while EMIT_CONDITION
// is set it asks by SET_CONDITION_PR instead.
#define SHCGEN_SET_CONDITION_PR 0x02
#define SHCGEN_EMIT_CONDITION 0x04
#define SHCGEN_FPRSET_SINGLE 2
#define SHCGEN_FPRSET_DOUBLE 3

// Whether mask holds an FR pair from reg. bit is reg's bit, and mask
// must hold it already. Of mask's bits, the macro tests only the one
// above it. R10 decodes no pairs.
#define SHCGEN_FR_PAIR(reg, bit, mask)                                         \
    (SHCGEN_DECODE_FR_PAIRS && (reg) < SHC_REG_FR15 &&                         \
     (((bit) * 2) & (int)(short)(mask)) != 0)

#define SHCGEN_CACHE_USES_FPR(type)                                            \
    (((type) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&                      \
     SHCGEN_FPU_LEVEL() != 0)

// Whether a load or store of type t uses an FPR, or a DR. These test the
// FPU before the type, and SHCGEN_CACHE_USES_FPR the type first. VC4 and
// VC6 build each caller to the original only in its own order.
#define SHCGEN_LOAD_STORE_FLOAT(t)                                             \
    (SHCGEN_FPU_LEVEL() != 0 && ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT)
#define SHCGEN_LOAD_STORE_DOUBLE(t)                                            \
    (SHCGEN_DOUBLE_IN_REGS(g_request) &&                                       \
     ((t) & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE)

#endif // SHCGEN_CODEGEN_H
