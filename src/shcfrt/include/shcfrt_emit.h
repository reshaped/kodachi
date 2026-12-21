// The writers of the files the back end reads: each statement's tree (.ila),
// the symbols, scopes and labels (.sym), the static initializers and pooled
// strings (.int), and the switch tables (.swi).
#ifndef SHCFRT_EMIT_H
#define SHCFRT_EMIT_H

#include "shcfrt_sema.h"

// The kind that starts a .sym record. A symbol's record takes its vrmode,
// VRMODE_GLOBAL to VRMODE_REG_PARAM, and the other records these.
#define SHCFRT_SYM_STRING 9
#define SHCFRT_SYM_SCOPE 10
#define SHCFRT_SYM_LABEL 11
// The register byte of a symbol that #pragma global_register doesn't name.
#define SHCFRT_SYM_NO_REGISTER 0xff

// Bits of a symbol record's function byte. tbfunflg holds
// SHCFRT_CALL_LEAF, SHCFRT_CALL_TRAPA_CALLER and
// SHCFRT_CALL_INLINE_ASM_CALLER in the same bits. A function stays a leaf
// while it calls only inline_asm functions and builtins other than
// _builtin_strcmp.
#define SHCFRT_CALL_NONFIXED 0x01
#define SHCFRT_CALL_VARIADIC 0x02
#define SHCFRT_CALL_LEAF 0x04
#define SHCFRT_CALL_INTERRUPT 0x10
#define SHCFRT_CALL_TRAPA_CALLER 0x20
#define SHCFRT_CALL_INLINE_ASM 0x40
#define SHCFRT_CALL_INLINE_ASM_CALLER 0x80

// Bits of a symbol record's attribute byte, most set by the #pragma they
// name. shcfrt_pragma.h defines the register pragmas' bits,
// SHCFRT_ATTR_REGISTER_PRAGMAS, which shcfrt_pragma_attr's attr uses too.
#define SHCFRT_ATTR_GBR_BASE 0x01
#define SHCFRT_ATTR_GBR_BASE1 0x02
#define SHCFRT_ATTR_ABS16 0x20
#define SHCFRT_ATTR_ALIGN8 0x40
#define SHCFRT_ATTR_STATIC_FN 0x80

// Bits of the extra attribute byte that .sym records hold from R01 on.
// SHCFRT_EXTRA_FLOAT_STRUCT is the pair of bits fp_struct_arg_flags gives an
// automatic struct of floats.
#define SHCFRT_EXTRA_ALIGN32 0x04
#define SHCFRT_EXTRA_FLOAT_STRUCT 0x18

// The most nodes in one statement's tree, open switches, cases in one
// switch, and bytes of a name that a trace copies.
#define SHCFRT_MAX_STATEMENT_NODES 512
#define SHCFRT_SWITCH_STACK_SIZE 16
#define SHCFRT_MAX_SWITCH_CASES 511
#define SHCFRT_IDENT_TRUNC_MAX 31

// The tags that frame an initializer's bytes in the .int file: 0xe8 starts
// one and 0xf0 ends it, 0xe0 starts a run of zeros, and 0x98 a string.
extern unsigned char g_il_tag_init_start;
extern unsigned char g_il_tag_init_end;
extern unsigned char g_il_tag_zero_pad;
extern unsigned char g_il_tag_str_lit;
#if SHC_RELEASE >= 5031
extern int g_after_zero_pad;
#endif

// The tables of the open switch statements, innermost last, and the number
// of the last table push_switch_table made. No code reads
// g_cur_switch_tbl, nor g_after_zero_pad above.
extern shcfrt_switch_table *g_switch_stack[SHCFRT_SWITCH_STACK_SIZE];
extern short g_switch_stack_sp;
extern short g_switch_id_seq;
extern void *g_cur_switch_tbl;
// The nodes emit_ast_preorder has passed since emit_ast_expr_stmt started
// the statement, which SHCFRT_MAX_STATEMENT_NODES bounds.
extern short g_ast_emit_count;

// Write the trees at node and its later siblings to g_buf_ila as one
// statement, through emit_ast_preorder. The caller frees the trees.
void SHC_CDECL emit_ast_expr_stmt(shcfrt_expr *node);
// Pass node, the siblings after it and their subtrees to emit_il_node, each
// node before its children, and track_inline_func_ast sees each node first.
// More than SHCFRT_MAX_STATEMENT_NODES nodes in one statement report
// SHCFRT_MSG_EXPRESSION_TOO_COMPLEX and end the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL emit_ast_preorder(shcfrt_expr *node);
// Write node's .ila record: its op, the fields the op carries, then its
// file, line and listing numbers. A cast to void writes nothing. A type code
// is rewritten in place first to the floating format the request stores. A
// double constant's words go most significant first. A modifiable cast under
// "++", "--", an assignment or '&' reports SHCFRT_MSG_CAST_LVALUE, and the
// tree loses the operand's casts. A call of a #pragma interrupt function
// reports SHCFRT_MSG_INTERRUPT_CALL. An op it has no record for reports
// SHCFRT_MSG_UNKNOWN_IL_OP and ends the run with SHC_STAGE_STATUS_INTERNAL.
// While SHCFRT_DBG_ILA_DB1 is set, it prints the node to stdout instead.
void SHC_CDECL emit_il_node(shcfrt_expr *node);

// Pass emit_sym_record each object and function on g_gbl_sym_head that
// VR2_NO_RECORD doesn't mark.
void SHC_CDECL emit_pending_global_syms(void);
// Write a string literal's .sym record under a new symbol number, which
// g_cmn_info->symbol_count then holds. label_no is its internal label and
// type_byte its array's type code. arr_len counts the array's bytes, and
// cstr_len the bytes through its first NUL. The record lies in section
// g_cur_secno.
void SHC_CDECL emit_string_lit_rec(int label_no, int type_byte,
                                   int arr_len, int cstr_len);
#if SHC_RELEASE >= 5101
// Return SHCFRT_EXTRA_FLOAT_STRUCT when sym is an automatic struct of floats,
// and 0 for any other symbol. Such a struct is unqualified and 4-byte
// aligned, with at most g_cmn_info->structreg members. Each member is
// unqualified, not a bit-field, and of a floating type the request stores as
// a float. The struct is a variable, never a parameter, despite the name.
unsigned char SHC_CDECL fp_struct_arg_flags(shcfrt_sym *sym);
#endif
// Write rec's .sym record. rec is a scope frame when it lies in g_scope_pool
// up to g_block_cur. It is a label when its ltidcode is SHCFRT_BIND_LABEL,
// and a symbol otherwise. Tags, enumerators and typedefs write nothing.
// Neither does a static function declared but never defined, which reports
// SHCFRT_MSG_STATIC_NOT_DEFINED if its name was used. A global or static
// function's record goes on with its return type and its parameters, and
// each parameter it writes has its ptsymep cleared. The function's record
// then ends with the labels no goto names and the #pragma interrupt options.
// An interrupt function's noregsave and noregalloc may change, each change
// reporting SHCFRT_MSG_INTERRUPT_OVERRIDE. From R31 on, while message_all is
// set, a block's variable or parameter without VR3_USED reports
// SHCFRT_MSG_UNUSED_VARIABLE.
void SHC_CDECL emit_sym_record(void *rec);

// Push an empty case table for a new switch, and return its number from
// g_switch_id_seq. A failed allocation reports SHC_MSG_MEMORY_OVERFLOW and
// ends the run with SHC_STAGE_STATUS_FATAL, and so does push_switch_stack
// for a switch nested too deep.
int SHC_CDECL push_switch_table(void);
// Return a new case node with its value, label and links 0. A failed
// allocation ends the run as push_switch_table's does.
shcfrt_switch_case *SHC_CDECL alloc_switch_case_node(void);
// Insert value's case, labelled label_no, into the tree at node, and return
// the tree's root. *inserted becomes 0 when value has a case already, which
// keeps its label, and 1 otherwise.
shcfrt_switch_case *SHC_CDECL
insert_switch_case_bst(shcfrt_switch_case *node, int value,
                       int label_no, short *inserted);
// Add value's case, labelled label_no, to tbl and return 1. Return 0 when
// value has a case already. A table of SHCFRT_MAX_SWITCH_CASES cases reports
// SHCFRT_MSG_TOO_MANY_CASES and ends the run with SHC_STAGE_STATUS_FATAL,
// before insert_switch_case_bst looks for the value. So a 512th case that
// repeats a value reports SHCFRT_MSG_TOO_MANY_CASES, not a repeated case.
int SHC_CDECL add_switch_case(shcfrt_switch_table *tbl, int value,
                              int label_no);
// Return the innermost open switch's table, left on the stack, or 0 outside
// any switch.
shcfrt_switch_table *SHC_CDECL get_cur_switch_table(void);
// Push tbl as the innermost switch's table. More than
// SHCFRT_SWITCH_STACK_SIZE open switches report SHCFRT_MSG_SWITCH_NEST and
// end the run with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL push_switch_stack(shcfrt_switch_table *tbl);
// Pop and return the innermost switch's table, or return 0 with none.
shcfrt_switch_table *SHC_CDECL pop_switch_stack(void);
// Pop the innermost switch's table, write it to g_buf_swi, and free it with
// its cases. The record holds table_no and has_default, then default_label
// only when has_default is set, then case_count and the cases. has_default
// takes 1 byte, and each of the other three fields 2. While SHCFRT_DBG_SWITCH
// is set, the table goes to stdout as text instead. With no switch open, it
// reports SHCFRT_MSG_NO_SWITCH_TABLE and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL emit_switch_table(void);
// Write the cases of node's subtree to g_buf_swi in ascending value, each as
// its 4-byte value and 2-byte label_no, or as text under SHCFRT_DBG_SWITCH.
// Free every case below node. The caller frees node itself, and node may
// be 0.
void SHC_CDECL emit_switch_cases(shcfrt_switch_case *node);

// Push a frame for an initializer of type tp. A union stands for its first
// member, through nested unions. The frame counts tp's bytes as
// remaining_bytes, or 0 for an array of unknown bound, and it is braced when
// the current token is '{'. When g_union_pad_flag is 1, the frame takes
// g_union_pad_size as union_padding and clears the flag. Otherwise the
// frame's union_padding is 0, and g_union_pad_size is cleared. A struct's
// frame starts with no bit-field unit open. A failed allocation reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL set_inbt(shcfrt_type *tp);
// Pop the innermost frame back to its parent, and restore g_union_pad_size
// from the parent's union_padding. The outermost frame stays: init2 reads its
// element count for an array of unknown bound, then frees it. Return 0, or
// -1 when the stack is empty.
short SHC_CDECL rst_inbt(void);
// Count tp's bytes off the innermost frame's remaining_bytes, and return 0.
// A bit-field unit counts once, at its last field. While g_bf_cont_flag says
// another field shares the unit, it counts nothing and returns -1. It also
// returns -1 with no frame, or when tp's bytes exceed what remains, counting
// nothing. g_bf_cont_flag is clear on return.
short SHC_CDECL sub_inbt(shcfrt_type *tp);
// Return the bytes still owed by the frames up to the innermost braced one,
// which a closing brace writes as zeros. An open bit-field unit in a struct
// frame is written to the .int file first, and its bytes counted off. A
// frame for an array with tbeleno 1 and tbdmno other than 1 owes nothing.
int SHC_CDECL get_gap(void);
// Return 1 when tp is a struct, or a union whose first member is one,
// through nested unions, and 0 otherwise.
short SHC_CDECL is_STRCT(shcfrt_type *tp);
// Return 1 when tp is an array, or a union whose first member is one,
// through nested unions, and 0 otherwise.
short SHC_CDECL is_ARRY(shcfrt_type *tp);
// Return the type the next initializer value fills in the innermost frame,
// or 0 when the frame has no room left or there is no frame. *in_array
// becomes 1 when the frame is an array, else 0. A string literal that starts
// an untouched char array fills it whole, and get_mtype then returns the
// array's own type and sets SHCFRT_INIT_ARRAY_STRING. Any other value counts
// in the frame's elements. A union stands for its first member, through
// nested unions, and its bytes past that member go to g_union_pad_size. A
// scalar first member gets a frame of its own.
shcfrt_type *SHC_CDECL get_mtype(short *in_array);
// Write a string literal that initializes a char array of arr_len bytes, or
// of unknown bound when arr_len is 0. The string goes between an init start
// tag and an end tag, and str_len counts its terminator. A longer array pads
// with zeros, in one run with the union padding g_union_pad_size holds,
// which this clears. A shorter array cuts the string, terminator first.
void SHC_CDECL put_istr(int arr_len, int str_len,
                        const char *str);
// Return the symbol number of the string literal of str_len bytes at str,
// whose address a constant takes. A string intern_str_lit counts as new gets
// its definition written to g_buf_tmp, which the driver copies into the .int
// file after the unit's initializers. The literal's type is a char array,
// const unless strings_in_data is 1.
short SHC_CDECL put_stre(int str_len, const char *str);
// Write the folded constant ival for the next member or element to the .int
// file. Zeros go first for any gap since the member before it. A bit-field's
// value joins its unit in g_bf_accum, and the unit is written at its last
// field, with g_bf_cont_flag set until then. A floating constant's
// ival->tbtype is rewritten in place to the format the request stores.
void SHC_CDECL put_ival(shcfrt_const_value *ival);
#if !defined(_MSC_VER)
// Free tp, a string literal's array type, when its tbrefcnt is 0 and its base
// code TB_ARRAY_ALIGN1, and drop the reference tp held on its element type.
// free_type_node can't do this: it would take tbrefcnt to -1 and keep the
// type. Only the native build frees these.
void SHC_CDECL discard_literal_array_type(shcfrt_type *tp);
#endif

// Copy at most SHCFRT_IDENT_TRUNC_MAX bytes of name to g_ident_trunc_buf and
// return it, NUL-terminated. The definition narrows len to a signed char, so
// a len of 128 to 255 is negative and copies nothing.
char *SHC_CDECL format_sym_name_preview(const char *name, signed char len);

#endif // SHCFRT_EMIT_H
