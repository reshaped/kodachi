// Register masks, and the choice of a free GPR, FR or DR for a value or a move
// to work in.
#ifndef SHCGEN_REG_CHOICE_H
#define SHCGEN_REG_CHOICE_H

#include "shcgen_state.h"

// The bits of R15, the stack pointer, and of every other GPR.
#define SHCGEN_SP_MASK 0x8000
#define SHCGEN_NON_SP_GPR_MASK 0x7fff

// FR4's bit number, and the bits of the count argument FRs from FR4, as the
// request's extra_reg gives them.
#define SHCGEN_FIRST_ARG_FR (SHC_REG_FR4 - SHC_REG_FR0)
#define SHCGEN_ARG_FPR_MASK(count) (((1 << (count)) - 1) << SHCGEN_FIRST_ARG_FR)

// A mask of both banks holds R0..R15 in bits 0 to 15 and FR0..FR15 in bits 16
// to 31. These make one of a GPR mask, of an FPR mask and of the two. They
// sign-extend the GPR word, as the originals do wherever these are used, so
// R15's bit sets every FPR's bit too.
#define SHCGEN_GPRS_IN_BOTH(gprs) ((unsigned int)(int)(short)(gprs))
#define SHCGEN_FPRS_IN_BOTH(fprs) (SHCGEN_GPRS_IN_BOTH(fprs) << 16)
#define SHCGEN_BOTH_BANKS(gprs, fprs)                                          \
    (SHCGEN_GPRS_IN_BOTH(gprs) | SHCGEN_FPRS_IN_BOTH(fprs))

// rank_register_choice's ranks, best first. A preferred register without
// cached contents ranks 0 and ends the search. A register past the cache
// slots ranks SHCGEN_RANK_FALLBACK. Otherwise the last register chosen, or
// a GPR in g_avoid_reg_mask, ranks one worse.
#define SHCGEN_RANK_PREFERRED 0
#define SHCGEN_RANK_PREFERRED_CACHED 1
#define SHCGEN_RANK_EMPTY 2
#define SHCGEN_RANK_CACHED 4
#define SHCGEN_RANK_FALLBACK 6

// Return how many of mask's 16 bits are clear. A caller that counts the
// free registers other than R15 sets bit 15 first.
int SHC_CDECL count_clear_mask_bits(short mask);

// Return the registers operand uses, as a mask of both banks. They are its
// base's, and R0 in either indexed mode, whatever the index byte holds. A DR
// pair or an FV vector gives its FRs' bits. R10 gives DRn the bits of Rn and
// R(n+1) instead. Other modes give 0.
unsigned int SHC_CDECL ea_register_mask(shcgen_ea *operand);

// Return the register named by mask, whose bit n stands for FRn, or -1 for a
// mask of 0. The lowest set bit picks the FR. In every release but R10, a set
// bit just above it makes a pair. An even FRn then gives DRn, and an odd one
// ends the run with SHCGEN_MSG_BAD_FR_PAIR. Bits above those two go unread.
short SHC_CDECL float_mask_to_register(unsigned short mask);

// Return the registers node's result may not take, as a mask of both banks.
// They are its busy registers, less its first two children's temporaries. The
// R0 that a GBR operand of either child uses is freed too. Every variable's
// register stays excluded.
unsigned int SHC_CDECL result_reg_exclusion_mask(shcgen_node *node);

// Choose a register of one bank and return its number, or -1 if none is free.
// excluded and preferred are masks of that bank alone, with bit n for Rn or
// FRn. A chooser also excludes the variables' registers from 4 up, and the
// caller must exclude those below 4. The free register of the best rank wins.
// It leaves the cache, joins g_used_gpr_mask or g_used_fpr_mask and becomes
// g_last_chosen_reg.
//
// choose_general_register never chooses R15. It also excludes
// g_chooser_extra_excluded, a byte that is sign-extended: R7's bit there
// excludes R7 to R15, and no bit stands for a register from R8 up alone. It
// sets g_r0_used when it returns R0. ascending 1 breaks a tie among R0 to R3
// for the lowest rather than the highest. While g_r0_candidate is set,
// ascending is ignored, R0 is never preferred and ranks one worse, and
// g_avoid_reg_mask becomes R0's bit alone. g_last_chosen_reg then stays R0 if
// no register is chosen.
short SHC_CDECL choose_general_register(unsigned short excluded,
                                        short preferred, signed char ascending);
short SHC_CDECL choose_float_register(unsigned short excluded, short preferred);

// Choose a pair as choose_float_register chooses an FR, and return SHC_REG_DR0
// + n for an even n, or -1. FRn and FR(n+1) must both be clear in excluded,
// and both set in preferred for the pair to rank as preferred. DR4 to DR14 are
// tried first, then DR2 and DR0. Both FRs leave the cache and join
// g_used_fpr_mask.
short SHC_CDECL choose_float_register_pair(unsigned short excluded,
                                           short preferred);

// Forget the cached values of the GPRs that both mask and node's slots of
// slot_kind hold. slot_kind's group picks the slots: transfer_regs and
// transfer_move_regs for SHCGEN_SLOT_TRANSFER, saved_move_reg for
// SHCGEN_SLOT_SAVED_MOVE. Any other group ends the run with
// SHCGEN_MSG_BAD_REGISTER_SPEC. An empty slot holds -1. An FR in a slot matches
// no bit of mask. DRn matches Rn's bit, since the shift takes a DR's number,
// 0x20 + n, mod 32.
void SHC_CDECL invalidate_slot_registers(shcgen_node *node,
                                         unsigned char slot_kind,
                                         unsigned short mask);

// Return the number of mask's lowest set bit, or -1 for a mask of 0. A GPR
// mask's bit n is Rn.
short SHC_CDECL mask_to_register(unsigned int mask);

// Rank reg as a choice. A lower rank is better, and SHCGEN_RANK_PREFERRED ends
// the search. reg indexes its bank, as preferred and contents do. A register
// in preferred ranks SHCGEN_RANK_PREFERRED, or SHCGEN_RANK_PREFERRED_CACHED
// while it caches a value. Any other register from 4 up ranks
// SHCGEN_RANK_FALLBACK. Registers 0 to 3 rank SHCGEN_RANK_EMPTY, or
// SHCGEN_RANK_CACHED while they cache a value. One of them ranks 1 worse if it
// was chosen last or, as a GPR, is in g_avoid_reg_mask.
short SHC_CDECL rank_register_choice(short reg, short preferred,
                                     shcgen_reg_content *contents);

// Rank the pair DRn, reg being n, by rank_register_choice's ranks. With both
// FRs in preferred it ranks SHCGEN_RANK_PREFERRED, or
// SHCGEN_RANK_PREFERRED_CACHED as DR0 or DR2 with either FR cached. Any other
// pair past DR2 ranks SHCGEN_RANK_FALLBACK. DR0 and DR2 rank SHCGEN_RANK_EMPTY
// or SHCGEN_RANK_CACHED, one worse when g_last_chosen_reg is the pair. A
// variable cached in FR(n+1) alone doesn't make them CACHED.
short SHC_CDECL rank_register_pair_choice(short reg, short preferred,
                                          shcgen_reg_content *contents);

// Return 1 if a pair of registers in range's first run of set bits is free in
// used. Return 0 if none is. Pairs start at the run's first bit, odd or even,
// and step by two. Only the low 16 bits of each mask count.
int SHC_CDECL has_free_register_pair(unsigned short used, unsigned short range);

// With want_low set, return the position of the lower bit of a mask with
// exactly two set bits. With want_low clear, return the position of the
// second-lowest set bit of a mask with two or more. Return -1 otherwise.
short SHC_CDECL two_bit_mask_bit_position(int mask, short want_low);

#endif // SHCGEN_REG_CHOICE_H
