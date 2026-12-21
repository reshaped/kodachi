// Fill a PSD record in place, one function for each shape of record.
#include "shcgen_memory.h"
#include "shcgen_psd.h"

void SHC_CDECL fill_psd_record(shcgen_psd *rec, unsigned char op,
                               signed char flg, signed char misc,
                               unsigned int expno, short filno,
                               unsigned short linno, shcgen_ea *ea1,
                               shcgen_ea *ea2, int sptravel, signed char tmp)
{
    rec->op = op;
    rec->flg = (unsigned char)flg;
    rec->misc = (unsigned char)misc;
    if (op == SHC_OP_MOV_LOC || op == SHC_OP_MOVA_LC) {
        rec->sptravel = sptravel;
    } else {
        rec->sptravel = 0;
    }
    if (op == SHC_OP_MOV_LOC || op == SHC_OP_MOVA_LC || op == SHC_OP_CALL ||
        op == SHC_OP_JUMP || op == SHC_OP_JUMPT || op == SHC_OP_JUMPF ||
        op == SHC_OP_MOVA_FC || op == SHC_OP_FMOV_IMM) {
        rec->tmp = tmp;
    } else {
        rec->tmp = -1;
    }
    // The original stores sptravel for every op, after a store that keeps it
    // for two.
    rec->sptravel = sptravel;
    rec->serial = expno;
    rec->filno = filno;
    rec->linno = linno;
    rec->first.operand = ea1;
    rec->second.operand = ea2;
}

void SHC_CDECL fill_casejmp_record(shcgen_psd *rec, unsigned char op,
                                   unsigned char flg, unsigned char misc,
                                   unsigned int serial, short switch_key,
                                   unsigned short default_label, int minimum,
                                   int span)
{
    rec->op = op;
    rec->flg = flg;
    rec->misc = misc;
    rec->serial = serial;
    rec->filno = switch_key;
    rec->linno = default_label;
    rec->first.value = minimum;
    rec->second.value = span;
}

void SHC_CDECL fill_case_table_record(shcgen_psd *rec, unsigned char op,
                                      short count, short labno)
{
    zero_words(rec, (int)(sizeof(*rec) / 4));
    rec->op = op;
    rec->filno = count;
    if (op == SHC_OP_CTBL) {
        rec->linno = (unsigned short)labno;
    } else {
        rec->first.label = labno;
    }
}

void SHC_CDECL fill_line_record(shcgen_psd *rec, unsigned char op, short filno,
                                unsigned short linno, unsigned char line_kind)
{
    zero_words(rec, (int)(sizeof(*rec) / 4));
    rec->op = op;
    rec->filno = filno;
    rec->linno = linno;
    rec->first.state = line_kind;
}

void SHC_CDECL fill_label_record(shcgen_psd *rec, unsigned char op, short labno,
                                 short sptravel)
{
    zero_words(rec, (int)(sizeof(*rec) / 4));
    rec->op = op;
    rec->sptravel = (int)sptravel;
    rec->first.label = labno;
}

void SHC_CDECL fill_asm_record(shcgen_psd *rec, unsigned char op, short filno,
                               unsigned short linno, int body_offset,
                               int asm_size)
{
    zero_words(rec, (int)(sizeof(*rec) / 4));
    rec->op = op;
    rec->filno = filno;
    rec->linno = linno;
    rec->first.body_offset = body_offset;
    rec->second.asm_size = asm_size;
}

void SHC_CDECL fill_section_record(shcgen_psd *rec, unsigned char op,
                                   short section)
{
    zero_words(rec, (int)(sizeof(*rec) / 4));
    rec->op = op;
    rec->filno = section;
}
