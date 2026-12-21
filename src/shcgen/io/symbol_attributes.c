// What the symbol table says of a name or a label: whether the name is free,
// whether the label's address fits 16 bits, and which GBR base it is in.
#include "shcgen_crt.h"
#include "shcgen_sym_io.h"

short SHC_CDECL is_unreserved_symbol_name(short sym_index)
{
    short result;
    int i;

    result = 1;
    if (lookup_builtin_function_id(
            g_symbol_table[SHCGEN_ABS_INDEX((int)sym_index)].name) != 0) {
        result = 0;
    } else {
        // The table has SHCGEN_SYMBOL_BIAS names. Its entry i names runtime
        // label i + 1. Both compilers build the originals only with the last
        // index compared. With i < SHCGEN_SYMBOL_BIAS, 2 bytes differ in every
        // release.
        for (i = 0; i <= SHCGEN_SYMBOL_BIAS - 1; i++) {
            if (strcmp(g_symbol_table[SHCGEN_ABS_INDEX((int)sym_index)].name,
                       g_runtime_routine_names[i]) == 0) {
                result = 0;
                break;
            }
        }
    }
    return result;
}

int SHC_CDECL label_uses_abs16(short labno)
{
    if (g_request->abs16 == SHCGEN_ABS16_ALL) {
        return 1;
    }
    if ((g_request->abs16 & SHCGEN_ABS16_RUNTIME) != 0 &&
        labno <= SHCGEN_SYMBOL_BIAS) {
        return 1;
    }
    // VC6 and VC4.1 each build the original only with their own arm. VC6's
    // function is 100 bytes, not 96, with the #else, and 33 of VC4.1's 99 bytes
    // differ with the other.
#if SHC_VC6
    if ((int)labno <= g_request->symbol_count + SHCGEN_SYMBOL_BIAS) {
        return ((signed char)g_symbol_table[SHCGEN_ABS_INDEX((int)labno)].attr &
                SHCGEN_ATTR_ABS16) != 0;
    }
#else
    if ((int)labno > g_request->symbol_count + SHCGEN_SYMBOL_BIAS) {
        return 0;
    }
    if ((g_symbol_table[SHCGEN_ABS_INDEX((int)labno)].attr &
         SHCGEN_ATTR_ABS16) != 0) {
        return 1;
    }
#endif
    return 0;
}

int SHC_CDECL get_symbol_gbr_bits(short labno)
{
    // As in label_uses_abs16: VC6's function is 95 bytes, not 91, with the
    // #else, and 40 of VC4.1's 70 bytes differ with the other.
#if SHC_VC6
    if ((int)labno <= g_request->symbol_count + SHCGEN_SYMBOL_BIAS) {
        if ((g_symbol_table[SHCGEN_ABS_INDEX((int)labno)].attr &
             SHCGEN_ATTR_GBR_BASE) != 0) {
            return SHCGEN_ATTR_GBR_BASE;
        }
        return g_symbol_table[SHCGEN_ABS_INDEX((int)labno)].attr &
               SHCGEN_ATTR_GBR_BASE1;
    }
#else
    if ((int)labno > g_request->symbol_count + SHCGEN_SYMBOL_BIAS) {
        return 0;
    }
    if ((g_symbol_table[SHCGEN_ABS_INDEX((int)labno)].attr &
         SHCGEN_ATTR_GBR_BASE) != 0) {
        return SHCGEN_ATTR_GBR_BASE;
    }
    if ((g_symbol_table[SHCGEN_ABS_INDEX((int)labno)].attr &
         SHCGEN_ATTR_GBR_BASE1) != 0) {
        return SHCGEN_ATTR_GBR_BASE1;
    }
#endif
    return 0;
}
