// The loader selects the function at FLABEL and the section at PROGRAM.
#include "shcpep_io.h"
#include "shcpep_records.h"

#include "shcpep_reorder.h"
#include "shcpep_state.h"

#define MSG_NO_SECTION 4845

#if SHC_RELEASE == 5010
#define REMAP_REGISTERS 128
#else
#define REMAP_REGISTERS (SHC_REG_FRAME + 1)
#endif

void SHC_CDECL apply_function_register_remap(shcpep_psd *rec)
{
    const shcpep_remap_item *item;
    int reg;

    if (g_func_aux_table[g_remap_func_idx].remap_list == 0) {
        return;
    }
    // Two functions can start at the same expression number.
    if (rec->expno != g_reg_remap_expno || rec->op == SHC_OP_FLABEL) {
        g_reg_remap_expno = rec->expno;
        for (reg = 0; reg < REMAP_REGISTERS; reg++) {
            g_reg_remap_table[reg] = (signed char)reg;
        }
        for (item = g_func_aux_table[g_remap_func_idx].remap_list; item != 0;
             item = item->next) {
            if (item->start_exp <= (unsigned int)rec->expno &&
                item->end_exp >= (unsigned int)rec->expno) {
                g_reg_remap_table[item->var_reg] =
                    (signed char)item->scratch_reg;
            }
        }
    }

    // These records have no operand pointers in u1 and u2.
    if (rec->op == SHC_OP_CASEJMP || rec->op == SHC_OP_LINE ||
        rec->op == SHC_OP_CTBL || rec->op == SHC_OP_CENT ||
        rec->op == SHC_OP_BBGN || rec->op == SHC_OP_BEND ||
        rec->op == SHC_OP_ASM ||
        (rec->op >= SHC_OP_LABEL && rec->op <= SHC_OP_FLABEL)) {
        return;
    }
    shift_record_registers(rec);
    if (rec->op == SHC_OP_MOV && rec->u1.ea1 != 0 && rec->u2.ea2 != 0 &&
        SHC_EA_MODE(rec->u1.ea1) == SHC_EA_REG &&
        SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
        rec->u1.ea1->base == rec->u2.ea2->base && !is_record_volatile(rec)) {
        delete_psd_record(rec);
    }
}

shc_cmn_section *SHC_CDECL find_section_record(shc_cmn_info *info,
                                               short section_id)
{
    shc_cmn_section *section;

    section = info->section_list;
    while (section != 0 && section->kind != section_id) {
        section = section->next;
    }
    if (section == 0) {
        report_compiler_message(0, 0, MSG_NO_SECTION, 0, 0);
    }
    return section;
}
