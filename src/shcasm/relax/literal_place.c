// Place literal pools, as SHCGEN and SHCPEP do. R26's and R28's SHCASM still
// have this function, though nothing in them calls it. R10, R31 and the
// releases after it leave it out.

#include "shcasm_listing.h"
#include "shcasm_literals.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_state.h"

#if SHC_RELEASE < 5031

// MOV.W @(disp,PC) reaches 255 words ahead, and MOV.L 255 longwords. A span of
// code and literals stops REACH_MARGIN bytes short of its nearest limit.
#define WORD_REACH (255 * 2)
#define LONG_REACH (255 * 4)
#define REACH_MARGIN 48

// The BRA and its slot that jump over a pool placed inside the code.
#define BRANCH_AROUND_BYTES 4

// As g_lit_prev_code_bytes, more than any load's reach. The next pool can't
// merge with the previous one.
#define OUT_OF_REACH 1024

#define SPAN_BYTES (g_lit_code_bytes + g_lit_pool_bytes)

// A field of the frame slot that the MOV_LOC rec moves from or to.
#define SLOT_FIELD(rec, field)                                                 \
    (((rec)->flags2 & SHCASM_MOV_LOC_STORE) ? (rec)->u2.op2->field             \
                                            : (rec)->u1.op1->field)

// A pool that reserves nothing writes no .lit byte, and keeps the next close
// from merging.
#define WRITE_KEEP_FLAG_IF_RESERVED()                                          \
    do {                                                                       \
        if (reservation_length != 0) {                                         \
            SHCASM_WRITE_BYTES(lit_fp, &keep_flag, 1);                         \
            g_lit_force_split = 0;                                             \
        } else {                                                               \
            g_lit_force_split = 1;                                             \
        }                                                                      \
    } while (0)

#define CLEAR_TABLES()                                                         \
    (clear_pool_literal_table(&g_word_literal_table),                          \
     clear_pool_literal_table(&g_long_literal_table),                          \
     clear_pool_literal_table(&g_disp_literal_table))

// End the span before rec with a pool of the literals so far. has_word says
// whether the span loads a word.
#define SPLIT_SPAN(has_word)                                                   \
    do {                                                                       \
        g_lit_prev_pool_bytes = g_lit_pool_bytes;                              \
        reservation_length = (short)g_lit_prev_pool_bytes;                     \
        if ((g_request_copy->extra_assembler & SHCASM_CODE_ALIGN32) &&         \
            reservation_length != 0) {                                         \
            reservation_length += SHCASM_POOL_ALIGN32_PAD;                     \
        } else if ((char)g_request_copy->align16 != 0 &&                       \
                   reservation_length != 0) {                                  \
            reservation_length += SHCASM_POOL_ALIGN16_PAD;                     \
        }                                                                      \
        g_lit_prev_code_bytes = g_lit_code_bytes + BRANCH_AROUND_BYTES;        \
        keep_flag = 1;                                                         \
        g_lit_prev_has_word = (has_word);                                      \
        WRITE_KEEP_FLAG_IF_RESERVED();                                         \
        CLEAR_TABLES();                                                        \
        g_lit_pool_bytes = g_lit_code_bytes = 0;                               \
    } while (0)

// An ASM that splits the span counts no code in the new one, and no later pool
// can merge across it.
#define EXCLUDE_ASM()                                                          \
    do {                                                                       \
        if (SHCASM_OPCODE(rec) == SHC_OP_ASM) {                                \
            g_lit_prev_code_bytes = OUT_OF_REACH;                              \
            code_size = 0;                                                     \
        }                                                                      \
    } while (0)

short SHC_CDECL decide_literal_pool_placement(shcasm_inst_record *rec,
                                              shc_file *lit_fp)
{
    shcasm_label_ref *address;
    char keep_flag;
    int precision_bits;
    int stack_address;
    int literal_length;
    shcasm_ea_operand *new_operand;
    int code_size;
    short reservation_length;
    int frame_distance;

    reservation_length = 0;
    new_operand = 0;
    literal_length = 0;
    code_size = 0;
    // These records add no code to the span here.
    if (SHCASM_OPCODE(rec) != SHC_OP_CASEJMP &&
        SHCASM_OPCODE(rec) != SHC_OP_CTBL &&
        SHCASM_OPCODE(rec) != SHC_OP_PROGRAM &&
        SHCASM_OPCODE(rec) != SHC_OP_CENT &&
        (SHCASM_OPCODE(rec) != SHC_OP_ASM || rec->u2.inline_size != 0)) {
        code_size = compute_record_code_size(rec);
        // Count rec's new literals, and leave the tables as they are until it
        // is clear which span takes them.
        switch (SHCASM_OPCODE(rec)) {
#include "literal_requirements.inc"
        case SHCASM_OP_R10_DUMMY: // R10's opcode keeps a case of its own.
            break;
        }
        if (SHCASM_OPCODE(rec) == SHC_OP_RTS ||
            SHCASM_OPCODE(rec) == SHC_OP_RTE ||
            SHCASM_OPCODE(rec) == SHC_OP_BRA ||
            SHCASM_OPCODE(rec) == SHC_OP_JUMP ||
            SHCASM_OPCODE(rec) == SHC_OP_JMP ||
            SHCASM_OPCODE(rec) == SHC_OP_EXIT ||
            SHCASM_OPCODE(rec) == SHC_OP_RETURN) {
            if (g_request_copy->extra_assembler & SHCASM_CODE_ALIGN32) {
                literal_length += SHCASM_POOL_ALIGN32_PAD;
            } else if ((char)g_request_copy->align16 != 0) {
                literal_length += SHCASM_POOL_ALIGN16_PAD;
            }
            if (SPAN_BYTES + code_size + literal_length +
                        g_lit_prev_code_bytes + g_lit_prev_pool_bytes >
                    ((g_lit_prev_has_word == 1 || g_lit_curr_has_word == 1)
                         ? WORD_REACH
                         : LONG_REACH) -
                        REACH_MARGIN ||
                g_lit_force_split == 1) {
                g_lit_prev_pool_bytes = g_lit_pool_bytes + literal_length;
                reservation_length = (short)g_lit_prev_pool_bytes;
                g_lit_prev_code_bytes = g_lit_code_bytes + code_size;
                keep_flag = 1;
                if (g_word_literal_table.head != 0 ||
                    g_lit_curr_has_word == 1) {
                    g_lit_prev_has_word = 1;
                } else {
                    g_lit_prev_has_word = 0;
                }
                g_lit_force_split = 0;
            } else {
                g_lit_prev_pool_bytes += g_lit_pool_bytes + literal_length;
                reservation_length = (short)g_lit_prev_pool_bytes;
                g_lit_prev_code_bytes += g_lit_code_bytes + code_size;
                keep_flag = 0;
                if (g_word_literal_table.head != 0 ||
                    g_lit_curr_has_word == 1) {
                    g_lit_prev_has_word = 1;
                }
            }
            SHCASM_WRITE_BYTES(lit_fp, &keep_flag, 1);
            CLEAR_TABLES();
            literal_length = code_size = 0;
            g_lit_pool_bytes = g_lit_code_bytes = 0;
            g_lit_curr_has_word = 0;
        } else if (g_word_literal_table.head != 0 || g_lit_curr_has_word == 1) {
            if (SPAN_BYTES + code_size + literal_length >
                WORD_REACH - REACH_MARGIN) {
                SPLIT_SPAN(1);
                g_lit_curr_has_word = 0;
                EXCLUDE_ASM();
            }
        } else {
            if (SPAN_BYTES + code_size + literal_length >
                LONG_REACH - REACH_MARGIN) {
                SPLIT_SPAN(0);
                EXCLUDE_ASM();
            }
        }

        // Enter rec's literals, and count them again: a split has emptied the
        // tables since. A record that closed the span needs nothing here.
        switch (SHCASM_OPCODE(rec)) {
#define COMMIT_LITERALS
#include "literal_requirements.inc"
#undef COMMIT_LITERALS
        default:
            break;
        }
        if (new_operand != 0) {
            if (SHCASM_OPCODE(rec) == SHC_OP_MOV_LOC ||
                SHCASM_OPCODE(rec) == SHC_OP_MOVA_LC) {
                add_pool_literal(&g_disp_literal_table, new_operand->offset,
                                 new_operand->labels);
            } else if (literal_length == 2) {
                add_pool_literal(&g_word_literal_table, new_operand->offset,
                                 new_operand->labels);
            } else {
                add_pool_literal(&g_long_literal_table, new_operand->offset,
                                 new_operand->labels);
            }
        }
    } else if (SHCASM_OPCODE(rec) == SHC_OP_CASEJMP ||
               SHCASM_OPCODE(rec) == SHC_OP_ASM) {
        if (SHCASM_OPCODE(rec) == SHC_OP_ASM && SPAN_BYTES != 0) {
            if (SPAN_BYTES + code_size + literal_length +
                    g_lit_prev_code_bytes + g_lit_prev_pool_bytes >
                (g_lit_prev_has_word == 1 ? WORD_REACH : LONG_REACH) -
                    REACH_MARGIN) {
                reservation_length = (short)g_lit_pool_bytes;
                keep_flag = 1;
            } else {
                reservation_length =
                    (short)(g_lit_pool_bytes + g_lit_prev_pool_bytes);
                keep_flag = 0;
            }
            WRITE_KEEP_FLAG_IF_RESERVED();
        }
        if (SHCASM_OPCODE(rec) == SHC_OP_CASEJMP) {
            reservation_length = SHCASM_SWITCH_POOL_BYTES;
        }
        CLEAR_TABLES();
        if (g_lit_pool_bytes + g_lit_prev_pool_bytes != 0) {
            g_lit_prev_code_bytes = OUT_OF_REACH;
        } else if (g_lit_prev_code_bytes < OUT_OF_REACH) {
            g_lit_prev_code_bytes = 0;
        }
        g_lit_prev_pool_bytes = 0;
        g_lit_pool_bytes = g_lit_code_bytes = 0;
        g_lit_curr_has_word = 0;
        g_lit_prev_has_word = 0;
    } else if (SHCASM_OPCODE(rec) == SHC_OP_PROGRAM) {
        // PROGRAM selects the code section, and no pool merges across it.
        g_lit_prev_code_bytes = OUT_OF_REACH;
    }
    g_lit_pool_bytes += literal_length;
    g_lit_code_bytes += code_size;
    return (short)(reservation_length != 0
                       ? reservation_length + SHCASM_LONG_ALIGN_PAD
                       : 0);
}

#endif // SHC_RELEASE < 5031
