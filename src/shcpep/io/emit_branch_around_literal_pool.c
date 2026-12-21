// The record that caused the pool goes at the branch's destination.
#include "shcpep_branches.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_output.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

void SHC_CDECL emit_branch_around_literal_pool(shcpep_psd *rec,
                                               short pool_bytes, int sp_before)
{
    shcpep_psd transfer;
    shcpep_psd *out;
    shcpep_ea target;
    shcpep_label_ref ref;
    shcpep_symbol *symbol;
    short label;

    ref = g_label_ref_template;
    target = g_ea_template;
    transfer = g_zero_psd;
    label = (short)make_new_label_number();
    if (label == 0) {
        report_fatal_message(0, 0, SHCPEP_MSG_NO_LABEL_NUMBER);
    }

#if SHC_VC4
    // VC4.1 keeps the opcode in a one-byte temporary. A direct store
    // shortens the stack frame by four bytes.
    {
        volatile unsigned char op = SHC_OP_BRA;

        transfer.op = op;
    }
#else
    transfer.op = SHC_OP_BRA;
#endif
    // The originals fill the record and its operand through pointers.
    // Writing transfer, target and ref directly makes VC4.1's function 30
    // bytes shorter. Under VC6, 178 of its 458 bytes differ.
    out = &transfer;
    out->flg = SHC_SIZE_LONG;
    out->misc = 0;
    out->tmp = SHCPEP_NO_TMP;
    out->sp_travel = 0;
    out->expno = rec->expno;
    out->filno = rec->filno;
    out->linno = rec->linno;
    out->u2.ea2 = 0;
    out->u1.ea1 = &target;
    out->u1.ea1->labels = &ref;
    out->u1.ea1->mode = SHC_EA_IMMEDIATE;
    // VC4.1 and VC6 store two immediate bytes. Through signed
    // lvalues they both load -1 into a register first.
    *(unsigned char *)&out->u1.ea1->base = 0xff;
    *(unsigned char *)&out->u1.ea1->index = 0xff;
    out->u1.ea1->misc = 0;
    out->u1.ea1->disp = 0;
    out->u1.ea1->labels->lab0 = label;
    out->u1.ea1->labels->lab1 = 0;
    out->u1.ea1->labels->next = 0;

    write_ofb_record(g_ofb_fp, &transfer, g_location_counter, pool_bytes);
    write_sub_record(g_sub_fp, &transfer);
    g_location_counter += compute_record_code_size(&transfer);
    g_location_counter += pool_bytes;

    out->u1.ea1->labels = 0;
    out->u1.ea1 = 0;
    out->op = SHC_OP_LABEL;
    out->flg = 0;
    out->tmp = SHCPEP_NO_TMP;
    out->expno = 0;
    out->sp_travel = sp_before;
    out->filno = 0;
    out->linno = 0;
    out->u1.lbl.labno = label;
    out->u1.lbl.pad_02 = 0;
    out->u2.val = 0;
    symbol = create_symbol_record(SHC_AS_LABEL, 0, label);
    symbol->section_id = g_cur_section->kind;
    write_ofb_record(g_ofb_fp, &transfer, g_location_counter, pool_bytes);
    write_sub_record(g_sub_fp, &transfer);
    define_label_at_location_counter(&transfer);
    g_location_counter += compute_record_code_size(&transfer);
}
