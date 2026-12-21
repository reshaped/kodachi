// Writes OFA, whose records shcgen_ofa.h describes and SHCASM reads in
// read_ofb_layout_record.
#include "shcgen_ofa.h"
#include "shcgen_psd.h"
#include "shcgen_request.h"

#define COPY_B2(dst, src)                                                      \
    do {                                                                       \
        (dst)[0] = ((const unsigned char *)&(src))[0];                         \
        (dst)[1] = ((const unsigned char *)&(src))[1];                         \
    } while (0)

#define COPY_B4(dst, src)                                                      \
    do {                                                                       \
        (dst)[0] = ((const unsigned char *)&(src))[0];                         \
        (dst)[1] = ((const unsigned char *)&(src))[1];                         \
        (dst)[2] = ((const unsigned char *)&(src))[2];                         \
        (dst)[3] = ((const unsigned char *)&(src))[3];                         \
    } while (0)

// OFA_INSTRUCTION_FLAGS selects the bits of rec->flg that SHCASM reads. These
// bits are the size code in the low two and the three high flags,
// SHCGEN_IN_DELAY_SLOT among them. The writers add flags of their own.
// OFA_WORK_NOT_R0 marks a rec->tmp other than 0: a work register other than
// R0, or -1 for none. OFA_R0_OPERAND marks the register a MOV_LOC moves, or a
// MOVA_LC's destination, as R0. OFA_FR_OPERAND marks a MOV_LOC's register as
// one of FR0 to FR15.
#define OFA_INSTRUCTION_FLAGS 0xe3
#define OFA_WORK_NOT_R0 0x20
#define OFA_R0_OPERAND 0x10
#define OFA_FR_OPERAND 0x08

#define WRITE_OFA(buf, bytes)                                                  \
    do {                                                                       \
        if (write_file_bytes(g_ofa_cur_fp, buf, (bytes)) == -1) {              \
            report_compiler_message(0, 0, SHCGEN_MSG_WRITE_FAILED, 0, 0);      \
        }                                                                      \
    } while (0)

void SHC_CDECL write_ofa_record(shcgen_file *fp, shcgen_psd *rec, int lc,
                                short pool_size)
{
    g_ofa_cur_fp = fp;
    switch (rec->op) {
    case SHC_OP_MOV_LOC:
        write_ofa_mov_loc_record(rec);
        break;
    case SHC_OP_MOVA_LC:
        write_ofa_mova_lc_record(rec);
        break;
    case SHC_OP_MOVI:
    case SHC_OP_FMOV_IMM:
        write_ofa_immediate_record(rec);
        break;
    case SHC_OP_CALL:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
    case SHC_OP_MOVA_PC:
    case SHC_OP_MOVA_FC:
        write_ofa_label_operand_record(rec, lc);
        break;
    case SHC_OP_RETURN:
    case SHC_OP_JUMP:
        write_ofa_jump_record(rec, lc, pool_size);
        break;
    case SHC_OP_LABEL:
    case SHC_OP_CLABEL:
    case SHC_OP_DLABEL:
    case SHC_OP_FLABEL:
        write_ofa_label_record(rec);
        break;
    case SHC_OP_CASEJMP:
        write_ofa_casejmp_record(rec, lc);
        break;
    case SHC_OP_CTBL:
        write_ofa_ctbl_record(rec, lc);
        break;
    case SHC_OP_RTE:
    case SHC_OP_BRA:
    case SHC_OP_JMP:
    case SHC_OP_RTS:
        write_ofa_transfer_record(rec, lc, pool_size);
        break;
    case SHC_OP_ENTER:
        write_ofa_enter_record(rec);
        break;
    case SHC_OP_EXIT:
        write_ofa_exit_record(rec, lc, pool_size);
        break;
    case SHC_OP_ASM:
        write_ofa_asm_record(rec, lc);
        break;
#if SHC_RELEASE == 5010
    case SHC_OP_FADD:
    case SHC_OP_FSUB:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
#else
    case SHC_OP_FPRSET:
#endif
        write_ofa_fp_record(rec, lc);
        break;
    default:
        break;
    }
}

void SHC_CDECL write_ofa_mov_loc_record(shcgen_psd *rec)
{
    unsigned char buf[12];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    buf[2] = (unsigned char)(rec->flg & OFA_INSTRUCTION_FLAGS);
    buf[3] = (unsigned char)(rec->misc &
                             (SHCGEN_MOV_LOC_STORE | SHCGEN_MOV_LOC_UNSIGNED));
    if (rec->tmp != SHC_REG_R0) {
        buf[3] |= OFA_WORK_NOT_R0;
    }
    if ((rec->misc & SHCGEN_MOV_LOC_STORE) != 0) {
        COPY_B4(&buf[4], rec->second.operand->disp);
        if (rec->first.operand->base == SHC_REG_R0) {
            buf[3] |= OFA_R0_OPERAND;
        }
        if (rec->first.operand->base >= SHC_REG_FR0 &&
            rec->first.operand->base <= SHC_REG_FR15) {
            buf[3] |= OFA_FR_OPERAND;
        }
    } else {
        COPY_B4(&buf[4], rec->first.operand->disp);
        if (rec->second.operand->base == SHC_REG_R0) {
            buf[3] |= OFA_R0_OPERAND;
        }
        if (rec->second.operand->base >= SHC_REG_FR0 &&
            rec->second.operand->base <= SHC_REG_FR15) {
            buf[3] |= OFA_FR_OPERAND;
        }
    }
    COPY_B4(&buf[8], rec->sptravel);
    WRITE_OFA(buf, 12);
}

void SHC_CDECL write_ofa_mova_lc_record(shcgen_psd *rec)
{
    unsigned char buf[11];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    buf[2] = (unsigned char)(rec->flg & OFA_INSTRUCTION_FLAGS);
    if (rec->second.operand->base == SHC_REG_R0) {
        buf[2] |= OFA_R0_OPERAND;
    }
    COPY_B4(&buf[3], rec->first.operand->disp);
    COPY_B4(&buf[7], rec->sptravel);
    WRITE_OFA(buf, 11);
}

// Write buf's first count_at bytes and the count of the nonzero labels in
// head's nodes. Then write those labels, two bytes each, lab0 before lab1.
// The labels gather in buf, which goes out once they fill 254 bytes. A node
// adds at most four, so buf's 256 always hold them.
#define WRITE_OFA_LABELS(buf, head, count_at)                                  \
    do {                                                                       \
        int label_count;                                                       \
        int n;                                                                 \
        shcgen_label_ref *lbl;                                                 \
        label_count = 0;                                                       \
        for (lbl = (head); lbl != 0; lbl = lbl->next) {                        \
            if (lbl->lab0 != 0) {                                              \
                label_count++;                                                 \
            }                                                                  \
            if (lbl->lab1 != 0) {                                              \
                label_count++;                                                 \
            }                                                                  \
        }                                                                      \
        COPY_B4(&buf[count_at], label_count);                                  \
        WRITE_OFA(buf, (count_at) + 4);                                        \
        n = 0;                                                                 \
        for (lbl = (head); lbl != 0; lbl = lbl->next) {                        \
            if (lbl->lab0 != 0) {                                              \
                COPY_B2(&buf[n], lbl->lab0);                                   \
                n += 2;                                                        \
            }                                                                  \
            if (lbl->lab1 != 0) {                                              \
                COPY_B2(&buf[n], lbl->lab1);                                   \
                n += 2;                                                        \
            }                                                                  \
            if (n + 2 >= 0xff) {                                               \
                WRITE_OFA(buf, n);                                             \
                n = 0;                                                         \
            }                                                                  \
        }                                                                      \
        if (n != 0) {                                                          \
            WRITE_OFA(buf, n);                                                 \
        }                                                                      \
    } while (0)

void SHC_CDECL write_ofa_immediate_record(shcgen_psd *rec)
{
    unsigned char buf[256];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    if (rec->op == SHC_OP_MOVI) {
        buf[2] = (unsigned char)(rec->flg & OFA_INSTRUCTION_FLAGS);
    } else if (rec->op == SHC_OP_FMOV_IMM) {
        buf[2] = (unsigned char)(rec->flg & SHCGEN_IN_DELAY_SLOT);
        if (rec->tmp != SHC_REG_R0) {
            buf[2] |= OFA_WORK_NOT_R0;
        }
    }
    COPY_B4(&buf[3], rec->first.operand->disp);
    WRITE_OFA_LABELS(buf, rec->first.operand->labels, 7);
}

void SHC_CDECL write_ofa_label_operand_record(shcgen_psd *rec, int lc)
{
    unsigned char buf[256];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    WRITE_OFA(buf, 2);
    if (rec->op == SHC_OP_JUMPT || rec->op == SHC_OP_JUMPF) {
        buf[0] = rec->misc;
        WRITE_OFA(buf, 1);
    }
    COPY_B4(&buf[0], lc);
    COPY_B4(&buf[4], rec->first.operand->disp);
    WRITE_OFA_LABELS(buf, rec->first.operand->labels, 8);
}

void SHC_CDECL write_ofa_jump_record(shcgen_psd *rec, int lc, short pool_size)
{
    unsigned char buf[256];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    COPY_B4(&buf[2], lc);
    COPY_B4(&buf[6], rec->first.operand->disp);
    WRITE_OFA_LABELS(buf, rec->first.operand->labels, 10);
    COPY_B2(&buf[0], pool_size);
    WRITE_OFA(buf, 2);
}

void SHC_CDECL write_ofa_label_record(shcgen_psd *rec)
{
    unsigned char buf[3];

    buf[0] = rec->op;
    COPY_B2(&buf[1], rec->first.label);
    WRITE_OFA(buf, 3);
}

void SHC_CDECL write_ofa_casejmp_record(shcgen_psd *rec, int lc)
{
    unsigned char buf[18];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    COPY_B4(&buf[2], lc);
    COPY_B2(&buf[6], rec->filno);
    COPY_B2(&buf[8], rec->linno);
    COPY_B4(&buf[10], rec->first.value);
    COPY_B4(&buf[14], rec->second.value);
    WRITE_OFA(buf, 18);
}

void SHC_CDECL write_ofa_ctbl_record(shcgen_psd *rec, int lc)
{
    unsigned char buf[9];
    int byte_len;

    buf[0] = rec->op;
    byte_len = (int)rec->filno * 4;
    COPY_B4(&buf[1], byte_len);
    COPY_B4(&buf[5], lc);
    WRITE_OFA(buf, 9);
}

void SHC_CDECL write_ofa_transfer_record(shcgen_psd *rec, int lc,
                                         short pool_size)
{
    unsigned char buf[9];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    COPY_B4(&buf[2], lc);
    COPY_B2(&buf[6], pool_size);
    buf[8] = (unsigned char)(rec->flg & SHCGEN_IN_DELAY_SLOT);
    WRITE_OFA(buf, 9);
}

void SHC_CDECL write_ofa_enter_record(shcgen_psd *rec)
{
    unsigned char buf[2];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    WRITE_OFA(buf, 2);
}

void SHC_CDECL write_ofa_exit_record(shcgen_psd *rec, int lc, short pool_size)
{
    unsigned char buf[8];

    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
    COPY_B4(&buf[2], lc);
    COPY_B2(&buf[6], pool_size);
    WRITE_OFA(buf, 8);
}

void SHC_CDECL write_ofa_asm_record(shcgen_psd *rec, int lc)
{
    unsigned char buf[9];

    buf[0] = rec->op;
    COPY_B4(&buf[1], lc);
    COPY_B4(&buf[5], rec->second.asm_size);
    WRITE_OFA(buf, 9);
}

void SHC_CDECL write_ofa_fp_record(shcgen_psd *rec, int lc)
{
#if SHC_RELEASE == 5010
    unsigned char buf[6];
#else
    // The original gives a three-byte record this buffer.
    unsigned char buf[256];

    (void)lc;
#endif
    buf[0] = rec->op;
    buf[1] = (unsigned char)compute_record_code_size(rec);
#if SHC_RELEASE == 5010
    COPY_B4(&buf[2], lc);
    WRITE_OFA(buf, 6);
#else
    buf[2] = (unsigned char)(rec->flg & OFA_INSTRUCTION_FLAGS);
    WRITE_OFA(buf, 3);
#endif
}
