// write_sua_operand, the one writer of a SUA operand.
#include "shcgen_sua.h"

// The units a four-bit and an eight-bit displacement reach.
#define SUA_MAX_DISP4 15
#define SUA_MAX_DISP8 255

void SHC_CDECL write_sua_operand(shcgen_file *out, const shcgen_ea *ea,
                                 char size_code)
{
    unsigned char bank_index;
    unsigned char byte_val;
    short disp16;
    int disp32;
    short shift;
    int align_mask;
    int max_units;
    char mode;

    SHCGEN_HOST_INIT(shift, 0);
    write_sua_bytes(out, &ea->type, 1);
    // The originals read the type as a signed char here. With the type read
    // unsigned, VC4.1's function has 744 bytes, not 740.
    //
    // The originals read the mode again before the last test. Without that
    // read, VC4.1's function has 748 bytes. With VC6, omitting the read changes
    // 585 of 744 bytes.
    switch ((signed char)ea->type & SHC_EA_MODE_MASK) {
    case SHC_EA_REG:
    case SHC_EA_INDIRECT:
    case SHC_EA_PREDEC:
    case SHC_EA_POSTINC:
    case SHC_EA_DISP:
        write_sua_bytes(out, &ea->base, 1);
        break;
    // SUA numbers a control or system register from 0 within its bank,
    // from SHC_REG_SR or SHC_REG_MACH. FPUL and FPSCR keep theirs.
    case SHC_EA_CONTROL:
        bank_index = (unsigned char)(ea->base - SHC_REG_SR);
        write_sua_bytes(out, &bank_index, 1);
        break;
    case SHC_EA_SYSTEM:
        bank_index = (unsigned char)(ea->base - SHC_REG_MACH);
        write_sua_bytes(out, &bank_index, 1);
        break;
    case SHC_EA_FPUL:
    case SHC_EA_FPSCR:
        write_sua_bytes(out, &ea->base, 1);
        break;
    default:
        break;
    }

    mode = (char)(ea->type & SHC_EA_MODE_MASK);
    switch (mode) {
    case SHC_EA_DISP:
    case SHC_EA_PC_REL:
        // The instruction counts its displacement in units of its access
        // size. SUA carries the byte offset in two bytes.
        switch (size_code) {
        case SHC_SIZE_BYTE:
            shift = 0;
            break;
        case SHC_SIZE_WORD:
            shift = 1;
            break;
        case SHC_SIZE_LONG:
            shift = 2;
            break;
        default:
            break;
        }
        align_mask = (1 << shift) - 1;
        // The original tests for SHC_EA_INDIRECT too, which never gets
        // here.
        if ((ea->type & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||
            (ea->type & SHC_EA_MODE_MASK) == SHC_EA_DISP) {
            max_units = SUA_MAX_DISP4;
        } else {
            max_units = SUA_MAX_DISP8;
        }
        if (ea->disp < 0 || ea->disp > (max_units << shift) ||
            ea->labels != 0) {
            SUA_ERROR(SUA_BAD_DISPLACEMENT);
        } else if ((ea->disp & align_mask) != 0) {
            SUA_ERROR(SUA_UNALIGNED_DISPLACEMENT);
        } else {
            disp16 = (short)ea->disp;
            write_sua_bytes(out, &disp16, 2);
        }
        break;
    case SHC_EA_GBR_REL:
        switch (size_code) {
        case SHC_SIZE_BYTE:
            shift = 0;
            break;
        case SHC_SIZE_WORD:
            shift = 1;
            break;
        case SHC_SIZE_LONG:
            shift = 2;
            break;
        default:
            break;
        }
        align_mask = (1 << shift) - 1;
        // A symbolic offset must hold exactly one SHC_LABEL_GBR_BASE
        // term, which subtracts the start of $G0. Only a numeric offset is
        // checked for range and alignment.
        if (ea->labels != 0) {
            if (count_label_ref_markers(ea->labels) != 1) {
                SUA_ERROR(SUA_BAD_DISPLACEMENT);
            }
        } else if (ea->disp < 0 || ea->disp > (SUA_MAX_DISP8 << shift)) {
            SUA_ERROR(SUA_BAD_DISPLACEMENT);
        } else if ((ea->disp & align_mask) != 0) {
            SUA_ERROR(SUA_UNALIGNED_DISPLACEMENT);
        }
        // The offset goes out in four bytes. A symbolic offset's addend can
        // be negative or misaligned where the final displacement isn't.
        disp32 = ea->disp;
        write_sua_bytes(out, &disp32, 4);
        write_sua_label_list(out, ea->labels);
        break;
    default:
        break;
    }

    mode = (char)(ea->type & SHC_EA_MODE_MASK);
    if (mode == SHC_EA_IMMEDIATE) {
        // SHCPEP sign-extends narrow immediates, then keeps only the
        // low byte for AND, OR, XOR, TST and TRAPA.
        switch (size_code) {
        case SHC_SIZE_BYTE:
            byte_val = (unsigned char)ea->disp;
            write_sua_bytes(out, &byte_val, 1);
            break;
        case SHC_SIZE_WORD:
            disp16 = (short)ea->disp;
            write_sua_bytes(out, &disp16, 2);
            break;
        case SHC_SIZE_LONG:
            disp32 = ea->disp;
            write_sua_bytes(out, &disp32, 4);
            break;
        default:
            break;
        }
        write_sua_label_list(out, ea->labels);
    } else if (mode == SHC_EA_INDEXED) {
        // The base register takes the high nibble and the index the low.
        // So @(R0,R4), base R4 and index R0, is 0x40.
        byte_val = (unsigned char)((ea->base << 4) | ea->index);
        write_sua_bytes(out, &byte_val, 1);
    } else if (mode == SHC_EA_GBR_INDEXED) {
        write_sua_bytes(out, &ea->index, 1);
    }
}
