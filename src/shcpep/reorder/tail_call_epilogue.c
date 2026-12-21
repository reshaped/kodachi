// Replacing the last call can make its caller a leaf.
#include "shcpep_alloc.h"

#include "shcpep_driver.h"
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_output.h"
#include "shcpep_records.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"
#include "shcpep_tail.h"

void SHC_CDECL drop_pr_save_restore_if_no_calls(void)
{
#if SHC_VC4 && SHC_RELEASE == 5103
    // VC4.1 in R03 needs rec first to put the block in EDI during
    // the deletion pass. R10 to R01 use ESI there.
    shcpep_psd *rec;
    shcpep_node *block;
#else
    shcpep_node *block;
    shcpep_psd *rec;
#endif
    // VC4.1 in R10 to R03 keeps this flag in ESI and tests it after the search.
    // Returning when the search ends drops the flag, nine bytes shorter.
    int has_entry = 0;

    if ((g_func_aux_table[g_cur_func_idx].flags & SHCPEP_OMIT_PR_SAVE) != 0) {
        return;
    }
    // An earlier flush may have taken the prologue with it.
    for (block = g_current_node_list; block != 0; block = block->next_block) {
        for (rec = block->recs; rec != 0;
             rec = find_next_psd_record(block, rec)) {
            if (rec->op == SHC_OP_FLABEL) {
                has_entry = 1;
                goto entry;
            }
        }
    }
entry:
    if (!has_entry) {
        return;
    }
    for (block = g_current_node_list; block != 0; block = block->next_block) {
        for (rec = block->recs; rec != 0;
             rec = find_next_psd_record(block, rec)) {
            if (SHCPEP_MOVE_CALL(rec->op)) {
                return;
            }
        }
    }
    // VC4.1 and VC6 shorten the unsigned OR to a byte at flags + 1.
    // Every release uses a word at flags.
    *(short *)&g_func_aux_table[g_cur_func_idx].flags |=
        (short)SHCPEP_OMIT_PR_SAVE;
    for (block = g_current_node_list; block != 0; block = block->next_block) {
        for (rec = block->recs; rec != 0;
             rec = find_next_psd_record(block, rec)) {
            if ((rec->op == SHC_OP_LDS && rec->u1.ea1->base == SHC_REG_SP &&
                 SHC_EA_MODE(rec->u1.ea1) == SHC_EA_POSTINC &&
                 rec->u2.ea2->base == SHC_REG_PR &&
                 SHC_EA_MODE(rec->u2.ea2) == SHC_EA_SYSTEM) ||
                (rec->op == SHC_OP_STS && rec->u1.ea1->base == SHC_REG_PR &&
                 SHC_EA_MODE(rec->u1.ea1) == SHC_EA_SYSTEM &&
                 rec->u2.ea2->base == SHC_REG_SP &&
                 SHC_EA_MODE(rec->u2.ea2) == SHC_EA_PREDEC)) {
                delete_psd_record(rec);
            }
        }
    }
}

void SHC_CDECL run_prep_pass_and_emit_backend_files(void)
{
    int count;
    unsigned char attr;
    char byte;

    count = -1;
    g_sua_eof = 0;
    g_copy_rest_verbatim = 0;
    g_hold_sua_rec = 0;
    g_cur_sua_rec = alloc_zeroed(sizeof(*g_cur_sua_rec));
    g_reg_remap_expno = 0;
    advance_sua_record_stream();
    while (g_sua_eof != 1) {
        while (g_in_program_section == 1 && g_sua_eof != 1) {
            optimize_current_node_list();
        }
        advance_sua_record_stream();
        if (g_copy_rest_verbatim == 1) {
            write_sub_record(g_sub_fp, g_cur_sua_rec);
            while (count != 0) {
                count = read_file_bytes(g_sua_fp, &byte, 1);
                if (count == -1) {
                    report_fatal_message(0, 0, SHC_MSG_READ_FAILED);
                }
                if (count != 0 && write_file_bytes(g_sub_fp, &byte, 1) == -1) {
                    report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
                }
            }
            g_sua_eof = 1;
        }
    }
    write_asb_end_code();
    while (g_symbol_records <= g_last_symbol_record) {
        attr = g_symbol_records->attributes;
        switch (g_symbol_records->kind & SHC_AS_TAG_MASK) {
        case SHC_AS_CONST_LABEL:
        case SHC_AS_DATA_LABEL:
        case SHC_AS_BSS_LABEL:
        case SHC_AS_EXTERN_OBJECT:
        case SHC_AS_EXTERN_FUNCTION:
            g_current_symbol = g_symbol_records;
#if SHC_RELEASE >= 5103
            write_asb_extended_symbol_record();
#else
            write_asb_symbol_record();
#endif
            write_asb_symbol_name();
            if (write_file_bytes(g_asb_fp, &attr, 1) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
#if SHC_RELEASE >= 5101
            // R01 keeps this byte intact. From R03 on, the reader splits
            // its two low bits from the other six.
#if SHC_RELEASE >= 5103
            attr = (unsigned char)(g_symbol_records->attr_05 |
                                   g_symbol_records->attr_08);
#else
            attr = g_symbol_records->attr_05;
#endif
            if (write_file_bytes(g_asb_fp, &attr, 1) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
#endif
            attr = g_symbol_records->attr_03;
            if (write_file_bytes(g_asb_fp, &attr, 1) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
            break;
        case SHC_AS_FUNCTION:
            g_current_symbol = g_symbol_records;
            write_asb_function_aux_record();
            write_asb_symbol_name();
            if (write_file_bytes(
                    g_asb_fp,
                    &g_func_aux_table[g_current_symbol->func_aux_idx]
                         .end_serial,
                    sizeof(int)) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(g_asb_fp, &attr, 1) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(
                    g_asb_fp,
                    g_func_aux_table[g_current_symbol->func_aux_idx]
                        .used_routines,
                    SHC_AS_ROUTINE_BYTES) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
            if (write_file_bytes(
                    g_asb_fp,
                    &g_func_aux_table[g_current_symbol->func_aux_idx]
                         .r0_var_reg,
                    1) == -1) {
                report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
            }
#if SHC_RELEASE >= 5103
            write_asb_aux_list();
#endif
            break;
        }
        g_symbol_records++;
    }
    write_asb_trailer_record();
    write_asb_label_count_record();
    pool_free(g_cur_sua_rec, sizeof(*g_cur_sua_rec));
}
