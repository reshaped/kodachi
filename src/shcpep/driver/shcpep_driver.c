// SHCPEP loads symbols for the whole program but optimizes and writes
// the code one function at a time.
#include "shcpep_driver.h"
#include "shcpep_state.h"

#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_delay.h"
#include "shcpep_flow.h"
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_output.h"
#include "shcpep_records.h"
#include "shcpep_reorder.h"
#include "shcpep_request.h"
#include "shcpep_tail.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#define SHCPEP_MSG_BAD_REQUEST 4700

void SHC_CDECL shcpep_main(int argc, char **argv)
{
    shc_cmn_section *section;

    (void)argc;
#if SHC_RELEASE < 5101
    emit_progress_banner(SHC_CMN_PEP);
#endif
    configure_signal_handlers(0);
    // Neither check for message 4700 can fire. The loader exits on
    // failure and the writer's only return value is zero.
    g_driver_info = load_request_record_file(SHC_CMN_PEP, argv[1]);
    if (g_driver_info == 0) {
        report_fatal_message(0, 0, SHCPEP_MSG_BAD_REQUEST);
    }
    g_driver_info_dup = g_driver_info;
    g_stage_flags = g_driver_info->extra_pep;
    // VC4.1 and VC6 in all releases emit two calls to stock_fopen.
    // Moving the open check after the branches merges the calls.
    if ((g_stage_flags & SHCPEP_FIXED_INPUT_NAMES) != 0) {
        load_symbol_aux_record_stream(g_str_sym_f, g_driver_info);
        g_sua_fp = stock_fopen(g_str_psd_f, g_mode_rb);
        if (g_sua_fp == 0) {
            report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED);
        }
    } else {
        load_symbol_aux_record_stream(g_driver_info->asa_path, g_driver_info);
        g_sua_fp = stock_fopen(g_driver_info->sua_path, g_mode_rb);
        if (g_sua_fp == 0) {
            report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED);
        }
    }
    g_sub_fp = stock_fopen(g_driver_info->sub_path, g_str_mode_wb);
    if (g_sub_fp == 0) {
        report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED);
    }
    g_ofb_fp = stock_fopen(g_driver_info->ofb_path, g_str_mode_wb);
    if (g_ofb_fp == 0) {
        report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED);
    }
    g_asb_fp = stock_fopen(g_driver_info->asb_path, g_str_mode_wb);
    if (g_asb_fp == 0) {
        report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED);
    }
    g_lit_fp = stock_fopen(g_driver_info->lit_path, g_str_mode_wb);
    if (g_lit_fp == 0) {
        report_fatal_message(0, 0, SHC_MSG_OPEN_FAILED);
    }

    for (section = g_driver_info->section_list; section != 0;
         section = section->next) {
        section->sizes[0] = 0;
    }
    run_prep_pass_and_emit_backend_files();

    if (stock_fclose(g_asb_fp) != 0) {
        report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose(g_ofb_fp) != 0) {
        report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose(g_sub_fp) != 0) {
        report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED);
    }
    if (stock_fclose(g_sua_fp) != 0) {
        report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED);
    }
    write_final_literal_pool_flag(g_lit_fp);
    if (stock_fclose(g_lit_fp) != 0) {
        report_fatal_message(0, 0, SHC_MSG_CLOSE_FAILED);
    }

    g_driver_info->label_count = g_max_label_no;
    g_driver_info->total_code_bytes = g_total_code_bytes;
    if (store_request_record_file(SHC_CMN_PEP, argv[1]) == -1) {
        report_fatal_message(0, 0, SHCPEP_MSG_BAD_REQUEST);
    }
    stock_exit(SHC_STAGE_EXIT_CODE(0));
}

void SHC_CDECL optimize_current_node_list(void)
{
    shcpep_node *block;

#if defined(SHC_SATURN) || defined(SHC_SF3)
    shcpep_function_reset();
#endif
    g_func_end_flag = 0;
    g_current_node_list = 0;
    g_switch_clean_cursor = 0;
    g_switch_marker_count = 0;
    g_in_switch_clean = 0;
    g_node_state_9c08 = 0;
    g_seen_switch_end = 0;
    g_flushed_flag = 0;
    g_pending_sua_rec = 0;
    g_pending_r0_arg_copy = 1;

    while (g_func_end_flag == 0 && g_sua_eof == 0) {
        block = load_next_code_node_list();
        if (g_current_node_list == 0 || g_current_node_list == block) {
            g_current_node_list = block;
            g_last_block = block;
        } else {
            g_last_block->next_block = block;
            g_last_block = g_last_block->next_block;
        }
        if ((g_stage_flags & SHCPEP_SKIP_BLOCK_PASSES) == 0) {
            run_node_optimization_passes(block);
        }
    }

    if ((g_stage_flags & SHCPEP_SKIP_BLOCK_PASSES) == 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
        shcpep_load_scan(g_current_node_list);
#endif
        rewrite_branch_targets_for_node_list();
        clean_records_and_merge_common_code();
        expand_tail_calls_into_epilogue_jumps();
#if SHC_RELEASE >= 5031
        remove_branch_to_following_label(g_cur_sua_rec);
#endif
        delete_dead_labels_from_node_list();
        merge_fallthrough_blocks_and_drop_unused_labels();
        for (block = g_current_node_list; block != 0;
             block = block->next_block) {
            run_node_optimization_passes(block);
        }
    }
    if ((g_stage_flags & SHCPEP_SKIP_FLOW_GRAPH) == 0) {
        optimize_flow_graph();
    }
    fill_branch_delay_slots(g_current_node_list);
    emit_backend_record_streams();
}

void SHC_CDECL free_node_list(shcpep_node *head)
{
    shcpep_node *node;
    shcpep_psd *record;
    shcpep_node *next;
    int slot;
    unsigned char op;

    // VC6 in R04 to R13 walks a copy of head. Walking head itself changes
    // 202 of the function's 206 bytes.
    node = head;
    while (node != 0) {
        next = node->next;
        record = node->recs;
        for (slot = 0; slot < SHCPEP_NODE_CAPACITY; slot++, record++) {
            op = record->op;
            if (op == SHC_OP_DUMMY) {
                continue;
            }
            // Directives can store integers in both operand slots. The
            // originals compare the opcode as a signed byte, with JL and
            // JLE where an unsigned compare gives JB and JBE. Opcodes from
            // 0x80 up fall outside the labels either way.
            if (op != SHC_OP_CASEJMP && op != SHC_OP_CTBL &&
                op != SHC_OP_CENT && op != SHC_OP_LINE && op != SHC_OP_BBGN &&
                op != SHC_OP_BEND && op != SHC_OP_ASM && op != SHC_OP_PROGRAM &&
                ((signed char)op < SHC_OP_LABEL ||
                 (signed char)op > SHC_OP_FLABEL)) {
                if (record->u1.ea1 != 0) {
                    free_ea(record->u1.ea1);
                    record->u1.ea1 = 0;
                }
                if (record->u2.ea2 != 0) {
                    free_ea(record->u2.ea2);
                    record->u2.ea2 = 0;
                }
            }
            if (SHCPEP_ENDS_NODE(record->op)) {
                break;
            }
        }
        pool_free(node, sizeof(*node));
        node = next;
    }
}

#define LABEL_KIND(sym) ((sym)->kind & SHC_AS_TAG_MASK)

void SHC_CDECL merge_fallthrough_blocks_and_drop_unused_labels(void)
{
    shcpep_node *block;
    shcpep_node *prev;
    shcpep_node *last;
    shcpep_psd *first;

    prev = 0;
    block = g_current_node_list;
    while (block != 0) {
        if (block->labno != 0 && g_func_end_flag == 1) {
            first = block->recs;
            g_current_symbol =
                g_label_hash_table[block->labno % SHCPEP_LABEL_BUCKETS];
            while (g_current_symbol->labno != block->labno) {
                g_current_symbol = g_current_symbol->hash_next;
                if (g_current_symbol == 0) {
                    break;
                }
            }
            // The walk ends at a match or at null, so the label test can't
            // fail. Without the originals' test the function is ten bytes
            // shorter under VC4.1 and nine under VC6.
            if (g_current_symbol != 0 &&
                g_current_symbol->labno == block->labno) {
                if (LABEL_KIND(g_current_symbol) == SHC_AS_LABEL ||
                    (LABEL_KIND(g_current_symbol) == SHC_AS_CASE_LABEL &&
                     (g_current_symbol->flags & SHCPEP_SYM_REF_COUNTED)) ||
                    (LABEL_KIND(g_current_symbol) == SHC_AS_DEFAULT_LABEL &&
                     (g_current_symbol->flags & SHCPEP_SYM_REF_COUNTED)) ||
                    LABEL_KIND(g_current_symbol) == SHC_AS_NAMED_LABEL) {
                    if (g_current_symbol->ref_count == 0 &&
                        g_current_symbol->def_record == first) {
                        block->labno = 0;
                    }
                }
            }
        }
        if (prev != 0 && (prev->flags & SHCPEP_BLOCK_END_WITHOUT_TARGET) == 0 &&
            prev->target_labno == 0 && prev->next_block->labno == 0) {
            last = find_last_node_of_block(prev);
            last->next = block;
            prev->flags |= block->flags;
            prev->psd_count =
                (unsigned char)(prev->psd_count + block->psd_count);
            prev->byte_size = (short)(prev->byte_size + block->byte_size);
            prev->target_labno = block->target_labno;
            prev->next_block = block->next_block;
            block->flags = 0;
            block->psd_count = 0;
            block->byte_size = 0;
            block->labno = 0;
            block->target_labno = 0;
            block->next_block = 0;
        } else {
            prev = block;
        }
        block = prev->next_block;
    }
}

void SHC_CDECL run_node_optimization_passes(shcpep_node *node)
{
    shcpep_node *block;
    shcpep_psd *record;
    shcpep_psd *previous;
    int slot;

    block = node;
    form_predecrement_postincrement_addressing(node);
    merge_repeated_and_or_immediates(node);
    load_compare_operand_into_r0(node);
    fold_register_move_into_unary_op(node);
    rewrite_repeated_movi_per_register(node);
    fold_address_add_into_following_load(node);
    retarget_result_to_copy_destination(node);
    reuse_loaded_constants_and_copies(node);
    delete_redundant_loads(node);
    delete_redundant_memory_loads(node);
    delete_store_load_pairs(node);
    delete_dead_stores(node);
    fold_add_immediates(node);
    derive_constant_loads_from_previous(node);

    while (node != 0) {
        record = node->recs;
        for (slot = 0; slot < SHCPEP_NODE_CAPACITY; slot++, record++) {
            if (record->op == SHC_OP_LINE) {
                // VC4.1 in R10 to R03 stores 1 before the branch. Assigning the
                // comparison instead gives SBB and NEG.
                if (record->u1.lin.state == SHCPEP_LINE_VOLATILE) {
                    g_in_volatile_region = 1;
                } else {
                    g_in_volatile_region = 0;
                }
            }
            if ((record->op == SHC_OP_CMP_EQ || record->op == SHC_OP_TST) &&
                g_in_volatile_region == 0) {
                previous = find_previous_psd_record(block, record);
                if (previous != 0 && previous->op == SHC_OP_AND) {
                    // Neither this scan nor the fold checks for a later
                    // read of the masked R0. The fold leaves R0 unmasked.
                    fuse_and_imm_with_zero_test(record, previous);
                }
            }
            // DT sets T when the result is zero, as CMP/EQ #0 and TST
            // do. CMP/PL sets it on a positive result and is not folded.
            if (g_driver_info->cpu != SHCPEP_CPU_SH1 &&
                (record->op == SHC_OP_JUMPT || record->op == SHC_OP_JUMPF)) {
                previous = find_previous_psd_record(block, record);
                if (previous != 0 && (previous->op == SHC_OP_CMP_EQ ||
                                      previous->op == SHC_OP_TST)) {
                    fold_decrement_test_into_dt(block, previous);
                }
            }
        }
        node = node->next;
    }
}
