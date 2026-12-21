// The .sua body follows the opcode byte. Each read can stop it at EOF.
#include "sua_fields.h"

#define MSG_BAD_SUA_CLASS 4893
#define MSG_BAD_OPERAND_COUNT 4894
#define MSG_BAD_OPERAND_MODE 4896
#define MSG_BAD_OPERAND_SIZE 4897
#define MSG_BAD_DISP_SIZE 4898
#define MSG_TRUNCATED_LABELS 4899

// g_sua_op_class_table selects a layout independently of the action
// that read_sua_record takes on the record.
#define BODY_SWITCH 1
#define BODY_CASEJMP 2
#define BODY_CTBL 3
#define BODY_CENT 4
#define BODY_LABEL 5
#define BODY_LINE 6
#define BODY_SCOPE 7
#define BODY_INSTRUCTION 8
#define BODY_PSEUDO 9
#define BODY_ENTER_EXIT 10
#define BODY_ASM 11
#define BODY_SECTION 12
#define SUA_INSTRUCTION_MISC 0xa0

int SHC_CDECL read_sua_record_body(shc_file *fp, shcpep_psd *rec, int op)
{
    unsigned char opcode = (unsigned char)op;
    char bytes[16];
    int count = 0;

    g_sua_read_fp = fp;
    switch (g_sua_op_class_table[opcode]) {
    case BODY_SWITCH:
        break;
    case BODY_CASEJMP:
        count = read_sua_bytes(bytes, 16);
        if (count == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B4_FROM(rec->expno, bytes);
        SUA_READ_POSITION(rec, bytes + 4);
        SHCPEP_COPY_B4_FROM(rec->u1.casmin, bytes + 8);
        SHCPEP_COPY_B4_FROM(rec->u2.val, bytes + 12);
        break;
    case BODY_CTBL:
        count = read_sua_bytes(bytes, 4);
        if (count == 0) {
            count = -1;
            break;
        }
        SUA_READ_POSITION(rec, bytes);
        break;
    case BODY_CENT:
        count = read_sua_bytes(bytes, 2);
        if (count == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B2_FROM(rec->u1.lbl.labno, bytes);
        break;
    case BODY_LABEL:
        count = read_sua_bytes(bytes, 6);
        if (count == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B2_FROM(rec->u1.lbl.labno, bytes);
        SHCPEP_COPY_B4_FROM(rec->sp_travel, bytes + 2);
        break;
    case BODY_LINE:
        count = read_sua_bytes(bytes, 5);
        if (count == 0) {
            count = -1;
            break;
        }
        SUA_READ_POSITION(rec, bytes);
        rec->u1.lin.state = (signed char)bytes[4];
        break;
    case BODY_SCOPE:
        break;
    case BODY_INSTRUCTION:
        count = read_sua_bytes(bytes, 11);
        if (count == 0) {
            count = -1;
            break;
        }
        SUA_READ_POSITION(rec, bytes);
        SHCPEP_COPY_B4_FROM(rec->expno, bytes + 4);
        rec->flg = bytes[8] & SUA_FLAGS;
        rec->misc = bytes[9] & SUA_INSTRUCTION_MISC;
        switch (bytes[10]) {
        case 0:
            rec->u1.ea1 = 0;
            rec->u2.ea2 = 0;
            break;
        case 1:
            count = read_sua_operand(rec, 1);
            if (count == -1) {
                break;
            }
            rec->u2.ea2 = 0;
            break;
        case 2:
            count = read_sua_operand(rec, 1);
            if (count == -1) {
                break;
            }
            count = read_sua_operand(rec, 2);
            break;
        default:
            report_compiler_message(0, 0, MSG_BAD_OPERAND_COUNT, 0, 0);
            break;
        }
        break;
    case BODY_PSEUDO:
        count = read_sua_pseudo_instruction(rec);
        break;
    // CTBL has the same fields. VC4.1 and VC6 have a separate read
    // here, with its own return on EOF.
    case BODY_ENTER_EXIT:
        count = read_sua_bytes(bytes, 4);
        if (count == 0) {
            count = -1;
            break;
        }
        SUA_READ_POSITION(rec, bytes);
        break;
    case BODY_ASM:
        count = read_sua_bytes(bytes, 12);
        if (count == 0) {
            count = -1;
            break;
        }
        SUA_READ_POSITION(rec, bytes);
        SHCPEP_COPY_B4_FROM(rec->u1.body_offset, bytes + 4);
        SHCPEP_COPY_B4_FROM(rec->u2.asm_size, bytes + 8);
        break;
    case BODY_SECTION:
        count = read_sua_bytes(bytes, 2);
        if (count == 0) {
            count = -1;
            break;
        }
        SHCPEP_COPY_B2_FROM(rec->filno, bytes);
        break;
    default:
        report_compiler_message(0, 0, MSG_BAD_SUA_CLASS, 0, 0);
        break;
    }
    return count;
}

int SHC_CDECL read_sua_bytes(void *buf, int count)
{
    int n = read_file_bytes(g_sua_read_fp, buf, count);

    if (n == -1) {
        report_compiler_message(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    }
    return n;
}

// VC4.1 and VC6 read an unaligned word with MOVSX. With memcpy
// in signed_word both emit a call. Native builds use memcpy because
// the word can start at an odd byte.
#if SHC_VC4 || SHC_VC6
#define signed_word(bytes) (*(const short *)(bytes))
#else
static short signed_word(const void *bytes)
{
    short result;

    memcpy(&result, bytes, sizeof(result));
    return result;
}
#endif

int SHC_CDECL read_sua_operand(shcpep_psd *rec, int slot)
{
    shcpep_ea *ea;
    int count;
    int size;
    char bytes[5];
    int labels;
    int displacement;

    memset(bytes, 0, sizeof(bytes));
    SUA_ALLOCATE(ea);
    switch (slot) {
    case 1:
        rec->u1.ea1 = ea;
        break;
    case 2:
        rec->u2.ea2 = ea;
        break;
    default:
        report_compiler_message(0, 0, MSG_BAD_OPERAND_COUNT, 0, 0);
        break;
    }
    count = read_sua_bytes(bytes, 1);
    if (count == 0) {
        return -1;
    }
    ea->mode |= bytes[0] & SHC_EA_MODE_MASK;
    ea->mode |= bytes[0] & SHC_EA_VOLATILE;
    switch (SHC_EA_MODE(ea)) {
    case SHC_EA_NONE:
        break;
    case SHC_EA_REG:
    case SHC_EA_INDIRECT:
    case SHC_EA_PREDEC:
    case SHC_EA_POSTINC:
    case SHC_EA_FPUL:
    case SHC_EA_FPSCR:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->base = bytes[0];
        break;
    case SHC_EA_CONTROL:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->base = (signed char)(bytes[0] + SHC_REG_SR);
        break;
    case SHC_EA_SYSTEM:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->base = (signed char)(bytes[0] + SHC_REG_MACH);
        break;
    case SHC_EA_IMMEDIATE:
        size = psd_operand_size_bytes(rec);
        if (read_sua_bytes(bytes, size) == 0) {
            count = -1;
            break;
        }
        set_ea_disp_sign_extended(bytes, ea, size);
        // These instructions zero-extend the low eight bits.
        if (rec->op == SHC_OP_AND || rec->op == SHC_OP_OR ||
            rec->op == SHC_OP_TST || rec->op == SHC_OP_XOR ||
            rec->op == SHC_OP_TRAPA) {
            ea->disp &= 0xff;
        }
        count = read_sua_bytes(&labels, sizeof(labels));
        if (count == 0) {
            count = -1;
            break;
        }
        read_sua_label_refs(labels, ea);
        break;
    case SHC_EA_DISP:
        if (read_sua_bytes(bytes, 1) == 0) {
            count = -1;
            break;
        }
        ea->base = bytes[0];
        count = read_sua_bytes(bytes + 3, 2);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->disp = signed_word(bytes + 3);
        break;
    case SHC_EA_INDEXED:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->index = bytes[0] & 0x0f;
        ea->base = (bytes[0] >> 4) & 0x0f;
        break;
    case SHC_EA_PC_REL:
        count = read_sua_bytes(bytes + 3, 2);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->disp = signed_word(bytes + 3);
        ea->base = SHC_REG_PC;
        break;
    case SHC_EA_GBR_REL:
        if (read_sua_bytes(&displacement, sizeof(displacement)) == 0) {
            count = -1;
            break;
        }
        ea->disp = displacement;
        ea->base = SHC_REG_GBR;
        count = read_sua_bytes(&labels, sizeof(labels));
        if (count == 0) {
            count = -1;
            break;
        }
        read_sua_label_refs(labels, ea);
        break;
    case SHC_EA_GBR_INDEXED:
        count = read_sua_bytes(bytes, 1);
        if (count == 0) {
            count = -1;
            break;
        }
        ea->index = bytes[0];
        ea->base = SHC_REG_GBR;
        break;
    default:
        report_compiler_message(0, 0, MSG_BAD_OPERAND_MODE, 0, 0);
        break;
    }
    return count;
}

int SHC_CDECL read_sua_label_operand(shcpep_psd *rec)
{
    int count;
    char word[2];

    count = read_sua_bytes(word, sizeof(word));
    if (count == 0) {
        return -1;
    }
    SUA_ALLOCATE(rec->u1.ea1);
    rec->u1.ea1->mode = SHC_EA_IMMEDIATE;
    SUA_ALLOCATE(rec->u1.ea1->labels);
    SHCPEP_COPY_B2_FROM(rec->u1.ea1->labels->lab0, word);
    return count;
}

int SHC_CDECL psd_operand_size_bytes(shcpep_psd *rec)
{
    int size;

    // VC4.1 in R10 to R03 widens flg into ECX before the mask. Without the cast
    // it masks CL first, four bytes longer.
    switch ((char)rec->flg & SHC_SIZE_MASK) {
    case SHC_SIZE_BYTE:
        size = 1;
        break;
    case SHC_SIZE_WORD:
        size = 2;
        break;
    case SHC_SIZE_LONG:
        size = 4;
        break;
    default:
        report_compiler_message(0, 0, MSG_BAD_OPERAND_SIZE, 0, 0);
#if !defined(_MSC_VER)
        // The diagnostic ends the run. VC6 leaves a load of the
        // unassigned local on this path. Assigning zero gives XOR EAX.
        size = 0;
#endif
        break;
    }
    return size;
}

void SHC_CDECL set_ea_disp_sign_extended(const void *bytes, shcpep_ea *ea,
                                         int size)
{
    const signed char *p = bytes;
    int value;

    switch (size) {
    // The originals copy the extended value a byte at a time, as for a
    // four-byte displacement. Plain stores to ea->disp make the function 66
    // bytes shorter under VC4.1 and 29 under VC6.
    case 1:
        value = p[0];
        SHCPEP_COPY_B4_FROM(ea->disp, &value);
        break;
    case 2:
        value = signed_word(p);
        SHCPEP_COPY_B4_FROM(ea->disp, &value);
        break;
    case 4:
        SHCPEP_COPY_B4_FROM(ea->disp, p);
        break;
    default:
        report_compiler_message(0, 0, MSG_BAD_DISP_SIZE, 0, 0);
        break;
    }
}

void SHC_CDECL read_sua_label_refs(int count, shcpep_ea *ea)
{
    int i;
    char word[2];
    shcpep_label_ref *tail;

    for (i = 0; i != count; i++) {
        if (read_sua_bytes(word, sizeof(word)) <= 0) {
            report_compiler_message(0, 0, MSG_TRUNCATED_LABELS, 0, 0);
        }
        tail = ea->labels;
        if (tail == 0) {
            SUA_ALLOCATE(ea->labels);
            SHCPEP_COPY_B2_FROM(ea->labels->lab0, word);
        } else {
            while (tail->next != 0) {
                tail = tail->next;
            }
            if (tail->lab1 != 0) {
                SUA_ALLOCATE(tail->next);
                SHCPEP_COPY_B2_FROM(tail->next->lab0, word);
            } else {
                SHCPEP_COPY_B2_FROM(tail->lab1, word);
            }
        }
    }
}
