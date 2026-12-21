// The register cache: which variable or constant each of R0..R3 and FR0..FR3
// is known to hold. shcgen_reg_content is one register's slot.
#ifndef SHCGEN_CACHE_H
#define SHCGEN_CACHE_H

#include "shcgen_state.h"

// The snapshots save_register_contents pushed, the last on top.
extern shcgen_reg_content_save *g_gpr_contents_stack;
extern shcgen_reg_content_save *g_fpr_contents_stack;

// What invalidate_regs_written_by_entry reads: each PSD opcode's SUA kind and
// operand count and the operand it writes, the operands each template macro
// writes, and the registers each runtime routine changes.
extern unsigned char g_psd_op_sua_info[];
extern signed char g_psd_op_written_operand[];
extern unsigned char g_macro_written_operands[];
extern unsigned char g_routine_clobbers[];

// Push a snapshot of both cache banks. The snapshot owns a copy of each
// constant's label list, and leaves out the registers' free ranges.
void SHC_CDECL save_register_contents(void);

// Load both banks from the top snapshot, which stays for the next branch.
// Constant slots copy its label lists, and free ranges stay as they are.
// The caller invalidates both banks first, which frees their old lists.
void SHC_CDECL restore_register_contents(void);

// Pop both snapshots and free their label lists. The live cache stays
// as it was.
void SHC_CDECL drop_saved_register_contents(void);

// Record that operand stays in a register after tmpl runs, where node's two
// operands hold one value: one variable, or equal immediates. left_reg and
// right_reg are the registers tmpl copies the left and right values into, or
// -1. Only tmpl's last copy of either value counts. If that copy's register is
// -1, nothing is recorded, even where an earlier copy of the other value has
// one. record_operand_copy_in_register makes the record, or leaves it out if a
// later entry of tmpl writes the register.
void SHC_CDECL record_last_operand_copy_in_register(shcgen_node *node,
                                                    shcgen_tmpl_header *tmpl,
                                                    short left_reg,
                                                    short right_reg,
                                                    shcgen_node *operand);

// record_variable_in_register and record_constant_in_register note what reg
// now holds, stamped with g_stmt_serial. node must have a descriptor, and reg
// must lie in the bank node's type uses. Nothing is recorded in a register
// past R3 or FR3. Nor is it while g_content_hit is set, so a value that a
// lookup reused keeps its first stamp. A record forgets reg's old value, and
// evicts the bank's oldest value if two others are cached. reg's bit joins
// node's cached_regs or fcached_regs, and a GPR's bit joins the parent's
// cached_regs too.
//
// This one records node's variable. A node that isn't an SHCGEN_IL_ID, or is
// volatile, records nothing. A variable with a logical register is skipped if
// REG has no entry for it. A variable is skipped too if its REG entry gives it
// a physical register, or its value is a register already. g_r0_candidate is
// recorded in spite of either.
void SHC_CDECL record_variable_in_register(shcgen_node *node, short reg);

// Make room for one more value in contents, one bank of the cache. The caller
// has already forgotten the slot the value will take. A bank holds at most two
// values. With two slots occupied, the value with the oldest stamp is
// forgotten, the higher register's on a tie. More than two end the run with
// SHCGEN_MSG_CACHE_OVERFLOW.
void SHC_CDECL
evict_oldest_register_content(shcgen_reg_content *contents);

// Record value, an immediate, as record_variable_in_register says. The slot
// keeps its own copy of value's label list, or no list if the first lab0 is 0.
// The same constant already in reg from this statement changes nothing. From
// an earlier statement it is recorded again, with a new stamp.
void SHC_CDECL record_constant_in_register(shcgen_ea *value, short reg,
                                           shcgen_node *node);

// Forget what the cache holds in the registers a combined mask names. Bits 0
// to 3 are R0 to R3, and bits 16 to 19 FR0 to FR3. Other bits are ignored. A
// forgotten slot loses its value and its flags, SHCGEN_CACHE_IN_USE
// included, and a constant's label list is freed. Free ranges stay.
void SHC_CDECL invalidate_register_contents(unsigned int mask);

// Forget the variables cached in the registers a combined mask names, as
// invalidate_register_contents reads it. Constants and arrays stay: an array's
// cached value is its address, which no store changes. A forgotten slot loses
// its flags, SHCGEN_CACHE_IN_USE included. A store through a pointer, which
// can change any variable, runs this.
void SHC_CDECL forget_variables_in_registers(unsigned int mask);

// Forget node's variable in the bank its type uses. A variable with a logical
// register is forgotten only under node's type. One without is forgotten under
// every type the bank holds it as. A forgotten slot keeps its flags and its
// free ranges, and loses its value alone.
void SHC_CDECL forget_cached_variable(shcgen_node *node);

// Record that reg holds operand, a variable or a constant, once tmpl has run
// for node. tmpl copies the value of the operand code opnd_code into reg. With
// no such copy in tmpl, reg is taken to have held the value since tmpl began.
// Nothing is recorded if reg is -1, or if an entry after the last copy writes
// it. The cache forgets what each of those entries writes, up to one that
// writes reg. A variable's earlier records are dropped before its new one.
void SHC_CDECL record_operand_copy_in_register(shcgen_node *node,
                                               shcgen_tmpl_header *tmpl,
                                               short reg,
                                               unsigned short opnd_code,
                                               shcgen_node *operand);

// Forget what the register cache holds in each register that a template
// entry of op writes. Return their mask, GPRs in the low half and FPRs in
// the high. opnd1, opnd2 and opnd3 are the entry's operands, or null for one
// it lacks, and stay the caller's. @Rn+ and @-Rn change Rn uncounted.
unsigned int SHC_CDECL invalidate_regs_written_by_entry(unsigned short op,
                                                        shcgen_ea *opnd1,
                                                        shcgen_ea *opnd2,
                                                        shcgen_ea *opnd3);

// Both lookups return the number of the register that holds a value, an FR's
// from SHC_REG_FR0 up, or -1 for a miss. A miss changes nothing. A hit sets
// g_content_hit. It also ends the register's free ranges before the stamp of
// the write it reuses, as truncate_free_ranges_at_serial does. A caller that
// restores g_content_hit after a hit still loses those ranges.
//
// This one finds value, an immediate, in the bank type uses. Any other operand
// misses. A slot matches on value's displacement and label list, whatever type
// wrote it.
short SHC_CDECL reuse_register_holding_constant(shcgen_ea *value,
                                                unsigned char type);

// Find node's variable in the bank its type uses. A slot matches on the symbol,
// the type and the logical register's absolute value. One hit keeps its
// register's free ranges: g_r0_candidate in R0, marked
// SHCGEN_CACHE_R0_CANDIDATE.
short SHC_CDECL reuse_register_holding_variable(shcgen_node *node);

#endif // SHCGEN_CACHE_H
