// The browser's .dtb file of macro and include records (output/xref.c),
// and from R31 on the debugger's .dwi file of includes (r32/disp.c). A
// debug run without -browser writes just the .dtb header.
#ifndef SHCPREP_XREF_H
#define SHCPREP_XREF_H

#include "shcprep_token.h"

// The .dtb header puts record_size immediately after flags on disk.
// reserved_10 stays in memory. The .dtb and .dwi files both use the
// request's timestamp in ASCII as YYMMDDhhmmss. A day below ten keeps
// its leading space.
#define SHCPREP_XREF_HEADER_BYTES 20

typedef struct shcprep_xref_header {
    unsigned char flags;
    unsigned char reserved_01;
    char year[2];
    char month[2];
    char day[2];
    char hour[2];
    char minute[2];
    char second[2];
    short reserved_0e;
    int reserved_10;
    int record_size;
} shcprep_xref_header;

extern shcprep_xref_header g_xref_hdr;
// The file offset of record_size, and the number of bytes written after
// the header, including the final zero word when present.
extern int g_xref_size_pos;
extern int g_xref_body_bytes;

// Write two digits to dst for the three-letter month at mon, without a
// NUL. Only distinguishing letters are tested. If the first is 'M' and
// the second is not 'a', dst stays unchanged. An unknown initial gives
// December.
void SHC_CDECL convert_month_name(char *dst, const char *mon);

#define SHCPREP_XREF_BROWSER_FLAGS 0xc0

// Fill g_xref_hdr from the request. flags is SHCPREP_XREF_BROWSER_FLAGS
// for -browser and zero otherwise. The initial record_size counts the
// header alone.
void SHC_CDECL init_xref_header(void);

// Initialize and flush the header to g_xref_stream. Write the provisional
// size, SHCPREP_XREF_HEADER_BYTES, in host byte order and save its
// offset in g_xref_size_pos.
void SHC_CDECL write_xref_header(void);

// With -browser, append a zero word and add the body to record_size.
// Write record_size back to the header in big-endian order in either
// mode. The stream must be seekable. The seeks back to the size and
// then to the end of the file go unchecked.
void SHC_CDECL finish_xref(void);

// Macro expansion queues uses until expand_macro_token writes and frees
// the list. The tail is valid only while the head is nonnull.
extern shcprep_xref_node *g_xref_head;
extern shcprep_xref_node *g_xref_tail;

// Failure to allocate a record or its name reports SHC_MSG_MEMORY_OVERFLOW
// and ends the run with SHC_STAGE_STATUS_FATAL. The record uses the
// token's position for the report and the name uses the current file and
// line.

// Return a new, uninitialized record.
shcprep_xref_node *SHC_CDECL alloc_xref_node(void);

// Set node's position and copy up to SHCPREP_MACRO_NAME_LIMIT bytes of
// tok's name so the record survives the next scan. The caller owns the
// counted name, which can lack a NUL, and sets flags for the use.
void SHC_CDECL init_xref_macro_node(shcprep_xref_node *node,
                                    const shcprep_token *tok);

// Free the expansion records from head on and their names. The directive
// handlers' records live on the stack.
void SHC_CDECL free_xref_list(shcprep_xref_node *head);

// Write the list and count its bytes in g_xref_body_bytes. The caller
// keeps the records and everything they point to. The following writers
// put all numbers in big-endian order.
void SHC_CDECL write_xref_symbol_list(shcprep_xref_node *node);

// Write rec_len, name_len, the name bytes, file, line, column and flags.
// A positive file tag goes out as file_no less one, any other tag as
// zero. Only a definition or predefined value with extra data extends
// past flags. Flush the record and return the number of bytes written.
// The count includes both bytes of rec_len, which excludes itself.
int SHC_CDECL write_xref_symbol_node(shcprep_xref_node *node);

// Write the parameter count and, for a positive count, the entire list
// through its last node. The replacement's start line, start column and
// end line follow. Return the number of bytes written.
int SHC_CDECL write_xref_macro_info(shcprep_xref_macro *info);

// Write each parameter's name length, name, line and column, in list
// order. Return the number of bytes written.
int SHC_CDECL write_xref_param_list(shcprep_xref_param *head);

// Write the length of the command-line definition. Only a positive
// length adds the text. Return the number of bytes written.
int SHC_CDECL write_xref_value_info(shcprep_xref_value *info);

#define SHCPREP_XREF_INCLUDE_BYTES 8

// The current file must have an includer. Write and count five words
// for this #include. A length of SHCPREP_XREF_INCLUDE_BYTES and name
// length of zero precede the includer's file number, its line and the
// included file's number. File numbers start at zero.
void SHC_CDECL write_xref_include(void);

#if SHC_RELEASE >= 5031
// The .dwi file opens with a zero byte and "DISP". The three bytes
// after the timestamp are 2, 0 and 0x21.
typedef struct shcprep_disp_header {
    char tag;
    char magic[4];
    char year[2];
    char month[2];
    char day[2];
    char hour[2];
    char minute[2];
    char second[2];
    char trailer[3];
} shcprep_disp_header;

extern shcprep_disp_header g_disp_hdr;

// Fill g_disp_hdr from the request and flush it to g_disp_stream.
void SHC_CDECL write_disp_header(void);

// The current file must have an includer. Write tag 1 and two big-endian
// words, the includer's file number followed by the included file's.
// Each number is the file's tag less one.
void SHC_CDECL write_disp_include(void);

// Append and flush a zero byte if the request enables .dwi output.
void SHC_CDECL finish_disp(void);
#endif

SHC_STATIC_ASSERT(sizeof(shcprep_xref_header) == 0x18 &&
                      SHC_OFFSETOF(shcprep_xref_header, record_size) == 0x14,
                  shcprep_xref_header_layout);
#if SHC_RELEASE >= 5031
SHC_STATIC_ASSERT(sizeof(shcprep_disp_header) == 20,
                  shcprep_disp_header_layout);
#endif

#endif // SHCPREP_XREF_H
