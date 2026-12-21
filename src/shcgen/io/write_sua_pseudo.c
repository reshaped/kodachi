// write_sua_pseudo_record, which writes a pseudo-instruction's fields.
#include "shcgen_sua.h"

#define SUA_NO_WORK_REGISTER (-1)
// SHCGEN_EA_IS_FRAME, which tests the base at each mode, where the original
// tests it once.
#define SUA_FRAME_OPERAND(ea)                                                  \
    (SHCGEN_EA_IS_BASE_RELATIVE(ea) && (ea)->base == SHCGEN_FRAME_BASE)

void SHC_CDECL write_sua_pseudo_record(shcgen_file *out, const shcgen_psd *rec)
{
    unsigned char reg_byte;
    signed char work_reg;
    int size_code;

    SHCGEN_HOST_INIT(reg_byte, 0);
    SHCGEN_HOST_INIT(work_reg, 0);
    g_sua_err_filno = rec->filno;
    g_sua_err_linno = rec->linno;
    write_sua_bytes(out, &rec->filno, 2);
    write_sua_bytes(out, &rec->linno, 2);
    if (rec->op == SHC_OP_ENTER || rec->op == SHC_OP_EXIT) {
        return;
    }
    write_sua_bytes(out, &rec->serial, 4);
    switch (rec->op) {
    case SHC_OP_RETURN:
    case SHC_OP_CALL:
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        if (rec->op == SHC_OP_CALL) {
            // SHCPEP keeps only misc's tail-call bit.
            write_sua_bytes(out, &rec->misc, 1);
        }
        if (rec->first.operand == 0 ||
            SHCGEN_EA_MODE(rec->first.operand) != SHC_EA_IMMEDIATE ||
            rec->first.operand->labels == 0) {
            SUA_ERROR(SUA_BAD_BRANCH_TARGET);
            break;
        }
        // The target goes as its first label number alone. RETURN has no
        // work register byte: SHCPEP sets tmp to 1 for it.
        write_sua_bytes(out, &rec->first.operand->labels->lab0, 2);
        if (rec->op == SHC_OP_RETURN) {
            break;
        }
        if (rec->tmp == SUA_NO_WORK_REGISTER) {
            SUA_ERROR(SUA_MISSING_WORK_REGISTER);
            break;
        }
        write_sua_bytes(out, &rec->tmp, 1);
        break;
    case SHC_OP_MOV_LOC:
    case SHC_OP_MOVA_LC:
        // MOV_LOC moves a register to or from a frame slot, and misc's
        // SHCGEN_MOV_LOC_STORE tells SHCPEP which. A load needs a work
        // register. MOVA_LC has no misc and no work register byte, and
        // SHCPEP takes its frame operand first.
        write_sua_bytes(out, &rec->flg, 1);
        if (rec->op == SHC_OP_MOV_LOC) {
            write_sua_bytes(out, &rec->misc, 1);
        }
        if (rec->first.operand == 0 || rec->second.operand == 0 ||
            (rec->op == SHC_OP_MOV_LOC &&
             (rec->misc & SHCGEN_MOV_LOC_STORE) == 0 &&
             rec->tmp == SUA_NO_WORK_REGISTER)) {
            SUA_ERROR(SUA_INCOMPLETE_FRAME_TRANSFER);
        } else {
            if (SHCGEN_EA_MODE(rec->first.operand) == SHC_EA_REG &&
                SUA_FRAME_OPERAND(rec->second.operand)) {
                reg_byte = (unsigned char)rec->first.operand->base;
                work_reg = rec->tmp;
                g_sua_static_ea.ea.disp = rec->second.operand->disp;
            } else if (SHCGEN_EA_MODE(rec->second.operand) == SHC_EA_REG &&
                       SUA_FRAME_OPERAND(rec->first.operand)) {
                // The original stores reg_byte in each arm. With one store,
                // VC4.1's function is 4 bytes longer and VC6's 16 shorter.
                if (rec->op == SHC_OP_MOVA_LC) {
                    reg_byte = (unsigned char)rec->second.operand->base;
                } else {
                    reg_byte = (unsigned char)rec->second.operand->base;
                    work_reg = rec->tmp;
                }
                g_sua_static_ea.ea.disp = rec->first.operand->disp;
            } else {
                SUA_ERROR(SUA_BAD_FRAME_PAIR);
            }
        }
        write_sua_bytes(out, &reg_byte, 1);
        if (rec->op == SHC_OP_MOV_LOC) {
            write_sua_bytes(out, &work_reg, 1);
        }
        // SHCPEP skips the operand's type and its empty label count. It
        // rebuilds an indirect frame operand for offset 0 and a
        // displacement otherwise. Label terms would put their bytes where
        // SHCPEP reads sptravel.
        write_sua_operand(out, &g_sua_static_ea.ea, SHC_SIZE_LONG);
        write_sua_bytes(out, &rec->sptravel, 4);
        break;
    case SHC_OP_MOVA_PC:
    case SHC_OP_MOVI:
    case SHC_OP_MOVA_FC:
        if (rec->first.operand == 0 || rec->second.operand == 0 ||
            SHCGEN_EA_MODE(rec->first.operand) != SHC_EA_IMMEDIATE ||
            SHCGEN_EA_MODE(rec->second.operand) != SHC_EA_REG) {
            SUA_ERROR(SUA_BAD_PSEUDO_OPERANDS);
        }
        if (rec->op == SHC_OP_MOVI || rec->op == SHC_OP_MOVA_FC) {
            write_sua_bytes(out, &rec->flg, 1);
        }
        if (rec->op == SHC_OP_MOVI) {
            write_sua_bytes(out, &rec->misc, 1);
        }
        if (rec->op == SHC_OP_MOVA_FC) {
            // MOVA_FC shares one byte between the destination in the high
            // nibble and the work register in the low nibble.
            reg_byte = (unsigned char)(((unsigned char)rec->second.operand->base
                                        << 4) |
                                       (rec->tmp & 0x0f));
        } else {
            reg_byte = (unsigned char)rec->second.operand->base;
        }
        write_sua_bytes(out, &reg_byte, 1);
        // SHCPEP reads a four-byte immediate before the label count, whatever
        // the size. A MOVI of byte or word size writes a narrower one. SHCPEP
        // then reads part of the count as the immediate. VC4.1 builds the
        // originals only with flg read as a signed char. With flg read
        // unsigned, the function has 1388 bytes, not 1384, in R26.
        size_code = rec->op == SHC_OP_MOVI
                        ? ((signed char)rec->flg & SHC_SIZE_MASK)
                        : SHC_SIZE_LONG;
        write_sua_operand(out, rec->first.operand, size_code);
        break;
    case SHC_OP_FMOV_IMM:
        if (rec->first.operand == 0 || rec->second.operand == 0 ||
            SHCGEN_EA_MODE(rec->first.operand) != SHC_EA_IMMEDIATE ||
            SHCGEN_EA_MODE(rec->second.operand) != SHC_EA_REG ||
            rec->second.operand->base < SHC_REG_FR0 ||
            rec->second.operand->base > SHC_REG_FR15 ||
            rec->tmp == SUA_NO_WORK_REGISTER) {
            SUA_ERROR(SUA_BAD_PSEUDO_OPERANDS);
        }
        write_sua_bytes(out, &rec->flg, 1);
        write_sua_bytes(out, &rec->misc, 1);
        write_sua_bytes(out, &rec->second.operand->base, 1);
        write_sua_bytes(out, &rec->tmp, 1);
        write_sua_operand(out, rec->first.operand, SHC_SIZE_LONG);
        break;
#if SHC_RELEASE != 5010
    case SHC_OP_FPRSET:
        // SHCASM uses the first register for FPSCR and the second
        // for the mask it applies to FPSCR.
        if (rec->first.operand == 0 || rec->second.operand == 0 ||
            SHCGEN_EA_MODE(rec->first.operand) != SHC_EA_REG ||
            rec->first.operand->base >= SHC_REG_SP ||
            SHCGEN_EA_MODE(rec->second.operand) != SHC_EA_REG ||
            rec->second.operand->base >= SHC_REG_SP) {
            SUA_ERROR(SUA_BAD_PSEUDO_OPERANDS);
        }
        write_sua_bytes(out, &rec->flg, 1);
        write_sua_bytes(out, &rec->first.operand->base, 1);
        write_sua_bytes(out, &rec->second.operand->base, 1);
        break;
    case SHC_OP_EXTLD:
    case SHC_OP_EXTST:
        // Only the address register goes out. SHCPEP rebuilds EXTLD
        // @Rn+,XMTRX and EXTST XMTRX,@Rn from it, so an EXTST's
        // displacement is lost.
        if (rec->op == SHC_OP_EXTLD) {
            if (rec->first.operand == 0 || rec->second.operand == 0 ||
                SHCGEN_EA_MODE(rec->first.operand) != SHC_EA_POSTINC) {
                SUA_ERROR(SUA_BAD_PSEUDO_OPERANDS);
            }
        } else {
            if (rec->first.operand == 0 || rec->second.operand == 0 ||
                (SHCGEN_EA_MODE(rec->second.operand) != SHC_EA_DISP &&
                 SHCGEN_EA_MODE(rec->second.operand) != SHC_EA_INDIRECT)) {
                SUA_ERROR(SUA_BAD_PSEUDO_OPERANDS);
            }
        }
        // The originals test the op again for the write. With the write in
        // the checks' arms, VC4.1's function has 1420 bytes, not 1384, in R26.
        // VC6's function has 1412, not 1376.
        if (rec->op == SHC_OP_EXTLD) {
            write_sua_bytes(out, &rec->first.operand->base, 1);
        } else {
            write_sua_bytes(out, &rec->second.operand->base, 1);
        }
        break;
#endif
    default:
        // R10's g_sua_op_table makes 0x2d and 0x2e pseudo-instructions, which
        // get here. Later releases give every such opcode a case.
        SUA_ERROR(SUA_BAD_OPCODE);
        break;
    }
}
