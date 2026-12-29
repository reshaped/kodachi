// Pseudo-instructions start with the position and expression number.
// The remaining bytes depend on the opcode.
#include "sua_fields.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#define MSG_NO_PSEUDO_LAYOUT 4895
#define SUA_MOV_LOC_MISC 0xc0
#define SUA_CALL_MISC 0x80
#define SUA_MOVI_MISC 0x20

int SHC_CDECL read_sua_pseudo_instruction(shcpep_psd *rec)
{
    unsigned char bytes[16];
    int labels;
    int count;
    signed char reg;

    count = read_sua_bytes(bytes, 8);
    if (count == 0) {
        return -1;
    }
    SUA_READ_POSITION(rec, bytes);
    SHCPEP_COPY_B4_FROM(rec->expno, bytes + 4);

    // On EOF VC4.1 returns -1 through the count register. A direct
    // return inside a case puts -1 straight into EAX.
    switch (rec->op) {
    case SHC_OP_RETURN:
        count = read_sua_label_operand(rec);
        if (count == -1) {
            break;
        }
        rec->flg = 0;
#if defined(SHC_SATURN) || defined(SHC_SF3)
        rec->tmp = shcpep_return_tmp(1);
#else
        rec->tmp = 1;
#endif
        break;
    case SHC_OP_CALL:
        if (read_sua_bytes(bytes, 1) == 0) {
            count = -1;
            break;
        }
        rec->misc = bytes[0] & SUA_CALL_MISC;
        // Fall through.
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        count = read_sua_label_operand(rec);
        if (count == -1) {
            break;
        }
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        rec->flg = 0;
        rec->tmp = bytes[0];
        break;
    case SHC_OP_MOV_LOC:
        if (read_sua_bytes(bytes, 4) == 0) {
            count = -1;
            break;
        }
        rec->flg = bytes[0] & SUA_FLAGS;
        rec->misc = bytes[1] & SUA_MOV_LOC_MISC;
        SUA_ALLOCATE(rec->u1.ea1);
        SUA_ALLOCATE(rec->u2.ea2);
        reg = (signed char)bytes[2];
        rec->tmp = bytes[3];
        if ((rec->misc & SHCPEP_MOV_LOC_STORE) == SHCPEP_MOV_LOC_STORE) {
            rec->u1.ea1->mode = SHC_EA_REG;
            rec->u1.ea1->base = reg;
            rec->u2.ea2->base = SHC_REG_FRAME;
            if (read_sua_bytes(bytes + 3, 1) == 0) {
                count = -1;
                break;
            }
            if (read_sua_bytes(bytes + 4, 4) == 0) {
                count = -1;
                break;
            }
            set_ea_disp_sign_extended(bytes + 4, rec->u2.ea2, 4);
            if (rec->u2.ea2->disp == 0) {
                rec->u2.ea2->mode = SHC_EA_INDIRECT;
            } else {
                rec->u2.ea2->mode = SHC_EA_DISP;
            }
        } else {
            rec->u2.ea2->mode = SHC_EA_REG;
            rec->u2.ea2->base = reg;
            rec->u1.ea1->base = SHC_REG_FRAME;
            if (read_sua_bytes(bytes + 3, 1) == 0) {
                count = -1;
                break;
            }
            if (read_sua_bytes(bytes + 4, 4) == 0) {
                count = -1;
                break;
            }
            set_ea_disp_sign_extended(bytes + 4, rec->u1.ea1, 4);
            if (rec->u1.ea1->disp == 0) {
                rec->u1.ea1->mode = SHC_EA_INDIRECT;
            } else {
                rec->u1.ea1->mode = SHC_EA_DISP;
            }
        }
        if (read_sua_bytes(bytes, 4) == 0) {
            count = -1;
            break;
        }
        count = read_sua_bytes(bytes, 4);
        if (count == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B4_FROM(rec->sp_travel, bytes);
        break;
    case SHC_OP_MOVA_LC:
        count = read_sua_bytes(bytes, 15);
        if (count == 0) {
            count = -1;
            break;
        }
        rec->flg = bytes[0] & SUA_FLAGS;
        SUA_ALLOCATE(rec->u1.ea1);
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = (signed char)bytes[1];
        rec->u2.ea2->mode = SHC_EA_REG;
        rec->u1.ea1->base = SHC_REG_FRAME;
        SHCPEP_COPY_B4_FROM(rec->u1.ea1->disp, bytes + 3);
        if (rec->u1.ea1->disp == 0) {
            rec->u1.ea1->mode = SHC_EA_INDIRECT;
        } else {
            rec->u1.ea1->mode = SHC_EA_DISP;
        }
        SHCPEP_COPY_B4_FROM(rec->sp_travel, bytes + 11);
        break;
    case SHC_OP_MOVA_PC:
        if (read_sua_bytes(bytes, 2) == 0) {
            count = -1;
            break;
        }
        rec->flg = 0;
        SUA_ALLOCATE(rec->u1.ea1);
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = (signed char)bytes[0];
        rec->u2.ea2->mode = SHC_EA_REG;
        rec->u1.ea1->mode = SHC_EA_IMMEDIATE;
        if (read_sua_bytes(bytes, 4) == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B4_FROM(rec->u1.ea1->disp, bytes);
        count = read_sua_bytes(&labels, sizeof(labels));
        if (count == 0) {
            count = -1;
            break;
        }
        read_sua_label_refs(labels, rec->u1.ea1);
        break;
    case SHC_OP_MOVI:
        if (read_sua_bytes(bytes, 3) == 0) {
            count = -1;
            break;
        }
        rec->flg = bytes[0] & SUA_FLAGS;
        rec->misc = bytes[1] & SUA_MOVI_MISC;
        SUA_ALLOCATE(rec->u1.ea1);
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = (signed char)bytes[2];
        rec->u2.ea2->mode = SHC_EA_REG;
        if (read_sua_bytes(bytes + 3, 1) == 0) {
            count = -1;
            break;
        }
        rec->u1.ea1->mode = SHC_EA_IMMEDIATE;
        if (read_sua_bytes(bytes + 4, 4) == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B4_FROM(rec->u1.ea1->disp, bytes + 4);
        count = read_sua_bytes(&labels, sizeof(labels));
        if (count == 0) {
            count = -1;
            break;
        }
        read_sua_label_refs(labels, rec->u1.ea1);
        break;
    case SHC_OP_MOVA_FC:
        if (read_sua_bytes(bytes, 2) == 0) {
            count = -1;
            break;
        }
        rec->flg = bytes[0] & SUA_FLAGS;
        SUA_ALLOCATE(rec->u1.ea1);
        SUA_ALLOCATE(rec->u2.ea2);
        rec->tmp = bytes[1] & 0x0f;
        reg = (signed char)(((char)bytes[1] >> 4) & 0x0f);
        rec->u2.ea2->mode = SHC_EA_REG;
        rec->u2.ea2->base = reg;
        if (read_sua_bytes(bytes + 2, 1) == 0) {
            count = -1;
            break;
        }
        rec->u1.ea1->mode = SHC_EA_IMMEDIATE;
        if (read_sua_bytes(bytes + 3, 4) == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B4_FROM(rec->u1.ea1->disp, bytes + 3);
        count = read_sua_bytes(&labels, sizeof(labels));
        if (count == 0) {
            count = -1;
            break;
        }
        read_sua_label_refs(labels, rec->u1.ea1);
        break;
    case SHC_OP_FMOV_IMM:
        if (read_sua_bytes(bytes, 4) == 0) {
            count = -1;
            break;
        }
        rec->flg = bytes[0] & SUA_FLAGS;
        rec->misc = bytes[1];
        SUA_ALLOCATE(rec->u1.ea1);
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = (signed char)bytes[2];
        rec->tmp = bytes[3];
        rec->u2.ea2->mode = SHC_EA_REG;
        if (read_sua_bytes(bytes + 3, 1) == 0) {
            count = -1;
            break;
        }
        rec->u1.ea1->mode = SHC_EA_IMMEDIATE;
        if (read_sua_bytes(bytes + 4, 4) == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B4_FROM(rec->u1.ea1->disp, bytes + 4);
        count = read_sua_bytes(&labels, sizeof(labels));
        if (count == 0) {
            count = -1;
            break;
        }
        read_sua_label_refs(labels, rec->u1.ea1);
        break;
#if SHC_RELEASE == 5010
    // R10's tables mark 0x2d and FPRSET's code 0x2e as
    // pseudo-instructions, and neither has a layout here. These labels
    // extend VC4.1's jump table to 0x2e, with both entries at the
    // default. The .sub writer reports message 4888 for them.
    case 0x2d:
    case SHC_OP_FPRSET:
#else
    case SHC_OP_FPRSET:
        count = read_sua_bytes(bytes, 3);
        if (count == 0) {
            count = -1;
            break;
        }
        rec->flg = bytes[0] & SUA_FLAGS;
        SUA_ALLOCATE(rec->u1.ea1);
        rec->u1.ea1->base = (signed char)bytes[1];
        rec->u1.ea1->mode = SHC_EA_REG;
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = (signed char)bytes[2];
        rec->u2.ea2->mode = SHC_EA_REG;
        break;
    case SHC_OP_EXTLD:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        rec->flg = 0;
        SUA_ALLOCATE(rec->u1.ea1);
        rec->u1.ea1->base = (signed char)bytes[0];
        rec->u1.ea1->mode = SHC_EA_POSTINC;
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = SHC_REG_XMTRX;
        rec->u2.ea2->mode = SHC_EA_REG;
        break;
    case SHC_OP_EXTST:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        rec->flg = 0;
        SUA_ALLOCATE(rec->u1.ea1);
        rec->u1.ea1->base = SHC_REG_XMTRX;
        rec->u1.ea1->mode = SHC_EA_REG;
        SUA_ALLOCATE(rec->u2.ea2);
        rec->u2.ea2->base = (signed char)bytes[0];
        rec->u2.ea2->mode = SHC_EA_INDIRECT;
        break;
#endif
    default:
        report_compiler_message(0, 0, MSG_NO_PSEUDO_LAYOUT, 0, 0);
        break;
    }
    return count;
}
