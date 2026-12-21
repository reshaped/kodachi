// The switch statement: its cases, from the switch file SHCMDL writes, its
// dispatch as a jump table or a chain of compares, and its body.
#ifndef SHCGEN_SWITCH_H
#define SHCGEN_SWITCH_H

#include "shcgen_state.h"

// The switch being dispatched: its cases, their count, the lowest and the
// highest value, and the default's label or 0. From R03 on,
// g_switch_case_order holds the cases' indexes in order of their labels.
extern shcgen_switch_case *g_switch_cases;
extern short *g_switch_case_order;
extern short g_switch_case_count;
extern int g_switch_min_case;
extern int g_switch_max_case;
extern short g_switch_default_label;

// The GPRs a dispatch takes. The selector is in R0, and R1 is the scratch of a
// CASEJMP and of a compare with a constant loaded by MOVI.
#define SHCGEN_SWITCH_REGS 0x03

// Generate the switch statement sw. Its selector and body come from g_ilb_file,
// and its cases from g_swi_file. The dispatch is a jump table or a chain of
// compares, by the number of cases, the span of their values and the request's
// -case and speed options. From R03 on, a switch that asks or qualifies for a
// table and can't have one reports SHCGEN_MSG_NO_SWITCH_TABLE, a warning, and
// gets the chain. Too wide a span rules a table out. Under -case=table, so does
// having no case. There R03 to R08 also refuse a lone case, and a span of less
// than three values a case.
//
// The body follows between SWBGN and SWEND, then the break label. The register
// cache and FPSCR.PR as the dispatch leaves them are saved for the body's case
// labels. The dispatch's registers join g_used_gpr_mask, and the cache forgets
// them before it is saved. sw's entry in the request's switch_positions gets
// the farthest target in label_id, and sw loses its operands. g_break_label and
// g_last_case_label end as they began. A failed read reports
// SHCGEN_MSG_READ_FAILED, and a missing entry SHCGEN_MSG_MISSING_SWITCH. Either
// ends the run.
void SHC_CDECL generate_switch_statement(shcgen_node *sw);

// Read switch sw's cases from the switch file into g_switch_cases, in the
// file's ascending order of values, with their count and bounds.
// g_switch_default_label is 0 for none. Labels are rebased past the reserved
// labels and the request's symbols. From R03 on, g_switch_case_order lists the
// cases by label. The caller frees both arrays. A missing table reports
// SHCGEN_MSG_MISSING_SWITCH, a failed read SHCGEN_MSG_READ_FAILED, a short one
// SHCGEN_MSG_SHORT_SWITCH, and a failed allocation of g_switch_cases
// SHCGEN_MSG_NO_MEMORY. Each ends the run.
void SHC_CDECL read_switch_case_table(shcgen_node *sw);

// Fill g_switch_case_order with g_switch_cases' indexes in ascending order of
// label, for emit_switch_compare_chain. Each pass takes the lowest label above
// the last, and takes 0 to mean none found yet. So the labels must be distinct
// and above 0.
#if SHC_RELEASE >= 5103
void SHC_CDECL order_switch_cases_by_label(void);
#endif

// Emit the switch sw's dispatch as a jump table, and return
// SHCGEN_SWITCH_REGS. A CASEJMP record holds the switch's key sw->symx,
// g_switch_default_label and the span, the values from g_switch_min_case to
// g_switch_max_case. A CTBL record with the span's count and g_break_label
// follows. Then each value of the span gets a CENT record, which holds the
// value's case label, or g_switch_default_label where no case has the value.
// g_switch_cases must be in ascending order of value.
//
// In the Windows builds from R11 on, one switch goes wrong under -case=table:
// one whose single case is INT_MAX. The loop over the gap before that case
// wraps, and writes a CENT of g_switch_default_label for every int below
// INT_MAX. The native build writes none of those.
unsigned short SHC_CDECL emit_switch_jump_table(unsigned int serial,
                                                shcgen_node *sw);

// Emit the switch's dispatch as a chain of compares with the selector in R0.
// Each case of g_switch_cases gets a CMP/EQ of its value, then a JUMPT to its
// label. A value that CMP/EQ #imm can't hold goes into R1 by MOVI first. With
// g_switch_default_label nonzero, a JUMP to it ends the chain. Each JUMPT and
// JUMP names R1 for SHCASM's long form of the branch. Before R03 the cases go
// in ascending order of value, and from R03 on by g_switch_case_order. Return
// the GPRs that the chain uses: R0 with any CMP/EQ, and R1 with any jump.
unsigned short SHC_CDECL emit_switch_compare_chain(unsigned int serial,
                                                   short filno,
                                                   unsigned short linno);

#endif // SHCGEN_SWITCH_H
