// The GBR base bits of a label's symbol.
#include "shcpep_records.h"
#include "shcpep_state.h"

int SHC_CDECL get_symbol_gbr_bits(int labno)
{
    int bits = 0;

    g_current_symbol = find_label_symbol((short)labno);
    if (g_current_symbol != 0) {
        // VC4.1 in R10 to R03 loads the attributes into BL and masks EBX.
        // Without the cast it masks AL and copies it, one byte longer.
        bits = (char)g_current_symbol->attributes & SHCPEP_ATTR_GBR_MASK;
    }
    return bits;
}
