// What the expanders build their sequences with: new operands, entries of
// g_expand_queue, labels from the spool, and literals of the pool.
#ifndef SHCASM_QUEUE_H
#define SHCASM_QUEUE_H

#include "shcasm_expand.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"

// A new operand that has a mode and a register alone.
#define MODE_EA(mode, reg) alloc_ea_operand((mode), (reg), -1, 0, 0)
// Rn, @Rn, and @-R15 and @R15+.
#define REG_EA(reg) MODE_EA(SHC_EA_REG, reg)
#define INDIRECT_EA(reg) MODE_EA(SHC_EA_INDIRECT, reg)
#define PUSH_EA MODE_EA(SHC_EA_PREDEC, SHC_REG_SP)
#define POP_EA MODE_EA(SHC_EA_POSTINC, SHC_REG_SP)
// @(disp,R15) and @(R0,R15).
#define SP_DISP_EA(disp)                                                       \
    alloc_ea_operand(SHC_EA_DISP, SHC_REG_SP, -1, (disp), 0)
#define SP_R0_EA alloc_ea_operand(SHC_EA_INDEXED, SHC_REG_SP, SHC_REG_R0, 0, 0)
// A constant, and a label on its own.
#define CONSTANT_EA(value)                                                     \
    alloc_ea_operand(SHC_EA_IMMEDIATE, -1, -1, (value), 0)
#define LABEL_EA(ref) alloc_ea_operand(SHC_EA_IMMEDIATE, -1, -1, 0, (ref))
// @(disp,PC), for what lies offset bytes past the label of ref.
#define PC_EA(offset, ref)                                                     \
    alloc_ea_operand(SHC_EA_PC_REL, SHC_REG_PC, -1, (offset), (ref))

// Point ref at a new node for label alone.
#define NEW_LABEL_REF(ref, label)                                              \
    do {                                                                       \
        (ref) = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));      \
        (ref)->sym1 = (label);                                                 \
    } while (0)

// The queue's next free entry, and the last one filled.
#define NEXT_ENTRY g_expand_queue[g_expand_write_cnt]
#define LAST_ENTRY g_expand_queue[g_expand_write_cnt - 1]

// Begin the next entry, as opcode with the access size size, at rec's place in
// the source. BEGIN_SITE also marks it for the IOP file with site, from R03
// on. END_ENTRY gives it its operands and adds it to the queue.
#define BEGIN_ENTRY(rec, opcode, size)                                         \
    init_expanded_record(&NEXT_ENTRY, (opcode), (size), 0, 0, 0,               \
                         (rec)->stmt_id, (rec)->file_no, (rec)->line_no)
#define BEGIN_SITE(rec, opcode, size, site)                                    \
    init_expanded_record_ext(&NEXT_ENTRY, (opcode), (size), (site), 0, 0,      \
                             (rec)->stmt_id, (rec)->file_no, (rec)->line_no)
#define END_ENTRY(source, destination)                                         \
    do {                                                                       \
        NEXT_ENTRY.u1.op1 = (source);                                          \
        NEXT_ENTRY.u2.op2 = (destination);                                     \
        g_expand_write_cnt++;                                                  \
    } while (0)

// Queue opcode from source to destination, each a new operand or null. QUEUE
// has the access size SHC_SIZE_LONG.
#define QUEUE_SIZED(rec, opcode, size, source, destination)                    \
    do {                                                                       \
        BEGIN_ENTRY(rec, opcode, size);                                        \
        END_ENTRY(source, destination);                                        \
    } while (0)
#define QUEUE(rec, opcode, source, destination)                                \
    QUEUE_SIZED(rec, opcode, SHC_SIZE_LONG, source, destination)
#define QUEUE_SITE(rec, opcode, size, site, source, destination)               \
    do {                                                                       \
        BEGIN_SITE(rec, opcode, size, site);                                   \
        END_ENTRY(source, destination);                                        \
    } while (0)

// Put a NOP after the entry begun last, which has its operands, and leave the
// NOP as the entry to end. The schedulers move nothing across either.
#define FOLLOW_WITH_NOP(rec)                                                   \
    do {                                                                       \
        NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;                           \
        g_expand_write_cnt++;                                                  \
        BEGIN_ENTRY(rec, SHC_OP_NOP, SHC_SIZE_LONG);                           \
        NEXT_ENTRY.u1.op1 = 0;                                                 \
        NEXT_ENTRY.u2.op2 = 0;                                                 \
        NEXT_ENTRY.flags |= SHCASM_SCHEDULE_BARRIER;                           \
    } while (0)

// Mark rec, a label that layout made, for the IOP file from R04 on.
#if SHC_RELEASE >= 5104
#define MARK_ADDED_LABEL(rec) ((rec).iop_flags[0] |= SHCASM_IOP_ADDED_LABEL)
#else
#define MARK_ADDED_LABEL(rec) ((void)0)
#endif

// Queue the definition of label. END_LABEL ends an entry that has the opcode
// and any mark already.
#define END_LABEL(rec, label)                                                  \
    do {                                                                       \
        NEXT_ENTRY.stmt_id = (rec)->stmt_id;                                   \
        NEXT_ENTRY.file_no = (rec)->file_no;                                   \
        NEXT_ENTRY.line_no = (rec)->line_no;                                   \
        NEXT_ENTRY.u1.label_id = (label);                                      \
        g_expand_write_cnt++;                                                  \
    } while (0)
#define QUEUE_LABEL(rec, label)                                                \
    do {                                                                       \
        NEXT_ENTRY.opcode = SHC_OP_LABEL;                                      \
        END_LABEL(rec, label);                                                 \
    } while (0)

// Read a label's number from the spool into *label. It comes high byte first.
// bytes is a char[2] to read it through.
#define READ_SPOOLED_LABEL(bytes, label)                                       \
    do {                                                                       \
        (bytes)[0] = (char)read_spool_byte();                                  \
        (bytes)[1] = (char)read_spool_byte();                                  \
        store_u16_big_endian((bytes), (label));                                \
    } while (0)

// Before the pool's first literal, read the pool's label from the spool.
#define READ_POOL_LABEL(bytes)                                                 \
    do {                                                                       \
        if (g_word_literal_table.count == 0 &&                                 \
            g_long_literal_table.count == 0) {                                 \
            READ_SPOOLED_LABEL(bytes, &g_literal_pool_label);                  \
        }                                                                      \
    } while (0)

// Enter value + labels in table unless it is there.
#define ENTER_LITERAL(table, value, labels, mode)                              \
    do {                                                                       \
        if (find_pool_literal((table), (value),                                \
                              labels SHCASM_LITERAL_MODE(mode)) == 0) {        \
            add_pool_literal((table), (value),                                 \
                             labels SHCASM_LITERAL_MODE(mode));                \
        }                                                                      \
    } while (0)

// The bytes from the pool's label to a long literal and to a word literal, by
// its place in its table. Places count from 1. The words follow the label, and
// the longs start at long_pool_addr.
#define LONG_LITERAL_OFFSET(place)                                             \
    (find_symbol_by_id(g_literal_pool_label)->u24.long_pool_addr +             \
     ((place) - 1) * 4 - find_symbol_by_id(g_literal_pool_label)->addr.value)
#define WORD_LITERAL_OFFSET(place) (((place) - 1) * 2)

// End an entry that loads reg from offset bytes past the pool's label.
#define END_POOL_LOAD(ref, offset, reg)                                        \
    do {                                                                       \
        NEW_LABEL_REF(ref, g_literal_pool_label);                              \
        END_ENTRY(PC_EA(offset, ref), REG_EA(reg));                            \
    } while (0)

// Append to g_debug_sp_list a change of R15 that the debug tracker can't read
// from the instruction that makes it. change points at the new node, and last
// walks the list.
#define ADD_SP_CHANGE(change, last, amount)                                    \
    do {                                                                       \
        (change) =                                                             \
            (shcasm_sp_adjustment *)pool_alloc(sizeof(shcasm_sp_adjustment));  \
        (change)->value = (amount);                                            \
        if (g_debug_sp_list == 0) {                                            \
            g_debug_sp_list = (change);                                        \
        } else {                                                               \
            for ((last) = g_debug_sp_list; (last)->next != 0;                  \
                 (last) = (last)->next) {                                      \
            }                                                                  \
            (last)->next = (change);                                           \
        }                                                                      \
    } while (0)

#endif // SHCASM_QUEUE_H
