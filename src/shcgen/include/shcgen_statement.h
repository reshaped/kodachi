// The statements of a function, from the LINE record that opens one to the
// labels and jumps of its control flow.
//
// Each generator reads its parts from g_ilb_file as it generates them, and
// frees them once their code is out. A part read as null reports
// SHCGEN_MSG_READ_FAILED, which ends the run. A file that ends before or inside
// a part gives SHCGEN_ILB_EOF, which isn't null. No generator tests for it, and
// each dereferences it.
#ifndef SHCGEN_STATEMENT_H
#define SHCGEN_STATEMENT_H

#include "shcgen_addr.h"
#include "shcgen_psd.h"
#include "shcgen_reg_choice.h"
#include "shcgen_reg_file.h"

// The statement kinds of a LINE record, which fill_line_record stores in
// first.state. The end of a function's outermost block writes a BLOCK's.
#define SHCGEN_LINE_BLOCK 0
#define SHCGEN_LINE_IF 1
#define SHCGEN_LINE_WHILE 2
#define SHCGEN_LINE_FOR 3
#define SHCGEN_LINE_DO 4
#define SHCGEN_LINE_SWITCH 5
#define SHCGEN_LINE_GOTO 6
#define SHCGEN_LINE_BREAK 7
#define SHCGEN_LINE_CONTINUE 8
#define SHCGEN_LINE_RETURN 9
#define SHCGEN_LINE_EXPRESSION 10
#define SHCGEN_LINE_GLABEL 11
#define SHCGEN_LINE_CLABEL 12
#define SHCGEN_LINE_DLABEL 13

// 1 after a return, break, continue or goto. Nothing reads it.
extern short g_last_stmt_jumps;
// 1 where only the switch's dispatch can reach a case label: at the start of
// the switch's body, and after a break. The label then restores the register
// cache that the switch saved.
extern signed char g_case_restores_contents;
// The last label placed for a case or a default, and the last new one placed
// for a goto that names no symbol.
extern short g_last_case_label;
extern short g_last_goto_label;
// Whether a return jumped to g_return_label.
extern signed char g_return_label_used;

// Generate the statement stmt: a LINE record of its kind, except for an empty
// statement, then its code. An expression statement's node is its tree's root,
// and the rest of the tree is read here. stmt's position becomes g_msg_filn and
// g_msg_line. After an if, a switch, a loop, a return, a break, a continue or a
// goto, the register cache forgets R0..R3 and FR0..FR3, and g_fpscr_pr becomes
// unknown where SHCGEN_TRACK_PR holds.
//
// g_last_stmt_jumps becomes 1 after a return, break, continue or goto, and 0
// after any other but a block or a label. g_case_restores_contents becomes 1
// after a break, and 0 after any other but a block.
void SHC_CDECL generate_statement(shcgen_node *stmt);

// Select and emit the code of the expression tree stmt, then free its
// descriptors. A condition branches to true_label when it holds and to
// false_label when it fails, 0 for neither. The statement takes the next
// g_stmt_serial, and messages report its position. g_function_temp_regs gains
// the GPRs it used as temporaries. From R11 on, g_stmt_reused_regs holds the
// GPRs whose cached contents the statement reads, while its code is emitted.
//
// g_sptravel, g_r0_candidate and the other state of a statement start over.
// When optimizing without g_no_reg_ranges, the free ranges of R0..R3 and
// FR0..FR3 then account for the statement's uses. The register cache forgets R0
// where a candidate remains,
// and at the end the GPRs in g_stmt_invalidate_mask.
void SHC_CDECL generate_statement_expression(shcgen_node *stmt,
                                             short true_label,
                                             short false_label);

// Generate a block: each statement ILB gives up to E_BLOCK. A request with
// optimize 0 puts a BBGN record before them and a BEND record after, unless
// stmt's val has SHCGEN_BLOCK_OMITS_MARKERS. While the block runs,
// g_var_gpr_mask and g_var_fpr_mask also hold the registers of its register
// locals. A block directly in a FUNC writes a LINE record at its E_BLOCK, whose
// position becomes g_msg_filn and g_msg_line.
void SHC_CDECL generate_block_statement(shcgen_node *stmt);

// Generate an if statement. ILB gives the condition, the then statement and
// the else statement, which is EMPTY where the source has none. A false
// condition jumps to a new label after the then statement. Before an else
// statement, the then statement ends with a jump past it. The else statement
// starts from the register cache and FPSCR.PR as the condition leaves them.
void SHC_CDECL generate_if_statement(shcgen_node *stmt);

// Generate a do, while or for statement. The body gets break and continue
// targets of its own, and the enclosing statement's come back at the end. The
// register cache and FPSCR.PR are forgotten at the body's label and at each
// label that leads to the condition.
//
// ILB gives a do's body and then its condition. The body follows a new label,
// to which a true condition jumps back.
//
// ILB gives a while's body before its condition, and the code keeps that
// order. A jump to the condition comes first, and a true condition jumps back
// to the body. The condition's label is the body's continue target.
//
// ILB gives a for's initializer, body, step and test, in that order, and an
// absent one as a NULL. The test goes at the bottom, after a jump to it from
// the top, and branches back to the body. Each part stays stmt's operand until
// the end. init_node_descriptors thus finds the test as operand
// SHCGEN_FOR_TEST_POSITION, and takes it for a condition.
#define SHCGEN_FOR_TEST_POSITION 4
void SHC_CDECL generate_do_statement(shcgen_node *stmt);
void SHC_CDECL generate_while_statement(shcgen_node *stmt);
void SHC_CDECL generate_for_statement(shcgen_node *stmt);

// Jump to g_break_label, past the enclosing loop or switch. A switch makes the
// label before its body. In a loop, the first break makes it here.
void SHC_CDECL generate_break_statement(shcgen_node *stmt);

// Jump to g_continue_label, the enclosing loop's continue target, which the
// loop places at its step or its test. A while loop makes the label before its
// body. In a for or do loop, the first continue makes it here. A switch resets
// only g_break_label, so a continue in it reaches the loop around it.
void SHC_CDECL generate_continue_statement(shcgen_node *stmt);

// Jump to the label of symbol stmt->symx. For a negative symx the jump goes to
// g_last_goto_label, the last label a GLABEL made. With none made, report
// SHCGEN_MSG_MISSING_GOTO_LABEL, which ends the run.
void SHC_CDECL generate_goto_statement(shcgen_node *stmt);

// Emit stmt's label, then generate the statement it labels. A GLABEL is the
// label of symbol stmt->symx. A negative symx makes a new label instead, which
// becomes g_last_goto_label. A CLABEL or a DLABEL is the switch file's label
// stmt->symx, rebased past the request's symbols, and becomes
// g_last_case_label.
//
// The register cache and FPSCR.PR are forgotten at the label, except at a case
// label directly under another. While g_case_restores_contents is set, a case
// or default label in its switch's body then gets back the cache and FPSCR.PR
// that generate_switch_statement saved after its dispatch.
// g_case_restores_contents is 0 when the labelled statement starts.
void SHC_CDECL generate_label_statement(shcgen_node *stmt);

// Generate a return. Its value's expression comes first, if it has one. Where
// the request's rtnext asks, an EXTS or EXTU then extends a char or short
// result in R0. Last comes a RETURN record to g_return_label, which the
// function's first return makes. Where emit_psd_record keeps the RETURN,
// g_return_label_used becomes 1 and R1 joins g_used_gpr_mask.
void SHC_CDECL generate_return_statement(shcgen_node *stmt);

// Free the operands of operand, a part of the statement whose code is out, and
// make it a leaf of opcode leaf_op. It then holds its place among the
// statement's operands for the parts after it. temp is a node pointer of the
// caller's.
#define SHCGEN_CUT_TO_LEAF(operand, leaf_op, temp)                             \
    do {                                                                       \
        while ((temp = (operand)->child) != 0) {                               \
            unlink_and_free_subtree(temp);                                     \
        }                                                                      \
        (operand)->child = 0;                                                  \
        (operand)->op = leaf_op;                                               \
    } while (0)

// Jump to label, through a general register taken for this statement alone,
// whose serial leaves the register's free ranges. It is a macro because the
// originals have the sequence inline at each use.
#define SHCGEN_EMIT_STATEMENT_JUMP(label)                                      \
    do {                                                                       \
        short jump_reg = choose_general_register(0, 0, 0);                     \
        remove_serial_from_free_ranges((short)SHCGEN_REG_BIT(jump_reg),        \
                                       g_stmt_serial);                         \
        fill_psd_record(&g_psd_scratch, SHC_OP_JUMP, SHC_SIZE_LONG, 0,         \
                        g_stmt_serial, g_msg_filn, g_msg_line,                 \
                        make_label_operand(label), 0, 0, jump_reg);            \
        emit_psd_record(&g_psd_scratch, 0);                                    \
    } while (0)

#endif // SHCGEN_STATEMENT_H
