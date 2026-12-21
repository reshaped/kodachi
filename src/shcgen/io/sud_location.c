// Advances the section counter that a SUD object's bytes count in.
#include "shcgen_data.h"
#include "shcgen_io.h"

void SHC_CDECL advance_sud_location_counter(unsigned int size)
{
    unsigned int old_offset;
    unsigned int *offset;

    // Both compilers build the original's load of old_offset only from the
    // section's field. With old_offset read from *offset, VC4.1's function has
    // 120 bytes, not 122. With VC6, that read changes 37 of 160 bytes.
    //
    // Both GBR bases take data_loc, each in its own arm as in the originals.
    // With one mask test for both bits, VC4.1's function has 115 bytes, not
    // 122. VC6's function has 144 bytes, not 160.
    if ((g_symbol_table[g_sud_symx].attr & SHCGEN_ATTR_GBR_BASE) != 0) {
        old_offset = g_current_section->data_loc;
        offset = &g_current_section->data_loc;
    } else if ((g_symbol_table[g_sud_symx].attr & SHCGEN_ATTR_GBR_BASE1) != 0) {
        old_offset = g_current_section->data_loc;
        offset = &g_current_section->data_loc;
    } else if (SHCGEN_SUD_IS_CONST(g_sud_symx)) {
        old_offset = g_current_section->const_loc;
        offset = &g_current_section->const_loc;
    } else {
        old_offset = g_current_section->data_loc;
        offset = &g_current_section->data_loc;
    }
    *offset += size;
    if (old_offset > *offset) {
        report_stage_message(SHCGEN_MSG_SECTION_OVERFLOW, 1, 0, 0, 0);
    }
}
