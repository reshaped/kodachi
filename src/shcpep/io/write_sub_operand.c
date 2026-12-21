// An operand keeps its byte displacement even when the instruction
// will address words or longwords.
#include "sub_write.h"

#if !SHC_VC6 || defined(SHCPEP_SUB_WRITER)
#define MSG_MISALIGNED_DISPLACEMENT 3100
#define MSG_BAD_DISPLACEMENT 4881
#define BASE_LIMIT 15
#define PC_LIMIT 255
#define GBR_LIMIT 255

// A displacement counts units of the access width in the instruction.
#define DISPLACEMENT_SHIFT(shift, code)                                        \
    do {                                                                       \
        switch (code) {                                                        \
        case SHC_SIZE_BYTE:                                                    \
            (shift) = 0;                                                       \
            break;                                                             \
        case SHC_SIZE_WORD:                                                    \
            (shift) = 1;                                                       \
            break;                                                             \
        case SHC_SIZE_LONG:                                                    \
            (shift) = 2;                                                       \
            break;                                                             \
        }                                                                      \
    } while (0)

void SHC_CDECL write_sub_operand(shc_file *out, const shcpep_ea *ea,
                                 char size_code)
{
    // VC4.1 reverses both TEST operands when mask follows limit in
    // the R10 recipe, used again in R28 to R03.
#if SHC_VC4 && SHC_RELEASE == 5010
    int mask;
#endif
    unsigned char reg;
    unsigned char byte;
    short word;
    int value;
    short shift;
    int limit;
#if !SHC_VC4 || SHC_RELEASE != 5010
    int mask;
#endif
    char mode;

#if !defined(_MSC_VER)
    // Any size code but 0, 1 or 2 leaves shift unset in the originals.
    // The native build uses 0, a one-byte unit.
    shift = 0;
#endif
    write_sub_bytes(out, &ea->mode, 1);
    switch (SHC_EA_MODE(ea)) {
    case SHC_EA_REG:
    case SHC_EA_INDIRECT:
    case SHC_EA_PREDEC:
    case SHC_EA_POSTINC:
    case SHC_EA_DISP:
        write_sub_bytes(out, &ea->base, 1);
        break;
    case SHC_EA_CONTROL:
        reg = (unsigned char)(ea->base - SHC_REG_SR);
        write_sub_bytes(out, &reg, 1);
        break;
    case SHC_EA_SYSTEM:
        reg = (unsigned char)(ea->base - SHC_REG_MACH);
        write_sub_bytes(out, &reg, 1);
        break;
    case SHC_EA_FPUL:
    case SHC_EA_FPSCR:
        write_sub_bytes(out, &ea->base, 1);
        break;
    }

    switch (SHC_EA_MODE(ea)) {
    case SHC_EA_DISP:
    case SHC_EA_PC_REL:
        DISPLACEMENT_SHIFT(shift, size_code);
        mask = (1 << shift) - 1;
        if (SHC_EA_MODE(ea) == SHC_EA_INDIRECT ||
            SHC_EA_MODE(ea) == SHC_EA_DISP) {
            limit = BASE_LIMIT;
        } else {
            limit = PC_LIMIT;
        }
        if (ea->disp < 0 || ea->disp > (limit << shift) || ea->labels != 0) {
            SUB_ERROR(MSG_BAD_DISPLACEMENT);
        } else if ((ea->disp & mask) != 0) {
            SUB_ERROR(MSG_MISALIGNED_DISPLACEMENT);
        } else {
            word = (short)ea->disp;
            write_sub_bytes(out, &word, 2);
        }
        break;
    case SHC_EA_GBR_REL:
        DISPLACEMENT_SHIFT(shift, size_code);
        mask = (1 << shift) - 1;
        if (ea->labels != 0) {
            if (count_label_ref_markers(ea->labels) != 1) {
                SUB_ERROR(MSG_BAD_DISPLACEMENT);
            }
        } else if (ea->disp < 0 || ea->disp > (GBR_LIMIT << shift)) {
            SUB_ERROR(MSG_BAD_DISPLACEMENT);
        } else if ((ea->disp & mask) != 0) {
            SUB_ERROR(MSG_MISALIGNED_DISPLACEMENT);
        }
        value = ea->disp;
        write_sub_bytes(out, &value, 4);
        write_sub_label_list(out, ea->labels);
        break;
    }

    mode = (char)SHC_EA_MODE(ea);
    if (mode == SHC_EA_IMMEDIATE) {
        switch (size_code) {
        case SHC_SIZE_BYTE:
            byte = (unsigned char)ea->disp;
            write_sub_bytes(out, &byte, 1);
            break;
        case SHC_SIZE_WORD:
            word = (short)ea->disp;
            write_sub_bytes(out, &word, 2);
            break;
        case SHC_SIZE_LONG:
            value = ea->disp;
            write_sub_bytes(out, &value, 4);
            break;
        }
        write_sub_label_list(out, ea->labels);
    } else if (mode == SHC_EA_INDEXED) {
        byte = (unsigned char)((ea->base << 4) | ea->index);
        write_sub_bytes(out, &byte, 1);
    } else if (mode == SHC_EA_GBR_INDEXED) {
        write_sub_bytes(out, &ea->index, 1);
    }
}
#endif
