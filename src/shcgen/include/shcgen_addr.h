// Operands and their label terms: making, copying, freeing and comparing them,
// and folding an address's sum or difference into one operand.
#ifndef SHCGEN_ADDR_H
#define SHCGEN_ADDR_H

#include "shcgen_state.h"

// An address fold's result. A match still has its labels checked, and its
// displacement unless SKIP_DISP_CHECK is set.
#define SHCGEN_FOLD_MATCHED 1
#define SHCGEN_FOLD_SKIP_DISP_CHECK 4
#define SHCGEN_ADDR_CLASS_COUNT 9 // Each side of the address fold tables.

// The rules fold_address_add and fold_address_sub fold by. The first index is
// the left operand's SHCGEN_ADDR_ class, and the second the right's. 0xff is
// no fold.
extern unsigned char g_add_fold_kind[SHCGEN_ADDR_CLASS_COUNT]
                                    [SHCGEN_ADDR_CLASS_COUNT];
extern unsigned char g_sub_fold_kind[SHCGEN_ADDR_CLASS_COUNT]
                                    [SHCGEN_ADDR_CLASS_COUNT];

// A folded frame address stays on its side of the frame base. A local's
// stays at SHCGEN_LAST_LOCAL_DISP or below, and an argument's at 0 or up.
#define SHCGEN_LAST_LOCAL_DISP SHCGEN_FRAME_START

// A fold table's 0xff, read as a signed char: no fold.
#define SHCGEN_NO_ADDRESS_RULE (-1)

// combine_label_ref_lists's add: whether it adds the right list's terms or
// subtracts them.
#define SHCGEN_LABEL_ADD 1
#define SHCGEN_LABEL_SUBTRACT 0

// The most label nodes a folded address may have. pool_literal_matches tracks
// a literal's labels in 20 slots, and each node takes two, whether or not its
// lab1 is set.
#define SHCGEN_MAX_FOLDED_LABEL_NODES 10

// Fold node, an ADD or SUB, into one address in node->desc->value. Only a node
// of int, long, pointer or array type folds. A nonzero result is
// SHCGEN_FOLD_MATCHED, maybe with SHCGEN_FOLD_SKIP_DISP_CHECK. node then emits
// no template of its own, though its children are still evaluated. The
// address's registers are charged to node, and join g_used_gpr_mask. A folded
// immediate that the register cache holds becomes its register, which is marked
// SHCGEN_CACHE_IN_USE. A result of 0 can still leave what fold_address_add and
// move_r0_candidate_into_r0 did to the operands, transfers included. Any other
// op ends the run with SHCGEN_MSG_BAD_ADDRESS_FOLD.
short SHC_CDECL fold_address_add_sub(shcgen_node *node,
                                     shcgen_node *left,
                                     shcgen_node *right);

// Fold node, the ADD of left and right, into one address in node->desc->value.
// g_add_fold_kind gives the rule for their classes. Return SHCGEN_FOLD_MATCHED,
// maybe with SHCGEN_FOLD_SKIP_DISP_CHECK, or 0 for no fold.
// fold_address_add_sub still judges a match. A register holding a constant or
// symbol addend can replace the addend, even when the result is 0. It then
// joins g_used_gpr_mask, marked SHCGEN_CACHE_IN_USE, and g_content_hit stays
// set. Otherwise g_content_hit ends as it began. A fold that loads an operand
// into R0 sets g_r0_used. An entry of g_add_fold_kind that names no rule ends
// the run with SHCGEN_MSG_BAD_ADDRESS_FOLD.
short SHC_CDECL fold_address_add(shcgen_node *node,
                                 shcgen_node *left,
                                 shcgen_node *right);

// Fold node, left less right, into one address or immediate in
// node->desc->value. g_sub_fold_kind gives the rule for their classes. The
// result has a label list of its own. Return SHCGEN_FOLD_MATCHED, maybe with
// SHCGEN_FOLD_SKIP_DISP_CHECK, or 0 with nothing changed. An entry of
// g_sub_fold_kind that names no rule ends the run with
// SHCGEN_MSG_BAD_ADDRESS_FOLD.
short SHC_CDECL fold_address_sub(shcgen_node *node,
                                 shcgen_node *left,
                                 shcgen_node *right);

// Make node, the sum of left and right under a dereference, @(R0,Rn). The
// base is left if classify_address_operand calls it SHCGEN_ADDR_REG, and
// right otherwise. A transfer loads the other operand, the offset, into R0, and
// g_r0_used is set. Return 1 if it did. Return 0 and leave the sum alone in
// four cases:
//
//   - A store through the sum needs R0 for itself.
//   - The offset has no labels, and @(disp,Rn) reaches it: it is at most
//     SHCGEN_MAX_DISP_BYTE, WORD or LONG, by the access's width. On a
//     temporary base, one up to SHCGEN_MAX_ADD_IMMEDIATE is left too.
//   - The offset has a destination already.
//   - The base, evaluated after the offset, uses R0 as a temporary.
short SHC_CDECL fold_large_displacement_into_r0_index(
    shcgen_node *node, shcgen_node *left,
    shcgen_node *right);

// Return 1 if disp is a multiple of the alignment access->type needs, else 0.
// No type aligns to more than four bytes, so a displacement's low byte is
// enough.
short SHC_CDECL displacement_aligned_for_type(shcgen_node *access,
                                              unsigned char disp);

// Return 1 if operand has more than SHCGEN_MAX_FOLDED_LABEL_NODES label nodes,
// else 0. Only an indirect, immediate, displacement or direct memory operand
// can give 1.
int SHC_CDECL ea_label_list_too_long(shcgen_ea *operand);

// Return the number of nodes in the label list from pair, or 0 for null.
// Each node holds a pair of labels. The SUA writer stops at a zero label,
// but this count goes on past it.
int SHC_CDECL count_label_refs(const shcgen_label_ref *pair);

// Return 1 if the address folded into node->desc->value can stay folded, else
// 0. The dereference that uses the address gives the access. Between them may
// stand casts, sums and differences whose type is an int, long, pointer or
// array. Under a dereference, labels or a nonzero skip_disp_check keep the
// fold, and otherwise the access's type must allow the displacement. Without
// a dereference, only a frame slot's address stays folded.
short SHC_CDECL displacement_ok_for_dereference(shcgen_node *node,
                                                int skip_disp_check);

// Return the SHCGEN_ADDR_ class of operand's result, by which g_add_fold_kind
// and g_sub_fold_kind choose a fold, or SHCGEN_ADDR_NONE. An address in a
// register with labels is R0_DISP or REG_DISP, even at displacement 0.
short SHC_CDECL classify_address_operand(shcgen_node *operand);

// Return list's nodes to the pool. list may be null. pool_free links a
// returned slot through its first word, which is a node's next. So each
// node goes back only after the nodes it links to.
void SHC_CDECL free_label_ref_list(shcgen_label_ref *list);

// Return a new list of left's label terms, then right's, or null if none
// remain. The caller owns it. right's terms are negated when add is
// SHCGEN_LABEL_SUBTRACT. left and right, either of which may be null, stay as
// they were. Opposite terms cancel only when both lists are given. Terms then
// cancel within either list as well as across the two.
shcgen_label_ref *SHC_CDECL
combine_label_ref_lists(shcgen_label_ref *left,
                        shcgen_label_ref *right, int add);

// Return ea and each node of its label list to the pools. A null ea does
// nothing.
void SHC_CDECL free_ea(shcgen_ea *ea);

// Clear operand, then set each field its parameters name. operand takes
// the labels pointer itself, not a copy of the list.
void SHC_CDECL fill_ea(shcgen_ea *operand, unsigned char type, signed char base,
                       signed char index, signed char misc, int disp,
                       shcgen_label_ref *labels);

// Return a copy of src from alloc_zeroed, made as copy_ea_into makes one.
// free_ea frees it. The result is never null, since alloc_zeroed ends the run
// when it can't allocate.
shcgen_ea *SHC_CDECL copy_ea(const shcgen_ea *src);

// Copy src into dst, whose old label list isn't freed. For a direct memory,
// immediate, indirect or displacement operand, dst gets its own copy of src's
// label list. Any other mode's labels field is copied as it is. A double
// immediate keeps its second word there. Any other list is then shared by dst
// and src.
void SHC_CDECL copy_ea_into(shcgen_ea *dst, const shcgen_ea *src);

// Return a new operand, whose type is mode with the flags type_flags. Its base,
// index, disp and labels are as given, and its misc is 0. The operand takes
// over labels, and free_ea frees both. The result is never null, as copy_ea's
// isn't.
shcgen_ea *SHC_CDECL new_ea_operand(unsigned char mode, signed char base,
                                    signed char index, int disp,
                                    unsigned char type_flags,
                                    shcgen_label_ref *labels);

// Return a new immediate operand that names label labno and nothing else,
// as a jump's target. free_ea frees it with its label term. The result is
// never null, as copy_ea's isn't.
shcgen_ea *SHC_CDECL make_label_operand(short labno);

// The original's second copy of make_label_operand, with the same result.
shcgen_ea *SHC_CDECL new_label_operand(short labno);

// Make ref a list of one node, holding lab0 and lab1.
void SHC_CDECL fill_label_ref(shcgen_label_ref *ref, short lab0, short lab1);

// Return the next label number, and count it in g_request->label_count. A
// number past SHCGEN_LABEL_MAX ends the run
// with SHCGEN_MSG_TOO_MANY_SYMBOLS.
short SHC_CDECL make_new_label_number(void);

// Return a copy of the list at src, or null for an empty list. Each node comes
// from alloc_zeroed, and free_label_ref_list frees them.
shcgen_label_ref *SHC_CDECL copy_label_ref_list(shcgen_label_ref *src);

// Return 1 if a and b are alike in every field, their label lists compared
// term by term, else 0. A null or volatile operand equals nothing, itself
// included.
short SHC_CDECL operands_equal(shcgen_ea *a, shcgen_ea *b);

// Return 1 if a and b have the same sequence of lab0 and lab1 pairs,
// including two empty lists. Return 0 otherwise.
short SHC_CDECL label_lists_equal(shcgen_label_ref *a,
                                  shcgen_label_ref *b);

#endif // SHCGEN_ADDR_H
