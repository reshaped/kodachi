// The register allocator. It gives a function's values registers by coloring
// their clash graph, and writes the function's .reg entries.
#ifndef SHCMDL_REGALLOC_H
#define SHCMDL_REGALLOC_H

#include "shcmdl_loop.h"

// Before R31, only the SH-3E and SH-4 have floating registers. From R31
// on, SHC_FPU_PRESENT also covers the SH-2E.
#if SHC_RELEASE == 5010
#define SHCMDL_HAS_FLOAT_REGISTERS(info) SHCMDL_SINGLE_FLOAT_BANK(info)
#elif SHC_RELEASE >= 5031
#define SHCMDL_HAS_FLOAT_REGISTERS(info)                                       \
    (((info)->fpu_flags & SHC_FPU_PRESENT) != 0)
#else
#define SHCMDL_HAS_FLOAT_REGISTERS(info)                                       \
    (((info)->cpu == SHCMDL_CPU_SH3 &&                                         \
      (info)->fpu_flags == SHCMDL_FPU_SH3E) ||                                 \
     (info)->cpu == SHCMDL_CPU_SH4)
#endif

// True for a constant that is a shift's count, or a value stored to a bit
// field. Either stays in its instruction, and takes no register.
#define IS_SHIFT_COUNT(node)                                                   \
    ((node)->op == IL_CONST && (node)->parent != 0 &&                          \
     operand_index(node) == 2 &&                                               \
     ((node)->parent->op == IL_SL || (node)->parent->op == IL_SR ||            \
      (node)->parent->op == IL_A_SL || (node)->parent->op == IL_A_SR))
#define IS_BIT_FIELD_VALUE(node)                                               \
    ((node)->op == IL_CONST && (node)->parent != 0 &&                          \
     operand_index(node) == 2 && (node)->parent->op == IL_ASSIGN &&            \
     (node)->parent->child->op == IL_B_QUALIFY)

// The register candidates' buckets, chosen by the low 7 bits of a key: a
// literal's first word or a variable's leaf number. Weighing the candidates
// empties every bucket.
#define CMNEXP_BUCKETS 128
// g_lreg_table's entries, which count from 1. shcmdl_data.c sizes the table
// with it.
#define LREG_TABLE_SLOTS SHCMDL_LREG_TABLE_SIZE

// The least weight that makes a constant or an address a register candidate:
// two references outside loops, or one inside a loop.
#define MIN_EXPRESSION_WEIGHT 2
// The least priori that earns a general register past the argument slots.
#define MIN_SAVED_GPR_PRIORITY 3
// The least priori that earns a floating register past the argument slots.
#if SHC_RELEASE >= 5101
#define MIN_SAVED_FPR_PRIORITY 2
#else
#define MIN_SAVED_FPR_PRIORITY 3
#endif
// The floating argument slots in which the SH-4 counts its parameters and
// arguments.
#define SH4_FLOAT_ARG_SLOTS 8
// The least refcnt at which a value's DAG head earns a block register.
#define MIN_BLOCK_REFCNT 3
// The priori a web gains when its variable is declared register.
#define REGISTER_KEYWORD_PRIORITY 65535
// The priori under which a parameter passed on the stack, and used in the
// entry block and in no loop, keeps its stack slot.
#define MIN_STACK_PARAMETER_PRIORITY 3

// A register's link to one range of its life. Registers with the same range
// share one lifetbl in g_lifehash_buckets, and each has a life_link of its
// own to it.
typedef struct life_link life_link;
struct life_link {
    life_link *next;
    lifetbl *range;
};

// One interval of a register's life, both ends included. set_expression_life
// copies each interval of program points here, since other registers can
// share the original, and then renumbers the copy in expression numbers.
// write_lreg_expression_ranges writes st and then en to the .reg file.
typedef struct exp_range exp_range;
struct exp_range {
    exp_range *next;
    int st;
    int en;
};

// A memory register's frequency, on g_mem_freq_list. original_number is its
// pregno before renumber_memory_locations, and new_number after. Records with
// the same original_number make one location, which same_next and same_prev
// link from its first record. renumber_memory_locations gives that record the
// sum of their frequencies, and ranks the locations by that sum.
typedef struct mem_freq mem_freq;
struct mem_freq {
    int frequency;
    int new_number;
    short original_number;
    short pad_0a;
    mem_freq *next;
    lreg *reg;
    mem_freq *same_next;
    mem_freq *same_prev;
};

// A variable's register under SHCMDL_DEBUG_SKIP_REGALLOC, on
// g_noalloc_leaf_regs.
typedef struct noalloc_leaf noalloc_leaf;
struct noalloc_leaf {
    int nleaf;
    int lregno;
    int pregno;
    noalloc_leaf *next;
};

// Opens a function's .reg entries. no_alloc and no_opt are 1 where the
// function got no allocation or no optimization. An entry starts with a
// logical register number and a register or memory number, both shorts. In
// write_register_allocation_table's entries a type byte, a symbol list and a
// range list follow. Each list opens with a 2-byte count. A symbol is a 2-byte
// index, and a range two 4-byte expression numbers.
typedef struct reg_file_header reg_file_header;
struct reg_file_header {
    short func_symx;
    unsigned char no_alloc;
    unsigned char no_opt;
};

// Closes them. end_marker is a zero logical register number.
typedef struct reg_file_trailer reg_file_trailer;
struct reg_file_trailer {
    short end_marker;
    short func_symx;
};

// The entry assign_registers_without_allocation writes under
// SHCMDL_DEBUG_SKIP_REGALLOC: a 2-byte type and neither list. SHCGEN still
// expects the normal entry, so it reads the type's high byte as the start of
// the symbol count.
typedef struct noalloc_rec noalloc_rec;
struct noalloc_rec {
    short lregno;
    short pregno;
    short type;
};

// The allocator's register orders, by its numbers, which put FR0 at 16.
// Integers take R4 to R7, then R14 down to R8. Floats take the argument
// registers from FR4, then FR15 down. build_register_allocation_order fills
// them past the argument registers and drops the excluded registers.
extern unsigned char g_gpr_alloc_order[16];
extern unsigned char g_fpr_alloc_order[16];
#if SHC_RELEASE >= 5026
// The order of the SH-4's double registers.
extern unsigned char g_preg_map_double_table[16];
#endif
// The names of the builtins, the MAC builtins and, in R10 and from R31, the
// vector builtins. Each list ends with a null.
extern char *g_builtin_names[50];
extern char *g_mac_builtin_names[5];
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
extern char *g_vector_builtin_names[8];
#endif
// The memory objects, chosen by leaf number modulo MEMORY_BUCKETS.
// add_memory_lregs empties the buckets.
extern const_data *g_mem_object_lists[MEMORY_BUCKETS];
// The registers from entry 1: by profit, then the memory registers and the
// block registers as they are added. g_lreg_count is the last entry in use.
extern lreg *g_lreg_table[LREG_TABLE_SLOTS];
// Every register of the function, in the order made. It owns them.
extern lreg *g_lreg_list;
// The register new_register_candidate appended last. A null tail starts
// g_lreg_list anew.
extern lreg *g_candidate_list_tail;
// The register make_life_area_entry adds to each range.
extern lreg *g_current_lreg;
// The constant and address candidates by key, while
// weigh_common_expression_candidates runs.
extern const_data *g_cmnexp_hash[CMNEXP_BUCKETS];
// Every candidate, memory object and block temporary of the function. It
// owns them.
extern const_data *g_const_data_list;
// The general and floating registers the allocator deals, without the
// excluded ones.
extern int g_int_reg_count;
extern int g_float_reg_count;
// The floating argument registers the request gives, and the first slot past
// them.
extern int g_float_arg_regs;
extern int g_float_arg_reg_limit;
// The registers left in memory, as collect_memory_frequencies counts them.
extern int g_mem_lreg_count;
// The next program point. Points run from 1 to g_next_pp - 1.
extern int g_next_pp;
// The next expression number.
extern int g_next_expp;
// One past the last number write_lreg_numbers gave.
extern int g_next_lregno;
// The entries of g_lreg_table in use, from 1.
extern int g_lreg_count;
// 1, 2 or 3, as allocate_registers sets it. replace_with_register_temp reads
// it.
extern int g_regalloc_phase;
// The general, floating and, from R26, double orders. A register's pregno n
// names entry n - 1 of its bank's order.
extern unsigned char *g_preg_map_general;
extern unsigned char *g_preg_map_float;
#if SHC_RELEASE >= 5026
extern unsigned char *g_preg_map_double;
#endif
// assign_registers_without_allocation's variables, which allocate_registers
// frees.
extern noalloc_leaf *g_noalloc_leaf_regs;
// The block prepare_register_allocation is numbering.
extern bblock *g_regalloc_block;
// The memory registers' frequency records.
extern mem_freq *g_mem_freq_list;
// The calls that limit which registers can hold a value across them, in
// program order. The tail is the last cell only while the list is not null.
extern node_cell *g_call_list;
extern node_cell *g_call_list_tail;
// The shared life ranges, indexed by a range's first program point, 0 to
// 8192.
extern lifetbl *g_lifehash_buckets[LIFE_BUCKETS];
// 1 until compute_web_node_life_area has taken a web's first record.
extern char g_at_first_web_record;

// Allocate registers for g_func_node and write its .reg entries. The tree
// comes back with logical register numbers in its nodes and block temporaries
// inserted. Parameter self-assignments whose parameter got no register are
// removed, and the expressions are numbered from 1. The allocator's tables
// and the def-use tables are freed. g_regalloc_phase is 1 before the
// candidates are weighed, 2 before assign_physical_registers and 3 before
// allocate_block_registers. Under SHCMDL_DEBUG_SKIP_REGALLOC,
// assign_registers_without_allocation gives each temporary, auto and register
// local a register of its own instead. A failed write to the .reg file ends
// the run. A pool that runs dry abandons the function's optimization, and
// allocate_registers does not return.
void SHC_CDECL allocate_registers(void);

// Give each block along g_f_chain its program points, from 1, by
// scan_tree_for_regalloc on each statement. A block's startpp and endpp are
// its first and last point. An empty block takes one point of its own for a
// life range across it to hold. Each statement's root gets IL_STATEMENT_ROOT.
// The scan collects the webs, each block's statics, the memory objects and
// the calls.
void SHC_CDECL prepare_register_allocation(void);

// Fill g_gpr_alloc_order and g_fpr_alloc_order after their argument
// registers, which keep the first slots. R14 down to R8 follow in the integer
// table, and FR15 down to the first floating register past the arguments in
// the float table. Each of those that g_cmn_info->global_reg_mask sets is left
// out: its table loses a trailing slot, which becomes 0, and its count drops
// by one. g_preg_map_double_table is left as it is.
void SHC_CDECL build_register_allocation_order(void);

// Turn each statement of the blocks that the walk from the entry never
// reached into the constant 0. g_bn_chain holds those blocks too. A reached
// block can end one of the two orders, so the test is that both f_next and
// b_next are null.
void SHC_CDECL clear_unlinked_block_statements(void);

// Turn node into the int constant 0 and free its operands. A null node, an
// IL_NULL and a call to _builtin_asm stay as they are.
void SHC_CDECL replace_statement_with_zero(il_node *node);

// Give each integer, pointer and floating parameter a definition at the head
// of the entry block: an IL_ASSIGN of the parameter to itself, flagged
// IL_PARAM_SELF_ASSIGN. remove_unused_parameter_assignments removes each one
// whose left side gets no logical register.
void SHC_CDECL insert_parameter_self_assignments(void);

// Free each entry-block statement marked IL_PARAM_SELF_ASSIGN whose first
// operand's lreg is 0, after taking it out of the block and the tree. The
// entry block's statements must be the first operands of g_func_node->child,
// in order.
void SHC_CDECL remove_unused_parameter_assignments(void);

// Run link_def_use_webs_in_tree on each statement of each block along
// g_f_chain.
void SHC_CDECL link_def_use_webs(void);

// Link the uses in node's tree to the definitions made in their own block, in
// postorder. Dataflow has already linked each use to the definitions that
// reach its block's entry. A leaf whose cmnexp is an assignment or update
// takes its value from that operator. The last node on the leaf's refchn then
// gets a link to the operator, and the operator's record a link back. An
// assignment or update with a record becomes a DU_DEFINITION. An array leaf
// gets no link.
void SHC_CDECL link_def_use_webs_in_tree(il_node *node);

// Give node and its operands program points from g_next_pp in postorder, and
// collect the register candidates they hold. blk is the block that holds
// node. With follow_next set, the walk goes on along node's next siblings, as
// it does for every node's operands. A temporary that no definition reaches
// ends the run. From R01 an aggregate's temporary becomes the constant 0
// instead. From R03 one that an assignment or update writes goes on as a
// variable does. With message_all 1, a variable that no definition reaches
// reports SHCMDL_MSG_UNINITIALIZED, once for its leaf.
void SHC_CDECL scan_tree_for_regalloc(bblock *blk, il_node *node,
                                      int follow_next);

// Record node, a leaf's IL_ID in blk, as a use of that leaf's memory object in
// g_mem_object_lists. A temporary, an auto or a register local is recorded. A
// parameter is recorded where it arrives in an argument register, is not
// volatile and has a clear address_taken byte. No other symbol is, and no type
// but an integer, a pointer, a float or, from R26, an SH-4 double. A new
// object goes on the end of its bucket and the front of g_const_data_list, and
// a use on the front of its object's uses. add_memory_lregs numbers the
// objects in that order.
void SHC_CDECL record_register_variable_use(il_node *node,
                                            bblock *blk);

// Return the number of IL_FOR, IL_WHILE and IL_DO nodes among node's
// ancestors below its IL_FUNC. node must lie under an IL_FUNC.
int SHC_CDECL count_enclosing_loops(il_node *node);

// Return size zeroed bytes from pool_alloc. When the pool fails,
// abort_function_optimization abandons the function's optimization and does
// not return.
void *SHC_CDECL regalloc_alloc(int size);

// Return 1 if name is in a builtin list, else 0. is_builtin_name searches
// g_builtin_names, is_mac_builtin_name g_mac_builtin_names, and
// is_vector_builtin_name g_vector_builtin_names.
int SHC_CDECL is_builtin_name(char *name);
int SHC_CDECL is_mac_builtin_name(char *name);
#if SHC_RELEASE == 5010 || SHC_RELEASE >= 5031
int SHC_CDECL is_vector_builtin_name(char *name);
#endif

// Return 1 if node's tree names a symbol whose attr holds a SYM_GBR_MASK bit,
// else 0.
int SHC_CDECL subtree_has_gbr_symbol(il_node *node);

// Gather node's web into one chain of def-use records through next. Return 1,
// with each definition and use reached marked IL_WEB_MARKED. Return 0, marking
// nothing, for a leaf that cannot live in a register: one that is
// conditionally assigned or volatile, one for a symbol whose address_taken
// byte is set, or one of a type other than an integer, a pointer, a float or,
// from R26, an SH-4 double. The walk follows each record's links, and marks a
// node before following it, so a cycle ends.
int SHC_CDECL mark_web_allocatable(il_node *node);

// Join to web_node's marked web the webs of its leaf that assignments or
// updates connect to it. The joined webs' records go on the end of web_node's
// chain. Each web is marked before it is followed, so a path back to a joined
// web cannot splice the chain into itself.
void SHC_CDECL join_related_webs(il_node *web_node);

// Prepend node to g_regalloc_block->statics if node heads its DAG chain and
// its value can stay in a register. An assignment or update is judged by its
// target, its first operand. Only a variable or a constant qualifies. The cell
// holds node itself, whose chain the later passes walk.
void SHC_CDECL collect_register_candidate(il_node *node);

// Record cand_expr as a use in blk of its candidate in g_cmnexp_hash. A
// literal's key is its val, which for a double is the high word. Any other
// key is the leaf number of a symbol whose address a register would hold: an
// object of static storage, an extern function, an array or a structure. An
// assignment or update is keyed by its target. Temporaries are skipped, and so
// is a builtin or inline_asm function where it is called. A new candidate goes
// on the end of its bucket and the front of g_const_data_list. A float literal
// shares no candidate with an integer or pointer one where floats have a bank
// of their own. From R26 on the SH-4, no floating literal does, and a float
// and a double stay apart too.
//
// In R26 and R28 an SH-4 double's candidate holds only its high word. Two
// doubles that share it share one candidate, which materialize_constant_lreg
// loads with a low word of 0. From R31 on a candidate keeps the low word too,
// and is compared by both words.
void SHC_CDECL hash_common_expression_candidate(bblock *blk,
                                                il_node *cand_expr);

// Make register candidates of the constants and addresses in each block's
// statics. The statics go through hash_common_expression_candidate first, and
// every bucket of g_cmnexp_hash is empty on return. Each use adds to its
// candidate's weight: its references that need a register, times its loop
// weight. The loop weight is 1 outside any loop. Inside n nested loops it is
// n + 2 for an address and n + 3 for a literal. A weight of
// MIN_EXPRESSION_WEIGHT or more makes the candidate an LREG_EXPRESSION lreg on
// g_lreg_list, with the weight as its priori. From R26 an SH-4 double's
// priori is half its weight, rounded down.
void SHC_CDECL weigh_common_expression_candidates(void);

// Append a zeroed lreg of set to g_lreg_list and return it. chain becomes its
// web for an LREG_WEB, and its const_data otherwise. The node of each
// definition record in the web gets the lreg in val3.reg. A use finds its lreg
// through the definitions its links name.
lreg *SHC_CDECL new_register_candidate(void *chain, int set);

// Return 1 if the constant value, parent's operand op_pos counting from 1,
// stays in parent's instruction and needs no register, else 0. Where parent or
// the operand is floating, only an assignment, a comparison, a logical
// operator, a cast or a unary operator can keep it. In R10 a constant stored
// to an auto local stays in the store.
int SHC_CDECL is_immediate_operand(il_node *parent, int op_pos,
                                   int value);

// Give each LREG_WEB on g_lreg_list its priori and life ranges, and each
// LREG_EXPRESSION its life ranges. A web's records are first sorted by
// program point. Its priori sums its records' weights. A record weighs its
// node's refcnt if that node is its own cmnexp, else 0. An IL_ASSIGN record
// outside the entry block weighs 1 more. Each weight is multiplied by one more
// than its loop depth. A block with no lptbl takes that depth from the loop
// statements around the node. A web of a register variable or parameter gains
// REGISTER_KEYWORD_PRIORITY. From R26 an SH-4 double's priori is halved. Some
// little-used parameters' webs go LREG_INACTIVE instead, with no priori or
// life ranges.
void SHC_CDECL compute_lreg_priorities_and_life_areas(void);

// Prepend to g_current_lreg->life the program points, ends included, through
// which du holds its web's value. Each block holding a record of the web must
// be a WEB_MEMBER. g_at_first_web_record is 1 for a web's first record, and
// this call leaves it 0. A record without links runs from its node to its
// statement. Other ranges short of the block's end stop at the statement of
// the DAG head's successor on refchn. Without one, they stop at the head's own
// statement. A use that starts at the block's start stands in for the DAG head
// in that rule. A range to the block's end goes on into the successors outside
// the web. add_block_to_life_area takes each one that the web's leaf is live
// into.
void SHC_CDECL compute_web_node_life_area(dutbl *du);

// Prepend a range covering block to g_current_lreg->life, and mark block
// WEB_VISITED. Then add each successor that a use of the web's leaf is live
// into. A WEB_MEMBER or visited successor is skipped.
void SHC_CDECL add_block_to_life_area(bblock *block);

// Choose the block and statement where lr's value is loaded, and record them
// in lr->chain.data. When every use lies in one block outside any loop, the
// type is SELF_DOM, and its block and node are the first use's. Otherwise the
// type is EX_DOM and the block is the uses' common dominator. When that block
// is in a loop, the block is the preheader of its outermost loop instead. The
// node is the first use in the block, else the block's last statement, else
// 0. When the common dominator is none or the function's first block, nothing
// is recorded, and dom_type stays NO_DOM.
void SHC_CDECL choose_const_dominator(lreg *lr);

// Choose where to load const_lr's value, and prepend its program point
// ranges, ends included, to const_lr->life. The caller sets g_current_lreg to
// const_lr, so that make_life_area_entry adds it to each shared range's
// register list. Uses in one block share a latest occurrence, which
// set_node_lreg_number tests when it marks a last use. The range up to that
// use ends at the root of its statement.
void SHC_CDECL compute_const_life_area(lreg *const_lr);

// Walk back from a use to find the blocks where reg is live on exit, and mark
// their uses USE_LIVE_AFTER, which keeps set_node_lreg_number from marking a
// last use there. Stop at a block with no predecessors or at the dominator,
// whose uses the caller marks. incoming names block in its successor's
// predecessor list, so that the walk can resume at the successor's other
// predecessors. CONST_VISITED stops descent into a predecessor already
// reached.
void SHC_CDECL mark_const_uses_on_paths(bblock *block,
                                        block_list *incoming,
                                        lreg *reg);

// Walk the paths mark_const_uses_on_paths walks, after the caller clears
// CONST_VISITED. Each block on a path to a use adds one whole-block range to
// reg->life, even if the caller also gives it a range up to a local use. The
// caller adds the dominator's range from the load on.
void SHC_CDECL extend_const_life_area_backward(bblock *block,
                                               block_list *incoming,
                                               lreg *reg);

// Return 1 if any of bits[0] to bits[words - 1] is nonzero, else 0.
int SHC_CDECL any_bit_set(const unsigned int *bits, int words);

// Return a new life link for g_current_lreg to the range from start_pp to
// end_pp. Registers with the same range share one lifetbl in
// g_lifehash_buckets[start_pp], which this call adds g_current_lreg to. Each
// register's link is its own, so each life list sorts alone. start_pp must be
// under LIFE_BUCKETS: nothing checks it. Each argument is read as an unsigned
// short.
life_link *SHC_CDECL make_life_area_entry(unsigned short start_pp,
                                          unsigned short end_pp);

// Sort life_reg's life links by the start of each range, lowest first.
// mark_block_register_use needs that order, since it walks the blocks only
// forward. Links whose ranges start together may change order, so callers can
// rely only on the starts.
void SHC_CDECL sort_life_areas(lreg *life_reg);

// Give a copy's web the register of the web it copies, so the copy can go. A
// web qualifies when its one definition assigns it another web. That web's
// one definition must be an assignment too, and must fall outside the copy's
// life ranges. Each qualifying web binds to its source. Then each bound web
// merges into the root of its bind chain.
void SHC_CDECL coalesce_copy_webs(void);

// Merge src, a copy web, into dst, its root. src's records, life links and
// the clashes dst lacks go ahead of dst's. src is left LREG_INACTIVE with no
// clashes or life links. Neighbors' cells for src name dst. dst->priori gains
// src->priori less 2. src must hold a record and a life link.
void SHC_CDECL merge_bound_lreg(lreg *dst, lreg *src);

// Return the only DU_DEFINITION record along chain's next links, or 0 if
// there are several or none.
dutbl *SHC_CDECL find_single_definition(dutbl *chain);

// Return 1 if source_def's program point lies outside each life range of
// destination, else 0. Binding destination to the web that source_def defines
// would let that write land in destination's register. The registers on
// destination's bakbind list count as destination. Where that web is bound to
// another, the other's single definition must pass too, and so on along bind
// to the root, which binds itself.
int SHC_CDECL definition_outside_life_areas(lreg *destination,
                                            dutbl *source_def);

// Sort the records of reg's web along next by their nodes' pp, lowest first.
// all_next is left as it was. The web must hold a record.
void SHC_CDECL sort_web_chain_by_pp(lreg *reg);

// Record the registers whose life ranges overlap as clashing, but for the
// exception add_clashes_for_range makes. A range's bucket is its start, and
// program points run from 1 to g_next_pp - 1.
void SHC_CDECL build_lreg_clash_lists(void);

// Record a clash between first's register and each register that overlaps
// range and comes after it: the members after first, the later ranges in
// range's bucket, and the ranges starting inside range. Earlier members and
// ranges have recorded theirs. A range that starts at range's last point is
// the exception. It can share first's register if no basic block ends at that
// point and first's register has no bind.
void SHC_CDECL add_clashes_for_range(const lreg_cell *first,
                                     const lifetbl *range);

// Record that left's and right's registers clash, in each one's clashed list.
// A register paired with itself, or a pair already recorded, adds nothing, so
// each neighbor counts once in compute_lreg_profits.
void SHC_CDECL add_lreg_clash(const lreg_cell *left,
                              const lreg_cell *right);

// Set each register's profit to its priori less the integer mean of its
// neighbors' priori. A register with no clashes keeps its priori. Coloring
// takes the highest profit first.
void SHC_CDECL compute_lreg_profits(void);

// Return the pp of the statement that holds node: node itself or its nearest
// ancestor with IL_STATEMENT_ROOT.
int SHC_CDECL statement_pp(il_node *node);

// Copy g_lreg_list into g_lreg_table from entry 1, and set g_lreg_count to
// its length. Then sort the table by profit, highest first. Registers of
// equal profit can change order.
void SHC_CDECL sort_lregs_by_profit(void);

// Sort g_lreg_table[left] to g_lreg_table[right] by profit, highest first,
// around g_lreg_table[pivot_idx], which must be entry left - 1. The pivot
// takes its place, and the entries on each side of it are sorted in turn.
// Registers of equal profit can change order. Under SHCMDL_DEBUG_REGALLOC each
// call first prints its arguments and the profit of every entry from 1 to
// g_lreg_count.
void SHC_CDECL sort_lregs(int pivot_idx, int left, int right);

// Give a web passed at its last use the outgoing argument slot in pregno.
// Slots count from 1 in the bank that passes the argument, and an argument
// past the bank's argument registers keeps none. A copy binding or a call
// conflict rules it out. The argument must also be the web's only reference
// in its statement. Calls to MAC builtins and to _builtin_trapa are skipped,
// and in R10 and from R31 calls to vector builtins. R10 never preassigns a
// double. Later releases do so on the SH-4 alone. The node that heads each
// such register is marked IL_ARGUMENT_REGISTER. Each web record's lreg is set
// first, and resolve_argument_register_clashes then settles the clashes.
void SHC_CDECL assign_argument_registers(void);

// Settle the clashes among the argument registers that
// assign_argument_registers gave out. Each entry of g_lreg_table with a
// nonzero pregno is in turn the current register. The walk stops at the first
// null entry or past SHCMDL_LREG_LIMIT. The current register gives up its
// pregno when a clashing parameter arrives in a register and
// lreg_conflicts_with_call returns 0 for it. From R26 on, where floating
// argument registers exist, that test skips a floating current register
// against an integer parameter, and an integer one against a floating
// parameter. Any other clashing register with the current pregno gives up its
// own. Where floating registers exist, the same-slot test skips a pair in
// different banks. From R26 on the SH-4, a double also covers the slot above
// its own. Where a double and a float overlap so, the clashing one gives up
// its slot.
void SHC_CDECL resolve_argument_register_clashes(void);

// Return the argument slot, from 1, that node takes as an argument of its
// call. From R26 on the SH-4, argument_register_index_sh4 gives it. Otherwise
// the slot counts the arguments in node's bank, from the last back to node's
// own, without the IL_E_ARG that ends the list. With
// SHCMDL_SINGLE_FLOAT_BANK, floats form one bank, and integers and pointers
// another. Without it, the three share one. A node of any other type counts
// every argument. The last two arguments of a call to _builtin_trapa_svc get
// slot 0, and each other argument of that call a slot 2 lower.
int SHC_CDECL argument_register_index(il_node *node);

// Return that slot as the SH-4 assigns it. An integer or a pointer counts the
// integer and pointer arguments from the last back to its own. A floating
// argument takes the lowest free one of SH4_FLOAT_ARG_SLOTS floating slots,
// and a double the first free odd slot and the one after it. The slot is
// SH4_FLOAT_ARG_SLOTS + 1 when none is free. A node of any other type counts
// every argument. From R04 the arguments of a call to _builtin_trapa_svc
// take argument_register_index's adjustment. Before, they count as any other
// call's do.
int SHC_CDECL argument_register_index_sh4(il_node *node);

// Try to keep each unassigned parameter web in its incoming register.
// assign_argument_registers has already given out the outgoing slots. A call
// conflict also rules out the incoming register. A web that starts with a
// definition takes the parameter from the first use it reaches. pregno counts
// slots from 1 in each bank, to SHCMDL_GPR_ARG_REGS or to g_float_arg_regs.
// In R10 a double competes for a general slot where floating registers exist.
// From R26 a double qualifies on the SH-4 alone, where it also covers the next
// slot.
void SHC_CDECL assign_parameter_registers(void);

// Return the incoming argument slot, from 1, of the parameter that node
// names. From R26 on the SH-4, parameter_register_index_sh4 gives it.
// Otherwise the slot counts the parameters in node's bank, from the last in
// order_params_stack_then_register's order back to node's own, with the banks
// of argument_register_index.
int SHC_CDECL parameter_register_index(il_node *node);

// Return that slot as the SH-4 assigns it. An integer or a pointer counts the
// integer and pointer parameters up to and including it. A floating parameter
// takes the lowest free one of SH4_FLOAT_ARG_SLOTS floating slots, and a
// double the first free odd slot and the one after it. Return
// SH4_FLOAT_ARG_SLOTS + 1 if no slot remains. Any other type counts every
// parameter up to and including it.
int SHC_CDECL parameter_register_index_sh4(il_node *node);

// Return 1 if a call inside one of lr's life ranges rules out an argument
// register for lr, else 0. A call to a MAC builtin or _builtin_trapa rules it
// out, and in R10 and from R31 one to a vector builtin. Any other call does
// unless lr's web is one of its arguments at the web's last use, with no other
// reference in the statement. A web passed to several calls must take the
// same slot at each. A parameter passed in another slot than the one it
// arrived in is ruled out where either slot is a register and a record lies
// in the entry block. That test walks all_next from the web's first record,
// so a later web's record counts too.
int SHC_CDECL lreg_conflicts_with_call(lreg *lr);

// Return 1 if a node other than skip_node, in the statement at stmt_pp,
// references lr's web, else 0. The references are the refchn chains from the
// cmnexp of each occurrence of each record's node.
int SHC_CDECL lreg_ref_in_statement(il_node *skip_node,
                                    int stmt_pp, lreg *lr);

// Return 1 if a call on g_call_list lies within one of reg's life ranges,
// else 0. A call to a MAC builtin does not count, nor in R10 and from R31 one
// to a vector builtin. Neither does a call through a temporary, an IL_ID with
// a negative symx.
int SHC_CDECL lreg_spans_call(lreg *reg);

// Return the node of the first def-use record of an LREG_WEB reg, or the node
// of the first use of an LREG_EXPRESSION's value. Return null for any other
// set.
il_node *SHC_CDECL lreg_node(lreg *reg);

// Deal the general register slots, from 1 to g_int_reg_count, to the
// registers of g_lreg_table that have no pregno. Each slot goes, in table
// order, to each register that no clashing register holds it for. Then give
// each web still without a slot a negative memory number, which webs that do
// not clash share. A parameter passed on the stack keeps a pregno of 0. Where
// floating registers exist, assign_float_registers deals the floating values.
// Then add_memory_lregs adds the memory objects, and write_lreg_numbers
// numbers every register in the tree.
void SHC_CDECL assign_physical_registers(void);

// Try the unassigned floating values in g_lreg_table order for each slot from
// 1 up. Values with disjoint lifetimes can share a slot. A positive pregno
// holds the slot until write_register_allocation_table maps it through
// g_preg_map_float or g_preg_map_double. Then give each eligible web still
// without a slot its own negative memory number, counting down from mem_id.
// Return the next free number, for add_memory_lregs. A slot past the argument
// registers needs a priori of MIN_SAVED_FPR_PRIORITY. Where
// register_pragma_bits is ATTR_REGSAVE, #pragma regsave alone, only the
// argument slots are dealt. With noregalloc_bit set, a value that spans a call
// takes no slot past them. A parameter's web takes no argument slot past the
// one it arrives in. Both arguments are read as chars.
int SHC_CDECL assign_float_registers(int mem_id, char noregalloc_bit,
                                     char register_pragma_bits);

// Append an LREG_MEMORY register to g_lreg_table and g_lreg_list for each
// memory object in g_mem_object_lists, bucket by bucket. Their pregnos count
// down from mem_id, the next free memory number.
// The buckets are left empty.
void SHC_CDECL add_memory_lregs(int mem_id);

// Mark used_lr's register as used in the block where each of its life ranges
// starts. A value in a floating register sets bit pregno of usefreg, and one
// in an integer register that bit of usepreg. From R26 an SH-4 double also
// sets the next bit, for the second register of its pair. used_lr->life is
// sorted first, since the block walk only moves forward.
void SHC_CDECL mark_block_register_use(lreg *used_lr);

// Load the constant or address of g_lreg_table[lreg_idx] into a new
// temporary numbered lregno, and make its references read the temporary. A
// reference that stays in its instruction keeps the constant. NO_DOM puts the
// load at the function's start. A dom_node puts it before that node's
// statement, in an IL_COMMA. Otherwise it goes before dom_block's first
// statement, or for an empty dom_block before the loop statement around its
// first successor.
// In R26 and R28 an SH-4 double loads with a low word of 0.
void SHC_CDECL materialize_constant_lreg(int lreg_idx, int lregno);

// Make node read the temporary nleaf, which holds lr's value. A node other
// than an IL_ID or IL_CONST hands this to its first operand, and an IL_ASTER
// stays as it is. Before g_regalloc_phase 3, a static object whose address lr
// holds becomes an IL_ASTER over the temporary. Otherwise an array without a
// cmnexp stays as it is, and any other node becomes an IL_ID of the temporary
// with lr's lregno. A structure, or a function being called, gets an IL_ASTER
// over it. An array, a structure or a function becomes a pointer. A literal's
// temporary is read as an int and cast back, but for a float in R10 and any
// floating type later.
void SHC_CDECL replace_with_register_temp(il_node *node, int nleaf,
                                          lreg *lr);

// Return the number of nodes at or under node with target's op and nleaf,
// other than target.
int SHC_CDECL count_matching_leaf_nodes(il_node *node,
                                        il_node *target);

// Number each register of g_lreg_table that is not LREG_INACTIVE and has a
// pregno, from 1 in table order. Each number goes to the register's lregno
// and to its occurrences' lreg, negated where the value dies. An
// LREG_EXPRESSION in a register first gets its load from
// materialize_constant_lreg. mark_block_register_use records each one whose
// pregno is a register slot.
// g_next_lregno is left one past the last number.
void SHC_CDECL write_lreg_numbers(void);

// Give target the number lregno, negated to mark a last use. stmt_node is the
// value's occurrence at or above target. Only the latest occurrence outside a
// loop qualifies, and only if the value dies in this block. Another node with
// target's op and leaf number in the statement keeps the number positive.
void SHC_CDECL set_node_lreg_number(int lregno, const_use *use,
                                    il_node *stmt_node,
                                    il_node *target);

// Mark with FR0_FACTOR the uses of root_nd's value that are factors of float
// multiply-adds, when at least two of them are. root_nd must head its DAG
// chain, or nothing is marked. A product with a factor already marked does not
// count, nor does one added to another product that has one.
void SHC_CDECL mark_fr0_fmac_uses(il_node *root_nd);

// Start g_mem_freq_list and g_mem_lreg_count afresh. Count each register left
// in memory, with a negative pregno, and record its frequency when that is
// positive.
void SHC_CDECL collect_memory_frequencies(void);

// Return lr's references, each weighted by one more than its loop depth. A web
// counts refcnt only at the DAG representative. An expression or memory value
// counts each use's refcnt, or 1 when cmnexp is null or refcnt is 0. An
// inactive register returns 0.
int SHC_CDECL memory_lreg_frequency(lreg *lr);

// Push a record of reg and frequency on the front of g_mem_freq_list, with
// reg's pregno as its original_number. collect_memory_frequencies adds the
// records in table order, so the stable sort puts the later entries first
// among ties.
void SHC_CDECL add_memory_frequency_record(lreg *reg,
                                           int frequency);

// Sort g_mem_freq_list by frequency, highest first, keeping ties in order.
// Under SHCMDL_DEBUG_REGALLOC the frequencies print before and after.
void SHC_CDECL sort_mem_freq_list(void);

// Number the memory locations by frequency. Records of g_mem_freq_list with
// the same original_number make one location, and its first record takes the
// sum of their frequencies. Once the list is sorted, each location's records
// take -n as new_number and their registers take it as pregno. n is the place
// of the location's first record in the list, and the places of its other
// records go unused. sort_lregs_by_mreg then puts the memory registers of
// g_lreg_table in the new order. g_mem_freq_list must hold a record.
void SHC_CDECL renumber_memory_locations(void);

// Sort the registers of g_lreg_table with a negative pregno by pregno, most
// negative first. They trade places only with each other, and every other
// register keeps its position. The exchange pass runs g_mem_lreg_count times,
// though one pass sorts the table, and leaves the count 0. A count of 0 on
// entry leaves the table as it is.
void SHC_CDECL sort_lregs_by_mreg(void);

// Give each block registers of its own for the values it uses most. Each
// block's statics, sorted by refcnt, offer their values to the registers the
// block leaves unused: integer registers first, then floating ones where the
// target has them. A value qualifies when its DAG head has a refcnt of
// MIN_BLOCK_REFCNT or more, every reference runs whenever the block does, and
// it has no register yet or its web went to memory. Its first reference loads
// a new temporary, which the later reads use. The new LREG_EXPRESSION
// registers go on g_lreg_table, numbered from g_next_lregno. Each bank scans
// the same list from the start. Rejecting a candidate advances the list, so a
// double can miss a register pair even if a later pair is free. R26 through
// R31 leave the second register of an SH-4 double free to the next candidate
// in the block. R32 reserves both registers and requires an even FR number.
void SHC_CDECL allocate_block_registers(void);

// Sort block->statics by each node's refcnt, highest first. Nodes of equal
// refcnt keep their order.
void SHC_CDECL sort_block_statics_by_refcnt(bblock *block);

// Number the expressions under node in expp, in tree order, from
// g_next_expp. An expression is an operand whose op is IL_CAST or above,
// and the walk descends only through the other operands. An IL_NULL operand
// of IL_RETURN gets no number, and neither does one of IL_FOR other than its
// second. The ranges in the .reg file count in these numbers.
void SHC_CDECL number_expps(il_node *node);

// Give each register in g_lreg_table its exp_area, the expressions through
// which it is live, sorted and merged. The table is read from entry 1 to the
// first null one. A block temporary covers its block. Any other register needs
// a life, a pregno and a set other than LREG_INACTIVE. Each point of its life
// takes the expp of the first statement of its block at or past the point, or
// else the last. A statement without an expp takes its nearest numbered
// ancestor's. A range goes when either end's block has no statements.
void SHC_CDECL set_expression_life(void);

// Sort the ranges from head by start, lowest first, and merge each pair that
// overlaps. Each range's ends are put in order first. With expression_numbers
// 1, adjacent ranges merge too, and leading ranges that start at 0 take the
// next range's place. Expression number 0 stands for no expression. Values
// move between cells, so head stays the list's first cell, where the caller
// keeps it. Where every range starts at 0, the walk reads through a null
// next.
void SHC_CDECL sort_and_merge_ranges(exp_range *head,
                                     int expression_numbers);

// Write the current function's .reg entries: the header, an entry for each
// register of g_lreg_table, and the trailer. set_expression_life gives the
// registers their ranges first. A positive pregno is mapped through its
// bank's order, and a negative memory number is written as it is. An address
// constant is typed TY_POINTER where its floating node would send it to a
// floating bank. renumber_memory_locations can reorder the memory registers
// after write_lreg_numbers has numbered them, so each entry carries its own
// lregno. A register that is LREG_INACTIVE or has a pregno of 0 gets no
// entry. A failed write ends the run.
void SHC_CDECL write_register_allocation_table(void);

// Write the header that opens func_symx's .reg entries, with no_alloc as
// !has_alloc and no_opt as !has_opt. An aborted optimization passes 0 for both
// and writes no entries. With no_opt set, SHCGEN gives the function's
// variables their storage as it does without optimization. It reads no_alloc
// and ignores it. A failed write ends the run.
void SHC_CDECL write_reg_header(int func_symx, int has_alloc,
                                int has_opt);

// Write the trailer that closes them: a zero logical register number, then
// func_symx again. A failed write ends the run.
void SHC_CDECL write_reg_trailer(int func_symx);

// Write reg's count of expression ranges, then each range as its first and
// last expression number. SHCASM's debug information takes a register with no
// ranges as live through the whole function. A constant loaded on entry has
// its first range extended back to expression 1, the load. A failed write ends
// the run.
void SHC_CDECL write_lreg_expression_ranges(lreg *reg);

// Write reg's symbol list: the count, then reg's own symbol and those of the
// copies on its bakbind list. Only symbols above 0 are written, but a symbol
// of 0 still counts as reg's own. Counting through reg->bind and writing
// through reg agree, because every active register with a binding is its own
// root. A failed write ends the run.
void SHC_CDECL write_lreg_symbols(lreg *reg);

// Return the symbol index of the identifier reg stands for, or -1. The
// identifier of a web, active or LREG_INACTIVE, is at its first record's
// node. A memory register's, or an expression's that is no block temporary,
// is at its first use's node. Where that node is no IL_ID, the identifier is
// its first operand, or that operand's first operand, whose op goes untested.
// A missing first operand returns -1, and so does a block temporary.
short SHC_CDECL get_lreg_symx(lreg *reg);

// Under SHCMDL_DEBUG_SKIP_REGALLOC, give each temporary, auto and register
// local in node's tree a logical register of its own, in postorder, and write
// its noalloc_rec. g_lreg_count numbers the registers, and g_int_reg_count
// deals R14 down to R4, then memory numbers from -1 down. Each IL_ID of the
// variable takes the number in lreg. The variables go on g_noalloc_leaf_regs,
// which the caller frees. A failed write goes unreported.
void SHC_CDECL assign_registers_without_allocation(il_node *node);

// Print each logical register under title. Once g_lreg_table is filled, the
// registers come in table order with their index. Before that they come in
// g_lreg_list order with index 0.
void SHC_CDECL dump_logical_register_list(char *title);

// Print title, then each record of web's chain along next: its block's number
// and its node's program point, with their addresses.
void SHC_CDECL dump_web_chain(dutbl *web, char *title);

// Print reg's fields, after title if there is one, with index as its logical
// register number. reg's life ranges are left sorted.
void SHC_CDECL dump_lreg(int index, lreg *reg, char *title);

// Free the current function's register allocation tables and leave each
// empty: g_lifehash_buckets below g_next_pp, g_lreg_list, g_const_data_list,
// the statics of each block along g_f_chain, g_call_list and g_mem_freq_list.
// A register's life links, clash cells and expression ranges go with it, as
// do a candidate's uses. g_lreg_table is zeroed from entry 1, one entry per
// register freed.
void SHC_CDECL free_register_allocation_tables(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(life_link) == 0x08 && sizeof(exp_range) == 0x0c &&
                      sizeof(mem_freq) == 0x1c &&
                      SHC_OFFSETOF(mem_freq, next) == 0x0c &&
                      sizeof(noalloc_leaf) == 0x10 &&
                      sizeof(reg_file_header) == 0x04 &&
                      sizeof(reg_file_trailer) == 0x04 &&
                      sizeof(noalloc_rec) == 0x06,
                  shcmdl_regalloc_layout);
#else
SHC_STATIC_ASSERT(sizeof(reg_file_header) == 0x04 &&
                      sizeof(reg_file_trailer) == 0x04 &&
                      sizeof(noalloc_rec) == 0x06,
                  shcmdl_regalloc_wire_layout);
#endif

#endif // SHCMDL_REGALLOC_H
