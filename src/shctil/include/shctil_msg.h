// The diagnostics the compiler's stages leave for SHCTIL, and the message
// catalogs that give each its text. diag/msg_catalog.c loads the diagnostics
// file, and builds and loads the catalogs' index files. diag/msg_emit.c and
// diag/msg_format.c write a diagnostic.
#ifndef SHCTIL_MSG_H
#define SHCTIL_MSG_H

#include "shctil_crt.h"

// A message's number says which catalog has its text and how severe it is.
// shcerr.msg numbers information from 0, warnings from 1000, errors from
// 2000, fatal errors from 3000 and internal errors from 4000. shcpperr.msg
// numbers the C++ messages: warnings from 5000, errors from 6000, fatal
// errors from 7000 and internal errors from 8000.
#define SHCTIL_C_WARNING_FIRST 1000
#define SHCTIL_C_ERROR_FIRST 2000
#define SHCTIL_C_FATAL_FIRST 3000
#define SHCTIL_C_LAST 4999
#define SHCTIL_CPP_FIRST 5000
#define SHCTIL_CPP_ERROR_FIRST 6000
#define SHCTIL_CPP_FATAL_FIRST 7000
#define SHCTIL_CPP_LAST 8999
// A number divided by this gives its class.
#define SHCTIL_MSG_CLASS_SPAN 1000
#define SHCTIL_C_FATAL_CLASS 3
#define SHCTIL_C_INTERNAL_CLASS 4
#define SHCTIL_CPP_FATAL_CLASS 7
#define SHCTIL_CPP_INTERNAL_CLASS 8

// The internal errors SHCTIL itself reports. Neither catalog needs to list
// them: report_error_and_exit prints any number from 4000 to 4999 as an
// internal error.
// dup_string_n was asked for a length below -1.
#define SHCTIL_MSG_BAD_ALLOC_SIZE 4034
// A diagnostic's number is in neither index.
#define SHCTIL_MSG_UNKNOWN_NUMBER 4061
// A diagnostic's text has an '@' and the diagnostic no parameter.
#define SHCTIL_MSG_MISSING_PARAM 4062
// A catalog's number line holds a number below 0 or above SHCTIL_CPP_LAST.
#define SHCTIL_MSG_BAD_CATALOG_NUMBER 4063
// A catalog's text line is too short to hold its class.
#define SHCTIL_MSG_SHORT_CATALOG_TEXT 4064

// A diagnostic as the stages write it to the request's msg_path. The file
// holds the first SHCTIL_DIAG_RECORD_SIZE bytes, then param_len bytes of
// parameter.
typedef struct shctil_diag_record {
    short code;
    // The source line's number, which no padding aligns.
    char line_bytes[4];
    // The place the diagnostic takes among the others, or 0 for the file's
    // order. Every stage of the compiler writes 0.
    unsigned short sort_key;
    // The tag of its source file in the request's file_tags.
    short file_tag;
    unsigned char param_len;
} shctil_diag_record;
#define SHCTIL_DIAG_RECORD_SIZE 11

// A diagnostic in memory, a node of g_keyed_diags or g_unkeyed_diags.
typedef struct shctil_diag {
    struct shctil_diag *next;
    int code;
    // The text that takes the place of the message's '@', or null.
    char *param;
    short file_tag;
    unsigned short sort_key;
    // The source line's number, four bytes even where a long is wider.
    union {
        int line_no;
        char bytes[4];
    } line;
} shctil_diag;

// An entry of a catalog's index: a message's number and the offset of its
// text line in the catalog. An index file holds a 4-byte count, then the
// entries.
typedef struct shctil_catalog_entry {
    int code;
    int file_offset;
} shctil_catalog_entry;
// The bytes of an index file's count, and of each field of an entry.
#define SHCTIL_CATALOG_FIELD_SIZE 4

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(SHC_OFFSETOF(shctil_diag_record, line_bytes) == 0x02 &&
                      SHC_OFFSETOF(shctil_diag_record, sort_key) == 0x06 &&
                      SHC_OFFSETOF(shctil_diag_record, file_tag) == 0x08 &&
                      SHC_OFFSETOF(shctil_diag_record, param_len) == 0x0a &&
                      sizeof(shctil_diag) == 0x14 &&
                      SHC_OFFSETOF(shctil_diag, param) == 0x08 &&
                      SHC_OFFSETOF(shctil_diag, file_tag) == 0x0c &&
                      SHC_OFFSETOF(shctil_diag, sort_key) == 0x0e &&
                      SHC_OFFSETOF(shctil_diag, line) == 0x10 &&
                      sizeof(shctil_catalog_entry) == 0x08,
                  shctil_msg_layouts);
#endif

// The record load_diagnostics reads each diagnostic into, and its
// parameter.
extern shctil_diag_record g_diag_record;
extern char g_diag_param_buf[];
// The diagnostics that have a sort key, in key order, and those without
// one, in the file's order.
extern shctil_diag *g_keyed_diags;
extern shctil_diag *g_unkeyed_diags;
// The first diagnostic that had a key. insert_keyed_diag drops each later
// one whose key isn't below this one's.
extern shctil_diag *g_first_keyed_diag;

// Read the diagnostics file the request's msg_path names. A diagnostic
// without a sort key goes on the end of g_unkeyed_diags. The first with a
// key starts g_keyed_diags, and insert_keyed_diag takes each one after it.
// Return 1 if the file held a diagnostic. Return 0 if it held none, or the
// request names no file that exists. A failed open, read or close reports
// its message, which ends the run.
//
// A record cut short at the file's end passes as a whole one. A parameter
// is copied up to the first NUL in g_diag_param_buf, whatever param_len
// says. So one that has no NUL takes on the end of an earlier, longer
// one.
int SHC_CDECL load_diagnostics(void);

// Put node, which has a sort key and no next, on g_keyed_diags in key
// order, after any node of the same key. The list must have a node.
//
// Some nodes are lost. The first call points g_first_keyed_diag at the
// list's head, and nothing moves it after. A node whose key isn't below
// that node's is dropped. A node whose key is below the head's becomes the
// head, and the old head is dropped. So keys 30, 10, 20, 20 and 30 leave
// 10, 20 and 20.
void SHC_CDECL insert_keyed_diag(shctil_diag *node);

// The library directory, which holds the catalogs and their indexes. It
// is empty or ends in a backslash.
extern char *g_lib_dir_path;
// The catalogs' names and their indexes'. A C name takes
// SHCTIL_C_CATALOG_NAME_SIZE bytes with its NUL, and a C++ name
// SHCTIL_CPP_CATALOG_NAME_SIZE.
extern char g_str_shcerr_msg[];
extern char g_str_shcerr_off[];
extern char g_str_shcpperr_msg[];
extern char g_str_shcpperr_off[];
#define SHCTIL_C_CATALOG_NAME_SIZE 11
#define SHCTIL_CPP_CATALOG_NAME_SIZE 13
// A catalog's number line and its text line, as build_catalog_indexes
// reads them.
extern char g_catalog_num_buf[];
extern char g_catalog_line_buf[];

// Write shcerr.off from shcerr.msg, both in g_lib_dir_path. Where
// SHC_CMN_IS_CPP holds for the request, write shcpperr.off from
// shcpperr.msg too. A catalog gives each message a line with its number
// and a line with its text. A number of 0, a line that isn't a number or
// the end of the file ends the catalog. Each index entry holds a number
// and the offset of its text line.
//
// A number below 0 or above SHCTIL_CPP_LAST reports
// SHCTIL_MSG_BAD_CATALOG_NUMBER, and a text line of fewer than three bytes
// SHCTIL_MSG_SHORT_CATALOG_TEXT. A failed open, read, write or close
// reports its message. Each ends the run. An index already opened keeps
// what was written to it. A bad number or short text comes before any
// write, so it leaves the index empty.
void SHC_CDECL build_catalog_indexes(void);

// The C catalog's index and the C++ catalog's, as load_catalog_indexes
// read them.
extern int g_c_msg_count;
extern shctil_catalog_entry *g_c_msg_offsets;
extern int g_cpp_msg_count;
extern shctil_catalog_entry *g_cpp_msg_offsets;

// Read shcerr.off from g_lib_dir_path into g_c_msg_count and
// g_c_msg_offsets. Where SHC_CMN_IS_CPP holds for the request, read
// shcpperr.off into g_cpp_msg_count and g_cpp_msg_offsets too. A failed
// open, read or close reports its message, which ends the run.
//
// The count sizes the table, and nothing holds the entries to it. A file
// with more entries than its count writes past the table.
void SHC_CDECL load_catalog_indexes(void);

// The catalogs, open while emit_diagnostics runs.
extern shc_file *g_c_msg_fp;
extern shc_file *g_cpp_msg_fp;

// Write each diagnostic of the list at head through emit_diagnostic. The
// C catalog is shcerr.msg in the current directory, or else the one in
// g_lib_dir_path. Either is read at the offsets of g_lib_dir_path's index.
// Where SHC_CMN_IS_CPP holds for the request, the C++ catalog is the one
// in g_lib_dir_path. A failed open or close reports its message, which
// ends the run.
//
// g_error_reported ends as 1 if the list had an error, a fatal error or an
// internal error, and 0 if not. g_fatal_reported ends as 1 if it had a
// fatal or an internal error.
void SHC_CDECL emit_diagnostics(shctil_diag *head);

// One catalog text, and the bytes it takes.
#define SHCTIL_MSG_TEXT_SIZE 120
extern char g_msg_text_buf[SHCTIL_MSG_TEXT_SIZE];
// A diagnostic's line number and its message number, in decimal, and the
// number's digits while they are padded.
extern char g_line_str_buf[];
extern char g_code_str_buf[];
extern char g_code_tmp_buf[];
// The parts of a diagnostic's line around its file and line number: "",
// "(" and ") : ".
extern char *g_str_diag_prefix;
extern char *g_str_diag_lparen;
extern char *g_str_diag_rparen_colon;
// "__D". Except in R10, a C++ run leaves out a parameter that starts so.
extern char g_str_omitted_prefix[];

// Write node as its file, "(", its line, ") : ", its number in four digits
// and its text. The file is the name node's file_tag has in the request's
// file_tags, or src_file when no tag matches. With -errorpath, a name that
// isn't src_file is written as get_full_path makes it absolute, or as it is
// where get_full_path leaves the buffer empty. Nothing tests the call's
// result or clears the buffer first. Only the native get_full_path empties
// it on failure. After a failed call, the original may write the stack's
// stale bytes. The text is the line the number has in its catalog, C below
// SHCTIL_CPP_FIRST and C++ from there, with node's param in place of the
// text's '@'. A text without an '@' clears node's param. The line goes on
// the end of the request's err_file, or to stdout without one, and to the
// error log if one is open.
//
// A text whose class letter is X or x isn't written when the number is
// below SHCTIL_C_ERROR_FIRST. The request's info_count or warn_count drops
// by one for it. Every C++ number is above that, so a C++ text is written
// whatever its class.
//
// Except in R10, a C++ run changes two things. A param that starts
// g_str_omitted_prefix is left out, with the '@', the byte on each side of
// it and a space after them. And the param of SHCTIL_MSG_SYMBOL_INFO and
// SHCTIL_MSG_SYMBOL_WARNING is written demangled, or with an underscore
// before it where demangle_cpp_symbol fails. From R31 on, that call may
// have cut the name by then. The underscore and the param are copied to
// SHCTIL_DM_NAME_SIZE bytes, which a param of 255 bytes, the longest,
// passes by one.
//
// A number in neither index reports SHCTIL_MSG_UNKNOWN_NUMBER. A number
// from 4000 to 4999 or from 8000 to 8999 reports itself instead, and 0
// reports -1. An '@' without a param reports SHCTIL_MSG_MISSING_PARAM. R10
// reports it before it writes anything. Later releases write the line
// first, '@' and all. They report nothing for SHCTIL_MSG_OPTIONAL_PARAM,
// whose text ends in a newline in place of the byte before its '@'. A
// failed open, read or close reports its message. Each report ends the
// run.
void SHC_CDECL emit_diagnostic(shctil_diag *node);
#define SHCTIL_MSG_SYMBOL_INFO 100
#define SHCTIL_MSG_SYMBOL_WARNING 1400
#define SHCTIL_MSG_OPTIONAL_PARAM 6290

#endif // SHCTIL_MSG_H
