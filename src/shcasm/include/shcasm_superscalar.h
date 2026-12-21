// The SH-4's superscalar scheduler, in R26 and later. It gathers a block's
// instructions into a window, builds their dependence graph and orders them
// for issue, two in a cycle where their execution groups allow.
#ifndef SHCASM_SUPERSCALAR_H
#define SHCASM_SUPERSCALAR_H

#include "shcasm_types.h"

#if SHC_RELEASE >= 5026

#define SHCASM_SS_WINDOW_ENTRIES 32
#define SHCASM_SS_LAST_ENTRY 31
#define SHCASM_SS_REGISTER_SLOTS 24
#define SHCASM_SS_TEXT_BYTES 64
#define SHCASM_SS_MEM_BYTES 32
#define SHCASM_SS_FMT_BYTES 512

// Execution groups, which index g_ss_group_names. A MOV of 1, 2 or 4 bytes has
// the group 1, 2 or 3 past LOAD or STORE, and an FMOV of any width has LOAD or
// STORE itself. Group LS is an FR move and the like.
#define SHCASM_SS_GROUP_EX 1
#define SHCASM_SS_GROUP_FE 2
#define SHCASM_SS_GROUP_MT 3
#define SHCASM_SS_GROUP_CO 4
#define SHCASM_SS_GROUP_CB 5
#define SHCASM_SS_GROUP_BR 6
#define SHCASM_SS_GROUP_LS 7
#define SHCASM_SS_GROUP_LOAD 12
#define SHCASM_SS_GROUP_LAST_LOAD 16
#define SHCASM_SS_GROUP_STORE 17
#define SHCASM_SS_GROUP_LAST_STORE 21
#define SHCASM_SS_IS_LOAD(entry)                                               \
    (g_ss_entries[entry].exec_group >= SHCASM_SS_GROUP_LOAD &&                 \
     g_ss_entries[entry].exec_group <= SHCASM_SS_GROUP_LAST_LOAD)
#define SHCASM_SS_IS_STORE(entry)                                              \
    (g_ss_entries[entry].exec_group >= SHCASM_SS_GROUP_STORE &&                \
     g_ss_entries[entry].exec_group <= SHCASM_SS_GROUP_LAST_STORE)

// Pipelines, which index g_ss_pipe_names and only the trace reads. A name's
// digit counts the cycles between its stages, so F2S is F--S.
#define SHCASM_SS_PIPE_EAS 0
#define SHCASM_SS_PIPE_ES 1
#define SHCASM_SS_PIPE_EAFS 2
#define SHCASM_SS_PIPE_E_AF_S 3
#define SHCASM_SS_PIPE_E_A 4
#define SHCASM_SS_PIPE_EA 5
#define SHCASM_SS_PIPE_E 6
#define SHCASM_SS_PIPE_E5 8
#define SHCASM_SS_PIPE_FS 9
#define SHCASM_SS_PIPE_F2S 11
#define SHCASM_SS_PIPE_F3S 12
#define SHCASM_SS_PIPE_F6S 15
#define SHCASM_SS_PIPE_F7S 16
#define SHCASM_SS_PIPE_F9S 18
#define SHCASM_SS_PIPE_F10S 19
#define SHCASM_SS_PIPE_F22S 20
#define SHCASM_SS_PIPE_F23S 21

// Whether c is not a text's NUL. VC4.1 loads the character and tests the
// register only for an unsigned comparison, as R32 to R03 have it. The plain
// one compares the byte in memory, 2 to 4 bytes shorter.
#if SHC_VC4 && SHC_RELEASE >= 5031
#define SHCASM_SS_HAS_CHAR(c) ((unsigned int)(c) > 0)
#else
#define SHCASM_SS_HAS_CHAR(c) ((c) != 0)
#endif

// The index i of an array within an entry or a row. R26 loads the index before
// it scales the entry's. VC4.1 does so at /Od only for an index that is a sum,
// and at no other spelling we tried.
#if SHC_VC4 && SHC_RELEASE == 5026
#define SHCASM_SS_SLOT(i) ((i) + 0)
#else
#define SHCASM_SS_SLOT(i) (i)
#endif

// What dump_superscalar_schedule_table prints: the dependence graph, the
// window timed in its own order, the window in issue order, or from R31 the
// memory accesses' resolved addresses.
#define SHCASM_SS_DUMP_DEPENDENCIES 0
#define SHCASM_SS_DUMP_UNSCHEDULED 1
#define SHCASM_SS_DUMP_SCHEDULED 2
#define SHCASM_SS_DUMP_MEMORY 3

// An instruction in the window.
//
// issue_order is its place in the new order, or -1 until it has one, and
// scheduled is 1 once it does. src_regs and dst_regs list src_count and
// dst_count registers that it reads and writes, one FR at a time for a wider
// FPU register. latency is in cycles. height is the length in cycles of the
// longest path from here to the window's end.
//
// expr_def and mem_expr are its effect as target=value texts. expr_def holds
// two of them, where an address register changes as well. Before R31 nothing
// reads either. From R31 resolve_superscalar_mem_expr expands mem_expr into
// resolved_mem_expr, sets alias_done, and sets alias_unknown where it can't.
// displacement is the constant part of that address.
//
// The masks hold the entry's successors and predecessors in the graph, a
// g_ss_bit_mask bit for each. A true edge is a read of what the earlier entry
// writes, an anti edge a write of what it reads, and an out edge a second
// write or an order between memory accesses.
typedef struct shcasm_ss_entry {
    shcasm_inst_record rec;
    char issue_order;
    char scheduled;
    char op1_reg;
    char op2_reg;
    char op1_mode;
    char op2_mode;
    char src_count;
    char dst_count;
    char src_regs[SHCASM_SS_REGISTER_SLOTS];
    char dst_regs[SHCASM_SS_REGISTER_SLOTS];
    char latency;
    char exec_group;
    char alias_done;
#if SHC_RELEASE >= 5031
    char alias_unknown;
    int displacement;
#else
    char pad_53;
#endif
    int height;
    char expr_def[SHCASM_SS_TEXT_BYTES];
    char mem_expr[SHCASM_SS_MEM_BYTES];
    char true_succ_cnt;
    char true_pred_cnt;
    short pad_ba;
    unsigned int true_succ_mask;
    unsigned int true_pred_mask;
    char anti_succ_cnt;
    char anti_pred_cnt;
    short pad_c6;
    unsigned int anti_succ_mask;
    unsigned int anti_pred_mask;
    char out_succ_cnt;
    char out_pred_cnt;
    short pad_d2;
    unsigned int out_succ_mask;
    unsigned int out_pred_mask;
    char *resolved_mem_expr;
} shcasm_ss_entry;

// An entry of the window as a candidate for issue: its index idx, whether it
// is done, and the cycle it issues in.
typedef struct shcasm_ss_order {
    char done;
    char idx;
    short pad_02;
    int height;
    int cycle;
} shcasm_ss_order;

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5031
#define SHCASM_SS_ALIAS_EXTRA 4
#else
#define SHCASM_SS_ALIAS_EXTRA 0
#endif
SHC_STATIC_ASSERT(
    sizeof(shcasm_ss_entry) ==
            0xe0 + SHCASM_REC_EXTRA + SHCASM_SS_ALIAS_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, issue_order) == 0x18 + SHCASM_REC_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, src_regs) == 0x20 + SHCASM_REC_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, dst_regs) == 0x38 + SHCASM_REC_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, latency) == 0x50 + SHCASM_REC_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, height) ==
            0x54 + SHCASM_REC_EXTRA + SHCASM_SS_ALIAS_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, expr_def) ==
            0x58 + SHCASM_REC_EXTRA + SHCASM_SS_ALIAS_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, mem_expr) ==
            0x98 + SHCASM_REC_EXTRA + SHCASM_SS_ALIAS_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, true_succ_mask) ==
            0xbc + SHCASM_REC_EXTRA + SHCASM_SS_ALIAS_EXTRA &&
        SHC_OFFSETOF(shcasm_ss_entry, resolved_mem_expr) ==
            0xdc + SHCASM_REC_EXTRA + SHCASM_SS_ALIAS_EXTRA &&
        sizeof(shcasm_ss_order) == 0x0c,
    shcasm_superscalar_layouts);
#endif

// The window runs from entry 0 to g_pipeline_window_last_index.
// g_ss_cur_index is the entry that analyze_superscalar_instruction works on.
extern shcasm_ss_entry g_ss_entries[SHCASM_SS_WINDOW_ENTRIES];
extern signed char g_ss_cur_index;

// g_ss_orders holds the candidates, tallest first once scheduling starts. The
// trace sorts them by idx again. g_ss_pipe_kinds holds each entry's
// SHCASM_SS_PIPE_ number.
extern shcasm_ss_order g_ss_orders[SHCASM_SS_WINDOW_ENTRIES];
extern int g_ss_pipe_kinds[SHCASM_SS_WINDOW_ENTRIES];

// Entry n is bit 31 - n of a dependence mask.
extern unsigned int g_ss_bit_mask[SHCASM_SS_WINDOW_ENTRIES];
#define SHCASM_SS_ADD_EDGE(kind, from, to)                                     \
    g_ss_entries[from].kind##_succ_mask |= g_ss_bit_mask[to];                  \
    g_ss_entries[from].kind##_succ_cnt++;                                      \
    g_ss_entries[to].kind##_pred_mask |= g_ss_bit_mask[from];                  \
    g_ss_entries[to].kind##_pred_cnt++

// The record that ended a window, while g_ss_has_pending_rec is 1. It passes
// on alone after the window.
extern shcasm_inst_record g_ss_pending_rec;
extern char g_ss_has_pending_rec;

// g_ss_drain_index of the window's g_ss_drain_limit records are out, and
// g_sched_drain_mode is 1 until the rest are. The record pass starts with
// g_sched_init_flag 0, which empties the window. g_superscalar_eof is 1 once
// the input has ended with records in the window. Once they are out, the next
// call of read_next_backend_record clears it and reads nothing.
extern int g_ss_drain_index;
extern int g_ss_drain_limit;
extern int g_sched_drain_mode;
extern int g_sched_init_flag;
extern int g_superscalar_eof;

// The first register of each operand's bank. Nothing asks for them.
extern char g_ss_op1_bank;
extern char g_ss_op2_bank;

// The trace's file, and the buffer that holds each piece of it. The record pass
// opens the file from R31 on. R26 and R28 never do, so their trace goes to a
// null stream.
extern shc_file *g_ss_trace_fp;
extern char g_ss_fmt_buf[SHCASM_SS_FMT_BYTES];

extern char g_ss_sort_scratch[SHCASM_SS_REGISTER_SLOTS];

// Names by opcode, register, execution group and pipeline.
extern char *g_ss_opcode_names[];
extern char *g_ss_reg_names[];
extern char *g_ss_group_names[];
extern char *g_ss_pipe_names[];
#if SHC_RELEASE >= 5031
extern char g_dbg_hex_digits[];
#endif

// The trace's texts.
extern char g_str_ss_hdr0[], g_str_ss_hdr1[], g_str_ss_hdr2[];
extern char g_str_ss_hdr3[], g_str_ss_hdr4[], g_str_ss_sep1[];
extern char g_str_ss_sep2[], g_str_ss_orig[], g_str_ss_sched[];
extern char g_str_ss_ev1[], g_str_ss_ev2[], g_str_ss_ev3[];
extern char g_str_ss_ev4[], g_str_ss_ev5[], g_str_ss_ev6[];
extern char g_str_ss_row[], g_str_ss_evrow[], g_str_ss_path[];
extern char g_str_ss_nl2[], g_str_ss_pipe[], g_str_ss_grp[], g_str_ss_lat[];
extern char g_str_ss_dots0[], g_str_ss_dots1[], g_str_ss_dots2[];
extern char g_str_ss_dots3[], g_str_ss_dots4[], g_str_ss_dots5[];
extern char g_str_ss_dots6[], g_str_ss_dots7[];
extern char g_str_ss_reg0[], g_str_ss_reg1[];
extern char g_str_ss_num1[], g_str_ss_num2[], g_str_ss_num3[];
extern char g_str_ss_num5[], g_str_ss_num6[], g_str_ss_num7[];
extern char g_str_ss_sp0[], g_str_ss_sp1[], g_str_ss_sp2[], g_str_ss_sp3[];
extern char g_str_ss_sp4[], g_str_ss_sp5[], g_str_ss_sp6[], g_str_ss_sp7[];
extern char g_str_ss_sp8[], g_str_ss_sp9[], g_str_ss_sp10[], g_str_ss_sp11[];

extern char g_str_ss_op1_0[], g_str_ss_op1_1[], g_str_ss_op1_2[];
extern char g_str_ss_op1_3[], g_str_ss_op1_4[], g_str_ss_op1_5[];
extern char g_str_ss_op1_6[], g_str_ss_op1_7[], g_str_ss_op1_8[];
extern char g_str_ss_op1_9[];
extern char g_str_ss_op2_0[], g_str_ss_op2_1[], g_str_ss_op2_2[];
extern char g_str_ss_op2_3[], g_str_ss_op2_4[], g_str_ss_op2_5[];
extern char g_str_ss_op2_6[], g_str_ss_op2_7[], g_str_ss_op2_8[];
extern char g_str_ss_op2_9[];

#if SHC_RELEASE >= 5031
extern char g_str_ss_on[], g_str_ss_off[], g_str_ss_evname[];
extern char g_str_ss_imm_op1[];
extern char g_str_ss_disp_op1_4[], g_str_ss_disp_op1_6[], g_str_ss_disp_op1_7[];
extern char g_str_ss_disp_op2_4[], g_str_ss_disp_op2_6[], g_str_ss_disp_op2_7[];
extern char g_str_ss_mov_row[], g_str_ss_mov_b[], g_str_ss_mov_w[];
extern char g_str_ss_mov_l[];
extern char g_str_ss_dep_title[], g_str_ss_dep_headings[], g_str_ss_dep_row[];
extern char g_str_ss_dep_separator[], g_str_ss_dep_separator_reg[];
extern char g_str_ss_dep_assign[], g_str_ss_dep_move[], g_str_ss_dep_update[];
extern char g_str_ss_dep_plus[], g_str_ss_dep_add[], g_str_ss_dep_add_neg[];
extern char g_str_ss_dep_add1[], g_str_ss_dep_add2[], g_str_ss_dep_add4[];
extern char g_str_ss_dep_add8[];
extern char g_str_ss_dep_sub1[], g_str_ss_dep_sub2[], g_str_ss_dep_sub4[];
extern char g_str_ss_dep_sub8[];
extern char g_str_ss_dep_pc[], g_str_ss_dep_gbr[], g_str_ss_dep_indirect[];
extern char g_str_ss_dep_index[], g_str_ss_dep_index_r0[];
extern char g_str_ss_dep_load[], g_str_ss_dep_load_reg[],
    g_str_ss_dep_load_r0[];
extern char g_str_ss_dep_load_pc[], g_str_ss_dep_load_pc_r0[];
extern char g_str_ss_dep_load_index_r0[];
extern char g_str_ss_dep_store[], g_str_ss_dep_store_gbr_r0[];
extern char g_str_ss_dep_end_addr[], g_str_ss_dep_end_reg[];
#endif

// Before R31, each piece of an effect's text, in the analysis's order.
extern char g_str_ssa_00[], g_str_ssa_01[], g_str_ssa_02[], g_str_ssa_03[];
extern char g_str_ssa_04[], g_str_ssa_05[], g_str_ssa_06[], g_str_ssa_07[];
extern char g_str_ssa_08[], g_str_ssa_09[], g_str_ssa_10[], g_str_ssa_11[];
extern char g_str_ssa_12[], g_str_ssa_13[], g_str_ssa_14[], g_str_ssa_15[];
extern char g_str_ssa_16[], g_str_ssa_17[], g_str_ssa_18[], g_str_ssa_19[];
extern char g_str_ssa_20[], g_str_ssa_21[], g_str_ssa_22[], g_str_ssa_23[];
extern char g_str_ssa_24[], g_str_ssa_25[], g_str_ssa_26[], g_str_ssa_27[];
extern char g_str_ssa_28[], g_str_ssa_29[], g_str_ssa_30[], g_str_ssa_31[];
extern char g_str_ssa_32[], g_str_ssa_33[], g_str_ssa_34[], g_str_ssa_35[];
extern char g_str_ssa_36[], g_str_ssa_37[], g_str_ssa_38[], g_str_ssa_39[];
extern char g_str_ssa_40[], g_str_ssa_41[], g_str_ssa_42[], g_str_ssa_43[];
extern char g_str_ssa_44[], g_str_ssa_45[], g_str_ssa_46[], g_str_ssa_47[];
extern char g_str_ssa_48[], g_str_ssa_49[], g_str_ssa_50[], g_str_ssa_51[];
extern char g_str_ssa_52[], g_str_ssa_53[], g_str_ssa_54[], g_str_ssa_55[];
extern char g_str_ssa_56[];

// Copy the next record of the code to dst, in its new order, and return dst.
// Return 0 at the end of the input. A window ends when it is full, or before a
// record that must stay where it is: one that is no instruction, a branch, a
// call, a return, TAS, PREF, SLEEP, TRAPA, an LDC to SR or VBR, an instruction
// with SHCASM_SCHEDULE_BARRIER, and from R31 an ADD to R15. That record passes
// on alone after the window. A window of one instruction passes on unscheduled.
//
// At the end of the input the window's records drain without being scheduled.
// g_pipeline_window_last_index then still holds their count. So the drain sorts
// them, and the slot after them, by the issue_order values of earlier
// windows.
shcasm_inst_record *SHC_CDECL
read_next_superscalar_scheduled_record(shcasm_inst_record *dst);

// Copy the window's next record in issue order to dst and return dst. Only a
// window's first call finds entries to sort. The last clears
// g_sched_drain_mode and g_ss_drain_index.
shcasm_inst_record *SHC_CDECL
drain_superscalar_scheduled_record(shcasm_inst_record *dst);

// Give each entry of the window its issue_order. A window of one entry is left
// alone. Under SHCASM_TRACE_SCHEDULER, time the window in its own order too.
void SHC_CDECL schedule_superscalar_block(void);

// Sort each entry's registers, lowest first, and build the graph and the
// heights. Each definition gets a true edge to every read before the next
// definition, an out edge to that definition, and an anti edge from every
// read since the one before. A store that steps its address register gets an
// out edge from each earlier load that reads the register, unless the load is
// from @(disp,PC). add_superscalar_mem_store_deps orders the rest. Print the
// graph under SHCASM_TRACE_SCHEDULER.
//
// A height is the larger of two sums: the latency, or 1 if that is 0, on top
// of the tallest true successor, and 1 on top of the tallest anti successor.
// An out edge adds nothing.
void SHC_CDECL build_superscalar_dep_graph(void);

// Time the window in its own order, put entry i's cycle in g_ss_orders[i].cycle
// and print the SHCASM_SS_DUMP_UNSCHEDULED view. An entry issues once the
// latency of every predecessor has passed, whatever the edge. The next one
// joins it in the same cycle if it is ready too and
// check_superscalar_issue_conflict lets the two pair.
void SHC_CDECL simulate_unscheduled_cycles(void);

// Give each entry its issue_order and its cycle, tallest first. A cycle issues
// the first candidate that is ready, then the first other one that can pair
// with it. An entry is ready once its predecessors have issued and its true
// predecessors' latencies have passed. Give up after 200 cycles, and leave -1
// in the entries that remain, which sorts them first. Print the
// SHCASM_SS_DUMP_SCHEDULED view under SHCASM_TRACE_SCHEDULER.
void SHC_CDECL assign_superscalar_issue_order(void);

// Return 0 if second can issue in the same cycle after first, and 0xff if not.
// Group CO never pairs. Nor do two of EX, two of FE or two memory accesses,
// with group LS among them. CB can't come first, and BR can't come before BR
// or CB.
int SHC_CDECL check_superscalar_issue_conflict(int first,
                                               int second);

// Clear what scheduling writes in each entry of the window, with -1 for
// issue_order. Keep rec, its operands and the resolved_mem_expr pointer.
void SHC_CDECL reset_superscalar_entries(void);

// Fill in entry g_ss_cur_index: its registers, latency, execution group,
// pipeline and effect. An opcode with no case keeps what
// reset_superscalar_entries left, and the pipeline of an earlier window.
void SHC_CDECL analyze_superscalar_instruction(void);

// Add reg to the registers that entry g_ss_cur_index reads or writes. A DR,
// an FV or XMTRX adds each FR it covers. An XD adds the FRs of the same
// numbers, and XMTRX adds FR0 to FR15, though both lie in the XF bank.
void SHC_CDECL add_superscalar_src_reg(char reg);
void SHC_CDECL add_superscalar_dst_reg(char reg);

// Set entry g_ss_cur_index's latency, group, pipeline and texts. Both texts
// are SHCASM_SS_TEXT_BYTES long. mem_expr has room for half of its text, and
// the other half lands on the edge fields after it, from true_succ_cnt to
// out_succ_mask.
void SHC_CDECL set_superscalar_entry_info(char latency, char exec_group,
                                          int pipe_kind, const char *expr_def,
                                          const char *mem_expr);

// With bank_mode 0, store rec's operands in the window's newest entry, and turn
// @(0,Rn) without a label into @Rn in rec itself. A missing operand, a branch's
// label and TRAPA's immediate get register 0 and SHC_EA_NONE. Otherwise set
// g_ss_op1_bank and g_ss_op2_bank instead, to 0 for a register outside the
// FPU's banks. The only caller passes 0.
void SHC_CDECL init_superscalar_operand_info(shcasm_inst_record *rec,
                                             char bank_mode);

// Print the SHCASM_SS_DUMP_ view of the window to g_ss_trace_fp.
//
// The SHCASM_SS_DUMP_DEPENDENCIES view gives an entry two lines. The first has
// the registers it reads, its successors by kind of edge, its group and its
// latency. The second has the registers it writes, its predecessors, its height
// and, from R31, whether alias_unknown is set. A timed view indents a row's
// pipeline by its cycle.
//
// In the SHCASM_SS_DUMP_SCHEDULED view, an entry that
// assign_superscalar_issue_order gave up on leaves a row with no entry, and the
// search for it runs past the window.
void SHC_CDECL dump_superscalar_schedule_table(char mode);

// Print the entry's operands and pad them to 18 characters. Longer operands
// get 256 spaces less the excess. An entry without operands prints only the
// pad, but before R31 each missing operand prints as R0.
void SHC_CDECL print_superscalar_entry_operands(signed char entry);

// Add an out edge between each store and every other memory access of the
// window, from the earlier to the later.
//
// Before R31, a store is one by its group, and group LS counts as an access
// too. From R31 a store is also an entry that writes an operand in memory. An
// access is a load or a store by its group, or an entry with an operand in
// memory, unless its mem_expr holds "PC". Each address is resolved first, and
// an edge is left out where check_superscalar_mem_disjoint allows. It never
// does, since that takes a "PC" of its own. Print the SHCASM_SS_DUMP_MEMORY
// view under SHCASM_TRACE_SCHEDULER, and free the resolved texts of all but the
// window's last entry.
void SHC_CDECL add_superscalar_mem_store_deps(void);

// Expand the entry's mem_expr into resolved_mem_expr and set alias_done. Walk
// back over the earlier entries and replace the target of each effect by its
// value, so that the text comes to name the registers of the window's start.
//
// Before R31 nothing calls this. The text starts as mem_expr itself, and the
// walk stops at the first entry without a text.
//
// From R31 the text starts as a copy of what follows mem_expr's '=', which for
// a store is the value and not the address. displacement adds up the immediates
// and the steps of @Rn+ and @-Rn met on the way. It starts with the entry's own
// constant, and scales that of an @(disp,Rn) by the access's size though it is
// in bytes already. An entry without a text that writes a register the text
// names sets alias_unknown, as does an empty mem_expr. Each replacement leaks
// the text before it. No memory reports SHC_MSG_MEMORY_OVERFLOW, which ends the
// run.
void SHC_CDECL resolve_superscalar_mem_expr(signed char entry);

// Return 0xff if the two entries' addresses can't overlap, and 0 if they may.
//
// Before R31 nothing calls this. It takes two positive op1 index_reg values
// whose ranges, as long as each access, don't meet. Both texts must split at
// '+', '-' and '=' into as many terms.
//
// From R31 both resolved texts must name as many registers, at least one, and
// second's mem_expr must hold "PC". Nothing compares the registers or the
// displacements. An empty mem_expr or an alias_unknown in either entry gives
// 0.
int SHC_CDECL check_superscalar_mem_disjoint(signed char first,
                                             signed char second);

// Return a copy of src with its first pat replaced by rep, or 0 if src has no
// pat. The caller frees it. No memory gives 0 before R31. From R31 it reports
// SHC_MSG_MEMORY_OVERFLOW, which ends the run.
char *SHC_CDECL replace_substring_alloc(const char *src,
                                        const char *pat,
                                        const char *rep);

#if SHC_RELEASE >= 5031
// Copy each register in expr to a row of names, with its angle brackets, and
// return their count. Empty every row first. Return 0 if expr has an '@' past
// its first byte, since part of the address then comes from memory. The cursor
// is a signed char, so the original takes an expr of 127 bytes at most. The
// native build returns 0 for a longer one or a null, and for a 65th register or
// a name that doesn't fit its row.
signed char SHC_CDECL scan_superscalar_registers(const char *expr,
                                                 char names[64][12]);
#endif

// Sort count elements of elem_size bytes at base by compare, which returns a
// value below, at or above 0. Elements that compare equal may change places.
void SHC_CDECL sort_array(void *base, int count,
                          int elem_size,
                          int(SHC_CDECL *compare)(const void *,
                                                         const void *));

// Sort elements lo to hi of ctx's array, which count from 1, around the middle
// one. Recurse into the smaller part and loop on the larger.
void SHC_CDECL quicksort_range(int lo, int hi,
                               shcasm_sort_ctx *ctx);

// Orders for sort_array: chars lowest first, shcasm_ss_order by height, highest
// first, and by idx, lowest first, and shcasm_ss_entry by issue_order, lowest
// first. Each returns -1, 0 or 1 as a sorts before, with or after b.
int SHC_CDECL compare_bytes(const void *a, const void *b);
int SHC_CDECL compare_order_entries_by_height(const void *a,
                                              const void *b);
int SHC_CDECL compare_order_entries_by_index(const void *a,
                                             const void *b);
int SHC_CDECL compare_superscalar_entries_by_issue_order(const void *a,
                                                         const void *b);

#endif // SHC_RELEASE >= 5026

#endif // SHCASM_SUPERSCALAR_H
