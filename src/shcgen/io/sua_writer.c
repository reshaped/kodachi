// Writes SUA's records but for a pseudo-instruction's fields and an operand,
// which write_sua_pseudo.c and write_sua_operand.c write.
#include "shcgen_sua.h"

// The record kinds in g_sua_op_table, which pick each opcode's writer. SUA
// holds only the opcode, and SHCPEP picks its reader from a table of its
// own. ENTER and CALL, both SUA_PSEUDO here, have separate readers in
// SHCPEP.
#define SUA_INVALID 0
#define SUA_MACHINE 1
#define SUA_CASEJMP 2
#define SUA_CTBL 3
#define SUA_CENT 4
#define SUA_LABEL 5
#define SUA_LINE 6
#define SUA_OPCODE_ONLY 7
#define SUA_PSEUDO 8
#define SUA_ASM 9
#define SUA_SECTION 10

void SHC_CDECL write_sua_record(shcgen_file *out, const shcgen_psd *rec)
{
    // VC6 builds R04 to R13's original only without a local for the opcode: 352
    // bytes, not 360, with one. VC4.1 builds R10 to R03's only with it: 348
    // bytes, not 340, without.
#if SHC_VC6
    g_sua_err_filno = 1;
    g_sua_err_linno = 0;
    g_sua_err_extra = 0;
    if (((signed char)rec->op & 0xff) >= SHCGEN_SUA_OPCODE_LIMIT) {
#else
    unsigned int opcode;

    g_sua_err_linno = 0;
    g_sua_err_extra = 0;
    g_sua_err_filno = 1;
    opcode = rec->op;
    if (opcode >= SHCGEN_SUA_OPCODE_LIMIT) {
#endif
        report_compiler_message(1, 0, SUA_BAD_OPCODE, 0, 0);
        return;
    }
#if SHC_VC6
    if (g_sua_op_table[rec->op].kind == SUA_INVALID) {
#else
    if (g_sua_op_table[opcode].kind == SUA_INVALID) {
#endif
        report_compiler_message(1, 0, SUA_BAD_OPCODE, 0, 0);
        return;
    }
    write_sua_bytes(out, &rec->op, 1);
    switch (g_sua_op_table[rec->op].kind) {
    case SUA_CASEJMP:
        write_sua_casejmp_record(out, rec);
        break;
    case SUA_CTBL:
        write_sua_ctbl_record(out, rec);
        break;
    case SUA_CENT:
        write_sua_cent_record(out, rec);
        break;
    case SUA_LABEL:
        write_sua_label_record(out, rec);
        break;
    case SUA_LINE:
        write_sua_line_record(out, rec);
        break;
    case SUA_OPCODE_ONLY:
        break;
    case SUA_PSEUDO:
        write_sua_pseudo_record(out, rec);
        break;
    case SUA_ASM:
        write_sua_asm_record(out, rec);
        break;
    case SUA_MACHINE:
        write_sua_machine_op_record(out, rec);
        break;
    case SUA_SECTION:
        write_sua_section_record(out, rec);
        break;
    default:
        SUA_ERROR(SUA_BAD_RECORD_KIND);
        break;
    }
}

void SHC_CDECL write_sua_casejmp_record(shcgen_file *out, const shcgen_psd *rec)
{
    write_sua_bytes(out, &rec->serial, 4);
    write_sua_bytes(out, &rec->filno, 2);
    write_sua_bytes(out, &rec->linno, 2);
    write_sua_bytes(out, &rec->first.value, 4);
    write_sua_bytes(out, &rec->second.value, 4);
}

void SHC_CDECL write_sua_ctbl_record(shcgen_file *out, const shcgen_psd *rec)
{
    write_sua_bytes(out, &rec->filno, 2);
    write_sua_bytes(out, &rec->linno, 2);
}

void SHC_CDECL write_sua_label_record(shcgen_file *out, const shcgen_psd *rec)
{
    write_sua_bytes(out, &rec->first.label, 2);
    write_sua_bytes(out, &rec->sptravel, 4);
}

void SHC_CDECL write_sua_line_record(shcgen_file *out, const shcgen_psd *rec)
{
    g_sua_err_filno = rec->filno;
    g_sua_err_linno = rec->linno;
    write_sua_bytes(out, &rec->filno, 2);
    write_sua_bytes(out, &rec->linno, 2);
    write_sua_bytes(out, &rec->first.state, 1);
}

void SHC_CDECL write_sua_machine_op_record(shcgen_file *out,
                                           const shcgen_psd *rec)
{
    unsigned char operand_count;

    g_sua_err_filno = rec->filno;
    g_sua_err_linno = rec->linno;
    write_sua_bytes(out, &rec->filno, 2);
    write_sua_bytes(out, &rec->linno, 2);
    write_sua_bytes(out, &rec->serial, 4);
    // SHCPEP masks off the bits of these two that it doesn't use.
    write_sua_bytes(out, &rec->flg, 1);
    write_sua_bytes(out, &rec->misc, 1);

    // SUA counts the operands and doesn't say which slot a lone one is from.
    // SHCPEP reads it into its first, even where it was second.operand.
    operand_count = 0;
    if (rec->first.operand != 0) {
        operand_count = 1;
    }
    if (rec->second.operand != 0) {
        operand_count++;
    }
    if (operand_count != g_sua_op_table[rec->op].op_count) {
        SUA_ERROR(SUA_BAD_OPERAND_COUNT);
    }
    write_sua_bytes(out, &operand_count, 1);
    // The originals widen flg in a local of each block. With rec->flg passed
    // directly in both, VC4.1's function has 267 bytes, not 264. VC6 builds
    // either.
    if (rec->first.operand != 0) {
        unsigned int flags = rec->flg;
        write_sua_operand(out, rec->first.operand,
                          (int)(flags & SHC_SIZE_MASK));
    }
    if (rec->second.operand != 0) {
        unsigned int flags = rec->flg;
        write_sua_operand(out, rec->second.operand,
                          (int)(flags & SHC_SIZE_MASK));
    }
}

short SHC_CDECL count_label_ref_markers(const shcgen_label_ref *refs)
{
    short count;

    count = 0;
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

void SHC_CDECL write_sua_label_list(shcgen_file *out,
                                    const shcgen_label_ref *refs)
{
    int term_count;
    const shcgen_label_ref *pair;

    term_count = 0;
    pair = refs;
    while (pair != 0) {
        if (pair->lab0 == 0) {
            break;
        }
        term_count++;
        if (pair->lab1 == 0) {
            break;
        }
        term_count++;
        pair = pair->next;
    }
    write_sua_bytes(out, &term_count, 4);
    // The loop's test of term_count repeats in the first if, as in the
    // originals. Without it, VC4.1's function has 147 bytes, not 153.
    while (refs != 0 && term_count != 0) {
        if (refs->lab0 == 0 || term_count == 0) {
            break;
        }
        write_sua_bytes(out, &refs->lab0, 2);
        term_count--;
        if (refs->lab1 == 0 || term_count == 0) {
            break;
        }
        write_sua_bytes(out, &refs->lab1, 2);
        term_count--;
        refs = refs->next;
    }
}

void SHC_CDECL write_sua_asm_record(shcgen_file *out, const shcgen_psd *rec)
{
    g_sua_err_filno = rec->filno;
    g_sua_err_linno = rec->linno;
    write_sua_bytes(out, &rec->filno, 2);
    write_sua_bytes(out, &rec->linno, 2);
    write_sua_bytes(out, &rec->first.body_offset, 4);
    write_sua_bytes(out, &rec->second.asm_size, 4);
}

void SHC_CDECL write_sua_cent_record(shcgen_file *out, const shcgen_psd *rec)
{
    write_sua_bytes(out, &rec->first.label, 2);
}

void SHC_CDECL write_sua_section_record(shcgen_file *out, const shcgen_psd *rec)
{
    write_sua_bytes(out, &rec->filno, 2);
}

void SHC_CDECL write_sua_bytes(shcgen_file *out, const void *buf, int size)
{
    if (write_file_bytes(out, buf, size) == -1) {
        SUA_ERROR(SHCGEN_MSG_WRITE_FAILED);
    }
}
