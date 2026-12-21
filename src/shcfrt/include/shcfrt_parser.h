// The recursive-descent parser of a translation unit: its declarations,
// statements and expressions, which it builds into trees and emits
// statement by statement (parser).
#ifndef SHCFRT_PARSER_H
#define SHCFRT_PARSER_H

#include "shcfrt_ast.h"
#include "shcfrt_lexer.h"

// The most open if, switch and loop statements, open for statements, and
// switch statements in a unit. SHCFRT_EXPR_DUMP_DEPTHS bounds
// dump_expr_tree_rec's table. SHCFRT_NO_CONVERSION is what
// compound_assign_conv_type returns for no cast, and SHCFRT_INVALID_SIZE what
// build_sizeof_expr gives a size it refuses.
#define SHCFRT_MAX_CTRL_NEST 0x20
#define SHCFRT_MAX_FOR_NEST 0x10
#define SHCFRT_MAX_SWITCHES 0x100
#define SHCFRT_EXPR_DUMP_DEPTHS 11
#define SHCFRT_NO_CONVERSION 0xff
#define SHCFRT_INVALID_SIZE 4

// Whether check_const_addr_expr is under a '&'. shcfrt_data.c defines it
// before R04, and top_file.c from R04 on.
extern short g_in_addr_of;
// Set once a declaration has a syntax error, so that dr and dr2 report no
// more of it.
extern short g_decl_syntax_err;
// The open if, switch and loop statements, the open for statements, and the
// open statements a break or a continue may leave. g_switch_count counts
// every switch of the unit and never falls.
extern signed char g_ctrl_nest_depth;
extern signed char g_for_nest_depth;
extern signed char g_break_nest_depth;
extern signed char g_continue_nest_depth;
extern short g_switch_count;
extern unsigned char g_expr_err_flags;
// Bits of g_expr_err_flags. SHCFRT_EXPR_INITIALIZER is set while an
// initializer of static storage or of an aggregate is parsed, and the
// string literals it reads wait for release_initializer_literals.
// emit_diag_by_file_id sets SHCFRT_EXPR_ERROR_RECORDED for every error of
// 2000 or more.
#define SHCFRT_EXPR_INITIALIZER 0x01
#define SHCFRT_EXPR_ERROR_RECORDED 0x02
// 1 when the last '(' that parse_primary_expr opened has a name for its
// first token. Parsing that name clears it.
extern int g_paren_ident_flag;
// The symbols of the last implicit function build_ident_expr declared, and
// whether its file-scope symbol was there before.
extern int g_impl_fn_had_global;
extern shcfrt_sym *g_impl_fn_local_sym;
extern shcfrt_sym *g_impl_fn_global_sym;
// format_arg_index's result.
extern char g_arg_idx_buf[];
// dump_expr_tree_rec's depth, and its place among the siblings at each
// depth.
extern int g_expr_dump_depth;
extern int g_expr_dump_sibling[SHCFRT_EXPR_DUMP_DEPTHS];

// Emit the #pragma asm block at g_asmb_head as an AST_ASM statement at the
// block's position, then take it off the queue and free it. node and entry
// are the caller's locals for the node and the queue entry. The macro is a
// block, not a do-while: from a do-while, VC4.1 changes R10's tyspec and
// R32's dnspecls, which follow its use in top_parser.c.
#define SHCFRT_EMIT_QUEUED_ASM(node, entry)                                    \
    {                                                                          \
        (node) = alloc_expr_node();                                            \
        (node)->op = AST_ASM;                                                  \
        (node)->data.file_no = g_asmb_head->file_no;                           \
        (node)->data.line_no = g_asmb_head->line_no;                           \
        (node)->list_no = g_asmb_head->list_no;                                \
        (node)->data.value.assembly.file_offset = g_asmb_head->file_off;       \
        (node)->data.value.assembly.block.size = g_asmb_head->declared_size;   \
        emit_ast_expr_stmt(node);                                              \
        free_expr_tree(0, (node));                                             \
        (entry) = g_asmb_head;                                                 \
        g_asmb_head = (entry)->next;                                           \
        stock_free(entry);                                                     \
    }

// Skip tokens after a syntax error in an expression, up to the next ';', '{',
// '}', statement keyword or the end of input, which stays current.
#define SHCFRT_SKIP_EXPR()                                                     \
    while (g_cur_tok->delim_kind != SHCFRT_SEMICOLON &&                        \
           g_cur_tok->delim_kind != SHCFRT_LBRACE &&                           \
           g_cur_tok->delim_kind != SHCFRT_RBRACE &&                           \
           g_cur_tok->stmt_kw == 0 && g_cur_tok->eof_flag != -1) {             \
        next_parser_tok();                                                     \
    }

// Skip tokens after a syntax error in a statement, up to the next token that
// can start a statement, '}' or the end of input, which stays current. ';'
// can start a statement, so the first test stops at it, and the arm that
// would step past a ';' and run on_semicolon never runs.
#define SHCFRT_SKIP_STMT(on_semicolon)                                         \
    while (g_cur_tok->delim_kind != SHCFRT_RBRACE) {                           \
        if ((g_cur_tok->expr_flags & SHCFRT_EXPR_START) != 0 ||                \
            (g_cur_tok->expr_flags & SHCFRT_EXPR_OTHER_STMT) != 0) {           \
            break;                                                             \
        }                                                                      \
        if (g_cur_tok->eof_flag == -1) {                                       \
            break;                                                             \
        }                                                                      \
        if (g_cur_tok->delim_kind == SHCFRT_SEMICOLON) {                       \
            next_parser_tok();                                                 \
            on_semicolon;                                                      \
        }                                                                      \
        next_parser_tok();                                                     \
    }

// Parse the translation unit and emit it between an AST_UNIT_BEGIN and an
// AST_UNIT_END node, with the .db1 file scope's records after each. The
// #pragma asm blocks queued at g_asmb_head go out after the external
// declarations as AST_ASM nodes, and each is freed. An input with no token
// goes out through emit_empty_tu where asm blocks are queued, and otherwise
// reports SHCFRT_MSG_EMPTY_TRANSLATION_UNIT.
void SHC_CDECL file_parse(void);

// Emit a translation unit without external declarations: AST_UNIT_BEGIN, an
// AST_ASM node for each queued #pragma asm block, then AST_UNIT_END, with
// the .db1 file scope's records after the two unit nodes. Each asm block is
// freed, and g_asmb_head is left null.
void SHC_CDECL emit_empty_tu(void);

// Return 1 if node, its subtree and the siblings after it can form an
// address constant, else 0. Under a '&', an operand's address is taken and
// its value isn't read. A symbol needs static storage, unless it is a
// function. Outside a '&', a symbol or a member access fails where its value
// would be read. A dereference must yield an array, a function, or a struct
// or union under a member access. A bit-field fails. A '&' or a dereference
// may change g_in_addr_of for its operand, and the change covers the
// siblings after the node too. So in "&x + y" y passes, and in "y + &x" it
// fails.
int SHC_CDECL check_const_addr_expr(shcfrt_expr *node);

// Parse one external declaration or function definition. Where the
// specifiers give no type, a declarator's type is int. A declaration with
// neither a type nor a storage class reports SHCFRT_MSG_NO_TYPE_OR_CLASS.
// auto and register report SHCFRT_MSG_BAD_STORAGE_CLASS and become extern. A
// declaration specifier after the first declarator begins old-style
// parameter declarations, and a '{' there begins a function body. A
// non-void function whose body has no return statement warns
// SHCFRT_MSG_NO_RETURN_VALUE. Specifiers without a declarator warn
// SHCFRT_MSG_EMPTY_DECLARATION unless they hold a typedef name, a tag or an
// enum's list.
void SHC_CDECL extdef(void);

// Parse declarations up to a token that is neither a storage class nor a
// type specifier, or up to a typedef name that a ':' follows, which is a
// label. kr_args is null for the declarations that start a block. Otherwise
// the declarations are an old-style definition's parameters, which kr_args
// lists. A parameter's storage class other than register reports
// SHCFRT_MSG_BAD_PARAM_STORAGE_CLASS and is dropped. Specifiers that give no
// type declare int, and report SHCFRT_MSG_NO_TYPE_OR_CLASS without a storage
// class. A missing ';' reports SHCFRT_MSG_ILLEGAL_TOKEN and skips past the
// next ';', or to a '{' or '}'.
void SHC_CDECL dnls(shcfrt_proto_arg *kr_args);

// Parse declaration specifiers in any order, and return their type, or null
// where no specifier gives a type. *scls_out gets the storage class's
// SHCFRT_CLASS_BIT_ bit, or 0. *flag_out is 0 unless a typedef name, a tag
// or an enum's list sets it to 1.
shcfrt_type *SHC_CDECL dnspecls(signed char *scls_out,
                                short *flag_out);

// Give *scls_out the SHCFRT_CLASS_BIT_ bit of the current storage class
// keyword, and step past it. Where *scls_out holds a class already, the
// keyword reports SHCFRT_MSG_MULTIPLE_STORAGE_CLASSES, and *scls_out keeps
// the first. Any other token reports SHCFRT_MSG_BAD_STORAGE_TOKEN and ends
// the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL sscspec(signed char *scls_out);

// Parse the type specifier at the current token, and return tp's type with
// the specifier added. *spec_bits_p holds the mk_btyp bits of the earlier
// specifiers, and gains this one's only where mk_btyp accepts it. A
// specifier that can't join the earlier ones reports
// SHCFRT_MSG_BAD_TYPE_COMBINATION, and tp is returned. A typedef name, a tag
// or an enum's list sets *flag_out to 1, and otherwise *flag_out is left as
// it was. A typedef name after a type specifier is the declarator's name:
// tyspec clears the token's type_spec, leaves it current and returns tp. Any
// other token reports SHCFRT_MSG_BAD_TYPE_TOKEN and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_type *SHC_CDECL tyspec(shcfrt_type *tp, short *spec_bits_p,
                              short *flag_out);

// Parse the const or volatile at the current token, and return cur_tp's type
// with the qualifier added. *spec_bits_p gains the qualifier's bit. A
// qualifier that the earlier specifiers refuse reports
// SHCFRT_MSG_BAD_TYPE_COMBINATION, and cur_tp is returned. Any other token
// reports SHCFRT_MSG_BAD_TYPE_TOKEN and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_type *SHC_CDECL parse_type_qualifier(shcfrt_type *cur_tp,
                                            short *spec_bits_p,
                                            short *flag_out);

// Parse declarators separated by ',', each derived from base_tp with the
// storage class *scls_p, and declare each with its initializer. Return at
// the first token after a declarator or initializer that isn't ',', or once
// an error stops the list. With kr_args, each declarator names an old-style
// parameter, which cat_sarg types: an array or a function there becomes a
// pointer, and an initializer reports SHCFRT_MSG_PARAM_INITIALIZER. *flag_p
// is dnspecls's flag. Where it is set, an array parameter's own array type
// stays allocated, since it may be a typedef's; otherwise it is freed.
void SHC_CDECL initdrls(shcfrt_type *base_tp, signed char *scls_p,
                        shcfrt_proto_arg *kr_args, short *flag_p);

// Parse a struct or union specifier from its keyword, and return its type,
// or null where none was found. A tag sets *out_has_tag to 1, and otherwise
// *out_has_tag is left as it was. A tag with no visible declaration declares
// a new type, and so does an outer block's tag before '{' or ';'. A tag of
// another kind declared in this block reports SHCFRT_MSG_TAG_KIND_MISMATCH,
// and its type is returned, with any member list skipped. The test is only
// against this block's tags, so "struct E" followed by neither '{' nor ';'
// reuses an outer scope's enum E without a report. A member list for a tag
// this block has defined reports SHCFRT_MSG_TAG_REDEFINED. A struct without
// members reports SHCFRT_MSG_NO_NAMED_MEMBER, and its size is 0. A token
// that can't follow the keyword or the tag reports SHCFRT_MSG_ILLEGAL_TOKEN
// and skips to the next ';'.
shcfrt_type *SHC_CDECL storunspec(short *out_has_tag);

// Parse one member declaration's declarators, each derived from mem_base,
// and add each named one, and each unnamed one of nonzero width, to st_tp
// through mk_member. In a struct, mk_member lays each out by the three
// counters and advances them, and an unnamed declarator of width 0 closes
// the open bit-field unit instead. *byte_off_p is the open unit's offset in
// bytes, or with none open the offset past the members so far. *unit_bits_p
// is the open unit's size in bits, or 0, and *bit_off_p counts its bits in
// use. In a union, each member is at offset 0 and the counters stay. A width
// that parses but isn't an integer constant, as 1.5, reports
// SHCFRT_MSG_BAD_BITFIELD_WIDTH and ends the list without a member. A ':'
// without an expression reports SHCFRT_MSG_ILLEGAL_TOKEN, sets
// g_decl_syntax_err and skips to the next ';' or '}'. The definition takes
// is_union as a short.
void SHC_CDECL stdrls(shcfrt_type *st_tp, shcfrt_type *mem_base, int *bit_off_p,
                      int *byte_off_p, int *unit_bits_p, short is_union);

// Parse an enum specifier from its keyword, and return its type. A list
// defines a new enum, or fills a memberless one this block's tag names. A
// list for an enum this block has filled reports SHCFRT_MSG_TAG_REDEFINED
// and is skipped. A tag of another kind declared in this block reports
// SHCFRT_MSG_TAG_KIND_MISMATCH and gives that kind's type, and a list after
// it is skipped. Any other tag without a list gives the type it names. An
// unknown tag without a list reports SHCFRT_MSG_UNDEFINED_TAG before a
// declarator or ';', and SHCFRT_MSG_ILLEGAL_TOKEN before anything else, and
// gives null. *out_declares is set to 1 for a tag or a list, and otherwise
// left as it was. Through R01, a trailing comma in "{ A, }" reports
// SHCFRT_MSG_ILLEGAL_TOKEN. From R03 on, it is accepted.
shcfrt_type *SHC_CDECL enumspec(short *out_declares);

// Parse an enumerator, add it to the enum tp, and leave its value in *val_p,
// which holds the value before it on entry, -1 for the first. An enumerator
// without '=', or whose value isn't an int constant, takes the next value. A
// value that parses but isn't an int constant reports
// SHCFRT_MSG_BAD_ENUM_VALUE and skips to the next ',' or '}'. A token that
// isn't a name reports SHCFRT_MSG_ILLEGAL_TOKEN, adds nothing and skips to
// the next ',' or '}'.
void SHC_CDECL enumtr(shcfrt_type *tp, int *val_p);

// Parse a declarator, saving its name in *nb, and return the type it
// derives from base_tp. The declarator is built on a null base, and mrg_ty
// puts base_tp there. A token that can't start one reports
// SHCFRT_MSG_ILLEGAL_TOKEN, skips to the next ';', ',' or '{' and sets
// g_decl_syntax_err, which marks the declaration wrong. Once that flag is
// set, dr and dr2 leave out the report and the skip.
shcfrt_type *SHC_CDECL dr(shcfrt_type *base_tp,
                          shcfrt_decl_name *nb);
// Parse a declarator's pointers and then its direct part, and return the
// type they derive from tp.
shcfrt_type *SHC_CDECL dr2(shcfrt_type *tp, shcfrt_decl_name *nb);
// Parse a direct declarator, a name saved in *nb or a parenthesized
// declarator, then its suffixes, and return the type it derives from tp.
// The next token must start a suffix, close a parenthesis or be able to
// follow a declarator. Any other reports SHCFRT_MSG_ILLEGAL_TOKEN and skips
// to the next ';', ',' or '{'.
shcfrt_type *SHC_CDECL dr3(shcfrt_type *tp, shcfrt_decl_name *nb);
// Parse a declarator's "[bound]" and "(parameters)" suffixes, and return the
// type they derive from tp. Parameters are a type list, an old-style
// identifier list, or none. A syntax error reports SHCFRT_MSG_ILLEGAL_TOKEN,
// ends the suffixes and skips to the next ';', ',' or '{'.
shcfrt_type *SHC_CDECL drp1(shcfrt_type *tp);

// Parse a run of '*', the current token first, each with its qualifiers,
// and return the pointer types they derive from tp. The end of input
// reports SHCFRT_MSG_ILLEGAL_TOKEN and returns the pointers so far.
shcfrt_type *SHC_CDECL point(shcfrt_type *tp);
// Parse a type name's specifiers and qualifiers, and return their type.
// *spec_bits gets their bits, as mk_btyp combines them.
shcfrt_type *SHC_CDECL tyspecls(short *spec_bits);
// Parse a type name, as a cast or sizeof spells one, and return its type.
// The caller owns one reference to it.
shcfrt_type *SHC_CDECL type_name(void);
// Parse an abstract declarator, if one follows, and return the type it
// derives from base_tp. The declarator is built on a null base, and mrg_ty
// puts base_tp there.
shcfrt_type *SHC_CDECL abstdr(shcfrt_type *base_tp);
// Parse an abstract declarator's pointers and then its direct part, and
// return the type they derive from tp.
shcfrt_type *SHC_CDECL abstd2(shcfrt_type *tp);
// Parse a direct abstract declarator and return the type it derives from
// tp, its "(parameters)" and "[bound]" suffixes deriving from tp in turn. A
// leading '(' opens a nested abstract declarator, not parameters, when '(',
// '[' or '*' follows it. A syntax error reports SHCFRT_MSG_ILLEGAL_TOKEN,
// ends the suffixes and skips to the next ';', ',' or '}'.
shcfrt_type *SHC_CDECL abstd3(shcfrt_type *tp);
// Parse a parameter type list up to its ')', and return an entry for each
// parameter, in order. Each comma adds 1 to *arg_cnt, and more than
// SHCFRT_MAX_FUNC_PARAMS - 1 report SHCFRT_MSG_MAX_FUNC_PARAMS and end the
// run with SHC_STAGE_STATUS_FATAL. A "..." after the last comma sets
// *varargs to 1. A syntax error reports SHCFRT_MSG_ILLEGAL_TOKEN and skips
// to the next ';', '{' or ')'.
shcfrt_proto_arg *SHC_CDECL prmtyls(short *arg_cnt,
                                    short *varargs);
// Parse an old-style function's identifier list up to its ')', and return
// an entry for each name, in order, with no type. Commas count and end the
// run as prmtyls's do. vararg_out is never written. A syntax error reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips to the next ';', '{' or ')'.
shcfrt_proto_arg *SHC_CDECL prmidls(short *cnt_out,
                                    short *vararg_out);
// Parse a parameter's declarator, if one follows, and return the type it
// derives from base_tp. A name it gives is saved in *nb.
shcfrt_type *SHC_CDECL ambgdr(shcfrt_type *base_tp,
                              shcfrt_decl_name *nb);
// Parse a parameter declarator's pointers and then its direct part, and
// return the type they derive from tp.
shcfrt_type *SHC_CDECL ambgd2(shcfrt_type *tp,
                              shcfrt_decl_name *nb);
// Parse a parameter's direct declarator and return the type it derives from
// ty. A name is saved in *nm, and drp1 parses the suffixes after it. Without
// a name, the suffixes parse as abstd3's do, though a nested declarator may
// still give the name. A syntax error reports SHCFRT_MSG_ILLEGAL_TOKEN and
// skips to the next ';', ',' or '{', and without a name to a ')' too.
shcfrt_type *SHC_CDECL ambgd3(shcfrt_type *ty,
                              shcfrt_decl_name *nm);

// What skp_tk returns, and what a declaration parser's err holds after an
// error: SHCFRT_ERR_SKIPPED once the skip has stopped at a token, and
// SHCFRT_ERR_FAILED at the end of input or after a report that ends the
// declarator.
#define SHCFRT_ERR_SKIPPED 2
#define SHCFRT_ERR_FAILED 4

// Skip tokens after a syntax error, and return SHCFRT_ERR_SKIPPED, or
// SHCFRT_ERR_FAILED at the end of input. Each mask holds mtch_tk's
// SHCFRT_DELIM_ bits. A token in stop_mask stops the skip and stays current.
// One in consume_mask is skipped and then stops it. A '{' is skipped through
// its matching '}'. The definition takes both masks as signed chars.
short SHC_CDECL skp_tk(signed char consume_mask, signed char stop_mask);

// The statement parsers. Each emits its nodes to .ila as it goes, and the
// loops emit their parts in the back end's order: AST_FOR's are the first
// clause, the body, the third clause and the condition, and AST_WHILE's and
// AST_DO's the body and the condition. An empty clause goes out as
// AST_EMPTY_EXPR. A statement in a block that a return, break or goto made
// unreachable warns SHCFRT_MSG_UNREACHABLE_CODE, until a label.

// Parse one statement as a child of parent. Queued #pragma asm blocks go out
// first, as calls. Where parent is a switch, an if or a loop, a new block
// holds them and the statement. Past SHCFRT_MAX_BLOCK_LEVEL, that block
// reports SHCFRT_MSG_SCOPE_DEPTH at the first queued block's position and
// isn't made. A token that starts no statement reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips to the next statement, '}' or the end
// of input.
void SHC_CDECL parse_stmt(shcfrt_expr *parent);
// Emit each queued #pragma asm block as a statement at the block's position,
// one that calls _builtin_asm with the block's file offset and size. Each
// entry is freed once its call is emitted, so the queue ends empty.
void SHC_CDECL flush_pending_inlasm_stmts(void);
// Parse a statement that a case, a default or a name's label begins, as a
// child of parent. In a block, the label makes the statements after it
// reachable again. Any other token reports SHCFRT_MSG_BAD_LABEL_STMT and
// ends the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_labeled_stmt(shcfrt_expr *parent);
// Define the label that the current name begins, then parse the statement
// after its ':' as the label's child. Each label takes the next label
// number, and one past SHCFRT_MAX_LABEL_ID reports SHCFRT_MSG_TOO_MANY_LABELS
// and ends the run with SHC_STAGE_STATUS_FATAL. A label defined twice
// reports SHCFRT_MSG_DUPLICATE_LABEL, leaves the statement after its ':' to
// the caller, and its position replaces the first's.
void SHC_CDECL parse_ident_label_stmt(shcfrt_expr *parent);
// Parse a case label and its statement as a child of parent. The case adds
// its value to the innermost switch's table under the next label number,
// which ends the run as parse_ident_label_stmt's does. A case outside a
// switch reports SHCFRT_MSG_CASE_OUTSIDE_SWITCH, one that isn't constant
// SHCFRT_MSG_CASE_NOT_CONSTANT, and a repeated value
// SHCFRT_MSG_DUPLICATE_CASE. These, and a value that fails to parse, leave
// the statement after the ':' to the caller. A missing ':' reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips as parse_stmt does.
void SHC_CDECL parse_case_label_stmt(shcfrt_expr *parent);
// Parse a default label and its statement as a child of parent. The label
// becomes the innermost switch's default under the next label number. A
// default outside a switch reports SHCFRT_MSG_DEFAULT_OUTSIDE_SWITCH, and a
// second one in a switch SHCFRT_MSG_DUPLICATE_DEFAULT. Either leaves the
// statement after the ':' to the caller. A missing ':' reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips as parse_stmt does.
void SHC_CDECL parse_default_label_stmt(shcfrt_expr *parent);
// Parse the block that the current '{' begins, with its declarations and
// statements, as a child of parent, and step past its '}'. A block past
// SHCFRT_MAX_BLOCK_LEVEL reports SHCFRT_MSG_SCOPE_DEPTH and ends the run with
// SHC_STAGE_STATUS_FATAL. The body of a function that #pragma inline_asm
// names is captured as assembly, and a call takes its place. Input that ends
// before the '}' reports SHCFRT_MSG_ILLEGAL_TOKEN, and the block's end
// doesn't go out. A function's body, under parent's AST_FUNCTION, adds
// g_leaf_func_flag and g_cur_func_flags to fn_type's tbfunflg. Any token
// other than '{' reports SHCFRT_MSG_BAD_COMPOUND_STMT and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_compound_stmt(shcfrt_expr *parent,
                                   shcfrt_type *fn_type);
// Parse an expression statement, or an empty one at ';', and emit it. An
// expression that fails to parse emits nothing. A missing ';' reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips to the next statement, '}' or the end
// of input. Any other token reports SHCFRT_MSG_BAD_EXPR_STMT and ends the
// run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_expr_stmt(shcfrt_expr *parent);
// Parse an if or a switch statement as a child of parent. At most
// SHCFRT_MAX_CTRL_NEST if, switch and loop statements may be open, and one
// more reports SHCFRT_MSG_STATEMENT_NEST and ends the run with
// SHC_STAGE_STATUS_FATAL. Any other keyword reports
// SHCFRT_MSG_BAD_SELECTION_STMT and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_select_stmt(shcfrt_expr *parent);
// Parse an if statement and its else as a child of parent. A missing '('
// reports SHCFRT_MSG_MISSING_LPAREN, and the condition is parsed as if it
// were there. A missing ')' reports SHCFRT_MSG_ILLEGAL_TOKEN and skips to
// the next statement, '}' or the end of input, and the if then has neither
// body nor condition. Otherwise a void, struct or union condition reports
// SHCFRT_MSG_IF_CONDITION_SCALAR, and a constant one warns
// SHCFRT_MSG_CONSTANT_CONDITION. Without an else, an empty statement goes
// out in its place.
void SHC_CDECL parse_if_stmt(shcfrt_expr *parent);
// Parse a switch statement and its body as a child of parent, then emit the
// switch's table. g_switch_count counts every switch of the unit and never
// falls, so past SHCFRT_MAX_SWITCHES in the unit a switch reports
// SHCFRT_MSG_TOO_MANY_SWITCHES and ends the run with SHC_STAGE_STATUS_FATAL.
// A missing '(' or ')' goes as in parse_if_stmt, and then the switch has no
// body. A constant condition warns SHCFRT_MSG_CONSTANT_CONDITION, and a
// non-integer one reports SHCFRT_MSG_SWITCH_NOT_INTEGER. Either way the
// condition is cast to int.
void SHC_CDECL parse_switch_stmt(shcfrt_expr *parent);
// Parse a for, while or do statement as a child of parent, with break and
// continue allowed in it. A loop inside SHCFRT_MAX_CTRL_NEST open if, switch
// and loop statements reports SHCFRT_MSG_STATEMENT_NEST and ends the run
// with SHC_STAGE_STATUS_FATAL. Any other keyword reports
// SHCFRT_MSG_BAD_ITERATION_STMT and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_iter_stmt(shcfrt_expr *parent);
// Parse a for statement and its body as a child of parent. A for inside
// SHCFRT_MAX_FOR_NEST for statements reports SHCFRT_MSG_FOR_NEST and ends the
// run with SHC_STAGE_STATUS_FATAL. A missing '(' reports
// SHCFRT_MSG_MISSING_LPAREN, and the clauses are parsed as if it were there.
// A void, struct or union condition reports
// SHCFRT_MSG_LOOP_CONDITION_SCALAR. A missing ';' or ')' reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips to the next statement, '}' or the end
// of input, and the for has no body.
void SHC_CDECL parse_for_stmt(shcfrt_expr *parent);
// Parse a while statement and its body as a child of parent. A missing '('
// or ')' goes as in parse_for_stmt, and after a missing ')' the while has
// neither body nor condition. Otherwise a void, struct or union condition
// reports SHCFRT_MSG_LOOP_CONDITION_SCALAR.
void SHC_CDECL parse_while_stmt(shcfrt_expr *parent);
// Parse a do statement as a child of parent. A missing while reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips as parse_for_stmt does. A missing '('
// goes as in parse_for_stmt, and a missing ')' skips, with no condition
// going out. Otherwise a void, struct or union condition reports
// SHCFRT_MSG_LOOP_CONDITION_SCALAR. A missing ';' after the ')' reports
// SHCFRT_MSG_MISSING_SEMICOLON, and the parse goes on as if it were there.
void SHC_CDECL parse_do_stmt(shcfrt_expr *parent);
// Parse a goto, break, continue or return statement, whose enclosing
// statement is parent. Any other keyword reports SHCFRT_MSG_BAD_JUMP_STMT and
// ends the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_jump_stmt(shcfrt_expr *parent);
// Parse a goto statement and emit it, marking its label used. A label not
// yet defined is entered for its definition to find. A goto without a name,
// or a missing ';', reports SHCFRT_MSG_ILLEGAL_TOKEN and skips to the next
// statement, '}' or the end of input.
void SHC_CDECL parse_goto_stmt(void);
// Parse a break or continue statement and emit it. A continue outside a loop
// reports SHCFRT_MSG_BAD_CONTINUE, and a break outside a loop or switch
// SHCFRT_MSG_BAD_BREAK, and neither then goes out. Where parent is a block, a
// break that goes out marks it unreachable, and a continue doesn't. A
// missing ';' reports SHCFRT_MSG_ILLEGAL_TOKEN and skips as parse_goto_stmt
// does.
void SHC_CDECL parse_break_cont_stmt(shcfrt_expr *parent);
// Parse a return statement as a child of parent and emit it, marking the
// function's node as having a return. In a block, the return marks parent
// unreachable. In a void function, a value reports
// SHCFRT_MSG_VOID_RETURNS_VALUE and is parsed and dropped. In any other, a
// return without a value warns SHCFRT_MSG_NO_RETURN_VALUE. An arithmetic
// return type takes an arithmetic value, which warns
// SHCFRT_MSG_RETURN_CONVERTED and is cast where the types differ. A pointer
// return type takes a pointer or a zero integer constant, and one whose
// pointee types_compatible_init refuses warns
// SHCFRT_MSG_RETURN_TYPE_MISMATCH, unless either points to void. A struct or
// union return type takes a value of that type. Any other value reports
// SHCFRT_MSG_BAD_RETURN_TYPE. A missing ';' reports SHCFRT_MSG_ILLEGAL_TOKEN
// and skips as parse_goto_stmt does. Without an AST_FUNCTION above parent,
// it reports SHCFRT_MSG_RETURN_OUTSIDE_FUNCTION and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL parse_return_stmt(shcfrt_expr *parent);
// Parse statements as children of parent up to a '}' or the end of input,
// which stays current.
void SHC_CDECL parse_stmt_list(shcfrt_expr *parent);

// The expression parsers. Each parse_ function returns its tree, or null
// once an operand fails to parse, freeing the tree built so far. Each
// build_ function returns its node over the operands it takes.

// Parse an expression, commas included, and return its tree. It frees the
// tree and returns null after an error of 2000 or more, which
// emit_diag_by_file_id records in g_expr_err_flags. A message the scanner
// reports itself leaves the tree. While SHCFRT_DBG_EXPR_TREE is set, it
// dumps the tree first.
shcfrt_expr *SHC_CDECL parse_expr(void);
// Parse an assignment expression, as an initializer holds one, and return
// its tree, or null where parse_expr does.
shcfrt_expr *SHC_CDECL parse_assign_expr_top(void);
// Parse a constant expression, a conditional one, and return its tree, or
// null where parse_expr does.
shcfrt_expr *SHC_CDECL parse_const_expr_top(void);
shcfrt_expr *SHC_CDECL parse_comma_expr(void);
// Return a comma node over lhs and rhs, typed as rhs.
shcfrt_expr *SHC_CDECL build_comma_expr(shcfrt_expr *lhs,
                                        shcfrt_expr *rhs);
// The assignment operators group to the right. "%=", the shifts and the
// bitwise ones share build_bit_shift_assign_expr.
shcfrt_expr *SHC_CDECL parse_assign_expr(void);
// Return an assignment node over lhs and rhs, typed as lhs. A left operand
// that isn't a modifiable lvalue reports SHCFRT_MSG_ASSIGN_LVALUE.
// Arithmetic types that differ cast rhs to lhs's, with
// SHCFRT_MSG_PRECISION_LOST where that can lose value. Pointers to
// incompatible types warn SHCFRT_MSG_INCOMPATIBLE_POINTER unless either
// points to void. A pointer given anything but a pointer or a 0 reports
// SHCFRT_MSG_ASSIGN_MISMATCH, and so does any other pair but two of one
// struct or union type, the node then being int.
shcfrt_expr *SHC_CDECL build_simple_assign_expr(shcfrt_expr *lhs,
                                                shcfrt_expr *rhs);
// Return a "+=" node for op_kind SHCFRT_ADD_ASSIGN, or a "-=" node
// otherwise, typed as lhs. A left operand that isn't a modifiable lvalue
// reports SHCFRT_MSG_ASSIGN_LVALUE. Arithmetic operands cast rhs to
// compound_assign_conv_type's code. An integer rhs to a pointer that
// is_indexable_expr accepts is multiplied by the pointee's size. Other
// operands report SHCFRT_MSG_BAD_ASSIGN_TYPE and make the node int.
shcfrt_expr *SHC_CDECL build_add_sub_assign_expr(int op_kind,
                                                 shcfrt_expr *lhs,
                                                 shcfrt_expr *rhs);
// Return a "*=" node for op_kind SHCFRT_MUL_ASSIGN, or a "/=" node
// otherwise, with lhs's type code. A left operand that isn't a modifiable
// lvalue reports SHCFRT_MSG_ASSIGN_LVALUE. Arithmetic operands cast rhs to
// compound_assign_conv_type's code. Other operands report
// SHCFRT_MSG_BINARY_ARITHMETIC and make the node int.
shcfrt_expr *SHC_CDECL build_mul_div_assign_expr(int op_kind,
                                                 shcfrt_expr *lhs,
                                                 shcfrt_expr *rhs);
// Return the node of a "%=", shift or bitwise assignment, as op_kind's
// assign_op code names it, typed as lhs. A left operand that isn't a
// modifiable lvalue reports SHCFRT_MSG_ASSIGN_LVALUE. Operands that aren't
// both integers report SHCFRT_MSG_BINARY_INTEGER. Another op_kind reports
// SHCFRT_MSG_BAD_ASSIGN_OP, and another conversion
// SHCFRT_MSG_BAD_COMPOUND_ASSIGN_OP, either ending the run with
// SHC_STAGE_STATUS_INTERNAL. The definition takes op_kind as a signed
// char.
shcfrt_expr *SHC_CDECL build_bit_shift_assign_expr(signed char op_kind,
                                                   shcfrt_expr *lhs,
                                                   shcfrt_expr *rhs);
// Return the type code a compound assignment casts its right operand to: the
// greater of the two unqualified codes, and at least int. Return
// SHCFRT_NO_CONVERSION when the right operand has that code already.
unsigned char SHC_CDECL compound_assign_conv_type(int lhs_tbtype,
                                                  int rhs_tbtype);
// A missing ':' reports SHCFRT_MSG_ILLEGAL_TOKEN and skips through
// SHCFRT_SKIP_EXPR.
shcfrt_expr *SHC_CDECL parse_cond_expr(void);
// Return a conditional node over cond, then_expr and else_expr. A void,
// struct or union condition reports SHCFRT_MSG_CONDITION_SCALAR. Arithmetic
// branches take their usual conversions. Two void branches give void, and
// two of one struct or union type give that type. Two compatible pointers
// take then_expr's type, even "(T *)p : (void *)q", where C89 gives void *.
// Opposite a null pointer constant, a pointer keeps its own type, and so
// does a pointer to an object opposite a void pointer. Other branches
// report SHCFRT_MSG_CONDITIONAL_MISMATCH and make the node int.
shcfrt_expr *SHC_CDECL build_cond_expr(shcfrt_expr *cond,
                                       shcfrt_expr *then_expr,
                                       shcfrt_expr *else_expr);

shcfrt_expr *SHC_CDECL parse_logical_or_expr(void);
// Return an int AST_LOGICAL_OR node over lhs and rhs. A void or record
// operand reports SHCFRT_MSG_LOGICAL_SCALAR with "||".
shcfrt_expr *SHC_CDECL build_logical_or_expr(shcfrt_expr *lhs,
                                             shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_logical_and_expr(void);
// As build_logical_or_expr, for "&&".
shcfrt_expr *SHC_CDECL build_logical_and_expr(shcfrt_expr *lhs,
                                              shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_bit_or_expr(void);
// Return an AST_BIT_OR node over lhs and rhs, after their usual conversions.
// Operands that aren't both integers report SHCFRT_MSG_BINARY_INTEGER with
// '|' and give int.
shcfrt_expr *SHC_CDECL build_bit_or_expr(shcfrt_expr *lhs,
                                         shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_bit_xor_expr(void);
// As build_bit_or_expr, for '^'.
shcfrt_expr *SHC_CDECL build_bit_xor_expr(shcfrt_expr *lhs,
                                          shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_bit_and_expr(void);
// As build_bit_or_expr, for '&'.
shcfrt_expr *SHC_CDECL build_bit_and_expr(shcfrt_expr *lhs,
                                          shcfrt_expr *rhs);

// Print the tree under node to stdout, starting at depth 1.
void SHC_CDECL dump_expr_tree(shcfrt_expr *node);
// Print node in hex, then its children, then its later siblings, each after
// a line with its depth and its place among its siblings, both from 1.
// g_expr_dump_sibling has SHCFRT_EXPR_DUMP_DEPTHS entries, which nothing
// checks, so a tree deeper than 10 overruns it.
void SHC_CDECL dump_expr_tree_rec(shcfrt_expr *node);
shcfrt_expr *SHC_CDECL parse_equality_expr(void);
// Return an int AST_EQ node over lhs and rhs for op_kind SHCFRT_EQ, or an
// AST_NE node otherwise. Arithmetic operands take their usual conversions.
// Mismatched pointers warn SHCFRT_MSG_ILLEGAL_POINTER, and a pointer against
// an integer other than a constant 0 warns SHCFRT_MSG_ILLEGAL_COMPARISON.
// Other mismatched operands report SHCFRT_MSG_BAD_EQUALITY_TYPE.
shcfrt_expr *SHC_CDECL build_equality_expr(int op_kind,
                                           shcfrt_expr *lhs,
                                           shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_relational_expr(void);
// Return the int relational node that op_kind, SHCFRT_LT to SHCFRT_GE,
// names. Arithmetic operands take their usual conversions. Pointers to
// incompatible types warn SHCFRT_MSG_ILLEGAL_POINTER, and other mismatched
// operands report SHCFRT_MSG_BAD_COMPARISON_TYPE. Another op_kind reports
// SHCFRT_MSG_BAD_RELATIONAL_OP and ends the run with
// SHC_STAGE_STATUS_INTERNAL. The definition takes op_kind as a signed
// char.
shcfrt_expr *SHC_CDECL build_relational_expr(signed char op_kind,
                                             shcfrt_expr *lhs,
                                             shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_shift_expr(void);
// Return an AST_SHL node over lhs and rhs for op_kind SHCFRT_SHL, or an
// AST_SHR node otherwise. A left operand narrower than int is cast to int,
// and so is a right operand of any type but int. The node takes the left
// operand's type. Operands that aren't both integers report
// SHCFRT_MSG_BINARY_INTEGER and give int.
shcfrt_expr *SHC_CDECL build_shift_expr(int op_kind,
                                        shcfrt_expr *lhs,
                                        shcfrt_expr *rhs);

// Parse a pointer's qualifiers, the current token first, and leave their
// bits in *qual_out.
void SHC_CDECL parse_type_qual_list(short *qual_out);
shcfrt_expr *SHC_CDECL parse_additive_expr(void);
// Return an AST_ADD node over lhs and rhs. Arithmetic operands take their
// usual conversions. An integer added to a pointer or array that
// is_indexable_expr accepts is first multiplied by the pointee's size, and
// the sum takes that pointer's or array's type. Other operands report
// SHCFRT_MSG_BAD_ADD_TYPE and give int.
shcfrt_expr *SHC_CDECL build_add_expr(shcfrt_expr *lhs,
                                      shcfrt_expr *rhs);
// Return an AST_SUB node over lhs and rhs. Arithmetic operands, and a pointer
// or array less an integer, go as in build_add_expr. Two operands that
// is_indexable_expr accepts give an AST_DIV of their int difference by the
// pointee's size. Incompatible pointer types warn SHCFRT_MSG_ILLEGAL_POINTER.
// Other operands report SHCFRT_MSG_BAD_SUB_TYPE and give int.
shcfrt_expr *SHC_CDECL build_sub_expr(shcfrt_expr *lhs,
                                      shcfrt_expr *rhs);
shcfrt_expr *SHC_CDECL parse_mult_expr(void);
// Return an AST_MUL node over lhs and rhs for op_kind SHCFRT_MUL, or an
// AST_DIV node otherwise. Arithmetic operands take their usual conversions.
// Other operands report SHCFRT_MSG_BINARY_ARITHMETIC and give int.
shcfrt_expr *SHC_CDECL build_mul_div_expr(int op_kind,
                                          shcfrt_expr *lhs,
                                          shcfrt_expr *rhs);
// Return an AST_MOD node over lhs and rhs, after their usual conversions.
// Operands that aren't integers report SHCFRT_MSG_BINARY_INTEGER and give
// int.
shcfrt_expr *SHC_CDECL build_mod_expr(shcfrt_expr *lhs,
                                      shcfrt_expr *rhs);
// Return a node from the AST pool at the current token's position, its
// fields clear.
shcfrt_expr *SHC_CDECL alloc_expr_node(void);
void SHC_CDECL link_ast_children(int count, shcfrt_expr *parent,
                                 shcfrt_expr *c1, shcfrt_expr *c2,
                                 shcfrt_expr *c3);
void SHC_CDECL free_expr_tree(int children_only,
                              shcfrt_expr *node);
// attach_ast_child's modes: make child parent's first child, or its last.
#define SHCFRT_ATTACH_FIRST 1
#define SHCFRT_ATTACH_LAST 2
// Attach child to parent as mode says. Any other mode reports
// SHCFRT_MSG_BAD_ATTACH_MODE and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL attach_ast_child(int mode, shcfrt_expr *parent,
                                shcfrt_expr *child);
// Return an AST_CAST node to the type code target_tbtype over child, at
// child's source position. The node's typep stays null.
shcfrt_expr *SHC_CDECL insert_cast_expr(int target_tbtype,
                                        shcfrt_expr *child);
// Return an AST_CAST node to tp over child, at child's source position. From
// R31 on, the node takes its code from effective_type, which follows an
// indirect struct or union to its definition.
shcfrt_expr *SHC_CDECL insert_type_cast_expr(shcfrt_type *tp,
                                             shcfrt_expr *child);
// Replace each cast at the top of node's tree with its operand, and return
// the first node that isn't a cast. A cast whose flags_01 has no bit in
// allowed_mask reports SHCFRT_MSG_BAD_CAST_STRIP, and a failed splice
// SHCFRT_MSG_SPLICE_FAILED, either ending the run with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_expr *SHC_CDECL strip_cast_nodes(shcfrt_expr *node,
                                        int allowed_mask);

// A '(' that no type name follows begins a unary expression. A type name
// without its ')' reports SHCFRT_MSG_ILLEGAL_TOKEN and skips through
// SHCFRT_SKIP_EXPR.
shcfrt_expr *SHC_CDECL parse_cast_expr(void);
// Return an AST_DEREF node over expr, a pointer or an array, typed as what
// expr points to or holds. An array's element keeps the array's qualifiers.
// The node is an lvalue, modifiable unless its type is const or an array. A
// struct or union without members reports SHCFRT_MSG_INCOMPLETE_TAG_USE and
// makes the node int. A pointer to a function makes the node a function
// designator instead. A function operand is itself the result, marked as a
// function designator. A void pointer or an operand of any other type
// reports SHCFRT_MSG_DEREF_POINTER and is itself the result.
shcfrt_expr *SHC_CDECL build_deref_expr(shcfrt_expr *expr);
// A token that starts no unary operator begins a postfix expression. "sizeof
// (" and a type name sizes the type. A type name without its ')' goes as in
// parse_cast_expr. An operator token without a case reports
// SHCFRT_MSG_BAD_UNARY_OP and ends the run with SHC_STAGE_STATUS_INTERNAL.
shcfrt_expr *SHC_CDECL parse_unary_expr(void);
// Return expr cast to dst_tp. A scalar type takes a scalar, function or
// array operand, but a floating type still refuses a pointer, function or
// array with SHCFRT_MSG_BAD_FLOAT_CAST and returns expr uncast. void takes
// any operand. Any other cast reports SHCFRT_MSG_BAD_CAST and casts expr to
// int instead. A cast of an lvalue from pointer to pointer stays an lvalue.
// Any other stays one only at expr's size, between integers, floating types,
// or an integer and a pointer. The cast is then modifiable where expr is
// and dst_tp isn't const.
shcfrt_expr *SHC_CDECL build_cast_expr(shcfrt_type *dst_tp,
                                       shcfrt_expr *expr);
// Return a prefix "++" node over expr for op_kind SHCFRT_PUNCT_INC, or a
// prefix "--" node otherwise. An arithmetic operand, or one that
// is_indexable_expr accepts, gives the node its type. An operand that isn't
// a modifiable lvalue reports SHCFRT_MSG_INC_DEC_LVALUE. Otherwise a
// pointer's node holds its step, the pointee's size. Any other operand
// reports SHCFRT_MSG_BAD_PREFIX_OPERAND and makes the node int.
shcfrt_expr *SHC_CDECL build_inc_dec_expr(int op_kind,
                                          shcfrt_expr *expr);
// Return an int AST_LOGICAL_NOT node over expr. A void, struct or union
// operand reports SHCFRT_MSG_LNOT_SCALAR with "!".
shcfrt_expr *SHC_CDECL build_lnot_expr(shcfrt_expr *expr);
// Return an AST_BIT_NOT node over expr, with the promoted operand's type
// code, an integer narrower than int being cast to int first. A non-integer
// operand reports SHCFRT_MSG_BNOT_INTEGER with "~" and makes the node int.
shcfrt_expr *SHC_CDECL build_bnot_expr(shcfrt_expr *expr);
// Return a unary "+" node over expr for op_kind SHCFRT_PUNCT_PLUS, or a unary
// "-" node otherwise, with the promoted operand's type code. An operand that
// isn't arithmetic reports SHCFRT_MSG_UNARY_ARITHMETIC and makes the node
// int.
shcfrt_expr *SHC_CDECL build_unary_plus_minus_expr(int op_kind,
                                                   shcfrt_expr *expr);
// Return an AST_ADDRESS node over expr, typed as a pointer to expr's type. An
// operand that is neither an lvalue nor a function designator reports
// SHCFRT_MSG_ADDRESS_LVALUE and is itself the result. A function designator
// loses its mark and is itself the result. Beneath any casts that kept the
// operand an lvalue, a bit-field reports SHCFRT_MSG_BITFIELD_ADDRESS and a
// register variable SHCFRT_MSG_REGISTER_ADDRESS. Any other variable is
// marked as having its address taken. A #pragma global_register variable
// also reports SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE and loses its register.
// Before R31, a string literal's node holds its text where the symbol would
// be, and the marks go to bytes 14 and 15 of that text.
shcfrt_expr *SHC_CDECL build_addr_expr(shcfrt_expr *expr);
// Return an unsigned long constant that holds the size of expr's type, and
// free expr. A pointer, and a parameter declared as a function, give 4. An
// array operand other than a variable, a dereference or a member has
// decayed, and gives 4 too. An array of unknown bound that is an extern
// variable or a dereference reports SHCFRT_MSG_BAD_SIZEOF, and so do any
// other function, void and a bit-field, each giving SHCFRT_INVALID_SIZE.
shcfrt_expr *SHC_CDECL build_sizeof_expr(shcfrt_expr *expr);
// Return an unsigned long constant that holds the size of tp, and release
// the caller's reference to tp. A function, void or an array of unknown
// bound reports SHCFRT_MSG_BAD_SIZEOF, and a record without members
// SHCFRT_MSG_INCOMPLETE_TAG_USE, the constant then holding 4.
shcfrt_expr *SHC_CDECL build_sizeof_type(shcfrt_type *tp);

// An argument that fails to parse leaves the call's AST_ARGUMENTS node and
// the arguments before it allocated. A syntax error reports
// SHCFRT_MSG_ILLEGAL_TOKEN and skips through SHCFRT_SKIP_EXPR.
shcfrt_expr *SHC_CDECL parse_postfix_expr(void);
// Return the function expr calls: expr itself for a function, or its
// dereference for a pointer to one. Return null for anything else.
shcfrt_expr *SHC_CDECL check_callee_expr(shcfrt_expr *expr);
// Return an AST_CALL node over callee, a function as check_callee_expr
// returns it, and args, parse_arg_list's list or null for "()". The node is
// typed as callee's result. The list gains AST_END_ARGUMENTS and the order
// reorder_call_args gives it. "()" reports SHCFRT_MSG_ARGUMENT_COUNT for a
// function with parameters, the count coming from the prototype. A named
// function without a prototype warns SHCFRT_MSG_NO_PROTOTYPE, unless it is
// _builtin_trapa_svc. A struct result without members reports
// SHCFRT_MSG_INCOMPLETE_TAG_USE and gives int.
shcfrt_expr *SHC_CDECL build_call_expr(shcfrt_expr *callee,
                                       shcfrt_expr *args);
// Order args, a call's argument list, for the registers SuperH passes
// arguments in, and return 0. The arguments that get a register move behind
// the rest, ahead of AST_END_ARGUMENTS, and both parts stay in reverse source
// order. From the first argument on, each takes the registers its kind
// gets, four general ones and g_cmn_info->extra_reg floating ones, while
// they last. From R26 on, a double or long double takes two floating ones,
// except on an SH3E and, from R31 on, an SH2E, where it takes none. Through
// an ellipsis, the last named argument
// and those after it take none. A list of fewer than two arguments stays as
// it is.
int SHC_CDECL reorder_call_args(shcfrt_expr *args);
// Return *(base + idx) for an array base, or a pointer to anything but void
// or a function. An index that isn't an integer reports
// SHCFRT_MSG_INDEX_NOT_INTEGER, and its type code becomes int's. Another
// base reports SHCFRT_MSG_BAD_SUBSCRIPT and is returned alone, with idx left
// unfreed. So "1[a]" reports both.
shcfrt_expr *SHC_CDECL build_subscript_expr(shcfrt_expr *base,
                                            shcfrt_expr *idx);
// Return the member of base, a struct or union, that the current token names.
// The member is an lvalue where base is one, and base may be a call's
// result. A missing member reports SHCFRT_MSG_UNDEFINED_MEMBER, and any
// other base SHCFRT_MSG_BAD_DOT_MEMBER, base then being returned.
shcfrt_expr *SHC_CDECL build_dot_member_expr(shcfrt_expr *base);
// Return the member of *base that the current token names, as
// build_dot_member_expr does, and always an lvalue. A base that isn't a
// pointer or array reports SHCFRT_MSG_BAD_ARROW_MEMBER and is returned.
// Dereferenced, one that isn't a struct or union also reports
// SHCFRT_MSG_BAD_ARROW_MEMBER, and a missing member
// SHCFRT_MSG_UNDEFINED_MEMBER, either returning the dereference.
shcfrt_expr *SHC_CDECL build_arrow_member_expr(shcfrt_expr *base);
// Return an AST_POST_INC node over operand for op_code SHCFRT_PUNCT_INC, or
// an AST_POST_DEC node otherwise, typed as operand. A pointer's node holds
// its step, the pointee's size. An operand neither arithmetic nor accepted
// by is_indexable_expr reports SHCFRT_MSG_BAD_POSTFIX_OPERAND and gives int.
// One that isn't modifiable reports SHCFRT_MSG_INC_DEC_LVALUE.
shcfrt_expr *SHC_CDECL build_postinc_expr(int op_code,
                                          shcfrt_expr *operand);
// Check arg against the parameter at arg_root's prototype cursor, advance
// the cursor, and attach arg as arg_root's first child, so that the
// arguments collect in reverse order. idx counts the arguments before arg,
// and messages number arg from 1. An arithmetic argument to an arithmetic
// parameter of another type is cast to it, warning
// SHCFRT_MSG_ARGUMENT_CONVERTED. With no parameter left under an ellipsis,
// or with no prototype, arg takes the default promotions. Return arg_root,
// or null where no parameter is left and no ellipsis allows more, which
// reports SHCFRT_MSG_ARGUMENT_COUNT, skips through SHCFRT_SKIP_EXPR and frees
// arg. arg_root stays the caller's to free. The definition takes idx as a
// signed char.
shcfrt_expr *SHC_CDECL check_and_attach_arg(shcfrt_expr *arg_root,
                                            shcfrt_expr *arg, signed char idx);
// Parse a name, a constant, a string literal or a parenthesized expression.
// A syntax error reports SHCFRT_MSG_ILLEGAL_TOKEN and skips through
// SHCFRT_SKIP_EXPR. Before R13, a name that only parentheses enclose, as in
// "if ((f))", isn't refused as an uncalled implicit function, and f stays an
// extern int function.
shcfrt_expr *SHC_CDECL parse_primary_expr(void);
// Return an AST_SYMBOL node for the string literal at the current token,
// typed as an array of char, const unless strings_in_data is 1. Under
// SHCFRT_EXPR_INITIALIZER, the node holds the literal's bytes and length,
// and elsewhere it names the literal's pooled symbol, whose first use writes
// its number and bytes to the initializer stream. Where the encodings
// differ, the literal is converted between Shift JIS and EUC. One longer
// than 512 bytes once converted, or from R31 on 32767, reports
// SHCFRT_MSG_STRING_LITERAL_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_FATAL.
shcfrt_expr *SHC_CDECL build_string_lit_expr(void);
// Return a node for the name at the current token, and step past it. An
// object or function gives an AST_SYMBOL node, and an enumerator an int
// constant. An undeclared name followed by '(' becomes an implicit extern
// int function, and one not followed by '(' reports
// SHCFRT_MSG_UNDECLARED_NAME and becomes an int object. Naming _builtin_asm
// reports SHCFRT_MSG_SYSTEM_IDENT_REDEFINED. Another kind of name reports
// SHCFRT_MSG_TYPEDEF_IN_EXPR, skips through SHCFRT_SKIP_EXPR and returns
// null.
shcfrt_expr *SHC_CDECL build_ident_expr(void);
// Return an AST_CONSTANT node for the constant at the current token, typed
// as the token is. A type code neither integer nor floating reports
// SHCFRT_MSG_BAD_FLOAT_CONSTANT and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
shcfrt_expr *SHC_CDECL build_const_lit_expr(void);
// Parse a call's arguments into arg_root, its AST_ARGUMENTS node, and stop
// at the token after the last. Return arg_root, or null once an argument
// fails: one check_and_attach_arg rejects frees arg_root, and one that fails
// to parse leaves it allocated. More than SHCFRT_MAX_FUNC_PARAMS arguments
// report SHCFRT_MSG_MAX_FUNC_PARAMS and end the run with
// SHC_STAGE_STATUS_FATAL. Too few for a prototype report
// SHCFRT_MSG_ARGUMENT_COUNT.
shcfrt_expr *SHC_CDECL parse_arg_list(shcfrt_expr *arg_root);
// Return n in decimal in g_arg_idx_buf, which the next call overwrites. An n
// under 1 reports SHCFRT_MSG_BAD_ARG_INDEX and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
char *SHC_CDECL format_arg_index(int n);
// Classify the EUC-JP character at s: 1 for ASCII, 2 for a half-width
// katakana, 3 for a two-byte JIS X 0208 character, 4 for one led by SS3, and
// 0 for an invalid one.
int SHC_CDECL classify_euc_char(unsigned char *s);
// Convert len bytes of EUC-JP at src to Shift JIS at dst, and return the
// bytes written. A character led by SS3, which Shift JIS lacks, or an
// invalid one becomes a space, and warns SHCFRT_MSG_INVALID_MULTIBYTE at
// file_no and line_no with its bytes in hex.
int SHC_CDECL convert_euc_to_sjis(unsigned char *dst,
                                  unsigned char *src, int len,
                                  int file_no, int line_no);
// Classify the Shift JIS character at s: 1 for ASCII, 2 for a half-width
// katakana, 3 for a two-byte character, and 0 for an invalid one.
int SHC_CDECL classify_sjis_char(unsigned char *s);

#endif // SHCFRT_PARSER_H
