// The state that the passes over a function share: the stage's files, the
// source position, the symbols, the function's frame and registers, its
// statement and register cache, and the operands and tables that more than one
// pass reads. What one pass alone keeps is in that pass's header.
// standalone/shcgen_data.c defines it all.
#ifndef SHCGEN_STATE_H
#define SHCGEN_STATE_H

#include "shcgen_asa.h"
#include "shcgen_builtin.h"
#include "shcgen_templates.h"

// The stage's files, by their extensions. One that isn't open is null.
extern shcgen_file *g_asa_file;
extern shcgen_file *g_db2_file;
extern shcgen_file *g_ilb_file;
extern shcgen_file *g_int_file;
extern shcgen_file *g_lit_file;
extern shcgen_file *g_ofa_file;
extern shcgen_file *g_reg_file;
extern shcgen_file *g_sua_file;
extern shcgen_file *g_sud_file;
extern shcgen_file *g_swi_file;
extern shcgen_file *g_sym_file;

// The source position that messages and records give: the last one that ILB
// supplied.
extern short g_msg_filn;
extern unsigned short g_msg_line;
extern short g_msg_listno;

// SYM's symbols, by their numbers with SHCGEN_SYMBOL_BIAS added.
extern shcgen_sym_entry *g_symbol_table;
// The section that code and data go to.
extern shcgen_cmn_section *g_current_section;
// The runtime routines any function calls, a bit for each label. Label n is
// bit 0x80 >> (n - 1) % 8 of byte (n - 1) / 8, and its name is
// g_runtime_routine_names[n - 1].
extern unsigned int g_used_routine_bits[SHCGEN_USED_ROUTINE_WORDS];
extern const char *g_runtime_routine_names[];

// The function being generated, by its symbol number, and its ASA record.
// g_aux_records has a record for each function, by its symbol's
// func_index.
extern short g_current_function;
extern shcgen_func_aux *g_current_aux_record;
extern shcgen_func_aux *g_aux_records;
// The function's parameters and locals given a home, which DB2 counts.
extern short g_assigned_symbol_count;

// The function's REG table, up to an entry whose lreg is 0, and the count of
// entries before that one. g_no_reg_ranges is set where SHCMDL gave up
// optimizing the function. The function's variables then get their homes as
// without optimization, and no pass reads a live range.
extern shcgen_lreg_entry *g_lreg_table;
extern short g_lreg_entry_count;
extern signed char g_no_reg_ranges;
// From R03 on, the registers REG gives the function's logical registers, from
// R4 and FR4 up.
extern short g_lreg_gpr_mask;
extern short g_lreg_fpr_mask;

// The registers the function has used, and those its variables hold now. FR
// and R registers have separate 16-bit masks. The epilogue restores the
// callee-saved ones of those used. Leaving a block restores the enclosing
// scope's variables.
extern unsigned short g_used_gpr_mask;
extern unsigned short g_used_fpr_mask;
extern unsigned short g_var_gpr_mask;
extern unsigned short g_var_fpr_mask;
// The SHC_SAVE_ bits of the system registers the function uses, MACL's and
// MACH's in the first mask and FPUL's and FPSCR's in the second. At the
// function's end, only those it must save stay set.
extern unsigned char g_mac_regs_used;
extern unsigned char g_saved_sys_mask;
// FPSCR.PR as code now leaves it, or SHCGEN_FPSCR_PR_UNKNOWN.
extern signed char g_fpscr_pr;

// The frame's end, the lowest offset a home has, from the frame base. The
// bytes of the homes below the base, and the most that expression temporaries
// take below those.
extern int g_frame_end;
extern int g_local_frame_size;
extern unsigned int g_max_temp_frame;
// Stack travel: the bytes R15 stands below its place at the statement's
// start, and the most it has in the function.
extern int g_sptravel;
extern unsigned int g_max_sptravel;

// The jump targets of break, continue and return, or 0 for one that has no
// label yet. A nested loop or switch restores the enclosing ones after it.
extern short g_break_label;
extern short g_continue_label;
extern short g_return_label;

// The expression statement being generated. Serial numbers count a function's
// top-level expressions from 1. Live ranges and the register cache use the
// same numbers.
extern unsigned int g_stmt_serial;
// The GPRs that the function's expression statements have used as temporaries
// so far. With optimization, end_function_code counts R4..R7 of them as
// used.
extern unsigned short g_function_temp_regs;
// The GPRs whose cached contents the statement reads, and those the cache
// forgets after it.
extern short g_stmt_reused_regs;
extern unsigned short g_stmt_invalidate_mask;
// 1 once the statement has saved a register's value on the stack. A stack
// release after that is marked as nested, for SHCPEP.
extern signed char g_stmt_pushed_operand;

// The register cache: what R0..R3 and FR0..FR3 hold. g_content_hit is set when
// a lookup hits, and keeps a write of the same value from replacing the
// record.
extern shcgen_reg_content g_gpr_contents[SHCGEN_CACHE_SLOTS];
extern shcgen_reg_content g_fpr_contents[SHCGEN_CACHE_SLOTS];
extern int g_content_hit;
// The variable this statement's addresses should find in R0, or null, and
// whether anything else has claimed R0.
extern shcgen_deref_count *g_r0_candidate;
extern int g_r0_used;

// What the register choosers weigh besides their arguments. The register
// chosen last and the GPRs in g_avoid_reg_mask rank one worse.
// g_chooser_extra_excluded holds GPRs that choose_general_register leaves
// out.
extern signed char g_last_chosen_reg;
extern unsigned short g_avoid_reg_mask;
extern signed char g_chooser_extra_excluded;

// The record that instructions are built in. emit_psd_record frees its
// operands.
extern shcgen_psd g_psd_scratch;
// The length of the operand array that a template's entries read. [0] and [1]
// are the template's two operands, for a transfer its source and destination.
// From [2] on come the registers of a slot group. No group has more than a
// transfer's.
#define SHCGEN_OPERAND_SLOTS                                                   \
    (2 + SHCGEN_TRANSFER_REG_COUNT + SHCGEN_TRANSFER_MOVE_COUNT)
// The operands of a template's entries while its registers are planned. [0] and
// [1] borrow the template's two operands. From [2] follows a register operand
// for each register chosen for the node's slot group. The original's array has
// 9 pointers, one or two past SHCGEN_OPERAND_SLOTS.
extern shcgen_ea *g_template_extra_operands[9];
// 1 while a post-increment or post-decrement that SHCPEP can defer is
// emitted.
extern int g_template_value_unused;

// Constant operands. An instruction takes copy_ea's copy of one.
extern shcgen_ea g_ea_imm0;
extern shcgen_ea g_ea_imm1;
extern shcgen_ea g_ea_imm8;
extern shcgen_ea g_ea_imm_minus8;
extern shcgen_ea g_ea_pop;
extern shcgen_ea g_ea_postinc_r15;
extern shcgen_ea g_ea_predec_r15;
extern shcgen_ea g_ea_push;
extern shcgen_ea g_ea_r0;
extern shcgen_ea g_ea_r15;
// The operands that FIXED operand words name, and the words that operand codes
// index from R26 on.
extern shcgen_ea g_fixed_operands[];
extern unsigned int g_operand_desc_table[];
// The one label term SHC_LABEL_GBR_BASE. Merged into a symbol's labels, it
// makes the symbol's offset from GBR.
extern shcgen_label_ref g_gbr_base_label_ref;
// 0 as an int, a float or a double.
extern int g_zero_constant[2];

#endif // SHCGEN_STATE_H
