// Exercise the optimizer with the same tables and pools as a native run.
#include <assert.h>
#include <limits.h>
#include <string.h>

#include "shcpep_alloc.h"
#include "shcpep_branches.h"
#include "shcpep_copy.h"
#include "shcpep_driver.h"
#include "shcpep_flow.h"
#include "shcpep_literals.h"
#include "shcpep_mask.h"
#include "shcpep_moves.h"
#include "shcpep_records.h"
#include "shcpep_registers.h"
#include "shcpep_reorder.h"
#include "shcpep_tail.h"

static shc_cmn_info request;

// A signed reference to a label counts toward the same definition.
// The hash chain can contain unrelated labels and a second definition
// of the same number.
static void count_labels(void)
{
    shcpep_symbol *first;
    shcpep_symbol *second;
    shcpep_symbol *collision;

    first = create_symbol_record(SHC_AS_LABEL, 0, 200);
    collision = create_symbol_record(SHC_AS_LABEL, 0, 1221);
    second = create_symbol_record(SHC_AS_LABEL, 0, 200);
    assert(first->hash_next == collision);
    assert(collision->hash_next == second);
    assert(find_symbol_record(200) == first);
    assert(find_symbol_record(1221) == collision);
    count_label_reference(200);
    count_label_reference(-200);
    count_label_reference(SHC_LABEL_GBR_BASE);
    count_label_reference(0);
    count_label_reference(SHCPEP_LAST_HELPER);
    assert(first->ref_count == 2);
    assert(first->flags & SHCPEP_SYM_REF_COUNTED);
    assert(second->ref_count == 0 && collision->ref_count == 0);
    decrement_label_ref_count(200);
    assert(first->ref_count == 1);
}

// The original's two exclusions are joined by OR. A case and a
// default both pass. The search must still find the right symbol.
static void move_switch_labels(void)
{
    shcpep_symbol *arm;
    shcpep_symbol *fallback;

    arm = create_symbol_record(SHC_AS_CASE_LABEL, 0, 201);
    fallback = create_symbol_record(SHC_AS_DEFAULT_LABEL, 0, 1222);
    assert(check_label_movable(201) == 1);
    assert(g_current_symbol == arm);
    assert(check_label_movable(1222) == 1);
    assert(g_current_symbol == fallback);
    g_current_symbol = 0;
}

// A copied operand must survive deletion of the source. Label lists
// are mutable even when two instructions name the same address.
static void copy_operand(void)
{
    shcpep_psd src, dst;
    shcpep_label_ref *labels;

    memset(&src, 0, sizeof(src));
    memset(&dst, 0, sizeof(dst));
    labels = alloc_zeroed(sizeof(*labels));
    labels->lab0 = 200;
    labels->lab1 = SHC_LABEL_GBR_BASE;
    labels->next = alloc_zeroed(sizeof(*labels));
    labels->next->lab0 = 1221;
    fill_psd_record(&src, SHC_OP_MOV, SHC_SIZE_LONG, 0, SHCPEP_NO_TMP, -8, 32,
                    1, 65535, new_ea_operand(SHC_EA_GBR_REL, -1, -1, 4, labels),
                    new_ea_operand(SHC_EA_REG, SHC_REG_R0, -1, 0, 0));
#if SHC_RELEASE >= 5103
    dst.extra_04 = 0x12345678;
#endif
    copy_psd_record(&src, &dst);
    assert(dst.u1.ea1 != src.u1.ea1 && dst.u2.ea2 != src.u2.ea2);
    assert(dst.u1.ea1->labels != labels);
    assert(dst.u1.ea1->labels->next != labels->next);
    labels->next->lab0 = 0;
    delete_psd_record(&src);
    assert(src.op == SHC_OP_DUMMY && src.tmp == SHCPEP_NO_TMP);
    assert(dst.linno == 65535 && dst.expno == 32 && dst.sp_travel == -8);
    assert(psd_operand_size_bytes(&dst) == 4);
    assert(dst.u1.ea1->disp == 4);
    assert(dst.u1.ea1->labels->lab1 == SHC_LABEL_GBR_BASE);
    assert(dst.u1.ea1->labels->next->lab0 == 1221);
    assert(find_symbol_record(200)->ref_count == 1);
    delete_psd_record(&dst);
#if SHC_RELEASE >= 5103
    assert(dst.extra_04 == 0x12345678);
#endif
}

// One value can have several relocations to the same symbol. Reordering
// the terms preserves a literal. Changing their multiplicity does not.
static void match_literals(void)
{
    shcpep_pool_table table;
    shcpep_label_ref first, second, a, b;

    memset(&table, 0, sizeof(table));
    first.next = &second;
    first.lab0 = 200;
    first.lab1 = -230;
    second.next = 0;
    second.lab0 = 200;
    second.lab1 = 0;
    a = first;
    a.next = &b;
    b = second;
    a.lab1 = 200;
    b.lab0 = -230;
#if SHC_RELEASE >= 5103
    add_pool_literal(&table, -16, &first, 0);
    assert(find_pool_literal(&table, -16, &a, 1));
#else
    add_pool_literal(&table, -16, &first);
    assert(find_pool_literal(&table, -16, &a));
#endif
    assert(table.count == 1 && table.head == table.tail);
    assert(table.head->labels != &first);
    assert(table.head->labels->next != &second);
    assert(!pool_literal_matches(table.head, 16, &a));
    a.lab1 = -230;
    assert(!pool_literal_matches(table.head, -16, &a));
    clear_pool_literal_table(&table);
    assert(!table.head && !table.tail && !table.count);
}

// The predecessor list checks the head of the incoming chain only.
// A duplicate farther down the new chain survives.
static void append_edges(void)
{
    shcpep_node code;
    shcpep_flow_block target, left, right;
    shcpep_flow_edge original, next, duplicate;

    memset(&code, 0, sizeof(code));
    memset(&target, 0, sizeof(target));
    target.code = &code;
    original.block = &left;
    original.next = 0;
    next.block = &right;
    next.next = &duplicate;
    duplicate.block = &left;
    duplicate.next = 0;

    assert(!append_pred_edges(&target, &original));
    code.labno = 200;
    assert(append_pred_edges(&target, &original));
    assert(!append_pred_edges(&target, &duplicate));
    assert(!original.next);
    assert(append_pred_edges(&target, &next));
    assert(target.preds == &original && original.next == &next);
    assert(next.next == &duplicate);
}

// MOV.L @R4+,R1 reads the old address, updates R4 and replaces R1.
// Inline assembly stops both scans, with different outgoing masks.
static void register_effects(void)
{
    shcpep_psd rec;
    unsigned int use[2], def[2], left[2], right[2];

    memset(&rec, 0, sizeof(rec));
    fill_psd_record(&rec, SHC_OP_MOV, SHC_SIZE_LONG, 0, SHCPEP_NO_TMP, 0, 0, 1,
                    1, new_ea_operand(SHC_EA_POSTINC, SHC_REG_R4, -1, 0, 0),
                    new_ea_operand(SHC_EA_REG, SHC_REG_R1, -1, 0, 0));
    assert(!compute_record_register_use_def(&rec, use, def));
    assert(use[0] == 0x08000000U && (use[1] & SHCPEP_MEMORY_MASK));
    assert(def[0] == 0x48000000U && !(def[1] & SHCPEP_MEMORY_MASK));
    // The register query sees the write to R4. The operand query
    // checks an ordinary indirect address but skips updating ones.
    assert(record_changes_register(&rec, SHC_REG_R4));
    assert(!record_changes_operand(rec.u1.ea1, &rec));
    rec.u1.ea1->mode = SHC_EA_INDIRECT;
    rec.u1.ea1->base = SHC_REG_R1;
    assert(record_changes_operand(rec.u1.ea1, &rec));
    rec.u1.ea1->mode = SHC_EA_PREDEC;
    assert(!record_changes_operand(rec.u1.ea1, &rec));
    delete_psd_record(&rec);

    rec.op = SHC_OP_ASM;
    assert(compute_record_register_masks(&rec));
    assert(!g_common_use_mask[0] && !g_common_use_mask[1]);
    assert(!g_common_def_mask[0] && !g_common_def_mask[1]);
    assert(compute_record_register_use_def(&rec, use, def));
    assert(use[0] == UINT_MAX && use[1] == UINT_MAX);
    assert(def[0] == UINT_MAX && def[1] == UINT_MAX);

    CLEAR_QUERY_MASK(left);
    CLEAR_QUERY_MASK(right);
    REG_MASK_ADD(left, SHC_REG_DR0);
    REG_MASK_ADD(right, SHC_REG_FR3);
    assert(!REG_MASK_INTERSECT(left, right));
    REG_MASK_ADD(right, SHC_REG_FR1);
    assert(REG_MASK_INTERSECT(left, right));

    CLEAR_QUERY_MASK(left);
    CLEAR_QUERY_MASK(right);
    REG_MASK_ADD(left, SHC_REG_XMTRX);
    REG_MASK_ADD(right, SHC_REG_XF0);
    rec.op = SHC_OP_FRCHG;
#if SHC_RELEASE == 5010
    assert(record_changes_register(&rec, SHC_REG_FPSCR));
    assert(REG_MASK_INTERSECT(left, right));
#else
    assert(!record_changes_register(&rec, SHC_REG_FPSCR));
    assert(!REG_MASK_INTERSECT(left, right));
#endif
}

// MOV.L @R4,R1 can supply a second load into R4. The resulting
// MOV R1,R4 destroys the address, so a third load must stay.
static void reuse_load(void)
{
    shcpep_node node;
    shcpep_psd *load;
    shcpep_ea *displaced;

    memset(&node, 0, sizeof(node));
    load = node.recs;
    fill_psd_record(load, SHC_OP_MOV, SHC_SIZE_LONG, 0, SHCPEP_NO_TMP, 0, 1, 1,
                    1, new_ea_operand(SHC_EA_INDIRECT, SHC_REG_R4, -1, 0, 0),
                    new_ea_operand(SHC_EA_REG, SHC_REG_R1, -1, 0, 0));
    copy_psd_record(load, load + 1);
    copy_psd_record(load, load + 2);
    load[1].u2.ea2->base = SHC_REG_R4;
    displaced = load[1].u1.ea1;
    delete_redundant_memory_loads(&node);
    assert(load[1].op == SHC_OP_MOV && load[1].u1.ea1 != load[0].u2.ea2);
    assert(load[1].u1.ea1->mode == SHC_EA_REG);
    assert(load[1].u1.ea1->base == SHC_REG_R1);
    assert(load[2].op == SHC_OP_MOV && load[2].u1.ea1->mode == SHC_EA_INDIRECT);
    assert(load[2].u1.ea1->base == SHC_REG_R4);
    free_ea(displaced);
    delete_psd_record(load);
    delete_psd_record(load + 1);
    delete_psd_record(load + 2);
}

// MOVI #42,R0 has no label. A NOP after the second load keeps the
// exception for an unlabeled load at block end out of this test.
static void load_r0(shcpep_psd *rec)
{
    fill_psd_record(rec, SHC_OP_MOVI, SHC_SIZE_LONG, 0, SHCPEP_NO_TMP, 0, 1, 1,
                    1, new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, 42, 0),
                    new_ea_operand(SHC_EA_REG, SHC_REG_R0, -1, 0, 0));
}

// R10 forgets a constant at FRCHG in the same block but carries it
// through a block containing just FRCHG. The successor walk tests
// for barriers only in blocks that write R0.
static void propagate_through_frchg(void)
{
    shcpep_flow_block blocks[3];
    shcpep_node nodes[3];
    shcpep_psd *first;
    int i;

    memset(blocks, 0, sizeof(blocks));
    memset(nodes, 0, sizeof(nodes));
    g_flow_blocks = blocks;
    blocks[0].code = &nodes[0];
    first = nodes[0].recs;
    load_r0(first);
    first[1].op = SHC_OP_FRCHG;
    load_r0(&first[2]);
    first[3].op = SHC_OP_NOP;
    scan_flow_block_records(blocks, 1);
    delete_repeated_r0_constant_loads(blocks);
#if SHC_RELEASE == 5010
    assert(first[2].op == SHC_OP_MOVI);
    delete_psd_record(&first[2]);
#else
    assert(first[2].op == SHC_OP_DUMMY);
#endif
    first[1].op = first[3].op = SHC_OP_DUMMY;
    nodes[1].recs[0].op = SHC_OP_FRCHG;
    load_r0(&nodes[2].recs[0]);
    nodes[2].recs[1].op = SHC_OP_NOP;
    for (i = 1; i < 3; i++) {
        blocks[i - 1].next = &blocks[i];
        blocks[i].prev = &blocks[i - 1];
        blocks[i].code = &nodes[i];
    }
    for (i = 0; i < 3; i++) {
        scan_flow_block_records(&blocks[i], 1);
    }
    assert(!(blocks[1].defs[0] & g_reg_mask_table[SHC_REG_R0]));
    assert(blocks[2].defs[0] & g_reg_mask_table[SHC_REG_R0]);
    delete_repeated_r0_constant_loads(blocks);
    assert(nodes[2].recs[0].op == SHC_OP_DUMMY);
    assert(!(blocks[2].defs[0] & g_reg_mask_table[SHC_REG_R0]));
    for (i = 0; i < 3; i++) {
        assert(!blocks[i].visit_flags);
    }
    delete_psd_record(first);
    g_flow_blocks = 0;
}

// A line record between the decrement and the zero test must keep
// its place, even when the two instructions occupy different nodes.
static void fold_decrement(void)
{
    shcpep_node first, second;
    shcpep_psd *add, *test, *line;
    shcpep_ea *old;

    memset(&first, 0, sizeof(first));
    memset(&second, 0, sizeof(second));
    first.next = &second;
    first.psd_count = SHCPEP_NODE_CAPACITY;
    second.psd_count = 2;
    add = &first.recs[SHCPEP_LAST_SLOT];
    line = &second.recs[0];
    test = &second.recs[1];
    fill_psd_record(add, SHC_OP_ADD, SHC_SIZE_LONG, 0, SHCPEP_NO_TMP, 0, 1, 1,
                    3, new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, -1, 0),
                    new_ea_operand(SHC_EA_REG, SHC_REG_R4, -1, 0, 0));
    line->op = SHC_OP_LINE;
    line->linno = 4;
    old = new_ea_operand(SHC_EA_REG, SHC_REG_R4, -1, 0, 0);
    fill_psd_record(test, SHC_OP_TST, SHC_SIZE_LONG, 0, SHCPEP_NO_TMP, 0, 1, 1,
                    4, old, new_ea_operand(SHC_EA_REG, SHC_REG_R4, -1, 0, 0));
    assert(find_next_psd_record(&first, add) == test);
    assert(find_previous_psd_record(&first, test) == add);
    add->u1.ea1->disp = -2;
    fold_decrement_test_into_dt(&first, test);
    assert(add->op == SHC_OP_ADD && test->op == SHC_OP_TST);
    add->u1.ea1->disp = -1;
    fold_decrement_test_into_dt(&first, test);
    assert(add->op == SHC_OP_DUMMY && test->op == SHC_OP_DT);
    assert(test->u1.ea1->base == SHC_REG_R4 && !test->u2.ea2);
    assert(line->op == SHC_OP_LINE && line->linno == 4);
    // The fold replaces the first test operand without freeing it.
    free_ea(old);
    delete_psd_record(test);
}

// With PR and R2 through R13 saved, a 124-byte release leaves just
// enough room for the jump. Four more bytes cost a MOVI into R1 and
// push the jump into the next node.
static void tail_jump(void)
{
    shcpep_func_aux aux;
    shcpep_node *node;
    shcpep_psd call, *jump;

    memset(&aux, 0, sizeof(aux));
    g_func_aux_table = &aux;
    g_cur_func_idx = 0;
    aux.gpr_mask = 0x3ffc;
    aux.frame_size = 124;
    assert(count_tail_call_epilogue_nodes() == 1);
    aux.exit_sp_adjust = 4;
    assert(count_tail_call_epilogue_nodes() == 2);

    node = alloc_zeroed(sizeof(*node));
    node->next = alloc_zeroed(sizeof(*node));
    fill_psd_record(&call, SHC_OP_JSR, SHC_SIZE_LONG, SHCPEP_TAIL_CALL,
                    SHCPEP_NO_TMP, 0, 1, 1, 42,
                    new_ea_operand(SHC_EA_INDIRECT, SHC_REG_R0, 0, 0, 0), 0);
    assert(!build_tail_call_epilogue_records(node, &call));
    assert(node->recs[0].op == SHC_OP_MOVI &&
           node->recs[0].u1.ea1->disp == 128);
    assert(node->recs[1].op == SHC_OP_ADD &&
           node->recs[1].u1.ea1->base == SHC_REG_R1);
    jump = node->next->recs;
    assert(jump->op == SHC_OP_JMP && jump->linno == 42);
    assert(jump->u1.ea1 != call.u1.ea1 && jump->u1.ea1->base == SHC_REG_R0);
    delete_psd_record(&call);
    free_node_list(node);
    g_func_aux_table = 0;
}

int main(void)
{
    g_driver_info = &request;
    g_driver_info_dup = &request;
    count_labels();
    move_switch_labels();
    copy_operand();
    match_literals();
    append_edges();
    register_effects();
    reuse_load();
    propagate_through_frchg();
    fold_decrement();
    tail_jump();
    assert(SHCPEP_MOVI_DELTA(INT_MIN, INT_MAX) == 1);
    assert(SHCPEP_MOVI_DELTA(INT_MAX, INT_MIN) == -1);
    assert(find_shift_op_between_values(1, 65536) == SHC_OP_SHLL16);
    assert(find_shift_op_between_values(256, 1) == SHC_OP_SHLR8);
    assert(find_shift_op_between_values(1, 3) == 0);
    return 0;
}
