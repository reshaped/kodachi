// The source: the stack of what lines come from (source/stack.c), the
// statement's token reader (source/tokens.c), the lines an expansion
// makes, kept for the second pass (source/cache.c), the files' readers in
// each pass (source/files.c, source/streams.c), their character codes
// (source/kanji.c, source/convert.c), the names .DEFINE replaces
// (source/defines.c, source/aifdef.c, source/define_table.c), the tree
// of the files read and their names (source/tree.c, source/names.c), and
// .INCLUDE (source/include.c).
//
// A line comes from a file, from a macro call's body, or from the body of
// an .AREPEAT or an .AWHILE. The reader hands a statement out a token at a
// time: its first field, then its operands, across the '+' lines that
// continue it.
#ifndef ASMSH_SOURCE_H
#define ASMSH_SOURCE_H

#include "asmsh_types.h"

// The line being read, SOURCE_LINE_BYTES and a terminator. An expansion
// puts 0xff at its last byte while it writes the line, to stop at.
#define SOURCE_LINE_BYTES 256
extern char g_source_text[SOURCE_LINE_BYTES + 1];

// 1 while the line being read came from a macro call or an iteration, and
// 0 for a line of a file.
extern unsigned char g_from_expansion;

// What a source is. Nothing pushes SOURCE_UNUSED, and a reader that meets
// it reports ASMSH_INTERNAL_ERROR_980. SOURCE_NONE is the kind once the
// last source is popped.
#define SOURCE_NONE (-1)
#define SOURCE_FILE 0
#define SOURCE_MACRO 1
#define SOURCE_UNUSED 2
#define SOURCE_ITERATION 3

// A source on the stack. context is a macro call's asmsh_macro_call or an
// iteration's asmsh_iteration, and NULL for a file. While held is 1, the
// source keeps a line that the reader took too soon: held_text is the line
// as it was read, held_expanded its g_from_expansion, and codes the
// mark_count messages reported for it, which are reported again when the
// line is handed out. ended is 1 once the primary input has ended. Nothing
// reads field_00 and field_18.
typedef struct asmsh_source {
    unsigned char field_00[16];
    void *context;
    struct asmsh_source *parent;
    unsigned int field_18;
    short kind;
    char held;
    char held_text[SOURCE_LINE_BYTES + 1];
    char mark_count;
    short codes[MARK_LIMIT];
    short ended;
    unsigned char held_expanded;
} asmsh_source;
ASMSH_RECORD_SIZE(asmsh_source, 356);

// The source on top of the stack and its kind. g_file_context takes a
// file's context when a pop returns to one, which is always NULL, and is
// never read.
extern asmsh_source *g_source;
extern short g_source_kind;
extern void *g_file_context;

// 1 while the nearest source below the top one is a macro call, with any
// iterations between passed over. An iteration's lines then expand the
// variables they name.
extern short g_iteration_in_macro;

// 1 once finish_sources has run. g_open_groups is never written, so the
// report that tests it can't be made.
extern int g_sources_finished, g_open_groups;

// Push a source of kind and return 0. A macro call's context is the
// current call and an iteration's the current iteration, which the caller
// has set. A macro call leaves no current iteration, an iteration no
// current call, and a file neither. A full pool reports
// ASMSH_MEMORY_OVERFLOW_906.
int SHC_CDECL push_source(short kind);

// Pop the source on top. A macro call's context is released. The source
// below becomes current, and its context the current call or iteration.
// With none below, the kind is SOURCE_NONE and finish_sources runs. An
// iteration is not released here: its caller has done that.
void SHC_CDECL pop_source(void);

// Report what is still open at the program's end, once: a macro call as
// ASMSH_ILLEGAL_END_POSITION_621, an include file as
// ASMSH_ILLEGAL_END_POSITION_663, and a conditional as
// ASMSH_ILLEGAL_END_POSITION_662, or _664 in a branch that is skipped.
void SHC_CDECL finish_sources(void);

// Set g_iteration_in_macro for the stack as it stands.
void SHC_CDECL check_nested_source(void);

// read_statement_token's modes: begin a statement and read its first
// field, read the next field, read the next operand, see whether anything
// but a comment is left on the line, and pass over the line's rest.
#define READ_STATEMENT 1
#define READ_FIELD 2
#define READ_OPERAND 3
#define READ_REST 4
#define READ_SKIP 5

// What a read found: a token, the statement's end, a line that holds no
// statement, a '+' line where a statement must begin, or text where none
// may be.
#define READ_TOKEN 0
#define READ_END 1
#define READ_EMPTY 2
#define READ_CONTINUATION 3
#define READ_EXTRA 4

// The reader's place in g_source_text, and the token read last: its start,
// its length and the byte that ended it. g_token_started is set once an
// operand has been read. g_token_status is the last read's result, and
// g_token_mode its mode.
extern char *g_token_cursor, *g_token_start, g_token_separator;
extern short g_token_length;
extern char g_token_started, g_token_status;
extern unsigned char g_token_mode;

// Read a token of the statement in mode, a READ_ mode, and return its
// READ_ status. *text, *length and *separator take the token read last. A
// call that reads none gives an earlier call's.
//
// READ_STATEMENT reads a line from the source on top, or takes the line
// that source holds back, and reports that line's held messages again. The
// line has its .DEFINE names replaced and is counted. Its first token is
// scanned unless the line is empty, a comment or a '+' line.
//
// READ_FIELD reads the line's next token, and returns READ_END at the
// line's end or its comment. The statement's first READ_OPERAND does the
// same, so a first operand never lies on a '+' line. Each later one reads as
// read_operand_token does. A blank or a comment left on the line comes back
// as an empty token with its separator. At the line's end the read goes on
// to a '+' line, or returns READ_END.
//
// READ_REST returns READ_EXTRA if anything but a comment is left, and else
// READ_TOKEN. READ_SKIP returns READ_TOKEN. Both leave the reader at the
// line's end.
//
// A source that ends pops itself, and the read goes on in the one below.
// Any other mode reads nothing and returns the status of the read
// before.
int SHC_CDECL read_statement_token(int mode, char **text,
                                   int *length, char *separator);

// Read the statement's next operand token: from the current line if text
// is left on it, and else from the next line if that is a '+' line. A '+'
// line that holds only a comment is passed over. Any other next line ends
// the operands: it is held back on the source on top, with the messages
// reported for it, for READ_STATEMENT to hand out. g_token_status is
// READ_TOKEN or READ_END. A '+' with nothing after it reads an empty
// token.
void SHC_CDECL read_operand_token(void);

// Pass the blanks, control bytes and DEL at the reader's place, and return
// the REST_ of what follows: a comment, text, or the line's end. The reader
// is left there. A '+' that continues the statement, in the line's first
// column, returns REST_CONTINUATION with the reader just past it. In
// READ_STATEMENT every '+' there counts. In any other mode one counts only
// on a line that comes from where the statement began: at the same include
// depth, and from an expansion or not as the statement's first line did.
#define REST_COMMENT 0
#define REST_CONTINUATION 1
#define REST_TEXT 2
#define REST_END 3
int SHC_CDECL classify_line_rest(void);

// Scan the token at the reader's place into g_token_start and its
// companions: with scan_bracket_token for a macro call's operands and
// .MACRO's, and else with scan_quoted_token.
void SHC_CDECL scan_token(void);

// Scan a token. In READ_STATEMENT and READ_FIELD it ends at a blank, a
// control byte or a ';', which is left unread. Otherwise it ends at a
// blank, a ';' or a ',' outside quotes, which is read past, and a blank
// before the line's end counts as the end. scan_bracket_token also keeps
// what lies between '<' and '>' whole, though a '>' in quotes there closes
// its '<'. DEL and the bytes from 0x80 up never end a token.
void SHC_CDECL scan_quoted_token(void);
void SHC_CDECL scan_bracket_token(void);

// The lines of expansions, kept in the first pass for the second to list
// and assemble: the line held until the next comes, the list, and the
// place in it. g_rewind_lines makes the next read start at the list's
// head.
extern unsigned char g_cache_pending, g_rewind_lines;
extern int g_cached_length;
extern char g_cached_text[SOURCE_LINE_BYTES];
extern asmsh_record_node *g_line_head, *g_line_cursor;

// Count a line or take one back. LINE_COUNT counts the line in
// g_source_line, and for a line from an expansion goes on as LINE_KEEP:
// append the line held to the list, and hold g_source_text in its place,
// up to its newline and 255 bytes at most. LINE_TAKE_BACK uncounts the
// line, and drops the line held if this one came from an expansion. A full
// pool reports ASMSH_MEMORY_OVERFLOW_906.
#define LINE_TAKE_BACK 0
#define LINE_COUNT 1
#define LINE_KEEP 2
void SHC_CDECL track_source_line(int action);

// Copy the next kept line into g_source_text, or an empty line once they
// are all read.
void SHC_CDECL next_source_line(void);

// The character code of the source and of the lines the assembler works
// on: EUC, Shift JIS, Shift JIS read as EUC, or EUC read as Shift JIS. The
// byte that ends a macro's or an iteration's body is 127 under CODE_EUC and
// CODE_SJIS_AS_EUC, and 0xfe under the others.
#define CODE_EUC 0
#define CODE_SJIS 1
#define CODE_SJIS_AS_EUC 2
#define CODE_EUC_AS_SJIS 3
extern char g_input_code, g_effective_code;

// The bytes of a line's characters, each read as a plain char. EUC_BYTE is
// either byte of a two-byte EUC character. EUC_KANA leads a half-width kana
// there, and EUC_TRIPLE a character of three bytes. SJIS_KANA is a
// half-width kana in Shift JIS, and SJIS_FIRST and SJIS_SECOND are the two
// bytes of a character.
#define IN_RANGE(c, low, high) ((c) >= (char)(low) && (c) <= (char)(high))
#define EUC_BYTE(c) IN_RANGE(c, 0xa1, 0xfe)
#define EUC_KANA 0x8e
#define EUC_TRIPLE 0x8f
#define SJIS_KANA(c) IN_RANGE(c, 0xa0, 0xdf)
#define SJIS_FIRST(c) (IN_RANGE(c, 0x81, 0x9f) || IN_RANGE(c, 0xe0, 0xef))
#define SJIS_SECOND(c) (IN_RANGE(c, 0x40, 0x7e) || IN_RANGE(c, 0x80, 0xfc))

// The listing's number for the line being read, which counts every line,
// and the line's file and its number there.
extern int g_source_line, g_file_line;
extern short g_file_number;

#if defined(_MSC_VER)
// The state of the line and the statement being read as the originals
// hold it, in one block. Where the originals reach a member from the
// block's address, STATEMENT(name) names it as the block's member, and a
// native build names its own global. A member has the name of the global
// it stands for, in whichever header declares that: the statement's, the
// pass's, the listing's, the object file's or the .DWF file's.
typedef struct asmsh_source_state {
    unsigned char pass, pass_flags, statement_kind;
    char has_label;
    int source_line, statement_lines;
    short file_number, field_0e;
    unsigned char module_stamp[STAMP_BYTES];
    int line_serial;
    short line_file;
    unsigned char from_expansion;
    char line_expanded;
    int file_line, line_number;
    short elf_source_id, statement_level;
} asmsh_source_state;
extern asmsh_source_state g_source_state;
#define STATEMENT(member) g_source_state.member
#else
#define STATEMENT(member) g_##member
#endif

// The primary inputs still to read: a file's name, then the address of
// the next as 4 bytes with the high byte first, or 0. The native build
// keeps a pointer there, in the host's order. The stream of the one being
// read and its line count. g_end_source is the " .END ;" that the second
// pass's reader supplies once the inputs run out.
extern const unsigned char *g_primary_input;
extern FILE *g_primary_stream;
extern int g_primary_line;
extern const unsigned char g_end_source[8];

// The most bytes of an include file's path, before its terminator.
#define PATH_LIMIT 255

// The include files being read: their depth, and for each level its
// stream, its path, its line count, its file number, the including file's
// line, and the count of conditionals open when it began. Only the
// innermost stream is open: an .INCLUDE closes the including file after
// noting its path and its place, and the include's end opens it again
// there. g_include_limit is the depth that can't be passed.
#define INCLUDE_LEVELS 30
extern short g_include_level, g_include_limit;
extern FILE *g_input_streams[INCLUDE_LEVELS];
extern char g_include_paths[INCLUDE_LEVELS][PATH_LIMIT + 1];
extern int g_include_lines[INCLUDE_LEVELS], g_parent_lines[INCLUDE_LEVELS];
extern short g_include_files[INCLUDE_LEVELS], g_include_depths[];
extern char g_saved_paths[INCLUDE_LEVELS][512];
extern long g_saved_positions[INCLUDE_LEVELS];

// An include file the first pass opened, kept for the second pass to open
// in the same order. Nothing sets flags.
typedef struct asmsh_include_entry {
    struct asmsh_include_entry *next;
    short flags, length;
    unsigned char path[PATH_LIMIT + 1];
} asmsh_include_entry;
ASMSH_RECORD_SIZE(asmsh_include_entry, 264);

// g_include_first heads the list of them. g_include_next is the list's last
// in the first pass, and the next to open in the second. g_source_pending is
// 1 once the second pass has met an .INCLUDE, until the line's reader opens
// the file. g_include_pending is 1 once a file has ended, for the line
// entries.
extern asmsh_include_entry *g_include_first, *g_include_next;
extern unsigned char g_source_pending, g_include_pending;

#if defined(_MSC_VER)
// The include files' state as the originals hold it, in one block. Where
// the originals reach a member from the block's address, INCLUDES(name)
// names it as the block's member, and a native build names its own global. A
// member has the name of the global it stands for: -INCLUDE's directories
// and their count are the command line's, and include_directories is each
// level's own directory.
struct asmsh_include_path;
typedef struct asmsh_include_stack {
    short include_level, include_limit;
    FILE *input_streams[INCLUDE_LEVELS];
    char include_paths[INCLUDE_LEVELS][PATH_LIMIT + 1];
    int include_lines[INCLUDE_LEVELS];
    short include_depths[INCLUDE_LEVELS], include_files[INCLUDE_LEVELS];
    char include_directories[INCLUDE_LEVELS][PATH_LIMIT + 1];
    unsigned char source_pending;
    asmsh_include_entry *include_first, *include_next;
    struct asmsh_include_path *include_head, *include_tail;
    short include_count;
    char saved_paths[INCLUDE_LEVELS][512];
    long saved_positions[INCLUDE_LEVELS];
} asmsh_include_stack;
extern asmsh_include_stack g_include_stack;
#define INCLUDES(member) g_include_stack.member
#else
#define INCLUDES(member) g_##member
#endif

// The file name that reports print, and an include's path held until its
// first line is read.
extern char *g_diagnostic_path, g_diagnostic_buffer[PATH_LIMIT + 1];
extern char *g_next_path, g_next_buffer[PATH_LIMIT + 1];
extern int g_path_pending;

#if defined(_MSC_VER)
// g_path_pending and g_next_path as the originals hold them, in one
// block, which PENDING(name) reaches in the same way.
typedef struct asmsh_pending_path {
    int path_pending;
    char *next_path;
} asmsh_pending_path;
extern asmsh_pending_path g_pending_path;
#define PENDING(member) g_pending_path.member
#else
#define PENDING(member) g_##member
#endif

// The longest line the readers keep, before its terminator.
#define SOURCE_LINE_LIMIT (SOURCE_LINE_BYTES - 1)

// Read the first pass's next line from the files into g_source_text.
// Return 0 with a line, and -1 when an include file ends, after returning
// to the file that included it. A primary file that ends gives way to the
// next, and the last to g_first_end_source's " .END ;", which sets
// PASS_INPUT_ENDED. Opening a primary file pushes a source, numbers the file
// and adds it to the object's source files.
//
// A file's end closes the conditionals opened in it. If the statement
// before is still to be listed, the end is held back for a call, which
// returns an empty line. A line of 256 bytes without its newline reports
// ASMSH_SOURCE_STATEMENT_TOO_LONG and is cut to 255. A character beyond
// ASCII that stands outside quotes and comments reports
// ASMSH_ILLEGAL_CHARACTER_CODE, and a byte the code has no place for
// becomes a blank. A file that can't be opened or closed reports
// ASMSH_SOURCE_FILE_INPUT_ERROR.
int SHC_CDECL read_first_pass_line(void);

// Read the second pass's next line into g_source_text, cut at its newline
// or at 255 bytes, and count it. A file's line comes from the files, past
// the ends of files, and has its .DEFINE names replaced. A line that an
// expansion made comes from the kept lines, in the source's code, once
// unwind_includes has run. Each byte the code has no place for becomes a
// blank. Last, the file of an .INCLUDE that mark_source_pending noted is
// opened, so the next call reads from it.
void SHC_CDECL read_second_pass_line(void);

// Read the second pass's next line of the primary input, opening the file
// first if none is open. Return 0 with a line, or with g_end_source once
// the inputs run out, and 1 at a file's end. A file that can't be opened
// or closed reports ASMSH_SOURCE_FILE_INPUT_ERROR, and a missing source
// node ASMSH_INTERNAL_ERROR_990.
int SHC_CDECL read_primary(void);

// Read the second pass's next line of the innermost include file. Return
// 0 with a line, and 1 at the file's end, after returning to the file
// that included it. A failed close reports ASMSH_SOURCE_FILE_INPUT_ERROR.
int SHC_CDECL read_include(void);

// Open the next include file the first pass kept, one level deeper. A
// file that can't be opened reports ASMSH_SOURCE_FILE_INPUT_ERROR. Under a
// .LINE mapping the reports inside the include name the mapping's file
// with the include's own line numbers.
void SHC_CDECL enter_include(void);

// Close the include files opened past the level the statement began at,
// before a kept line is read. A failed close reports
// ASMSH_SOURCE_FILE_INPUT_ERROR.
void SHC_CDECL unwind_includes(void);

// Open path as the include file at the current level and return its
// stream, or NULL. Above level 0 the including file is closed first, with
// its place noted. A place of 0 or a failed close reports
// ASMSH_SOURCE_FILE_INPUT_ERROR.
FILE *SHC_CDECL open_source_stream(const char *path);

// Close stream, the innermost include file, and return fclose's result.
// Above level 1 the file that included it is first opened again at its
// place: a failure reports ASMSH_SOURCE_FILE_INPUT_ERROR.
int SHC_CDECL close_source_stream(FILE *stream);

// Read a line of file into text, converting Shift JIS to EUC, or EUC to
// Shift JIS. Return NULL at the file's end, and else a pointer that only
// a test for NULL may read: in the originals it points at a local that is
// gone. text takes 256 bytes at most. read_sjis_as_euc then writes a
// terminator, and in the originals read_euc_as_sjis leaves text[256] as it
// was. Input whose conversion passes 256 bytes is lost. At the file's end
// the originals still copy what their buffers held into text. In them a last
// line without a newline that ends in a two-byte character gets no
// terminator from read_euc_as_sjis.
char *SHC_CDECL read_sjis_as_euc(char *text, FILE *file);
char *SHC_CDECL read_euc_as_sjis(char *text, FILE *file);

// Check line as EUC, or as Shift JIS, up to its newline, which becomes
// its end, and make each byte the code has no place for a blank. Return 1
// if a character beyond ASCII, a kana among them, stands outside quotes
// and comments, and else 0. A lead byte with a wrong byte after it becomes 2
// blanks, or 3 after 0x8f. A newline among those is blanked too, and the
// scan goes on past it. scan_euc and scan_sjis count the characters in
// quotes too. Nothing calls those two.
short SHC_CDECL scan_euc_code(char *line);
short SHC_CDECL scan_sjis_code(char *line);
short SHC_CDECL scan_euc(char *line);
short SHC_CDECL scan_sjis(char *line);

// Convert the two bytes of a character in place. sjis_to_jis returns 1 for
// a Shift JIS pair, and else 0 with the bytes as they were. sjis_to_euc
// returns 1 for a pair, 2 for a half-width kana, which becomes EUC_KANA and
// the kana, and else 0. euc_to_sjis returns the bytes the character takes in
// Shift JIS: 2 for a pair, 1 for a kana, which it leaves in *lead, and 0 for
// neither. decode_sjis_pair and jis_to_sjis convert without checking, and
// the first returns 1.
int SHC_CDECL sjis_to_jis(int *lead, int *trail);
int SHC_CDECL decode_sjis_pair(int *lead, int *trail);
int SHC_CDECL sjis_to_euc(int *lead, int *trail);
int SHC_CDECL euc_to_sjis(int *lead, int *trail);
void SHC_CDECL jis_to_sjis(int *lead, int *trail);

// Convert g_source_text in place, from EUC to Shift JIS or back, for a
// kept line that the listing shows in the source's code. In the originals
// a line that ends in a two-byte character gets no terminator from
// source_to_sjis, and bytes of the stack follow it.
void SHC_CDECL source_to_sjis(void);
void SHC_CDECL source_to_euc(void);

// A name that .DEFINE or -DEFINE gives a string. name and value share one
// allocation. flags are DEFINE_ flags. pass_next chains the .DEFINE names
// in the order of their statements, and next the names of one length in
// the order of strcmp.
#define DEFINE_OPTION 1
#define DEFINE_REACHED 2
#define DEFINE_SUPERSEDED 4
#define DEFINE_NAME_BYTES 32
typedef struct asmsh_defined_name {
    const char *name;
    const char *value;
    short length;
    unsigned char flags;
    struct asmsh_defined_name *pass_next;
    struct asmsh_defined_name *next;
} asmsh_defined_name;
ASMSH_RECORD_SIZE(asmsh_defined_name, 20);

// The names of one length, and how many.
typedef struct asmsh_defined_bucket {
    int count;
    asmsh_defined_name *first;
} asmsh_defined_bucket;

// The names by their length, and the first bytes that some name has.
// g_define_active is 1 once -DEFINE has given a name, and g_define_reached
// once the pass has reached a .DEFINE: until one of them the lines are
// left alone. g_define_first lists the .DEFINE names in order, and
// g_define_next is the list's last in the first pass and the next name to
// reach in the second. g_define_pending has the second pass reach that
// name once the .DEFINE's line is listed.
extern asmsh_defined_bucket g_defined_buckets[DEFINE_NAME_BYTES + 1];
extern unsigned char g_defined_initial[128];
extern unsigned char g_define_active, g_define_reached, g_define_pending;
extern asmsh_defined_name *g_define_first, *g_define_next;

// Add name with value to the defined names. DEFINE_FROM_OPTION is
// -DEFINE's mode, whose name replaces one given before.
// DEFINE_FROM_DIRECTIVE is .DEFINE's, whose name goes ahead of an earlier
// .DEFINE of it and is dropped if -DEFINE gave it. A failed allocation
// reports ASMSH_MEMORY_OVERFLOW_957. name holds DEFINE_NAME_BYTES at most,
// which nothing checks. A .DEFINE that is dropped still queues its
// directive, so the second pass reaches each later .DEFINE one statement
// early.
#define DEFINE_FROM_DIRECTIVE 0
#define DEFINE_FROM_OPTION 1
void SHC_CDECL insert_define(int mode, const char *name,
                             const char *value);

// Replace the defined names in text with their strings. DEFINES_NEWEST is
// the first pass's mode, which takes the newest .DEFINE of a name.
// DEFINES_REACHED is the second's, which takes one that DEFINE_REACHED
// marks. A name starts at a letter, '_' or '$' that doesn't directly follow
// a digit, and one over DEFINE_NAME_BYTES is never replaced. An .AIFDEF line
// is left alone, and a string put in is not looked at again.
//
// In the first pass a line that grows to 256 bytes reports
// ASMSH_EXPANSION_TOO_LONG_665 and is cut. The originals build the line in
// 520 bytes unchecked, and in the second pass copy it back whole. The native
// build stops at the line's 256 bytes.
#define DEFINES_NEWEST 0
#define DEFINES_REACHED 1
void SHC_CDECL substitute_defines(int mode, char *text);

// Return 1 if text's operation field is .AIFDEF, in either case, alone or
// with a '.' after it, and else 0.
int SHC_CDECL is_aifdef(const char *text);

// Mark the next .DEFINE name DEFINE_REACHED, if g_define_pending is set,
// and clear it.
void SHC_CDECL mark_define_reached(void);

// A .LINE mapping: the line and the file that the lines after it count
// from, and the file's path or NULL.
typedef struct asmsh_line_map {
    unsigned short line, file;
    const char *path;
    struct asmsh_line_map *next, *previous;
} asmsh_line_map;
ASMSH_RECORD_SIZE(asmsh_line_map, 16);

// A file in the tree of the files read: a primary input, or an include
// file under the file that includes it. The first pass builds the tree and
// the second walks it. active is 1 while a child is read. has_map is 1
// once the first pass has met a .LINE in the file, and mapped once the
// second has. first heads the file's mappings, and map is the one in
// force. count, section and offset are the line entries': the mapped
// lines open, and where the first began.
typedef struct asmsh_source_node {
    unsigned char active, has_map, mapped, pad_03;
    struct asmsh_source_node *parent, *child, *current;
    asmsh_line_map *first, *map;
    struct asmsh_source_node *next;
    int count, section;
    asmsh_value offset;
} asmsh_source_node;
ASMSH_RECORD_SIZE(asmsh_source_node, 44);

// The node of the file being read, the first primary input's, and the
// primary input's being read. g_mapping_pending is 1 once the second pass
// has met a .LINE, until advance_mapping takes its mapping.
extern asmsh_source_node *g_source_node, *g_source_tree, *g_source_top;
extern unsigned char g_mapping_pending;

// Move in the tree in the first pass, making the nodes: NODE_PRIMARY to a
// new primary input, NODE_INCLUDE to a new include file of the current
// node, and NODE_PARENT back to the including file. A failed allocation
// reports ASMSH_MEMORY_OVERFLOW_953.
#define NODE_PARENT 0
#define NODE_PRIMARY 1
#define NODE_INCLUDE 2
void SHC_CDECL add_source_node(short mode);

// Move in the tree in the second pass, by the same modes. A node that is
// entered starts with no current child and no mapping in force.
void SHC_CDECL step_source_node(short mode);

// Take the file's next .LINE mapping, if g_mapping_pending is set, and make
// its path, if it has one, the one reports print. Nothing checks that the
// file has a further mapping: a missing one is read through NULL.
void SHC_CDECL advance_mapping(void);

// A file name for a literal pool's reports: a primary input's, an include
// file's under the file that includes it, or a .LINE's.
#define NAME_PRIMARY 1
#define NAME_INCLUDE 2
#define NAME_MAPPED 3
typedef struct asmsh_source_name {
    char path[PATH_LIMIT + 1];
    struct asmsh_source_name *next, *parent;
    char kind;
} asmsh_source_name;
ASMSH_RECORD_SIZE(asmsh_source_name, 268);

// The names in the order they were met, the current one, and the last.
// g_statement_source and g_statement_line are the name and the file line
// of the last statement read from a file, which a literal keeps.
extern asmsh_source_name *g_source_names, *g_source_name;
extern asmsh_source_name *g_source_name_tail;
extern asmsh_source_name *g_statement_source;
extern int g_statement_line;

// Note a file's name as the current one, for the kinds above, and keep
// PATH_LIMIT bytes of it at most. For NAME_END, a file's end, the current
// name goes back to the nearest above it that is not NAME_MAPPED, and stays
// if there is none. A full pool reports ASMSH_MEMORY_OVERFLOW_950.
#define NAME_END 0
void SHC_CDECL track_source_name(int kind, const char *name);

// .INCLUDE "file". Open the file and read from it: push it as a source,
// number it, keep its path for the second pass, add it to the object's
// source files and to the tree, and queue the directive. Inside an include
// file a relative name is looked for beside that file, and elsewhere in the
// working directory, then in the -INCLUDE directories.
//
// With g_include_limit include files open, a further one reports
// ASMSH_INCLUDE_NEST_TOO_DEEP. A missing operand, a name whose last part
// holds a blank, a '-' or a byte from 0x80 up, and a path over PATH_LIMIT
// report ASMSH_INVALID_INCLUDE_FILE. A name without its quotes reports
// ASMSH_SYNTAX_ERROR_IN_OPERAND_653, a file that can't be opened
// ASMSH_CANNOT_OPEN_INCLUDE_FILE, and text after the name
// ASMSH_UNNECESSARY_CHARACTER, though the file is still read. A failed
// allocation reports ASMSH_MEMORY_OVERFLOW_953. The originals copy the name
// into its PATH_LIMIT + 1 bytes unchecked, and the native build reports
// ASMSH_INVALID_INCLUDE_FILE for a longer one.
void SHC_CDECL include_directive(void);

// .INCLUDE in the second pass: have the next line's reader open the
// file.
void SHC_CDECL mark_source_pending(void);

// Keep path as the next include file for the second pass to open. A
// failed allocation reports ASMSH_MEMORY_OVERFLOW_906.
void SHC_CDECL remember_include(const char *path);

// Find the include file name and open it into *stream. A relative name
// inside an include file is taken from the including file's directory.
// A relative name that doesn't open there is tried in each -INCLUDE
// directory in turn. Inside an include file a relative -INCLUDE directory is
// taken from the including file's directory too. If only that makes the path
// too long, the path is tried from the working directory.
//
// Return 0 with name the path that opened, 1 if none did, and 2 for a path
// over PATH_LIMIT, which ends the search. A failed close of the probe
// reports ASMSH_SOURCE_FILE_INPUT_ERROR. A file that opens for the probe and
// then not for reading returns 0 with *stream NULL.
short SHC_CDECL open_include(char *name, FILE **stream);

// Copy name to out, joined to the including file's directory if it is
// relative and an include file is being read. Return 0, or 2 for a path
// over PATH_LIMIT.
short SHC_CDECL resolve_include_path(const char *name, char *out);

// Copy file's directory to target: its path up to its last '\' or ':',
// or nothing.
void SHC_CDECL source_directory(const char *file, char *target);

// Join prefix and name into destination, dropping each ".\" and taking
// each "..\" back out of what precedes it. Return 0, or 1 for a result
// over PATH_LIMIT, which the originals write all the same and the native
// build doesn't. The originals join the two in 512 bytes unchecked, and the
// native build returns 1 for two that don't fit there.
short SHC_CDECL join_include_path(const char *name,
                                  const char *prefix,
                                  char *destination);

// The directory of the file being read at each include depth.
extern char g_include_directories[INCLUDE_LEVELS][PATH_LIMIT + 1];

#endif // ASMSH_SOURCE_H
