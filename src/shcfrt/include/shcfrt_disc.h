// Big-endian DISC symbol-type and nested-#include cross-reference file
// serialization (.dwi / "\0DISC"), introduced in R31.
#ifndef SHCFRT_DISC_H
#define SHCFRT_DISC_H

#include "shcfrt_io.h"
#include "shcfrt_sema.h"

#if SHC_RELEASE >= 5031

// DISC section tags, flags-byte bit for unresolved struct/union tags, and
// 16-bit type-record byte-length cap.
#define SHCFRT_DISC_INCLUDES 1
#define SHCFRT_DISC_SYMBOLS 2
#define SHCFRT_DISC_SYM_LIST 0x11
#define SHCFRT_DISC_END 0x7f
#define SHCFRT_DISC_INCOMPLETE_TAGS 0x80
#define SHCFRT_DISC_LENGTH_MAX 0xffff

// DISC type-record leading form codes, outermost-first qualifier/pointer
// modifier codes, derived-type kinds, and basic type codes (distinguishing
// plain char/short/int/long from explicitly signed spellings via
// SHCFRT_EXPLICIT_SIGNED; codes 13 and 17..19 are unused).
#define SHCFRT_DISC_BASIC 1
#define SHCFRT_DISC_MODIFIED_BASIC 2
#define SHCFRT_DISC_NAMED 3
#define SHCFRT_DISC_MODIFIED_NAMED 4
#define SHCFRT_DISC_DERIVED 5
#define SHCFRT_DISC_MODIFIED_DERIVED 6

#define SHCFRT_DISC_MOD_POINTER 1
#define SHCFRT_DISC_MOD_CONST 3
#define SHCFRT_DISC_MOD_VOLATILE 4

#define SHCFRT_DISC_DRV_FUNCTION 1
#define SHCFRT_DISC_DRV_ARRAY 2

#define SHCFRT_DISC_CHAR 1
#define SHCFRT_DISC_SIGNED_CHAR 2
#define SHCFRT_DISC_UNSIGNED_CHAR 3
#define SHCFRT_DISC_SHORT 4
#define SHCFRT_DISC_SIGNED_SHORT 5
#define SHCFRT_DISC_UNSIGNED_SHORT 6
#define SHCFRT_DISC_INT 7
#define SHCFRT_DISC_SIGNED_INT 8
#define SHCFRT_DISC_UNSIGNED_INT 9
#define SHCFRT_DISC_LONG 10
#define SHCFRT_DISC_SIGNED_LONG 11
#define SHCFRT_DISC_UNSIGNED_LONG 12
#define SHCFRT_DISC_FLOAT 14
#define SHCFRT_DISC_DOUBLE 15
#define SHCFRT_DISC_LONG_DOUBLE 16
#define SHCFRT_DISC_VOID 20

// An #include log entry, recorded in inclusion order while the request's
// dwi_enabled is set (8 bytes on x86). depth is 0 for a header the main
// source includes, and file_index counts from 0.
typedef struct shcfrt_include_entry {
    struct shcfrt_include_entry *next;
    unsigned char depth;
    short file_index;
} shcfrt_include_entry;

// A struct or union tag referenced or declared without a member list (12
// bytes on x86). Defining the tag removes and frees its node. A node left at
// the end of the source sets SHCFRT_DISC_INCOMPLETE_TAGS.
typedef struct shcfrt_disc_tag {
    struct shcfrt_disc_tag *next;
    struct shcfrt_disc_tag *prev;
    short sym_no;
} shcfrt_disc_tag;

// Pending incomplete-tag list, #include log queue, symbol counter, and stream
// offsets patched into g_disc_stream by finish_disc_output.
extern shcfrt_disc_tag *g_disc_pending_tags;
extern shcfrt_include_entry *g_include_log_head;
extern shcfrt_include_entry *g_include_log_tail;
extern short g_include_log_count;
extern short g_disc_symbol_count;
extern long g_disc_flags_offset;
extern long g_disc_count_offset;

// Append an entry for the file of index file_index, included at depth, to
// the include log. A failed allocation reports SHC_MSG_MEMORY_OVERFLOW and
// ends in fatal_exit(SHC_STAGE_STATUS_FATAL).
void SHC_CDECL append_include_log(unsigned char depth, short file_index);

// Write to out the two-digit number of the month whose English abbreviation
// starts at month, without a NUL. The match reads only the letters it needs.
// A name that starts with M but not Ma writes nothing, and any other
// unmatched name gives 12.
void SHC_CDECL format_disc_month(char *out, const char *month);

// Clear the symbol count, the pending tags and the include log. Then write
// the header and SHCFRT_DISC_SYMBOLS with a zero symbol count.
// g_disc_flags_offset and g_disc_count_offset keep where the flags byte and
// the count lie, for finish_disc_output to patch.
void SHC_CDECL begin_disc_output(void);

// Patch the flags byte and the symbol count, then write the include log and
// SHCFRT_DISC_END. The flags byte becomes SHCFRT_DISC_INCOMPLETE_TAGS while
// a tag is still pending. With no symbols, writing resumes at the
// SHCFRT_DISC_SYM_LIST byte instead. An include log's SHCFRT_DISC_INCLUDES
// and count then overwrite that byte and the symbol count. Without one,
// SHCFRT_DISC_END overwrites that byte alone, and the count's two zero bytes
// stay after it.
void SHC_CDECL finish_disc_output(void);

// Write "\0DISC" and the request's timestamp, "DD-Mon-YYYY hh:mm:ss", as
// YYMMDDhhmmss. DD is copied as it stands, so a day that ctime pads with a
// space keeps the space.
void SHC_CDECL write_disc_header(void);

// Write the include log, if it holds an entry: SHCFRT_DISC_INCLUDES and the
// count, then each entry's depth byte and file index.
void SHC_CDECL write_disc_includes(void);

// Write SHCFRT_DISC_END.
void SHC_CDECL write_disc_end(void);

// Write sym_no's record, big-endian: the number, the type record's length and
// the record write_disc_type gives tp. Count the symbol in
// g_disc_symbol_count.
void SHC_CDECL write_disc_symbol(short sym_no, shcfrt_type *tp);

// Keep g_disc_pending_tags, the struct and union tags that had no members
// when last passed here. A tp without members adds its tag at the head, once.
// A tp with members takes its tag's entry off and frees it. A failed
// allocation reports SHC_MSG_MEMORY_OVERFLOW at the tag's line and ends in
// fatal_exit(SHC_STAGE_STATUS_INTERNAL).
void SHC_CDECL update_disc_tag(shcfrt_type *tp);

// Write tp's type record to the DISC file and return its length in bytes.
// The modifiers come from tp down to the first type that isn't a pointer or
// is a typedef, and the form comes from that type. A typedef, struct, union
// or enum takes a SHCFRT_DISC_NAMED form, an array or a function a
// SHCFRT_DISC_DERIVED form, and any other type a SHCFRT_DISC_BASIC one. With
// modifiers, each form becomes its SHCFRT_DISC_MODIFIED_ twin. A named record
// ends with the big-endian symbol number of the typedef or the tag, and a
// struct or union's tag also goes to update_disc_tag. An unknown basic type
// reports message 4503, and a record longer than SHCFRT_DISC_LENGTH_MAX
// message 4504. Both end in fatal_exit(SHC_STAGE_STATUS_INTERNAL).
short SHC_CDECL write_disc_type(shcfrt_type *tp);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcfrt_include_entry) == 0x08 &&
                      SHC_OFFSETOF(shcfrt_include_entry, depth) == 0x04 &&
                      SHC_OFFSETOF(shcfrt_include_entry, file_index) == 0x06 &&
                      sizeof(shcfrt_disc_tag) == 0x0c &&
                      SHC_OFFSETOF(shcfrt_disc_tag, sym_no) == 0x08,
                  shcfrt_disc_layout);
#endif

#endif // SHC_RELEASE >= 5031

#endif // SHCFRT_DISC_H
