// The .db1 file of debugging records: the scopes, labels and symbols of the
// unit and their types (emit_il/sym_debug_*.c).
#ifndef SHCFRT_DEBUG_H
#define SHCFRT_DEBUG_H

#include "shcfrt_sema.h"

// The bytes a staged record can hold.
#define SHCFRT_DB1_REC_MAX 256

// The tag that starts each record, the scope codes, symbol kinds, storage
// classes and base types the records hold, and a float's precision.
#define SHCFRT_DB1_SCOPE 0x32
#define SHCFRT_DB1_SYMBOL 0x34
#define SHCFRT_DB1_TYPE 0x36
#define SHCFRT_DB1_BASE_TYPE 0x44
#define SHCFRT_DB1_FUNCTION 0x48
#define SHCFRT_DB1_ENUM 0x4a
#define SHCFRT_DB1_STRUCT 0x4c
#define SHCFRT_DB1_ARRAY 0x4e
#define SHCFRT_DB1_POINTER 0x50
#define SHCFRT_DB1_END 0x80

#define SHCFRT_DB1_SCOPE_FILE 0x00
#define SHCFRT_DB1_SCOPE_FUNCTION 0x03
#define SHCFRT_DB1_SCOPE_BLOCK 0x04
#define SHCFRT_DB1_SCOPE_FILE_END 0x80
#define SHCFRT_DB1_SCOPE_FUNCTION_END 0x83
#define SHCFRT_DB1_SCOPE_BLOCK_END 0x84

#define SHCFRT_DB1_KIND_VARIABLE 0x01
#define SHCFRT_DB1_KIND_LABEL 0x03
#define SHCFRT_DB1_KIND_FUNCTION 0x07
#define SHCFRT_DB1_KIND_TYPEDEF 0x08
#define SHCFRT_DB1_KIND_MEMBER 0x0e
#define SHCFRT_DB1_KIND_ENUMERATOR 0x10
#define SHCFRT_DB1_KIND_TAG 0x12
#define SHCFRT_DB1_KIND_PARAMETER 0x1d

#define SHCFRT_DB1_STORE_REGISTER 1
#define SHCFRT_DB1_STORE_GLOBAL 2
#define SHCFRT_DB1_STORE_EXTERN 3
#define SHCFRT_DB1_STORE_STATIC 4
#define SHCFRT_DB1_STORE_STACK 6

#define SHCFRT_DB1_BT_VOID 0
#define SHCFRT_DB1_BT_CHAR 2
#define SHCFRT_DB1_BT_INTEGER 3
#define SHCFRT_DB1_BT_FLOAT 4
#define SHCFRT_DB1_BT_ENUM 8
#define SHCFRT_DB1_BT_STRUCT 9
#define SHCFRT_DB1_BT_TAGGED 0x0b

#define SHCFRT_DB1_PREC_SINGLE 0
#define SHCFRT_DB1_PREC_DOUBLE 1

// The record being staged and the next byte of it, and the words 0x1001 and
// 0 that records end with.
extern unsigned char g_dbg_rec_buf[SHCFRT_DB1_REC_MAX];
extern unsigned char *g_dbg_rec_ptr;
extern short g_db1_magic_1001;
extern short g_db1_zero_word;
// The symbol whose records are being written, whose position
// emit_dbg_func_args gives a parameter it writes without a symbol.
extern shcfrt_sym *g_cur_dbg_sym;
// The highest built-in symbol's number. No symbol at or below it gets a
// record.
extern short g_min_dbg_sym_no;
// Whether the file scope's opening and closing records are written, so that
// each goes out at most once.
extern signed char g_dps_file_emitted;
extern signed char g_dps_end_emitted;

// Each record goes to g_db1_stream only while debug_enabled is set and
// err_count is 0. A record starts with its tag and a byte that
// flush_dbg_record fills with its length.

// Write a scope's opening or closing record. Each opening record says whether
// its scope is nested. The file scope opens and closes at most once, however
// many callers ask for it.
void SHC_CDECL emit_dbg_scope_record(signed char scope_code);
// Write a label's record and its name, with no type records.
void SHC_CDECL emit_dbg_label_record(shcfrt_label_sym *lp);
// Write sp's symbol record, its name and its type's records. First open the
// file scope if nothing has opened it. g_cur_dbg_sym becomes sp. The
// record's kind follows sp's name class: a variable or function, a tag, an
// enumerator or a typedef. A tag VR_UNNAMED marks gets no name. An
// enumerator's record holds its 4-byte value with its bytes reversed, unlike
// the record's other numbers. A name class, vrmode or tag kind with no code
// in the record, or a failed reversal, reports its own message and ends the
// run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL emit_dbg_sym_record(shcfrt_sym *sp);
// Write the records of tp between an opening and a closing
// SHCFRT_DB1_TYPE record. tp is the type of a symbol record of kind
// sym_kind. From R31 on, while dwi_enabled is set, a struct or union tag's
// type goes to update_disc_tag first, and every other symbol's sym_no and
// type to write_disc_symbol, except an enum tag's or an enumerator's.
#if SHC_RELEASE >= 5031
void SHC_CDECL emit_dbg_type_record(shcfrt_type *tp, signed char sym_kind,
                                    short sym_no);
#else
void SHC_CDECL emit_dbg_type_record(shcfrt_type *tp, int sym_kind);
#endif
// Write the base type record of tp's type, then a derived type record for
// each link from tp down to the base type. The base type is the first struct
// or union along tp's next_type links, or where the links end. sym_kind is
// the kind of the symbol record the type is for. A struct, union or enum goes
// out as SHCFRT_DB1_BT_TAGGED, with its tag's symbol number. Under
// SHCFRT_DB1_KIND_TAG, or without a tag symbol, it goes out whole, and its
// members' or enumerators' records follow. Any other base type reports
// SHCFRT_MSG_DBG_BASE_TYPE and ends the run with SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL emit_dbg_base_type(shcfrt_type *tp, signed char sym_kind);
// Write the .db1 records of the derived type tp, or of a struct, union or
// enum. An array's record holds its element size and each dimension's bound,
// with a flag set when the bound is known. A function's record holds its
// parameter count, and its parameters' records follow. Return tp, or for an
// array its last dimension's block, whose next_type is the element type. Any
// other type reports SHCFRT_MSG_DBG_DERIVED_TYPE and ends the run with
// SHC_STAGE_STATUS_INTERNAL. bt_kind goes unread.
shcfrt_type *SHC_CDECL emit_dbg_derived_type(shcfrt_type *tp,
                                             int bt_kind);
// Write each parameter's record, name and type. At block level 0, a
// parameter with a symbol takes its number, name, storage and position.
// Others get a fresh negative number, no name, SHCFRT_DB1_STORE_STACK and
// g_cur_dbg_sym's position. The last byte is 1 for the final parameter of a
// variadic function and 0 otherwise. A named parameter whose vrmode is no
// parameter's reports SHCFRT_MSG_DBG_PARAM_STORAGE and ends the run with
// SHC_STAGE_STATUS_INTERNAL. From R04 on, the original takes the variadic
// flag as an int and narrows it, and before as a short: from the other type,
// VC4.1 has 10 more bytes, and VC6's caller 5 that differ.
#if SHC_RELEASE >= 5104
void SHC_CDECL emit_dbg_func_args(shcfrt_proto_arg *argp,
                                  int varargs_flag);
#else
void SHC_CDECL emit_dbg_func_args(shcfrt_proto_arg *argp,
                                  short varargs_flag);
#endif
// For each member on mp's list, write its record, its name and its type's
// records. A bit-field's record holds 0x80, its width, its byte offset and
// its bit offset. Any other member's record holds 0, its size and its byte
// offset.
void SHC_CDECL emit_dbg_struct_members(shcfrt_member *mp);
// Append the len bytes at src to the record in g_dbg_rec_buf. A record that
// would fill all SHCFRT_DB1_REC_MAX bytes reports
// SHCFRT_MSG_DBG_RECORD_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
void SHC_CDECL emit_dbg_bytes(const void *src, int len);
// Store the record's length in its byte 1, write the record to g_db1_stream,
// and start the next one. The length counts the tag and itself. A symbol's
// name goes to the stream after its record, outside the length. A record of
// SHCFRT_DB1_REC_MAX bytes or more would report
// SHCFRT_MSG_DBG_RECORD_LENGTH, which emit_dbg_bytes' test never lets
// happen.
void SHC_CDECL flush_dbg_record(void);

#endif // SHCFRT_DEBUG_H
