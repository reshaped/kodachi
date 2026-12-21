// The loop passes, which optimize_function runs on g_loop_tree: invariant
// motion, trip counts, unrolling, the countdown, inversion and strength
// reduction. The countdown works on the loop in g_dt_loop, and the others on
// the loop in g_cur_loop. A pass over a loop tree reaches loop, every loop
// after it on its level and every loop inside them.
#ifndef SHCMDL_LOOP_H
#define SHCMDL_LOOP_H

#include "shcmdl_opt.h"

// g_iv_table holds the current loop's basic induction variables in slots 1
// to 3, and a node's ivno indexes it. An ivno of 0 means none. The scan stops
// when the table is full.
#define IV_TABLE_SIZE 4

// An il_node.flag bit. find_basic_induction_vars sets it on each update it
// enters in g_iv_table, and reduce_induction_variable on each initializer it
// puts before a loop. The scan skips an update that carries it.
#define IL_IV_MARKED 0x4000

// The trial and the live rewrite each reduce at most IV_USE_LIMIT uses in a
// loop. The count spans all the loop's induction variables.
#define IV_USE_LIMIT 3

// g_iv_test_type_table[use][counter] is nonzero when a use of class use can
// replace a loop test's counter of class counter. An integer's class is its
// size and signedness bits shifted down by IV_INTEGER_CLASS_SHIFT, from 0 for
// char to 7 for unsigned long. A pointer's class is IV_POINTER_CLASS.
#define IV_INTEGER_CLASS_MASK (TY_SIZE_MASK | TY_UNSIGNED)
#define IV_INTEGER_CLASS_SHIFT 2
#define IV_POINTER_CLASS 8
#define IV_TEST_CLASSES 11

// Whether exactly two definitions reach a use. A counted loop's counter has
// an initializer before the loop and a step inside it. The scans set
// LOOP_FOUND_INIT and LOOP_FOUND_STEP as they find each. The original tests
// the count as a range: from count == 2, VC4.1 builds
// convert_loop_to_decrement_test in 616 bytes for 629 and VC6 in 608 for
// 616.
#define LOOP_HAS_DEF_PAIR(du) ((du)->count > 1 && (du)->count < 3)
#define LOOP_FOUND_INIT 1
#define LOOP_FOUND_STEP 2

// One basic induction variable of g_cur_loop, in g_iv_table.
typedef struct iv_entry iv_entry;
struct iv_entry {
    struct iv_use *uses;         // its derived uses, the newest first
    struct il_node *update_stmt; // the statement that steps it
    struct il_node *step_node;   // a copy of the step, owned here
    struct bblock *block;        // the block that holds update_stmt
};

// A use of an induction variable, in the live statement and in its trial
// copy. A use starts at an identifier, base_node in the live tree and
// copy_base in the copy. As the scan climbs the trees, expr and copy_expr
// grow to take in invariant operands. A variable with any use still at its
// bare identifier, with expr equal to base_node, isn't strength-reduced.
//
// The table entry owns its uses and their factor cells. The trial rewrite
// frees copy_base when it replaces the copy's loop test. The live rewrite
// frees base_node when it replaces the live one.
typedef struct iv_use iv_use;
struct iv_use {
    iv_use *next;
    il_node *expr;
    il_node *base_node;
    node_list *factors; // copies of the multipliers, outermost first
    il_node *incr_expr; // the step scaled by factors, perhaps negated
    bblock *block;      // the block that holds expr
    il_node *copy_expr;
    il_node *copy_base;
    int sign_adj; // added to the loop test's operator
#if SHC_RELEASE >= 5103
    // 1 for an unsigned sum or difference while special_change is off, which
    // keeps the live loop test
    unsigned char reject_test;
#endif
};

// The loop the passes but the countdown work on, and the countdown's.
extern loop_rec *g_cur_loop;
extern loop_rec *g_dt_loop;
extern iv_entry g_iv_table[IV_TABLE_SIZE];
extern unsigned char g_iv_test_type_table[IV_TEST_CLASSES][IV_TEST_CLASSES];
// g_pow2_table[n] is 2^n. check_arith_overflow divides by it to test a left
// shift.
extern unsigned int g_pow2_table[32];
// The next free slot of g_iv_table, from 1.
extern int g_iv_count;
// The uses the live rewrite and the trial have replaced in the loop, across
// all its induction variables.
extern int g_iv_reduced_count;
extern int g_iv_tested_count;
// The negations scan_derived_induction_expr counts in a statement. Nothing
// reads it.
extern short g_iv_negated_count;
// The trial copies of the loop's statements, which the list owns.
extern node_list *g_iv_copy_list;
// The block find_derived_induction_vars scans.
extern bblock *g_iv_cur_block;
// The update of the variable being reduced, which
// insert_induction_increment extends.
extern il_node *g_iv_update_stmt;
// The current loop's test, and its trial copy.
extern il_node *g_loop_test;
extern il_node *g_loop_test_copy;
// Cleared, it keeps the live loop test as it is. Through R01, while
// special_change is off, it keeps its value from the loop before.
extern int g_test_replace_ok;
// Whether the variable being reduced has one use. Nothing reads it.
extern char g_single_iv_use;
// 0 while hoist_loop_invariants only marks invariants, and 1 while it also
// moves them.
extern int g_licm_pass;
// The counter's start and the test's bound, as read_loop_initial_value and
// read_loop_limit read them.
extern int g_loop_init;
extern int g_loop_limit;
// Set when the countdown rewrites a loop.
extern int g_dt_opt_changed;
// Set when move_increment_out_of_do_test moves an update.
extern char g_do_test_changed;
// Set when flatten_single_trip_loops replaces a loop.
extern char g_loops_flattened;
// Set when unroll_loop_by_four adds a label past a loop.
extern char g_unroll_label_added;

// In each do loop of loop's tree, move a prefix ++ or -- operand of the test
// to the body's end, and set g_do_test_changed. The test must be a
// comparison other than ==. It then reads the variable, which already holds
// what ++ or -- gave. If both operands are, only the left one moves. A loop
// with a continue keeps its test, since a continue would skip the moved
// update. optimize_function runs this first.
void SHC_CDECL move_increment_out_of_do_test(loop_rec *loop);
// Run hoist_invariants_in_block on each block of loop's tree, a loop after
// those inside it and those after it. Each loop becomes g_cur_loop for its
// blocks, from start to exit. A block without an f_next is skipped.
// optimize_function runs it with g_licm_pass 0, and later with 1.
void SHC_CDECL hoist_loop_invariants(loop_rec *loop);
// Run hoist_invariants_in_tree on each statement of block.
void SHC_CDECL hoist_invariants_in_block(bblock *block);
// Compute invno in node's tree. A node's invno numbers the outermost loop
// where its value can't change, or is 0. An IL_ID other than an array keeps
// its invno where that is set already. It keeps it too where the IL_ID has no
// def-use record. When g_licm_pass is odd, a varying node's operands that are
// invariant in g_cur_loop move to new temporaries. Each temporary is assigned
// in the preheader of the loop the operand's invno names. Leaves, casts of
// leaves, doubles and loops of one trip are left as they are. A call, and
// some uses of static variables and of pointer targets, set
// LOOP_LICM_MEMORY_EFFECT on g_cur_loop.
void SHC_CDECL hoist_invariants_in_tree(il_node *node);
// Find the loop numbered inv_node->invno in loop's tree. Put assign_node
// before its statement, and at the end of its preheader. Set g_tree_changed,
// and clear ivno and invno across assign_node's tree.
void SHC_CDECL insert_in_loop_preheader(loop_rec *loop,
                                        il_node *inv_node,
                                        il_node *assign_node);
// Turn each IL_BREAK in node's tree, however deep, into an IL_GOTO to the
// label label_sym. unroll_loop_by_four aims the breaks of a loop's copy at a
// label past the loop. The definition takes label_sym as a short.
void SHC_CDECL replace_breaks_with_goto(il_node *node, short label_sym);

// Count the trips of each loop of loop's tree, a loop after those inside it
// and those after it. Each loop sets g_cur_loop to itself. A loop with a
// label, a continue or a switch is skipped. For the others, g_loop_test holds
// the loop's test. A comparison other than == whose left operand is a
// variable, cast or not, goes on to compute_loop_trip_count. A do loop with
// no break whose test is the constant 0 gets a repet of 1.
void SHC_CDECL compute_loop_trip_counts(loop_rec *loop);
// Set g_cur_loop->repet to the trips of the loop whose test, test_node,
// compares its counter with g_loop_limit. g_loop_init and the loop's lstep
// must be set. A loop gets a count only if its first test passes and its step
// moves toward the bound. A span shorter than one step, as
// trip_span_covers_step measures it, gets none either. A loop without a
// count gets LOOP_SKIP_COUNTED_UNROLL and a 0 repet. An != test whose span
// the step doesn't divide also gets LOOP_NE_STEP_REMAINDER. A loop with
// LOOP_COUNT_BARRIERS is left as it is.
void SHC_CDECL compute_loop_trip_count(il_node *test_node);
// Set g_loop_limit to the loop test's bound, the integer constant on the
// test's right. A bound outside the range of the left operand's type sets
// LOOP_SKIP_COUNTED_UNROLL and a 0 lstep. So does a bound that isn't an
// integer constant, and g_loop_limit then stays as it was. The comparison's
// type is the left operand's, which can be a cast that widens the counter.
// test_node must be g_loop_test: the bound comes from test_node and the type
// from g_loop_test.
void SHC_CDECL read_loop_limit(il_node *test_node);
// Set g_loop_init to the constant that def, the counter's initializer,
// assigns. An initializer that isn't an assignment of an integer constant
// sets LOOP_SKIP_COUNTED_UNROLL on g_cur_loop instead.
void SHC_CDECL read_loop_initial_value(il_node *def);
// Set g_cur_loop->lstep to the constant by which def, the counter's step,
// changes the counter. ++ and -- give 1 and -1. += c, i = i + c and i = c + i
// give c. -= c and i = i - c give -c. Each needs an integer type. Any other
// step sets LOOP_SKIP_COUNTED_UNROLL and leaves lstep as it was.
void SHC_CDECL read_loop_step(il_node *def);
// Return 1 if the span from g_loop_init to g_loop_limit holds one step of
// g_cur_loop->lstep, else 0. node's test operator sets the span's direction,
// and for != the sign of lstep does. The span is unsigned. For <= and >= it
// counts the limit itself.
char SHC_CDECL trip_span_covers_step(il_node *node);
// Scan the uses in node's tree, operands first, for g_cur_loop's counter.
// The counter is a use that two definitions reach, an initializer and a step.
// The initializer's block precedes the loop and dominates its start. The step
// is in the loop, and step_def_unusable and step_can_be_bypassed must return
// 0 for it. Each such use hands its pair to read_loop_initial_value and
// read_loop_step. A use whose step lies outside the test's block also stores
// its pair in the loop's init_def and step_def. The last such pair stays. An
// initializer before the enclosing loop's start sets LOOP_INIT_BEFORE_PARENT.
// Two initializers, two steps, an initializer that doesn't dominate, or a
// refused step set LOOP_SKIP_COUNTED_UNROLL. A refused step still sets
// LOOP_FOUND_STEP. With an initializer found, the original then reads step_cell
// unset, and passes the refused pair to read_loop_initial_value and
// read_loop_step. The native build returns instead.
void SHC_CDECL find_loop_induction(il_node *node);
// Read the counter's initializer and step with find_loop_induction, from
// each statement of block, the loop's test block.
void SHC_CDECL find_loop_induction_in_block(bblock *block);
// Return 1 if a cycle through g_cur_loop's start, inside the loop, avoids the
// block of step_cell's definition. Return 0 otherwise. A definition without a
// def-use record counts as bypassed, since its block is unknown. The search's
// BB_BYPASS_VISITED marks are cleared from every block on g_f_chain before
// the return.
int SHC_CDECL step_can_be_bypassed(node_list *step_cell);
// Return 0 if no update inside g_cur_loop but step itself reaches step's
// read of the counter. Return 1 otherwise. step reaches its own read along
// the loop's back edge. The read is the counter on an assignment's right, or
// an increment's or compound assignment's target. A step get_increment_target
// doesn't take returns 1, as does a read with no reaching definition
// recorded. An update the DAG marked IL_REDEFINITION doesn't count.
int SHC_CDECL step_def_unusable(il_node *step);
// Return 1 if a path from block reaches the block numbered target_num,
// avoiding the one numbered avoid_num. Return 0 otherwise. The path stays
// inside g_cur_loop, whose blocks are those numbered from its start's number
// to its exit's. The search sets BB_BYPASS_VISITED on each block it leaves
// but the target. It enters no block with the mark. The caller clears the
// marks, whatever the result. The definition takes both numbers as shorts.
int SHC_CDECL path_avoids_block(bblock *block, short avoid_num,
                                short target_num);
// Unroll the counted loops of loop's tree, a loop after those inside it and
// those after it. A loop whose only two blocks are its test and its body may
// unroll in place. It needs no LOOP_SKIP_COUNTED_UNROLL, a step, a trip count
// and fewer than SMALL_LOOP_STATEMENT_LIMIT body statements. If 3 divides its
// count, its body block repeats three times. If only 2 does, the block
// repeats twice, and if neither does, it stays as it is. A count of 2 or 3
// becomes 1. A two-block loop that fails the other tests gets
// LOOP_SKIP_COUNTED_UNROLL and goes to unroll_loop_by_four. A loop with the
// flag already set, or with more blocks, goes there too unless it has
// LOOP_TRIP_BARRIERS. optimize_function calls it only while the request's
// loop field is set, as -loop sets it and -speed does by default.
void SHC_CDECL unroll_counted_loops(loop_rec *loop);
// Unroll loop by four if it holds no inner loop and its known count is
// LOOP_UNROLL_FACTOR or more. Such a loop becomes g_cur_loop. Its test must be
// <, >, <=, >= or != with a right operand that isn't floating. The loop must
// have a step too. When 4 divides the count, the body repeats four times in
// place. A count of 4 then becomes 1. For any other count and any test but
// !=, a copy of the loop goes before it. The copy's body repeats four times,
// and it tests against a bound four steps nearer the start. The loop then
// runs the trips that remain, and a break in the copy jumps past the loop. A
// moved bound that fold_and_check_overflow flags leaves the loop alone.
void SHC_CDECL unroll_loop_by_four(loop_rec *loop);
// Return limit_node moved back by LOOP_UNROLL_FACTOR steps of |lstep|. The
// distance is subtracted for a rising counter and added otherwise, as a
// product in type. The unrolled copy tests this limit, and the loop it was
// copied from runs the trips that remain. limit_node is copied.
il_node *SHC_CDECL make_unrolled_limit(il_node *limit_node,
                                       int type);
// Make loop_node's body hold LOOP_UNROLL_FACTOR iterations: copies of the
// body go in before its last operand. A body that isn't an IL_BLOCK is
// wrapped in a block pair first. Return loop_node.
il_node *SHC_CDECL replicate_loop_body(il_node *loop_node);
// Replace each loop of loop's tree whose repet is 1 with a copy of its body. A
// loop goes after those inside it and those after it. Each replacement sets
// g_loops_flattened. A do loop always enters its body, so it always
// qualifies. A while or a for loop also needs a function without a goto, and
// LOOP_INIT_BEFORE_PARENT clear. A goto, or an initializer before the
// enclosing loop, can make its count wrong.
void SHC_CDECL flatten_single_trip_loops(loop_rec *loop);

// Walk loop's tree, a loop after those inside it and those after it. A loop
// qualifies with a known trip count and a step of 1 or -1. Each that
// qualifies sets g_dt_loop and g_loop_test to itself and its test, which stay
// set after the walk. Such a loop then goes to
// convert_loop_to_decrement_test. A test of <= or >= stays. So does a !=
// test against 0 with a step of -1, which counts down to 0 already.
// optimize_function calls it for every CPU but the SH-1.
void SHC_CDECL convert_loops_to_decrement_test(loop_rec *loop);
// Rewrite g_dt_loop, whose test is test, to count down. One initializer, in
// a block from the preheader on and before the loop, and one step in the loop
// must reach the test. Nothing else from the preheader to the loop's exit may
// name the counter. The step can't be a plain assignment. It must stand
// directly in an IL_BLOCK, alone or ending a comma chain. The scan of the
// test's definitions marks such a step IL_UNUSED_STEP_RESULT if the scan
// reaches it. The mark stays whether the rewrite follows or not. A use
// outside the loop that the step reaches has the rewrite restore the counter.
// A break in the loop then rules the rewrite out. A second initializer or
// step marks the loop LOOP_SKIP_COUNTED_UNROLL. Where the two definitions
// aren't an initializer and a step, the original reads init_def or step_def
// unset. The native build returns instead.
void SHC_CDECL convert_loop_to_decrement_test(il_node *test);
// Make g_dt_loop count its counter down to 0. test compares the counter with
// a constant bound, and init_def sets it to a constant start. step_def steps
// it by 1 or -1. convert_loops_to_decrement_test passes no IL_LE or IL_GE test.
// The span from start to bound is then the trip count. The rewrite puts a copy
// of init_def last in the preheader, setting the counter to the trip count. It
// turns test into counter != 0, negates a rising step_def and sets
// g_dt_opt_changed. With mode COUNTDOWN_RESTORE and a nonzero bound, the
// counter is set to the bound after the loop. The loop would have left it
// there. The loop stays as it is when the test gives no span. A span that
// overflows the counter's type, with both endpoints nonzero, leaves it so
// too.
void SHC_CDECL rewrite_loop_count_down(il_node *test,
                                       il_node *step_def,
                                       il_node *init_def,
                                       int mode);
// Give the counter its final value after the loop in g_dt_loop, for a use
// there to read. init_copy, a copy of the counter's initializer, becomes that
// assignment. Its value becomes a copy of test_copy's bound. test_copy is the
// loop test from before the countdown made its bound zero, and stays the
// caller's. The assignment follows the loop statement, and leads the block
// the loop exits to.
void SHC_CDECL assign_final_value_after_loop(il_node *test_copy,
                                             il_node *init_copy);
// Return COUNTDOWN_REJECT if a statement of block has test_var's symx at a
// node that isn't allowed, else COUNTDOWN_LOCAL. The nodes allowed are
// test_var, init_def, step_def and the first operand of either.
char SHC_CDECL block_has_no_other_var_ref(bblock *block,
                                          il_node *step_def,
                                          il_node *init_def,
                                          il_node *test_var);
// Return 0 if a node of node's tree has test_var's symx and isn't allowed,
// else 1. The nodes allowed are test_var, init_nd, step_nd and the first
// operand of either.
char SHC_CDECL tree_has_no_other_var_ref(il_node *node,
                                         il_node *step_nd,
                                         il_node *init_nd,
                                         il_node *test_var);
// Pass loops of loop's tree to invert_loop_to_guarded_do, a loop after those
// after it and those inside it. That function can still leave a loop as it
// is. Unless optimizing for speed, a loop with loops inside it is skipped.
// So are do loops, and loops with a repet or LOOP_NE_STEP_REMAINDER and
// without LOOP_INIT_BEFORE_PARENT. So is a for loop with a step before R11,
// or with a continue in R11 and R13. Of the rest, a loop is passed on if its
// test compares two plain locals, temporaries or constants, neither a
// double. Any other loop is passed on only when optimizing for speed. A plain
// local is an auto, register or parameter variable, whose leaf has none of
// LF_CNDASS, LF_IMPVOL and LF_EXPVOL.
void SHC_CDECL invert_loops_to_guarded_do(loop_rec *loop);
// Return nonzero if the definitions reaching node's tree, in loop's test,
// rule out inverting loop. The result for node starts as the sum of its
// operands' results. Where node->cmnexp has a def-use record, the definitions
// it lists from blocks before loop's start then decide. None returns 1, and
// two or more return 0. One returns 1 if its block doesn't dominate loop's
// start, and the sum if it does.
char SHC_CDECL condition_defs_prevent_inversion(loop_rec *loop,
                                                il_node *node);
// Turn loop into a do loop under an if that tests a copy of its condition.
// The copy also ends loop's preheader. The test block becomes loop's last
// block, and the blocks between are renumbered. Then g_f_chain and the
// dominators are rebuilt. A for loop loses its initializer and step, and an
// empty condition becomes 1. Nothing changes unless loop's first block has
// two successors. One of them must have loop itself as its lptbl, not a loop
// inside it. Neither may be that first block, and
// condition_defs_prevent_inversion must return 0.
void SHC_CDECL invert_loop_to_guarded_do(loop_rec *loop);
// Walk loop's tree, a loop after those after it and those inside it. A loop
// with a repet or LOOP_NE_STEP_REMAINDER, and without
// LOOP_INIT_BEFORE_PARENT, becomes a do loop and gets LOOP_DO_CONVERSION. A
// for loop loses its initializer and its step. A function with a goto keeps
// its loops. optimize_function calls it after register allocation.
void SHC_CDECL convert_for_loops_to_do(loop_rec *loop);

// Strength-reduce the induction variables of each loop of loop's tree, a
// loop after those inside it and those after it. A loop is reduced only if
// its test is a comparison other than ==. Its bound must be invariant or,
// under at most one cast, a variable of static storage. A loop that passes
// both tests clears ivno and invno in its blocks' statements. That loop then
// frees g_iv_table and g_iv_copy_list, which every loop shares.
void SHC_CDECL optimize_loop_induction(loop_rec *loop);
// Enter in g_iv_table, from slot g_iv_count until it is full, the basic
// induction variables that block's statements update. An update is ++i,
// --i, or i += k or i -= k with an invno on k. So is i = a + b or i = a - b
// whose first identifier operand is i. It can't be a float or double, or
// IL_REDEFINITION or IL_IV_MARKED, and is_sole_def_in_loop must accept it.
// The entry's step_node is a new tree of the step, negated for a decrement or
// a subtraction. An assignment's step is its sum's first operand with an
// invno, or its difference's second if that has one. Otherwise step_node
// stays as the slot had it. The update keeps IL_IV_MARKED whether
// mark_induction_variable commits the entry or not. Its and g_loop_test's
// ivno and invno are then cleared. That keeps a bare use of i in them from
// making check_induction_entry refuse i.
void SHC_CDECL find_basic_induction_vars(bblock *block);
// The caller has filled g_iv_table[g_iv_count] for def_node. Commit it if
// every use def_node reaches lies in g_cur_loop or a loop inside it.
// Committing gives g_iv_count as ivno to the nodes after def_node on its
// refchn chain. Each use, and each node on its chain, gets it too. g_iv_count
// then moves on. Otherwise the slot stays free for the next candidate. A
// lower loop number alone doesn't put a use inside. The later siblings of
// g_cur_loop and of each loop around it number lower too.
void SHC_CDECL mark_induction_variable(il_node *def_node);
// Return 0 if a definition in a lower-numbered loop reaches use, even update.
// Return 0 too if a definition in g_cur_loop other than update reaches use.
// Return 1 otherwise. number_loops numbers the loops inside g_cur_loop below
// it. The later siblings of g_cur_loop and of each loop around it number
// lower too, with their inner loops. A definition outside every loop, or in a
// higher-numbered one, doesn't count.
int SHC_CDECL is_sole_def_in_loop(dutbl *use, il_node *update);
// Return 1 if first, a sibling after it, or a loop inside one of them is
// numbered lpnum. Return 0 otherwise.
int SHC_CDECL loop_tree_contains(loop_rec *first, int lpnum);
// Scan each statement of the list, with a trial copy of it, for derived
// induction uses. Each copy goes onto g_iv_copy_list, which owns it, and
// scan_derived_induction_expr walks the statement and its copy together. A
// copy's root keeps the statement's parent. A trial rewrite of the root
// therefore replaces it in its g_iv_copy_list cell. Running out of memory
// abandons the function's optimization.
void SHC_CDECL find_derived_induction_vars(node_list *statements);
// Find derived uses of g_iv_table's variables in node's tree, operands first.
// copy is node's trial copy, of the same shape, and the scan walks both. Each
// identifier with an ivno starts an iv_use at the head of its variable's uses
// list. An ADD, SUB or MUL of the use's node and a g_cur_loop invariant takes
// the use's ivno. So does a left shift of that node by a constant. The use's
// expr and copy_expr then climb to the new node. A MUL's invariant joins the
// use's factors, and a shift by n adds 2^n to them. An invariant minus the
// use, as in k - i, negates the use's step. A MUL by a constant 0 sets
// IL_IV_ZERO_FACTOR in both trees. A float or double node ends the use.
void SHC_CDECL scan_derived_induction_expr(il_node *node,
                                           il_node *copy);
// Give expr child's ivno and copy_expr copy_child's. The two become the expr
// and copy_expr of that variable's newest use.
void SHC_CDECL link_derived_induction(il_node *expr,
                                      il_node *child,
                                      il_node *copy_expr,
                                      il_node *copy_child);
// Prepend a copy of factor to the factors of iv_node's newest use. Out of
// memory, run free_induction_tables and abort_function_optimization.
void SHC_CDECL add_induction_factor(il_node *iv_node,
                                    il_node *factor);
// If node has an ivno, prepend a use of it with copy as its trial copy. Out
// of memory, run free_induction_tables and abort_function_optimization.
void SHC_CDECL record_induction_use(il_node *node, il_node *copy);
// Return 1 if node is in a later operand of the nearest ?:, && or || above
// it in its expression, and 0 otherwise.
char SHC_CDECL is_conditionally_evaluated(il_node *node);
// Replace each IL_MINUS in node's tree with its operand, so the step a tree
// gives keeps its magnitude and loses its sign. node needs a parent, since it
// can be replaced.
void SHC_CDECL strip_negations(il_node *node);
// Return the outermost expression that holds node: its highest ancestor whose
// operator is IL_CAST or above, or node itself if its parent isn't one.
il_node *SHC_CDECL expression_root(il_node *node);
// Reduce each entry of g_iv_table that check_induction_entry accepts, and
// set g_tree_changed for it. Each entry starts with g_test_replace_ok set.
// Through R01, it is set only while special_change is on, and otherwise
// keeps its value from the entry or the loop before.
void SHC_CDECL strength_reduce_induction_vars(void);
// Return 1 if entry may be reduced: it has uses and a step, and no use is
// still its bare identifier. Return 0 otherwise. Accepting the entry runs the
// trial rewrite, check_loop_test_replacement, which returns nonzero on every
// path.
int SHC_CDECL check_induction_entry(iv_entry *entry);
// Set use->incr_expr to what use's expression gains in one step. That is a
// copy of step_node times each of use->factors, in the step's type. A factor
// of another type gets a cast. The factors move into the new tree, so the
// list's cells no longer own them. For (i * a) * b the list starts with b,
// which gives (step * b) * a.
void SHC_CDECL build_induction_increment(iv_use *use,
                                         il_node *step_node);
// Try reducing entry's uses, and the loop test with them, on the trial
// copies. Return nonzero on every path. g_loop_test_copy becomes a copy of
// g_loop_test. Entry's uses are replaced in list order until IV_USE_LIMIT
// uses are replaced across all the loop's variables. Through R01, with
// special_change on, the replacing also stops at a pointer or array use. A
// replaced use's copy_expr gives way to a temporary in the trial tree. A new
// assignment of copy_expr to the temporary is built too. The test copy
// changes only once every use is replaced. Its left operand must also be
// entry's variable. A new test that overflows or that simplify_relational
// discards clears g_test_replace_ok. So does one that reads another variable,
// unless that variable is a pointer or an array. From R03 on, so does a use
// with reject_test set. The caller reduces the live uses either way.
int SHC_CDECL check_loop_test_replacement(iv_entry *entry);
// Rewrite g_loop_test_copy, i OP bound, as temp OP f(bound), where
// init_assign stores f(i) to temp. The test takes init_assign's f(i), with
// bound in place of its i. That i is use->copy_base, which is freed. A copy
// of f(i) stays in init_assign. This is replace_loop_test on the trial copy,
// which has no def-use links to move.
void SHC_CDECL replace_loop_test_copy(il_node *init_assign,
                                      iv_use *use);
// Rewrite g_loop_test, i OP bound, as temp OP f(bound), where init_assign
// stores f(i) to temp. The test takes init_assign's f(i), with bound for its
// i, which is use->base_node and is freed. A copy of f(i) stays in
// init_assign and takes that i's def-use links. The loop gets
// LOOP_IV_TEST_REPLACED.
void SHC_CDECL replace_loop_test(il_node *init_assign,
                                 iv_use *use);
// Clear g_test_replace_ok on finding an identifier other than the counter,
// whose leaf is iv_leaf. Arrays and pointers don't count. The search covers
// node's tree and the trees of the operands after node. Return 1 either way,
// which lets the caller reduce the uses in the loop body.
int SHC_CDECL check_test_variables(il_node *node, int iv_leaf);
// Strength-reduce entry's uses while the loop has reduced fewer than
// IV_USE_LIMIT uses. A temporary takes the place of each use's expression,
// which moves to the temporary's initializer before the loop. The
// temporary's increment joins the counter's update, unless a pointer access
// can advance the temporary itself. For a[i*3] with four-byte elements and
// i++, the temporary starts at &a[i*3] and moves twelve bytes a step. If
// every use is reduced and g_test_replace_ok is set, the loop test may then
// compare a temporary in place of the counter. From R03 on, a test whose
// bound one step on overflows stays as it is.
void SHC_CDECL reduce_induction_variable(iv_entry *entry);
#if SHC_RELEASE >= 5103
// Return a folded, detached copy of increment, or 0 if the fold isn't
// FOLD_OK. A null increment returns 0. The copy folds under a scratch parent,
// since folding can replace its root.
il_node *SHC_CDECL fold_induction_increment(il_node *increment);
// Fold g_loop_test_copy's bound plus step, or minus step when lstep is
// negative, and return fold_and_check_overflow's status. step joins the sum
// and is freed with it. A null step returns FOLD_OVERFLOW.
int SHC_CDECL check_induction_limit(il_node *step);
#endif
// Follow g_iv_update_stmt, a statement of entry's block, with temp = temp +
// (T)incr, where temp is init_assign's target and T its type. A comma of the
// two takes the update's place, and becomes g_iv_update_stmt. The new
// statement takes incr. Both it and the comma carry four il_node.flag bits
// whose purpose is unknown.
void SHC_CDECL insert_induction_increment(il_node *init_assign,
                                          il_node *incr,
                                          iv_entry *entry);
// Turn tmp_id's dereference into an auto-increment access, if
// g_iv_update_stmt steps its induction variable by 1 or -1. With 1, *tmp as
// an assignment's right operand becomes *tmp++. With -1, *tmp as an
// assignment's left operand becomes *--tmp, and init_expr gains one step.
// Return 0 if the access now advances tmp_id, and nonzero if the caller must
// still insert the increment. use->incr_expr stays the caller's either way.
// For *--tmp, new_const_node keeps only the sign-extended low byte of the step
// added to init_expr. A pointer stepping 128 bytes or more then starts at the
// wrong address.
int SHC_CDECL try_auto_increment_access(il_node *init_expr,
                                        il_node *tmp_id,
                                        iv_use *use);
// Set g_cur_loop->lstep to the val the fold leaves in step_expr's copy, or 0
// if the fold isn't FOLD_OK. A null step_expr sets it to -1.
void SHC_CDECL set_loop_step(il_node *step_expr);
// Return what stmt, an integer counter's update, adds to it. That is 1 for
// ++ and -1 for --. A constant c gives c for += c, i = i + c and i = c + i.
// It gives -c for -= c and i = i - c. A comma returns its first operand's
// step, since insert_induction_increment puts the counter's own update there.
// Any other update returns 0.
int SHC_CDECL induction_step(il_node *stmt);
// Copy node as copy_tree does in the same mode. The root's copy keeps node's
// parent, invno and ivno. copy_tree copies the rest, which clears both
// numbers. No copy joins a refchn chain or shares a def-use record. With no
// node free, abandon the function's optimization.
il_node *SHC_CDECL copy_tree_unlinked(int mode, il_node *node);
// Hand base's def-use record to the node of copy's tree that names base's
// symbol. base's definitions then point at that node, and base keeps no
// record. replace_loop_test calls this before it frees base, the counter in
// an expression whose copy stays in the initializer. The definitions come
// from base->cmnexp, its block's representative.
void SHC_CDECL move_def_use_links(il_node *base, il_node *copy);
// Cut each def-use edge between operand, a use, and its definitions. The cell
// at each end goes back to the pool. operand keeps its def-use record, with
// an empty list.
void SHC_CDECL unlink_def_use_links(il_node *operand);
// Clear ivno and invno in node's whole tree.
void SHC_CDECL clear_induction_marks(il_node *node);
// Clear ivno in node's whole tree and at the far ends of its def-use links.
void SHC_CDECL clear_induction_numbers(il_node *node);
// Run opt_exp_block on each block of loop's tree, a loop after those inside
// it and those after it. A block without an f_next is skipped.
void SHC_CDECL reoptimize_loop_expressions(loop_rec *loop);
// Fold node's tree from the leaves up and return a FOLD_* status. Only each
// node's first two operands fold. A leaf returns FOLD_OK, a variable too, and
// a one-operand operator returns its operand's status. An int or long binary
// operation on constants returns check_arith_overflow's status, and folds
// only on FOLD_OK. FOLD_OVERFLOW and FOLD_UNDERFLOW return at once through
// every node above. A cast of a constant with bit 31 set, between signed and
// unsigned, folds and returns FOLD_OVERFLOW. A binary operation that can't
// fold returns FOLD_NONCONSTANT. Folding can replace node, so node needs a
// parent.
int SHC_CDECL fold_and_check_overflow(il_node *node);
// Check result, the folded value of node: a +, -, * or << of two constants.
// An unsigned integer node is checked as unsigned, and any other as signed.
// Return FOLD_OVERFLOW or FOLD_UNDERFLOW where the tests find a wrap, and
// FOLD_OK otherwise. Only a signed sum of two negatives or a difference can
// return FOLD_UNDERFLOW. A signed 0 - INT_MIN wraps and gives FOLD_OK. An
// unsigned x + 0 and a signed 0 << 31 fit but give FOLD_OVERFLOW. A signed
// 0 - s2 gives FOLD_UNDERFLOW for each s2 from INT_MIN + 1 to 0. The original
// tests a product by dividing result by its right operand. That division
// raises a divide error on x * 0 and on a signed INT_MIN * -1. The native
// build returns a status for both instead.
int SHC_CDECL check_arith_overflow(il_node *node, int result);
// Check whether val fits the char or short type named by type. Return
// FOLD_OK if it fits. For signed types, return FOLD_OVERFLOW above the
// maximum and FOLD_UNDERFLOW below the minimum. For unsigned types, return
// FOLD_OVERFLOW if val has any bit set above the type's width. This includes
// every negative val. Both callers pass only char and short types. For a
// wider signed type, the function would read signed_type before setting it.
// The definition takes type as a char.
int SHC_CDECL check_value_range(char type, int val);
// Free the uses in g_iv_table, their factor cells and the table's steps, and
// the trial copies on g_iv_copy_list. Leave both empty. The factor trees the
// cells hold aren't freed. A failed pool_alloc in the induction pass calls
// this before abort_function_optimization, which calls it again.
void SHC_CDECL free_induction_tables(void);

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5103
#define SHCMDL_IV_USE_EXPECTED_SIZE 0x28
#else
#define SHCMDL_IV_USE_EXPECTED_SIZE 0x24
#endif
SHC_STATIC_ASSERT(sizeof(iv_entry) == 0x10 &&
                      SHC_OFFSETOF(iv_entry, block) == 0x0c &&
                      sizeof(iv_use) == SHCMDL_IV_USE_EXPECTED_SIZE &&
                      SHC_OFFSETOF(iv_use, sign_adj) == 0x20,
                  shcmdl_loop_layout);
#undef SHCMDL_IV_USE_EXPECTED_SIZE
#endif

#endif // SHCMDL_LOOP_H
