// Symbols, types and constants: what a declaration binds and how two types
// compare, with the built-ins, initializers, inline candidates, pooled
// strings and constant folds (sema/, r32/).
#ifndef SHCFRT_SEMA_H
#define SHCFRT_SEMA_H

#include "shcfrt_ast.h"
#include "shcfrt_fp.h"
#include "shcfrt_pragma.h"

#define SHCFRT_CONST_STACK_DEPTH 256
#define SHCFRT_TB_CODES 19

// Flags of a g_builtin_sym_tbl entry. impSYM keeps the symbol numbers of the
// two built-ins they mark.
#define SHCFRT_IMP_BUILTIN_ASM 0x01
#define SHCFRT_IMP_TRAPA_SVC 0x02

// States of g_inline_track_state.
#define SHCFRT_INLINE_IDLE 0
#define SHCFRT_INLINE_EXPLICIT 1
#define SHCFRT_INLINE_AUTOMATIC 2

// The block level of a function's parameters, which cat_args and cat_sarg
// bind before the body's outer block opens.
#define PARAM_BLOCK_LEVEL 1

// Delimiters that the masks of mtch_tk and skp_tk select, one bit each.
#define SHCFRT_DELIM_SEMICOLON 0x01
#define SHCFRT_DELIM_COMMA 0x02
#define SHCFRT_DELIM_RBRACE 0x04
#define SHCFRT_DELIM_LBRACE 0x08
#define SHCFRT_DELIM_RPAREN 0x10
#define SHCFRT_DELIM_LPAREN 0x20

// The most pointers, arrays and functions a type's chain may start with.
#define SHCFRT_MAX_DERIVED_MODS 16
// The most function definitions a file may hold before R31.
#define SHCFRT_MAX_FUNC_DEFS 0x200

// The function being compiled: cat_func's binding, and the AST_FUNCTION
// node track_inline_func_ast last met.
extern shcfrt_sym *g_cur_func_sym;
extern shcfrt_expr *g_cur_func_ast;
// _builtin_trapa_svc's symbol number, which impSYM stores.
extern short g_trapa_svc_sym_no;
// The SHCFRT_CALL_ bits that the function's body gives its type.
extern unsigned char g_cur_func_flags;
extern unsigned char g_leaf_func_flag;
// The inline tracker's state and its candidate's node count. The count is a
// short in R10 and an unsigned short after. shcfrt_data.c defines it, but for
// VC6, which needs it in inline_func.c.
extern int g_inline_track_state;
#if SHC_RELEASE == 5010
extern short g_inline_node_cnt;
#else
extern unsigned short g_inline_node_cnt;
#endif
// The candidate's offset in .ila, or in .asl for an inline_asm function.
extern int g_inline_func_offset;
extern shcfrt_inline_pragma *g_cur_inline_pragma;

// The initializer's frame stack and its bit-field unit.
extern shcfrt_init_frame *g_inbt_top;
extern int g_inbt_count;
extern int g_union_pad_size;
extern unsigned char g_union_pad_flag;
extern int g_gap_bytes;
extern unsigned int g_bf_accum;
extern unsigned char g_bf_type;
extern unsigned char g_bf_cont_flag;
extern shcfrt_type *g_bf_type_blk;
// The zero bytes of a .db1 array record's header.
extern signed char g_arr_dim_hdr1;
extern signed char g_arr_dim_hdr2;
extern signed char g_arr_dim_hdr3;
// A descriptor that sizeof measures a basic type through.
extern shcfrt_type g_tmp_basic_type;

// The constant stack, and the tables check_usual_conv_loss reads. R10 has
// no -fpu option, nor g_conv_loss_tbl_f2.
extern short g_const_eval_sp;
extern shcfrt_expr *g_const_eval_stack[SHCFRT_CONST_STACK_DEPTH];
extern signed char g_conv_loss_tbl_std[SHCFRT_TB_CODES][SHCFRT_TB_CODES];
extern signed char g_conv_loss_tbl_f1[SHCFRT_TB_CODES][SHCFRT_TB_CODES];
#if SHC_RELEASE >= 5026
extern signed char g_conv_loss_tbl_f2[SHCFRT_TB_CODES][SHCFRT_TB_CODES];
#endif

extern shcfrt_string_node *g_str_hash_tbl[SHCFRT_STRING_BUCKETS];

// Enter the C keywords, the directive names and the floating-point infinity
// and NaN constants of g_kw_init_table in g_sym_hash_tbl. Under
// SHCFRT_PRECISION_SINGLE, the _d_ and _ld_ infinities and NaNs take float's
// bits. Under SHCFRT_PRECISION_DOUBLE, _f_infinity and _f_nan take double's.
// Otherwise SHCFRT_DOUBLE_AS_FLOAT gives _d_infinity and _d_nan float's bits.
// R10 has only that last rule.
void SHC_CDECL init_builtin_keywords(void);

// Point each function entry of g_builtin_type_tbl at the next prototype of
// g_builtin_func_tbl. More function entries than prototypes report
// SHCFRT_MSG_BAD_BUILTIN_TABLE and end the phase with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL init_builtin_proto_table(void);

// Enter each built-in of g_builtin_sym_tbl as a global, with the type its
// descriptor gives. Each sits at file 1, line 1. g_builtin_asm_sym_no takes
// _builtin_asm's symbol number, and g_trapa_svc_sym_no _builtin_trapa_svc's.
// g_min_dbg_sym_no ends as the last built-in function's number.
// emit_dbg_sym_record writes records only for symbols numbered above it. A
// descriptor of another name class reports SHCFRT_MSG_BAD_BUILTIN_TABLE and
// ends the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL impSYM(void);

// Build the type desc describes and return it. A basic type is the shared
// one alc_bty gives for param_word's specifier bits. A pointer, a function,
// a TB_RECORD_ALIGN1 record and a TB_ARRAY_ALIGN1 array are built from
// sub_desc. A pointer holds a reference to its pointee. An array holds two
// to its element: mk_aryty's and its own. Any other type code reports
// SHCFRT_MSG_BAD_BUILTIN_TABLE and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_type *SHC_CDECL impTYP(shcfrt_imp_type *desc);

// Build the prototype desc describes and return its function type. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_FATAL. tbtype and param_word are unused.
shcfrt_type *SHC_CDECL impFUN(shcfrt_imp_func *desc, int tbtype,
                              int param_word);

// Build the struct or union that desc describes, enter its tag as a global,
// and return the type. The tag's binding holds the type's one reference.
// desc's TF_KIND bits become the type's tbflag. Any kind but TF_STRUCT lays
// the members out as a union's. No member is a bit-field. impSTR also sets
// bit 0 of desc->flags, which nothing reads. tbtype and param_word are
// unused.
shcfrt_type *SHC_CDECL impSTR(shcfrt_imp_struct *desc, int tbtype,
                              int param_word);

// Return -1 if any parameter in the list at param has a type, and 0 if none
// has. A typed parameter marks a prototype, not an identifier list.
short SHC_CDECL sm_argdf(shcfrt_proto_arg *param);

// Take the next symbol number, counting one more in
// g_cmn_info->symbol_count. Objects, functions, strings, blocks and labels
// count up from 1. A count that reaches g_neg_sym_id reports
// SHCFRT_MSG_TOO_MANY_SYMBOLS and ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL alloc_sym_id(void);

// Take the next symbol number down, in g_neg_sym_id. Tags, enumerators,
// typedefs and members count down from 0x7fff. g_cmn_info->symbol_count
// holds the last number counted up. A number that comes down to it reports
// SHCFRT_MSG_TOO_MANY_SYMBOLS and ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL alloc_neg_sym_id(void);

// Close the innermost block, whose frame is g_block_cur[-1], and make that
// frame the next free one. g_block_level is still the block's level, and the
// caller lowers it after. pop_scope writes the block's .sym record, and one
// for each object or function the block declares. A binding that is
// VRMODE_EXTERN or marked VR2_NO_RECORD gets none. Each local of the block
// then goes back on g_local_sym_free. With no block open, pop_scope reports
// SHCFRT_MSG_NO_OPEN_BLOCK and ends the run with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL pop_scope(void);

// Make g_global_free a free global binding where it holds none: the next
// from g_gbl_sym_pool. An empty pool first gains 0x405 zeroed bindings,
// chained by blk_next. A binding taken while g_gbl_sym_head is null becomes
// g_gbl_sym_head. Out of memory reports SHC_MSG_MEMORY_OVERFLOW and ends the
// phase with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL alloc_global_sym_slot(void);

// As alloc_global_sym_slot, for a local binding: g_local_sym_free from
// g_local_sym_pool, which gains 0x400 bindings at a time, and
// g_local_sym_head.
void SHC_CDECL alloc_local_sym_slot(void);

// Point g_macro_free at 0x400 new zeroed macro records, chained by next. Out
// of memory leaves g_macro_free null. insert_sym calls it once g_macro_free
// is empty.
void SHC_CDECL alloc_sym_link_pool(void);

// Bind each parameter of fn_tp, a definition's type, as a local at
// PARAM_BLOCK_LEVEL. Free its name record, and return fn_tp. A parameter
// without a type becomes an int. So does one of incomplete struct or union
// type, which reports SHCFRT_MSG_INCOMPLETE_TAG. A void parameter takes no
// binding, nor does one that a K&R declaration bound. A parameter without a
// name record reports SHCFRT_MSG_UNNAMED_PARAMETER, and so does an empty name
// where it would bind. A repeat of a bound parameter's name reports
// SHCFRT_MSG_DUPLICATE_PARAMETER. chg_prot drops a parameter that reports
// either from the list and from fn_tp's counts.
shcfrt_type *SHC_CDECL cat_args(shcfrt_type *fn_tp);

// Bind the K&R parameter that nm names, declared with type ty and storage
// class bits sc_flags. prm_list is the definition's identifier list, and the
// name's entry there takes the parameter's symbol and ty. The symbol and the
// entry each take a reference to ty. The symbol is a local at
// PARAM_BLOCK_LEVEL, at the declaration's position, not the identifier's. A
// struct or union type still incomplete reports SHCFRT_MSG_INCOMPLETE_TAG,
// and void SHCFRT_MSG_BAD_VOID, and either becomes int. A name the list
// doesn't hold reports SHCFRT_MSG_NOT_A_PARAMETER, and one already bound
// SHCFRT_MSG_DUPLICATE_PARAMETER.
void SHC_CDECL cat_sarg(shcfrt_proto_arg *prm_list, shcfrt_type *ty,
                        unsigned char sc_flags, shcfrt_decl_name *nm);

// Declare the function that nm names, with type tp and storage class bits
// scls. Return the name's binding, which takes nm's position. At file scope
// it is the name's global. In a block it is that global or a local that
// shares its symbol number. In a block, a storage class other than extern
// reports SHCFRT_MSG_BAD_FUNCTION_DECL and becomes extern.
//
// The declaration is checked against at most one earlier declaration of the
// name. In a block, an outer block's local that isn't extern is never the one
// checked. The check reports SHCFRT_MSG_PROTOTYPE_MISMATCH for a function
// whose type disagrees, and SHCFRT_MSG_TYPE_MISMATCH for an object. Either
// reports SHCFRT_MSG_HIDDEN_TYPE_MISMATCH instead against a hidden global,
// one that only blocks have declared. At file scope an enumerator reports
// SHCFRT_MSG_TYPE_MISMATCH too, and so does a typedef whose type isn't a
// function's. A typedef of function type takes the declaration's prototype
// as a function would, with no report. A local of this block reports
// SHCFRT_MSG_REDECLARED, unless an extern or a function declaration entered
// it. After any of these reports the earlier binding stays the name's.
shcfrt_sym *SHC_CDECL cat_prot(shcfrt_type *tp, signed char scls,
                               shcfrt_decl_name *nm);

// Declare the object nm names, of type tp and storage class bits scls.
// Return its binding, which takes nm's position. An incomplete struct or
// union type reports SHCFRT_MSG_INCOMPLETE_TAG, and void SHCFRT_MSG_BAD_VOID,
// and either becomes int. At file scope the binding is the name's global. In
// a block it is a new local. For extern it is a global, or a local with the
// global's number. In a block, only an extern declaration has its type
// checked against an earlier one. A checked type that disagrees reports
// SHCFRT_MSG_TYPE_MISMATCH, or SHCFRT_MSG_HIDDEN_TYPE_MISMATCH against a
// hidden global. After either, or after SHCFRT_MSG_REDECLARED, the earlier
// binding stays the name's. A new global or static takes its #pragmas'
// placement.
shcfrt_sym *SHC_CDECL cat_sym(shcfrt_type *tp, signed char scls,
                              shcfrt_decl_name *nm);

// Enter a dummy object of type tp to hold the data of an automatic
// aggregate's initializer. Store it in *sym_out and return its symbol number.
// The dummy's name comes from mk_dnm and the next g_dummy_sym_seq, so no
// identifier spells it. The dummy is a local in a block and a global at file
// scope. Either way its vrmode is VRMODE_BLOCK_STATIC, in the current
// section, with VR_INITIALIZED and the next label. The dummy holds a
// reference to tp and takes the current token's position. A label past
// SHCFRT_MAX_LABEL_ID reports SHCFRT_MSG_TOO_MANY_LABELS and ends the run
// with SHC_STAGE_STATUS_FATAL.
short SHC_CDECL cat_dsym(shcfrt_type *tp, shcfrt_sym **sym_out);

// Enter the typedef that nb names, of type tp, and return its binding. The
// binding holds a reference to tp. A name this block has declared already
// reports SHCFRT_MSG_REDECLARED. So does a name with a visible global at file
// scope. After that report the earlier binding is returned instead. Either
// binding takes nb's position.
//
// At file scope a #pragma that names the typedef reports.
// interrupt reports SHCFRT_MSG_BAD_INTERRUPT_TYPE, inline or inline_asm
// SHCFRT_MSG_BAD_INLINE_TYPE, and abs16 SHCFRT_MSG_BAD_ABS16_TYPE. noregsave,
// noregalloc or regsave reports SHCFRT_MSG_BAD_REGSAVE_TYPE. gbr_base,
// gbr_base1 or global_register reports SHCFRT_MSG_BAD_GBR_BASE_TYPE.
// aligndata8 reports SHCFRT_MSG_BAD_ALIGNDATA_TYPE, as aligndata32 does from
// R01.
//
// In R31 and later the binding's data_1c.typedef_type holds a copy of its
// type, which names it in typedef_sym. After SHCFRT_MSG_REDECLARED the copy
// goes into the earlier binding. An object's data_1c holds its section, which
// the copy overwrites.
shcfrt_sym *SHC_CDECL cat_tpdef(shcfrt_type *tp,
                                shcfrt_decl_name *nb);

// Enter a tag for tp, a struct, union or enum type, and return it. nb names
// the tag, or a null nb gives it the next dummy name and VR_UNNAMED. tag_kind
// is 0 for a struct, 1 for a union and 2 for an enum. The tag keeps tag_kind
// in vrintrno. The tag is a local in a block and a global at file scope. The
// tag holds a reference to tp, which must not be null. The tag takes nb's
// position, or the current token's for a dummy name. tp's info_0c.tbsymptr
// points back at the tag. In R31 and later the pointer goes in the definition
// resolve_struct_type or resolve_enum_type finds.
shcfrt_sym *SHC_CDECL cat_tag(shcfrt_type *tp, shcfrt_decl_name *nb,
                              short tag_kind);

// Enter the definition of the function that nb names, of type tp and storage
// class bits scls. Return its binding, which becomes g_cur_func_sym and takes
// nb's position. A return type of incomplete struct or union reports
// SHCFRT_MSG_INCOMPLETE_TAG, and the function's type becomes int.
//
// A type that disagrees with a visible function declaration's reports
// SHCFRT_MSG_PROTOTYPE_MISMATCH. Any other visible global reports
// SHCFRT_MSG_TYPE_MISMATCH and stays the binding. A hidden global, one only
// blocks have declared, takes a definition that isn't static. That
// definition reports SHCFRT_MSG_HIDDEN_TYPE_MISMATCH unless the hidden global
// is a function whose type agrees. A static definition gets a new global
// beside the hidden one.
//
// A declared function's global takes the definition through rst_fnct. Both
// mismatch reports first zero the declaration's tbpargno, which rst_fnct
// gives the definition. Before R31, a file's
// 513th function definition reports SHCFRT_MSG_TOO_MANY_FUNCTIONS and ends
// the phase with SHC_STAGE_STATUS_FATAL.
shcfrt_sym *SHC_CDECL cat_func(shcfrt_type *tp, signed char scls,
                               shcfrt_decl_name *nb);

// Enter the enumerator that name names, of the enum type tp, and return its
// symbol. The caller sets its value. The symbol is a local in a block and a
// global at file scope. The symbol holds a reference to tp and takes name's
// position. A name bound already at the same block level reports
// SHCFRT_MSG_REDECLARED. The new enumerator then hides the earlier binding.
// At file scope a #pragma that names the enumerator reports as cat_tpdef's
// typedef does.
shcfrt_enum_sym *SHC_CDECL cat_enum(shcfrt_type *tp,
                                    shcfrt_decl_name *name);

// Fill in sym for a new binding of an object, of type tp with storage class
// bits scls. sym holds a reference to tp, and its vrflag and vrflag2 are
// cleared. register gives VRMODE_REGISTER. static gives VRMODE_BLOCK_STATIC
// in a block and VRMODE_FILE_STATIC at file scope. extern gives
// VRMODE_EXTERN. Otherwise sym takes VRMODE_AUTO in a block and
// VRMODE_GLOBAL at file scope. A static takes the next label, and any other
// object vrintrno 0. A static or a global takes the current section. nb is
// unused.
void SHC_CDECL set_vart(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb);

// Give sym the type tp of its file-scope declaration, with storage class
// bits scls. sym is a global only blocks have declared. sym releases its old
// type, holds a reference to tp and loses VR2_HIDDEN. A declaration without
// a storage class turns sym's VRMODE_EXTERN into VRMODE_GLOBAL.
void SHC_CDECL rst_vart(shcfrt_sym *sym, shcfrt_type *tp, signed char scls);

// Fill in sym, the local a block's extern declaration binds to a global,
// with type tp. sym holds a reference to tp and takes VRMODE_EXTERN and
// vrintrno 0. vrflag and vrflag2 are cleared, which drops any VR2_NO_RECORD
// the caller set first. name is unused.
void SHC_CDECL set_varl(shcfrt_sym *sym, shcfrt_type *tp,
                        shcfrt_decl_name *name);

// Fill in sym, a function's new global, for a declaration of type tp with
// storage class bits scls. sym holds a reference to tp and takes
// VR_FUNCTION, and vrflag2 is cleared. A static function takes
// VRMODE_FILE_STATIC and the next label, and reports
// SHCFRT_MSG_BAD_FUNCTION_DECL in a block. Any other function takes
// VRMODE_EXTERN and vrintrno 0. An auto or register one reports
// SHCFRT_MSG_BAD_FUNCTION_DECL in a block and SHCFRT_MSG_BAD_STORAGE_CLASS at
// file scope, at nb's position.
void SHC_CDECL set_prtg(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb);

// Fill in sym, a block's local for a function declaration, with type tp. sym
// holds a reference to tp and takes VR_FUNCTION, VR2_NO_RECORD,
// VRMODE_EXTERN and vrintrno 0. A storage class in scls other than extern
// reports SHCFRT_MSG_BAD_FUNCTION_DECL at nb's position.
void SHC_CDECL set_prtl(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb);

// Give sym the type tp of its file-scope declaration, with storage class
// bits scls. sym is a global that only blocks have declared, as a function or
// as an object. sym keeps its name class, holds a reference to tp, takes
// VR_FUNCTION and loses VR2_HIDDEN. Unlike rst_vart, rst_prtg doesn't release
// sym's old type. A static declaration gives sym VRMODE_FILE_STATIC and the
// next label. Any other gives sym VRMODE_EXTERN and vrintrno 0. An auto or
// register one reports SHCFRT_MSG_BAD_STORAGE_CLASS at nb's position.
void SHC_CDECL rst_prtg(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb);

// Fill in sym, a new global, for a function's definition of type tp and
// storage class bits scls. sym holds a reference to tp, takes the current
// section, and has vrflag cleared. A static function takes
// VRMODE_FILE_STATIC and the next label. Any other takes VRMODE_GLOBAL and
// vrintrno 0. nb is unused.
void SHC_CDECL set_fnct(shcfrt_sym *sym, shcfrt_type *tp, signed char scls,
                        shcfrt_decl_name *nb);

// Install the definition, of type tp, of a function over sym, a global of its
// name. sym declared that function, or is a hidden global that declared an
// object. rst_fnct reads an object's type as a function's all the same. sym
// becomes SHCFRT_NAME_OBJECT, takes the current section and loses
// VR2_HIDDEN. An extern sym becomes VRMODE_GLOBAL. tp takes the
// declaration's tbpargno. Then tp, with the declaration's FN_PROTOTYPE added,
// replaces sym's type, which sym releases. After a (void) prototype, a
// definition with no parameters and no ellipsis leaves sym's type alone. scls
// is unused.
void SHC_CDECL rst_fnct(shcfrt_sym *sym, shcfrt_type *tp, signed char scls);

// Make sym, which an initializer follows, a definition. VRMODE_EXTERN
// becomes VRMODE_GLOBAL, and any other vrmode stays.
void SHC_CDECL set_defn(shcfrt_sym *sym);

// Write the zero padding before a member of the struct whose initializer
// frame is g_inbt_top. The member is number g_inbt_top->elements, counted
// from 1. Only a member of type tp that is a struct or an array gets padding.
// Where has_prev is set and a member comes before, the padding is the gap
// after that member. Otherwise it is the member's offset. The padding goes to
// g_init_stream as g_il_tag_zero_pad and a 4-byte count, and comes off the
// frame's remaining_bytes. Padding of 0 or less writes nothing.
void SHC_CDECL put_struct_init_gap(shcfrt_type *tp, int has_prev);

// Give sym the position nb saved, or the current token's where nb is null.
// A null sym changes nothing.
void SHC_CDECL set_line(shcfrt_sym *sym, shcfrt_decl_name *nb);

// Return the union padding owed where an initializer's brace closes, and
// clear it. The sum adds union_padding from a first frame up through the
// first braced frame. While g_union_pad_size is nonzero the first frame is
// g_inbt_top. Otherwise it is g_inbt_top's parent, unless g_inbt_top is
// braced, which makes the sum 0.
int SHC_CDECL get_ungap(void);

// Return a copy of the prototype list args, or null for null. Each entry's
// copy holds its own reference to pttypep, and shares ptargnp and ptsymep
// with the original. A failed allocation reports SHC_MSG_MEMORY_OVERFLOW and
// ends the run with SHC_STAGE_STATUS_FATAL.
shcfrt_proto_arg *SHC_CDECL cpy_prtls(shcfrt_proto_arg *args);

// Return a new 8-byte name for num, a dummy name's sequence number. The name
// is num's last eight decimal digits, least significant first, with no NUL.
// The name's first character is a digit, which no identifier begins with.
// Allocation failure reports SHC_MSG_MEMORY_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_FATAL.
char *SHC_CDECL mk_dnm(int num);

// Free ptr, a name block or a name's spelling, where flag is nonzero. A flag
// of 0 leaves ptr allocated.
void SHC_CDECL fre_name(void *ptr, short flag);

// Add the specifier whose bit is new_bit to a declaration, and return the
// type its specifiers then give. *spec_bits_p holds the bits of the
// specifiers before it, which give the type cur_tp, and takes new_bit. new_tp
// is the type that a struct, union, enum or typedef name brings. A specifier
// sm_btyp refuses reports SHCFRT_MSG_BAD_TYPE_COMBINATION, returns cur_tp and
// leaves *spec_bits_p as it was. Basic specifiers and qualifiers take their
// type from g_btyptbl. A qualifier beside a type of its own goes to add_ty,
// with that type as cpy_ty returns it.
shcfrt_type *SHC_CDECL mk_btyp(short *spec_bits_p, short new_bit,
                               shcfrt_type *cur_tp, shcfrt_type *new_tp);

// Add a member of type mem_tp, named by nm, to the record st_tp, and lay it
// out. bf_width is the member's bit-field width, or -1 for an ordinary
// member. is_union is 1 for a union. A member type sm_memder refuses becomes
// int. *unit_bits_p is the width of a struct's open bit-field unit, or 0 for
// none. *bit_off_p is that unit's next bit, counted from the unit's most
// significant bit. *byte_off_p is the next free byte, or while a unit is
// open, the unit's first byte. A struct whose size passes
// SHCFRT_MAX_OBJECT_SIZE reports SHCFRT_MSG_ARRAY_SIZE_OVERFLOW and ends the
// phase with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL mk_member(shcfrt_type *st_tp, shcfrt_type *mem_tp,
                         shcfrt_decl_name *nm, int *bit_off_p, int *byte_off_p,
                         int *unit_bits_p, int bf_width, short is_union);

// Append an entry for the parameter that name names, of type ty, to the list
// head. Return head, or the entry when head is null. The entry takes over
// name, which the list's consumer frees, and a reference to ty. A K&R
// identifier list passes a null ty, which cat_sarg supplies from the
// declarations after the list. The entry's ptstrgc is a register parameter's
// where flags has SHCFRT_CLASS_BIT_REGISTER. Allocation failure reports
// SHC_MSG_MEMORY_OVERFLOW and ends the run with SHC_STAGE_STATUS_FATAL.
shcfrt_proto_arg *SHC_CDECL mk_prtls(shcfrt_proto_arg *head, shcfrt_type *ty,
                                     shcfrt_decl_name *name,
                                     unsigned char flags);

// cur_bits holds the bits of a declaration's specifiers so far. Return 0 if
// the specifier with bit new_bit can join them, or -1 if it can't. The first
// specifier always can, and a repeated specifier never can. Nor can a set of
// basic specifiers and qualifiers that no row of g_btyptbl holds. A struct,
// union, enum or typedef name stands only with const and volatile.
short SHC_CDECL sm_btyp(short cur_bits, short new_bit);

// Check *width_ptr, the width of a bit-field of type ty that name names.
// is_union is nonzero for a member of a union. Return 0, or -1 with
// *width_ptr set to -1. That width makes mk_member lay the member out as an
// ordinary one. A bit-field in a union reports SHCFRT_MSG_UNION_BITFIELD, a
// negative width SHCFRT_MSG_BAD_BITFIELD_WIDTH, and a type without bits
// SHCFRT_MSG_INVALID_BITFIELD_TYPE. An enum bit-field reports
// SHCFRT_MSG_INVALID_BITFIELD_TYPE too, through R01. R03 and later accept
// one. A width past the type's bits reports SHCFRT_MSG_BITFIELD_TOO_WIDE,
// and a width of 0 with a name SHCFRT_MSG_ZERO_WIDTH_BITFIELD.
short SHC_CDECL sm_dits(shcfrt_type *ty, const shcfrt_decl_name *name,
                        int *width_ptr, short is_union);

// Return the most bits a bit-field of integer type code tbtype can take, its
// type's width. char has 8, short 16, and int and long 32. Return 0 for a
// type that isn't an integer.
short SHC_CDECL get_bitfield_max_bits(unsigned char tbtype);

// Check that the declaration of sym, with storage class bits storage_cls,
// may take the initializer after its =. Return 0 if it may, and -1 if not.
// An extern declaration in a block reports SHCFRT_MSG_EXTERN_INITIALIZED. An
// object that has its initializer already reports
// SHCFRT_MSG_INITIALIZED_TWICE. A function or a typedef reports
// SHCFRT_MSG_ASSIGN_LVALUE with "=".
short SHC_CDECL sm_init(shcfrt_sym *sym, signed char storage_cls);

// Store the storage class bit cls_val in *out_cls and return 0, where
// *out_cls holds no class yet. Where it holds one, return -1 and leave it.
short SHC_CDECL sm_class(signed char cls_val, signed char *out_cls);

// Return -1 when count, an array's bound, is negative, and 0 otherwise. The
// caller reports a negative bound.
short SHC_CDECL sm_eary(int count);

// Check that expr, of type src_ty, may initialize an object of type dst_ty.
// Return 0 if it may, and -1 if not. A null src_ty counts as int, and a null
// dst_ty refuses. Compatible types pass, and so do two arithmetic types. A
// pointer dst_ty also takes a pointer, an array or a function, with a report
// of SHCFRT_MSG_INCOMPATIBLE_POINTER. The report is skipped where dst_ty
// points at void or src_ty's target, element or return type is void. A
// function returning void therefore converts to any pointer without one. A
// pointer dst_ty takes an integer constant 0 too.
short SHC_CDECL sm_itype(shcfrt_type *src_ty, shcfrt_type *dst_ty,
                         shcfrt_expr *expr);

// Return 1 when the types lhs and rhs disagree by types_compatible_decl, and
// 0 when they agree.
short SHC_CDECL sm_protd(shcfrt_type *lhs, shcfrt_type *rhs);

// Return 1 when the function types lhs and rhs disagree by
// types_compatible_func, and 0 when they agree.
short SHC_CDECL sm_protf(shcfrt_type *lhs, shcfrt_type *rhs);

// Refuse an array of unknown bound in the type of sym, just declared. Return
// -1 after a report, and 0 otherwise. Only a sym of vrmode VRMODE_GLOBAL,
// VRMODE_FILE_STATIC, VRMODE_BLOCK_STATIC, VRMODE_AUTO or VRMODE_REGISTER is
// checked. A sym with VR_INITIALIZED passes. The array is the first past any
// pointers and functions, so int (*p)[], which C89 allows, reports too. A
// bound of 0 there reports SHCFRT_MSG_INCOMPLETE_ARRAY and becomes 1.
short SHC_CDECL sm_cmplt(shcfrt_sym *sym);

// Check a declaration of type tp, with storage class bits storage_cls,
// against sym, the name's global. Return 1 when the types disagree by
// types_compatible_decl. Otherwise clear sym's VR2_HIDDEN and return 0. A
// declaration without a storage class turns sym's VRMODE_EXTERN into
// VRMODE_GLOBAL, a definition in the current section. A static declaration
// does the same, so extern int x; static int x; exports x, a pair C89 leaves
// undefined.
short SHC_CDECL sm_gdcl(shcfrt_sym *sym, shcfrt_type *tp,
                        signed char storage_cls);

// Return 1 when tp and the type of sym, an extern local, disagree by
// types_compatible_decl. Return 0 when they agree. storage_cls is unused.
short SHC_CDECL sm_ldcl(shcfrt_sym *sym, shcfrt_type *tp,
                        int storage_cls);

// Return 1 when a file-scope declaration may bind to sym, a global that only
// blocks have declared. Return 0 when flags, the declaration's storage class
// bits, mark it static. sym is unused. After a 0, the static declaration gets
// a global of its own, and the blocks' extern declarations still bind the
// hidden one.
short SHC_CDECL sm_ecnct(shcfrt_sym *sym, signed char flags);

// Check mem_tp as the type of a member of the record parent_tp. Return
// nonzero to refuse it, and 0 to accept it. A pointer is accepted whatever it
// points at. A record that is parent_tp, or whose member list is still open,
// reports SHCFRT_MSG_SELF_REFERENCE. A function reports
// SHCFRT_MSG_FUNCTION_MEMBER and void SHCFRT_MSG_BAD_VOID. An incomplete
// struct or union reports SHCFRT_MSG_INCOMPLETE_TAG and nothing more.
// sm_strdef finds one past arrays and functions first, so a function
// returning one reports SHCFRT_MSG_INCOMPLETE_TAG, not
// SHCFRT_MSG_FUNCTION_MEMBER. Each of those refuses. An unknown bound of the
// outer array reports SHCFRT_MSG_INCOMPLETE_ARRAY. The unknown bound refuses
// the type unless the elements are records, whose check decides instead.
short SHC_CDECL sm_memder(shcfrt_type *parent_tp,
                          shcfrt_type *mem_tp);

// Return -1 when tp, past its arrays and functions, is an incomplete struct
// or union. Return 0 otherwise, as for any pointer.
short SHC_CDECL sm_strdef(shcfrt_type *tp);

// Return -1 when tp, past its arrays, is void. Return 0 otherwise, as for a
// pointer or a function.
short SHC_CDECL sm_voty(shcfrt_type *tp);

// Refuse each parameter of void type in the prototype list arg, and give it
// int's type instead. A lone unnamed void, which spells an empty list,
// passes. Return -1 when any is refused, and 0 otherwise. A longer list stops
// at its first entry without a type. free_type_node neither counts nor frees
// void, a basic type.
short SHC_CDECL sm_args(shcfrt_proto_arg *arg);

// Check the parameter lists in tp, a declarator's type, and drop their
// names. Return -1 when a list, at any depth, has an entry without a type,
// and 0 otherwise. That entry, from an identifier list, becomes int. Each
// parameter's name block is freed, and its ptargnp set to 0. The walk stops
// at a struct or union.
short SHC_CDECL sm_dclfun(shcfrt_type *tp);

// Return a new descriptor of type code type_byte. Its tbrefcnt is 0: the
// caller holds no reference until it adds one. A pointer, array or function
// takes base as its next_type, with a reference to it. base must not be null
// there. A record or enum with a null base is a new definition without
// members. With a base, the descriptor refers to that definition and takes a
// reference to it. Before R31, that definition loses its qualifier bits, and
// the reference keeps them. Out of memory reports SHC_MSG_MEMORY_OVERFLOW and
// ends the run with SHC_STAGE_STATUS_FATAL. Any other type code reports
// SHCFRT_MSG_UNKNOWN_TYPE_CODE and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_type *SHC_CDECL alloc_type_node(int type_byte,
                                       shcfrt_type *base);

// Return a new descriptor of type_byte over old_tp's next type, and free
// old_tp. The new descriptor takes over old_tp's reference to that type.
// Nothing else may hold old_tp. Parameter adjustment turns an array into a
// pointer with it.
shcfrt_type *SHC_CDECL replace_type_node(int type_byte,
                                         shcfrt_type *old_tp);

// Point dst's next_type at src's and return dst. No reference is added:
// mrg_ty borrows the link so after refusing a declarator.
shcfrt_type *SHC_CDECL copy_type_next(shcfrt_type *src,
                                      shcfrt_type *dst);

// Release one reference to tp, which may be null. A basic type stays as it
// is. At the last reference, free_type_node frees tp and what tp owns. A
// record owns its member blocks and their names. An enum owns its enmems
// nodes, and a function its parameter blocks. tp also releases its references
// to its next type and to its members' and parameters' types. An indirect
// record or enum owns only its reference to its definition.
void SHC_CDECL free_type_node(shcfrt_type *tp);

#if !defined(_MSC_VER)
// Return a pointer to base for an expression node. The native build's list
// holds the pointer's one reference.
shcfrt_type *SHC_CDECL alloc_expression_pointer(shcfrt_type *base);

// Release the reference each listed pointer holds, and empty the list.
void SHC_CDECL release_expression_pointers(void);
#endif

// Return the declarator type tp with an array of count elements added, 0 for
// an unknown bound. A null tp gives an array whose element type mrg_ty fills
// in later, of size 1 until then. An array tp takes the new array at its
// head, and an unknown count there reports SHCFRT_MSG_INCOMPLETE_ARRAY and
// becomes 1. Any other tp becomes the element type, with a reference. A
// function tp reports SHCFRT_MSG_ARRAY_OF_FUNCTIONS and is returned as it
// is. A void tp reports SHCFRT_MSG_BAD_VOID and gives int.
//
// A seventh dimension reports SHCFRT_MSG_ARRAY_DIMENSIONS, and an array past
// SHCFRT_MAX_OBJECT_SIZE bytes SHCFRT_MSG_ARRAY_SIZE_OVERFLOW. More than
// SHCFRT_MAX_DERIVED_MODS derivations report SHCFRT_MSG_DERIVED_TYPE_DEPTH.
// Each of those three ends the run with SHC_STAGE_STATUS_FATAL.
shcfrt_type *SHC_CDECL mk_aryty(shcfrt_type *tp, int count);

// Return a function type returning ret_tp, with the parameter list args,
// which it takes. The type has FN_VARIADIC where varargs is nonzero. A null
// ret_tp gives a function whose return type mrg_ty fills in later.
// FN_PROTOTYPE marks a list, and tbargno and tbpargno both count its entries.
// A ret_tp that is a function reports SHCFRT_MSG_FUNCTION_RETURNS_FUNCTION,
// and one that is an array SHCFRT_MSG_FUNCTION_RETURNS_ARRAY. Either is
// returned as it is, and args stays the caller's. More than
// SHCFRT_MAX_DERIVED_MODS derivations report SHCFRT_MSG_DERIVED_TYPE_DEPTH
// and end the phase with SHC_STAGE_STATUS_FATAL.
shcfrt_type *SHC_CDECL mk_prtty(shcfrt_type *ret_tp, shcfrt_proto_arg *args,
                                short varargs);

// Return a pointer to tp, which gains a reference. The parser's const and
// volatile bits in qual_bits make the pointer const and volatile. Its code
// holds them in its qualifier bits. A null tp gives a pointer whose target
// mrg_ty fills in later. More than SHCFRT_MAX_DERIVED_MODS derivations
// report SHCFRT_MSG_DERIVED_TYPE_DEPTH and end the phase with
// SHC_STAGE_STATUS_FATAL.
shcfrt_type *SHC_CDECL mk_point(shcfrt_type *tp, short qual_bits);

// Copy the current token's spelling, hash and position into *name.
// name->name_ptr is the token's text, not a copy. col_flags takes flags_34,
// whose SHCFRT_TOK_HAS_BUCKET marks text that a bucket or a table owns.
void SHC_CDECL mk_nmblk(shcfrt_decl_name *name);

// Return an assignment node of lhs's type, rhs to lhs, for an automatic
// scalar's initializer. Arithmetic sides whose codes differ but for
// qualifiers convert rhs to lhs's code. That conversion reports
// SHCFRT_MSG_PRECISION_LOST where check_usual_conv_loss says it can lose a
// value. A pointer, array or function lhs takes the same kinds of rhs. They
// report SHCFRT_MSG_INCOMPATIBLE_POINTER where types_compatible_init calls
// them incompatible and neither side points to void. Any other rhs must be
// an integer constant 0, or it reports SHCFRT_MSG_BAD_INITIALIZER_TYPE and
// the node becomes int. Any other lhs reports
// SHCFRT_MSG_BAD_INITIALIZER_TYPE.
shcfrt_expr *SHC_CDECL mk_assp(shcfrt_expr *lhs,
                               shcfrt_expr *rhs);

// Return the shared basic type that g_btyptbl gives the specifier bits
// typbits, with no reference added. Bits that no entry holds report
// SHCFRT_MSG_NO_BASIC_TYPE and end the phase with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_type *SHC_CDECL alc_bty(short typbits);

// Return tp's type with the first of qual_bits' specifier bits applied to
// its code, in the order short, long, signed, unsigned, float, double, const,
// volatile and void. Bits that hold char or int leave the code as it is.
// Before R31, the result is g_static_btyp_pool's entry for the new code where
// the pool has one. Where tp is an enum or the pool lacks the code, tp is
// changed in place instead. R31 and later change tp in place where it is a
// pointer, array or function, or carries a typedef's qualifier bits.
// Otherwise they change a copy_type_for_alias copy.
shcfrt_type *SHC_CDECL add_ty(shcfrt_type *tp, short qual_bits);

// Return the type of the visible tag that name names, or null for none. A
// tag found stores its kind in *kind_out and its block level in *level_out.
// The kind is 0 for a struct, 1 for a union and 2 for an enum. Without a tag,
// both stay as they are.
shcfrt_type *SHC_CDECL sr_tag(short *kind_out,
                              shcfrt_decl_name *name,
                              short *level_out);

// Return the size in bytes of type tp by get_type_size, or 0 for a null tp
// or void.
int SHC_CDECL get_size(shcfrt_type *tp);

// Join outer, a declarator's run of arrays, to the array type inner below
// it. mrg_ty does so for an array of arrays. inner must not be null, and
// gains a reference. Each of outer's arrays then counts inner's dimensions
// too, takes its element size again and takes inner's code. An unknown bound
// in inner reports SHCFRT_MSG_INCOMPLETE_ARRAY and becomes 1, in inner
// itself. More than SHCFRT_MAX_ARRAY_DIMS dimensions report
// SHCFRT_MSG_ARRAY_DIMENSIONS, and an array past SHCFRT_MAX_OBJECT_SIZE bytes
// SHCFRT_MSG_ARRAY_SIZE_OVERFLOW. Each ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL mrg_ary(shcfrt_type *outer, shcfrt_type *inner);

// Set the element size of each of tp's tbdmno arrays from the type below it.
// Where that type is not yet known, the size is 1.
void SHC_CDECL set_arys(shcfrt_type *tp);

// Return 1 when the current token is a delimiter that mask's SHCFRT_DELIM_
// bits select, and 0 when it isn't.
short SHC_CDECL mtch_tk(unsigned char mask);

// Return the type of the typedef name at the current token, or null for any
// other token. R31 and later keep a typedef's type in data_1c.typedef_type,
// and earlier releases in vttypep.
shcfrt_type *SHC_CDECL get_tydef(void);

// Return how many pointers, arrays and functions start tp's chain. The type
// builders refuse more than SHCFRT_MAX_DERIVED_MODS.
short SHC_CDECL get_mods(shcfrt_type *tp);

// Join the declarator chain decl to base, the type its last node derives
// from, and return decl. base must not be null. Where decl's last node joins
// base, base gains a reference from it.
//
// Four declarators are refused. A pointer to a function with an identifier
// list reports SHCFRT_MSG_NO_PARAM_TYPE, and a function returning an
// array SHCFRT_MSG_FUNCTION_RETURNS_ARRAY. An array of functions reports
// SHCFRT_MSG_ARRAY_OF_FUNCTIONS, and a function returning a function
// SHCFRT_MSG_FUNCTION_RETURNS_FUNCTION. Each returns decl's last node alone,
// over base's next type and without a reference.
//
// An array of void reports SHCFRT_MSG_BAD_VOID, and decl's last node joins
// int in base's place. An array past SHCFRT_MAX_OBJECT_SIZE bytes reports
// SHCFRT_MSG_ARRAY_SIZE_OVERFLOW, and more than SHCFRT_MAX_DERIVED_MODS
// derivations SHCFRT_MSG_DERIVED_TYPE_DEPTH. Each of those two ends the run
// with SHC_STAGE_STATUS_FATAL.
shcfrt_type *SHC_CDECL mrg_ty(shcfrt_type *base,
                              shcfrt_type *decl);

// Copy len bytes from src to dst, one at a time from the first.
void SHC_CDECL cpy_blk(char *dst, char *src, short len);

// Free the block of arg, a parameter of the function type fn_tp. Return the
// parameter after arg, for the caller to link in its place. arg's type and
// name stay as they are. fn_tp's tbpargno and tbargno both lose one where
// tbpargno is above 0. Otherwise tbargno alone does, where it is above 0.
shcfrt_proto_arg *SHC_CDECL chg_prot(shcfrt_type *fn_tp,
                                     shcfrt_proto_arg *arg);

// Return a copy of the pointers, arrays and functions that start tp's chain.
// The copy shares the type below them, which gains a reference. The chain
// must end in a type. Each function's copy takes its own parameter list from
// cpy_prtls. The first copy has no reference, as alloc_type_node's new
// descriptor has none. Each later copy has one, from the copy above it. A tp
// that starts with none of them is returned as it is, with no reference
// added. Out of memory reports SHC_MSG_MEMORY_OVERFLOW and ends the run
// with SHC_STAGE_STATUS_FATAL.
shcfrt_type *SHC_CDECL cpy_ty(shcfrt_type *tp);

// Add em_sym, an enumerator's symbol, at the end of enum_tp's enmems list.
// In R31 and later the list is that of the definition enum_tp refers to. Out
// of memory reports SHC_MSG_MEMORY_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL mk_emmem(shcfrt_type *enum_tp,
                        shcfrt_enum_sym *em_sym);

// Return 1 when lhs and rhs are compatible for an assignment or an argument,
// and 0 otherwise. Where either side is an array and the other an array or
// pointer, both step down one level. Where one is a function and the other a
// pointer, the pointer steps down one level. From there, each level must
// agree in its code but for qualifiers, and in tbflag's kind. Qualifiers are
// ignored at every level, so an int * takes a const int *. Records and enums
// must share a definition. Functions must agree in FN_PROTOTYPE and
// FN_VARIADIC, and under a prototype in their parameters' types by this
// test. Arrays must agree in their bounds and element sizes. R31 and later
// compare the codes effective_type gives, which take a record's alignment
// from its definition. They measure array elements by get_size, where earlier
// releases compare tbelesz.
int SHC_CDECL types_compatible_init(shcfrt_type *lhs,
                                    shcfrt_type *rhs);

// Return 1 when lhs and rhs, the types of a function's two declarations, are
// compatible, and 0 otherwise. One of them can be the function's definition.
// Each level of the two chains must agree in its code and in tbflag's kind.
// Without FN_PROTOTYPE in lhs, no parameter is compared. With it, the
// parameters' types must agree by this test, and so must FN_VARIADIC. A
// prototype of (void) in lhs agrees with any rhs of no parameters. An rhs
// with both a prototype and an ellipsis is the exception. Records, enums and
// arrays agree as types_compatible_init's do. R31 and later compare
// effective_type's codes and get_size's element sizes, as
// types_compatible_init does.
int SHC_CDECL types_compatible_func(shcfrt_type *lhs,
                                    shcfrt_type *rhs);

// Return 1 when lhs and rhs are compatible as one name's two declarations,
// and 0 otherwise. Each level of the two chains must agree in its code,
// qualifiers included, and in tbflag's kind. Records and enums must share a
// definition. Functions must agree in FN_PROTOTYPE and FN_VARIADIC, and under
// a prototype in their parameters' types by this test. Arrays must agree in
// their bounds and element sizes. Where one array's bound is unknown, it
// first takes the other's, even where the two then disagree. R31 and later
// compare effective_type's codes and get_size's element sizes, as
// types_compatible_init does.
int SHC_CDECL types_compatible_decl(shcfrt_type *lhs,
                                    shcfrt_type *rhs);

// Return the size in bytes of type tp, from g_type_size_table by its code. A
// record takes its definition's tbstsize. An array takes its bound times its
// element's size. That size is tbelesz before R31, and from R31 the element
// type's own where the array has one. An array whose size comes to 0, as one
// of unknown bound does, takes a pointer's. A function's, void's or any other
// code reports SHCFRT_MSG_SIZELESS_TYPE and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
int SHC_CDECL get_type_size(shcfrt_type *tp);

// Return a new unsigned long constant node holding the size of the type
// ptr_expr's type points to.
shcfrt_expr *SHC_CDECL make_pointee_size_const(shcfrt_expr *ptr_expr);

// Return 1 when expr is an array or a pointer to a type of known size.
// Return 0 otherwise. Void, a function, a record without members and an
// array of unknown bound have no known size.
int SHC_CDECL is_indexable_expr(shcfrt_expr *expr);

// Return 1 when expr is a void pointer whose one operand is an integer
// constant 0. (void *)0 is such a pointer. Return 0 otherwise. A void
// pointer's one operand is folded in place, as is_int_zero_const_expr folds
// it.
int SHC_CDECL is_void_ptr_null_const(shcfrt_expr *expr);

// Return 1 when expr is an integer constant expression whose value is 0, and
// 0 otherwise. eval_const_expr first folds any integer constant expression in
// place, whatever its value.
int SHC_CDECL is_int_zero_const_expr(shcfrt_expr *expr);

// Return 1 when the type code tbtype is a pointer's, an array's or a
// function's, and 0 otherwise.
int SHC_CDECL is_pointer_or_array_type(int tbtype);

// Return 1 when expr's type is a pointer to void, and 0 otherwise.
int SHC_CDECL is_void_ptr_expr(shcfrt_expr *expr);

// Return the definition that the record type tp refers to, where tp is
// indirect and refers to one. Return tp itself otherwise.
shcfrt_type *SHC_CDECL resolve_struct_type(shcfrt_type *tp);

// Return 1 when the record types lhs and rhs share a definition, and 0 when
// they don't.
int SHC_CDECL same_struct_type(shcfrt_type *lhs,
                               shcfrt_type *rhs);

// Return the member list of record tp's definition, or null while it has
// none.
shcfrt_member *SHC_CDECL get_struct_members(shcfrt_type *tp);

// Return the tag symbol that record tp's definition holds.
shcfrt_sym *SHC_CDECL get_struct_tag_sym(shcfrt_type *tp);

// Return the definition that the enum type tp keeps in info_08.enmems, where
// tp is indirect and has one. Return tp itself otherwise.
shcfrt_type *SHC_CDECL resolve_enum_type(shcfrt_type *tp);

// Return the enumerator list of enum tp's definition.
shcfrt_enum_member *SHC_CDECL get_enum_members(shcfrt_type *tp);

// Return the tag symbol that enum tp's definition holds.
shcfrt_sym *SHC_CDECL get_enum_tag_sym(shcfrt_type *tp);

// Convert the operands *lhs_p and *rhs_p to their common type, and return its
// code. That code is the higher of theirs without qualifiers, and at least
// int's. The codes rise in the order the conversions rank the types: int,
// unsigned int, long, unsigned long, float, double and long double. So
// unsigned int and long give long, where C89 gives unsigned long. An operand
// of a lower code is wrapped in a cast node.
unsigned char SHC_CDECL usual_arith_conv(shcfrt_expr **lhs_p,
                                         shcfrt_expr **rhs_p);

// Return the alignment in bytes of type code tbtype: 1, 2 or 4. Return 0 for
// a function, void or any other code without one.
int SHC_CDECL get_type_alignment(int tbtype);

// Return the bytes to add to offset to align it for type code tbtype. An
// aligned offset, or a code without an alignment, takes 0.
int SHC_CDECL get_alignment_padding(int offset, int tbtype);

// Return 1 when converting src to dst's type can lose part of its value, and
// 0 when it can't. Equal codes and bit-fields return 0. A table holds 1
// where both types are integers, or both floating, and dst's is smaller. The
// sizes are those get_type_size gives. A table holds 0 for any other pair.
// SHCFRT_DOUBLE_AS_FLOAT selects g_conv_loss_tbl_f1, and an -fpu precision
// g_conv_loss_tbl_f2.
int SHC_CDECL check_usual_conv_loss(const shcfrt_expr *dst,
                                    const shcfrt_expr *src);

#if SHC_RELEASE >= 5031
// Return tp's type code. A record gives the code of the definition
// resolve_struct_type finds for it, with tp's qualifiers added. Any type but
// a record or an array of records gives its own tbtype. An array of records,
// at any depth, gives the array code for its records' alignment. That code
// keeps tp's qualifiers. An alignment other than 1, 2 or 4 reports
// SHCFRT_MSG_BAD_RECORD_ALIGN there and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
signed char SHC_CDECL effective_type(shcfrt_type *tp);

// Return a new type with the code effective_type gives tp, and with tp's
// typedef_sym. A record or enum copy is indirect, with TF_INDIRECT set. It
// holds a reference to the definition tp resolves to. That definition loses
// its qualifier bits. A pointer, array or function copy holds a reference to
// tp's next type. An array copy also takes tp's bound, element size and
// tbdmno. A function copy takes tp's parameter counts, flags and list. Any
// other copy is a basic type's short descriptor, which ends before info_08.
// It takes tp's tbflag. The caller owns no reference to the copy until it
// increments tbrefcnt. Allocation failure reports SHC_MSG_MEMORY_OVERFLOW
// and ends the run with SHC_STAGE_STATUS_FATAL.
shcfrt_type *SHC_CDECL copy_type_for_alias(shcfrt_type *tp);
#endif

// Parse sym's initializer and return 0, or -1 for one in error. A static
// object's values go to the .int stream. An automatic struct or array takes
// its values from a dummy that cat_dsym enters, and the function's tree
// copies the dummy to it. The function's tree assigns an automatic scalar its
// initializer's value. An array of unknown bound takes it from the
// initializer.
short SHC_CDECL init2(shcfrt_sym *sym);

// Parse the initializer at the current token for an object of type tp, into
// the frame at g_inbt_top. Return 0, or -1 after an error, with the tokens
// skipped to the next ;. A static initializer, where is_const_init is
// nonzero, writes its values and padding to the .int stream. An automatic
// one stores its expression's tree in *expr_out_p. A string for an array of
// char stores its length in *str_len_p. *elem_cnt_p gains a count of the
// elements initialized, which no caller reads.
short SHC_CDECL initizer(shcfrt_type *tp, short is_const_init,
                         shcfrt_expr **expr_out_p, int *elem_cnt_p,
                         int *str_len_p);

// Return 1 when the function whose AST_FUNCTION is node may be inlined, and
// 0 when it may not. A null node returns 0. A parameter with
// VR_ADDRESS_TAKEN rules inlining out. While the global list is empty, the
// parameters alone decide. Otherwise the list must hold the function's
// global, of SHCFRT_NAME_OBJECT and node's symbol number. That global's type
// must lack FN_VARIADIC.
int SHC_CDECL can_inline_call(shcfrt_expr *node);

// Follow ast, the next node emit_ast_preorder writes to .ila. At a
// definition's AST_FUNCTION, a function that #pragma inline names becomes an
// explicit candidate. A #pragma inline_asm function is listed at once. Any
// other function becomes an automatic candidate while the request's
// inline_limit is nonzero and no node of g_pragma_attr_list is pending. A
// candidate is listed at its outer block's AST_END_BLOCK if can_inline_call
// accepts it. An explicit candidate it refuses reports
// SHCFRT_MSG_INLINE_NOT_EXPANDED.
void SHC_CDECL track_inline_func_ast(shcfrt_expr *ast);

// Append to the request the entry for func_ast's function, with its symbol
// number and g_inline_func_offset. In the idle state the entry is a #pragma
// inline_asm function's. That entry goes on inlasm_list with
// g_cur_inlasm's declared size. Otherwise the entry goes on inline_list,
// marked automatic in the automatic state. Outside R10, total_inline_nodes
// then sums the node counts of inline_list's functions, stopping at
// 0xffffffff. Allocation failure reports SHC_MSG_MEMORY_OVERFLOW and ends the
// phase with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL record_inline_func_entry(shcfrt_expr *func_ast);

// Return the bucket for the len bytes at str. len counts the final NUL and
// any NUL before it.
unsigned int SHC_CDECL hash_string_lit(const char *str, int len);

// Return the symbol of section sec_no's copy of the len bytes at str in
// bucket hash. Return 0 when that section has no copy.
short SHC_CDECL find_str_lit_pool(short len, const char *str, unsigned int hash,
                                  short sec_no);

// Append a copy of the len bytes at str to bucket hash, with its symbol,
// label and section numbers. The copy's last byte becomes a NUL. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_FATAL.
void SHC_CDECL insert_string_lit(short sym_no, int label_no, short sec_no,
                                 short len, const char *str, unsigned int hash);

// Find or make the label of the len bytes at str, a string literal of type
// code type_byte. Store its symbol number in *out_sym_no. Return 1 for a new
// label, and 0 for the copy the current section pooled. With the
// request's strings_in_data set, nothing is pooled and every literal is new.
// Each new literal writes its string record and takes the next label. A
// label past SHCFRT_MAX_LABEL_ID reports SHCFRT_MSG_TOO_MANY_LABELS and ends
// the phase with SHC_STAGE_STATUS_FATAL. The record holds len and the size of
// the C string at str, its NUL counted. An embedded NUL makes that size
// smaller than len.
int SHC_CDECL intern_str_lit(short len, const char *str, short type_byte,
                             short *out_sym_no);

// Fold the constant expression expr into *out and free its tree. A null
// target_ty asks for an int, as an array bound, a bit-field width or an
// enumerator does. out->tbtype is target_ty's type, or int's for a null
// target_ty. Where folding turned an address into an integer or the
// reverse, out->tbtype is the folded expression's type. An integer value for
// a pointer target is stored as an int. sm_cnst returns 0, or 3 when the
// conversion to the target can lose part of the value. Either way *out holds
// the value. An expression that isn't constant returns 1, and a type sm_itype
// refuses returns 2. Neither writes a value.
short SHC_CDECL sm_cnst(shcfrt_expr *expr, shcfrt_type *target_ty,
                        shcfrt_const_value *out);

// Walk the tree at node and the trees of its later siblings. Return 0 at a
// call, an increment or decrement, an assignment or a comma, and else 1.
int SHC_CDECL has_no_side_effects(shcfrt_expr *node);

// Return 1 if the tree at node has no side effects and is an integer
// constant expression by check_int_const_nodes, and 0 otherwise.
int SHC_CDECL check_int_const_expr(shcfrt_expr *node);

// Walk the tree at node and the trees of its later siblings. Return 1 if
// each node can stand in an integer constant expression, and else 0. Each
// leaf must be an integer constant. No operator may be a member or bit-field
// access, an address-of or a dereference. A cast must be to an integer
// type.
int SHC_CDECL check_int_const_nodes(shcfrt_expr *node);

// Replace each &*x and *&x in the tree at *node_ptr, and in its later
// siblings' trees, by x. *node_ptr becomes x where the root is such a pair.
// A failed splice reports SHCFRT_MSG_SPLICE_FAILED or
// SHCFRT_MSG_CHILD_SPLICE_FAILED and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL strip_addr_deref_pairs(shcfrt_expr **node_ptr);

// Return nonzero if the tree at *node_ptr has no side effects and passes the
// address check. Return 0 if it fails either. A tree without side effects
// loses its &* and *& pairs before that check, which can change *node_ptr.
// g_in_addr_of is cleared for the check. The address check is
// check_const_addr_expr's, which callers before R04 reach by the name
// check_init_const_nodes.
int SHC_CDECL check_init_const_expr(shcfrt_expr **node_ptr);

// Walk the tree at node and the trees of its later siblings. Return 1 if
// each node passes, and else 0. A function symbol passes. Any other symbol
// fails without static storage. A symbol with static storage passes as an
// array or as a record whose member is taken. While g_in_addr_of is set, any
// symbol with static storage passes. An & sets g_in_addr_of for its operand
// and also for the & node's later siblings. The y of &x + y therefore
// passes, though its value is read. A bit-field access returns 0, as does a
// member access or dereference that reads a value. g_in_addr_of is as it was
// on return. Before R04 this is check_const_addr_expr's code under another
// name, and from R04 on nothing defines it.
int SHC_CDECL check_init_const_nodes(shcfrt_expr *node);

// Walk the tree at node and the trees of its later siblings. Return 1 if
// each leaf is a constant, and else 0.
int SHC_CDECL is_const_cond_expr(shcfrt_expr *node);

// Fold the tree at node into node's data.value and free its children. The
// caller frees node once it has read the value. A pointer that folds to no
// symbol, an absolute address, takes TB_ULONG's code.
void SHC_CDECL eval_const_expr(shcfrt_expr *node);

// Fold the trees at node and at its later siblings, operands first. Each
// folded root is left on the constant stack. Each function, array or record
// node takes TB_POINTER's code before it folds. A symbol becomes a constant
// at offset 0 of its symbol number. For a string literal that number is the
// one put_stre pools the string under. An operator no fold takes reports
// SHCFRT_MSG_UNKNOWN_CONST_OP and ends the run with
// SHC_STAGE_STATUS_INTERNAL. Every operand folds before its operator, so
// 0 && 1 / 0, 1 || 1 / 0 and 1 ? 2 : 1 / 0 each report
// SHCFRT_MSG_ZERO_DIVISOR.
void SHC_CDECL eval_const_tree(shcfrt_expr *node);

// Fold the member access at node into its base's address plus the member's
// byte offset.
void SHC_CDECL eval_const_member_offset(shcfrt_expr *node);

// Fold the unary operator at node. & and * keep the operand's address, and !
// of an address is 0.
void SHC_CDECL eval_const_unary(shcfrt_expr *node);

// Fold the cast at node, converting the value to node's type. An integer
// cast narrower than int wraps the value to its width. A pointer cast of an
// integer takes TB_UINT's code, and of a floating value TB_ULONG's. A cast of
// an address to another type keeps the address and the operand's type. A
// cast of an address to a floating type reports SHCFRT_MSG_BAD_FLOAT_CAST. A
// cast of an address to an integer narrower than int reports
// SHCFRT_MSG_BAD_CONST_CAST. A cast of an address to any integer reports
// SHCFRT_MSG_BAD_CONST_EXPR where it isn't the tree's root.
void SHC_CDECL eval_const_cast(shcfrt_expr *node);

// Fold the product, quotient or remainder at node by node's type. Fold status
// 1 reports SHCFRT_MSG_FLOAT_INEFFECTIVE, and status 4
// SHCFRT_MSG_FLOAT_DIVIDE_BY_ZERO. Status 6, an integer division by zero,
// reports SHCFRT_MSG_ZERO_DIVISOR.
void SHC_CDECL eval_const_mul_div(shcfrt_expr *node);

// Fold the sum or difference at node. An address plus or minus an integer
// keeps the address's symbol. A pointer-typed result of two integers takes
// TB_UINT's code. A difference of two addresses of one symbol is their
// offsets' difference. Addresses of two symbols report
// SHCFRT_MSG_ADDRESS_DIFFERENCE. Fold status 1 reports
// SHCFRT_MSG_FLOAT_INEFFECTIVE.
void SHC_CDECL eval_const_add_sub(shcfrt_expr *node);

// Fold the shift at node by node's signedness.
void SHC_CDECL eval_const_shift(shcfrt_expr *node);

// Fold the comparison at node. The left operand's type chooses the
// comparison. A value stored as a long double compares as a double. Two
// addresses of one symbol compare their offsets as unsigned. Addresses of two
// symbols report SHCFRT_MSG_ADDRESS_COMPARE and compare false.
void SHC_CDECL fold_rel_op(shcfrt_expr *node);

// Fold the == or != at node. Operands whose type codes differ compare
// unequal, and their values go unread. A qualifier bit counts, so
// (const int)1 == 1 folds to 0. So does (int *)0 == 0, whose cast takes
// TB_UINT's code. Operands of one type compare as fold_rel_op compares them.
// Addresses of two symbols compare unequal, with no report.
void SHC_CDECL fold_eq_op(shcfrt_expr *node);

// Fold the && or || at node. The right operand decides the result only where
// the left one leaves it open. The left leaves it open when true for &&, and
// when false for ||.
void SHC_CDECL fold_logical_and_or(shcfrt_expr *node);

// In the original each of these names is its fold's own code. In the native
// build each calls its fold. Before R04, eval_const_tree reaches the folds by
// these names.
void SHC_CDECL eval_const_rel(shcfrt_expr *node);
void SHC_CDECL eval_const_eq(shcfrt_expr *node);
void SHC_CDECL eval_const_logic(shcfrt_expr *node);

// Fold the &, ^ or | at node by node's signedness.
void SHC_CDECL eval_const_bit(shcfrt_expr *node);

// Fold the ?: at node. A condition is true when it is nonzero, and an address
// is always true. The chosen operand's value is copied as that operand's
// type stores it, not converted to node's type. A pointer-typed result that
// copies an integer takes TB_UINT's code.
void SHC_CDECL eval_const_cond(shcfrt_expr *node);

// The constant stack, of SHCFRT_CONST_STACK_DEPTH nodes. Each fold pops its
// operands, writes its result into its operator's node and pushes that node.
// const_stack_reset empties the stack. Pushing onto a full stack reports
// SHCFRT_MSG_CONST_STACK_FULL, and popping an empty one
// SHCFRT_MSG_CONST_STACK_EMPTY. Either ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL const_stack_push(shcfrt_expr *node);
shcfrt_expr *SHC_CDECL const_stack_pop(void);
void SHC_CDECL const_stack_reset(void);

// The dumps print to stdout, and callers run them under SHCFRT_DBG_DECLS.
//
// dump_symbol_entry prints sym's fields under a header that names tag. It
// prints sym's type too, unless tag begins with '0', as the other dumps'
// tags do. A type and its tag then don't print each other without end.
void SHC_CDECL dump_symbol_entry(shcfrt_sym *sym,
                                 const char *tag);

// Print an enumerator's fields under a header that names tag, then its type
// at level 0x78.
void SHC_CDECL dump_enum_symbol(shcfrt_enum_sym *sym,
                                const char *tag);

// Print the type tp under a header that gives level. A pointer's target, an
// array's element and a function's return type follow at level + 1. A
// function prints its parameters too, and a struct or union its members and
// tag. An enum prints its members and tag unless level is 0x78.
void SHC_CDECL dump_type_block(shcfrt_type *tp, int level);

// Print the member mp and the members after it, each one level deeper. Each
// member's type prints through dump_nested_type_block. The ADDRESS line
// prints stnamel, not mp.
void SHC_CDECL dump_member_block(shcfrt_member *mp, int level);

// Print tp as dump_type_block does, but give a struct, union or enum only
// its tag, not its members. A member's type prints this way. A record that a
// member points back at then prints again, without its members. A
// function's parameters still print through dump_type_block, members
// included. A dump of struct S { void (*f)(struct S *); } therefore never
// ends.
void SHC_CDECL dump_nested_type_block(shcfrt_type *tp, int level);

// Print the parameter pp, with its symbol and type, and the parameters after
// it, each one level deeper.
void SHC_CDECL dump_proto_arg_block(shcfrt_proto_arg *pp,
                                    int level);

// Print a statement label's fields under a header that names tag.
void SHC_CDECL dump_label_symbol(shcfrt_label_sym *lp,
                                 const char *tag);

// Print the enumerator list ep, each node one level deeper, and each
// enumerator through dump_enum_symbol.
void SHC_CDECL dump_enum_member_block(shcfrt_enum_member *ep,
                                      int level);

#endif // SHCFRT_SEMA_H
