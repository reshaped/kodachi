// The body of decide_literal_pool_placement for a record that counts code. Two
// switches read rec's literals. The first counts in literal_bytes those the
// tables lack. A transfer or a split may then end the segment, which empties
// the tables. The second, literal_operand_cases.inc under POOL_INSERT, looks
// them up again. That switch adds to the tables those they lack, PIC literals
// aside.
#if defined(SHC_SF3)
code_bytes = shcgen_pool_record_size(rec, (short)compute_record_code_size(rec));
#else
code_bytes = (short)compute_record_code_size(rec);
#endif
// From R28, VC4 switches on opcode, as decide_literal_pool_placement's locals
// say.
#if SHC_VC4 && SHC_RELEASE >= 5028
opcode = rec->op;
switch (opcode) {
#else
op = rec->op;
switch (op) {
#endif
// ENTER counts eight bytes of literals, which cover the four an EXIT
// or RETURN counts. Neither counts them while s_pool_after_enter marks
// an ENTER.
case SHC_OP_ENTER:
    literal_bytes = 8;
    s_pool_after_enter = 1;
    s_pool_after_exit = 0;
    break;
case SHC_OP_EXIT:
    if (s_pool_after_enter != 1) {
        literal_bytes = 4;
    }
    s_pool_after_exit = 1;
    s_pool_after_enter = 0;
    break;
case SHC_OP_RETURN:
    if (s_pool_after_enter != 1) {
        literal_bytes = 4;
    }
    if (FIND_LITERAL(&s_long_literal_table, rec->first.operand->disp,
                     rec->first.operand->labels) == 0) {
        literal_bytes += 4;
    }
    s_pool_after_exit = 1;
    break;
#include "literal_operand_cases.inc"
}

// A transfer ends the segment, rec's code and literals included, with room
// for SHCASM's alignment padding. The pool merges the previous pool while
// all stay in reach, unless s_pool_flush_pending is set. The pool's .lit
// byte goes out even when the pool is empty. Any other record splits the
// segment, by literal_flush.inc, where it would carry the segment out of
// reach.
if (rec->op == SHC_OP_RTS || rec->op == SHC_OP_RTE || rec->op == SHC_OP_BRA ||
    rec->op == SHC_OP_JUMP || rec->op == SHC_OP_JMP || rec->op == SHC_OP_EXIT ||
    rec->op == SHC_OP_RETURN) {
#if SHC_RELEASE != 5010
    if ((SHCGEN_ASM_FLAGS_HI(g_stage_request) & SHCGEN_ASM_ALIGN32) != 0) {
        literal_bytes += POOL_ALIGN32_PAD;
    } else
#endif
        if (g_stage_request->align16 != 0) {
        literal_bytes += POOL_ALIGN16_PAD;
    }
    if (s_pool_carried_has_word == 1 || s_pool_segment_has_word == 1) {
        limit = POOL_WORD_REACH;
    } else {
        limit = POOL_LONG_REACH;
    }
    if (s_pool_carried_literal_bytes + s_pool_carried_code_bytes +
                s_pool_pending_literal_bytes + s_pool_code_bytes + code_bytes +
                literal_bytes >
            limit - POOL_MARGIN ||
        s_pool_flush_pending == 1) {
        s_pool_carried_literal_bytes =
            s_pool_pending_literal_bytes + literal_bytes;
        pool_bytes = (short)s_pool_carried_literal_bytes;
        s_pool_carried_code_bytes = s_pool_code_bytes + code_bytes;
        flush_previous = 1;
        if (!SEGMENT_NEEDS_WORD_REACH()) {
            s_pool_carried_has_word = 0;
        } else {
            s_pool_carried_has_word = 1;
        }
        s_pool_flush_pending = 0;
    } else {
        s_pool_carried_literal_bytes = s_pool_carried_literal_bytes +
                                       s_pool_pending_literal_bytes +
                                       literal_bytes;
        pool_bytes = (short)s_pool_carried_literal_bytes;
        s_pool_carried_code_bytes =
            s_pool_carried_code_bytes + s_pool_code_bytes + code_bytes;
        flush_previous = 0;
        if (SEGMENT_NEEDS_WORD_REACH()) {
            s_pool_carried_has_word = 1;
        }
    }
    if (write_file_bytes(lit_out, &flush_previous, 1) == -1) {
        report_compiler_message(0, 0, SHCGEN_MSG_WRITE_FAILED, 0, 0);
    }
    clear_pool_literal_table(&s_word_literal_table);
    clear_pool_literal_table(&s_long_literal_table);
    clear_pool_literal_table(&s_frame_offset_literal_table);
    literal_bytes = 0;
    code_bytes = 0;
    s_pool_code_bytes = 0;
    s_pool_pending_literal_bytes = 0;
    s_pool_segment_has_word = 0;
    s_pool_after_enter = 0;
    s_pool_after_exit = 0;
} else if (SEGMENT_NEEDS_WORD_REACH()) {
    if (s_pool_code_bytes + s_pool_pending_literal_bytes + code_bytes +
            literal_bytes >
        POOL_WORD_LIMIT) {
#define POOL_HAS_WORD
#include "literal_flush.inc"
#undef POOL_HAS_WORD
    }
} else if (s_pool_code_bytes + s_pool_pending_literal_bytes + code_bytes +
               literal_bytes >
           POOL_LONG_LIMIT) {
#include "literal_flush.inc"
}

op = rec->op;
switch (op) {
#define POOL_INSERT
#include "literal_operand_cases.inc"
#undef POOL_INSERT
}
if (pending_ea != 0) {
    if (rec->op == SHC_OP_MOV_LOC || rec->op == SHC_OP_MOVA_LC) {
        ADD_LITERAL(&s_frame_offset_literal_table, pending_ea->disp,
                    pending_ea->labels);
    } else if (literal_bytes == 2) {
        ADD_LITERAL(&s_word_literal_table, pending_ea->disp,
                    pending_ea->labels);
    } else {
        ADD_LITERAL(&s_long_literal_table, pending_ea->disp,
                    pending_ea->labels);
    }
}
