// R0 is the only index register for @(R0,Rn). These choose the variable that
// the most of a statement's indexed addresses use, put it in R0, and record
// the statements that need it there.
#ifndef SHCGEN_R0_H
#define SHCGEN_R0_H

#include "shcgen_state.h"

#define SHCGEN_SERIALS_PER_BLOCK 4

// An expression serial numbers a function's top-level expressions from 1,
// as g_stmt_serial does. A list keeps its serials in ascending order. It
// ends at a zero slot, or at a null next after a full block. Its lreg
// entry owns it until a REG read frees it or a merge consumes it.
typedef struct shcgen_serial_block shcgen_serial_block;
struct shcgen_serial_block {
    shcgen_serial_block *next;
    unsigned int serial[SHCGEN_SERIALS_PER_BLOCK];
};

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcgen_lreg_entry, r0_serials) == 0x14 &&
                      sizeof(shcgen_serial_block) == 0x14,
                  r0_use_list);
#endif

// How often this statement's indexed addresses use each variable, in the
// entries before the cursor. g_deref_total counts those addresses, and each of
// them adds two uses.
extern shcgen_deref_count g_deref_counts[];
extern shcgen_deref_count *g_deref_count_cursor;
extern int g_deref_total;
// Whether move_r0_candidate_into_r0 took the address being folded.
extern int g_r0_index_handled;

// Forget the last statement's dereference counts and R0 candidate.
// g_deref_count_cursor goes back to the start of g_deref_counts, and
// g_r0_candidate, g_deref_total and g_r0_used become 0. The entries keep their
// bytes, since find_deref_count reads only those below the cursor.
void SHC_CDECL reset_r0_candidate(void);

// Set SHCGEN_MAY_CLOBBER_R0 on node if its own operation may write R0.
// That holds for floating point done in software, a call, a bit-field
// access and a division or remainder. It holds for a bitwise operation or
// a comparison with a constant operand. It also holds for a variable shift
// before SH-3 and a product of two variables before SH-2. Descriptor setup
// passes the flag up to the parent. An assignment so marked keeps no index
// of its left operand in R0.
void SHC_CDECL mark_node_clobbering_r0(shcgen_node *node);

// Return 1 if an access of type through operand must move its data
// through R0, else 0. A byte access must at a displacement of 1 to
// SHCGEN_MAX_DISP_BYTE, and a word access at one of 2 to SHCGEN_MAX_DISP_WORD.
// That is the displacement from a base register without labels, or from SP for
// a frame operand. So must an integer, pointer or float access to a
// GBR-relative symbol, unless the FPU moves the float.
int SHC_CDECL operand_access_needs_r0(shcgen_ea *operand, signed char type);

// Return the entry of g_deref_counts below g_deref_count_cursor for the
// symbol symx and the logical register |lreg|, or null. count_deref_use adds
// the entries. Only the low 16 bits of each argument are read.
shcgen_deref_count *SHC_CDECL find_deref_count(short symx, short lreg);

// Count deref toward g_r0_candidate if its address is a sum that
// classify_indexed_address_operands accepts. The dereference adds one to
// g_deref_total. count_deref_use counts a use of each of the sum's two IDs,
// even two of one variable. Of a cast or assignment on the left, the ID it
// casts or assigns is the one counted.
void SHC_CDECL count_indexed_address_operands(shcgen_node *deref);

// Count a use of id's variable in g_deref_counts. An entry there is keyed by
// symbol and by the absolute value of the logical register. A new variable
// takes the entry at g_deref_count_cursor. g_r0_candidate becomes the entry
// with the most uses, the first to reach that count on a tie.
void SHC_CDECL count_deref_use(shcgen_node *id);

// What classify_indexed_address_operands returns for a sum that @(R0,Rn)
// might address. The sum's right operand must be an ID.
#define SHCGEN_INDEX_NONE 0    // Not such a sum.
#define SHCGEN_INDEX_DIRECT 1  // The left operand is an ID.
#define SHCGEN_INDEX_WRAPPED 2 // The left casts an ID or assigns to it.

// Return the SHCGEN_INDEX_ shape of the sum of left and right, in which either
// ID could go in R0. (i = n) + p is SHCGEN_INDEX_WRAPPED.
int SHC_CDECL classify_indexed_address_operands(shcgen_node *left,
                                                shcgen_node *right);

// Try to put g_r0_candidate's variable in R0, so that node, the sum in
// *(left + right), can be folded to @(R0,Rn). One operand must be that
// variable, in a shape classify_indexed_address_operands accepts. The other
// must have a register as its value. Nothing happens where *(left + right) is
// the left operand of an assignment that may clobber R0. Otherwise a match sets
// g_r0_index_handled, even where it loads nothing. A load records the variable
// in the register cache, and R0 joins g_used_gpr_mask.
void SHC_CDECL move_r0_candidate_into_r0(shcgen_node *node,
                                         shcgen_node *left,
                                         shcgen_node *right);

// Add this statement's serial to r0_serials of g_r0_candidate's REG entry. R0
// also leaves g_used_gpr_mask, so this statement keeps R0's free range open for
// the variable. The first serial makes the entry an R0 candidate. A statement
// that set g_r0_used, another claim on R0, ends the candidacy. Without a REG
// entry nothing changes.
void SHC_CDECL record_r0_candidate_use_serial(void);

// Merge two sorted lists that share no blocks, keeping duplicate serials,
// and return the result. Both inputs are consumed: each full block is
// freed, and a partial last block is left allocated. Two null lists give
// null. Any other result ends in a zero slot, in an extra block if need be.
shcgen_serial_block *SHC_CDECL merge_r0_use_lists(
    shcgen_serial_block *left, shcgen_serial_block *right);

// Reserve R0 at each serial of list. The list holds the R0 uses of a logical
// register that won't get R0 after all. Each serial leaves R0's free ranges,
// and R0 joins g_used_gpr_mask. The list stays with its logical register.
void SHC_CDECL reserve_r0_at_serials(shcgen_serial_block *list);

#endif // SHCGEN_R0_H
