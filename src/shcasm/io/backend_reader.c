// The payloads of the backend stream's records: .sua from SHCGEN, or .sub from
// SHCPEP with optimization.
#include "shcasm_crt.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"

// Load a field from its 2 or 4 bytes at src, which the stream holds low byte
// first at any address.
#define LOAD16(field, src)                                                     \
    (((char *)&(field))[0] = (src)[0], ((char *)&(field))[1] = (src)[1])
#define LOAD32(field, src)                                                     \
    (LOAD16(field, src), ((char *)&(field))[2] = (src)[2],                     \
     ((char *)&(field))[3] = (src)[3])
#define LOAD_POSITION(rec, src)                                                \
    (LOAD16((rec)->file_no, src), LOAD16((rec)->line_no, (src) + 2))

// Read count bytes into buf and set got to how many came. At the end of the
// stream, set got to -1 and leave the switch.
#define READ_OR_BREAK(got, buf, count)                                         \
    {                                                                          \
        (got) = read_backend_stream_bytes((buf), (count));                     \
        if ((got) == 0) {                                                      \
            (got) = -1;                                                        \
            break;                                                             \
        }                                                                      \
    }

#define NEW_OPERAND(op)                                                        \
    {                                                                          \
        (op) = (shcasm_ea_operand *)pool_alloc((int)sizeof(*(op)));            \
        if ((op) == 0) {                                                       \
            report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,    \
                                          0);                                  \
        }                                                                      \
    }
#define NEW_LABEL_NODE(ref)                                                    \
    {                                                                          \
        (ref) = (shcasm_label_ref *)pool_alloc((int)sizeof(*(ref)));           \
        if ((ref) == 0) {                                                      \
            report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,    \
                                          0);                                  \
        }                                                                      \
    }

// The bits of the stream's flag bytes that a record keeps. In flags they are
// SHCASM_HAS_DELAY_SLOT, SHCASM_IN_DELAY_SLOT, bit 0x20 and the access width.
// flags2 keeps its own by the kind of record.
#define STREAM_FLAGS 0xe3
#define INSTRUCTION_FLAGS2 0xa0
#define CALL_FLAGS2 0x80
#define MOV_LOC_FLAGS2 0xc0
#define MOVI_FLAGS2 0x20

int SHC_CDECL read_backend_record_payload(shc_file *stream,
                                          shcasm_inst_record *rec, int tag)
{
    short type;
    int got;
    char payload[16];

    g_backend_stream = stream;
    got = 0;
    // The originals narrow tag to a char before they mask it. Without the cast,
    // R10 and R32 to R03 are 8 bytes longer. R26 and R28 are 1 byte shorter.
    type = (short)((char)tag & 0xff);
    switch (g_backend_record_kind_table[type]) {
    case SHCASM_PAYLOAD_NONE:
        break;
    case SHCASM_PAYLOAD_CASEJMP:
        READ_OR_BREAK(got, payload, 16);
        LOAD32(rec->stmt_id, payload);
        LOAD_POSITION(rec, payload + 4);
        LOAD32(rec->u1.switch_min, payload + 8);
        LOAD32(rec->u2.switch_count, payload + 12);
        break;
    case SHCASM_PAYLOAD_CTBL:
        READ_OR_BREAK(got, payload, 4);
        LOAD_POSITION(rec, payload);
        break;
    case SHCASM_PAYLOAD_CENT:
        READ_OR_BREAK(got, payload, 2);
        LOAD16(rec->u1.label_id, payload);
        break;
    case SHCASM_PAYLOAD_LABEL:
        READ_OR_BREAK(got, payload, 6);
        LOAD16(rec->u1.label_id, payload);
        LOAD32(rec->stack_adj, payload + 2);
        break;
    case SHCASM_PAYLOAD_LINE:
        READ_OR_BREAK(got, payload, 5);
        LOAD_POSITION(rec, payload);
        rec->u1.stmt_kind = payload[4];
        break;
    case SHCASM_PAYLOAD_BLOCK:
        break;
    case SHCASM_PAYLOAD_INSTRUCTION:
        READ_OR_BREAK(got, payload, 11);
        LOAD_POSITION(rec, payload);
        LOAD32(rec->stmt_id, payload + 4);
        rec->flags = (char)(payload[8] & STREAM_FLAGS);
        rec->flags2 = (char)(payload[9] & INSTRUCTION_FLAGS2);
        switch (payload[10]) {
        case 0:
            rec->u1.op1 = 0;
            rec->u2.op2 = 0;
            break;
        case 1:
            got = read_operand_descriptor(rec, 1);
            if (got == -1) {
                break;
            }
            rec->u2.op2 = 0;
            break;
        case 2:
            got = read_operand_descriptor(rec, 1);
            if (got == -1) {
                break;
            }
            got = read_operand_descriptor(rec, 2);
            // R26 and R28 make this test, though both ways break. Without it
            // they are 15 bytes shorter.
            if (got == -1) {
                break;
            }
            break;
        default:
            report_message_at_source_line(0, 0, SHCASM_MSG_NO_SUCH_OPERAND, 0,
                                          0);
            break;
        }
        break;
    case SHCASM_PAYLOAD_PSEUDO_OP:
        got = read_pseudo_op_record_payload(rec);
        break;
    case SHCASM_PAYLOAD_ENTER_EXIT:
        READ_OR_BREAK(got, payload, 4);
        LOAD_POSITION(rec, payload);
        break;
    case SHCASM_PAYLOAD_ASM:
        READ_OR_BREAK(got, payload, 12);
        LOAD_POSITION(rec, payload);
        LOAD32(rec->u1.inline_offset, payload + 4);
        LOAD32(rec->u2.inline_size, payload + 8);
        break;
    case SHCASM_PAYLOAD_SECTION:
        READ_OR_BREAK(got, payload, 2);
        LOAD16(rec->file_no, payload);
        break;
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_RECORD, 0, 0);
        break;
    }
    return got;
}

int SHC_CDECL read_backend_stream_bytes(void *buf, int count)
{
    int got;

    got = read_file_bytes(g_backend_stream, buf, count);
    if (got == -1) {
        report_message_at_source_line(0, 0, SHC_MSG_READ_FAILED, 0, 0);
    }
    return got;
}

// Read MOV_LOC's frame offset, after a byte that nothing uses, and point op at
// that slot of the frame.
#define READ_FRAME_SLOT(op)                                                    \
    {                                                                          \
        (op)->reg = SHC_REG_FRAME;                                             \
        READ_OR_BREAK(read_count, &buffer[3], 1);                              \
        READ_OR_BREAK(read_count, &buffer[4], 4);                              \
        sign_extend_operand_imm(&buffer[4], op, 4);                            \
        if ((op)->offset == 0) {                                               \
            (op)->mode_flags = SHC_EA_INDIRECT;                                \
        } else {                                                               \
            (op)->mode_flags = SHC_EA_DISP;                                    \
        }                                                                      \
    }

// Read the terms of an immediate's sum of labels, after their count.
#define READ_LABEL_REFS(op)                                                    \
    {                                                                          \
        READ_OR_BREAK(read_count, &ref_count, 4);                              \
        read_operand_label_refs(ref_count, op);                                \
    }

int SHC_CDECL read_pseudo_op_record_payload(shcasm_inst_record *rec)
{
    int ref_count;
    char value_register;
    // Nothing uses unused or unused_value. They take their places in R26's and
    // R28's stack frames.
    int unused;
    char buffer[16];
    int read_count;
    int unused_value;

    (void)sizeof(unused);
    (void)sizeof(unused_value);
    // R26 and R28 store the 0 first. Without the store they are 7 bytes
    // shorter.
    read_count = 0;
    read_count = read_backend_stream_bytes(buffer, 8);
    if (read_count == 0) {
        // R26 and R28 return the -1 through read_count. Returning -1 directly
        // is 5 bytes shorter there.
        read_count = -1;
        return read_count;
    }
    LOAD_POSITION(rec, buffer);
    LOAD32(rec->stmt_id, buffer + 4);
    switch (SHCASM_OPCODE(rec)) {
    case SHC_OP_RETURN:
        read_count = read_label_operand(rec);
        if (read_count == -1) {
            break;
        }
        rec->flags = 0;
        rec->scratch_reg = SHC_REG_R1;
        break;
    case SHC_OP_CALL:
        READ_OR_BREAK(read_count, buffer, 1);
        rec->flags2 = (char)(buffer[0] & CALL_FLAGS2);
        // fall through
    case SHC_OP_JUMP:
    case SHC_OP_JUMPT:
    case SHC_OP_JUMPF:
        read_count = read_label_operand(rec);
        if (read_count == -1) {
            break;
        }
        READ_OR_BREAK(read_count, buffer, 1);
        rec->flags = 0;
        rec->scratch_reg = buffer[0];
        break;
    case SHC_OP_MOV_LOC:
        READ_OR_BREAK(read_count, buffer, 4);
        rec->flags = (char)(buffer[0] & STREAM_FLAGS);
        rec->flags2 = (char)(buffer[1] & MOV_LOC_FLAGS2);
        NEW_OPERAND(rec->u1.op1);
        NEW_OPERAND(rec->u2.op2);
        value_register = buffer[2];
        rec->scratch_reg = buffer[3];
        if ((rec->flags2 & SHCASM_MOV_LOC_STORE) == SHCASM_MOV_LOC_STORE) {
            rec->u1.op1->mode_flags = SHC_EA_REG;
            rec->u1.op1->reg = value_register;
            READ_FRAME_SLOT(rec->u2.op2);
        } else {
            rec->u2.op2->mode_flags = SHC_EA_REG;
            rec->u2.op2->reg = value_register;
            READ_FRAME_SLOT(rec->u1.op1);
        }
        // The first of two more words goes unused.
        READ_OR_BREAK(read_count, buffer, 4);
        READ_OR_BREAK(read_count, buffer, 4);
        LOAD32(rec->stack_adj, buffer);
        break;
    case SHC_OP_MOVA_LC:
        READ_OR_BREAK(read_count, buffer, 15);
        rec->flags = (char)(buffer[0] & STREAM_FLAGS);
        NEW_OPERAND(rec->u1.op1);
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = buffer[1];
        rec->u2.op2->mode_flags = SHC_EA_REG;
        rec->u1.op1->reg = SHC_REG_FRAME;
        LOAD32(rec->u1.op1->offset, buffer + 3);
        if (rec->u1.op1->offset == 0) {
            rec->u1.op1->mode_flags = SHC_EA_INDIRECT;
        } else {
            rec->u1.op1->mode_flags = SHC_EA_DISP;
        }
        LOAD32(rec->stack_adj, buffer + 11);
        break;
    case SHC_OP_MOVA_PC:
        READ_OR_BREAK(read_count, buffer, 2);
        rec->flags = 0;
        NEW_OPERAND(rec->u1.op1);
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = buffer[0];
        rec->u2.op2->mode_flags = SHC_EA_REG;
        rec->u1.op1->mode_flags = SHC_EA_IMMEDIATE;
        READ_OR_BREAK(read_count, buffer, 4);
        LOAD32(rec->u1.op1->offset, buffer);
        READ_LABEL_REFS(rec->u1.op1);
        break;
    case SHC_OP_MOVI:
        READ_OR_BREAK(read_count, buffer, 3);
        rec->flags = (char)(buffer[0] & STREAM_FLAGS);
        rec->flags2 = (char)(buffer[1] & MOVI_FLAGS2);
        NEW_OPERAND(rec->u1.op1);
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = buffer[2];
        rec->u2.op2->mode_flags = SHC_EA_REG;
        READ_OR_BREAK(read_count, &buffer[3], 1);
        rec->u1.op1->mode_flags = SHC_EA_IMMEDIATE;
        READ_OR_BREAK(read_count, &buffer[4], 4);
        LOAD32(rec->u1.op1->offset, buffer + 4);
        READ_LABEL_REFS(rec->u1.op1);
        break;
    case SHC_OP_MOVA_FC:
        READ_OR_BREAK(read_count, buffer, 2);
        rec->flags = (char)(buffer[0] & STREAM_FLAGS);
        NEW_OPERAND(rec->u1.op1);
        NEW_OPERAND(rec->u2.op2);
        // One byte holds both registers, with the target in its high half.
        rec->scratch_reg = (char)(buffer[1] & 0x0f);
        value_register = (char)((buffer[1] & 0xf0) >> 4);
        rec->u2.op2->mode_flags = SHC_EA_REG;
        rec->u2.op2->reg = value_register;
        READ_OR_BREAK(read_count, &buffer[2], 1);
        rec->u1.op1->mode_flags = SHC_EA_IMMEDIATE;
        READ_OR_BREAK(read_count, &buffer[3], 4);
        LOAD32(rec->u1.op1->offset, buffer + 3);
        READ_LABEL_REFS(rec->u1.op1);
        break;
    case SHC_OP_FMOV_IMM:
        READ_OR_BREAK(read_count, buffer, 4);
        rec->flags = (char)(buffer[0] & STREAM_FLAGS);
        rec->flags2 = buffer[1];
        NEW_OPERAND(rec->u1.op1);
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = buffer[2];
        rec->scratch_reg = buffer[3];
        rec->u2.op2->mode_flags = SHC_EA_REG;
        READ_OR_BREAK(read_count, &buffer[3], 1);
        rec->u1.op1->mode_flags = SHC_EA_IMMEDIATE;
        READ_OR_BREAK(read_count, &buffer[4], 4);
        LOAD32(rec->u1.op1->offset, buffer + 4);
        READ_LABEL_REFS(rec->u1.op1);
        break;
#if SHC_RELEASE == 5010
    // R10's jump table reaches opcode 0x2e, though neither opcode has a
    // layout.
    case SHCASM_OP_R10_DUMMY:
    case SHC_OP_FPRSET:
#else
    case SHC_OP_FPRSET:
        READ_OR_BREAK(read_count, buffer, 3);
        rec->flags = (char)(buffer[0] & STREAM_FLAGS);
        NEW_OPERAND(rec->u1.op1);
        rec->u1.op1->reg = buffer[1];
        rec->u1.op1->mode_flags = SHC_EA_REG;
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = buffer[2];
        rec->u2.op2->mode_flags = SHC_EA_REG;
        break;
    case SHC_OP_EXTLD:
        READ_OR_BREAK(read_count, buffer, 1);
        rec->flags = 0;
        NEW_OPERAND(rec->u1.op1);
        rec->u1.op1->reg = buffer[0];
        rec->u1.op1->mode_flags = SHC_EA_POSTINC;
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = SHC_REG_XMTRX;
        rec->u2.op2->mode_flags = SHC_EA_REG;
        break;
    case SHC_OP_EXTST:
        READ_OR_BREAK(read_count, buffer, 1);
        rec->flags = 0;
        NEW_OPERAND(rec->u1.op1);
        rec->u1.op1->reg = SHC_REG_XMTRX;
        rec->u1.op1->mode_flags = SHC_EA_REG;
        NEW_OPERAND(rec->u2.op2);
        rec->u2.op2->reg = buffer[0];
        rec->u2.op2->mode_flags = SHC_EA_INDIRECT;
        break;
#endif
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_PSEUDO_OP, 0, 0);
        break;
    }
    return read_count;
}

// The signed word at src, which can lie at an odd address. x86 reads it through
// a cast.
#if defined(_MSC_VER)
#define SIGNED_WORD(src) (*(short *)(src))
#else
#define SIGNED_WORD(src) signed_word(src)
static short signed_word(const char *src)
{
    short value;

    memcpy(&value, src, sizeof(value));
    return value;
}
#endif

int SHC_CDECL read_operand_descriptor(shcasm_inst_record *rec, int op_index)
{
    shcasm_ea_operand *this_operand;
    int got;
    short i;
    char payload[5];
    int long_offset;
    int operand_length;
    int symbol_total;

    // R26 and R28 store the 0 first. Without the store they are 7 bytes
    // shorter.
    got = 0;
    for (i = 0; i < 5; i++) {
        payload[i] = 0;
    }
    NEW_OPERAND(this_operand);
    switch (op_index) {
    case 1:
        rec->u1.op1 = this_operand;
        break;
    case 2:
        rec->u2.op2 = this_operand;
        break;
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_NO_SUCH_OPERAND, 0, 0);
        break;
    }
    got = read_backend_stream_bytes(payload, 1);
    if (got == 0) {
        return -1;
    }
    this_operand->mode_flags |= (payload[0] & SHC_EA_MODE_MASK);
    this_operand->mode_flags |= (payload[0] & SHC_EA_VOLATILE);
    switch (SHCASM_EA_MODE(this_operand)) {
    case SHC_EA_REG:
    case SHC_EA_INDIRECT:
    case SHC_EA_PREDEC:
    case SHC_EA_POSTINC:
    case SHC_EA_FPUL:
    case SHC_EA_FPSCR:
        READ_OR_BREAK(got, payload, 1);
        this_operand->reg = payload[0];
        break;
    case SHC_EA_CONTROL:
        READ_OR_BREAK(got, payload, 1);
        this_operand->reg = (char)(payload[0] + SHC_REG_SR);
        break;
    case SHC_EA_SYSTEM:
        READ_OR_BREAK(got, payload, 1);
        this_operand->reg = (char)(payload[0] + SHC_REG_MACH);
        break;
    case SHC_EA_IMMEDIATE:
        operand_length = operand_size_from_flags(rec);
        READ_OR_BREAK(got, payload, operand_length);
        sign_extend_operand_imm(payload, this_operand, operand_length);
        // These five zero-extend their 8 bits.
        if (SHCASM_OPCODE(rec) == SHC_OP_AND ||
            SHCASM_OPCODE(rec) == SHC_OP_OR ||
            SHCASM_OPCODE(rec) == SHC_OP_TST ||
            SHCASM_OPCODE(rec) == SHC_OP_XOR ||
            SHCASM_OPCODE(rec) == SHC_OP_TRAPA) {
            this_operand->offset &= 0xff;
        }
        READ_OR_BREAK(got, &symbol_total, 4);
        read_operand_label_refs(symbol_total, this_operand);
        break;
    case SHC_EA_DISP:
        READ_OR_BREAK(got, payload, 1);
        this_operand->reg = payload[0];
        READ_OR_BREAK(got, &payload[3], 2);
        this_operand->offset = SIGNED_WORD(&payload[3]);
        break;
    case SHC_EA_INDEXED:
        READ_OR_BREAK(got, payload, 1);
        this_operand->index_reg = (char)(payload[0] & 0x0f);
        this_operand->reg = (char)((payload[0] & 0xf0) >> 4);
        break;
    case SHC_EA_PC_REL:
        READ_OR_BREAK(got, &payload[3], 2);
        this_operand->offset = SIGNED_WORD(&payload[3]);
        this_operand->reg = SHC_REG_PC;
        break;
    case SHC_EA_GBR_REL:
        READ_OR_BREAK(got, &long_offset, 4);
        this_operand->offset = long_offset;
        this_operand->reg = SHC_REG_GBR;
        READ_OR_BREAK(got, &symbol_total, 4);
        read_operand_label_refs(symbol_total, this_operand);
        break;
    case SHC_EA_GBR_INDEXED:
        READ_OR_BREAK(got, payload, 1);
        this_operand->index_reg = payload[0];
        this_operand->reg = SHC_REG_GBR;
        break;
    case SHC_EA_NONE:
        break;
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_UNKNOWN_OPERAND_MODE, 0,
                                      0);
        break;
    }
    return got;
}

int SHC_CDECL read_label_operand(shcasm_inst_record *rec)
{
    int got;
    shcasm_label_bytes id;

    // As in read_operand_descriptor, R26 and R28 store the 0 first.
    got = 0;
    got = read_backend_stream_bytes(&id, (int)sizeof(id));
    if (got == 0) {
        // As in read_pseudo_op_record_payload, R26 and R28 return the -1
        // through got.
        got = -1;
        return got;
    }
    NEW_OPERAND(rec->u1.op1);
    rec->u1.op1->mode_flags = SHC_EA_IMMEDIATE;
    NEW_LABEL_NODE(rec->u1.op1->labels);
    LOAD16(rec->u1.op1->labels->sym1, (char *)&id);
    return got;
}

int SHC_CDECL operand_size_from_flags(const shcasm_inst_record *rec)
{
    int bytes;

    switch (rec->flags & SHC_SIZE_MASK) {
    case SHC_SIZE_BYTE:
        bytes = 1;
        break;
    case SHC_SIZE_WORD:
        bytes = 2;
        break;
    case SHC_SIZE_LONG:
        bytes = 4;
        break;
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_BAD_OPERAND_SIZE, 0, 0);
#if !defined(_MSC_VER)
        bytes = 0; // The message exits, but a compiler can't see that.
#endif
        break;
    }
    return bytes;
}

void SHC_CDECL sign_extend_operand_imm(char *buf, shcasm_ea_operand *op,
                                       int size)
{
    union {
        int i;
        char b[4];
    } extended;
    char byte_index;
    // Cleared and never read. It takes its place in R26's and R28's stack
    // frames.
    char zeroed[4];

    for (byte_index = 0; byte_index < 4; byte_index++) {
        zeroed[(int)byte_index] = 0;
    }
#if !defined(_MSC_VER)
    (void)zeroed;
#endif
    switch (size) {
    case 1:
        extended.i = buf[0];
        LOAD32(op->offset, extended.b);
        break;
    case 2:
        extended.i = SIGNED_WORD(buf);
        LOAD32(op->offset, extended.b);
        break;
    case 4:
        LOAD32(op->offset, buf);
        break;
    default:
        report_message_at_source_line(0, 0, SHCASM_MSG_IMMEDIATE_SIZE, 0, 0);
        break;
    }
}

void SHC_CDECL read_operand_label_refs(int count, shcasm_ea_operand *op)
{
    shcasm_label_ref *tail;
    shcasm_label_bytes label_id;

    while (count != 0) {
        if (read_backend_stream_bytes(&label_id, (int)sizeof(label_id)) <= 0) {
            report_message_at_source_line(0, 0, SHCASM_MSG_LABEL_REF_MISSING, 0,
                                          0);
        }
        if (op->labels == 0) {
            NEW_LABEL_NODE(op->labels);
            LOAD16(op->labels->sym1, (char *)&label_id);
        } else {
            for (tail = op->labels; tail->next != 0; tail = tail->next) {
            }
            if (tail->sym2 != 0) {
                NEW_LABEL_NODE(tail->next);
                LOAD16(tail->next->sym1, (char *)&label_id);
            } else {
                LOAD16(tail->sym2, (char *)&label_id);
            }
        }
        count--;
    }
}
