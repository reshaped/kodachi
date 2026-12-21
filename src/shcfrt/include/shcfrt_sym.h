// Unified symbol hash table, lexical scope frames, C symbol and type
// descriptors, and built-in symbol import tables. Field names on shcfrt_sym,
// shcfrt_enum_sym, shcfrt_label_sym, shcfrt_type, shcfrt_member,
// shcfrt_proto_arg, and shcfrt_enum_member match the labels printed by
// sym_dump.c under SHCFRT_DBG_DECLS.
#ifndef SHCFRT_SYM_H
#define SHCFRT_SYM_H

#include "shcfrt_types.h"

// Hash table dimensions, macro name limit, and symbol/scope capacity caps.
#define SHCFRT_SYM_BUCKETS 1024
#define SHCFRT_SCOPE_POOL_SIZE 32
#define SHCFRT_SCOPE_HEAD_SLOTS 36
#define SHCFRT_BLOCK_CHILD_SLOTS 2048
#define SHCFRT_MAX_BLOCK_LEVEL 32
#define SHCFRT_SYM_NUMBER_LIMIT 0x8000
#define SHCFRT_MAX_LABEL_ID 0x7fff
#define SHCFRT_MAX_FUNC_LABELS 511
#define SHCFRT_MAX_FUNC_PARAMS 63
#define SHCFRT_MAX_ARRAY_DIMS 6
#define SHCFRT_MACRO_NAME_LIMIT 250
// The largest object, in bytes: a larger array or struct reports
// SHCFRT_MSG_ARRAY_SIZE_OVERFLOW.
#define SHCFRT_MAX_OBJECT_SIZE 0x7fffffff
#define SHCFRT_MACRO_PARAM_LIMIT 63

// Binding kind codes in the chain order maintained by insert_sym.
// SHCFRT_BIND_BLOCK numbers lexical blocks for .db1 debug output without
// occupying a hash chain.
#define SHCFRT_BIND_LOCAL 3
#define SHCFRT_BIND_GLOBAL 4
#define SHCFRT_BIND_LABEL 5
#define SHCFRT_BIND_BLOCK 6

// Macro subkinds in shcfrt_macro.subkind. A newly inserted binding starts at
// SHCFRT_MACRO_UNDEFINED until #define finishes scanning its replacement.
#define SHCFRT_MACRO_UNDEFINED 0
#define SHCFRT_MACRO_EMPTY 1
#define SHCFRT_MACRO_OBJECT 2
#define SHCFRT_MACRO_FUNCTION 3
#define SHCFRT_MACRO_PREDEFINED 4

// Name classes in shcfrt_sym.vtnamec and shcfrt_enum_sym.emnamec. Class 1 is
// an object, and a function once it is defined: cat_func and rst_fnct give a
// definition class 1. Class 2 is a function that is declared and not yet
// defined. Both number their symbols up from 1. A tag, an enumerator and a
// typedef take their numbers down from g_neg_sym_id.
#define SHCFRT_NAME_OBJECT 1
#define SHCFRT_NAME_UNDEFINED_FUNCTION 2
#define SHCFRT_NAME_TAG 3
#define SHCFRT_NAME_ENUMERATOR 4
#define SHCFRT_NAME_TYPEDEF 5

// Namespace lookup mask bits passed to lookup_sym. Tags occupy their own
// namespace regardless of lexical block level.
#define SHCFRT_FIND_MACRO 0x01
#define SHCFRT_FIND_KEYWORD 0x02
#define SHCFRT_FIND_LOCAL 0x04
#define SHCFRT_FIND_GLOBAL 0x08
#define SHCFRT_FIND_TAG 0x10
#define SHCFRT_FIND_LABEL 0x20

// The kinds of tag that cat_tag records in a tag symbol's vrintrno, and that
// sr_tag stores at *kind_out.
#define SHCFRT_TAG_STRUCT 0
#define SHCFRT_TAG_UNION 1
#define SHCFRT_TAG_ENUM 2

// Storage modes in shcfrt_sym.vrmode (copied into AST leaf variable_mode).
#define VRMODE_GLOBAL 1
#define VRMODE_EXTERN 2
#define VRMODE_FILE_STATIC 3
#define VRMODE_BLOCK_STATIC 4
#define VRMODE_AUTO 5
#define VRMODE_REGISTER 6
#define VRMODE_PARAM 7
#define VRMODE_REG_PARAM 8

// Flags in shcfrt_sym.vrflag. VR_FUNCTION marks a function's declaration,
// and nothing reads it. VR_UNNAMED marks a tag that cat_tag gave a dummy
// name. VR_INIT_COPY marks the dummy that holds the initializer of an
// automatic struct or array that isn't const. The .sym record writes the
// dummy's type const.
#define VR_ADDRESS_TAKEN 0x01
#define VR_INITIALIZED 0x02
#define VR_FUNCTION 0x04
#define VR_UNNAMED 0x08
#define VR_DEFINING 0x10
#define VR_INIT_COPY 0x20

// Visibility and placement flags in shcfrt_sym.vrflag2. VR2_NO_RECORD keeps a
// binding out of the .sym records that pop_scope and emit_pending_global_syms
// write. VR2_HIDDEN marks a global that only blocks have declared. #pragma
// gbr_base, gbr_base1, abs16, global_register and aligndata8 set the rest.
// The symbol writer reads them only for a symbol of SHCFRT_NAME_OBJECT.
// VR2_GBR_BASE and VR2_GBR_BASE1 set .sym's attribute byte and section
// number. VR2_ABS16 and VR2_ALIGN8 set bits of the attribute byte. In R10,
// VR2_ALIGN8 also adds 1 to the section number. VR2_GLOBAL_REG puts the
// symbol's global_register code in the register byte.
#define VR2_NO_RECORD 0x01
#define VR2_HIDDEN 0x02
#define VR2_GBR_BASE 0x04
#define VR2_GBR_BASE1 0x08
#define VR2_ABS16 0x10
#define VR2_GLOBAL_REG 0x20
#define VR2_ALIGN8 0x40

// Flags in shcfrt_sym.vrflag3. From R31 on, VR3_USED marks a variable that an
// expression names, or a block's dummy static from cat_dsym. While
// message_all is set, the .sym writer reports SHCFRT_MSG_UNUSED_VARIABLE for
// a block's object without it. From R01 on, VR3_ALIGN32 records #pragma
// aligndata32, which the .sym record's extra attribute byte carries.
#define VR3_USED 0x01
#define VR3_ALIGN32 0x04

// Bit 0 of shcfrt_sym.vtdoutf. insert_sym sets it on each new local and
// global, and cat_dsym and impSYM clear it on a dummy and a built-in function.
// Nothing else reads it.
#define VT_OUTPUT 0x01

// Type descriptor flag bits in shcfrt_type.tbflag. From R31 on, TF_INDIRECT
// marks an indirect tag reference, SHCFRT_EXPLICIT_SIGNED distinguishes
// explicit signed integers for .dwi and bit-fields, and bits 0x20/0x40 record
// const/volatile qualifiers applied at a typedef use site.
#define TF_DERIVED 0x01
#define TF_INDIRECT 0x02
#define TF_ENUM 0x04
#define TF_STRUCT 0x08
#define TF_UNION 0x0c
#define TF_KIND 0x0c
#define SHCFRT_EXPLICIT_SIGNED 0x10
#define TF_TYPEDEF_CONST 0x20
#define TF_TYPEDEF_VOLATILE 0x40

// Type encoding in shcfrt_type.tbtype and shcfrt_expr.tbtype. Bits 0 and 1
// hold const and volatile qualifiers; bit 2 marks unsigned integer types;
// bits 3 through 7 identify the base type (and record/array alignment).
#define TB_CONST 0x01
#define TB_VOLATILE 0x02
#define TB_UNSIGNED 0x04
#define TB_QUAL_MASK 0x03
// The bits of a type code past its qualifiers.
#define TB_UNQUALIFIED 0xfc
// An integer type's rank: TB_CHAR, TB_SHORT, TB_INT or TB_LONG.
#define TB_RANK(t) ((t) & 0x18)
#define TB_BASE(t) ((t) & 0xf8)
#define TB_CODE_SHIFT 3
#define TB_CODE_MASK 0x1f
#define TB_IS_INTEGER(t) (((t) & 0xe0) == 0)
#define TB_IS_FLOATING(t) (((t) & 0xe0) == 0x20)
#define TB_IS_ARITHMETIC(t) (((t) & 0xe0) <= 0x20)
#define TB_IS_RECORD(t) (((t) & 0xe0) == 0x60)
#define TB_IS_ARRAY(t) (((t) & 0xe0) == 0x80)

#define TB_CHAR 0x00
#define TB_UCHAR 0x04
#define TB_SHORT 0x08
#define TB_USHORT 0x0c
#define TB_INT 0x10
#define TB_ENUM 0x10
#define TB_UINT 0x14
#define TB_LONG 0x18
#define TB_ULONG 0x1c
#define TB_FLOAT 0x28
#define TB_DOUBLE 0x30
#define TB_LDOUBLE 0x38
#define TB_POINTER 0x40
#define TB_FUNCTION 0x48
#define TB_VOID 0x50
#define TB_RECORD_ALIGN1 0x60
#define TB_RECORD_ALIGN2 0x68
#define TB_RECORD_ALIGN4 0x70
#define TB_ARRAY_ALIGN1 0x80
#define TB_ARRAY_ALIGN2 0x88
#define TB_ARRAY_ALIGN4 0x90

// A record's or an array's alignment, in the bits of its code above
// TB_UNSIGNED. Neither bit is 1-byte alignment.
#define TB_ALIGN2 0x08
#define TB_ALIGN4 0x10

// Nonzero when tp is an indirect record or enum: one whose next_type, or for
// an enum info_08.enmems, refers to the definition. R31 and later mark it
// with TF_INDIRECT. Earlier releases leave the qualifier bits of tbtype set
// on the reference, and clear them on the definition.
#if SHC_RELEASE >= 5031
#define INDIRECT_TYPE(tp) (((tp)->tbflag & TF_INDIRECT) != 0)
#else
#define INDIRECT_TYPE(tp) (((tp)->tbtype & TB_QUAL_MASK) != 0)
#endif

// Prototype and calling-convention bits in shcfrt_type.info_08.fn.tbfunflg and
// in .sym / .ila call attribute bytes. A function has a fixed parameter list
// only when declared with a non-variadic prototype whose parameter count
// matches the definition's tbargno.
#define FN_PROTOTYPE 0x01
#define FN_VARIADIC 0x02
#define FN_PROTO_MASK (FN_PROTOTYPE | FN_VARIADIC)

#if SHC_VC6
#define FN_COUNTS_DIFFER(fn) ((fn).tbpargno != (fn).tbargno)
#else
#define FN_COUNTS_DIFFER(fn) ((fn).tbargno != (fn).tbpargno)
#endif
#define FN_NONFIXED(fn)                                                        \
    (((fn).tbfunflg & FN_PROTO_MASK) != FN_PROTOTYPE || FN_COUNTS_DIFFER(fn))

// Shared basic-type pool size and built-in import table counts. From R31 on,
// g_static_btyp_pool adds 16 explicitly signed char/short/int/long entries.
// From R26 on, g_builtin_type_tbl and g_builtin_func_tbl add double(double)
// for _builtin_fabs and _builtin_sqrt.
#if SHC_RELEASE >= 5031
#define SHCFRT_BASIC_TYPE_COUNT 64
#else
#define SHCFRT_BASIC_TYPE_COUNT 48
#endif

#if SHC_RELEASE == 5010
#define SHCFRT_BUILTIN_TYPE_COUNT 60
#define SHCFRT_BUILTIN_FUNC_COUNT 33
#else
#define SHCFRT_BUILTIN_TYPE_COUNT 61
#define SHCFRT_BUILTIN_FUNC_COUNT 34
#endif
#define SHCFRT_BUILTIN_SYM_COUNT 49

typedef struct shcfrt_symbol_bucket shcfrt_symbol_bucket;
typedef struct shcfrt_macro_param shcfrt_macro_param;
typedef struct shcfrt_macro shcfrt_macro;
typedef struct shcfrt_keyword shcfrt_keyword;
typedef struct shcfrt_sym shcfrt_sym;
typedef struct shcfrt_enum_sym shcfrt_enum_sym;
typedef struct shcfrt_label_sym shcfrt_label_sym;
typedef union shcfrt_binding shcfrt_binding;
typedef union shcfrt_identifier shcfrt_identifier;
typedef struct shcfrt_scope_frame shcfrt_scope_frame;
typedef struct shcfrt_type shcfrt_type;
typedef struct shcfrt_btyp_entry shcfrt_btyp_entry;
typedef struct shcfrt_member shcfrt_member;
typedef struct shcfrt_proto_arg shcfrt_proto_arg;
typedef struct shcfrt_enum_member shcfrt_enum_member;
typedef struct shcfrt_decl_name shcfrt_decl_name;
typedef struct shcfrt_imp_type shcfrt_imp_type;
typedef struct shcfrt_imp_sym shcfrt_imp_sym;
typedef struct shcfrt_imp_func shcfrt_imp_func;
typedef struct shcfrt_imp_member shcfrt_imp_member;
typedef struct shcfrt_imp_struct shcfrt_imp_struct;

// Interned identifier spelling bucket in g_sym_hash_tbl[1024]. Owns name_ptr
// and heads the priority-ordered chain of active bindings in sym_list.
struct shcfrt_symbol_bucket {
    shcfrt_symbol_bucket *next;
    shcfrt_symbol_bucket **prev_or_slot;
    unsigned char flag_08;
    unsigned char is_head;
    short name_len;
    char *name_ptr;
    shcfrt_macro *sym_list;
};

// Formal parameter node on a function-like #define macro. Owns name_len raw
// bytes at name without a NUL terminator.
struct shcfrt_macro_param {
    char *name;
    shcfrt_macro_param *next;
    short name_len;
    short pad_0a;
};

// Preprocessor macro binding on a bucket's sym_list (kind == 1). Predefined
// macros borrow their spelling from g_predef_macros in body.
struct shcfrt_macro {
    shcfrt_macro *next;
    shcfrt_symbol_bucket *bucket;
    signed char kind;
    unsigned char is_head;
    signed char subkind;
    unsigned char attr_0b;
    char *body;
    short body_len;
    short param_cnt;
    shcfrt_macro_param *params;
};

// Built-in keyword or floating-point constant binding in s_kw_pool[100]
// (kind == 2). value holds the 12-byte token template or IEEE constant.
struct shcfrt_keyword {
    void *next;
    void *prev_or_bucket;
    signed char kind;
    // 0 only while a macro of the keyword's name is ahead of it.
    unsigned char is_head;
    unsigned char flags;
    unsigned char dir_code;
    int value[3];
};

// Object, function, struct/union/enum tag, or typedef symbol record
// (vtidcode == SHCFRT_BIND_LOCAL or SHCFRT_BIND_GLOBAL, 0x2c bytes on x86).
// From R31 on, offset 0x1c overlays section with a typedef's underlying type
// pointer.
struct shcfrt_sym {
    void *next_00;
    void *prev_04;
    signed char vtidcode;
    signed char vtidflg;
    signed char vtblokl;
    signed char vtnamec;
    signed char vrmode;
    signed char vrflag;
    signed char vrflag2;
    unsigned char vrflag3;
    short vrsymtno;
    short vrintrno;
    shcfrt_type *vttypep;
    shcfrt_symbol_bucket *vtnamsp;
#if SHC_RELEASE >= 5031
    union {
        short section;
        shcfrt_type *typedef_type;
    } data_1c;
#else
    short vtsecno;
    short pad_1e;
#endif
    short vtfileno;
    unsigned short vtlineno;
    short vtlistno;
    signed char vtdoutf;
    unsigned char function_used;
    shcfrt_sym *blk_next;
};

#if SHC_RELEASE >= 5031
#define SHCFRT_SECTION_NO(sym) ((sym)->data_1c.section)
#else
#define SHCFRT_SECTION_NO(sym) ((sym)->vtsecno)
#endif

// Enumerator constant symbol record (emnamec == SHCFRT_NAME_ENUMERATOR, 0x2c
// bytes on x86). Overlays shcfrt_sym with emmenbrc spanning vrmode..vrflag3.
struct shcfrt_enum_sym {
    void *next_00;
    void *prev_04;
    signed char emidcode;
    signed char emidflg;
    signed char emblokl;
    signed char emnamec;
    int emmenbrc;
    short emsymtno;
    short pad_12;
    shcfrt_type *emtypep;
    shcfrt_symbol_bucket *ennamsp;
#if SHC_RELEASE >= 5031
    void *pad_1c;
#else
    unsigned char pad_1c[4];
#endif
    short vtfileno;
    unsigned short vtlineno;
    short vtlistno;
    signed char vtdoutf;
    unsigned char pad_27;
    void *blk_next;
};

// Function-scoped C statement label symbol record (ltidcode == 5, 0x20 bytes
// on x86), chained through g_label_list during a function definition.
struct shcfrt_label_sym {
    void *next_00;
    void *prev_04;
    signed char ltidcode;
    signed char ltidflg;
    signed char ltdefflg;
    signed char ltrefflg;
    short ltsymtno;
    short ltintrno;
    shcfrt_symbol_bucket *ltnamsp;
    short ltfileno;
    unsigned short ltlineno;
    short ltlistno;
    short pad_1a;
    shcfrt_label_sym *list_next;
};

// Lexical scope stack frame in g_scope_pool[32] (0x14 bytes on x86). child_ids
// borrows a slice of g_block_child_pool until pop_scope emits the scope.
struct shcfrt_scope_frame {
    short scope_id;
    short child_cnt;
    short *child_ids;
    shcfrt_sym *sym_list;
    shcfrt_sym *func_sym;
    shcfrt_sym *last_loc;
};

// Polymorphic view over any definition chained on a bucket's sym_list (plus
// scope frames allocated through the symbol helpers).
union shcfrt_binding {
    struct shcfrt_binding_link {
        shcfrt_binding *next;
        union {
            shcfrt_symbol_bucket *bucket;
            shcfrt_binding *prev;
        } back;
        signed char kind;
        unsigned char is_head;
    } link;
    shcfrt_macro macro;
    shcfrt_keyword keyword;
    shcfrt_sym object;
    shcfrt_label_sym label;
    shcfrt_scope_frame block;
};

// Ordinary-namespace identifier union distinguishing object/function/typedef
// symbols from enumerator constant symbols via vtnamec / emnamec.
union shcfrt_identifier {
    shcfrt_sym object;
    shcfrt_enum_sym enumerator;
};

// Saved declarator identifier spelling and source location captured by
// mk_nmblk before the parser advances past the identifier token.
struct shcfrt_decl_name {
    int name_len;
    char *name_ptr;
    int name_hash;
    short file_no;
    short pad_0e;
    int line_no;
    unsigned char col_flags;
    unsigned char pad_15;
    short list_no;
    // A built-in declaration clears pad_18 but never pad_1a.
    short pad_18;
    short pad_1a;
};

// Struct or union member descriptor chained on a record type's link.members
// list (0x20 bytes on x86). Bit-fields pack big-endian from bit 0 (MSB) of
// their declared storage unit.
struct shcfrt_member {
    char *stnamep;
    short stnamel;
    unsigned char pad_06[3];
    signed char stbitflg;
    signed char stbitoff;
    signed char stbitsz;
    int ststroff;
    shcfrt_type *sttypep;
    shcfrt_member *stnextp;
    short stsymtno;
    short stfileno;
    unsigned short stlineno;
    short stlistno;
};

// Function prototype parameter node chained on info_0c.proto_args (0x14 bytes
// on x86). cat_args, sm_dclfun, and impFUN consume and free ptargnp.
struct shcfrt_proto_arg {
    shcfrt_decl_name *ptargnp;
    signed char ptarg;
    signed char ptstrgc;
    unsigned char pad_06[2];
    shcfrt_type *pttypep;
    shcfrt_sym *ptsymep;
    shcfrt_proto_arg *ptnext;
};

// Singly-linked enumerator list node on an enum type's info_08.enmems list.
struct shcfrt_enum_member {
    shcfrt_enum_sym *syb_point;
    shcfrt_enum_member *next_point;
};

// Canonical C type descriptor (0x14 bytes before R31, 0x18 bytes from R31 on
// due to typedef_sym at +0x04). Shared pool entries keep tbrefcnt == -1.
struct shcfrt_type {
    signed char tbflag;
    unsigned char tbtype;
    short tbrefcnt;
#if SHC_RELEASE >= 5031
    shcfrt_sym *typedef_sym;
#endif
    union {
        shcfrt_type *next_type;
        shcfrt_member *members;
    } link;
    union {
        int tbeleno;
        int tbstsize;
        shcfrt_enum_member *enmems;
        struct {
            signed char tbargno;
            signed char tbpargno;
            signed char tbfunflg;
            unsigned char pad_0b;
        } fn;
    } info_08;
    union {
        int tbelesz;
        shcfrt_proto_arg *proto_args;
        shcfrt_sym *tbsymptr;
    } info_0c;
    signed char tbdmno;
    unsigned char pad_11[3];
};

// Store in size the byte size of array type tp for .sym and .ila records (0
// for an unknown bound). From R31 on, tests tbeleno before calling
// get_type_size because get_type_size reports pointer width for an incomplete
// array. Kept as an if-else statement so VC4 jump-table numbering matches.
#if SHC_RELEASE >= 5031
#define SHCFRT_SET_ARRAY_BYTES(size, tp)                                       \
    if ((tp)->info_08.tbeleno == 0)                                            \
        (size) = 0;                                                            \
    else                                                                       \
        (size) = get_type_size(tp)
#else
#define SHCFRT_SET_ARRAY_BYTES(size, tp)                                       \
    ((size) = (tp)->info_08.tbeleno * (tp)->info_0c.tbelesz)
#endif

// Entry in g_static_btyp_pool and g_dummy_type_blk. On Windows builds, static
// basic types store only the prefix through link.next_type (0x08 bytes before
// R31, 0x0c bytes from R31 on). Native builds use the full shcfrt_type record
// so cpy_ty never reads past a pool entry.
#if SHC_VC4 || SHC_VC6
typedef struct shcfrt_static_btyp {
    signed char tbflag;
    unsigned char tbtype;
    short tbrefcnt;
#if SHC_RELEASE >= 5031
    shcfrt_sym *typedef_sym;
#endif
    shcfrt_type *next_type;
} shcfrt_static_btyp;
#else
typedef shcfrt_type shcfrt_static_btyp;
#endif

// Specifier-bitmask to shared basic-type mapping row in g_btyptbl[100],
// terminated by btybit == -1.
struct shcfrt_btyp_entry {
    short btybit;
    short pad_02;
    shcfrt_type *typep;
};

// Built-in type, symbol, function, member, and record import descriptors
// consumed at startup by impSYM, impTYP, impFUN, and impSTR.
struct shcfrt_imp_type {
    unsigned char is_derived;
    unsigned char tbtype;
    short param_word;
    void *sub_desc;
};

struct shcfrt_imp_sym {
    char *name;
    int name_len;
    signed char kind;
    signed char storage_cls;
    unsigned char flags;
    unsigned char pad_0b;
    shcfrt_imp_type *type_desc;
};

struct shcfrt_imp_func {
    signed char arg_cnt;
    signed char flags;
    unsigned char pad_02[2];
    shcfrt_imp_type *ret_desc;
    shcfrt_imp_type *arg_descs[6];
};

struct shcfrt_imp_member {
    char *name;
    int name_len;
    shcfrt_imp_type *type_desc;
};

struct shcfrt_imp_struct {
    char *tag_name;
    int tag_len;
    unsigned char flags;
    unsigned char pad_09;
    short mem_cnt;
    shcfrt_imp_member *mems;
};

// Global symbol hash table, free-list heads, lexical scope pools, shared basic
// types, and built-in `_builtin_*` import tables defined in shcfrt_data.c.
extern shcfrt_symbol_bucket *g_sym_hash_tbl[SHCFRT_SYM_BUCKETS];
extern shcfrt_symbol_bucket *g_bucket_free_list;
extern shcfrt_symbol_bucket *g_cur_bucket;
extern shcfrt_binding *g_cur_sym;
extern shcfrt_binding *g_found_sym;
extern shcfrt_binding *g_last_sym;
extern shcfrt_macro *g_macro_free;
extern shcfrt_keyword *g_kw_pool_cur;

extern shcfrt_sym *g_local_sym_free;
extern shcfrt_sym *g_local_tail;
extern shcfrt_sym *g_local_sym_head;
extern shcfrt_sym *g_local_sym_pool;
extern shcfrt_sym *g_global_free;
extern shcfrt_sym *g_global_tail;
extern shcfrt_sym *g_gbl_sym_head;
extern shcfrt_sym *g_gbl_sym_pool;
extern shcfrt_label_sym *g_label_free;
extern shcfrt_label_sym *g_label_list;
extern short g_label_cnt;

extern int g_block_level;
extern int g_neg_sym_id;
extern short g_func_count;
extern short g_cur_secno;
extern short g_builtin_asm_sym_no;
extern int g_dummy_sym_seq;
extern int g_scope_sym_heads[SHCFRT_SCOPE_HEAD_SLOTS];
extern shcfrt_scope_frame g_scope_pool[SHCFRT_SCOPE_POOL_SIZE];
extern shcfrt_scope_frame *g_block_cur;
extern short g_block_child_pool[SHCFRT_BLOCK_CHILD_SLOTS];
extern short *g_scope_saved_ptr;

extern shcfrt_static_btyp g_static_btyp_pool[SHCFRT_BASIC_TYPE_COUNT];
extern shcfrt_static_btyp g_dummy_type_blk;
extern shcfrt_btyp_entry g_btyptbl[100];
extern int g_type_size_table[20];
extern shcfrt_type *g_intr_func_type;

extern shcfrt_imp_type g_builtin_type_tbl[SHCFRT_BUILTIN_TYPE_COUNT];
extern shcfrt_imp_sym g_builtin_sym_tbl[SHCFRT_BUILTIN_SYM_COUNT];
extern shcfrt_imp_func g_builtin_func_tbl[SHCFRT_BUILTIN_FUNC_COUNT];
extern char g_ident_trunc_buf[32];

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5031
#define SHCFRT_TYPE_EXPECTED_SIZE 0x18
#define SHCFRT_TYPE_LINK_OFFSET 0x08
#define SHCFRT_TYPE_DIM_OFFSET 0x14
#define SHCFRT_STATIC_BTYP_WIN_SIZE 0x0c
#else
#define SHCFRT_TYPE_EXPECTED_SIZE 0x14
#define SHCFRT_TYPE_LINK_OFFSET 0x04
#define SHCFRT_TYPE_DIM_OFFSET 0x10
#define SHCFRT_STATIC_BTYP_WIN_SIZE 0x08
#endif
SHC_STATIC_ASSERT(
    sizeof(shcfrt_symbol_bucket) == 0x14 &&
        SHC_OFFSETOF(shcfrt_symbol_bucket, name_ptr) == 0x0c &&
        SHC_OFFSETOF(shcfrt_symbol_bucket, sym_list) == 0x10 &&
        sizeof(shcfrt_macro_param) == 0x0c && sizeof(shcfrt_macro) == 0x18 &&
        SHC_OFFSETOF(shcfrt_macro, kind) == 0x08 &&
        SHC_OFFSETOF(shcfrt_macro, body) == 0x0c &&
        sizeof(shcfrt_keyword) == 0x18 &&
        SHC_OFFSETOF(shcfrt_keyword, kind) == 0x08 &&
        SHC_OFFSETOF(shcfrt_keyword, value) == 0x0c &&
        sizeof(shcfrt_sym) == 0x2c &&
        SHC_OFFSETOF(shcfrt_sym, vtidcode) == 0x08 &&
        SHC_OFFSETOF(shcfrt_sym, vrsymtno) == 0x10 &&
        SHC_OFFSETOF(shcfrt_sym, vttypep) == 0x14 &&
        SHC_OFFSETOF(shcfrt_sym, vtnamsp) == 0x18 &&
        SHC_OFFSETOF(shcfrt_sym, vtfileno) == 0x20 &&
        SHC_OFFSETOF(shcfrt_sym, vtdoutf) == 0x26 &&
        SHC_OFFSETOF(shcfrt_sym, blk_next) == 0x28 &&
        sizeof(shcfrt_enum_sym) == 0x2c &&
        SHC_OFFSETOF(shcfrt_enum_sym, emmenbrc) == 0x0c &&
        sizeof(shcfrt_label_sym) == 0x20 &&
        SHC_OFFSETOF(shcfrt_label_sym, ltsymtno) == 0x0c &&
        SHC_OFFSETOF(shcfrt_label_sym, ltlistno) == 0x18 &&
        SHC_OFFSETOF(shcfrt_label_sym, list_next) == 0x1c &&
        sizeof(shcfrt_scope_frame) == 0x14 &&
        SHC_OFFSETOF(struct shcfrt_binding_link, kind) == 0x08 &&
        sizeof(shcfrt_decl_name) == 0x1c &&
        SHC_OFFSETOF(shcfrt_decl_name, pad_18) == 0x18 &&
        sizeof(shcfrt_member) == 0x20 &&
        SHC_OFFSETOF(shcfrt_member, stbitflg) == 0x09 &&
        SHC_OFFSETOF(shcfrt_member, sttypep) == 0x10 &&
        SHC_OFFSETOF(shcfrt_member, stlistno) == 0x1e &&
        sizeof(shcfrt_proto_arg) == 0x14 &&
        sizeof(shcfrt_enum_member) == 0x08 &&
        sizeof(shcfrt_type) == SHCFRT_TYPE_EXPECTED_SIZE &&
        SHC_OFFSETOF(shcfrt_type, link) == SHCFRT_TYPE_LINK_OFFSET &&
        SHC_OFFSETOF(shcfrt_type, tbdmno) == SHCFRT_TYPE_DIM_OFFSET &&
        (!(SHC_VC4 || SHC_VC6) ||
         sizeof(shcfrt_static_btyp) == SHCFRT_STATIC_BTYP_WIN_SIZE) &&
        sizeof(shcfrt_btyp_entry) == 0x08 && sizeof(shcfrt_imp_type) == 0x08 &&
        sizeof(shcfrt_imp_sym) == 0x10 && sizeof(shcfrt_imp_func) == 0x20 &&
        sizeof(shcfrt_imp_member) == 0x0c && sizeof(shcfrt_imp_struct) == 0x10,
    shcfrt_sym_layout);
#undef SHCFRT_TYPE_EXPECTED_SIZE
#undef SHCFRT_TYPE_LINK_OFFSET
#undef SHCFRT_TYPE_DIM_OFFSET
#undef SHCFRT_STATIC_BTYP_WIN_SIZE
#endif

#endif // SHCFRT_SYM_H
