// SHCASM's layout records. Counts and locations take four bytes.
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_output.h"
#include "shcpep_records.h"

#define OFB_FLAGS 0xe3
#define OFB_MOV_FLAGS 0xc0
#define OFB_TMP_NONZERO 0x20
#define OFB_R0 0x10
#define OFB_FR 0x08
#define OFB_BUFFER_BYTES 256

#define WRITE_OFB(buf, bytes)                                                  \
    do {                                                                       \
        if (write_file_bytes(g_ofb_cur_fp, buf, bytes) == -1) {                \
            report_compiler_message(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);         \
        }                                                                      \
    } while (0)

#define PUT_OPCODE_SIZE(buf, rec)                                              \
    do {                                                                       \
        (buf)[0] = (rec)->op;                                                  \
        (buf)[1] = (unsigned char)compute_record_code_size(rec);               \
    } while (0)

void SHC_CDECL write_ofb_record(shc_file *fp, shcpep_psd *rec, int location,
                                short pool_size)
{
    g_ofb_cur_fp = fp;
    switch (rec->op) {
    case SHC_OP_MOV_LOC:
        write_ofb_mov_loc_record(rec);
        break;
    case SHC_OP_MOVA_LC:
        write_ofb_mova_lc_record(rec);
        break;
    case SHC_OP_MOVI:
    case SHC_OP_FMOV_IMM:
        write_ofb_immediate_record(rec);
        break;
    case SHC_OP_CALL:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
    case SHC_OP_MOVA_PC:
    case SHC_OP_MOVA_FC:
        write_ofb_label_operand_record(rec, location);
        break;
    case SHC_OP_RETURN:
    case SHC_OP_JUMP:
        write_ofb_jump_record(rec, location, pool_size);
        break;
    case SHC_OP_LABEL:
    case SHC_OP_CLABEL:
    case SHC_OP_DLABEL:
    case SHC_OP_FLABEL:
        write_ofb_label_record(rec);
        break;
    case SHC_OP_CASEJMP:
        write_ofb_casejmp_record(rec, location);
        break;
    case SHC_OP_CTBL:
        write_ofb_ctbl_record(rec, location);
        break;
    case SHC_OP_RTE:
    case SHC_OP_BRA:
    case SHC_OP_JMP:
    case SHC_OP_RTS:
        write_ofb_transfer_record(rec, location, pool_size);
        break;
    case SHC_OP_ENTER:
        write_ofb_enter_record(rec);
        break;
    case SHC_OP_EXIT:
        write_ofb_exit_record(rec, location, pool_size);
        break;
    case SHC_OP_ASM:
        write_ofb_inline_asm_record(rec, location);
        break;
#if SHC_RELEASE == 5010
    case SHC_OP_FADD:
    case SHC_OP_FSUB:
    case SHC_OP_FMUL:
    case SHC_OP_FDIV:
#else
    case SHC_OP_FPRSET:
#endif
        write_ofb_fp_record(rec, location);
        break;
    }
}

#define PUT_MOV_LOC(buf, frame, reg)                                           \
    do {                                                                       \
        SHCPEP_COPY_B4_TO((buf) + 4, (frame)->disp);                           \
        if ((reg)->base == SHC_REG_R0) {                                       \
            (buf)[3] |= OFB_R0;                                                \
        }                                                                      \
        if ((reg)->base >= SHC_REG_FR0 && (reg)->base <= SHC_REG_FR15) {       \
            (buf)[3] |= OFB_FR;                                                \
        }                                                                      \
    } while (0)

void SHC_CDECL write_ofb_mov_loc_record(shcpep_psd *rec)
{
    unsigned char buf[12];

    PUT_OPCODE_SIZE(buf, rec);
    buf[2] = rec->flg & OFB_FLAGS;
    buf[3] = rec->misc & OFB_MOV_FLAGS;
    if (rec->tmp != 0) {
        buf[3] |= OFB_TMP_NONZERO;
    }
    if ((rec->misc & SHCPEP_MOV_LOC_STORE) != 0) {
        PUT_MOV_LOC(buf, rec->u2.ea2, rec->u1.ea1);
    } else {
        PUT_MOV_LOC(buf, rec->u1.ea1, rec->u2.ea2);
    }
    SHCPEP_COPY_B4_TO(buf + 8, rec->sp_travel);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_mova_lc_record(shcpep_psd *rec)
{
    unsigned char buf[11];

    PUT_OPCODE_SIZE(buf, rec);
    buf[2] = rec->flg & OFB_FLAGS;
    if (rec->u2.ea2->base == SHC_REG_R0) {
        buf[2] |= OFB_R0;
    }
    SHCPEP_COPY_B4_TO(buf + 3, rec->u1.ea1->disp);
    SHCPEP_COPY_B4_TO(buf + 7, rec->sp_travel);
    WRITE_OFB(buf, sizeof(buf));
}

// The header ends in operand one's displacement and label count.
// Flush between pairs, leaving room for both words of the next pair.
#define WRITE_VALUE(buf, offset, ea)                                           \
    do {                                                                       \
        int count;                                                             \
        int used;                                                              \
        const shcpep_label_ref *pair;                                          \
        SHCPEP_COPY_B4_TO((buf) + (offset), (ea)->disp);                       \
        count = 0;                                                             \
        for (pair = (ea)->labels; pair != 0; pair = pair->next) {              \
            if (pair->lab0 != 0) {                                             \
                count++;                                                       \
            }                                                                  \
            if (pair->lab1 != 0) {                                             \
                count++;                                                       \
            }                                                                  \
        }                                                                      \
        SHCPEP_COPY_B4_TO((buf) + (offset) + 4, count);                        \
        WRITE_OFB(buf, (offset) + 8);                                          \
        used = 0;                                                              \
        for (pair = (ea)->labels; pair != 0; pair = pair->next) {              \
            if (pair->lab0 != 0) {                                             \
                SHCPEP_COPY_B2_TO((buf) + used, pair->lab0);                   \
                used += 2;                                                     \
            }                                                                  \
            if (pair->lab1 != 0) {                                             \
                SHCPEP_COPY_B2_TO((buf) + used, pair->lab1);                   \
                used += 2;                                                     \
            }                                                                  \
            if (used + 2 >= OFB_BUFFER_BYTES - 1) {                            \
                WRITE_OFB(buf, used);                                          \
                used = 0;                                                      \
            }                                                                  \
        }                                                                      \
        if (used != 0) {                                                       \
            WRITE_OFB(buf, used);                                              \
        }                                                                      \
    } while (0)

void SHC_CDECL write_ofb_immediate_record(shcpep_psd *rec)
{
    unsigned char buf[OFB_BUFFER_BYTES];

    PUT_OPCODE_SIZE(buf, rec);
    if (rec->op == SHC_OP_MOVI) {
        buf[2] = rec->flg & OFB_FLAGS;
    } else if (rec->op == SHC_OP_FMOV_IMM) {
        buf[2] = rec->flg & SHCPEP_IN_DELAY_SLOT;
        if (rec->tmp != 0) {
            buf[2] |= OFB_TMP_NONZERO;
        }
    }
    WRITE_VALUE(buf, 3, rec->u1.ea1);
}

void SHC_CDECL write_ofb_label_operand_record(shcpep_psd *rec, int location)
{
    unsigned char buf[OFB_BUFFER_BYTES];

    PUT_OPCODE_SIZE(buf, rec);
    WRITE_OFB(buf, 2);
    if (rec->op == SHC_OP_JUMPT || rec->op == SHC_OP_JUMPF) {
        buf[0] = rec->misc;
        WRITE_OFB(buf, 1);
    }
    SHCPEP_COPY_B4_TO(buf, location);
    WRITE_VALUE(buf, 4, rec->u1.ea1);
}

void SHC_CDECL write_ofb_jump_record(shcpep_psd *rec, int location,
                                     short pool_size)
{
    unsigned char buf[OFB_BUFFER_BYTES];

    PUT_OPCODE_SIZE(buf, rec);
    SHCPEP_COPY_B4_TO(buf + 2, location);
    WRITE_VALUE(buf, 6, rec->u1.ea1);
    SHCPEP_COPY_B2_TO(buf, pool_size);
    WRITE_OFB(buf, 2);
}

void SHC_CDECL write_ofb_label_record(shcpep_psd *rec)
{
    unsigned char buf[3];

    buf[0] = rec->op;
    SHCPEP_COPY_B2_TO(buf + 1, rec->u1.labno);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_casejmp_record(shcpep_psd *rec, int location)
{
    unsigned char buf[18];

    PUT_OPCODE_SIZE(buf, rec);
    SHCPEP_COPY_B4_TO(buf + 2, location);
    SHCPEP_COPY_B2_TO(buf + 6, rec->filno);
    SHCPEP_COPY_B2_TO(buf + 8, rec->linno);
    SHCPEP_COPY_B4_TO(buf + 10, rec->u1.casmin);
    SHCPEP_COPY_B4_TO(buf + 14, rec->u2.val);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_ctbl_record(shcpep_psd *rec, int location)
{
    unsigned char buf[9];
    int bytes;

    buf[0] = rec->op;
    bytes = 4 * rec->filno;
    SHCPEP_COPY_B4_TO(buf + 1, bytes);
    SHCPEP_COPY_B4_TO(buf + 5, location);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_transfer_record(shcpep_psd *rec, int location,
                                         short pool_size)
{
    unsigned char buf[9];

    PUT_OPCODE_SIZE(buf, rec);
    SHCPEP_COPY_B4_TO(buf + 2, location);
    SHCPEP_COPY_B2_TO(buf + 6, pool_size);
    buf[8] = rec->flg & SHCPEP_IN_DELAY_SLOT;
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_enter_record(shcpep_psd *rec)
{
    unsigned char buf[2];

    PUT_OPCODE_SIZE(buf, rec);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_exit_record(shcpep_psd *rec, int location,
                                     short pool_size)
{
    unsigned char buf[8];

    PUT_OPCODE_SIZE(buf, rec);
    SHCPEP_COPY_B4_TO(buf + 2, location);
    SHCPEP_COPY_B2_TO(buf + 6, pool_size);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_inline_asm_record(shcpep_psd *rec, int location)
{
    unsigned char buf[9];

    buf[0] = rec->op;
    SHCPEP_COPY_B4_TO(buf + 1, location);
    SHCPEP_COPY_B4_TO(buf + 5, rec->u2.asm_size);
    WRITE_OFB(buf, sizeof(buf));
}

void SHC_CDECL write_ofb_fp_record(shcpep_psd *rec, int location)
{
#if SHC_RELEASE == 5010
    unsigned char buf[6];

    PUT_OPCODE_SIZE(buf, rec);
    SHCPEP_COPY_B4_TO(buf + 2, location);
    WRITE_OFB(buf, sizeof(buf));
#else
    // From R26 both VC4.1 and VC6 reserve the full 256 bytes for
    // FPRSET even though only the first three go out.
    unsigned char buf[OFB_BUFFER_BYTES];

    (void)location;
    PUT_OPCODE_SIZE(buf, rec);
    buf[2] = rec->flg & OFB_FLAGS;
    WRITE_OFB(buf, 3);
#endif
}
