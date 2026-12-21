// A jump after the caller's epilogue lets the callee return straight
// to the caller's caller. These passes use the function at g_cur_func_idx
// and the blocks starting at g_current_node_list.
#ifndef SHCPEP_TAIL_H
#define SHCPEP_TAIL_H

#include "shcpep_types.h"

// SHCGEN passes on SHCMDL's tail call mark only if the call has
// no argument on the stack.
#define SHCPEP_TAIL_CALL 0x80

// Replace each marked CALL, BSR or JSR with an epilogue and a jump.
// If the adjustment needs R1, skip a JSR @R1 and the rest of its block.
// From R03 on, each replacement sets SHCPEP_AUX_EXPANDED_TAIL_CALL.
//
// Delete the call through the first RETURN, EXIT or JUMP in its block.
// If the call ends the block, also delete such a terminator in the
// following block's first slot. Release the label reference of each
// RETURN or JUMP removed. Nodes after the call's node form a new block.
// Set target_labno for a direct jump. For a JMP mark the end of
// the block so the fallthrough pass cannot merge its successor.
// Removing a terminator also clears the block's flags for a direct
// jump or its target_labno for a JMP.
//
// If allocation flushes the call's block, discard the new epilogue
// and return at once. Later tail calls and PR saves stay as they are.
// Otherwise finish with drop_pr_save_restore_if_no_calls.
// From R31 on, removing an EXIT also triggers fold_single_slot_push
// and then fold_single_slot_pop.
void SHC_CDECL expand_tail_calls_into_epilogue_jumps(void);

// Return the number of nodes needed for one epilogue and its jump.
// Count a pop per saved register, including PR unless SHCPEP_OMIT_PR_SAVE
// is set. Releasing frame_size + exit_sp_adjust bytes takes no record
// for zero, two with R1 and one otherwise.
int SHC_CDECL count_tail_call_epilogue_nodes(void);

// Supply count_tail_call_epilogue_nodes() empty nodes linked by next.
// Write the adjustment to R15, then the pops for the saved registers.
// FPSCR, FPUL, MACL, MACH and PR precede FR0 to FR15 and then R0 to R15.
// Each record takes the call's source position. The jump takes a copy
// of the target operand. Allocation can flush leading blocks.
// Return 1 for CALL converted to JUMP or BSR to BRA. Return 0 for
// JSR converted to JMP. For any other opcode the originals return
// an uninitialized byte and the native build returns 0.
unsigned char SHC_CDECL build_tail_call_epilogue_records(
    shcpep_node *node, shcpep_psd *call_rec);

// Require an FLABEL and no CALL, BSR, BSRF, JSR or TRAPA. If the
// function lacks SHCPEP_OMIT_PR_SAVE, set it and delete every
// STS.L PR,@-R15 and LDS.L @R15+,PR.
void SHC_CDECL drop_pr_save_restore_if_no_calls(void);

#if SHC_RELEASE >= 5031
// Return the byte displacement from R15 for frame offset disp. Start
// with frame_size + sp_travel + disp. For negative disp add 4.
// Otherwise add four bytes per saved register, including PR unless omitted.
// Interrupt handlers on their own stack exclude R0 and R15. This
// count uses the full function index. frame_offset_to_sp_displacement
// narrows the index to a short for the same count.
int SHC_CDECL tail_frame_displacement(int disp, int sp_travel);

// Add four bytes of stack travel to each LABEL, CLABEL and DLABEL
// in head's node chain and the blocks linked from head by next_block.
void SHC_CDECL adjust_tail_label_sptravel(shcpep_node *head);

// In a four-byte frame, turn the first eligible store after ENTER
// into a push and set frame_size to zero. The record after ENTER must
// have misc bit 0x80 and store a register to @R15 with MOV.L or to frame
// offset -8 at the stack top with a longword MOV_LOC. A marked MOV
// or MOV_LOC that fails the test ends the search in that block.
// So does an ENTER for a frame of any other size. Any other next
// record, or none, lets the search continue. Adjust label travel
// from the start of ENTER's node.
void SHC_CDECL fold_single_slot_push(void);

// Turn the first MOV.L or longword MOV_LOC from the stack top to
// a register followed by ADD #4,R15 into a pop. Delete the ADD,
// which must be nonvolatile and have no label. The push need not
// have succeeded.
void SHC_CDECL fold_single_slot_pop(void);

// The pop pass has its own byte counts indexed by the size in flg.
extern signed char g_aux_access_size_bytes[4];
#endif

#endif
