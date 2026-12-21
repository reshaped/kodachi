// The pseudo-instructions have fixed operand layouts in .sub.
#include "sub_write.h"

#if !SHC_VC6 || defined(SHCPEP_SUB_WRITER)
#define MSG_MISSING_LABEL 4883
#define MSG_MISSING_TMP 4884
#define MSG_BAD_FRAME_MOVE 4885
#define MSG_MISSING_FRAME_SLOT 4886
#define MSG_BAD_PSEUDO_OPERANDS 4887

#define FRAME_SLOT(ea)                                                         \
    ((SHC_EA_MODE(ea) == SHC_EA_INDIRECT || SHC_EA_MODE(ea) == SHC_EA_DISP) && \
     (ea)->base == SHC_REG_FRAME)

void SHC_CDECL write_sub_instruction_record(shc_file *out,
                                            const shcpep_psd *rec)
{
    unsigned char reg;
    unsigned char tmp;
    shcpep_ea *dst;
    shcpep_ea *src;
#if SHC_VC4
    // VC4.1 reuses AL for the CALL test. In R04 to R13, a local makes VC6 spill
    // the opcode before the switch.
    unsigned char op;
#endif
    int width;

    WRITE_POSITION(out, rec);
#if SHC_VC4
    op = rec->op;
#define PSEUDO_OPCODE op
#else
#define PSEUDO_OPCODE rec->op
#endif
    if (PSEUDO_OPCODE == SHC_OP_ENTER || PSEUDO_OPCODE == SHC_OP_EXIT) {
        return;
    }
    write_sub_bytes(out, &rec->expno, 4);
#if SHC_VC4
    op = rec->op;
#endif
    switch (PSEUDO_OPCODE) {
    case SHC_OP_RETURN:
    case SHC_OP_CALL:
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        if (PSEUDO_OPCODE == SHC_OP_CALL) {
            write_sub_bytes(out, &rec->misc, 1);
        }
        if (rec->u1.ea1 != 0 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE &&
            rec->u1.ea1->labels != 0) {
            write_sub_bytes(out, &rec->u1.ea1->labels->lab0, 2);
            if (rec->op != SHC_OP_RETURN) {
                if (rec->tmp == SHCPEP_NO_TMP) {
                    SUB_ERROR(MSG_MISSING_TMP);
                } else {
                    write_sub_bytes(out, &rec->tmp, 1);
                }
            }
        } else {
            SUB_ERROR(MSG_MISSING_LABEL);
        }
        break;

    case SHC_OP_MOV_LOC:
    case SHC_OP_MOVA_LC:
        write_sub_bytes(out, &rec->flg, 1);
        if (rec->op == SHC_OP_MOV_LOC) {
            write_sub_bytes(out, &rec->misc, 1);
        }
        src = rec->u1.ea1;
        if (src == 0 || (dst = rec->u2.ea2) == 0 ||
            (rec->op == SHC_OP_MOV_LOC &&
             (rec->misc & SHCPEP_MOV_LOC_STORE) == 0 &&
             rec->tmp == SHCPEP_NO_TMP)) {
            SUB_ERROR(MSG_BAD_FRAME_MOVE);
        } else if (SHC_EA_MODE(src) == SHC_EA_REG && FRAME_SLOT(dst)) {
            reg = (unsigned char)src->base;
            tmp = rec->tmp;
            g_sub_static_ea.disp = dst->disp;
        } else if (SHC_EA_MODE(dst) == SHC_EA_REG && FRAME_SLOT(src)) {
            // VC4.1 and VC6 branch on MOVA_LC before loading the
            // register. Sharing the load moves it ahead of the test.
            // Only MOV_LOC writes tmp.
            if (rec->op == SHC_OP_MOVA_LC) {
                reg = (unsigned char)dst->base;
            } else {
                reg = (unsigned char)dst->base;
                tmp = rec->tmp;
            }
            g_sub_static_ea.disp = rec->u1.ea1->disp;
        } else {
            SUB_ERROR(MSG_MISSING_FRAME_SLOT);
        }
        write_sub_bytes(out, &reg, 1);
        if (rec->op == SHC_OP_MOV_LOC) {
            write_sub_bytes(out, &tmp, 1);
        }
        write_sub_operand(out, &g_sub_static_ea, SHC_SIZE_LONG);
        write_sub_bytes(out, &rec->sp_travel, 4);
        break;

    case SHC_OP_MOVA_PC:
    case SHC_OP_MOVI:
    case SHC_OP_MOVA_FC:
        src = rec->u1.ea1;
        if (src == 0 || (dst = rec->u2.ea2) == 0 ||
            SHC_EA_MODE(src) != SHC_EA_IMMEDIATE ||
            SHC_EA_MODE(dst) != SHC_EA_REG) {
            SUB_ERROR(MSG_BAD_PSEUDO_OPERANDS);
        }
        if (rec->op == SHC_OP_MOVI || rec->op == SHC_OP_MOVA_FC) {
            write_sub_bytes(out, &rec->flg, 1);
        }
        if (rec->op == SHC_OP_MOVI) {
            write_sub_bytes(out, &rec->misc, 1);
        }
        if (rec->op == SHC_OP_MOVA_FC) {
            reg = (unsigned char)(((unsigned char)rec->u2.ea2->base << 4) |
                                  (rec->tmp & 0x0f));
        } else {
            reg = (unsigned char)rec->u2.ea2->base;
        }
        write_sub_bytes(out, &reg, 1);
        if (rec->op == SHC_OP_MOVI) {
            // VC4.1 in R10 to R03 widens flg into EAX before the mask. As one
            // expression it masks CL first, four bytes longer.
            width = (signed char)rec->flg;
            width &= SHC_SIZE_MASK;
        } else {
            width = SHC_SIZE_LONG;
        }
        write_sub_operand(out, rec->u1.ea1, width);
        break;

    case SHC_OP_FMOV_IMM:
        if (rec->u1.ea1 == 0 || rec->u2.ea2 == 0 ||
            SHC_EA_MODE(rec->u1.ea1) != SHC_EA_IMMEDIATE ||
            SHC_EA_MODE(rec->u2.ea2) != SHC_EA_REG ||
            rec->u2.ea2->base < SHC_REG_FR0 ||
            rec->u2.ea2->base > SHC_REG_FR15 || rec->tmp == SHCPEP_NO_TMP) {
            SUB_ERROR(MSG_BAD_PSEUDO_OPERANDS);
        }
        write_sub_bytes(out, &rec->flg, 1);
        write_sub_bytes(out, &rec->misc, 1);
        write_sub_bytes(out, &rec->u2.ea2->base, 1);
        write_sub_bytes(out, &rec->tmp, 1);
        write_sub_operand(out, rec->u1.ea1, SHC_SIZE_LONG);
        break;

#if SHC_RELEASE >= 5026
    case SHC_OP_FPRSET:
        if (rec->u1.ea1 == 0 || rec->u2.ea2 == 0 ||
            SHC_EA_MODE(rec->u1.ea1) != SHC_EA_REG ||
            rec->u1.ea1->base >= SHC_REG_SP ||
            SHC_EA_MODE(rec->u2.ea2) != SHC_EA_REG ||
            rec->u2.ea2->base >= SHC_REG_SP) {
            SUB_ERROR(MSG_BAD_PSEUDO_OPERANDS);
        }
        write_sub_bytes(out, &rec->flg, 1);
        write_sub_bytes(out, &rec->u1.ea1->base, 1);
        write_sub_bytes(out, &rec->u2.ea2->base, 1);
        break;
    case SHC_OP_EXTLD:
    case SHC_OP_EXTST:
        if (PSEUDO_OPCODE == SHC_OP_EXTLD) {
            if (rec->u1.ea1 == 0 || rec->u2.ea2 == 0 ||
                SHC_EA_MODE(rec->u1.ea1) != SHC_EA_POSTINC) {
                SUB_ERROR(MSG_BAD_PSEUDO_OPERANDS);
            }
        } else if (rec->u1.ea1 == 0 || rec->u2.ea2 == 0 ||
                   (SHC_EA_MODE(rec->u2.ea2) != SHC_EA_DISP &&
                    SHC_EA_MODE(rec->u2.ea2) != SHC_EA_INDIRECT)) {
            SUB_ERROR(MSG_BAD_PSEUDO_OPERANDS);
        }
        if (rec->op == SHC_OP_EXTLD) {
            write_sub_bytes(out, &rec->u1.ea1->base, 1);
        } else {
            write_sub_bytes(out, &rec->u2.ea2->base, 1);
        }
        break;
#endif
    default:
        SUB_ERROR(MSG_NO_SUB_FORMAT);
        break;
    }
}
#endif
