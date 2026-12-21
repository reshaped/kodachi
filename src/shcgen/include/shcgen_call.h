// The planning of calls: where each argument goes, the registers a call takes
// and clobbers, and the checks and templates of a builtin's call.
#ifndef SHCGEN_CALL_H
#define SHCGEN_CALL_H

#include "shcgen_state.h"

#if SHC_RELEASE >= 5103
// The last record of g_current_aux_record->calls, or null.
extern shcgen_call_record *g_last_call_record;
#endif

// Plan call, a CALL. Its first child is the callee. The ARG node after that
// holds the arguments, the last C argument first, then E_ARG. An ordinary call
// plans both. A builtin, which call->desc->builtin names, plans only ARG's
// children, and charges its template's registers to call. _builtin_asm plans
// neither, and charges what an ordinary call clobbers. Its argument, if not a
// constant, ends the run with SHCGEN_MSG_ASM_NEEDS_CONSTANT. The register cache
// forgets all it holds at an ordinary call, _builtin_asm, _builtin_sleep or a
// trap, and its variables at most other builtins.
//
// A builtin the target lacks reports SHCGEN_MSG_UNSUPPORTED_TARGET or
// SHCGEN_MSG_RESERVED_NAME. From R26 on, it is then planned as an ordinary
// call, and R10 expands it all the same. Every path leaves call with
// SHCGEN_SKIP_TEMPLATE and SHCGEN_FORCE_OPERANDS, since the ARG node emits the
// call or the builtin's template.
void SHC_CDECL prepare_call_node(shcgen_node *call);

// Append a record of node, a CALL, to g_current_aux_record->calls, and count
// it in call_count. The operand that holds callee's result decides the
// record's fields.
//
// A constant address of one label gives the record callee's label, and on an
// SH-4 sets SHCGEN_CALL_RECORD_SH4 in flags. reg_mask then takes the call's
// busy registers from R8 and FR12 up, and in R03 the arguments' target
// registers too. When optimizing, it keeps of the registers REG gives out only
// those live at g_stmt_serial. Without an FPU it holds no FPR.
//
// Any other constant address, @Rn and @(0,Rn) give flags and reg_mask -1 and
// label 0. A frame slot, or any other operand, leaves the record 0.
#if SHC_RELEASE >= 5103
void SHC_CDECL record_call_registers(shcgen_node *node,
                                     shcgen_node *callee);
#endif

// Check the immediate argument of args' builtin, at the position its
// g_builtin_info flags give. A nonconstant reports SHCGEN_MSG_BAD_BUILTIN_ARG,
// becomes the constant 0 and emits no template. A constant out of range
// reports SHCGEN_MSG_IMMEDIATE_RANGE, and one out of alignment
// SHCGEN_MSG_IMMEDIATE_ALIGN. Either is masked in desc->value, and the node's
// IL value keeps the original.
void SHC_CDECL check_builtin_immediate_argument(shcgen_node *args);

// Check args, the arguments of a trapa_svc call. The list runs in reverse and
// ends with the value for R0, the trap number and E_ARG. Fewer than those two
// report SHCGEN_MSG_BUILTIN_ARG_COUNT. Constants of int 0 then pad the list at
// its front, so an existing trap number keeps its place. More arguments than
// R4 to R7 can take report it too, and are kept. An argument of the wrong type
// reports SHCGEN_MSG_BAD_BUILTIN_ARG and becomes an int. Any other builtin's
// args are left alone.
void SHC_CDECL check_trapa_svc_arguments(shcgen_node *args);

// Move the value of each argument of args out of the GPRs a later argument uses
// as temporaries. The new place is a GPR, R0 to R3 first, or a frame slot when
// none is free. The GPR joins g_used_gpr_mask. A register in g_var_gpr_mask
// never counts as a conflict, so the caller first takes out of that mask the
// ones that should. R15 never counts.
void SHC_CDECL
move_builtin_arguments_clobbered_by_later_ones(shcgen_node *args);

// Return the template for the builtin call whose argument list is args, from
// the run g_builtin_info gives the builtin. before_operands is 1 for the first
// choice, made before the arguments are evaluated. It is 0 for the final
// choice of a SHCGEN_BUILTIN_RESELECT builtin, made from their operands.
// args->child is the last C argument, since the list runs in reverse.
shcgen_tmpl_header *SHC_CDECL
select_builtin_template(signed char before_operands, shcgen_node *args);

// Plan call as an ordinary one: its callee, its arguments, its result and the
// registers it clobbers. The callee starts from the call's busy registers and
// frame top, and the arguments from the callee's. So the arguments' frame
// temporaries can't overwrite the callee's. A float or double result is in FR0
// or DR0 where the FPU has it, and any other float, integer or pointer in R0. A
// struct, or a double through memory, has no register. The registers the call
// clobbers join g_used_gpr_mask and g_used_fpr_mask, the register cache forgets
// all it holds, and g_r0_used is set.
// In R10 this is part of prepare_call_node.
#if SHC_RELEASE != 5010
void SHC_CDECL prepare_ordinary_call(shcgen_node *call);
#endif

// Keep each argument of arg_list whose target register an argument after it
// uses as a temporary. The value is pushed if it has no addressing mode or
// uses a register a call clobbers, and emit_call_node pops it into the target
// before the call. Otherwise the value waits in dest, and emit_call_node loads
// it into the target. The last skip_last arguments before E_ARG aren't kept,
// though the temporaries of the first of them count. Nor are those a prototype
// limit puts on the stack.
void SHC_CDECL save_register_arguments_clobbered_by_later_ones(
    shcgen_node *arg_list, int skip_last);

// Plan args, the ARG node of the call args->parent. Each argument gets a target
// register or SHCGEN_PUSH_RESULT, in C order, and is then evaluated in list
// order, the last C argument first. One whose target a later argument clobbers
// is kept, and the callee's result moves out of the arguments' way. Where the
// list holds a call itself, the register cache forgets what an argument with a
// target put there. choose_call_registers then picks the call's own registers.
// Where SHCGEN_TRACK_PR holds, args asks for an FPRSET unless FPSCR.PR is known
// clear, and g_fpscr_pr ends SHCGEN_FPSCR_PR_UNKNOWN.
void SHC_CDECL prepare_argument_list_node(shcgen_node *args);

// Choose the scratch registers emit_call_node needs for call. In the ARG
// node's template_regs, [0] takes the call's target unless the callee is
// already @Rn. [1] releases more than SHCGEN_MAX_SP_IMMEDIATE bytes after the
// call, and [2] and [3] are the FPRSET's temporaries. Neither [0] nor [1]
// replaces a register it holds. call's template_move_regs[1] forms the pointer
// to a struct or memory double result, unless R15 is that pointer.
// pushed_bytes is the stack arguments' bytes, or -1 to count the push flags.
// return_size is the bytes of a discarded result's slot.
void SHC_CDECL choose_call_registers(shcgen_node *call,
                                     int pushed_bytes,
                                     int return_size);

// Give each argument of args a target register or SHCGEN_PUSH_RESULT, in C
// order from the list's end. The first skip C arguments get neither.
// Integers, pointers and software floats take R4..R7. Hardware floats take
// the request's argument FRs from FR4. From R26 on, an SH-4 double takes a
// pair. The rest go on the stack, with those that SHCGEN_CALL_LIMIT_ARGS
// puts there. Each target joins g_used_gpr_mask or g_used_fpr_mask. Each
// argument's need_regs takes the need_regs of the arguments after it.
void SHC_CDECL assign_argument_registers(shcgen_node *args,
                                         int skip);

// Return 1 if arg's call uses the stack, else 0. arg is the call's
// SHCGEN_IL_ARG node. The stack is used if an argument is pushed with no
// target register, or if the call returns a struct or a double through memory.
// A null arg, or a node of another op, gives 0.
int SHC_CDECL call_arguments_use_stack(shcgen_node *arg);

#endif // SHCGEN_CALL_H
