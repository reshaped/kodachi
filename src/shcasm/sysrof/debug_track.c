// The debug tracker, which the emitter calls with each record it has assembled.
// shcasm_debug.h says what it spools for debug_info.c.

#include "shcasm_crt.h"
#include "shcasm_emit.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

// VC4.1 needs g_request and g_aux_record_table, which shcasm_state.h declares,
// before this header's globals.
#include "shcasm_debug.h"

#define IS_LABEL(rec)                                                          \
    (SHCASM_OPCODE(rec) >= SHC_OP_LABEL && SHCASM_OPCODE(rec) <= SHC_OP_FLABEL)

// The serial of the statement a record's code comes from, or 0. From the cast,
// VC4.1 in R10 and R32 to R03 loads it into ECX and not EAX.
#if SHC_VC4
#define STATEMENT_ID(rec) (*(const unsigned int *)&(rec)->stmt_id)
#else
#define STATEMENT_ID(rec) ((unsigned int)(rec)->stmt_id)
#endif

// Whether an operand is the register with this number itself.
#define IS_REGISTER(op, number)                                                \
    (SHCASM_EA_MODE(op) == SHC_EA_REG && (op)->reg == (number))

void SHC_CDECL init_debug_state(void)
{
    g_dbg_line_entry_count = 0;
    g_debug_scope_depth = 0;
    g_debug_scope_stack[g_debug_scope_depth] =
        (shcasm_dbg_scope *)pool_alloc(sizeof(shcasm_dbg_scope));
    g_debug_scope_depth++;
    g_debug_scope_stack[g_debug_scope_depth] =
        (shcasm_dbg_scope *)pool_alloc(sizeof(shcasm_dbg_scope));
    g_debug_scope_stack[g_debug_scope_depth - 1]->child =
        g_debug_scope_stack[g_debug_scope_depth];
    g_debug_scope_stack[g_debug_scope_depth]->start_addr = 0;
    if (g_request->optimize != 0) {
        SHCASM_OPEN_STREAM(g_dbg_reg_stream,
                           stock_fopen(g_request->reg_path, g_str_rb_dbg_opt));
    }
    SHCASM_OPEN_STREAM(g_dbg_line_stream, open_temp_file());
    SHCASM_OPEN_STREAM(g_dbg_prolog_stream, open_temp_file());
    SHCASM_OPEN_STREAM(g_dbg_live_stream, open_temp_file());
}

void SHC_CDECL update_debug_record_state(const shcasm_inst_record *rec)
{
    shcasm_dt_live_ref *added;
    char record[SHCASM_PROLOG_ENTRY_BYTES];
    int start_address;
    shcasm_dt_live_ref *block_ref;
    int previous_offset;
    short aux_number;

    if (IS_LABEL(rec) || g_dbg_prev_opcode == SHC_OP_BF ||
        g_dbg_prev_opcode == SHC_OP_BT) {
        if (IS_LABEL(rec)) {
            if (g_request->optimize != 0 && g_debug_function_label != 0) {
                pop_debug_block_scope(0, commit_debug_live_range_block());
                if (SHCASM_OPCODE(rec) == SHC_OP_FLABEL) {
                    flush_debug_live_range_block();
                    free_debug_live_range_table();
                    pop_debug_block_scope(0, 0);
                    pop_debug_block_scope(0, 0);
                }
            }
            if (SHCASM_OPCODE(rec) == SHC_OP_FLABEL) {
                g_debug_function_label = rec->u1.label_id;
            }
        } else if (g_request->optimize != 0) {
            pop_debug_block_scope(1, commit_debug_live_range_block());
        }
        flush_debug_line_entries(0);
        if (IS_LABEL(rec)) {
            if (SHCASM_OPCODE(rec) == SHC_OP_FLABEL) {
                if (g_request->optimize != 0) {
                    load_debug_live_range_table();
                    push_debug_block_scope(0);
                    push_debug_block_scope(0);
                }
                g_dbg_sp_offset = 0;
            } else {
                previous_offset = g_dbg_sp_offset;
                aux_number =
                    find_symbol_by_id(g_debug_function_label)->aux_index;
                g_dbg_sp_offset = -rec->stack_adj;
                g_dbg_sp_offset -= g_aux_record_table[aux_number].frame_size;
                g_dbg_sp_offset -= count_saved_registers(aux_number) * 4;
                if (!(g_aux_record_table[aux_number].flags &
                      SHC_AUX_NO_PR_SAVE)) {
                    g_dbg_sp_offset -= 4;
                }
                if (g_dbg_sp_offset != previous_offset) {
                    start_address = g_location_counter;
                    store_u32_big_endian(&start_address, record);
                    store_u32_big_endian(&g_dbg_sp_offset,
                                         record + SHCASM_DEBUG_ADDRESS_BYTES);
                    SHCASM_WRITE_BYTES(g_dbg_prolog_stream, record,
                                       SHCASM_PROLOG_ENTRY_BYTES);
                    g_aux_record_table[aux_number].prolog_count++;
                }
            }
            if (g_request->optimize != 0) {
                push_debug_block_scope(0);
            }
        } else if (g_request->optimize != 0) {
            push_debug_block_scope(1);
        }
    }
    record_debug_line_entry(rec);
    track_debug_prolog_sp_change(rec);
    // After the first statement, the list runs from the highest serial down.
    if (g_request->optimize != 0 && g_dbg_live_table != 0 &&
        STATEMENT_ID(rec) != 0) {
        if (g_dbg_live_block_refs == 0) {
            added =
                (shcasm_dt_live_ref *)pool_alloc(sizeof(shcasm_dt_live_ref));
            added->stmt_id = STATEMENT_ID(rec);
            added->count++;
            g_dbg_live_block_refs = added;
        } else {
            for (block_ref = g_dbg_live_block_refs; block_ref != 0;
                 block_ref = block_ref->next) {
                if (block_ref->stmt_id == STATEMENT_ID(rec)) {
                    block_ref->count++;
                    break;
                }
                if (block_ref->next == 0 ||
                    block_ref->next->stmt_id < STATEMENT_ID(rec)) {
                    added = (shcasm_dt_live_ref *)pool_alloc(
                        sizeof(shcasm_dt_live_ref));
                    added->stmt_id = STATEMENT_ID(rec);
                    added->count++;
                    added->next = block_ref->next;
                    block_ref->next = added;
                    break;
                }
            }
        }
    }
    if (g_dbg_prev_opcode == SHC_OP_BF_S || g_dbg_prev_opcode == SHC_OP_BT_S) {
        g_dbg_prev_opcode = SHC_OP_BT;
    } else {
        g_dbg_prev_opcode = (unsigned char)rec->opcode;
    }
}

void SHC_CDECL push_debug_block_scope(int adjust)
{
    shcasm_dbg_scope **link;

    if (g_debug_scope_stack[g_debug_scope_depth]->child != 0) {
        g_dbg_saved_scope = g_debug_scope_stack[g_debug_scope_depth + 1];
        g_debug_scope_depth++;
        link = &g_debug_scope_stack[g_debug_scope_depth]->sibling;
    } else {
        g_dbg_saved_scope = 0;
        link = &g_debug_scope_stack[g_debug_scope_depth]->child;
        g_debug_scope_depth++;
    }
    *link = (shcasm_dbg_scope *)pool_alloc(sizeof(shcasm_dbg_scope));
    g_debug_scope_stack[g_debug_scope_depth] = *link;
    if (adjust != 0) {
        g_debug_scope_stack[g_debug_scope_depth]->start_addr =
            g_location_counter - 2;
    } else {
        g_debug_scope_stack[g_debug_scope_depth]->start_addr =
            g_location_counter;
    }
}

void SHC_CDECL pop_debug_block_scope(int adjust, int merge_prev)
{
    if (merge_prev != 0 && g_dbg_saved_scope != 0) {
        g_debug_scope_stack[g_debug_scope_depth] = g_dbg_saved_scope;
        // VC6 builds R04 to R13 only where the free reads g_dbg_saved_scope,
        // which it still has in EAX. VC4 builds the rest only from the stack's
        // slot, which holds the same scope.
#if SHC_VC6
        pool_free(g_dbg_saved_scope->sibling, sizeof(shcasm_dbg_scope));
#else
        pool_free(g_debug_scope_stack[g_debug_scope_depth]->sibling,
                  sizeof(shcasm_dbg_scope));
#endif
        g_debug_scope_stack[g_debug_scope_depth]->sibling = 0;
    }
    if (adjust != 0) {
        g_debug_scope_stack[g_debug_scope_depth]->end_addr =
            g_location_counter - 2;
    } else if (g_request->optimize != 0 &&
               (find_symbol_by_id(g_debug_function_label)->section_num !=
                    g_section_numbers[SHCASM_CODE] ||
                g_location_counter == 0)) {
        g_debug_scope_stack[g_debug_scope_depth]->end_addr =
            SHCASM_SECTION_OBJ(
                find_section_by_id(
                    g_request,
                    find_symbol_by_id(g_debug_function_label)->section.id))
                ->loc[SHCASM_CODE];
    } else {
        g_debug_scope_stack[g_debug_scope_depth]->end_addr = g_location_counter;
    }
    g_debug_scope_depth--;
}

#define READ_REG_FIELD(field)                                                  \
    SHCASM_READ_BYTES(g_dbg_reg_stream, &(field), (int)sizeof(field))

// Give statement the id_total symbols in live_symbols, each in
// shared_register, unless it has that register already.
#define ADD_LIVE_SYMBOLS()                                                     \
    {                                                                          \
        for (symbol_node = g_dbg_live_table[statement];                        \
             symbol_node != 0 && symbol_node->logical_reg != shared_register;  \
             symbol_node = symbol_node->next) {                                \
        }                                                                      \
        if (symbol_node == 0) {                                                \
            for (at = 0; at < id_total; at++) {                                \
                symbol_node = pool_alloc(sizeof *symbol_node);                 \
                symbol_node->sym_id = live_symbols[at];                        \
                symbol_node->logical_reg = shared_register;                    \
                symbol_node->next = g_dbg_live_table[statement];               \
                g_dbg_live_table[statement] = symbol_node;                     \
            }                                                                  \
        }                                                                      \
    }

void SHC_CDECL load_debug_live_range_table(void)
{
    short other_symbol_id;
    short skip_word;
    char type_flags;
    int live_stmt_from;
    short id_total;
    short at;
    int serial_count;
    short shared_register;
    int live_stmt_through;
    short func_id;
    short ranges_left;
    int statement;
    shcasm_dt_live_node *symbol_node;
    // Unused. It takes its place in R26's and R28's stack frames.
    int unread_int;
    short *live_symbols;

    (void)sizeof unread_int;
#if !defined(_MSC_VER)
    // Every read follows a store, but a host compiler can't prove it.
    live_symbols = 0;
#endif
    // A function starts with its number and two flags. A logical register
    // follows with the register it was assigned, its type, its symbols and its
    // ranges of statements, both ends included. A register of 0 ends the list,
    // and the function's number follows again.
    for (;;) {
        READ_REG_FIELD(func_id);
        READ_REG_FIELD(skip_word);
        if (func_id == g_debug_function_label - SHCASM_LAST_RUNTIME_SYMBOL) {
            break;
        }
        for (;;) {
            READ_REG_FIELD(shared_register);
            if (shared_register == 0) {
                break;
            }
            READ_REG_FIELD(skip_word);
            READ_REG_FIELD(type_flags);
            READ_REG_FIELD(id_total);
            for (at = 0; at < id_total; at++) {
                READ_REG_FIELD(other_symbol_id);
            }
            READ_REG_FIELD(ranges_left);
            while (ranges_left--) {
                READ_REG_FIELD(live_stmt_from);
                READ_REG_FIELD(live_stmt_through);
            }
        }
        READ_REG_FIELD(skip_word);
    }
    for (;;) {
        READ_REG_FIELD(shared_register);
        if (shared_register == 0) {
            break;
        }
        READ_REG_FIELD(skip_word);
        READ_REG_FIELD(type_flags);
        READ_REG_FIELD(id_total);
        if (id_total != 0) {
            live_symbols = stock_calloc(1, id_total * 2);
            if (live_symbols == 0) {
                report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,
                                              0);
            }
        }
        for (at = 0; at < id_total; at++) {
            READ_REG_FIELD(live_symbols[at]);
        }
        READ_REG_FIELD(ranges_left);
        serial_count =
            g_aux_record_table[find_symbol_by_id(g_debug_function_label)
                                   ->aux_index]
                .end_serial;
        if (g_dbg_live_table == 0 && id_total != 0 && serial_count != 0) {
            g_dbg_live_table =
                stock_calloc(1, (unsigned int)(serial_count + 1) *
                                    (unsigned int)sizeof *g_dbg_live_table);
            if (g_dbg_live_table == 0) {
                report_message_at_source_line(0, 0, SHC_MSG_MEMORY_OVERFLOW, 0,
                                              0);
            }
        }
        if (ranges_left == 0 && id_total != 0 && serial_count != 0) {
            for (statement = 1; statement <= serial_count; statement++) {
                ADD_LIVE_SYMBOLS();
            }
        } else {
            while (ranges_left--) {
                READ_REG_FIELD(live_stmt_from);
                READ_REG_FIELD(live_stmt_through);
                if (id_total != 0) {
                    for (statement = live_stmt_from;
                         statement <= live_stmt_through; statement++) {
                        ADD_LIVE_SYMBOLS();
                    }
                }
            }
        }
        if (id_total != 0) {
            stock_free(live_symbols);
        }
    }
    READ_REG_FIELD(skip_word);
}

void SHC_CDECL free_debug_live_range_table(void)
{
    shcasm_dt_live_node *list_node;
    unsigned int stmt_no;
    shcasm_dt_live_node *next_node;

    if (g_dbg_live_table != 0) {
        for (stmt_no = 1;
             stmt_no <=
             (unsigned int)g_aux_record_table
                 [find_symbol_by_id(g_debug_function_label)->aux_index]
                     .end_serial;
             stmt_no++) {
            for (list_node = g_dbg_live_table[stmt_no]; list_node != 0;
                 list_node = next_node) {
                next_node = list_node->next;
                pool_free(list_node, sizeof(shcasm_dt_live_node));
            }
        }
        stock_free(g_dbg_live_table);
        g_dbg_live_table = 0;
    }
}

// Append a symbol and register to the live stream, then mark the run's end.
#define SPOOL_LIVE_NODE(node, bytes)                                           \
    {                                                                          \
        (bytes)[0] = ((char *)&(node)->sym_id)[0];                             \
        (bytes)[1] = ((char *)&(node)->sym_id)[1];                             \
        (bytes)[2] = ((char *)&(node)->logical_reg)[0];                        \
        (bytes)[3] = ((char *)&(node)->logical_reg)[1];                        \
        SHCASM_WRITE_BYTES(g_dbg_live_stream, bytes, 4);                       \
    }
#define SPOOL_RUN_END(end_mark, bytes)                                         \
    {                                                                          \
        (end_mark) = -1;                                                       \
        (bytes)[0] = ((char *)&(end_mark))[0];                                 \
        (bytes)[1] = ((char *)&(end_mark))[1];                                 \
        SHCASM_WRITE_BYTES(g_dbg_live_stream, bytes, 2);                       \
    }

// In R32, which also builds R01's, VC4.1 keeps live_item in EBX and
// register_vote in EBP only where live_item is declared first and the search
// for a conflict runs on scan.
#define LIVE_ITEM_FIRST                                                        \
    (SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032))
#if LIVE_ITEM_FIRST
#define CONFLICT_NODE scan
#else
#define CONFLICT_NODE live_item
#endif

int SHC_CDECL commit_debug_live_range_block(void)
{
#if LIVE_ITEM_FIRST
    shcasm_dt_live_node *live_item;
#endif
    shcasm_dt_live_ref *next_ref;
    shcasm_dt_live_merge *register_vote;
    shcasm_dt_live_merge *vote_tally;
    shcasm_dt_live_merge *this_votes;
    shcasm_dt_live_ref *block_ref;
    char run_fields[4];
    shcasm_dt_live_merge *following_votes;
    shcasm_dt_live_merge *leader_votes;
#if !LIVE_ITEM_FIRST
    shcasm_dt_live_node *live_item;
#endif
    shcasm_dt_live_node *scan;
    shcasm_dt_live_merge *other_reg;
    shcasm_dt_live_merge *counted_vote;
    int extends;
    short end_mark;
    shcasm_dt_live_node *rest_live;

    extends = 0;
    // Count the block's instructions for each symbol live at them, by the
    // register it is in there. Symbols that share a register each count.
    for (block_ref = g_dbg_live_block_refs; block_ref != 0;
         block_ref = next_ref) {
        next_ref = block_ref->next;
        for (live_item = g_dbg_live_table[block_ref->stmt_id]; live_item != 0;
             live_item = live_item->next) {
            // From the plain loops VC6, in R04 to R13, puts the walk along alt
            // after the code that adds a symbol. The original has it before.
#if SHC_VC6
            register_vote = g_dbg_live_merge_list;
            while (register_vote != 0) {
                if (register_vote->sym_id == live_item->sym_id) {
                    do {
                        if (register_vote->logical_reg ==
                            live_item->logical_reg) {
                            goto found;
                        }
                        vote_tally = register_vote->alt;
                        if (vote_tally == 0) {
                            vote_tally = (shcasm_dt_live_merge *)pool_alloc(
                                sizeof(shcasm_dt_live_merge));
                            vote_tally->sym_id = live_item->sym_id;
                            vote_tally->logical_reg = live_item->logical_reg;
                            register_vote->alt = vote_tally;
                            register_vote = vote_tally;
                            goto found;
                        }
                        register_vote = vote_tally;
                    } while (register_vote != 0);
                }
                register_vote = register_vote->next;
            }
#else
            for (register_vote = g_dbg_live_merge_list; register_vote != 0;
                 register_vote = register_vote->next) {
                if (register_vote->sym_id == live_item->sym_id) {
                    for (;;) {
                        if (register_vote->logical_reg ==
                            live_item->logical_reg) {
                            goto found;
                        } else if (register_vote->alt == 0) {
                            vote_tally = (shcasm_dt_live_merge *)pool_alloc(
                                sizeof(shcasm_dt_live_merge));
                            vote_tally->sym_id = live_item->sym_id;
                            vote_tally->logical_reg = live_item->logical_reg;
                            register_vote->alt = vote_tally;
                            register_vote = vote_tally;
                            goto found;
                        }
                        register_vote = register_vote->alt;
                    }
                }
            }
#endif
            vote_tally = (shcasm_dt_live_merge *)pool_alloc(
                sizeof(shcasm_dt_live_merge));
            vote_tally->sym_id = live_item->sym_id;
            vote_tally->logical_reg = live_item->logical_reg;
            if (g_dbg_live_merge_list == 0) {
                g_dbg_live_merge_list = vote_tally;
                register_vote = g_dbg_live_merge_list;
            } else {
                for (register_vote = g_dbg_live_merge_list;
                     register_vote->next != 0;
                     register_vote = register_vote->next) {
                }
                register_vote->next = vote_tally;
                register_vote = vote_tally;
            }
        found:
            register_vote->count =
                (short)(block_ref->count + register_vote->count);
        }
        pool_free(block_ref, sizeof(shcasm_dt_live_ref));
    }
    g_dbg_live_block_refs = 0;

    for (this_votes = g_dbg_live_merge_list; this_votes != 0;
         this_votes = following_votes) {
        following_votes = this_votes->next;
        for (vote_tally = this_votes, leader_votes = vote_tally;
             vote_tally != 0; vote_tally = vote_tally->alt) {
            if (leader_votes->count < vote_tally->count) {
                leader_votes = vote_tally;
            }
        }
        live_item =
            (shcasm_dt_live_node *)pool_alloc(sizeof(shcasm_dt_live_node));
        live_item->sym_id = leader_votes->sym_id;
        live_item->logical_reg = leader_votes->logical_reg;
        live_item->next = g_dbg_live_cur;
        g_dbg_live_cur = live_item;
        for (counted_vote = this_votes; counted_vote != 0;
             counted_vote = other_reg) {
            other_reg = counted_vote->alt;
            pool_free(counted_vote, sizeof(shcasm_dt_live_merge));
        }
    }

    // From the plain loops here and below, VC6 copies g_dbg_live_cur to its
    // register and then tests the copy. R04 to R13 test it first.
#if SHC_VC6
    live_item = g_dbg_live_cur;
    if (g_dbg_live_cur == 0) {
        goto compatible;
    }
    for (; live_item != 0; live_item = live_item->next) {
        rest_live = g_dbg_live_prev;
        if (g_dbg_live_prev != 0) {
            do {
                if (live_item->sym_id == rest_live->sym_id &&
                    live_item->logical_reg != rest_live->logical_reg) {
                    goto conflict;
                }
                rest_live = rest_live->next;
            } while (rest_live != 0);
        }
    }
#else
    for (CONFLICT_NODE = g_dbg_live_cur; CONFLICT_NODE != 0;
         CONFLICT_NODE = CONFLICT_NODE->next) {
        for (rest_live = g_dbg_live_prev; rest_live != 0;
             rest_live = rest_live->next) {
            if (rest_live->sym_id == CONFLICT_NODE->sym_id &&
                rest_live->logical_reg != CONFLICT_NODE->logical_reg) {
                goto conflict;
            }
        }
    }
#endif
conflict:
    if (CONFLICT_NODE == 0) {
#if SHC_VC6
    compatible:
#endif
        if (g_dbg_live_prev != 0) {
            // The search stops at the run's last node without comparing it, so
            // a symbol there joins the run a second time.
#if SHC_VC6
            live_item = g_dbg_live_cur;
            if (g_dbg_live_cur != 0) {
                do {
                    short sym_id;

                    rest_live = live_item->next;
                    scan = g_dbg_live_prev;
                    sym_id = g_dbg_live_prev->sym_id;
                    while (sym_id != live_item->sym_id && scan->next != 0) {
                        scan = scan->next;
                        sym_id = scan->sym_id;
                    }
                    if (scan->next != 0) {
                        pool_free(live_item, sizeof(shcasm_dt_live_node));
                    } else {
                        live_item->next = 0;
                        scan->next = live_item;
                    }
                    live_item = rest_live;
                } while (live_item != 0);
            }
#else
            for (live_item = g_dbg_live_cur; live_item != 0;
                 live_item = rest_live) {
                rest_live = live_item->next;
                for (scan = g_dbg_live_prev;
                     scan->sym_id != live_item->sym_id && scan->next != 0;
                     scan = scan->next) {
                }
                if (scan->next != 0) {
                    pool_free(live_item, sizeof(shcasm_dt_live_node));
                } else {
                    live_item->next = 0;
                    scan->next = live_item;
                }
            }
#endif
        } else {
            g_dbg_live_prev = g_dbg_live_cur;
        }
        extends = 1;
    } else {
        for (live_item = g_dbg_live_prev; live_item != 0;
             live_item = rest_live) {
            rest_live = live_item->next;
            SPOOL_LIVE_NODE(live_item, run_fields);
            pool_free(live_item, sizeof(shcasm_dt_live_node));
        }
        SPOOL_RUN_END(end_mark, run_fields);
        g_dbg_live_prev = g_dbg_live_cur;
    }
    g_dbg_live_cur = 0;
    g_dbg_live_merge_list = 0;
    return extends;
}

void SHC_CDECL flush_debug_live_range_block(void)
{
    shcasm_dt_live_node *node;
    short end_mark;
    shcasm_dt_live_node *next_live;
    char bytes[4];

    if (g_dbg_live_prev != 0) {
        // From the plain loop VC6 pops EDI before it writes the run's end. R04
        // to R13 pop it after the write.
#if SHC_VC6
        node = g_dbg_live_prev;
        do {
            next_live = node->next;
            SPOOL_LIVE_NODE(node, bytes);
            pool_free(node, sizeof(shcasm_dt_live_node));
            node = next_live;
        } while (node != 0);
#else
        for (node = g_dbg_live_prev; node != 0; node = next_live) {
            next_live = node->next;
            SPOOL_LIVE_NODE(node, bytes);
            pool_free(node, sizeof(shcasm_dt_live_node));
        }
#endif
        SPOOL_RUN_END(end_mark, bytes);
        g_dbg_live_prev = 0;
    } else {
        pool_free(g_debug_scope_stack[g_debug_scope_depth]->child,
                  sizeof(shcasm_dbg_scope));
        g_debug_scope_stack[g_debug_scope_depth]->child = 0;
    }
}

#define IS_LINE_OF(entry, rec)                                                 \
    ((entry)->file_no == (rec)->file_no && (entry)->line_no == (rec)->line_no)

// Make entry a new one for rec's source line, covering start up to end.
#define NEW_LINE_SPAN(entry, rec, start, end)                                  \
    {                                                                          \
        (entry) =                                                              \
            (shcasm_dt_line_entry *)pool_alloc(sizeof(shcasm_dt_line_entry));  \
        (entry)->file_no = (rec)->file_no;                                     \
        (entry)->line_no = (rec)->line_no;                                     \
        (entry)->sec_num = g_section_numbers[SHCASM_CODE];                     \
        (entry)->start_addr = (start);                                         \
        (entry)->end_addr = (end);                                             \
    }

// Whether a function's label, rec, starts a line. R10 starts one for line 0
// too.
#if SHC_RELEASE == 5010
#define LABEL_HAS_LINE(rec) 1
#else
#define LABEL_HAS_LINE(rec) ((rec)->line_no != 0)
#endif

// R10's original has no case for an instruction with an empty list, since a
// function's label always leaves the list nonempty. With a line before any
// label it reads through null. The native build keeps the later releases'
// case.
#if SHC_RELEASE == 5010 && defined(_MSC_VER)
#define LIST_CAN_BE_EMPTY 0
#else
#define LIST_CAN_BE_EMPTY 1
#endif

void SHC_CDECL record_debug_line_entry(const shcasm_inst_record *rec)
{
    shcasm_dt_call_site *added_call;
    shcasm_dt_line_entry *last_entry;
    shcasm_dt_line_entry *line_entry;
    shcasm_dt_call_site *last_call;

    if (SHCASM_OPCODE(rec) == SHC_OP_FLABEL) {
        if (LABEL_HAS_LINE(rec) &&
            (g_dbg_line_list == 0 || !IS_LINE_OF(g_dbg_line_list, rec))) {
            NEW_LINE_SPAN(line_entry, rec, g_location_counter,
                          g_location_counter + 2);
            if (g_dbg_line_list == 0) {
                g_dbg_line_list = line_entry;
            } else {
                g_dbg_line_list->next = line_entry;
            }
        }
        return;
    } else if (SHCASM_OPCODE(rec) < SHCASM_OP_FIRST_MACHINE) {
        return;
    } else if (rec->line_no == 0) {
        return;
    }
#if LIST_CAN_BE_EMPTY
    if (g_dbg_line_list == 0) {
        NEW_LINE_SPAN(line_entry, rec, g_location_counter - 2,
                      g_location_counter);
        g_dbg_line_list = line_entry;
    } else
#endif
    {
        for (line_entry = g_dbg_line_list;; line_entry = line_entry->next) {
            if (IS_LINE_OF(line_entry, rec)) {
                line_entry->end_addr = g_location_counter;
                break;
            } else if (line_entry->next == 0) {
                NEW_LINE_SPAN(last_entry, rec,
                              (rec->flags & SHCASM_IN_DELAY_SLOT)
                                  ? g_location_counter - 4
                                  : g_location_counter - 2,
                              g_location_counter);
                line_entry->next = last_entry;
                line_entry = last_entry;
                break;
            }
        }
    }
    if (SHCASM_OPCODE(rec) == SHC_OP_JSR || SHCASM_OPCODE(rec) == SHC_OP_BSR ||
        SHCASM_OPCODE(rec) == SHC_OP_BSRF) {
        line_entry->call_count++;
        added_call =
            (shcasm_dt_call_site *)pool_alloc(sizeof(shcasm_dt_call_site));
        added_call->addr = g_location_counter - 2;
        if (line_entry->calls == 0) {
            line_entry->calls = added_call;
        } else {
            for (last_call = line_entry->calls; last_call->next != 0;
                 last_call = last_call->next) {
            }
            last_call->next = added_call;
        }
    }
}

void SHC_CDECL flush_debug_line_entries(int flush_all)
{
    shcasm_dt_call_site *this_call;
    short zero_based_index;
    shcasm_dt_call_site *next_call;
    char entry_bytes[SHCASM_LINE_ENTRY_BYTES];
    shcasm_dt_line_entry *span;
    shcasm_dt_line_entry *next;

    if (g_dbg_line_list != 0) {
        for (span = g_dbg_line_list;
             flush_all ? (span != 0) : (span->next != 0); span = next) {
            next = span->next;
            // The request numbers its files from 1, and the object file from
            // 0.
            zero_based_index = (short)(span->file_no - 1);
            store_u16_big_endian(&zero_based_index, entry_bytes);
            store_u16_big_endian(&span->line_no, entry_bytes + 2);
            store_u16_big_endian(&span->sec_num, entry_bytes + 4);
            store_u32_big_endian(&span->start_addr, entry_bytes + 6);
            store_u32_big_endian(&span->end_addr, entry_bytes + 10);
            store_u16_big_endian(&span->call_count,
                                 entry_bytes + SHCASM_LINE_CALL_COUNT_OFFSET);
            SHCASM_WRITE_BYTES(g_dbg_line_stream, entry_bytes,
                               SHCASM_LINE_ENTRY_BYTES);
            for (this_call = span->calls; this_call != 0;
                 this_call = next_call) {
                next_call = this_call->next;
                store_u32_big_endian(&this_call->addr, entry_bytes);
                SHCASM_WRITE_BYTES(g_dbg_line_stream, entry_bytes,
                                   SHCASM_DEBUG_ADDRESS_BYTES);
                pool_free(this_call, sizeof(shcasm_dt_call_site));
            }
            pool_free(span, sizeof(shcasm_dt_line_entry));
            if (g_dbg_line_entry_count == 0xffff) {
                report_message_at_source_line(
                    0, 0, SHCASM_MSG_TOO_MANY_LINE_ENTRIES, 0, 0);
            }
            g_dbg_line_entry_count++;
        }
        g_dbg_line_list = span;
    }
}

// Take the first value off g_debug_sp_list, once it has been used.
#define DROP_QUEUED_ADJUSTMENT()                                               \
    {                                                                          \
        queued = g_debug_sp_list;                                              \
        g_debug_sp_list = g_debug_sp_list->next;                               \
        pool_free(queued, sizeof(shcasm_sp_adjustment));                       \
    }

void SHC_CDECL track_debug_prolog_sp_change(const shcasm_inst_record *rec)
{
    char prolog_entry[SHCASM_PROLOG_ENTRY_BYTES];
    int code_address;
    short func_index;
    int offset_change;
    shcasm_sp_adjustment *queued;

    if (SHCASM_OPCODE(rec) < SHCASM_OP_FIRST_MACHINE) {
        return;
    }
    func_index = find_symbol_by_id(g_debug_function_label)->aux_index;
    offset_change = 0;
    if (SHCASM_SWITCHES_STACK(g_aux_record_table[func_index]) &&
        g_aux_record_table[func_index].prolog_count == 0) {
        if (SHCASM_OPCODE(rec) == SHC_OP_MOV &&
            IS_REGISTER(rec->u1.op1, SHC_REG_R0) &&
            IS_REGISTER(rec->u2.op2, SHC_REG_SP)) {
            code_address = g_location_counter;
            store_u32_big_endian(&code_address, prolog_entry);
            SHCASM_WRITE_BYTES(g_dbg_prolog_stream, prolog_entry,
                               SHCASM_DEBUG_ADDRESS_BYTES);
            g_aux_record_table[func_index].prolog_count++;
        } else {
            return;
        }
    } else if (SHCASM_OPCODE(rec) == SHC_OP_ADD) {
        if (IS_REGISTER(rec->u2.op2, SHC_REG_SP)) {
            if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_IMMEDIATE) {
                offset_change += rec->u1.op1->offset;
            } else if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_REG) {
                offset_change += g_debug_sp_list->value;
                DROP_QUEUED_ADJUSTMENT();
            }
        }
    } else if (SHCASM_OPCODE(rec) == SHC_OP_SUB) {
        if (IS_REGISTER(rec->u2.op2, SHC_REG_SP)) {
            if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_IMMEDIATE) {
                offset_change -= rec->u1.op1->offset;
            } else if (SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_REG) {
                offset_change -= g_debug_sp_list->value;
                DROP_QUEUED_ADJUSTMENT();
            }
        }
    } else if ((SHCASM_OPCODE(rec) == SHC_OP_JSR ||
                SHCASM_OPCODE(rec) == SHC_OP_BSRF) &&
               (rec->flags & SHCASM_CALL_ADJUSTS_SP)) {
        offset_change -= g_debug_sp_list->value;
        DROP_QUEUED_ADJUSTMENT();
    }
    if (rec->u1.op1 != 0 && SHCASM_EA_MODE(rec->u1.op1) == SHC_EA_POSTINC &&
        rec->u1.op1->reg == SHC_REG_SP) {
        offset_change += 4;
    } else if (rec->u2.op2 != 0 &&
               SHCASM_EA_MODE(rec->u2.op2) == SHC_EA_PREDEC &&
               rec->u2.op2->reg == SHC_REG_SP) {
        offset_change -= 4;
    }
    if (offset_change != 0) {
        code_address = g_location_counter;
        store_u32_big_endian(&code_address, prolog_entry);
        g_dbg_sp_offset += offset_change;
        if (g_dbg_sp_offset <= 0) {
            store_u32_big_endian(&g_dbg_sp_offset,
                                 prolog_entry + SHCASM_DEBUG_ADDRESS_BYTES);
            SHCASM_WRITE_BYTES(g_dbg_prolog_stream, prolog_entry,
                               SHCASM_PROLOG_ENTRY_BYTES);
            g_aux_record_table[func_index].prolog_count++;
        }
    }
}

void SHC_CDECL track_line_directive(const shcasm_inst_record *rec)
{
    if (IS_LABEL(rec) || g_dbg_prev_directive_opcode == SHC_OP_BF ||
        g_dbg_prev_directive_opcode == SHC_OP_BT) {
        flush_line_directives(0);
    }
    record_line_directive_entry(rec);
    if (g_dbg_prev_directive_opcode == SHC_OP_BF_S ||
        g_dbg_prev_directive_opcode == SHC_OP_BT_S) {
        g_dbg_prev_directive_opcode = SHC_OP_BT;
    } else {
        g_dbg_prev_directive_opcode = (unsigned char)rec->opcode;
    }
}

// Make line an entry for rec's source line, and write its directive.
#define NEW_DIRECTIVE_LINE(line, rec)                                          \
    {                                                                          \
        (line) =                                                               \
            (shcasm_dt_line_entry *)pool_alloc(sizeof(shcasm_dt_line_entry));  \
        (line)->file_no = (rec)->file_no;                                      \
        (line)->line_no = (rec)->line_no;                                      \
        emit_line_directive((line)->file_no, (line)->line_no);                 \
    }

void SHC_CDECL record_line_directive_entry(const shcasm_inst_record *rec)
{
    shcasm_dt_line_entry *line;
    shcasm_dt_line_entry *new_line;

    if (SHCASM_OPCODE(rec) == SHC_OP_FLABEL) {
        if (LABEL_HAS_LINE(rec) &&
            (g_dbg_line_list == 0 || !IS_LINE_OF(g_dbg_line_list, rec))) {
            NEW_DIRECTIVE_LINE(line, rec);
            if (g_dbg_line_list == 0) {
                g_dbg_line_list = line;
            } else {
                g_dbg_line_list->next = line;
            }
        }
        return;
    } else if (SHCASM_OPCODE(rec) < SHCASM_OP_FIRST_MACHINE) {
        return;
    } else if (rec->line_no == 0) {
        return;
    }
#if LIST_CAN_BE_EMPTY
    if (g_dbg_line_list == 0) {
        NEW_DIRECTIVE_LINE(line, rec);
        g_dbg_line_list = line;
    } else
#endif
    {
        for (line = g_dbg_line_list;; line = line->next) {
            if (IS_LINE_OF(line, rec)) {
                break;
            } else if (line->next == 0) {
                NEW_DIRECTIVE_LINE(new_line, rec);
                line->next = new_line;
                line = new_line;
                break;
            }
        }
    }
}

void SHC_CDECL flush_line_directives(int flush_all)
{
    shcasm_dt_line_entry *line;
    shcasm_dt_line_entry *next_line;

    if (g_dbg_line_list != 0) {
        for (line = g_dbg_line_list;
             flush_all ? (line != 0) : (line->next != 0); line = next_line) {
            next_line = line->next;
            pool_free(line, sizeof(shcasm_dt_line_entry));
        }
        g_dbg_line_list = line;
    }
}
