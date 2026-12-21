// The planning of expressions. Each operator's handler gives its node and the
// nodes below it their operands, registers and templates, before any
// instruction is emitted. Every register taken for a node joins g_used_gpr_mask
// or g_used_fpr_mask.
#ifndef SHCGEN_EXPR_H
#define SHCGEN_EXPR_H

#include "shcgen_state.h"

// The length of g_prepare_handler_kind and g_prepare_handler_table, parallel
// arrays of a handler's kind and its function or selector.
#define SHCGEN_PREPARE_HANDLER_COUNT 48

typedef void(SHC_CDECL *shcgen_prepare_handler)(shcgen_node *);
// Each operator's index in those arrays, by its opcode less SHCGEN_IL_CAST, or
// -1.
extern signed char
    g_prepare_handler_index_by_op[SHCGEN_IL_COND - SHCGEN_IL_CAST + 1];
extern signed char g_prepare_handler_kind[SHCGEN_PREPARE_HANDLER_COUNT];
extern void *g_prepare_handler_table[SHCGEN_PREPARE_HANDLER_COUNT];

// Use register reg in d, the descriptor being planned: later operands find it
// busy, and the function has used it. SHCGEN_TAKE_TEMP_ also makes it one of
// d's temporaries, which pass up to its parent. GPR, FR and DR name reg's bank.
//
// The macros here are bare blocks, as SHCGEN_INHERIT_REGS is. A use followed by
// else needs braces around it. d and src are read more than once.
#define SHCGEN_USE_GPR(d, reg)                                                 \
    {                                                                          \
        (d)->busy_regs |= (unsigned short)SHCGEN_REG_BIT(reg);                 \
        g_used_gpr_mask |= (d)->busy_regs;                                     \
    }
#define SHCGEN_USE_FR(d, reg)                                                  \
    {                                                                          \
        (d)->fbusy_regs |=                                                     \
            (unsigned short)SHCGEN_REG_BIT((reg) - SHC_REG_FR0);               \
        g_used_fpr_mask |= (d)->fbusy_regs;                                    \
    }
#define SHCGEN_TAKE_TEMP_GPR(d, reg)                                           \
    {                                                                          \
        SHCGEN_USE_GPR(d, reg);                                                \
        (d)->temp_regs |= (unsigned short)SHCGEN_REG_BIT(reg);                 \
    }
#define SHCGEN_TAKE_TEMP_FR(d, reg)                                            \
    {                                                                          \
        SHCGEN_USE_FR(d, reg);                                                 \
        (d)->ftemp_regs |=                                                     \
            (unsigned short)SHCGEN_REG_BIT((reg) - SHC_REG_FR0);               \
    }
#define SHCGEN_TAKE_TEMP_DR(d, reg)                                            \
    {                                                                          \
        (d)->fbusy_regs |= (unsigned short)SHCGEN_DR_PAIR_BITS(reg);           \
        g_used_fpr_mask |= (d)->fbusy_regs;                                    \
        (d)->ftemp_regs |= (unsigned short)SHCGEN_DR_PAIR_BITS(reg);           \
    }

// Begin child, an operand of parent, as SHCGEN_BEGIN_SIBLING begins a
// descriptor from its parent's. d is a local of the caller's, through which the
// preference for GPRs is set. VC4.1 gives some handlers their originals'
// registers only so.
#define SHCGEN_BEGIN_SIBLING_VIA(d, child, parent)                             \
    {                                                                          \
        SHCGEN_BEGIN_OPERAND((child)->desc, (parent)->desc);                   \
        d = (child)->desc;                                                     \
        if (d->pref_regs == 0 && d->fpref_regs == 0) {                         \
            d->pref_regs = (parent)->desc->pref_regs;                          \
            (child)->desc->fpref_regs = (parent)->desc->fpref_regs;            \
        }                                                                      \
    }

// Give d, which has planned its operands, no template of its own: only its
// operands' code is emitted.
#define SHCGEN_EMIT_OPERANDS_ONLY(d)                                           \
    {                                                                          \
        (d)->emit_flags |= SHCGEN_SKIP_TEMPLATE;                               \
        (d)->emit_flags |= SHCGEN_FORCE_OPERANDS;                              \
    }
#define SHCGEN_EMIT_OPERANDS_ONLY_SIGNED_FLAGS(d)                              \
    {                                                                          \
        SHCGEN_EMIT_FLAGS(d) |= SHCGEN_SKIP_TEMPLATE;                          \
        SHCGEN_EMIT_FLAGS(d) |= SHCGEN_FORCE_OPERANDS;                         \
    }

// Make the result of src, an operand's descriptor, d's value.
#define SHCGEN_TAKE_RESULT(d, src)                                             \
    {                                                                          \
        SHCGEN_INHERIT_OPERAND(d, src);                                        \
        copy_ea_into(&(d)->value, SHCGEN_RESULT_EA(src));                      \
        (d)->opnd_class = (src)->opnd_class;                                   \
    }
#define SHCGEN_TAKE_RESULT_SIGNED_FLAGS(d, src)                                \
    {                                                                          \
        SHCGEN_INHERIT_OPERAND_SIGNED_FLAGS(d, src);                           \
        copy_ea_into(&(d)->value, SHCGEN_RESULT_EA(src));                      \
        (d)->opnd_class = (src)->opnd_class;                                   \
    }

// Plan node and its children for emit_node_code, and the registers that node's
// result needs. node->desc must hold the busy_regs, fbusy_regs and frame_top it
// inherits, as SHCGEN_BEGIN_OPERAND sets them. A node discarded without side
// effects gets no handler or move unless its parent is a comma. A condition
// whose operator doesn't branch by itself gets the registers of its test. With
// FPSCR.PR tracked, node->desc->fpscr_pr takes g_fpscr_pr as planning leaves
// it. The parent's descriptor gains node's temporaries, cached and reused
// registers, HAS_DEREF and NO_DEFER_POST. The parent's frame_low drops to
// node's where that is lower. Where node writes through a dereference, the
// register cache forgets its variables.
void SHC_CDECL prepare_node(shcgen_node *node);

// The index of op's handler in g_prepare_handler_table, or -1 for
// SHCGEN_IL_NULL, which has none. An op below SHCGEN_IL_CAST, or one the table
// gives no handler, ends the run with SHCGEN_MSG_BAD_PREPARE_HANDLER. op must
// not pass SHCGEN_IL_COND, the table's last entry. Both callers pass a
// sign-extended opcode byte, which is at most 0x7f, SHCGEN_IL_COND itself.
int SHC_CDECL prepare_handler_index(short op);

// The handler for the comma. Both operands are planned in order, even for a
// discarded result. The right operand gives the value. It takes over node's
// branch labels, or its push or destination, unless the destination is
// addressed through a scratch register, which the left operand may overwrite. A
// struct bound for a register keeps that destination on node.
void SHC_CDECL prepare_comma_node(shcgen_node *node);

// The handler for ?:, which plans the condition, the true arm and the false arm
// in that order. A false condition branches to the false arm, and
// template_regs[0] gets the scratch register of the true arm's jump past it.
// Both arms take node's branch labels, or its push or destination. Where node
// has no destination, or one addressed through a scratch register that an arm
// may overwrite, both arms get a register chosen here, or a push for a double
// without double registers. After the arms the register cache forgets R0..R3
// and FR0..FR3, and a tracked FPSCR.PR is unknown.
void SHC_CDECL prepare_conditional_node(shcgen_node *node);

// The handlers for && and ||. Each operand gets the labels it branches to, and
// begins from node's descriptor. Where the two leave a tracked FPSCR.PR
// different, g_fpscr_pr becomes SHCGEN_FPSCR_PR_UNKNOWN. Unless node's parent
// has node's operator, the register cache forgets R0..R3 and FR0..FR3. Two
// constant operands fold. For a value, node->desc->value gets the register of
// the 1 or 0, and template_regs[0] the scratch register of the jump past the
// second write.
void SHC_CDECL prepare_logical_and_node(shcgen_node *node);
void SHC_CDECL prepare_logical_or_node(shcgen_node *node);

// Choose the registers that a test of node's value and the branch on it need,
// in node->desc->cond_regs. A constant whose branch is never taken gets none.
// Each register chosen joins node's temp_regs or ftemp_regs, and
// g_used_gpr_mask or g_used_fpr_mask. The register cache forgets each one, and
// g_r0_used marks a use of R0. g_last_chosen_reg becomes -1 before the scratch
// of a load is chosen. From R26 on, an SH-4 without a fixed precision may need
// an FPSCR.PR change for the test. Such a change sets SHCGEN_SET_CONDITION_PR
// and updates g_fpscr_pr.
void SHC_CDECL assign_condition_value_registers(shcgen_node *node);

// The handler for a plain assignment. It chooses node's template, then plans
// its left operand and then its right. node skips its template where the right
// operand's dest still names the left's location. node also skips it where both
// operands name one location. node's result is then the assigned value's
// register, location or constant. Otherwise node's template takes its
// registers. The register cache forgets the variable assigned, and records it
// again where its new value is in R0..R3 or FR0..FR3.
void SHC_CDECL prepare_assign_node(shcgen_node *node);

// Plan node, a float + or += with a * operand, as one FMAC. FMAC FR0,FRm,FRn
// adds FR0 times FRm to FRn. The factors and the addend are planned, and get
// template_regs[0..2], in the order emit_fmac_node_code emits them.
// node->desc->value gets FRn, the register the addend is loaded into. For +=,
// template_move_regs[SHCGEN_FMAC_STORE_SLOT] gets the scratch register of the
// sum's store, or -1 where the store needs none. To clear FPSCR.PR first,
// mode_flags gets SHCGEN_SET_FPSCR_PR, and the two slots from
// SHCGEN_FMAC_FPRSET_SLOT get a GPR each. From R31 on g_fpscr_pr then becomes
// SHCGEN_FPSCR_PR_SINGLE, and R26 and R28 leave it as it was.
void SHC_CDECL prepare_float_multiply_add(shcgen_node *node);

// Whether node, a MUL, can take MULS.W or MULU.W: 1 or 0. Each multiplies the
// low halfwords of two registers. One operand must be a CAST from a char or
// short, whose type before its promotion gives the operand's range. The other
// must be a constant that is_16bit_multiplier_constant accepts for that type's
// signedness, or a CAST from a char or short too. Two casts must come from
// types of one signedness, or neither from an unsigned short.
int SHC_CDECL mul_fits_16bit_multiply(shcgen_node *node);

// Give node and each node below it a descriptor, its register slots -1 for
// none. usage records what the parent does with the node's result. The root's
// parent is its statement. Each ID takes its type from its symbol, or with a
// negative symx from the REG entry of its logical register. A discarded x++ or
// x-- becomes ++x or --x. need_regs, side effects, calls and R0 clobbers pass
// up to the root. All but need_regs pass on to the statement's descriptor where
// it has one. A parent op this function doesn't know reports
// SHCGEN_MSG_BAD_PREPARE_HANDLER, which ends the run.
//
// An operator's type passes down to the right operand of a MUL, DIV or MOD, and
// to the target of a scalar assignment, a compound assignment, ++ or --. A
// switch's selector and a return's value get their destinations, and one in R0
// sets g_r0_used. A call of a builtin gets desc->builtin. From R26 on, with an
// FPU, a float + or += and its float MUL operand both get SHCGEN_FMAC_PAIR.
// With optimization, count_indexed_address_operands counts each dereference of
// an integer, pointer or float.
void SHC_CDECL init_node_descriptors(shcgen_node *node);

// The handler for &, AMPER, which evaluates node->child first. Where the
// address needs no code, it becomes node's value and node emits no
// template. That holds for an array and for direct memory outside $G0. It
// holds too for @Rn or @(0,Rn), whose address is Rn. Any other address
// takes aamper001, or aamper002 for a symbol in $G0. Taking an ID's address
// drops the register cache's copies of the ID.
void SHC_CDECL prepare_address_of_node(shcgen_node *node);

// The handler for a CAST of node->child. A narrowing cast reads the child's
// register, or its memory's low bytes, in place where it can. A short widened
// for a halfword multiply takes no template and stays a short: node->type
// becomes the child's. Where its result is used, another cast that changes the
// size or converts between integer and floating point takes a g_cast_select
// template, folds a constant, or reuses a SHCGEN_CONDITION_READY child's
// value. A bit field cast to an integer type no narrower takes none. The rest
// pass node's dest to the child, or take the child's result where node's is
// used.
void SHC_CDECL prepare_cast_node(shcgen_node *node);

// The handler for unary *, ASTER, of the pointer node->child. node's value is
// the memory that the pointer names, and node emits no template. An array's
// value is its address, the pointer itself. A read through p++, or a store
// through --p, becomes @Rn+ or @-Rn where p is in Rn and its step is the
// access's size. A read through an indexed address loads the value itself into
// a register.
void SHC_CDECL prepare_dereference_node(shcgen_node *node);

// The handler for a bit field, B_QUALIFY. node->child is the structure and
// node->val2 the field's byte offset in it. A load template is chosen to
// constrain the child, and again once the child is evaluated. A field its
// parent assigns or updates, usage SHCGEN_USE_LOCATION, passes its offset
// and width to the parent. A plain assignment then needs no template. An
// update keeps the loaded value in saved_ea and the address in value.
void SHC_CDECL prepare_bit_field_node(shcgen_node *node);

// The handler for a structure member, QUALIFY. node->child is the structure and
// node->val2 the member's byte offset. node's value is the child's operand
// offset by val2, with no template. An array member's value is its address. An
// update may take aqual001 or aqual002 instead, which build @(R0,Rn). That
// holds for an integer, float or pointer member past @(disp,Rn)'s reach from a
// register base, and only while g_r0_candidate is null, since R0 is then free
// for the index.
void SHC_CDECL prepare_member_node(shcgen_node *node);

// The handler for an ID. It sets node->desc->value to where the ID's value is,
// and opnd_class to its class. The value comes from the register cache, its
// logical register or its symbol's storage. A cached register is marked
// SHCGEN_CACHE_IN_USE. A function or an array can give its address instead.
// Under -pic, aid001 can form a function's address. An extern taken from its
// symbol's storage gets SHCGEN_SYM_REFERENCED. A builtin's name used anywhere
// but as a callee reports SHCGEN_MSG_RESERVED_NAME, an error, and the run goes
// on.
void SHC_CDECL prepare_identifier_node(shcgen_node *node);

// The handler for a constant. It sets node->desc->value to the constant as an
// immediate, and SHCGEN_SKIP_TEMPLATE, since a constant emits no code. Where
// the register cache holds the constant, node takes that register instead,
// marked SHCGEN_CACHE_IN_USE. SHCGEN_NO_CONST_REUSE on node keeps the
// immediate, as does a parent that needs it. g_content_hit ends as it began
// unless node takes the register.
void SHC_CDECL prepare_constant_node(shcgen_node *node);

// The handler for !, of node->child. The child takes node's exits
// swapped: its true_label is node's false_label. Used as a condition, !
// emits nothing more, since the child branches. Used as a value, node takes the
// result of a child that gives it by branching: a !, a comparison, an && or ||,
// or a call of the TAS or GBR byte test builtin. Any other child's value is
// tested by a template from g_not_select. Outside a condition, a child of
// class CONSTANT folds node.
void SHC_CDECL prepare_logical_not_node(shcgen_node *node);

// The handler for unary +, which emits no instruction of its own. Before
// the child runs, node passes it a destination for the result. That
// destination is a push, an indirect result, node's dest, or a register
// from target_regs or ftarget_regs. Where none passes and node's result is
// used, node copies the child's result into its value afterward.
void SHC_CDECL prepare_unary_plus_node(shcgen_node *node);

// Drop the registers planned for node, an operand of its parent. Every
// register slot of node->desc becomes -1, and the register cache forgets
// the GPRs those slots held. busy_regs restarts as the parent's for the first
// operand, and as the preceding operand's for any other. The GPRs of node's
// value join busy_regs, and temp_regs restarts as node's children's.
// The rest of node->desc stays. g_last_chosen_reg becomes -1, and
// g_avoid_reg_mask 0.
void SHC_CDECL release_node_registers(shcgen_node *node);

// The handler for a comparison, EQ to GE. It plans node by g_compare_eq_select
// or g_compare_rel_select, then picks the register for the result. As a
// condition, node needs one only for the jump, in
// cond_regs[SHCGEN_COND_BRANCH]. As a value, the result goes in dest's
// register, the target register or a new one. A value with a mode already keeps
// it. A comparison in software takes R0.
void SHC_CDECL prepare_comparison_node(shcgen_node *node);

// Where the child of node, a CAST, has SHCGEN_CONDITION_READY, its code sets T,
// and node takes over its result: its value, registers and class. node then
// emits no template of its own. Return 1 then, and else 0 with nothing
// changed.
int SHC_CDECL reuse_operand_value_for_cast(shcgen_node *node);

// Set the result of node, an assignment, to a place that still holds the stored
// value. prepare_assign_node has arranged the store already. The result is the
// right operand's value where that lasts, and else the target, the left
// operand. A structure or array copy can instead leave an address of the copied
// bytes in a register. The result then reads through it.
void SHC_CDECL set_assignment_result_value(shcgen_node *node);

// Mark node SHCGEN_RIGHT_FIRST, to evaluate right before left, where that is
// safe, and return 1. Else return 0 and change nothing. The operands keep their
// places in node's instruction. Going right first can spare a move of left's
// result.
//
// A node with side effects or op SHCGEN_IL_ARG never swaps. Nor does one whose
// operand reads from the register cache a register that the other writes, or
// whose left operand's temporaries hold the right's result. From R26 on, an
// SH-4 tracking FPSCR.PR also needs node and both operands to agree on PR. A
// swap forgets the values that right cached in left's temporaries.
short SHC_CDECL try_evaluate_right_operand_first(shcgen_node *node,
                                                 shcgen_node *left,
                                                 shcgen_node *right);

// Whether node is a constant that fits a 16-bit multiply's halfword, unsigned
// if is_unsigned and else signed. One that multiplier_shift_count takes gives
// 0, since shifts and adds multiply by it.
int SHC_CDECL is_16bit_multiplier_constant(shcgen_node *node,
                                           int is_unsigned);

// The index of value's one set bit, or -1 if it has none or several.
short SHC_CDECL single_bit_position(int value);

// The shift count a multiply template takes for value. Each of 2^k,
// 2^k + 1 and 2^k - 1 gives k. They are tried in that order, so 3 gives 1.
// Any other value with exactly two bits set gives the lower bit's index.
// That is the first of amul017's two shifts. Any other value gives -1.
short SHC_CDECL multiplier_shift_count(unsigned int value);

// The instructions that a left or logical right shift by amount takes, each a
// shift by 16, 8, 2 or 1 bits. emit_constant_shift_steps emits that many.
short SHC_CDECL count_constant_shift_steps(int amount);

// Whether a left or logical right shift by amount takes at most 3
// instructions.
short SHC_CDECL is_short_constant_shift(int amount);

// Where node's bit field starts, in bytes from the start of its storage
// unit. bit_field_byte_offset gives the lowest-addressed byte that holds a
// bit of the field. bit_field_word_offset gives the aligned 16-bit word that
// holds that bit. desc->bit_offset counts from the unit's most significant
// end, and g_request->little_endian says which end has the lower address.
int SHC_CDECL bit_field_byte_offset(shcgen_node *node);
int SHC_CDECL bit_field_word_offset(shcgen_node *node);

// Emit the moves that follow node's own code: its saved operand's, then its
// result's. saved_ea is pushed under SHCGEN_PUSH_SAVED, or else moved to
// saved_reg_ea. With neither SHCGEN_PUSH_RESULT nor SHCGEN_FORCE_VALUE_PUSH,
// value moves to dest, or else to the register a target mask names. Either
// flag pushes value instead. Each of those moves needs its operands to have
// a mode. SHCGEN_FORCE_VALUE_PUSH also loads value's address into dest, where
// dest has a mode. The caller tests SHCGEN_SKIP_DEST_MOVE, and this function
// doesn't.
void SHC_CDECL move_node_result_to_destination(shcgen_node *node);

#endif // SHCGEN_EXPR_H
