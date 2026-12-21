// SHCASM emits the record marked SHCPEP_IN_DELAY_SLOT after the
// branch that follows it in the PSD stream.
#ifndef SHCPEP_DELAY_H
#define SHCPEP_DELAY_H

#include "shcpep_types.h"

// Fill branch slots throughout the block list from head. An earlier
// instruction stays in place with its slot flag set. A candidate from
// the target takes the branch's place and the branch moves forward.
// The SH-1 has no delay slot on a conditional branch.
void SHC_CDECL fill_branch_delay_slots(shcpep_node *head);

// Search backward from rec inclusive within block. Skip labels, line
// records, switch markers, CTBL, CENT, ENTER, CASEJMP, empty slots and
// unlabeled ADD #0. At the first slot even ADD #0 is a candidate.
// Return null at a call, an R10 barrier or exhaustion. The caller
// checks conflicts.
shcpep_psd *SHC_CDECL find_previous_slot_candidate(shcpep_node *block,
                                                   shcpep_psd *rec);

// Start with the branch masks set for the branch and any records
// already passed over. Search backward from candidate, adding the
// effects of intervening instructions. Mark a suitable one in place.
// For a conditional jump also set SHCPEP_HAS_DELAY_SLOT on the jump.
// Return the last disjointness test, or 0 if none ran. A 1 suppresses
// the target search even when a further restriction prevented a move.
char SHC_CDECL select_delay_slot_record(shcpep_node *block,
                                        shcpep_psd *candidate);

// Try to fill the slot of a JUMPT or JUMPF ending block. The unlabeled
// fall-through path must reach the target or rejoin the taken path at
// a common successor. A moved instruction must run on both paths and
// cross every intervening record. Another reference to either entry
// rules out the move. On success branch points at the moved instruction
// and the affected labels have their new stack travel.
void SHC_CDECL fill_cond_branch_slot_from_target(shcpep_node *block,
                                                 shcpep_psd *branch);

// Find the first instruction after label in block, skipping empty slots,
// LINE, CTBL, CENT, switch markers and unlabeled ADD #0. Return null on
// a null argument, no instruction or one that cannot move. A MOVI
// without labels stays if it feeds an adjustment of SP or ends the
// block, where its reader may lie beyond the search.
shcpep_psd *SHC_CDECL find_slot_candidate_after_label(shcpep_node *block,
                                                      shcpep_psd *label);

// Move branch one record forward in the last node of block. Append a
// node if branch occupies its last slot. Transfer source to the old
// branch position, empty the source and mark both records. Leave the
// records alone on a null argument or an occupied next slot.
void SHC_CDECL move_record_into_branch_slot(shcpep_psd *source,
                                            shcpep_node *block,
                                            shcpep_psd *branch);

// Apply moved's stack travel in bytes to the initial LABEL, CLABEL
// or DLABEL of target and, if distinct, extra. A push adds its width,
// a pop subtracts it and ADD #imm,SP subtracts imm. A null moved or
// target leaves both blocks alone. extra may be null.
void SHC_CDECL adjust_label_sptravel_for_moved_record(
    shcpep_psd *moved, shcpep_node *target,
    shcpep_node *extra);

// Count the current function's saved general, floating, MAC and system
// registers. Saving PR is a separate flag and contributes nothing.
short SHC_CDECL count_function_saved_registers(void);

// For EXIT and RETURN, 0 leaves the slot empty and 1 requires checking
// the epilogue's registers. A RETURN with two or more saves returns the
// count. Its slot need only avoid R1 in addition to PC. Other opcodes
// return the count unchanged.
short SHC_CDECL classify_branch_rewrite_mode(shcpep_psd *rec);

// Two words each, in the same layout as the common masks. A backward
// search adds each intervening record to the branch. A search from the
// target puts the candidate here while testing each intervening record
// in the common masks.
extern unsigned int g_branch_use_mask[2];
extern unsigned int g_branch_def_mask[2];

// Add the epilogue's constraints to both branch masks. A stack release
// of 128 bytes or more needs R1 and omits PR even when PR was saved.
void SHC_CDECL add_epilogue_register_masks(void);

// Add the inputs of a compare, test or DT to the branch use mask and
// SR to both masks. DT also adds its register to both. Return 1 for
// such a record or 0 with the masks unchanged.
char SHC_CDECL accumulate_compare_test_record_masks(shcpep_psd *rec);

// Return 1 if neither the branch nor the common pair defines a register
// in the other pair's use mask. Otherwise return 0.
char SHC_CDECL delay_slot_masks_disjoint(void);

extern char g_fmt_cond_slot_start[];
extern char g_fmt_cond_slot_end[];
extern char g_fmt_mvcode_start[];
extern char g_fmt_mvcode_end[];

#endif // SHCPEP_DELAY_H
