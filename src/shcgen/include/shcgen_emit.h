// Expand planned expressions into PSD records, SHCGEN's pseudo-instructions. A
// record takes the operands it is given, with their label lists. An emitter
// that keeps an operand gives the record a copy. A message that a contract here
// names ends the run.
#ifndef SHCGEN_EMIT_H
#define SHCGEN_EMIT_H

#include "shcgen_state.h"

// g_emit_handler_by_op, indexed by IL opcode. A null handler reports an invalid
// operator. SHCGEN_IL_NULL's entry, SHCGEN_SKIP_OPERATOR_HANDLER, skips the
// operator but not the handling of its result, and is never called.
#define SHCGEN_SKIP_OPERATOR_HANDLER ((void(SHC_CDECL *)(shcgen_node *))1)
#define SHCGEN_EMIT_HANDLER_COUNT (SHCGEN_IL_COND + 1)

typedef void(SHC_CDECL *shcgen_emit_handler)(shcgen_node *);
extern shcgen_emit_handler g_emit_handler_by_op[SHCGEN_EMIT_HANDLER_COUNT];
// 1 while an operand of another node is emitted.
extern signed char g_nested_operand_emit;

// The templates that set T from a value, which emit_branch_on_node_value picks
// among by the value's type and place.
extern shcgen_tmpl_entry g_test_double_fpu_entries[];
extern shcgen_tmpl_entry g_test_double_soft_entries[];
extern shcgen_tmpl_entry g_test_float_fpu_entries[];
extern shcgen_tmpl_entry g_test_float_soft_mem_entries[];
extern shcgen_tmpl_entry g_test_float_soft_reg_entries[];
extern shcgen_tmpl_entry g_test_int_mem_entries[];
extern shcgen_tmpl_entry g_test_int_reg_entries[];
extern shcgen_tmpl_entry g_test_short_fixed_reg_entries[];
extern shcgen_tmpl_entry g_test_short_mem_entries[];
extern shcgen_tmpl_entry g_test_short_reg_entries[];
// 1.0's two words.
extern int g_double_one_hi;
extern int g_double_one_lo;

// Make null the operands from the fourth on in an array of
// SHCGEN_OPERAND_SLOTS.
#if SHCGEN_TRANSFER_REG_COUNT == 4
#define SHCGEN_CLEAR_OPERANDS_FROM_3(operands)                                 \
    {                                                                          \
        (operands)[3] = 0;                                                     \
        (operands)[4] = 0;                                                     \
        (operands)[5] = 0;                                                     \
        (operands)[6] = 0;                                                     \
        (operands)[7] = 0;                                                     \
    }
#else
#define SHCGEN_CLEAR_OPERANDS_FROM_3(operands)                                 \
    {                                                                          \
        (operands)[3] = 0;                                                     \
        (operands)[4] = 0;                                                     \
        (operands)[5] = 0;                                                     \
        (operands)[6] = 0;                                                     \
    }
#endif

// The operand codes that an emitter names itself, beside those of
// shcgen_node.h. R10's code is the operand word, and from R26 on a code indexes
// g_operand_desc_table.
//
// A BIT_SET code is the mask that sets a one-bit field, by the width of the
// field's storage, and a BIT_CLEAR code the mask that clears it. A BIAS code is
// a conversion's bias as a float: 2^32 for one from unsigned, and 2^31 for one
// to unsigned. A GBR code is an immediate made of a child's address, which for
// a symbol in $G0 or $G1 becomes its offset from $G0's start. MEMBER_BYTE adds
// a member's offset and its bit field's byte, and FIELD_BYTE the byte alone.
#if SHC_RELEASE == 5010
#define SHCGEN_OPERAND_UINT_TO_FLOAT_BIAS 0x401d
#define SHCGEN_OPERAND_FLOAT_TO_UINT_BIAS 0x401e
#define SHCGEN_OPERAND_BIT_SET_BYTE 0x6006
#define SHCGEN_OPERAND_BIT_SET_WORD 0x6013
#define SHCGEN_OPERAND_BIT_SET_LONG 0x6014
#define SHCGEN_OPERAND_BIT_CLEAR_BYTE 0x8007
#define SHCGEN_OPERAND_BIT_CLEAR_WORD 0x8008
#define SHCGEN_OPERAND_BIT_CLEAR_LONG 0x8009
#define SHCGEN_OPERAND_GBR_LEFT 0x8430
#define SHCGEN_OPERAND_GBR_RIGHT 0xa430
#define SHCGEN_OPERAND_GBR_LEFT_MEMBER_BYTE 0x8435
#define SHCGEN_OPERAND_GBR_LEFT_FIELD_BYTE 0x8438
#else
#define SHCGEN_OPERAND_UINT_TO_FLOAT_BIAS 0x95
#define SHCGEN_OPERAND_FLOAT_TO_UINT_BIAS 0x96
#define SHCGEN_OPERAND_BIT_SET_BYTE 0x99
#define SHCGEN_OPERAND_BIT_SET_WORD 0x9c
#define SHCGEN_OPERAND_BIT_SET_LONG 0x9d
#define SHCGEN_OPERAND_BIT_CLEAR_BYTE 0xa1
#define SHCGEN_OPERAND_BIT_CLEAR_WORD 0xa2
#define SHCGEN_OPERAND_BIT_CLEAR_LONG 0xa3
#define SHCGEN_OPERAND_GBR_LEFT 0xaf
#define SHCGEN_OPERAND_GBR_RIGHT 0xb0
#define SHCGEN_OPERAND_GBR_LEFT_MEMBER_BYTE 0xb6
#define SHCGEN_OPERAND_GBR_LEFT_FIELD_BYTE 0xba
#endif
// R10 has neither code, and never converts a double to or from unsigned.
#define SHCGEN_OPERAND_UINT_TO_DOUBLE_BIAS 0xf1
#define SHCGEN_OPERAND_DOUBLE_TO_UINT_BIAS 0xf2

// Emit node's code, then what its result needs after it. That is a move to a
// destination or the stack, a store through an address, or a branch. A
// discarded node is emitted only if it has side effects or a comma for its
// parent. A discarded node whose template leaves eight bytes on the stack gets
// ADD #8,R15 either way. An operator with no handler reports
// SHCGEN_MSG_BAD_OPERATOR.
void SHC_CDECL emit_node_code(shcgen_node *node);

// From R03 on, a node gets its busy_regs and fbusy_regs again just before it is
// emitted. A child of a branching operator takes its parent's, whatever an
// earlier child released. A call's arguments and an FMAC's operands take those
// of the operand emitted before them, and the first of them its parent's. A
// template's operands take the same, but add them to their own.
#if SHC_RELEASE >= 5103
#define SHCGEN_TAKE_BUSY_REGS(node, from)                                      \
    do {                                                                       \
        (node)->desc->busy_regs = (from)->desc->busy_regs;                     \
        (node)->desc->fbusy_regs = (from)->desc->fbusy_regs;                   \
    } while (0)
#define SHCGEN_ADD_BUSY_REGS(node, from)                                       \
    do {                                                                       \
        (node)->desc->busy_regs |= (from)->desc->busy_regs;                    \
        (node)->desc->fbusy_regs |= (from)->desc->fbusy_regs;                  \
    } while (0)
#endif

// Emit child, a child of the branching operator parent. From R03 on, the macro
// evaluates child three times, so it must name the same node each time, as
// nth_operand(node, 3) does.
#if SHC_RELEASE >= 5103
#define SHCGEN_EMIT_CHILD(parent, child)                                       \
    do {                                                                       \
        SHCGEN_TAKE_BUSY_REGS(child, parent);                                  \
        emit_node_code(child);                                                 \
    } while (0)
#else
#define SHCGEN_EMIT_CHILD(parent, child) emit_node_code(child)
#endif

// Emit node's operands, unless its template is skipped or emits them itself,
// and then its template. SHCGEN_FORCE_OPERANDS emits the operands in either
// case. They go in order, or in reverse with SHCGEN_RIGHT_FIRST. The template
// comes between a push and a pop of each of node->desc->saved_regs. From R03
// on, a CALL can also get a call record. A post-increment or post-decrement
// whose value nothing uses can be marked for SHCPEP to defer. Its register then
// joins g_stmt_invalidate_mask. A node without a template to emit reports
// SHCGEN_MSG_MISSING_TEMPLATE.
void SHC_CDECL emit_node_operands_and_template(shcgen_node *node);

// Store desc->value through desc->mem_ea, the memory at the address that
// load_node_address_register loaded. The descriptor keeps both operands. Where
// select_transfer_template finds no template, nothing is stored.
void SHC_CDECL store_node_value_through_address(shcgen_node *node);

// Load node's dest into node->desc->addr_reg_ea, by a transfer template with
// the ADDRESS group's register. Where node's result was pushed, it pops into
// addr_reg_ea instead. An addr_reg_ea with no mode loads nothing.
void SHC_CDECL load_node_address_register(shcgen_node *node);

// Return 1 if node, a constant condition, is zero, and 0 if not. An immediate
// with labels names an address, which is never zero. -0.0 is zero. A
// SHCGEN_EA_DOUBLE_IMMEDIATE's labels hold its low word, not a list. A floating
// type that is no float, double or long double reports
// SHCGEN_MSG_BAD_OPERAND_TYPE.
int SHC_CDECL constant_condition_is_zero(shcgen_node *node);

// Emit a condition's branch on node's value. The branch goes to
// desc->true_label, when set, if the value is nonzero. Without a true_label, it
// goes to desc->false_label if the value is zero. A constant takes at most an
// unconditional jump. Any other value is tested first, unless its template set
// T already. The test templates read desc->cond_regs, and each jump takes
// cond_regs[0] as its scratch register.
void SHC_CDECL emit_branch_on_node_value(shcgen_node *node);

// Emit node, a comparison, and then what its usage needs from the T bit its
// template leaves. A CONDITION gets one branch, to true_label when the
// comparison holds. Without a true_label, the branch goes to false_label when
// the comparison fails. A VALUE gets T, or its inverse, in node->desc->value.
// After a software routine, the value is in R0. Any other usage, and a node
// whose template is skipped, gets nothing more.
void SHC_CDECL emit_comparison_node(shcgen_node *node);

// Emit MOVT into reg, which leaves T there, 0 or 1. With t_is_value 0, reg gets
// 1 - T instead. node is not read.
void SHC_CDECL emit_movt_result(shcgen_node *node, signed char t_is_value,
                                shcgen_ea *reg);

// Emit && or || node: its two children, then what joins their paths.
// prepare_logical_and_node or prepare_logical_or_node chose the children's
// labels. The left child branches when it settles the result, on false for &&
// and on true for ||. A condition or a discarded node may place the left
// child's label here. For a value, each path writes 1 or 0 to desc->value. With
// SHCGEN_SKIP_TEMPLATE only the children are emitted.
void SHC_CDECL emit_logical_and_or_node(shcgen_node *node);

// Emit ?: node as prepare_conditional_node prepared it. The condition falls
// through to the then arm or branches to its false_label, placed before the
// else arm. The then arm ends in a jump past the else arm, with
// template_regs[0] as the jump's scratch register. Each arm starts at the stack
// travel the condition left. g_sptravel ends as the else arm leaves it, and
// g_max_sptravel at the higher of the arms' peaks.
void SHC_CDECL emit_conditional_node(shcgen_node *node);

// Emit a comma's two children, left first. The right one alone carries the
// comma's exits and result, as prepare_comma_node set it up.
void SHC_CDECL emit_comma_node(shcgen_node *node);

// Emit ! node. With SHCGEN_SKIP_TEMPLATE and SHCGEN_FORCE_OPERANDS, the child's
// code is the whole of the !. Either prepare_logical_not_node swapped the
// child's exits, or the ! computes nothing of its own. Otherwise the ! template
// follows its child. Where an outer ! set desc->false_label, the value comes
// out inverted.
void SHC_CDECL emit_logical_not_node(shcgen_node *node);

// Emit a call from its ARG node, args. args->parent is the CALL, and
// args->parent->child the callee. args' children before E_ARG are the
// arguments, the last C argument first. A function declared with #pragma
// inline_asm gets its body in place of the call. A callee that no CALL or JSR
// can take reports SHCGEN_MSG_BAD_CALL_TARGET. An inline_asm function with no
// entry in g_request's inlasm_list reports SHCGEN_MSG_MISSING_ASM_BODY. A
// nonzero args->desc->builtin, which emit_node_code passes for _builtin_asm
// alone, emits only the body _builtin_asm names.
void SHC_CDECL emit_call_node(shcgen_node *args);

// Emit node, an addition with a multiplication operand, as FMAC into
// node->desc->value. Each operand's code goes in prepare_float_multiply_add's
// order. The addend comes first only where it is node's left operand and node
// has side effects. template_regs[i] then takes the ith operand's value, the
// last operand first. From R26 on, with SHCGEN_SET_FPSCR_PR, an FPRSET through
// template_regs[3] and [4] clears FPSCR.PR before the FMAC. A location addend,
// as for +=, takes the sum back by a store whose scratch register is
// template_move_regs[3].
void SHC_CDECL emit_fmac_node_code(shcgen_node *node);

// Emit node's template entries as PSD records, from entries up to
// SHCGEN_TEMPLATE_END. An entry's operand codes become operands through
// make_template_operand, from node and operands, the template's operand array.
// An entry is skipped where its flags exclude node. A macro entry expands into
// several records, a call of a runtime routine or a nested transfer. Such an
// entry may consume the entries after it. The last parameter is not read.
void SHC_CDECL emit_template_record_sequence_for_node(
    shcgen_node *node, shcgen_tmpl_entry *entries,
    shcgen_ea **operands, int unused_type);

// Return the PSD instruction that macro_op stands for in node, by node's
// operator and its operands' types. *size_out gets the instruction's size:
// long, but for EXTU and EXTS the size they extend. An operator or macro with
// no instruction, and MUL.L on the SH-1, report SHCGEN_MSG_BAD_ROUTINE.
unsigned short SHC_CDECL resolve_macro_psd_op(shcgen_node *node,
                                              unsigned short macro_op,
                                              unsigned char *size_out);

// Return the operand that opnd_code names for node's template, or null for no
// operand or an unused scratch register. The caller owns it, label list
// included. The code's role says where the operand comes from:
// g_fixed_operands, node, a child of node, or extra_operands, the template's
// operand array. Except for a fixed operand or a child's result, the code's
// selector then changes the copy, or says how to compute a constant. The first
// GBR code that names a child looks for its offset in the register cache. A hit
// in R0 gives R0, marks it SHCGEN_CACHE_IN_USE and sets g_content_hit. A role
// that the release doesn't know reports SHCGEN_MSG_BAD_OPERAND_ROLE, and a
// source or a selector the SHCGEN_MSG_BAD_ message for its kind.
shcgen_ea *SHC_CDECL make_template_operand(shcgen_node *node,
                                           unsigned short opnd_code,
                                           shcgen_ea **extra_operands);

// Make out's operands from the continuations at entries, stopping after the
// first that has any. out holds two, since one continuation can fill both.
// Return how many continuations it read, for the caller to skip. With no
// operand in them, out is left as it was.
int SHC_CDECL collect_macro_operand_list(shcgen_node *node,
                                         shcgen_tmpl_entry *entries,
                                         shcgen_ea **out,
                                         shcgen_ea **operands);

// Free list[0] of what collect_macro_operand_list made. An operand in list[1]
// is never freed, as in the original. The caller owns the array itself.
void SHC_CDECL free_macro_operand_list(shcgen_ea **list);

// Make a register operand of each register of group in node's descriptor, in
// operands from [2] on. SHCGEN_REGS_TRANSFER gives transfer_regs, then
// transfer_move_regs. SHCGEN_REGS_FORCED_PUSH gives two registers, and the
// other two groups one. A register of -1 gives null, as does each slot past the
// group's. operands must hold SHCGEN_OPERAND_SLOTS pointers, and the first two
// are left alone. An unknown group reports SHCGEN_MSG_LOAD_UNKNOWN_GROUP.
void SHC_CDECL load_slot_register_operands(short group, shcgen_node *node,
                                           shcgen_ea **operands);

// Free the operands that load_slot_register_operands made of group, and leave
// their pointers in operands. An unknown group reports
// SHCGEN_MSG_FREE_UNKNOWN_GROUP.
void SHC_CDECL free_slot_register_operands(short group, shcgen_ea **operands);

// Return the PSD size code of node's value: SHC_SIZE_BYTE for a value of 1
// byte, SHC_SIZE_WORD for 2, and SHC_SIZE_LONG for any other size.
unsigned char SHC_CDECL psd_size_code_of_node(shcgen_node *node);

// Emit the macro entry at entry, the store of the constant value into a one-bit
// field. Where value's low bit is set, an OR sets the field's bit. Otherwise an
// AND clears it. A byte's mask is an immediate. A word's or a long's goes by
// MOVI into a scratch register from the continuation after entry. Return how
// many continuations it read, for the caller to skip.
int SHC_CDECL emit_single_bit_field_store(shcgen_node *node,
                                          shcgen_tmpl_entry *entry,
                                          shcgen_ea *value,
                                          shcgen_ea **operands);

// Push the double 1.0 as two longs, g_double_one_hi and g_double_one_lo. Each
// goes by MOVI into a scratch register from the continuation after entry.
// Return how many continuations it read, for the caller to skip.
int SHC_CDECL emit_push_double_one(shcgen_node *node,
                                   shcgen_tmpl_entry *entry,
                                   shcgen_ea **operands);

// Emit dst += imm - 1, imm being an immediate. An imm - 1 from 0 to 127 is
// ADD's own immediate. Any other goes into temps[0] by MOVI first. node is not
// read.
void SHC_CDECL emit_add_constant_minus_one(shcgen_node *node,
                                           shcgen_ea *imm,
                                           shcgen_ea *dst,
                                           shcgen_ea **temps);

// Emit count MAC records for builtin, MAC.W or MAC.L by SHCGEN_MAC_USES_WORDS.
// Each reads copies of left and right as @Rn+. A masked builtin follows each
// MAC with an AND of address_mask into right's register. left and right are
// freed, and so is address_mask where the builtin uses it. The templates
// ainlin020 and ainlin022 expand to this. Both clear MACH and MACL before it
// and read MACL after, so a count of 0 gives 0.
void SHC_CDECL emit_mac_builtin_records(int builtin, int count,
                                        shcgen_ea *left,
                                        shcgen_ea *right,
                                        shcgen_ea *address_mask);

// Move each argument in node's list into the register its target_regs names.
// The argument comes from where it was pushed, or from its dest. E_ARG and the
// skip_tail children before it stay put. So does an argument with no
// target_regs, or with neither a dest nor a push.
void SHC_CDECL emit_operand_moves_to_target_registers(shcgen_node *node,
                                                      int skip_tail);

// Emit kind's shift of reg by count. A left or a logical right shift takes
// steps of 16, 8, 2 and 1 bits, as count_constant_shift_steps counts them.
// SHCGEN_SHIFT_ARITH_RIGHT takes one SHAR per bit. The caller keeps reg.
void SHC_CDECL emit_constant_shift_steps(shcgen_ea *reg, char kind, int count);

// Emit reg >>= count, for count from 0 to 31. kind must be
// SHCGEN_SHIFT_LOGICAL_RIGHT or SHCGEN_SHIFT_ARITH_RIGHT. The caller keeps reg.
// A logical shift past 28 ANDs with an immediate, which needs reg to be R0. An
// arithmetic shift by 29 or 30 emits nothing, since emit_shar_r0_by_rotation
// does those.
void SHC_CDECL emit_right_shift_by_constant(shcgen_ea *reg, int count,
                                            signed char kind);

// Emit R0 >>= count, arithmetic, for count 29 or 30. AND and OR with an
// immediate take only R0. The template that expands to this puts the value
// there first. jump_reg's base is the scratch register of the two jumps.
void SHC_CDECL emit_shar_r0_by_rotation(int count,
                                        shcgen_ea *jump_reg);

// Emit an arithmetic right shift of dst by imm, an immediate count. temps[0]
// takes -imm by MOVI, since SHAD shifts right by a negative count. node is not
// read.
void SHC_CDECL emit_shad_right_by_constant(shcgen_node *node,
                                           shcgen_ea *imm,
                                           shcgen_ea *dst,
                                           shcgen_ea **temps);

// Return how many of value's bits equal bit, from bit 31 down to the first that
// differs, and at most max_bits. Bits below bit 0 read as zeros.
int SHC_CDECL count_leading_bits_equal(unsigned int value,
                                       int max_bits, int bit);

// Multiply accumulator by multiplier with shifts, adds and subtracts. Return
// whether that takes at most 25 instructions, or 45 for a multiplier above
// 0xffff as unsigned. With emit 0 it only counts, and reads neither operand.
// Otherwise it emits the whole sequence, over the budget or not. scratch[0]
// then holds the multiplicand, and must be a register other than accumulator's.
// A zero multiplier takes one MOVI.
short SHC_CDECL expand_multiply_by_constant(unsigned int multiplier,
                                            shcgen_ea *accumulator,
                                            shcgen_ea **scratch,
                                            short emit);

// Emit node's operation on src and dst into dst. FADD serves +, += and ++. FSUB
// serves -, -= and --. FMUL serves * and *=, and FDIV anything else. A nonzero
// reverse, which SHCGEN_MACRO_FLOAT_REVERSE_ADD_SUB passes, swaps FADD and
// FSUB.
void SHC_CDECL emit_float_arith_op(shcgen_node *node,
                                   shcgen_ea *src, shcgen_ea *dst,
                                   int reverse);

// Emit node's floating-point comparison as one FCMP/GT, which sets T where its
// second operand is the greater. For > and <= that operand is right, and for
// any other comparison left. The comparison templates pass node's right operand
// as left. T then means > for > and <=, and < for < and >=.
void SHC_CDECL emit_float_compare(shcgen_node *node,
                                  shcgen_ea *left,
                                  shcgen_ea *right);

// Emit FABS of operand for SHCGEN_BUILTIN_FABSF, and from R26 for
// SHCGEN_BUILTIN_FABS too. Any other builtin takes FSQRT.
void SHC_CDECL emit_fabs_or_fsqrt(shcgen_node *node,
                                  shcgen_ea *operand);

// Emit dst = src as a float, src being unsigned. FLOAT reads FPUL as signed, so
// where src's bit 31 is set an FADD adds 2^32. The continuation after entry
// gives two more operands, a register and an FPR. JUMPT and the bias's FMOV_IMM
// take the register as their temporary. The FPR takes the bias. Return the
// number of continuations read, for the caller to skip.
int SHC_CDECL emit_unsigned_to_float(shcgen_node *node,
                                     shcgen_tmpl_entry *entry,
                                     shcgen_ea **operands,
                                     shcgen_ea *src,
                                     shcgen_ea *dst);

// The double form of emit_unsigned_to_float. The continuation gives a general
// register, which takes the bits of 2^32 as a float, and a DR, into which
// FCNVSD widens them. R10 never calls this.
int SHC_CDECL emit_unsigned_to_double(shcgen_node *node,
                                      shcgen_tmpl_entry *entry,
                                      shcgen_ea **operands,
                                      shcgen_ea *src,
                                      shcgen_ea *dst);

// Emit dst = src as an unsigned int, src being a float. FTRC gives a signed
// word, so a src of 2^31 or more has 2^32 subtracted first. The bias's FPR
// takes 2^31, which an FADD doubles. The subtraction is made in src's own
// register. The continuation and the result are as for
// emit_unsigned_to_float.
int SHC_CDECL emit_float_to_unsigned(shcgen_node *node,
                                     shcgen_tmpl_entry *entry,
                                     shcgen_ea **operands,
                                     shcgen_ea *src,
                                     shcgen_ea *dst);

// From R31, the double form of emit_float_to_unsigned. The continuation is as
// for emit_unsigned_to_double. R26 and R28 ship the comparison the other way
// round. There a src below 2^31 goes to FTRC as src - 2^32, and a src above
// 2^31 as it is. Neither fits an int, so the result is wrong. R10 never calls
// this.
int SHC_CDECL emit_double_to_unsigned(shcgen_node *node,
                                      shcgen_tmpl_entry *entry,
                                      shcgen_ea **operands,
                                      shcgen_ea *src,
                                      shcgen_ea *dst);

#if SHC_RELEASE == 5010
// Move src, a DR pair, to dst: by one double FMOV, or with split nonzero by
// single FMOVs of FR(n+1), then FRn. emit_xd_fmov moves an XD pair the same
// way.
void SHC_CDECL emit_dr_fmov(shcgen_node *node, shcgen_ea *src,
                            shcgen_ea *dst, int split);
void SHC_CDECL emit_xd_fmov(shcgen_node *node, shcgen_ea *src,
                            shcgen_ea *dst, int split);

// Make parts[0] and parts[1] copies of src, whose base is DRn, with base
// FR(n+1) and FRn. src is freed, and the caller frees both copies.
void SHC_CDECL split_fmov_register_pair(shcgen_ea *src,
                                        shcgen_ea *parts[2]);

// As split_fmov_register_pair, for a src whose base is XDn. The FR names reach
// XDn's registers only after an FRCHG, which R10's _builtin_st_ext template
// emits before and after its moves when it splits them.
void SHC_CDECL split_fmov_extended_pair(shcgen_ea *src,
                                        shcgen_ea *parts[2]);
#else
// Store src, a DR pair, to dst as two single FMOVs. On a big-endian target R26
// and R28 store FRn first, and from R31 on FR(n+1) goes first. A little-endian
// target takes the other order.
void SHC_CDECL emit_dr_pair_store(shcgen_node *node,
                                  shcgen_ea *src, shcgen_ea *dst);

// Load dst, a DR pair, from src as two single FMOVs, in the reverse of
// emit_dr_pair_store's order.
void SHC_CDECL emit_dr_pair_load(shcgen_node *node,
                                 shcgen_ea *dst, shcgen_ea *src);
#endif

// Emit op's part of a copy of node->val bytes from src to dst, through
// temps[0]. R10, and R03 and later, copy longs in pairs, through temps[1] too.
// src's and dst's addresses must agree with align_ea's modulo 4. COPY_PREFIX
// copies the bytes up to align_ea's next long boundary and advances both
// registers. COPY_ALIGNED_WORDS copies the longs after them, and COPY_BLOCK all
// the bytes, each advancing src->disp and dst->disp. COPY_REMAINDER copies the
// bytes after the longs, then moves src's register back node->val bytes.
void SHC_CDECL emit_block_copy_macro(unsigned short op, shcgen_ea *src,
                                     shcgen_ea *dst, shcgen_ea **temps,
                                     shcgen_ea *align_ea, shcgen_node *node);

// Emit strcpy's inline copy of the string literal that node's first child
// names, its string_length bytes through the NUL. The copy runs from the
// address in src's register to the one in dst's, through temps[0]. Both
// registers are left where it moved them. It moves longs where the string is at
// most SHCGEN_STRCPY_ALIGNED_LIMIT bytes and node's second child, the
// destination, is an address known four-byte aligned. select_builtin_template
// makes the same test. Otherwise it moves bytes. R10, and R03 and later, move
// the longs in pairs, through temps[1] too.
void SHC_CDECL emit_string_literal_copy(shcgen_node *node,
                                        shcgen_ea *src,
                                        shcgen_ea *dst,
                                        shcgen_ea **temps);

#if SHC_RELEASE >= 5103
// Emit AND #mask,dst, where mask is value's disp less 1. value is an immediate
// power of two, the divisor of a signed % or %=. The caller keeps value and
// dst.
void SHC_CDECL emit_low_mask_and(shcgen_node *node,
                                 shcgen_ea *value,
                                 shcgen_ea *dst);
// As emit_low_mask_and, with MOVI in place of AND.
void SHC_CDECL emit_low_mask_move(shcgen_node *node,
                                  shcgen_ea *value,
                                  shcgen_ea *dst);

// Emit reg >>= count->disp for node, an arithmetic shift made of logical ones.
// After CMP/PZ reg, a nonnegative reg takes one logical shift. A negative reg
// takes the same shift between two NOTs, which turn the zeros shifted in into
// sign bits. Both jumps take the register of operands[0], a macro's extra
// operand, as their scratch. The caller keeps every operand.
void SHC_CDECL emit_signed_right_shift(shcgen_node *node,
                                       shcgen_ea *count,
                                       shcgen_ea *reg,
                                       shcgen_ea **operands);

// Return 1 if value, a double immediate, is a whole number from -128 to 127,
// and 0 if not. -0.0 counts, as 0.
int SHC_CDECL double_fits_signed_byte(shcgen_ea *value);

// Return the int from -128 to 127 that value holds, for a value that
// double_fits_signed_byte accepts.
int SHC_CDECL signed_byte_of_double(shcgen_ea *value);
#endif

#endif // SHCGEN_EMIT_H
