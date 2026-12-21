// Pads the section counter up to a SUD object's alignment.
#include "shcgen_data.h"
#include "shcgen_io.h"

// Append a SUD reserve record of one unit of width code. SHCASM advances by
// that width and reads no value or relocation count for it.
#define BUFFER_PAD(code)                                                       \
    do {                                                                       \
        pad_header[1] = (code);                                                \
        pad_repeat = 1;                                                        \
        append_sud_bytes(pad_header, SHCGEN_SUD_DC_HEADER_SIZE,                \
                         SHCGEN_SUD_PLAIN);                                    \
        append_sud_bytes((const char *)&pad_repeat, sizeof pad_repeat,         \
                         SHCGEN_SUD_PLAIN);                                    \
    } while (0)

// The object's type without its const and volatile bits. VC6 builds R04 to
// R13's original only with the bits cleared in each comparison: 1453 of 1536
// bytes differ with them cleared once.
#define ALIGN_CLASS (type_class & SHCGEN_TY_UNQUALIFIED_MASK)

void SHC_CDECL align_sud_location_counter(void)
{
    char pad_header[4];
    unsigned int pad_repeat;
    unsigned int old_loc;
    unsigned int *loc;
    unsigned char sym_attr;
    short type_class;

    pad_header[0] = SHC_OP_DS;
    type_class =
        (signed char)g_symbol_table[SHCGEN_ABS_INDEX((int)g_sud_symx)].type;
    sym_attr = g_symbol_table[g_sud_symx].attr;
    // As in advance_sud_location_counter, only the section's field gives the
    // original's load of old_loc. With old_loc read from *loc, VC6's function
    // has 1556 bytes, not 1536.
    //
    // Both GBR bases take data_loc, each in its own arm as in the originals.
    // With one test for both, VC4.1's function has 1024 bytes, not 1028, in
    // R26. With VC6, that test changes 1444 of 1536 bytes.
    if ((sym_attr & SHCGEN_ATTR_GBR_BASE) != 0) {
        loc = &g_current_section->data_loc;
        old_loc = g_current_section->data_loc;
    } else if ((sym_attr & SHCGEN_ATTR_GBR_BASE1) != 0) {
        loc = &g_current_section->data_loc;
        old_loc = g_current_section->data_loc;
    } else if ((type_class & SHCGEN_TY_CONST) != 0 &&
               (type_class & SHCGEN_TY_VOLATILE) == 0) {
        loc = &g_current_section->const_loc;
        old_loc = g_current_section->const_loc;
    } else {
        loc = &g_current_section->data_loc;
        old_loc = g_current_section->data_loc;
    }
    type_class &= 0xff;
    // SHCFRT types a string literal as a byte-aligned array. Its class,
    // SHCGEN_SCLASS_STRING, takes it on to the four-byte alignment below.
    if ((ALIGN_CLASS == SHCGEN_TY_CHAR ||
         ALIGN_CLASS == (SHCGEN_TY_CHAR | SHCGEN_TY_UNSIGNED) ||
         ALIGN_CLASS == SHCGEN_TY_STRUCT || ALIGN_CLASS == SHCGEN_TY_ARRAY) &&
#if SHC_RELEASE != 5010
        (sym_attr & SHCGEN_ATTR_ALIGN8) == 0 &&
#endif
#if SHC_RELEASE >= 5101
        (g_symbol_table[g_sud_symx].extra_flags & SHCGEN_EXTRA_ALIGN32) == 0 &&
#endif
        g_symbol_table[g_sud_symx].sclass != SHCGEN_SCLASS_STRING) {
        return;
    }
#if SHC_RELEASE >= 5101
    if ((g_symbol_table[g_sud_symx].extra_flags & SHCGEN_EXTRA_ALIGN32) != 0) {
        SHCGEN_PAD_LONGWORDS(loc, BUFFER_PAD)
        switch (*loc % 8) {
            SHCGEN_PAD_EIGHT_CASES(loc, BUFFER_PAD);
        }
    } else
#endif
        if ((sym_attr & SHCGEN_ATTR_ALIGN8) != 0) {
        switch (*loc % 8) {
#if SHC_RELEASE == 5010
        case 0:
            break;
        case 4:
            BUFFER_PAD(SHCGEN_SUD_LONG);
            *loc += 4;
            break;
        default:
            report_stage_message(SHCGEN_MSG_CANNOT_PAD, 1, 0, 0, 0);
            break;
#else
            SHCGEN_PAD_EIGHT_CASES(loc, BUFFER_PAD);
#endif
        }
    } else if (ALIGN_CLASS == SHCGEN_TY_SHORT ||
               ALIGN_CLASS == (SHCGEN_TY_SHORT | SHCGEN_TY_UNSIGNED) ||
               ALIGN_CLASS == (SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_2) ||
               ALIGN_CLASS == (SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_2)) {
        if ((*loc % 2) != 0) {
            // The original stores the count first here. Through BUFFER_PAD,
            // VC4.1's function is 992 bytes, not 1028, and 265 of VC6's 1536
            // bytes differ.
            pad_repeat = 1;
            pad_header[1] = SHCGEN_SUD_BYTE;
            append_sud_bytes(pad_header, SHCGEN_SUD_DC_HEADER_SIZE,
                             SHCGEN_SUD_PLAIN);
            append_sud_bytes((const char *)&pad_repeat, sizeof pad_repeat,
                             SHCGEN_SUD_PLAIN);
            *loc += 1;
        }
    } else {
        switch (*loc % 4) {
        case 1:
            BUFFER_PAD(SHCGEN_SUD_BYTE);
            *loc += 1;
            // fall through
        case 2:
            BUFFER_PAD(SHCGEN_SUD_WORD);
            *loc += 2;
            break;
        case 3:
            BUFFER_PAD(SHCGEN_SUD_BYTE);
            *loc += 1;
            break;
        }
    }
    if (old_loc > *loc) {
        report_stage_message(SHCGEN_MSG_SECTION_OVERFLOW, 1, 0, 0, 0);
    }
}
