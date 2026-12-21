// Count the registers a function saves on entry.
#include "shcpep_literals.h"
#include "shcpep_state.h"

short SHC_CDECL count_frame_saves(short aux_idx)
{
    shcpep_func_aux *aux;
#if SHC_VC6
    // VC6 in R04 to R13 loads a full register with 1 before reading the FPR
    // mask into DI.
    unsigned int bit;
#else
    unsigned short bit;
#endif
    short i;
    short count;
    unsigned short gprs;
    unsigned short fprs;
    short flags;

    aux = &g_func_aux_table[aux_idx];
    gprs = aux->gpr_mask;
#if SHC_VC6
    bit = 1;
#endif
    fprs = aux->fpr_mask;
    count = 0;
#if !SHC_VC6
    bit = 1;
#endif
    // Counting down gives VC4.1 the bit in CX and the loop index in DX
    // for R01. Counting up exchanges those registers.
#if SHC_VC4 && SHC_RELEASE == 5101
    for (i = 16; i > 0; --i) {
#else
    for (i = 0; i < 16; ++i) {
#endif
        // VC6 in R04 to R13 copies bit, ANDs the copy with each mask and tests
        // its low word. Without the casts it widens both masks first and tests
        // them in place, four bytes longer. VC4.1 builds either.
        if ((unsigned short)(bit & gprs)) {
            ++count;
        }
        if ((unsigned short)(bit & fprs)) {
            ++count;
        }
        bit <<= 1;
    }
    // count_function_saved_registers includes both of these bits
    // even for an interrupt function with sp=.
    // VC6 in R04 to R13 tests both bits of a short copy of the flags.
    // Testing aux->flags makes the function two bytes shorter.
    flags = aux->flags;
    if ((flags & SHCPEP_AUX_INTERRUPT) && (flags & SHCPEP_AUX_SP_KIND)) {
        if (gprs & (1 << SHC_REG_SP)) {
            --count;
        }
        if (gprs & (1 << SHC_REG_R0)) {
            --count;
        }
    }
    if (aux->mac_mask & SHCPEP_SAVE_MACH) {
        ++count;
    }
    if (aux->mac_mask & SHCPEP_SAVE_MACL) {
        ++count;
    }
    if (aux->sys_mask & SHCPEP_SAVE_FPUL) {
        ++count;
    }
    if (aux->sys_mask & SHCPEP_SAVE_FPSCR) {
        ++count;
    }
    return count;
}
