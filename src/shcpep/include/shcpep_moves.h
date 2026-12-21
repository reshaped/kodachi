// Local rewrites walk a block's chain of nodes. Slot indices count
// from zero in each node. Deletion leaves a DUMMY in place.
#ifndef SHCPEP_MOVES_H
#define SHCPEP_MOVES_H

#include "shcpep_state.h"

// An indexed or GBR-relative MOV fixes R0 in its encoding. A byte or
// word MOV with a displacement also fixes R0 unless the displacement
// is zero, when the assembler can use plain indirect addressing.
//
// The first test of a mode can also save it. VC4.1 keeps different
// operands in the long and short arms of the copy passes. A read
// expression and the later uses of its result must agree.
#define SHCPEP_MOV_LONG_R0(read_src, read_dst, src, dst)                       \
    ((read_src) == SHC_EA_INDEXED || (read_dst) == SHC_EA_INDEXED ||           \
     (src) == SHC_EA_GBR_REL || (dst) == SHC_EA_GBR_REL)
#define SHCPEP_MOV_SHORT_R0(rec, read_src, src)                                \
    (((read_src) == SHC_EA_DISP && (rec)->u1.ea1->disp != 0) ||                \
     (SHC_EA_MODE((rec)->u2.ea2) == SHC_EA_DISP &&                             \
      (rec)->u2.ea2->disp != 0) ||                                             \
     SHCPEP_MOV_LONG_R0(src, SHC_EA_MODE((rec)->u2.ea2), src,                  \
                        SHC_EA_MODE((rec)->u2.ea2)))
#define SHCPEP_MOV_FIXES_R0(rec)                                               \
    (((rec)->flg & SHC_SIZE_MASK) == SHC_SIZE_LONG                             \
         ? SHCPEP_MOV_LONG_R0(                                                 \
               SHC_EA_MODE((rec)->u1.ea1), SHC_EA_MODE((rec)->u2.ea2),         \
               SHC_EA_MODE((rec)->u1.ea1), SHC_EA_MODE((rec)->u2.ea2))         \
         : SHCPEP_MOV_SHORT_R0(rec, SHC_EA_MODE((rec)->u1.ea1),                \
                               SHC_EA_MODE((rec)->u1.ea1)))

// VC4.1 in R10 to R03 tests JSR and BSR before CALL in the address and copy
// passes. IS_CALL_OP tests CALL first.
#define SHCPEP_MOVE_CALL(op)                                                   \
    ((op) == SHC_OP_JSR || (op) == SHC_OP_BSR || (op) == SHC_OP_CALL ||        \
     (op) == SHC_OP_TRAPA || (op) == SHC_OP_BSRF)

#if SHC_RELEASE >= 5104
// From R04 on, -goptimize stops the search for the last use of the
// old value at any call or trap. The test can read rec repeatedly.
#define SHCPEP_GOPTIMIZE_BARRIER(rec)                                          \
    (g_driver_info->iop_enabled != 0 && SHCPEP_MOVE_CALL((rec)->op))
#endif

// Defer the increments and decrements that SHCGEN marks with
// SHCPEP_POST_UPDATE. Look for a marked MOV to a register and a marked
// successor. Try a memory update first for a load without an address
// update. If that fails, even a load can start either copy pattern.
// The successor's opcode selects the pattern without checking registers.
void SHC_CDECL defer_post_increments(shcpep_node *node);

// Pass the MOV at node->recs[index] as load. The next slots must hold
// an update, a store to the same address at the same width and the
// inverse update. The update is ADD #imm or MOVI followed by ADD or SUB.
//
// Move the update and store after the last read of the old value before
// the next write. A CALL in that scan prevents the move. Drop the
// inverse update and return 1 on success. Return 0 with the records
// intact on failure. Treat the common register masks as scratch in
// either case. A call or trap under -goptimize stops the scan from
// R04 on. R10 also stops wherever SHCPEP_R10_BARRIER holds.
char SHC_CDECL defer_memory_post_increment(shcpep_node *node,
                                           shcpep_psd *load,
                                           int index);

// In both copy patterns, copy is the MOV at node->recs[index]. Take
// its first operand's base as the source register. Redirect reads of
// the copy to that register, move the update past those reads and
// delete the MOV. Stop if the scan encounters an encoding fixed to
// the copy in R0, or if the source is read at the last use. From R03
// on, a call never counts as that use. A call can therefore still
// name the deleted copy. From R04 -goptimize stops both passes at a
// call or trap.
//
// For a following ADD, the copy must be overwritten later unless the
// search reaches the chain's end and the copy is in R0 through R3.
// Even then a remapped copy requires an overwrite unless the ADD also
// carries SHCPEP_REMAP_MARK.
void SHC_CDECL defer_add_after_copy(shcpep_node *node,
                                    shcpep_psd *copy, int index);

// For a following MOVI, require a marked ADD or SUB after it and a
// later overwrite of the copy. Keep the copy if the last read also
// names the update's first operand. Move the MOVI with the update. A call
// that clobbers the update's first operand can end the search before
// its own use of the copy counts, even before R03.
void SHC_CDECL defer_movi_add_after_copy(shcpep_node *node,
                                         shcpep_psd *copy,
                                         int index);

// Copy the extension at node->recs[ext_index] to the earlier slot dst.
// Pass its index in its own node as dst_index. The gap must be less
// than SHCPEP_NODE_CAPACITY slots.
//
// Find the first later instruction naming either extension register.
// If it names the destination, copy the intervening slots too. Include
// that instruction only if it names the destination alone. No follower
// is renamed or checked against the MOVI register. Return the slot
// after the last copy.
shcpep_psd *SHC_CDECL move_extension_and_shift_followers(
    shcpep_node *node, shcpep_psd *extension,
    shcpep_psd *dst, int ext_index, int dst_index);

// Drop a repeated EXTS or EXTU at the same width. A MOV.B or MOV.W load
// counts as the first EXTS. A call or a write to the result ends the
// search. If the second extension writes another register, require a
// later overwrite and redirect reads up to it. A conflict over R0 keeps
// the extension but leaves earlier reads redirected.
void SHC_CDECL delete_redundant_extensions(shcpep_node *node);

// Let a byte or word MOV store the input of EXTS or EXTU directly.
// Delete the extension only if the result is overwritten later and the
// intervening reads can use the source at the store's width. Stop
// looking for the store at a call, a write to either register or
// any other read of the result. If the extension and store both
// carry SHCPEP_REMAP_MARK, a call that can overwrite the result
// sets check_write for call_register_effect. Every later pair keeps
// that setting until this pass returns.
void SHC_CDECL delete_extensions_before_narrow_stores(shcpep_node *node);

// Fold a nonvolatile ADD to Rn into a later load from @Rn or @(0,Rn).
// Rn must differ from SP. The load or a later write must replace the
// address before another read. MOV accepts a displacement of 1 through
// 15 times the access width, with R0 as destination for bytes and words.
// MOV and FMOV accept a register addend when either it or Rn is R0.
// A call, trap or write to the register addend ends the search. R10
// stops here and in copy retargeting where SHCPEP_R10_BARRIER holds.
// Delete the folded ADD.
void SHC_CDECL fold_address_add_into_following_load(shcpep_node *node);

// Retarget a MOV_LOC, MOVI, MOV, FMOV, EXTS or EXTU when the first use
// of its result copies it to a register. MOV and FMOV count as copies.
// At the same width EXTU counts after EXTU, EXTS after other producers.
//
// The destination must be free until the copy and the result dead
// from there to a known overwrite. A call, trap or write to the
// result ends the search. Delete the copy. If the producer is a
// MOV from that destination, delete both. Keep a MOV whose
// encoding fixes its destination at R0.
void SHC_CDECL retarget_result_to_copy_destination(shcpep_node *node);

// The four load and store passes require a nonnull first node. They
// trace records with SHCPEP_TRACE_SCAN and whole lists with
// SHCPEP_TRACE_NODES. Only delete_dead_stores uses SHCPEP_TRACE_SCAN
// for its final list and closing message.
extern char g_str_code_ptr[];
extern char g_str_compare_cp[];
extern char g_str_delload_start[];
extern char g_str_delload_end[];
extern char g_str_delmemld_start[];
extern char g_str_delmemld_end[];
extern char g_str_delstld_start[];
extern char g_str_delstld_end[];
extern char g_str_delstore_start[];
extern char g_str_delstore_end[];

// Delete a MOV, FMOV or MOV_LOC to a register when another such move
// overwrites it at the same width before use. Keep volatile reads and
// loads that update an address register. A MOV or FMOV that uses the
// register in its source address counts as a use even if it overwrites
// the register.
void SHC_CDECL delete_redundant_loads(shcpep_node *node);

// Reuse a memory load while its address and result survive. Delete a
// reload of the same width into the same register. Only a long reload
// can become a copy into another register of the same class. These
// passes group FR0 through FR15, FPUL and FPSCR together and treat all
// other registers as a second class.
void SHC_CDECL delete_redundant_memory_loads(shcpep_node *node);

// After a long move from a register to memory or another register,
// use the original register as the source of later long moves from
// that destination. Require the same register class as for repeated
// loads. Delete a move back to the source or a register self-copy.
void SHC_CDECL delete_store_load_pairs(shcpep_node *node);

// Delete a nonvolatile MOV, FMOV or MOV_LOC store when a later store
// replaces it at the same address and width. Keep it if either operand
// updates an address register. An intervening memory access or a
// change to the address ends the search. So does either operand
// naming the destination, any call or trap, ASM, SLEEP or CASEJMP.
// In R10 all four passes also stop at SHCPEP_R10_BARRIER.
void SHC_CDECL delete_dead_stores(shcpep_node *node);

// For a nonvolatile ADD #imm,SP in the chain from node, consider only
// the first subsequent nonvolatile ADD #imm,SP or EXIT. EXIT releases
// exit_sp_adjust plus frame_size bytes. Crossing an SP use, call or
// trap requires two positive adjustments with both mixed-sign bits
// clear. If each adjustment is positive or marked mixed, a nested
// release on either side prevents the merge. Return the candidate or
// null if absent or incompatible. fold_add_immediates checks the sum.
shcpep_psd *SHC_CDECL find_next_stack_adjust(shcpep_node *node,
                                             shcpep_psd *first);

// Before replacing later's immediate, carry first's nested-release and
// mixed-sign bits into later. Opposite signs also set the mixed-sign
// bit. The sum argument is unused.
void SHC_CDECL merge_sp_add_flags(shcpep_psd *first,
                                  shcpep_psd *later, int sum);

// Pass the block head and the CMP/EQ #0,Rn or TST Rn,Rn before a
// conditional branch. Fold a preceding ADD #-1,Rn into DT at the test,
// looking back across nodes and past DUMMY, LINE, BBGN and BEND.
// The driver excludes SH1 and never passes CMP/PL. The helper would
// fold it too, changing its positive test to a test for zero.
void SHC_CDECL fold_decrement_test_into_dt(shcpep_node *node,
                                           shcpep_psd *test);

// Replace a matched test with DT at its original source position.
// Copy the ADD destination before deleting the ADD. Free the test's
// second operand. The first remains allocated after replacement.
void SHC_CDECL convert_test_to_dt(shcpep_psd *test,
                                  shcpep_psd *add);

#endif // SHCPEP_MOVES_H
