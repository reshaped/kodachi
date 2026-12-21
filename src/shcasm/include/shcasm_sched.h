// The single-issue scheduler. It reorders the instructions of a window to
// avoid stalls. It serves every CPU but the SH-4, and in R10 the SH-4 too,
// since that release has no superscalar scheduler.
#ifndef SHCASM_SCHED_H
#define SHCASM_SCHED_H

#include "shcasm_types.h"

// The number of an operand's register. R26 and R28 build both schedulers
// unoptimized, and mask the number where the other releases load it as an
// unsigned char.
#if SHC_VC4 && (SHC_RELEASE == 5026 || SHC_RELEASE == 5028)
#define SHCASM_EA_REG(ea) ((ea)->reg & 0xffU)
#else
#define SHCASM_EA_REG(ea) ((unsigned char)(ea)->reg)
#endif

// Whether an operand is in memory. Its mode then names neither a register
// nor an immediate. MOVA's operand and a jump's @Rn count, though neither is
// loaded.
#define SHCASM_IN_MEMORY(ea)                                                   \
    (SHCASM_EA_MODE(ea) != SHC_EA_REG &&                                       \
     SHCASM_EA_MODE(ea) != SHC_EA_CONTROL &&                                   \
     SHCASM_EA_MODE(ea) != SHC_EA_SYSTEM &&                                    \
     SHCASM_EA_MODE(ea) != SHC_EA_FPUL &&                                      \
     SHCASM_EA_MODE(ea) != SHC_EA_FPSCR &&                                     \
     SHCASM_EA_MODE(ea) != SHC_EA_IMMEDIATE)

// Entries in a window, and slots for edges between them. A window has at most
// 496 edges, one for each pair of entries.
#define SHCASM_PIPELINE_WINDOW_SIZE 32
#define SHCASM_PIPELINE_EDGE_COUNT 992

// Bits of an entry's flags, which order it against the window's other memory
// accesses. A barrier and an entry that writes R15 count as writes.
#define SHCASM_PIPELINE_MEMORY_READ 0x8000
#define SHCASM_PIPELINE_MEMORY_WRITE 0x4000

// An entry's next_sched before it is scheduled, and in the last entry of the
// scheduled list.
#define SHCASM_PIPELINE_UNSCHEDULED (-1)
#define SHCASM_PIPELINE_LIST_END (-2)

// An instruction in the window. def_mask and use_mask hold the registers it
// writes and reads, a g_register_bit_masks bit for each. Word 0 covers R0 to
// FR15, and word 1 SR and the registers after it. The entry's edges start at
// g_pipeline_edges[first_edge], or it has none at -1. pred_count counts the
// entries still ahead of it. In R10, issue_group is the group its
// instruction format issues in, or -1.
typedef struct shcasm_pipeline_entry {
    shcasm_inst_record rec;
    unsigned int def_mask[2];
    unsigned int use_mask[2];
    short flags;
    short first_edge;
    short pred_count;
    short next_sched;
#if SHC_RELEASE == 5010
    short issue_group;
    short field_32;
#endif
} shcasm_pipeline_entry;

// An edge to target, an entry that must wait. next is the index of the same
// entry's next edge, or -1.
typedef struct shcasm_pipeline_edge {
    short target;
    short next;
} shcasm_pipeline_edge;

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE == 5010
#define SHCASM_PIPELINE_ENTRY_SIZE 0x34
#else
#define SHCASM_PIPELINE_ENTRY_SIZE (0x30 + SHCASM_REC_EXTRA)
#endif
SHC_STATIC_ASSERT(sizeof(shcasm_pipeline_entry) == SHCASM_PIPELINE_ENTRY_SIZE &&
                      SHC_OFFSETOF(shcasm_pipeline_entry, def_mask) ==
                          0x18 + SHCASM_REC_EXTRA &&
                      SHC_OFFSETOF(shcasm_pipeline_entry, use_mask) ==
                          0x20 + SHCASM_REC_EXTRA &&
                      SHC_OFFSETOF(shcasm_pipeline_entry, flags) ==
                          0x28 + SHCASM_REC_EXTRA &&
                      SHC_OFFSETOF(shcasm_pipeline_entry, first_edge) ==
                          0x2a + SHCASM_REC_EXTRA &&
                      SHC_OFFSETOF(shcasm_pipeline_entry, pred_count) ==
                          0x2c + SHCASM_REC_EXTRA &&
                      SHC_OFFSETOF(shcasm_pipeline_entry, next_sched) ==
                          0x2e + SHCASM_REC_EXTRA &&
                      sizeof(shcasm_pipeline_edge) == 0x04 &&
                      SHC_OFFSETOF(shcasm_pipeline_edge, target) == 0x00 &&
                      SHC_OFFSETOF(shcasm_pipeline_edge, next) == 0x02,
                  shcasm_pipeline_layouts);
#endif

// The window runs from entry 0 to g_pipeline_window_last_index, which is -1
// when a load finds nothing. The superscalar scheduler counts its own window
// in the same variable, and shares g_pipeline_reload_pending.
extern shcasm_pipeline_entry g_pipeline_window[];
extern int g_pipeline_window_last_index;
extern shcasm_pipeline_edge g_pipeline_edges[];
extern int g_pipeline_edge_count;

// The ends of the scheduled list, both -1 while it is empty.
extern int g_pipeline_first_scheduled;
extern int g_pipeline_last_scheduled;

// g_pipeline_window_ends_block is 1 for a window that ends a block. Once such
// a window drains, g_pipeline_reload_pending has the next read load another.
// g_pipeline_input_exhausted is 1 once the window holds the last record, and
// g_pipeline_end_of_stream once that record has been read out. Nothing reads
// g_pipeline_drained_count, and nothing sets g_pipeline_hold but to 0.
extern int g_pipeline_window_ends_block;
extern int g_pipeline_reload_pending;
extern int g_pipeline_input_exhausted;
extern int g_pipeline_end_of_stream;
extern int g_pipeline_drained_count;
extern int g_pipeline_hold;

// The record read past the window's end, while g_pipeline_lookahead_valid is
// 1. A window that ends at a CASEJMP reads none and sets
// g_pipeline_window_ended_at_c_jmp instead.
extern shcasm_inst_record g_pipeline_lookahead_record;
extern int g_pipeline_lookahead_valid;
extern int g_pipeline_window_ended_at_c_jmp;

// The last scheduled entry's def_mask, if it is an FPU instruction or has op1
// in memory. Any other entry clears both words, but ASM and CASEJMP leave
// them.
extern unsigned int g_pipeline_load_result_regs[2];

// How many instructions must still be scheduled before the multiplier is
// free, and before an FDIV or an FSQRT frees the FPU.
extern char g_pipeline_mac_busy;
extern char g_pipeline_fdiv_busy;
extern char g_pipeline_fsqrt_busy;

// The next instruction's address, modulo 256. Only its remainder by 4 is read.
// A label sets it, and each entry scheduled after it adds 2, or 4 for TRAPA and
// for a branch with its delay slot. ASM rounds it up to a multiple of 4, and
// CASEJMP leaves it.
extern char g_pipeline_code_offset;

#if SHC_RELEASE == 5010
// The last scheduled entry's issue group, or -1 after a label. It starts at 0.
// ASM, CASEJMP and a new window leave it.
extern signed char g_pipeline_last_issue_group;
#endif

// Entry n is bit 31 - n of a mask word. R26 and R28 index past its 32 entries
// for a special register.
extern unsigned int g_register_bit_masks[];

// Tables by opcode. The first gives the operands an instruction reads: 0 for
// none, 1 for op1 and 2 for both. The second gives the operand it writes, 1 or
// 2, or 0 for neither. The last two hold the bits below. In R10 an instruction
// that writes FPUL writes FPSCR too.
extern char g_pipeline_op_read_operands[];
extern char g_pipeline_op_written_operand[];
extern char g_pipeline_op_t_bit_use[];
extern char g_pipeline_op_fpu_flags[];
#define SHCASM_PIPELINE_WRITES_T 0x01
#define SHCASM_PIPELINE_READS_T 0x02
#define SHCASM_PIPELINE_WRITES_FPUL 0x01

// The trace's opcode names and texts.
extern const char *g_pipeline_opcode_name_table[];
extern const char g_str_pipe_tbl[];
extern const char g_str_pipe_flags[];
extern const char g_str_pipe_depend[];
extern const char g_str_pipe_after[];
extern const char g_str_pipe_non[];
extern const char g_str_pipe_fmt_first[];
extern const char g_str_pipe_fmt_next[];
extern const char g_str_pipe_nl[];

// Copy the next record in scheduled order to out and return out, or return 0
// once the input ends. The record's entry leaves the window, so entries that
// waited on it may be scheduled. Set g_pipeline_end_of_stream at the end, and
// g_pipeline_reload_pending too if the window is empty.
//
// The original indexes g_pipeline_window[-1] after a window that ends the
// input at a CASEJMP. The reload finds nothing, and
// g_pipeline_first_scheduled is -1.
shcasm_inst_record *SHC_CDECL
read_next_scheduled_pipeline_record(shcasm_inst_record *out);

// Load the next window, build its graph and schedule what is ready. A window
// that is empty, or ends the input other than at a CASEJMP, sets
// g_pipeline_input_exhausted. Otherwise one that ends at a label, a branch, a
// call, a return, TRAPA or CASEJMP sets g_pipeline_window_ends_block. Print
// the window's table under SHCASM_TRACE_SCHEDULER.
void SHC_CDECL pipeline(void);

// Reset the window and fill it from the lookahead and then the input: any
// labels, then the instructions up to the next label. A branch, a call, a
// return, TRAPA, ASM or CASEJMP is the window's last entry. Compute each
// entry's masks and flags. Return the last record loaded, or 0 for none.
shcasm_inst_record *SHC_CDECL load_pipeline_window(void);

// Empty the window, the scheduled list and g_pipeline_load_result_regs, and
// clear g_pipeline_window_ends_block, g_pipeline_reload_pending,
// g_pipeline_input_exhausted and g_pipeline_end_of_stream. The busy counts,
// g_pipeline_code_offset and the lookahead carry over.
void SHC_CDECL reset_pipeline_state(void);

// Add each entry's read operands to its use_mask, and FR0 for FMAC. An operand
// that is @-Rn or @Rn+ also adds Rn to def_mask. Any operand in memory but
// @(disp,PC) and MOVA's sets SHCASM_PIPELINE_MEMORY_READ.
void SHC_CDECL compute_pipeline_operand_masks(void);

// Add each entry's written operand to its def_mask. A store's address registers
// go to use_mask instead, and its @-Rn or @Rn+ to both. Add T, MACH, MACL and
// FPUL where the opcode implies them, and in R10 FPSCR with FPUL. A barrier
// writes every register. A store, a barrier and an entry that writes R15 set
// SHCASM_PIPELINE_MEMORY_WRITE.
void SHC_CDECL compute_pipeline_opcode_masks_and_flags(void);

// Add op's register to mask, two words as in shcasm_pipeline_entry, and the
// index register of @(R0,Rn) or @(R0,GBR). A null op or an immediate adds
// nothing. In R10, DR0 to XMTRX have no bits and add every register.
void SHC_CDECL accumulate_operand_register_mask(unsigned int *mask,
                                                shcasm_ea_operand *op);

// Keep the rest of the window ahead of its last entry, if that is a branch, a
// call, a return, TRAPA or ASM. It then counts as a write of memory and of
// every register. A window of one entry is left alone.
void SHC_CDECL mark_pipeline_tail_barrier(void);

// Add the window's edges. An entry follows the last earlier writer of each
// register it touches, and every earlier reader of each register it writes.
// A memory access follows the last earlier memory write, and a write follows
// every earlier read.
void SHC_CDECL build_pipeline_dependency_graph(void);

// Have to_index wait for from_index. A negative from_index or an edge that
// exists adds nothing. A window has too few pairs of entries to run out of
// slots.
void SHC_CDECL add_pipeline_dependency_edge(short from_index, short to_index);

// Append ready entries to the scheduled list, in window order, as long as
// can_schedule_pipeline_entry_now allows any. An entry is ready once every
// entry ahead of it has been read out. If the list is still empty, append the
// first ready entry anyway.
void SHC_CDECL schedule_pipeline_window(void);

// Return 1 for an entry that would not stall if it came next, and 0 for one
// that would: on a loaded or FPU result, the multiplier, the FPU or the
// memory stage. Under SHCASM_R10_SCHEDULE_BY_GROUP, R10 refuses only an entry
// of g_pipeline_last_issue_group, and none while that is -1.
int SHC_CDECL can_schedule_pipeline_entry_now(int index);

// Return 1 for MUL, MULS, MULU and an entry with an operand in memory, and 0
// for any other.
int SHC_CDECL pipeline_entry_uses_memory_stage(int index);

// Append the entry to the scheduled list. Advance g_pipeline_code_offset and
// the busy counts past it, and set g_pipeline_load_result_regs. A label sets
// the offset to its own address and clears the rest. ASM and CASEJMP change
// only the offset, as its declaration says.
void SHC_CDECL commit_scheduled_pipeline_entry(int index);

// Take the entry out of each successor's pred_count. A count below 0 reports
// SHCASM_MSG_PRED_COUNT_NEGATIVE at the successor's line, which ends the
// run.
void SHC_CDECL release_pipeline_entry_successors(short index);

// Empty the entry and its edges. The edges' slots stay used until the next
// window.
void SHC_CDECL clear_pipeline_entry_and_dependencies(short index);

// Return at once while the scheduled list holds an entry. Otherwise set
// g_pipeline_reload_pending if the window ends a block, and
// g_pipeline_end_of_stream if it ends the input. A window that does neither is
// followed by the next, which pipeline loads now.
void SHC_CDECL refill_pipeline_when_drained(void);

// Print each entry's opcode, masks, flags, pred_count, next_sched and
// successors to the standard output.
void SHC_CDECL dump_pipeline_table(void);

#endif // SHCASM_SCHED_H
