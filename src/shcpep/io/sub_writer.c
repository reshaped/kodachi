// .sub record dispatch and the fields common to several instructions.
#include "sub_write.h"

#define MSG_BAD_OPERAND_COUNT 4880
#define MSG_BAD_SUB_KIND 4889

#if SHC_RELEASE >= 5104
// VC6 lays out these three words together in .bss in this order.
unsigned short g_sub_err_linno = 0;
short g_sub_err_extra = 0;
short g_sub_err_filno = 0;
#endif

// VC6 in R04 to R13 masks the opcode twice. An unsigned int local gives it one
// zero-extended load instead.
#if SHC_VC6
#define SUB_OPCODE(rec) ((int)(signed char)(rec)->op & 0xff)
#else
#define SUB_OPCODE(rec) op
#endif

void SHC_CDECL write_sub_record(shc_file *out, const shcpep_psd *rec)
{
#if !SHC_VC6
    unsigned int op;
#endif

    g_sub_err_filno = 1;
    g_sub_err_linno = 0;
    g_sub_err_extra = 0;
#if !SHC_VC6
    op = rec->op;
#endif
    if (SUB_OPCODE(rec) >= SHCPEP_SUB_OPCODE_LIMIT) {
        report_compiler_message(1, 0, MSG_NO_SUB_FORMAT, 0, 0);
        return;
    }
    if (g_sub_op_table[SUB_OPCODE(rec)].kind == SHCPEP_SUB_NONE) {
        report_compiler_message(1, 0, MSG_NO_SUB_FORMAT, 0, 0);
        return;
    }
    write_sub_bytes(out, &rec->op, 1);
    switch (g_sub_op_table[rec->op].kind) {
    case SHCPEP_SUB_CASEJMP:
        write_sub_casejmp_record(out, rec);
        break;
    case SHCPEP_SUB_CTBL:
        write_sub_ctbl_record(out, rec);
        break;
    case SHCPEP_SUB_CENT:
        write_sub_cent_record(out, rec);
        break;
    case SHCPEP_SUB_LABEL:
        write_sub_label_record(out, rec);
        break;
    case SHCPEP_SUB_LINE:
        write_sub_line_record(out, rec);
        break;
    case SHCPEP_SUB_OPCODE_ONLY:
        break;
    case SHCPEP_SUB_PSEUDO:
        write_sub_instruction_record(out, rec);
        break;
    case SHCPEP_SUB_ASM:
        write_sub_inline_asm_record(out, rec);
        break;
    case SHCPEP_SUB_MACHINE:
        write_sub_machine_op_record(out, rec);
        break;
    case SHCPEP_SUB_SECTION:
        write_sub_section_record(out, rec);
        break;
    default:
        SUB_ERROR(MSG_BAD_SUB_KIND);
        break;
    }
}

void SHC_CDECL write_sub_casejmp_record(shc_file *out, const shcpep_psd *rec)
{
    write_sub_bytes(out, &rec->expno, 4);
    write_sub_bytes(out, &rec->filno, 2);
    write_sub_bytes(out, &rec->linno, 2);
    write_sub_bytes(out, &rec->u1.casmin, 4);
    write_sub_bytes(out, &rec->u2.val, 4);
}

void SHC_CDECL write_sub_ctbl_record(shc_file *out, const shcpep_psd *rec)
{
    write_sub_bytes(out, &rec->filno, 2);
    write_sub_bytes(out, &rec->linno, 2);
}

void SHC_CDECL write_sub_label_record(shc_file *out, const shcpep_psd *rec)
{
    write_sub_bytes(out, &rec->u1.labno, 2);
    write_sub_bytes(out, &rec->sp_travel, 4);
}

void SHC_CDECL write_sub_line_record(shc_file *out, const shcpep_psd *rec)
{
    WRITE_POSITION(out, rec);
    write_sub_bytes(out, &rec->u1.lin.state, 1);
}

void SHC_CDECL write_sub_machine_op_record(shc_file *out, const shcpep_psd *rec)
{
    unsigned char count;

    WRITE_POSITION(out, rec);
    write_sub_bytes(out, &rec->expno, 4);
    write_sub_bytes(out, &rec->flg, 1);
    write_sub_bytes(out, &rec->misc, 1);

    count = 0;
    if (rec->u1.ea1 != 0) {
        count = 1;
    }
    if (rec->u2.ea2 != 0) {
        count++;
    }
    if (count != g_sub_op_table[rec->op].op_count) {
        SUB_ERROR(MSG_BAD_OPERAND_COUNT);
    }
    write_sub_bytes(out, &count, 1);
    // VC4.1 in R10 to R03 widens the flags before masking them. Masking
    // rec->flg directly masks the byte first, three bytes longer over the two
    // calls.
    if (rec->u1.ea1 != 0) {
        unsigned int flags = rec->flg;
        write_sub_operand(out, rec->u1.ea1, flags & SHC_SIZE_MASK);
    }
    if (rec->u2.ea2 != 0) {
        unsigned int flags = rec->flg;
        write_sub_operand(out, rec->u2.ea2, flags & SHC_SIZE_MASK);
    }
}

short SHC_CDECL count_label_ref_markers(const shcpep_label_ref *refs)
{
    short count = 0;

    while (refs != 0) {
        if (refs->lab0 == SHC_LABEL_GBR_BASE) {
            count++;
        }
        if (refs->lab1 == SHC_LABEL_GBR_BASE) {
            count++;
        }
        refs = refs->next;
    }
    return count;
}

void SHC_CDECL write_sub_label_list(shc_file *out, const shcpep_label_ref *refs)
{
    int words = 0;
    const shcpep_label_ref *ref;

    for (ref = refs; ref != 0; ref = ref->next) {
        if (ref->lab0 == 0) {
            break;
        }
        words++;
        if (ref->lab1 == 0) {
            break;
        }
        words++;
    }
    write_sub_bytes(out, &words, 4);
    while (refs != 0 && words != 0) {
        // The loop has just tested words. Without the originals' second
        // test VC4.1's function is six bytes shorter, in R10 to R03. VC6
        // builds either.
        if (refs->lab0 == 0 || words == 0) {
            break;
        }
        write_sub_bytes(out, &refs->lab0, 2);
        words--;
        if (refs->lab1 == 0 || words == 0) {
            break;
        }
        write_sub_bytes(out, &refs->lab1, 2);
        words--;
        refs = refs->next;
    }
}

void SHC_CDECL write_sub_inline_asm_record(shc_file *out, const shcpep_psd *rec)
{
    WRITE_POSITION(out, rec);
    write_sub_bytes(out, &rec->u1.body_offset, 4);
    write_sub_bytes(out, &rec->u2.asm_size, 4);
}

void SHC_CDECL write_sub_bytes(shc_file *out, const void *buf, int size)
{
    if (write_file_bytes(out, buf, size) == -1) {
        SUB_ERROR(SHC_MSG_WRITE_FAILED);
    }
}

#if SHC_VC6
// The Windows recipes of R04 to R13 build both writers in this unit.
#define SHCPEP_SUB_WRITER
#include "write_sub_instruction_record.c"
#include "write_sub_operand.c"
#endif
