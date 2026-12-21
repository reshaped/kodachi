// The inliner. It reads the bodies of the functions to inline from .ila
// before the first function, then expands each call to one in a block of its
// own ahead of the call's statement, with fresh symbols, labels and switch
// numbers. A self tail call becomes a jump to the function's entry.
#ifndef SHCMDL_INLINE_H
#define SHCMDL_INLINE_H

#include "shcmdl_cfg.h"
#include "shcmdl_io.h"

// il_node.flag2's bit for a call that has reported SHCMDL_MSG_NOT_INLINED,
// which reports once a call.
#define INLINE_WARNED 0x40

// check_inline_call_args' results.
#define INLINE_WRONG_COUNT (-1)
#define INLINE_WRONG_TYPE (-2)
#define INLINE_ARGS_MATCH 1

// symbol_rec.inline_flags' bit for a function the compiler chose to inline,
// unasked. Its calls report nothing when they stay calls.
#define INLINE_AUTOMATIC 0x01

// The bits of g_inline_flags. INLINE_RECORDS means the request lists inline
// bodies. INLINE_ENABLED goes when no body loads, or when the first pass runs
// out of symbols or labels. While INLINE_ACTIVE is set, a failure must free
// the tree's pending calls.
#define INLINE_ACTIVE 0x01
#define INLINE_ENABLED 0x02
#define INLINE_RECORDS 0x04
#define INLINE_READY (INLINE_RECORDS | INLINE_ENABLED)
#define INLINE_EXPANDING (INLINE_READY | INLINE_ACTIVE)

// The two inline maps, find_inline_map_entry's kind.
#define INLINE_SYMBOL_MAP 1
#define INLINE_BLOCK_MAP 2
#define INLINE_MAP_BUCKETS 20
// The most switches renumber_inline_body nests, which it never checks.
#define INLINE_SWITCH_STACK_SIZE 16
// The entries of a caller's stack buffer for
// order_params_stack_then_register, which never checks them: a function of
// 64 parameters overruns it.
#define SHCMDL_PARAM_ORDER_SIZE 64
#if SHC_RELEASE == 5010
// The bit of extra_assembler that gives load_inline_bodies' pool
// SHCMDL_INITIAL_NODES nodes, and the nodes it has without the bit.
#define SHCMDL_R10_FULL_INLINE_POOL 0x10
#define SHCMDL_R10_SMALL_INLINE_POOL 1000
#endif

// A call to expand, collected in postorder within an expression. ret_symx
// and end_label stay 0 until the expansion makes a variable for the result
// or a label for the returns.
typedef struct inline_call {
    struct inline_call *next;
    il_node *call_node;
    short callee_symx;
    short ret_symx;
    short end_label;
    short pad_0e;
} inline_call;

// The calls collected from one expression, on g_inline_groups while their
// expansion is pending, so that reset_inline_state can free them.
typedef struct inline_group {
    struct inline_group *prev;
    struct inline_group *next;
    inline_call *calls;
} inline_group;

// A function's body for inlining, at symbol_rec.inline_body and shared by its
// calls. param_order pairs the .ila body's IL_ARG operands with the
// parameters: stack parameters first, in list order, then register ones. It
// is null for a function with no parameters.
typedef struct inline_body {
    il_node *root;
    short *param_order;
    int reserved_08;
} inline_body;

// g_inline_flags, read as a whole byte or by bit.
typedef union inline_flags inline_flags;
union inline_flags {
    unsigned char mask;
    struct {
        SHC_EXTENSION unsigned char active : 1;
        SHC_EXTENSION unsigned char enabled : 1;
        SHC_EXTENSION unsigned char records : 1;
    } bits;
};

// An entry of an inline map. INLINE_SYMBOL_MAP maps a callee's symbol to its
// copy in the caller, and INLINE_BLOCK_MAP a copied block's scope back to the
// callee's.
typedef struct inline_map_entry {
    struct inline_map_entry *next;
    short key;
    short value;
} inline_map_entry;

// The pending groups, and the switch count before the function. From R04 on
// one structure holds both.
#if SHC_RELEASE >= 5104
typedef struct shcmdl_saved_inline {
    struct inline_group *groups;
    short switch_count;
} shcmdl_saved_inline;

extern struct shcmdl_saved_inline g_saved_inline;
#define g_inline_groups g_saved_inline.groups
#define g_saved_switch_count g_saved_inline.switch_count
#else
extern struct inline_group *g_inline_groups;
extern short g_saved_switch_count;
#endif

extern union inline_flags g_inline_flags;
// g_inline_loop is the innermost loop whose step or test has calls to
// expand, or 0, and g_inline_continue_label the label its continues jump to,
// once one has.
extern short g_inline_continue_label;
extern il_node *g_inline_loop;
extern struct inline_map_entry *g_inline_block_map[INLINE_MAP_BUCKETS];
extern struct inline_map_entry *g_inline_symbol_map[INLINE_MAP_BUCKETS];
// The symbols and labels the current expansion has added.
extern int g_inline_new_symbols;
extern int g_inline_new_labels;
// The group find_inline_calls is collecting, and its last call.
extern struct inline_group *g_inline_call_list;
extern struct inline_call *g_inline_candidates_tail;
// The inlining pass, 0 or 1 up to -nestinline.
extern int g_inline_pass;
// How many conditional operands find_inline_calls is inside.
extern int g_inline_cond_depth;
// The switch numbers renumber_inline_body has nested.
extern int g_switch_depth;
extern short g_switch_number_stack[INLINE_SWITCH_STACK_SIZE];
// The symbol and label counts before the function, which reset_inline_state
// restores.
extern short g_saved_symbol_count;
extern short g_saved_label_count;

// Read the C bodies g_cmn_info->inline_list lists into a node pool of their
// own, then rewind g_tree_in_file. A body the pool can't hold is skipped, and
// running out of memory stops the reading. Each body that fails sets its
// symbol's inline_load_failed, unless the compiler chose it. With none
// loaded, INLINE_ENABLED clears. g_alloc_node_fn is left at
// alloc_inline_node. R10 has no total_inline_nodes: its pool holds
// SHCMDL_INITIAL_NODES nodes with SHCMDL_R10_FULL_INLINE_POOL set in
// extra_assembler, and SHCMDL_R10_SMALL_INLINE_POOL without.
void SHC_CDECL load_inline_bodies(void);

// Expand the inline calls in root, the function's body. INLINE_ACTIVE stays
// set through the walk, so an abort midway frees the pending groups.
void SHC_CDECL expand_inline_calls(il_node *root);

// Expand the inline calls in statement stmt and the statements under it. A
// continue goes to inline_redirect_continue.
void SHC_CDECL expand_inline_calls_in_stmt(il_node *stmt);

// Expand ahead of stmt the calls find_inline_calls collects in expr. Each
// callee's inline_symbols and inline_labels then count what its expansion
// added.
void SHC_CDECL expand_inline_calls_in_expr(il_node *expr,
                                           il_node *stmt);

// Expand site, with the callee's body in a block just before stmt, the
// statement that holds the call. For a call in a loop's test or step, stmt
// is the IL_E_BLOCK that ends the loop's body. A label for the body's returns
// follows the block when it has any. The call becomes an IL_ID of
// site->ret_symx, or an IL_NULL for a void callee, and is freed. ret_symx
// joins the members of the caller's outermost block. The body now runs ahead
// of the whole expression, so each comma whose right operand holds the call
// gives up its left operand: a copy of it goes ahead of the body, and an
// IL_NULL takes its place. From R03 on, SYM_INLINE_EXPANDED marks the
// caller. Running out of nodes or symbols abandons the function's
// optimization.
void SHC_CDECL expand_inline_call(inline_call *site,
                                  il_node *stmt);

// Expand the inline calls of an IL_IF: its test's ahead of it, then its
// arms'.
void SHC_CDECL inline_calls_in_if(il_node *stmt);

// Expand the inline calls of an IL_SWITCH: its value's ahead of it, then its
// body's.
void SHC_CDECL inline_calls_in_switch(il_node *stmt);

// Expand the inline calls of an IL_FOR of init, body, step and test. The
// init's calls go ahead of the loop. The step's calls go at the end of the
// body, where they run just before the step. The test's calls must run before
// each test, the first one too: they go at the end of the body as well, after
// a label that a goto ahead of the loop jumps to. The init then moves ahead
// of the goto, which would skip it, and the step moves to the end of the
// body, before the label. While the body is expanded, g_inline_loop names
// stmt if the step or the test has calls, and a continue then jumps to the
// end of the body, ahead of all these. g_inline_loop and
// g_inline_continue_label are restored on return.
void SHC_CDECL inline_calls_in_for(il_node *stmt);

// Expand the inline calls of an IL_WHILE of body and test. The test's calls
// go at the end of the body, after a label that a goto ahead of the loop
// jumps to, so that they run before each test. While the body is expanded,
// g_inline_loop names stmt if the test has calls, and a continue then jumps
// to the end of the body, ahead of the label. g_inline_loop and
// g_inline_continue_label are restored on return.
void SHC_CDECL inline_calls_in_while(il_node *stmt);

// Expand the inline calls of an IL_DO of body and test. The test's calls go
// at the end of the body, where they run before each test. While the body is
// expanded, g_inline_loop names stmt if the test has calls, and a continue
// then jumps to the end of the body, ahead of them. g_inline_loop and
// g_inline_continue_label are restored on return.
void SHC_CDECL inline_calls_in_do(il_node *stmt);

// Turn cont_stmt, a continue in the body of g_inline_loop, into a goto to
// g_inline_continue_label, and free it. The first continue makes the label,
// at the end of that body. With g_inline_loop 0 nothing changes.
void SHC_CDECL inline_redirect_continue(il_node *cont_stmt);

// Clear the source position of node and each node below it.
void SHC_CDECL clear_line_info(il_node *node);

// Undo inline expansion's changes to the shared tables, for a function whose
// optimization is abandoned. If a walk was cut short, its pending groups go,
// with the inline maps. If any scope changed, each symbol of the .sym file
// loses its new_info and the arrays in it. The switch tables and the symbols
// past g_saved_symbol_count go too. The symbol, label and switch counts
// return to those saved before the function.
void SHC_CDECL reset_inline_state(void);

// Collect in g_inline_call_list, in postorder, the calls under root_nd to
// expand: a call to a loaded body whose arguments check_inline_call_args
// accepts, with room under g_symbol_limit and SHCMDL_LABEL_LIMIT for the
// symbols and labels its callee's last expansion added. A call in an operand
// of &&, || or ?: after the first stays a call. The first call collected makes
// the group, which joins g_inline_groups. A call left in place reports
// SHCMDL_MSG_NOT_INLINED once, if its body failed to load, or if its callee
// has a body and the compiler didn't choose it unasked. The caller zeroes
// g_inline_call_list and g_inline_cond_depth first. Running out of memory
// abandons the function's optimization.
void SHC_CDECL find_inline_calls(il_node *root_nd);

// Return INLINE_ARGS_MATCH if the arguments of call_node, an IL_CALL, suit
// its callee's parameters for inlining. Return INLINE_WRONG_COUNT if their
// number isn't the callee's nparams, and INLINE_WRONG_TYPE if one doesn't
// suit its parameter. An integer, floating or pointer parameter takes such
// an argument, an array or a function. A struct parameter takes a struct
// whose type code differs from its own only in TY_CONST and TY_VOLATILE;
// sizes aren't compared. The callee must have an inline_body.
int SHC_CDECL check_inline_call_args(il_node *call_node);

// Write function func_symx's parameter symbols to out_params, which must hold
// nparams + 1 entries: stack parameters first and register ones after, each
// in list order, then a 0.
void SHC_CDECL order_params_stack_then_register(int func_symx,
                                                short *out_params);

// Copy the body of call's callee for its expansion, and return the copy's
// IL_BLOCK. The caller links the block in, since its parent is a freed node.
// The block takes a new scope symbol, and renumber_inline_body gives what it
// holds fresh symbols, labels and switch numbers. Each argument becomes a
// statement at the head of the block, in argument order. Where the body names
// its parameter, the statement assigns the argument to the parameter's copy,
// which joins the block's scope, with a cast where the two types differ
// beyond int and long of one signedness. A callee that returns a value gets
// call->ret_symx, a new auto variable of its return type. The inline maps are
// empty on return. Running out of nodes or symbols abandons the function's
// optimization.
il_node *SHC_CDECL instantiate_inline_body(inline_call *call);

// Renumber the copy of an inline body under node for its expansion at call.
// node's own scope is the caller's to renumber. Each block, label and switch
// under it takes a new number, and so do the labels in each switch's table.
// Inlined blocks set IL_BLOCK_OMITS_MARKERS. Each auto, register variable and
// parameter takes a copy on first use, which INLINE_SYMBOL_MAP keeps under
// the original. Each return becomes a goto to call->end_label, a label the
// first return makes, and a return with a value first assigns it to
// call->ret_symx. Before the last inline pass, a call takes the expanded
// call's source position, and every other node loses its own. Switches nest
// at most INLINE_SWITCH_STACK_SIZE deep, unchecked. Running out of nodes or
// symbols abandons the function's optimization.
void SHC_CDECL renumber_inline_body(il_node *node,
                                    inline_call *call);

// Return the case of tbl whose label is label, or one past tbl's last case
// when none is.
switch_case *SHC_CDECL find_switch_case(switch_table *tbl, short label);

// Append the callee's labels to the caller's pending new_info, which starts
// as a copy of the caller's info, and set g_inline_scopes_changed. A callee
// without labels changes nothing. From R04 on the symbols pass as ints, of
// which the low 16 bits count. Running out of memory abandons the function's
// optimization.
#if SHC_RELEASE >= 5104
void SHC_CDECL append_callee_labels(int caller_id, int callee_id);
#else
void SHC_CDECL append_callee_labels(short caller_symx,
                                    short callee_symx);
#endif

// Turn the self tail call of stmt_cell, blk's last statement cell, into
// parameter assignments and a jump back to the function's entry. *stmt_pp is
// the link that holds stmt_cell. A return around the call goes too. Every
// argument but the last goes through a temporary, so all are read before any
// parameter changes. The assignments' cells end blk's list from *stmt_pp,
// and stmt_cell is freed. blk's edge to the exit now leads to the entry.
// Running out of memory abandons the function's optimization.
void SHC_CDECL convert_self_tail_call_to_jump(bblock *blk,
                                              node_list *stmt_cell,
                                              node_list **stmt_pp);

// Return the entry for key in the map kind names, INLINE_SYMBOL_MAP or
// INLINE_BLOCK_MAP, or 0 if key has none. Any other kind is fatal,
// SHCMDL_MSG_UNKNOWN_KIND.
inline_map_entry *SHC_CDECL find_inline_map_entry(int kind, short key);

// Map key to value, at the end of key's bucket. find_inline_map_entry finds
// a key's first entry, so a later one for the same key is never found. Any
// other kind is fatal, SHCMDL_MSG_UNKNOWN_KIND, and running out of memory
// abandons the function's optimization.
void SHC_CDECL add_inline_map_entry(int kind, short key, short value);

// Free every entry of both inline maps, and empty them.
void SHC_CDECL clear_inline_maps(void);

// Free the list of calls.
void SHC_CDECL free_inline_calls(inline_call *calls);

// Return a new group that holds calls, pushed on g_inline_groups. The old
// head's prev stays 0, so groups must leave newest first. Running out of
// memory abandons the function's optimization.
inline_group *SHC_CDECL new_inline_group(inline_call *calls);

// Free grp and its calls, unlinking grp from the groups on either side.
// g_inline_groups moves past grp if it is the first.
void SHC_CDECL free_inline_group(inline_group *grp);

// Return the next symbol number, counting it in g_cmn_info->symbol_count and
// g_inline_new_symbols. Once number g_symbol_limit is taken, abandon the
// function's optimization instead.
short SHC_CDECL new_symbol_number(void);

// Return the next label number, counting it in g_cmn_info->label_count and
// g_inline_new_labels. Once number SHCMDL_LABEL_LIMIT is taken, abandon the
// function's optimization instead.
short SHC_CDECL new_label_number(void);

// Return a new symbol in the current function's section. With src_symx above
// 0, it copies that symbol's class, type, size, flags and the like, and
// clears its name, info, new_info and inline fields; sclass goes unread.
// Otherwise it is a cleared symbol of class sclass. A scope gets an empty
// scope_info, and a label a new internal number, even on a copy. A variable
// or parameter needs nothing more. Any other class is fatal,
// SHCMDL_MSG_UNKNOWN_KIND. Running out of symbols, labels or memory abandons
// the function's optimization.
short SHC_CDECL new_symbol(short src_symx, char sclass);

// Zero the fields of symbol symx, without freeing what they point to.
// reg_hint stays, and so do attr and extra_flags before R01.
void SHC_CDECL clear_symbol(short symx);

// Clear symbols first_arg through last_arg. A scope among them first frees
// its info and new_info, with their arrays.
void SHC_CDECL free_symbols(int first_arg, int last_arg);

// Climb from node to the first node whose parent is no expression operator,
// and return it. Unless its parent is an IL_BLOCK, it goes in a block of its
// own first.
il_node *SHC_CDECL find_enclosing_stmt(il_node *node);

// Return a new IL_GLABEL statement for label_symx, over an IL_EMPTY.
il_node *SHC_CDECL new_glabel_stmt(short label_symx);

// Put stmt in a block of its own, between a new IL_BLOCK and IL_E_BLOCK,
// whose scope is a new symbol. Its new_info lists the outermost blocks in
// stmt, and the new scope takes their place in the enclosing block's scope.
// Set g_inline_scopes_changed. Running out of nodes, symbols or memory
// abandons the function's optimization.
void SHC_CDECL wrap_stmt_in_scope(il_node *stmt);

// Report SHCMDL_MSG_NOT_INLINED once at each direct call under node whose
// callee's body failed to load.
void SHC_CDECL warn_uninlined_calls(il_node *node);

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5104
#define SHCMDL_SAVED_INLINE_LAYOUT                                             \
    (sizeof(struct shcmdl_saved_inline) == 0x08 &&                             \
     SHC_OFFSETOF(struct shcmdl_saved_inline, switch_count) == 0x04)
#else
#define SHCMDL_SAVED_INLINE_LAYOUT 1
#endif
SHC_STATIC_ASSERT(sizeof(inline_call) == 0x10 &&
                      SHC_OFFSETOF(inline_call, callee_symx) == 0x08 &&
                      sizeof(inline_group) == 0x0c &&
                      sizeof(inline_body) == 0x0c &&
                      sizeof(union inline_flags) == 0x01 &&
                      sizeof(inline_map_entry) == 0x08 &&
                      SHCMDL_SAVED_INLINE_LAYOUT,
                  shcmdl_inline_layout);
#undef SHCMDL_SAVED_INLINE_LAYOUT
#endif

#endif // SHCMDL_INLINE_H
