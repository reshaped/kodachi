// The SH-4 scheduler: its window, its dependence graph and its issue order.
#include "shcasm_crt.h"
#include "shcasm_emit.h"
#include "shcasm_state.h"
#include "shcasm_superscalar.h"

#include "shcasm_sched.h"

#if SHC_RELEASE >= 5026

#define ANY_CYCLES_LEFT(left) ((left) != -1 && (left) != 0)
#define MOST_CYCLES 200

// The order of these tests is the original's.
#define IS_BRANCH_OR_CALL(opcode)                                              \
    ((opcode) == SHC_OP_RTE || (opcode) == SHC_OP_BRA ||                       \
     (opcode) == SHC_OP_BT_S || (opcode) == SHC_OP_BF_S ||                     \
     (opcode) == SHC_OP_BSRF || (opcode) == SHC_OP_BRAF ||                     \
     (opcode) == SHC_OP_BSR || (opcode) == SHC_OP_JMP ||                       \
     (opcode) == SHC_OP_JSR || (opcode) == SHC_OP_RTS)
#define LOADS_SR_OR_VBR(rec, opcode)                                           \
    ((opcode) == SHC_OP_LDC && (((rec).u2.op2->reg & 0xff) == SHC_REG_SR ||    \
                                ((rec).u2.op2->reg & 0xff) == SHC_REG_VBR))
#if SHC_RELEASE >= 5031
#define IS_OTHER_BARRIER(opcode)                                               \
    ((opcode) == SHC_OP_BT || (opcode) == SHC_OP_BF ||                         \
     (opcode) < SHCASM_OP_FIRST_MACHINE || (opcode) == SHC_OP_SLEEP ||         \
     (opcode) == SHC_OP_TAS || (opcode) == SHC_OP_PREF ||                      \
     (opcode) == SHC_OP_TRAPA)
#define CHANGES_KEY_REGISTER(rec, opcode)                                      \
    (LOADS_SR_OR_VBR(rec, opcode) ||                                           \
     ((opcode) == SHC_OP_ADD && ((rec).u2.op2->reg & 0xff) == SHC_REG_SP))
#else
#define IS_OTHER_BARRIER(opcode)                                               \
    ((opcode) == SHC_OP_TRAPA || (opcode) == SHC_OP_BT ||                      \
     (opcode) == SHC_OP_BF || (opcode) < SHCASM_OP_FIRST_MACHINE ||            \
     (opcode) == SHC_OP_SLEEP || (opcode) == SHC_OP_TAS ||                     \
     (opcode) == SHC_OP_PREF)
#define CHANGES_KEY_REGISTER(rec, opcode) LOADS_SR_OR_VBR(rec, opcode)
#endif

shcasm_inst_record *SHC_CDECL
read_next_superscalar_scheduled_record(shcasm_inst_record *dst)
{
    short joins;
    short rec_opcode;
    char as_banks;
    shcasm_inst_record *returned_rec;
    shcasm_inst_record *new_rec;
    shcasm_inst_record *read_result;

#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    returned_rec = 0;
#endif
next_record:
    joins = 1;
    if (g_sched_init_flag == 0) {
        g_pipeline_window_last_index = 0;
        g_pipeline_reload_pending = 0;
        g_ss_drain_index = 0;
        g_ss_has_pending_rec = 0;
    }
    if (g_ss_has_pending_rec == 0) {
        SHCASM_COPY_RECORD(&g_ss_pending_rec, &g_zero_record);
        read_result = read_next_backend_record(&g_ss_pending_rec, 1);
        if (read_result == 0) {
            if (g_pipeline_window_last_index == 0) {
                return read_result;
            }
            g_superscalar_eof = 1;
            g_ss_drain_limit = g_pipeline_window_last_index;
            g_pipeline_reload_pending = 0;
            returned_rec = drain_superscalar_scheduled_record(dst);
            g_pipeline_window_last_index = 0;
            goto done;
        }
    } else {
        SHCASM_COPY_RECORD(&g_ss_entries[g_pipeline_window_last_index].rec,
                           &g_ss_pending_rec);
        g_pipeline_window_last_index++;
        g_ss_has_pending_rec = 0;
        joins = 0;
        goto pass_pending;
    }
    g_sched_init_flag++;
    rec_opcode = (short)(g_ss_pending_rec.opcode & 0xff);
    if (IS_BRANCH_OR_CALL(rec_opcode) || IS_OTHER_BARRIER(rec_opcode) ||
        (g_ss_pending_rec.flags & SHCASM_HAS_DELAY_SLOT) ||
        CHANGES_KEY_REGISTER(g_ss_pending_rec, rec_opcode)) {
        joins = 0;
        if (g_pipeline_window_last_index != 0) {
            g_ss_has_pending_rec = 1;
            g_pipeline_reload_pending = 1;
        } else {
            goto pass_pending;
        }
    }
    if (g_pipeline_window_last_index == SHCASM_SS_LAST_ENTRY) {
        g_pipeline_reload_pending = 1;
    }
    if (joins == 1) {
        SHCASM_COPY_RECORD(&g_ss_entries[g_pipeline_window_last_index].rec,
                           &g_ss_pending_rec);
        new_rec = &g_ss_entries[g_pipeline_window_last_index].rec;
        // R26 and R28 pass the 0 from a local. Without the local they are 7
        // bytes shorter.
        as_banks = 0;
        init_superscalar_operand_info(new_rec, as_banks);
        g_pipeline_window_last_index++;
        if (g_pipeline_reload_pending == 0) {
            goto next_record;
        }
    }
    if (g_pipeline_reload_pending == 1) {
        // Up to here the variable counts the entries.
        g_pipeline_window_last_index--;
        g_pipeline_reload_pending = 0;
        if (g_pipeline_window_last_index == 0) {
            goto pass_only_entry;
        }
        schedule_superscalar_block();
        g_ss_drain_limit = g_pipeline_window_last_index + 1;
        returned_rec = drain_superscalar_scheduled_record(dst);
        g_pipeline_window_last_index = 0;
    }
    goto done;
pass_pending:
    g_pipeline_window_last_index = 0;
    SHCASM_COPY_RECORD(dst, &g_ss_pending_rec);
    returned_rec = dst;
    g_ss_drain_limit = SHCASM_SS_WINDOW_ENTRIES;
    goto done;
pass_only_entry:
    g_pipeline_window_last_index = 0;
    SHCASM_COPY_RECORD(dst, &g_ss_entries[0].rec);
    returned_rec = dst;
    g_ss_drain_limit = SHCASM_SS_WINDOW_ENTRIES;
    g_ss_has_pending_rec = 1;
done:
    return returned_rec;
}

shcasm_inst_record *SHC_CDECL
drain_superscalar_scheduled_record(shcasm_inst_record *dst)
{
    shcasm_inst_record *drained;

    g_sched_drain_mode = 1;
    sort_array(g_ss_entries, g_pipeline_window_last_index + 1,
               sizeof(shcasm_ss_entry),
               compare_superscalar_entries_by_issue_order);
    SHCASM_COPY_RECORD(dst, &g_ss_entries[g_ss_drain_index].rec);
    // R26 and R28 return dst through a local. Without the local they are 9
    // bytes shorter.
    drained = dst;
    g_ss_drain_index++;
    if (g_ss_drain_limit == g_ss_drain_index) {
        g_sched_drain_mode = 0;
        g_ss_drain_index = 0;
    }
    return drained;
}

void SHC_CDECL schedule_superscalar_block(void)
{
    if (g_pipeline_window_last_index == 0) {
        return;
    }
    reset_superscalar_entries();
    for (g_ss_cur_index = 0; g_ss_cur_index <= g_pipeline_window_last_index;
         g_ss_cur_index++) {
        analyze_superscalar_instruction();
    }
    build_superscalar_dep_graph();
    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        simulate_unscheduled_cycles();
    }
    assign_superscalar_issue_order();
}

#define READ_REG(entry, n) g_ss_entries[entry].src_regs[SHCASM_SS_SLOT(n)]
#define WRITTEN_REG(entry, n) g_ss_entries[entry].dst_regs[SHCASM_SS_SLOT(n)]

// Both loops take one slot more than the list holds.
#define SORT_REGISTERS(entry, count, reg)                                      \
    if (g_ss_entries[entry].count != 0) {                                      \
        for (j = 0; j <= g_ss_entries[entry].count; j++) {                     \
            g_ss_sort_scratch[j] = reg(entry, j);                              \
        }                                                                      \
        sort_array(g_ss_sort_scratch, g_ss_entries[entry].count, 1,            \
                   compare_bytes);                                             \
        for (j = 0; j <= g_ss_entries[entry].count; j++) {                     \
            reg(entry, j) = g_ss_sort_scratch[j];                              \
        }                                                                      \
    }

#define FIND_TALLEST_SUCCESSOR(best, entry, mask)                              \
    for (k = 0; k < SHCASM_SS_WINDOW_ENTRIES; k++) {                           \
        if (g_ss_entries[entry].mask & g_ss_bit_mask[k]) {                     \
            if (best < g_ss_entries[k].height) {                               \
                best = g_ss_entries[k].height;                                 \
            }                                                                  \
        }                                                                      \
    }

void SHC_CDECL build_superscalar_dep_graph(void)
{
    // true_height and anti_max are the heights through the true and the anti
    // successors.
    shcasm_inst_record *inst_rec;
    signed char written_at;
    signed char this_entry;
    signed char k;
    signed char j;
    int true_height;
    int anti_max;
    int unused_flag;

    (void)unused_flag; // R26's and R28's frames have room for it.
    for (this_entry = 0; this_entry <= g_pipeline_window_last_index;
         this_entry++) {
        SORT_REGISTERS(this_entry, src_count, READ_REG);
        SORT_REGISTERS(this_entry, dst_count, WRITTEN_REG);
    }

    for (this_entry = 0; this_entry <= g_pipeline_window_last_index;
         this_entry++) {
        if (g_ss_entries[this_entry].dst_count != 0) {
            for (written_at = 0;
                 written_at < g_ss_entries[this_entry].dst_count;
                 written_at++) {
                for (j = (char)(this_entry + 1);
                     j <= g_pipeline_window_last_index; j++) {
                    for (k = 0; k < g_ss_entries[j].src_count; k++) {
                        if (READ_REG(j, k) ==
                            WRITTEN_REG(this_entry, written_at)) {
                            SHCASM_SS_ADD_EDGE(true, this_entry, j);
                        }
                    }
                    for (k = 0; k < g_ss_entries[j].dst_count; k++) {
                        if (WRITTEN_REG(j, k) ==
                            WRITTEN_REG(this_entry, written_at)) {
                            SHCASM_SS_ADD_EDGE(out, this_entry, j);
                            goto next_definition;
                        }
                    }
                }
            next_definition:;
            }
        }
    }

    add_superscalar_mem_store_deps();

    for (this_entry = (char)g_pipeline_window_last_index; this_entry >= 0;
         this_entry--) {
        if (g_ss_entries[this_entry].dst_count != 0) {
            for (written_at = 0;
                 written_at < g_ss_entries[this_entry].dst_count;
                 written_at++) {
                for (j = (char)(this_entry - 1); j >= 0; j--) {
                    for (k = 0; k < g_ss_entries[j].src_count; k++) {
                        if (READ_REG(j, k) ==
                            WRITTEN_REG(this_entry, written_at)) {
                            SHCASM_SS_ADD_EDGE(anti, j, this_entry);
                            break;
                        }
                    }
                    for (k = 0; k < g_ss_entries[j].dst_count; k++) {
                        if (WRITTEN_REG(j, k) ==
                            WRITTEN_REG(this_entry, written_at)) {
                            goto next_redefinition;
                        }
                    }
                }
            next_redefinition:;
            }
        }
    }

    // A store writes a register only as @-Rn.
    for (this_entry = (char)g_pipeline_window_last_index; this_entry >= 0;
         this_entry--) {
        if (SHCASM_SS_IS_STORE(this_entry) &&
            g_ss_entries[this_entry].dst_count != 0) {
            for (written_at = 0;
                 written_at < g_ss_entries[this_entry].dst_count;
                 written_at++) {
                for (j = (char)(this_entry - 1); j >= 0; j--) {
                    inst_rec = &g_ss_entries[j].rec;
                    if (SHCASM_SS_IS_LOAD(j) &&
                        inst_rec->u1.op1->mode_flags != SHC_EA_PC_REL) {
                        for (k = 0; k < g_ss_entries[j].src_count; k++) {
                            if (READ_REG(j, k) ==
                                WRITTEN_REG(this_entry, written_at)) {
                                SHCASM_SS_ADD_EDGE(out, j, this_entry);
                            }
                        }
                    }
                }
            }
        }
    }

    // Nothing else reads an edge count.
    for (this_entry = (char)g_pipeline_window_last_index; this_entry >= 0;
         this_entry--) {
        true_height = 0;
        if (g_ss_entries[this_entry].true_succ_cnt != 0) {
            // R26 and R28 store the 0 again, and without this VC6's code is 2
            // bytes longer.
            true_height = 0;
            FIND_TALLEST_SUCCESSOR(true_height, this_entry, true_succ_mask);
        }
        if (g_ss_entries[this_entry].latency == 0) {
            true_height++;
        } else {
            true_height += g_ss_entries[this_entry].latency;
        }
        anti_max = 0;
        if (g_ss_entries[this_entry].anti_succ_cnt != 0) {
            FIND_TALLEST_SUCCESSOR(anti_max, this_entry, anti_succ_mask);
        }
        anti_max++;
        if (true_height > anti_max) {
            g_ss_entries[this_entry].height = true_height;
        } else {
            g_ss_entries[this_entry].height = anti_max;
        }
    }

    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        dump_superscalar_schedule_table(SHCASM_SS_DUMP_DEPENDENCIES);
    }
}

// Set waits to 1 at the first predecessor in mask for which condition holds.
#define CHECK_PREDECESSORS(waits, entry, mask, condition)                      \
    for (predecessor = 0; predecessor < SHCASM_SS_WINDOW_ENTRIES;              \
         predecessor++) {                                                      \
        if (g_ss_entries[entry].mask & g_ss_bit_mask[predecessor]) {           \
            if (condition) {                                                   \
                waits = 1;                                                     \
                break;                                                         \
            }                                                                  \
        }                                                                      \
    }

#define COUNT_CYCLE(left, i)                                                   \
    for (i = 0; i <= g_pipeline_window_last_index; i++) {                      \
        if (ANY_CYCLES_LEFT(left[i])) {                                        \
            left[i] = (char)(left[i] - 1);                                     \
        }                                                                      \
    }

void SHC_CDECL simulate_unscheduled_cycles(void)
{
    signed char i;
    signed char predecessor;
    signed char to_issue;
    int cycle_count;
    unsigned char leader_slot;
    signed char not_ready;
    char latency_remaining[SHCASM_SS_WINDOW_ENTRIES];
    unsigned char paired;

#define CHECK_READY()                                                          \
    CHECK_PREDECESSORS(not_ready, to_issue, true_pred_mask,                    \
                       ANY_CYCLES_LEFT(latency_remaining[predecessor]));       \
    if (not_ready == 0) {                                                      \
        CHECK_PREDECESSORS(not_ready, to_issue, anti_pred_mask,                \
                           ANY_CYCLES_LEFT(latency_remaining[predecessor]));   \
    }                                                                          \
    if (not_ready == 0) {                                                      \
        CHECK_PREDECESSORS(not_ready, to_issue, out_pred_mask,                 \
                           ANY_CYCLES_LEFT(latency_remaining[predecessor]));   \
    }

    for (to_issue = 0; to_issue <= g_pipeline_window_last_index; to_issue++) {
        latency_remaining[to_issue] = 0;
    }
    cycle_count = 0;
    for (to_issue = 0; to_issue <= g_pipeline_window_last_index;
         cycle_count++) {
        COUNT_CYCLE(latency_remaining, i);
        not_ready = 0;
        CHECK_READY();
        if (not_ready == 0) {
            leader_slot = (unsigned char)to_issue;
            latency_remaining[leader_slot] = g_ss_entries[leader_slot].latency;
            g_ss_orders[leader_slot].cycle = cycle_count;
            to_issue++;
        } else {
            continue;
        }
        if (to_issue > g_pipeline_window_last_index) {
            break;
        }
        CHECK_READY();
        if (not_ready == 0) {
            paired = (unsigned char)to_issue;
            if (check_superscalar_issue_conflict(leader_slot, paired) == 0) {
                latency_remaining[paired] = g_ss_entries[paired].latency;
                g_ss_orders[paired].cycle = cycle_count;
                to_issue++;
            } else {
                // The loop's end is here already, but R26 and R28 jump to it.
                // Without the continue they are 10 bytes shorter.
                continue;
            }
        }
    }
    dump_superscalar_schedule_table(SHCASM_SS_DUMP_UNSCHEDULED);
#undef CHECK_READY
}

void SHC_CDECL assign_superscalar_issue_order(void)
{
    // result_pending is -1 for an entry that hasn't issued, and then the cycles
    // left until its result.
    signed char issue_order;
    char result_pending[SHCASM_SS_WINDOW_ENTRIES];
    signed char entry;
    unsigned char paired;
    signed char mate_is_blocked;
    int cycle_number;
    signed char first_blocked;
    unsigned char issued_first;
    signed char predecessor;
    signed char rank_slot;

// CHECK_READY asks for a predecessor in true_pred_mask twice, once for each
// condition, as every release's code does.
#define HAS_NOT_ISSUED(entry) (g_ss_entries[entry].scheduled == 0)
#define CHECK_READY(waits, entry)                                              \
    waits = 0;                                                                 \
    for (predecessor = 0; predecessor < SHCASM_SS_WINDOW_ENTRIES;              \
         predecessor++) {                                                      \
        if (g_ss_entries[entry].true_pred_mask & g_ss_bit_mask[predecessor]) { \
            if (ANY_CYCLES_LEFT(result_pending[predecessor])) {                \
                waits = 1;                                                     \
                break;                                                         \
            }                                                                  \
        }                                                                      \
        if (g_ss_entries[entry].true_pred_mask & g_ss_bit_mask[predecessor]) { \
            if (HAS_NOT_ISSUED(predecessor)) {                                 \
                waits = 1;                                                     \
                break;                                                         \
            }                                                                  \
        }                                                                      \
    }                                                                          \
    if (waits == 0) {                                                          \
        CHECK_PREDECESSORS(waits, entry, anti_pred_mask,                       \
                           HAS_NOT_ISSUED(predecessor));                       \
    }                                                                          \
    if (waits == 0) {                                                          \
        CHECK_PREDECESSORS(waits, entry, out_pred_mask,                        \
                           HAS_NOT_ISSUED(predecessor));                       \
    }
#define ISSUE(entry)                                                           \
    result_pending[entry] = g_ss_entries[entry].latency;                       \
    g_ss_entries[entry].issue_order = issue_order;                             \
    g_ss_entries[entry].scheduled = 1;                                         \
    g_ss_orders[rank_slot].done = 1;                                           \
    g_ss_orders[rank_slot].cycle = cycle_number;                               \
    issue_order++

#if !defined(_MSC_VER)
    // Every read follows a store, which a compiler can't see.
    issued_first = 0;
#endif
    issue_order = 0;
    for (rank_slot = 0; rank_slot <= g_pipeline_window_last_index;
         rank_slot++) {
        g_ss_orders[rank_slot].done = 0;
        g_ss_orders[rank_slot].idx = rank_slot;
        g_ss_orders[rank_slot].height = g_ss_entries[rank_slot].height;
        result_pending[rank_slot] = -1;
    }
    sort_array(g_ss_orders, g_pipeline_window_last_index + 1,
               sizeof(shcasm_ss_order), compare_order_entries_by_height);
    for (cycle_number = 0; cycle_number < MOST_CYCLES; cycle_number++) {
        COUNT_CYCLE(result_pending, entry);
        for (rank_slot = 0; rank_slot <= g_pipeline_window_last_index;
             rank_slot++) {
            if (g_ss_orders[rank_slot].done == 0) {
                break;
            }
        }
        if (rank_slot > g_pipeline_window_last_index) {
            break;
        }
        for (rank_slot = 0; rank_slot <= g_pipeline_window_last_index;
             rank_slot++) {
            if (g_ss_orders[rank_slot].done == 0) {
                issued_first = (unsigned char)g_ss_orders[rank_slot].idx;
                CHECK_READY(first_blocked, issued_first);
                if (first_blocked == 0) {
                    ISSUE(issued_first);
                    break;
                }
            }
        }
        for (rank_slot = 0; rank_slot <= g_pipeline_window_last_index;
             rank_slot++) {
            if (g_ss_orders[rank_slot].done == 0) {
                paired = (unsigned char)g_ss_orders[rank_slot].idx;
                CHECK_READY(mate_is_blocked, paired);
                if (mate_is_blocked == 0) {
                    if (check_superscalar_issue_conflict(issued_first,
                                                         paired) == 0) {
                        ISSUE(paired);
                        break;
                    }
                }
            }
        }
    }
    if (g_request->extra_assembler & SHCASM_TRACE_SCHEDULER) {
        dump_superscalar_schedule_table(SHCASM_SS_DUMP_SCHEDULED);
    }
#undef HAS_NOT_ISSUED
#undef CHECK_READY
#undef ISSUE
}

#define CONFLICT 0xff
#define USES_MEMORY_UNIT(group)                                                \
    ((group) >= SHCASM_SS_GROUP_LS && (group) <= SHCASM_SS_GROUP_LAST_STORE)

int SHC_CDECL check_superscalar_issue_conflict(int first, int second)
{
    char first_group;
    char second_group;

    first_group = g_ss_entries[first].exec_group;
    second_group = g_ss_entries[second].exec_group;
    if (first_group == SHCASM_SS_GROUP_CO ||
        second_group == SHCASM_SS_GROUP_CO) {
        return CONFLICT;
    }
    if (first_group == SHCASM_SS_GROUP_EX &&
        second_group == SHCASM_SS_GROUP_EX) {
        return CONFLICT;
    } else if (first_group == SHCASM_SS_GROUP_BR &&
               (second_group == SHCASM_SS_GROUP_BR ||
                second_group == SHCASM_SS_GROUP_CB)) {
        return CONFLICT;
    } else if (first_group == SHCASM_SS_GROUP_CB) {
        return CONFLICT;
    } else if (USES_MEMORY_UNIT(first_group) &&
               USES_MEMORY_UNIT(second_group)) {
        return CONFLICT;
    } else if (first_group == SHCASM_SS_GROUP_FE &&
               second_group == SHCASM_SS_GROUP_FE) {
        return CONFLICT;
    }
    return 0;
}

#else
typedef int shcasm_superscalar_sched_unused;
#endif
