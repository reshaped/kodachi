// One record of lookahead separates the blocks of a function.
#include <limits.h>

#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_input.h"
#include "shcpep_io.h"
#include "shcpep_literals.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"
#include "shcpep_state.h"
#if defined(SHC_SATURN) || defined(SHC_SF3)
#include "shcpep_v4_rules.h"
#endif

#define MSG_BAD_SUA_TYPE 4750
#define MSG_NO_LABEL_SYMBOL 4711
#define MSG_FRAME_OVERFLOW 3204

// A label, a section or the record limit can cut a block before a
// branch. This flag on the head requests the extension passes.
#define BLOCK_NEEDS_CLEANUP 2
#define ENDS_INPUT_BLOCK(op) (SHCPEP_ENDS_NODE(op) || (op) == SHC_OP_ASM)

shcpep_node *SHC_CDECL load_next_code_node_list(void)
{
    shcpep_node *head;
    shcpep_node *tail;
    shcpep_node *node;
#if SHC_VC4 && SHC_RELEASE == 5010
    short labno;
#endif
    shcpep_symbol *sym;
    unsigned char op;

    g_node_block_end = 0;
    g_node_psd_count = 0;
    g_cur_block_head = head = tail = 0;
    while (g_node_block_end == 0 && g_sua_eof == 0) {
        node = load_next_code_node();
        if (head == 0) {
            head = node;
        }
        if (tail != 0) {
            tail->next = node;
        }
        tail = node;
    }
    // A full node can leave the last instruction in the lookahead.
    // A target or the end flag means the instruction already fit.
    // At the record limit it belongs to the next block instead.
    if (head->target_labno == 0 &&
        (head->flags & SHCPEP_BLOCK_END_WITHOUT_TARGET) == 0 &&
        g_node_psd_count < SHCPEP_BLOCK_RECORD_LIMIT) {
        op = g_cur_sua_rec->op;
        if (ENDS_INPUT_BLOCK(op) && g_node_block_end == 1) {
            tail->next = load_next_code_node();
        }
    }
    // The original walks to the head's label and discards the result.
    // VC4.1 loads the first labno in a register only with a separate
    // test of the bucket head. In R10 the local puts the bucket
    // head in ECX and compares DI with AX. Without it VC4.1 compares
    // CX with DI. VC6 compares the word in memory.
#if SHC_VC4 && SHC_RELEASE == 5010
    labno = head->labno;
    if (labno != 0 &&
        g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS]->labno != labno) {
        sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
        while (sym->labno != labno) {
#else
#if SHC_VC4
    if (head->labno != 0 &&
        g_label_hash_table[head->labno % SHCPEP_LABEL_BUCKETS]->labno !=
            head->labno) {
#else
    if (head->labno != 0) {
#endif
        sym = g_label_hash_table[head->labno % SHCPEP_LABEL_BUCKETS];
        while (sym->labno != head->labno) {
#endif
            sym = sym->hash_next;
        }
    }
    // The originals compare head with g_active_block before taking it.
    // Returning g_active_block is 11 bytes shorter under VC4.1 and five
    // under VC6.
    if (head != g_active_block) {
        head = g_active_block;
    }
    return head;
}

// Rewriting the chain can change the transfer opcode. Read it again
// before moving a block or merging tails. A do-while wrapper around
// these two macros reorders the branches and adds nine bytes to
// load_next_code_node under VC6, in R04 to R13.
#define REWRITE_TRANSFER(rec, opcode)                                          \
    if ((g_stage_flags & SHCPEP_SKIP_BLOCK_PASSES) == 0) {                     \
        opcode = (rec)->op;                                                    \
        if (opcode == SHC_OP_JUMP || opcode == SHC_OP_RETURN ||                \
            opcode == SHC_OP_JUMPF || opcode == SHC_OP_JUMPT) {                \
            rewrite_branch_target_chains(rec);                                 \
        }                                                                      \
        opcode = (rec)->op;                                                    \
        if (opcode == SHC_OP_JUMP || opcode == SHC_OP_RETURN) {                \
            move_target_block_after_jump(rec);                                 \
            merge_common_block_tails(rec);                                     \
            g_sp_travel = 0;                                                   \
        }                                                                      \
    }

#define SET_BLOCK_TARGET(rec)                                                  \
    if ((rec)->op != SHC_OP_ASM && (rec)->u1.ea1 != 0 &&                       \
        (rec)->u1.ea1->labels != 0) {                                          \
        g_cur_block_head->target_labno = (rec)->u1.ea1->labels->lab0;          \
        count_record_label_references(rec);                                    \
    } else {                                                                   \
        g_cur_block_head->flags |= SHCPEP_BLOCK_END_WITHOUT_TARGET;            \
    }

// VC4.1 and VC6 compare the address of the next slot with the limit.
// Comparing rec itself removes the LEA. Native builds use rec because
// the next address would exceed the array when the node is full.
#if SHC_VC4 || SHC_VC6
#define NODE_HAS_SPACE(rec, limit) ((rec) + 1 <= (limit))
#else
#define NODE_HAS_SPACE(rec, limit) ((rec) < (limit))
#endif

shcpep_node *SHC_CDECL load_next_code_node(void)
{
    shcpep_node *node;
    shcpep_psd *rec;
    shcpep_psd *limit;
    int used;
    unsigned char op;
    shcpep_symbol *sym;
    shcpep_node *prev;

    used = 0;
    g_branch_rewrite_pass = 0;
    node = alloc_zeroed_flushing_blocks(sizeof(*node));
    if (g_cur_block_head == 0) {
        g_cur_block_head = node;
        g_active_block = node;
        g_block_code_bytes = 0;
        g_last_node_in_block = 0;
#if SHC_RELEASE >= 5113
        g_previous_loaded_node = 0;
#endif
    }
    if (g_node_block_end == 0 ||
        (g_node_block_end == 1 && g_active_block->target_labno == 0 &&
         (g_active_block->flags & SHCPEP_BLOCK_END_WITHOUT_TARGET) == 0)) {
        if (g_last_node_in_block != 0) {
            g_last_node_in_block->next = node;
        }
        g_last_node_in_block = node;
    }
    if (g_current_node_list == 0) {
        g_current_node_list = node;
        g_last_block = node;
    }
    node->flags = 0;
    node->psd_count = 0;
    node->byte_size = 0;
    node->labno = 0;
    node->target_labno = 0;
    node->next = 0;
    node->next_block = 0;
    rec = node->recs;
    limit = node->recs + SHCPEP_NODE_CAPACITY;
    // The originals test the flag before clearing it. Clearing it outright
    // makes the function six bytes longer under VC4.1 and 15 or 19 shorter
    // under VC6.
    if (g_hold_sua_rec == 1) {
        g_hold_sua_rec = 0;
    }
    while (NODE_HAS_SPACE(rec, limit) && used < SHCPEP_BLOCK_RECORD_LIMIT &&
           g_func_end_flag != 1 && g_sua_eof != 1) {
        if (g_hold_sua_rec == 0) {
            if (g_cur_sua_rec->op == SHC_OP_PROGRAM) {
                // PROGRAM carries the section ID in filno.
                g_cur_section =
                    find_section_record(g_driver_info, g_cur_sua_rec->filno);
            }
            copy_psd_record(g_cur_sua_rec, rec);
            clear_psd_record(g_cur_sua_rec);
            track_stack_pointer_travel(node, rec);
        }
        op = rec->op;
#if defined(SHC_SATURN) || defined(SHC_SF3)
        SHCPEP_SWEND_RECORD(op, g_cur_block_head->labno);
#endif
        if (op == SHC_OP_CALL || op == SHC_OP_MOVA_PC || op == SHC_OP_MOVI ||
            op == SHC_OP_MOVA_FC) {
            count_record_label_references(rec);
        }
        if (g_node_block_end == 1) {
            // A known boundary runs these passes even with the other
            // block passes disabled.
            defer_post_increments(g_active_block);
            delete_redundant_extensions(g_active_block);
            delete_extensions_before_narrow_stores(g_active_block);
            g_active_block->flags &= ~BLOCK_NEEDS_CLEANUP;
            op = rec->op;
            if (ENDS_INPUT_BLOCK(op)) {
                SET_BLOCK_TARGET(rec);
                g_block_code_bytes += compute_record_code_size(rec);
                REWRITE_TRANSFER(rec, op);
                used++;
                g_cur_block_head->psd_count = (unsigned char)used;
            }
            advance_sua_record_stream();
            break;
        }
        op = rec->op;
        if (op == SHC_OP_LABEL || op == SHC_OP_CLABEL || op == SHC_OP_DLABEL ||
            op == SHC_OP_FLABEL) {
            short labno = rec->u1.lbl.labno;

            sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
            while (sym->labno != labno) {
                // The loop has already read sym->labno, so a label with no
                // symbol faults before this break.
                if (sym == 0 && sym->labno != labno) {
                    break;
                }
                sym = sym->hash_next;
            }
            if (op == SHC_OP_FLABEL) {
                g_cur_func_idx = sym->func_aux_idx;
            }
            // The originals read the label from rec again for these two
            // uses. With labno, VC4.1's function is nine bytes shorter and
            // VC6's at least three.
            if (sym->labno == rec->u1.lbl.labno) {
                sym->def_record = g_cur_block_head->recs;
            }
            g_cur_block_head->labno = rec->u1.lbl.labno;
            if (rec->op == SHC_OP_LABEL) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                SHCPEP_SWEND_LABEL(g_last_block, rec->u1.lbl.labno);
#endif
                // Preceding labels with no intervening code name the
                // same address. Give each this label as its alias.
                prev = find_preceding_nonempty_block(g_cur_block_head);
                while (prev != 0 && block_has_code_records(prev) == 0) {
                    g_current_symbol =
                        find_label_symbol_of_label_only_block(prev);
                    if (g_current_symbol != 0) {
#if defined(SHC_SATURN) || defined(SHC_SF3)
                        SHCPEP_SWEND_WALK(g_current_symbol, rec->u1.lbl.labno);
#endif
                        g_current_symbol->alias_labno = rec->u1.lbl.labno;
                    }
                    prev = find_preceding_nonempty_block(prev);
                }
                if ((g_stage_flags & SHCPEP_SKIP_BLOCK_PASSES) == 0) {
                    invert_cond_branch_over_jump(rec);
                    move_target_block_after_jump(rec);
                    merge_common_block_tails(rec);
                    delete_branch_to_next_label(rec);
                }
            }
        } else if (ENDS_INPUT_BLOCK(op)) {
            SET_BLOCK_TARGET(rec);
            used++;
            g_node_block_end = 1;
            g_cur_block_head->psd_count = (unsigned char)used;
            REWRITE_TRANSFER(rec, op);
            advance_sua_record_stream();
            break;
        }
        if (g_sua_keep_op_table[rec->op] == 1) {
            rec++;
            used++;
        }
        advance_sua_record_stream();
    }
#if SHC_RELEASE >= 5113
    g_previous_loaded_node = node;
#endif
    if ((g_stage_flags & SHCPEP_SKIP_BLOCK_PASSES) == 0 &&
        g_active_block != 0 &&
        (g_active_block->flags & BLOCK_NEEDS_CLEANUP) != 0) {
        defer_post_increments(g_active_block);
        delete_redundant_extensions(g_active_block);
        delete_extensions_before_narrow_stores(g_active_block);
    }
    return node;
}

void SHC_CDECL advance_sua_record_stream(void)
{
    unsigned char op;
    short labno;
    shcpep_symbol *sym;
    const shcpep_remap_item *map;

    if (g_sua_eof == 1) {
        return;
    }
    if (g_hold_sua_rec == 1) {
        g_hold_sua_rec = 0;
        return;
    }
    if (g_pending_sua_rec != 0 && g_pending_sua_rec->op != SHC_OP_DUMMY) {
        copy_psd_record(g_pending_sua_rec, g_cur_sua_rec);
        clear_psd_record(g_pending_sua_rec);
        pool_free(g_pending_sua_rec, sizeof(*g_pending_sua_rec));
        g_pending_sua_rec = 0;
    } else if (read_sua_record(g_cur_sua_rec) == -1) {
        g_sua_eof = 1;
        g_node_block_end = 1;
        g_func_end_flag = 1;
        return;
    }
    op = g_cur_sua_rec->op;
    // A DUMMY cannot come from disk. Its record type is invalid.
    if (op == SHC_OP_DUMMY) {
        g_in_program_section = 0;
        g_sua_eof = 1;
        g_func_end_flag = 1;
        g_node_block_end = 1;
        g_hold_sua_rec = 0;
        g_node_psd_count = 0;
        return;
    }
    if (op >= SHC_OP_PROGRAM && op <= SHC_OP_BSS) {
        g_func_end_flag = 1;
        g_node_block_end = 1;
        // The originals read the opcode from the record again here and after
        // these stores. Reusing op makes the function five bytes shorter
        // under VC4.1 and 11 under VC6.
        if (g_cur_sua_rec->op == SHC_OP_PROGRAM) {
            g_in_program_section = 1;
            g_hold_sua_rec = 0;
        } else {
            g_in_program_section = 0;
            g_sua_eof = 1;
        }
    }
    op = g_cur_sua_rec->op;
    if ((op >= SHC_OP_PROGRAM && op <= SHC_OP_BSS) || op == SHC_OP_LABEL ||
        op == SHC_OP_FLABEL || op == SHC_OP_CLABEL || op == SHC_OP_DLABEL) {
        g_hold_sua_rec = 1;
        g_node_block_end = 1;
        if (g_active_block != 0) {
            g_active_block->flags |= BLOCK_NEEDS_CLEANUP;
        }
        if (g_cur_sua_rec->op == SHC_OP_FLABEL) {
            g_func_end_flag = 1;
            g_node_psd_count = 0;
            labno = g_cur_sua_rec->u1.lbl.labno;
            sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
            while (sym->labno != labno) {
                sym = sym->hash_next;
            }
            g_remap_func_idx = sym->func_aux_idx;
            count_record_label_references(g_cur_sua_rec);
            if ((g_stage_flags & SHCPEP_TRACE_REMAP) != 0) {
                stock_printf(g_fmt_func_name, sym->name);
                for (map = g_func_aux_table[g_remap_func_idx].remap_list;
                     map != 0; map = map->next) {
                    stock_printf(g_fmt_start_exp);
                    stock_printf(g_fmt_hex_num, map->start_exp);
                    stock_printf(g_fmt_end_exp);
                    stock_printf(g_fmt_hex_num_nl, map->end_exp);
                    stock_printf(g_fmt_before_reg);
                    stock_printf(g_fmt_hex_num, map->var_reg);
                    stock_printf(g_fmt_after_reg);
                    stock_printf(g_fmt_hex_num_nl,
                                 (signed char)map->scratch_reg);
                }
            }
        }
    }
    op = g_cur_sua_rec->op;
    if (ENDS_INPUT_BLOCK(op)) {
        g_node_block_end = 1;
    }
    if (g_sua_keep_op_table[g_cur_sua_rec->op] == 1) {
        g_node_psd_count++;
        op = g_cur_sua_rec->op;
        if (op < SHC_OP_PROGRAM || op > SHC_OP_BSS) {
            apply_function_register_remap(g_cur_sua_rec);
            // The new MOV escapes remapping. The displaced record
            // keeps its expno and goes through the same map twice.
            // If R8 maps to R9 and R9 to R10, R8 becomes R10. A
            // swap of R8 and R9 would undo itself.
            if (g_pending_r0_arg_copy == 1 &&
                (signed char)g_func_aux_table[g_remap_func_idx].r0_var_reg >=
                    SHC_REG_R4 &&
                (signed char)g_func_aux_table[g_remap_func_idx].r0_var_reg <=
                    SHC_REG_R7 &&
                (unsigned int)g_cur_sua_rec->expno >= 1) {
                if (g_cur_sua_rec->op != SHC_OP_DUMMY) {
                    g_pending_sua_rec = alloc_zeroed_flushing_blocks(
                        sizeof(*g_pending_sua_rec));
                    copy_psd_record(g_cur_sua_rec, g_pending_sua_rec);
                }
                clear_psd_record(g_cur_sua_rec);
                g_cur_sua_rec->op = SHC_OP_MOV;
                g_cur_sua_rec->flg = SHC_SIZE_LONG;
                g_cur_sua_rec->tmp = SHCPEP_NO_TMP;
                g_cur_sua_rec->u1.ea1 =
                    alloc_zeroed_flushing_blocks(sizeof(shcpep_ea));
                g_cur_sua_rec->u1.ea1->mode = SHC_EA_REG;
                g_cur_sua_rec->u1.ea1->base =
                    (signed char)g_func_aux_table[g_remap_func_idx].r0_var_reg;
                g_cur_sua_rec->u2.ea2 =
                    alloc_zeroed_flushing_blocks(sizeof(shcpep_ea));
                g_cur_sua_rec->u2.ea2->mode = SHC_EA_REG;
                g_cur_sua_rec->u2.ea2->base = SHC_REG_R0;
                g_pending_r0_arg_copy = 0;
            }
        }
        if (g_node_psd_count >= SHCPEP_BLOCK_RECORD_LIMIT) {
            g_node_block_end = 1;
            g_hold_sua_rec = 1;
            if (g_active_block != 0) {
                g_active_block->flags |= BLOCK_NEEDS_CLEANUP;
            }
        }
    }
}

// Actions in g_sua_rec_type_table. A body read has its own class table.
#define RECORD_LINKAGE 1
#define RECORD_DATA 2
#define RECORD_PROGRAM 3
#define RECORD_SWITCH 4
#define RECORD_CASEJMP 5
#define RECORD_CTBL 6
#define RECORD_CENT 7
#define RECORD_LABEL 8
#define RECORD_LINE 9
#define RECORD_INSTRUCTION 10
#define RECORD_OTHER_SECTION 11
#define RECORD_SCOPE 12
#define RECORD_ENTER_EXIT 13
#define RECORD_ASM 14

// In VC4.1 even the cases that only read the body have their own
// calls. Grouping them removes six calls and changes the jump table.
#define READ_BODY(rec)                                                         \
    do {                                                                       \
        if (read_sua_record_body(g_sua_fp, (rec), (char)(rec)->op) == -1) {    \
            return -1;                                                         \
        }                                                                      \
    } while (0)

char SHC_CDECL read_sua_record(shcpep_psd *rec)
{
    unsigned char bytes[5];
    shcpep_symbol *sym;

    memset(bytes, 0, sizeof(bytes));
    rec->u2.ea2 = 0;
    rec->u1.ea1 = 0;
    if (read_file_bytes(g_sua_fp, bytes, 1) == 0) {
        return -1;
    }
    rec->op = bytes[0];
    rec->tmp = SHCPEP_NO_TMP;
    switch (g_sua_rec_type_table[rec->op]) {
    case RECORD_LINKAGE:
        if (read_file_bytes(g_sua_fp, bytes + 1, 2) == -1) {
            return -1;
        }
        SHCPEP_COPY_B2_FROM(rec->u1.lbl.labno, bytes + 1);
        count_record_label_references(rec);
        if (write_file_bytes(g_sub_fp, bytes, 3) == -1) {
            report_fatal_message(0, 0, SHC_MSG_WRITE_FAILED);
        }
        break;
    case RECORD_DATA:
        g_copy_rest_verbatim = 1;
        break;
    case RECORD_PROGRAM:
        READ_BODY(rec);
        break;
    case RECORD_SWITCH:
        break;
    case RECORD_CASEJMP:
        READ_BODY(rec);
        sym = find_label_symbol((short)rec->linno);
        if (sym != 0) {
            sym->ref_count = SHCPEP_PINNED_REF_COUNT;
        }
        break;
    case RECORD_CTBL:
        READ_BODY(rec);
        break;
    case RECORD_CENT:
        READ_BODY(rec);
        break;
    case RECORD_LABEL:
        READ_BODY(rec);
        if (rec->op == SHC_OP_FLABEL) {
            rec->filno = g_cur_filno;
            rec->linno = g_cur_linno;
        }
        break;
    case RECORD_LINE:
        READ_BODY(rec);
        g_cur_filno = rec->filno;
        g_cur_linno = rec->linno;
        break;
    case RECORD_INSTRUCTION:
        READ_BODY(rec);
        break;
    case RECORD_OTHER_SECTION:
        READ_BODY(rec);
        g_copy_rest_verbatim = 1;
        g_in_program_section = 0;
        g_hold_sua_rec = 1;
        break;
    case RECORD_SCOPE:
        READ_BODY(rec);
        break;
    case RECORD_ENTER_EXIT:
        READ_BODY(rec);
        break;
    case RECORD_ASM:
        READ_BODY(rec);
        break;
    default:
        report_fatal_message(0, 0, MSG_BAD_SUA_TYPE);
        break;
    }
    return 0;
}

void SHC_CDECL count_record_label_references(shcpep_psd *rec)
{
    short labno;
    shcpep_label_ref *ref;
    unsigned char op = rec->op;

    if (op == SHC_OP_EXPORT || op == SHC_OP_IMPORT ||
        (op >= SHC_OP_LABEL && op <= SHC_OP_FLABEL)) {
        // The originals copy each label number a byte at a time, though
        // the fields are aligned. Plain loads make the function 53 bytes
        // shorter under VC4.1 and 42 under VC6.
        SHCPEP_COPY_B2_FROM(labno, &rec->u1.lbl.labno);
        count_label_reference(labno);
        return;
    }
    if (rec->u1.ea1 != 0) {
        for (ref = rec->u1.ea1->labels; ref != 0; ref = ref->next) {
            SHCPEP_COPY_B2_FROM(labno, &ref->lab0);
            count_label_reference(labno);
            if (ref->lab1 != 0) {
                SHCPEP_COPY_B2_FROM(labno, &ref->lab1);
                count_label_reference(labno);
            }
        }
    }
}

void SHC_CDECL count_label_reference(int labno)
{
    shcpep_symbol *sym;

    if (labno < 0 && labno != SHC_LABEL_GBR_BASE) {
        labno = -labno;
    }
    if (labno > SHCPEP_LAST_HELPER) {
        sym = g_label_hash_table[labno % SHCPEP_LABEL_BUCKETS];
        while (sym->labno != (short)labno) {
            sym = sym->hash_next;
            if (sym == 0) {
                report_fatal_message(0, 0, MSG_NO_LABEL_SYMBOL);
            }
        }
        sym->ref_count++;
        sym->flags |= SHCPEP_SYM_REF_COUNTED;
    }
}

#if SHC_RELEASE >= 5113
// Return the previous instruction as in find_previous_psd_record.
// For the first slot, take the last instruction of g_previous_loaded_node.
// During a load that node precedes this one in the block or is null.
// During output it is the last node loaded, possibly in another block.
// Its final MOVI can then affect an unrelated ADD or SUB.
static shcpep_psd *find_stack_adjust_source(shcpep_node *node,
                                            shcpep_psd *target)
{
    shcpep_psd *prev = 0;
    shcpep_psd *cur;
    short i;
    short node_index;
    int j;

    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_exprefind_start, node, target);
    }
    node_index = 0;
    while (node != 0) {
        cur = node->recs;
        for (i = 0; i < SHCPEP_NODE_CAPACITY; i++, cur++) {
            if (cur == target) {
                if (i == 0 && g_previous_loaded_node != 0 && node_index == 0) {
                    cur = g_previous_loaded_node->recs;
                    for (j = 0; j < SHCPEP_NODE_CAPACITY; j++, cur++) {
                        // SHCPEP_FLOW_IGNORED tests LINE second, and VC6
                        // in R13 compares in source order. The original tests
                        // LINE last.
                        if (cur->op != SHC_OP_DUMMY && cur->op != SHC_OP_BBGN &&
                            cur->op != SHC_OP_BEND && cur->op != SHC_OP_LINE) {
                            prev = cur;
                        }
                    }
                }
                return prev;
            }
            if (!SHCPEP_FLOW_IGNORED(cur->op)) {
                prev = cur;
            }
        }
        node = node->next;
        node_index++;
    }
    if ((g_stage_flags & SHCPEP_TRACE_SCAN) != 0) {
        stock_printf(g_fmt_exprefind_end_node, node);
        stock_printf(g_fmt_prefind_end_psd, prev);
    }
    return prev;
}
#endif

void SHC_CDECL track_stack_pointer_travel(shcpep_node *node, shcpep_psd *rec)
{
    shcpep_psd *prev;

    switch (rec->op) {
    case SHC_OP_PROGRAM:
    case SHC_OP_ASM:
    case SHC_OP_CASEJMP:
    case SHC_OP_CTBL:
    case SHC_OP_CENT:
    case SHC_OP_LINE:
        return;
    case SHC_OP_LABEL:
    case SHC_OP_CLABEL:
    case SHC_OP_DLABEL:
    case SHC_OP_FLABEL:
        g_sp_travel = rec->sp_travel;
        break;
    case SHC_OP_MOV_LOC:
    case SHC_OP_MOVA_LC:
        rec->sp_travel = g_sp_travel;
        break;
    case SHC_OP_ADD:
    case SHC_OP_SUB:
        if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_REG &&
            rec->u2.ea2->base == SHC_REG_SP) {
            if (SHC_EA_MODE(rec->u1.ea1) == SHC_EA_IMMEDIATE) {
                g_sp_travel -= rec->u1.ea1->disp;
            } else {
#if SHC_RELEASE >= 5113
                prev = find_stack_adjust_source(node, rec);
#else
                prev = find_previous_psd_record(node, rec);
#endif
                if (prev != 0 && prev->op == SHC_OP_MOVI) {
                    // VC4.1 in R10 to R03 widens the stored result with MOVSX
                    // before comparing it with 1. Without the store it compares
                    // AL, four bytes shorter. VC6 builds either.
                    int writes_source =
                        record_changes_register(prev, rec->u1.ea1->base);
                    if (writes_source == 1 &&
                        SHC_EA_MODE(prev->u1.ea1) == SHC_EA_IMMEDIATE) {
                        if (rec->op == SHC_OP_ADD) {
                            g_sp_travel -= prev->u1.ea1->disp;
                        }
                        if (rec->op == SHC_OP_SUB) {
                            g_sp_travel += prev->u1.ea1->disp;
                        }
                    }
                }
            }
        }
        break;
    case SHC_OP_CALL:
#if !defined(_MSC_VER)
        // The originals add a byte count from before the table for
        // a negative label.
        if (rec->u1.ea1->labels->lab0 < 0) {
            break;
        }
#endif
        if (rec->u1.ea1->labels->lab0 <= SHCPEP_LAST_HELPER) {
            g_sp_travel += g_helper_sptravel_table[rec->u1.ea1->labels->lab0];
        }
        break;
    default:
        if (rec->u1.ea1 != 0 && SHC_EA_MODE(rec->u1.ea1) == SHC_EA_POSTINC &&
            rec->u1.ea1->base == SHC_REG_SP) {
            g_sp_travel -= psd_operand_size_bytes(rec);
        }
        if (rec->u2.ea2 != 0) {
            if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_PREDEC &&
                rec->u2.ea2->base == SHC_REG_SP) {
                g_sp_travel += psd_operand_size_bytes(rec);
            }
            if (SHC_EA_MODE(rec->u2.ea2) == SHC_EA_POSTINC &&
                rec->u2.ea2->base == SHC_REG_SP) {
                g_sp_travel -= psd_operand_size_bytes(rec);
            }
        }
        break;
    }
    if (g_sp_travel > INT_MAX - g_func_aux_table[g_cur_func_idx].frame_size) {
        report_compiler_message(rec->filno, rec->linno, MSG_FRAME_OVERFLOW, 0);
    }
    if (g_sp_travel + g_func_aux_table[g_cur_func_idx].frame_size >
        g_func_aux_table[g_cur_func_idx].max_frame) {
        g_func_aux_table[g_cur_func_idx].max_frame =
            g_sp_travel + g_func_aux_table[g_cur_func_idx].frame_size;
    }
}

void SHC_CDECL clear_psd_record(shcpep_psd *record)
{
    // With a local pointer VC4.1 reloads the opcode after the first
    // stores. Using the argument directly keeps it in AL across them.
    shcpep_psd *rec = record;

    if (rec->op != SHC_OP_DUMMY) {
        rec->flg = 0;
        rec->misc = 0;
        rec->tmp = SHCPEP_NO_TMP;
        rec->sp_travel = 0;
        rec->expno = 0;
        if (rec->op == SHC_OP_CASEJMP) {
            rec->filno = 0;
            rec->linno = 0;
            rec->u1.casmin = 0;
            rec->u2.val = 0;
        } else if (rec->op == SHC_OP_LINE) {
            rec->filno = 0;
            rec->linno = 0;
            rec->u1.lin.state = 0;
            rec->u1.lin.pad_01 = 0;
            rec->u1.lin.pad_02 = 0;
            rec->u2.val = 0;
        } else if (rec->op >= SHC_OP_LABEL && rec->op <= SHC_OP_FLABEL) {
            rec->filno = 0;
            rec->linno = 0;
            rec->u1.lbl.labno = 0;
            rec->u1.lbl.pad_02 = 0;
            rec->u2.val = 0;
        } else if (rec->op == SHC_OP_CTBL || rec->op == SHC_OP_CENT) {
            // Joining this case with the labels shortens VC4.1's code by 26
            // bytes, in R10 to R03. VC6 builds either.
            rec->filno = 0;
            rec->linno = 0;
            rec->u1.lbl.labno = 0;
            rec->u1.lbl.pad_02 = 0;
            rec->u2.val = 0;
        } else if (rec->op == SHC_OP_ASM) {
            rec->filno = 0;
            rec->linno = 0;
            rec->u1.body_offset = 0;
            rec->u2.asm_size = 0;
        } else if (rec->op == SHC_OP_PROGRAM) {
            rec->filno = 0;
            rec->linno = 0;
            rec->u1.ea1 = 0;
            rec->u2.val = 0;
        } else {
            rec->filno = 0;
            rec->linno = 0;
            if (rec->u1.ea1 != 0) {
                free_ea(rec->u1.ea1);
                rec->u1.ea1 = 0;
            }
            if (rec->u2.ea2 != 0) {
                free_ea(rec->u2.ea2);
                rec->u2.ea2 = 0;
            }
        }
    }
    rec->op = SHC_OP_DUMMY;
}
