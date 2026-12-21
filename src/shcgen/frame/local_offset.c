#include "shcgen_crt.h"
#include "shcgen_frame.h"
#include "shcgen_io.h"

#define LOCAL g_symbol_table[SHCGEN_ABS_INDEX(sym_index)]
#define LOCAL_KIND (LOCAL.type & SHCGEN_TY_KIND_MASK)

int SHC_CDECL allocate_local_frame_offset(int sym_index, int frame_offset)
{
    int var_size;
    int align;

    SHCGEN_HOST_INIT(var_size, 0);
    SHCGEN_HOST_INIT(align, 1);
    // An array's or struct's type sets the alignment of its slot's top, from
    // which info.size is subtracted. Without either alignment bit the top
    // stays where it is. A double takes eight bytes on four-byte alignment.
    switch (LOCAL.type & (SHCGEN_TY_BASE_MASK | SHCGEN_TY_UNSIGNED)) {
    case SHCGEN_TY_CHAR:
    case SHCGEN_TY_CHAR | SHCGEN_TY_UNSIGNED:
        var_size = 1;
        align = 1;
        break;
    case SHCGEN_TY_SHORT:
    case SHCGEN_TY_SHORT | SHCGEN_TY_UNSIGNED:
        var_size = 2;
        align = 2;
        break;
    case SHCGEN_TY_INT:
    case SHCGEN_TY_INT | SHCGEN_TY_UNSIGNED:
    case SHCGEN_TY_LONG:
    case SHCGEN_TY_LONG | SHCGEN_TY_UNSIGNED:
    case SHCGEN_TY_FLOAT:
    case SHCGEN_TY_POINTER:
        var_size = 4;
        align = 4;
        break;
    case SHCGEN_TY_DOUBLE:
    case SHCGEN_TY_LONG_DOUBLE:
        var_size = 8;
        align = 4;
        break;
    case SHCGEN_TY_STRUCT:
    case SHCGEN_TY_ARRAY:
        var_size = LOCAL.info.size;
        align = 1;
        break;
    case SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_2:
    case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_2:
        var_size = LOCAL.info.size;
        align = 2;
        break;
    case SHCGEN_TY_STRUCT | SHCGEN_AGGREGATE_ALIGN_4:
    case SHCGEN_TY_ARRAY | SHCGEN_AGGREGATE_ALIGN_4:
        var_size = LOCAL.info.size;
        align = 4;
        break;
    }
    // The originals test the remainder before they mask. With the masks
    // alone, VC4.1's function has 473 bytes, not 505. In VC6's, 319 to 321 of
    // its 541 bytes differ.
    if (align != 1) {
        if (align == 2) {
            if ((frame_offset % 2) != 0) {
                frame_offset &= ~1;
            }
        } else if ((frame_offset % 4) != 0) {
            frame_offset &= ~3;
        }
    }
    // The frame grows down. The subtraction runs unsigned, so that it wraps as
    // the original's does. A local too large for the frame wraps to 0 or more,
    // which reports below.
    frame_offset = (int)((unsigned int)frame_offset - (unsigned int)var_size);
    // Whatever its alignment bits, an array or struct is 4-byte aligned.
    if ((LOCAL_KIND == SHCGEN_TY_STRUCT || LOCAL_KIND == SHCGEN_TY_ARRAY) &&
        (frame_offset % 4) != 0) {
        frame_offset &= ~3;
    }
    if (frame_offset >= 0) {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_FRAME_OVERFLOW);
    }
    return frame_offset;
}
