#include "shcgen_addr.h"
#include "shcgen_cache.h"

// CACHE_BANK_MASK is the four registers of a bank that the cache keeps. Bits
// 16 to 19 of a mask of both banks are FR0 to FR3, and TRACKED_FPRS moves them
// down to bits 0 to 3.
#define CACHE_BANK_MASK ((1 << SHCGEN_CACHE_SLOTS) - 1)
#define TRACKED_FPRS(bits) (((int)(bits) >> 16) & CACHE_BANK_MASK)

void SHC_CDECL invalidate_register_contents(unsigned int mask)
{
    short i;
    short bit;
    unsigned int saved = mask;

    for (i = 0, bit = 1, mask &= CACHE_BANK_MASK;
         mask != 0 && i < SHCGEN_CACHE_SLOTS; i++, bit <<= 1) {
        if ((mask & bit) != 0) {
            g_gpr_contents[i].value = 0;
            if ((g_gpr_contents[i].flags & SHCGEN_CACHE_CONSTANT) != 0 &&
                g_gpr_contents[i].u.labels != 0) {
                free_label_ref_list(g_gpr_contents[i].u.labels);
                g_gpr_contents[i].u.labels = 0;
            }
            g_gpr_contents[i].flags = 0;
            mask ^= bit;
        }
    }
    for (i = 0, bit = 1, mask = TRACKED_FPRS(saved);
         mask != 0 && i < SHCGEN_CACHE_SLOTS; i++, bit <<= 1) {
        if ((mask & bit) != 0) {
            // VC6 builds R04 and later only with the rest of the slot read
            // through a pointer, here and in the function below. VC4 builds
            // the earlier releases only with each field indexed.
#if SHC_VC6
            shcgen_reg_content *slot = &g_fpr_contents[i];

            g_fpr_contents[i].value = 0;
            if ((slot->flags & SHCGEN_CACHE_CONSTANT) != 0 &&
                slot->u.labels != 0) {
                free_label_ref_list(slot->u.labels);
                slot->u.labels = 0;
            }
            slot->flags = 0;
#else
            g_fpr_contents[i].value = 0;
            if ((g_fpr_contents[i].flags & SHCGEN_CACHE_CONSTANT) != 0 &&
                g_fpr_contents[i].u.labels != 0) {
                free_label_ref_list(g_fpr_contents[i].u.labels);
                g_fpr_contents[i].u.labels = 0;
            }
            g_fpr_contents[i].flags = 0;
#endif
            mask ^= bit;
        }
    }
}

void SHC_CDECL forget_variables_in_registers(unsigned int mask)
{
    short i;
    short bit;
    short fbit;
    unsigned int saved = mask;

    for (i = 0, bit = 1, mask &= CACHE_BANK_MASK;
         mask != 0 && i < SHCGEN_CACHE_SLOTS; i++, bit <<= 1) {
        if ((mask & bit) != 0 &&
            (g_gpr_contents[i].flags & SHCGEN_CACHE_CONSTANT) == 0 &&
            (g_gpr_contents[i].type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY) {
            g_gpr_contents[i].value = 0;
            g_gpr_contents[i].flags = 0;
            mask ^= bit;
        }
    }
    // VC4.1 builds R26's original only with the FPRs' bit in fbit, a local of
    // its own. Reusing bit changes 28 of the function's 197 bytes. No count of
    // names above the function makes it match.
    for (i = 0, fbit = 1, mask = TRACKED_FPRS(saved);
         mask != 0 && i < SHCGEN_CACHE_SLOTS; i++, fbit <<= 1) {
#if SHC_VC6
        if ((mask & fbit) != 0) {
            shcgen_reg_content *slot = &g_fpr_contents[i];

            if ((slot->flags & SHCGEN_CACHE_CONSTANT) == 0 &&
                (slot->type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY) {
                g_fpr_contents[i].value = 0;
                slot->flags = 0;
                mask ^= fbit;
            }
        }
#else
        if ((mask & fbit) != 0 &&
            (g_fpr_contents[i].flags & SHCGEN_CACHE_CONSTANT) == 0 &&
            (g_fpr_contents[i].type & SHCGEN_TY_KIND_MASK) != SHCGEN_TY_ARRAY) {
            g_fpr_contents[i].value = 0;
            g_fpr_contents[i].flags = 0;
            mask ^= fbit;
        }
#endif
    }
}
