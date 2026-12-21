// Source files (lexer/source_stack.c, directive/include.c), line splicing
// and the positions of tokens in the input (lexer/lines.c), and multibyte
// characters (lexer/characters.c).
#ifndef SHCPREP_SOURCE_H
#define SHCPREP_SOURCE_H

#include "shcprep_token.h"

// The main file stays open at depth 1. At depth d from 6 through 30,
// opening a child closes the stream at d - 4. That bounds the streams
// open at once. Returning to depth d reopens the closed stream at its
// saved position.
#define SHCPREP_MAX_DEPTH 31
#define SHCPREP_CLOSE_DEPTH 6
#define SHCPREP_FIRST_SAVED_DEPTH 2
#define SHCPREP_LAST_SAVED_DEPTH 26

// Only depths SHCPREP_FIRST_SAVED_DEPTH through
// SHCPREP_LAST_SAVED_DEPTH use a slot. From R04 on the first of them
// takes slot 0.
#if SHC_RELEASE >= 5104
#define SHCPREP_REOPEN_COUNT 32
#define SHCPREP_REOPEN_INDEX(depth) ((depth) - SHCPREP_FIRST_SAVED_DEPTH)
#else
#define SHCPREP_REOPEN_COUNT 36
#define SHCPREP_REOPEN_INDEX(depth) (depth)
#endif

typedef struct shcprep_reopen_entry {
    shc_file *fp;
    shc_cmn_file_tag *file_node;
    long file_pos;
} shcprep_reopen_entry;

extern shcprep_file_context g_file_stack[SHCPREP_MAX_DEPTH + 1];
extern shcprep_file_context *g_file_stack_base;
extern shcprep_file_context *g_cur_file_ctx;
extern short g_include_depth;
extern shcprep_reopen_entry g_reopen_stack[SHCPREP_REOPEN_COUNT];
extern shcprep_reopen_entry *g_reopen_stack_base;
extern shcprep_reopen_entry *g_cur_reopen;
// The depth of the open that closed a stream. A reopen clears it.
extern int g_reopen_depth;
// The mode for a reopen is "r" through R01 and "rb" from R03 on.
extern char g_str_mode_reopen[];

// Start the main file at g_file_stack_base and read past any leading
// directives. Return 1 if the open fails, 0 for a line or -1 at EOF.
short SHC_CDECL init_source_file(void);

// Open the NUL-terminated path and push its frame. name_len counts the
// NUL for the main file only. Return 1 on open failure with the stack
// unchanged. On success, process leading directives, then return 0 for
// a line or -1 at the end of all input. An empty include can therefore
// return a line from its parent. A failed close of an ancestor reports
// SHCPREP_MSG_SOURCE_CLOSE_FAILED and ends the run with
// SHC_STAGE_STATUS_INTERNAL.
int SHC_CDECL open_include_file(char *path, int name_len);

// Find the len bytes of name in the request's file_tags, or append a
// copy and give it the next tag. The main file gets tag 1. The count
// matters even for equal spellings. New names have NULs through the
// next multiple of four bytes above len. Return the request's node.
// Failure to allocate the node ends the run with SHC_STAGE_STATUS_FATAL.
// The name allocation goes unchecked.
shc_cmn_file_tag *SHC_CDECL intern_file_name(const char *name,
                                             int len);

// Take over fp at line zero and intern the len bytes of name. The first
// file starts the listing at zero. A child continues its parent's count.
// A depth above SHCPREP_MAX_DEPTH reports SHCPREP_MSG_INCLUDE_DEPTH and
// ends the run with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL push_file_ctx(const char *name, int len,
                             shc_file *fp);

// Drop one frame without closing its stream. The parent inherits the
// listing number. At depth zero g_cur_file_ctx stays on the main file.
void SHC_CDECL pop_file_ctx(void);

// Close the current stream, pop the frame and restore the saved streams.
// A failed close reports SHCPREP_MSG_SOURCE_CLOSE_FAILED. A failed reopen
// or seek reports SHCPREP_MSG_SOURCE_SEEK_FAILED. Either ends the run
// with SHC_STAGE_STATUS_INTERNAL. The seek precedes the check for a
// failed reopen. A null stream faults in the original. The bridge's
// stock_fseek returns -1 for it.
void SHC_CDECL pop_and_close_file(void);

// Each physical line starts at line_ptr in g_input_line_buf. Under
// -show=expansion the whole logical line has one listing number.
typedef struct shcprep_line_node {
    struct shcprep_line_node *next;
    const char *line_ptr;
    unsigned short line_no;
    int list_no;
} shcprep_line_node;

#define SHCPREP_LINE_NO_MAX 0xffff

// A rescan can take p from another allocation. The native build compares
// addresses as integers so the test also works across arrays. Pass a
// pointer without side effects. The Windows build can evaluate it twice.
#if defined(_MSC_VER)
#define SHCPREP_IN_INPUT_LINE(p)                                               \
    ((p) >= g_input_line_buf && (p) < g_input_line_buf + SHCPREP_LINE_ROOM)
#else
#define SHCPREP_IN_INPUT_LINE(p)                                               \
    ((size_t)(p) - (size_t)g_input_line_buf < SHCPREP_LINE_ROOM)
#endif

// Only SHCPREP_LINE_ROOM bytes are available to the reader. The count
// includes the newline and the NUL. g_cur_line_len omits the NUL.
extern char g_input_line_buf[0x8004];
extern short g_cur_line_len;
// g_line_ptr is the next byte to scan. g_cur_line_buf is the first
// byte still to be listed or copied to preprocessed output.
extern char *g_line_ptr;
extern char *g_cur_line_buf;
extern shcprep_line_node g_line_node_head;
extern shcprep_line_node *g_line_map_cur;
extern int g_total_lines_read;
extern signed char g_eof_flag;
// Directive handlers leave refill_input_line's result here.
extern int g_line_read_status;
extern shc_cmn_sized_str *g_preinc_cur;
extern unsigned char g_preinc_first_flag;

#if SHC_RELEASE >= 5031
// Preprocessed output gets one newline per splice on the next read.
extern int g_splice_count;
extern char g_str_splice_newline[];
#endif

// Form the next -preinclude directive in g_input_line_buf. Only the
// first call takes g_preinc_cur without advancing it. Return the byte
// count through the newline, or 0 with the buffer unchanged at list end.
int SHC_CDECL format_preinclude_line(void);

// Replace trigraphs and join continued lines in g_input_line_buf. Set
// g_line_ptr, g_lex_ptr and g_cur_line_buf to the start. An included
// file's EOF resumes its parent. Return 0 for a line. At final EOF set
// g_eof_flag to 1, leave a newline in the first byte and return -1.
// A splice at final EOF reports SHCPREP_MSG_SPLICE_AT_EOF. Read errors
// and overlong lines end the run with SHC_STAGE_STATUS_FATAL.
//
// At SHCPREP_LINE_NO_MAX the ordinary source and listing increments
// stop. A successful physical read with the file counter above that
// limit reports SHCPREP_MSG_LINE_NUMBER_OVERFLOW and ends the run with
// SHC_STAGE_STATUS_FATAL. The continuation records count source lines
// in unsigned 16-bit words.
//
// The source listing gets each physical line as read. The token file
// and g_line_tracker get the logical line's location together, except
// during macro expansion, while a string awaits concatenation, on a
// synthetic -preinclude line and at final EOF. Text output marks
// a return to the including file except while preincludes occupy
// line zero.
int SHC_CDECL read_logical_line(void);

// Skip leading blanks and comments on the next line. A block comment
// can continue from an include into its parent. Return 1 at a directive
// with g_line_ptr and g_lex_ptr past '#', 0 with both on the first byte
// left, or -1 at final EOF. On the main file a pending -preinclude
// can return 1 before any read. Otherwise comment mode skips nothing.
//
// The first inline assembly scan starts at g_lex_ptr without a read.
// In comment mode the original leaves the result unset. The native
// build returns 0. The scan passes over assembly up to a comment,
// newline, '}' or "%>". Either closing brace leaves g_inlasm_end_ptr on
// its first byte.
//
// Lines passed over go to the assembly capture and, outside a macro
// expansion, to the expansion listing when enabled. Through R28 a line
// that goes to the listing doesn't go to the preprocessed text. From R31
// on it goes to both. In the preprocessed text an assembly line keeps its
// text, and any other line leaves only its newline. Outside assembly a
// block comment discards the partial line and a line comment finishes
// it.
int SHC_CDECL refill_input_line(void);

// Free the chain from node through its end. The last physical line's
// numbers become the file's current source and listing numbers. Pass
// the first allocated node. The embedded head stays in place.
void SHC_CDECL free_line_nodes(shcprep_line_node *node);

// Return the physical line number at pos in the current input line. A
// macro rescan can pass a pos in another allocation.
unsigned short SHC_CDECL get_src_line_num(const char *pos);

// Return the listing number of the physical line containing pos. pos
// can lie in another allocation, as for get_src_line_num.
int SHC_CDECL get_list_line_num(const char *pos);

// Return the one-based byte column of tok_end - tok_len on its physical
// line. Each recorded trigraph before that byte on that line counts as
// three bytes.
short SHC_CDECL get_src_col_attr(const char *tok_end, int tok_len);

// A space in trig terminates the table of third bytes and replacements.
typedef struct shcprep_trigraph {
    char trig;
    char repl;
} shcprep_trigraph;

typedef struct shcprep_trigraph_node {
    struct shcprep_trigraph_node *next;
    struct shcprep_trigraph_node *prev;
    // Columns start at 1 in the logical line after replacement.
    short col;
} shcprep_trigraph_node;

extern shcprep_trigraph g_trigraph_table[10];
extern shcprep_trigraph_node *g_trigraph_list;

// Replace trigraphs from p to the end of g_input_line_buf's text.
// Each replacement shortens g_cur_line_len by two, moves *end back two
// bytes and adds two to *room. Only debug or cross-reference output
// needs the list of columns. A backslash at a splice leaves no entry.
// Failure to allocate an entry ends the run with SHC_STAGE_STATUS_FATAL.
void SHC_CDECL replace_trigraphs_in_line(char *p, char **end,
                                         int *room);

// Free node and all following entries. node must be nonnull.
void SHC_CDECL free_trigraph_nodes(shcprep_trigraph_node *node);

// The line ends in a backslash byte and a newline. Return 0 if that
// byte completes a Shift JIS character and 1 if the line splices.
// In EUC-JP every such line splices.
unsigned char SHC_CDECL check_sjis_line_splice(void);

// Return 0 for ASCII. A high bit gives 0x80 in Shift JIS and 1 in
// EUC-JP, even for a byte that forms a character on its own.
int SHC_CDECL is_mb_lead_char(char ch);

// SHCPREP counts 0xa0 with the single-byte katakana in Shift JIS.
#define SHCPREP_SJIS_SINGLE_MIN 0xa0
#define SHCPREP_SJIS_SINGLE_MAX 0xdf

// Return the byte count for a character starting with byte ch.
// ASCII and Shift JIS 0xa0 to 0xdf take one byte, EUC-JP 0x8f
// takes three and the rest take two.
int SHC_CDECL get_mb_char_bytes(char ch);

// Copy one character from src to dst. Append no NUL.
// Both buffers must hold at least the byte count returned by
// get_mb_char_bytes for the first byte of src.
void SHC_CDECL copy_mb_char(char *dst, const char *src);

// Return the listing width at p. One column covers EUC-JP 0x8e pairs
// and Shift JIS 0xa0 to 0xdf, 0x8540 to 0x85fc and 0x8640 to 0x869e.
// All other inputs, including ASCII, give two columns.
int SHC_CDECL get_mb_char_columns(const char *p);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprep_reopen_entry) == 0x0c &&
                      sizeof(shcprep_line_node) == 0x10 &&
                      SHC_OFFSETOF(shcprep_line_node, line_no) == 0x08 &&
                      SHC_OFFSETOF(shcprep_line_node, list_no) == 0x0c &&
                      sizeof(shcprep_trigraph) == 2 &&
                      sizeof(shcprep_trigraph_node) == 0x0c,
                  shcprep_source_layouts);
#endif

#endif // SHCPREP_SOURCE_H
