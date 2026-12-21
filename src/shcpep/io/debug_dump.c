// The PSD trace includes the inline fields normally hidden by operands.
#include "shcpep_crt.h"
#include "shcpep_debug.h"

#define EA_ABSOLUTE 13

void SHC_CDECL dump_node_list_debug(shcpep_node *block)
{
    int block_no = 1;
    int node_no;
#if SHC_VC4 && SHC_RELEASE < 5028
    // VC4.1 picks slot's register by where it is declared. Declared first,
    // as R10 and R26 need, slot takes ESI with the record in EBX. Declared
    // last, as R28 and later need, slot takes EBX with the record in EDI.
    int slot;
#endif
    shcpep_node *node;
    shcpep_psd *rec;
#if !SHC_VC4 || SHC_RELEASE >= 5028
    int slot;
#endif

    while (block != 0) {
        stock_printf(g_fmt_base_next_block, block_no);
        node_no = 1;
        for (node = block; node != 0; node = node->next) {
            stock_printf(g_fmt_base_next_node, node_no);
            rec = node->recs;
            for (slot = 1; slot <= SHCPEP_NODE_CAPACITY; rec++, slot++) {
                stock_printf(g_fmt_psd_dump_hdr, slot);
                stock_printf(g_fmt_psdop, g_psd_op_names[rec->op]);
                stock_printf(g_fmt_psdflg, (signed char)rec->flg);
                stock_printf(g_fmt_psdmisc, (signed char)rec->misc);
                stock_printf(g_fmt_psdtmp, (signed char)rec->tmp);
                stock_printf(g_fmt_psdsptravel, rec->sp_travel);
                stock_printf(g_fmt_psdexpno, rec->expno);
                switch ((signed char)rec->op) {
                case SHC_OP_DUMMY:
                    break;
                case SHC_OP_CASEJMP:
                    dump_casejmp_record(rec);
                    break;
                case SHC_OP_CTBL:
                case SHC_OP_CENT:
                    dump_case_table_record(rec);
                    break;
                case SHC_OP_LINE:
                    dump_line_record(rec);
                    break;
                case SHC_OP_LABEL:
                case SHC_OP_CLABEL:
                case SHC_OP_DLABEL:
                case SHC_OP_FLABEL:
                    dump_label_record(rec);
                    break;
                default:
                    stock_printf(g_fmt_psdfilno, rec->filno);
                    stock_printf(g_fmt_psdlinno, rec->linno);
                    dump_psd_operands(rec);
                    break;
                }
            }
            node_no++;
        }
        block = block->next_block;
        block_no++;
    }
}

int SHC_CDECL dump_psd_operands(shcpep_psd *rec)
{
    int operand = 1;

    if (rec->u1.ea1 != 0) {
        dump_ea_operand(rec->u1.ea1, operand++);
    }
    if (rec->u2.ea2 != 0) {
        dump_ea_operand(rec->u2.ea2, operand);
    }
    return 0;
}

int SHC_CDECL dump_ea_operand(shcpep_ea *ea, int index)
{
    stock_printf(g_fmt_ea_table, index);
    switch (SHC_EA_MODE(ea)) {
    case SHC_EA_NONE:
        stock_printf(g_fmt_ea_non);
        return 0;
    case SHC_EA_REG:
        stock_printf(g_fmt_ea_regd);
        break;
    case SHC_EA_INDIRECT:
        stock_printf(g_fmt_ea_idreg);
        break;
    case SHC_EA_PREDEC:
        stock_printf(g_fmt_ea_prdec);
        break;
    case SHC_EA_POSTINC:
        stock_printf(g_fmt_ea_poinc);
        break;
    case SHC_EA_CONTROL:
        stock_printf(g_fmt_ea_cregd);
        break;
    case SHC_EA_SYSTEM:
        stock_printf(g_fmt_ea_sregd);
        break;
    case SHC_EA_IMMEDIATE:
        stock_printf(g_fmt_ea_imm);
        break;
    case SHC_EA_DISP:
        stock_printf(g_fmt_ea_disp);
        break;
    case SHC_EA_INDEXED:
        stock_printf(g_fmt_ea_index);
        break;
    case SHC_EA_PC_REL:
        stock_printf(g_fmt_ea_idpc);
        break;
    case SHC_EA_GBR_REL:
        stock_printf(g_fmt_ea_dspgbr);
        break;
    case SHC_EA_GBR_INDEXED:
        stock_printf(g_fmt_ea_idxgbr);
        break;
    case EA_ABSOLUTE:
        stock_printf(g_fmt_ea_abs);
        break;
    }
    stock_printf(g_fmt_eabase, ea->base);
    stock_printf(g_fmt_eaindex, ea->index);
    stock_printf(g_fmt_eamisc, (signed char)ea->misc);
    stock_printf(g_fmt_eadisp, ea->disp);
    if (ea->labels != 0) {
        dump_ea_label_list(ea);
    }
// The original falls off the end here without a result. A return 0
// makes VC4.1's function four bytes longer and changes four of VC6's
// bytes. The native build returns 0.
#if !defined(_MSC_VER)
    return 0;
#endif
}

void SHC_CDECL dump_ea_label_list(shcpep_ea *ea)
{
    shcpep_label_ref *ref;
    int number = 1;

    for (ref = ea->labels; ref != 0; ref = ref->next) {
        stock_printf(g_fmt_labtbl_no, number);
        stock_printf(g_fmt_labno1, ref->lab0);
        stock_printf(g_fmt_labno2, ref->lab1);
        number++;
    }
}

void SHC_CDECL dump_casejmp_record(shcpep_psd *rec)
{
    stock_printf(g_fmt_cas_first, rec->filno);
    stock_printf(g_fmt_cas_deflab, (short)rec->linno);
    stock_printf(g_fmt_cas_min, rec->u1.casmin);
    stock_printf(g_fmt_cas_range, rec->u2.val);
}

void SHC_CDECL dump_case_table_record(shcpep_psd *rec)
{
    stock_printf(g_fmt_ctb_caseno, rec->filno);
    stock_printf(g_fmt_ctb_swexit, (short)rec->linno);
    stock_printf(g_fmt_ctb_labno, rec->u1.lbl.labno);
    stock_printf(g_fmt_psddmy1, rec->u1.lbl.pad_02);
    stock_printf(g_fmt_psddmy2, rec->u2.val);
}

void SHC_CDECL dump_line_record(shcpep_psd *rec)
{
    stock_printf(g_fmt_lin_filno, rec->filno);
    stock_printf(g_fmt_lin_linno, rec->linno);
    stock_printf(g_fmt_lin_state, rec->u1.lin.state);
    stock_printf(g_fmt_lin_dmy1, rec->u1.lin.pad_01);
    stock_printf(g_fmt_psddmy2, rec->u1.lin.pad_02);
    stock_printf(g_fmt_lin_dmy3, rec->u2.val);
}

void SHC_CDECL dump_label_record(shcpep_psd *rec)
{
    stock_printf(g_fmt_lab_labno, rec->u1.lbl.labno);
    stock_printf(g_fmt_lab_filno, rec->filno);
    stock_printf(g_fmt_lin_linno, rec->linno);
    stock_printf(g_fmt_psddmy1, rec->u1.lbl.pad_02);
    stock_printf(g_fmt_psddmy2, rec->u2.val);
}
