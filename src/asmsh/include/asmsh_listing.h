// The listing: what a line shows (listing/events.c) and the packet of it
// between the passes (listing/record.c), the second pass's rows of source
// and object code (listing/rows.c, listing/bytes.c), the messages, lines
// and pages (listing/diagnostics.c, mnemonics.c, print.c, page.c), the
// cross reference and the section list (listing/xref.c), and the
// listing's state and the -EXPAND file (listing/support.c).
//
// The first pass queues a TAG_LISTING packet for each statement, which
// says how many lines it took and what its rows show. The second pass
// reads the lines again, lists them beside the code it writes, and prints
// the statement's messages under them.
#ifndef ASMSH_LISTING_H
#define ASMSH_LISTING_H

#include "asmsh_diagnostic.h"

// What a statement's rows show. ROW_CODE lists its object bytes and
// ROW_ADDRESS its address. ROW_HIDDEN keeps the line out of the listing.
// The first pass also sets ROW_UNREAD, with a label or an address, and
// nothing reads it.
#define ROW_CODE 0x10
#define ROW_ADDRESS 0x20
#define ROW_UNREAD 0x40
#define ROW_HIDDEN 0x80

// What g_row_flags has for a statement that defines a label or moves the
// location, and for one that stores bytes.
#define ROW_LABEL (ROW_ADDRESS | ROW_UNREAD)
#define ROW_DATA (ROW_CODE | ROW_ADDRESS | ROW_UNREAD)
extern unsigned char g_row_flags;

// What a line is, which the options and .LIST can hide: one in a branch
// that a conditional skips, a macro call or a conditional's directive, a
// macro processor's other directive, and a line of an expansion.
// LISTING_UNTESTED goes with a listing kind of 1, and nothing tests it.
#define LISTING_SKIPPED 1
#define LISTING_CALL 2
#define LISTING_DEFINITION 4
#define LISTING_EXPANSION 8
#define LISTING_UNTESTED 0x10
extern char g_listing_flags;

// The three columns before a line's text. In a macro call's lines the first
// is M, and in an include file's it is I, with the include depth in the
// other two. It is C instead inside a conditional that the call or the file
// itself opened. It is C too in an iteration's lines, and inside a
// conditional of the primary file. Otherwise all three are blank, as they
// are in a branch that is skipped.
extern char g_listing_label[3];

// The address a row lists, whether a handler has set it, and the object
// bytes still to list, of those gathered for the statement. At most
// RENDER_KEPT of a statement's are kept.
#define RENDER_BYTES 512
#define RENDER_KEPT 256
extern asmsh_value g_render_address;
extern unsigned char g_render_address_set;
extern int g_render_remaining;
extern char g_render_bytes[RENDER_BYTES];
extern const char *g_render_cursor;

// .LIST's settings, each 0, 1 for on or 2 for off: the listing itself, the
// object code past a statement's first row, the conditionals skipped, the
// macro calls, the definitions and the expansions.
#define LIST_OPTION_LISTING 0
#define LIST_OPTION_CODE 1
#define LIST_OPTION_COND 2
#define LIST_OPTION_CALL 4
#define LIST_OPTION_DEF 5
#define LIST_OPTION_EXP 6
extern unsigned char g_list_settings[7];

// How the macro processor's lines are listed. g_listing_event says what
// the line is. g_listing_pending is set while a line waits to be staged.
// g_listing_kind is the line's kind. g_listing_status holds EXPAND_ flags
// for the -EXPAND file, and g_listing_saved the statement's copy of them.
#define EVENT_NONE 0
#define EVENT_CONDITIONAL 2
#define EVENT_SKIPPING 4
#define EVENT_DIRECTIVE 5
#define EVENT_CALL 6
#define EVENT_CALLED 10
#define EVENT_END_CONDITIONAL 15
#define EVENT_STAGED 20
#define EXPAND_COMMENT 1
#define EXPAND_KEEP_FIELD 2
extern short g_listing_event;
extern int g_listing_pending;
extern short g_listing_kind;
extern unsigned char g_listing_status, g_listing_saved;

// choose_listing_kind's kinds, by the LISTING_ flag a line of each gets:
// none, LISTING_UNTESTED, LISTING_DEFINITION and LISTING_CALL. An expansion
// begins as LISTING_KIND_EXPANSION, and an .INCLUDE's line is of
// LISTING_KIND_INCLUDE. Both count as LISTING_KIND_PLAIN, as any other kind
// would.
#define LISTING_KIND_PLAIN 0
#define LISTING_KIND_UNTESTED 1
#define LISTING_KIND_DEFINITION 2
#define LISTING_KIND_CALL 3
#define LISTING_KIND_EXPANSION 4
#define LISTING_KIND_INCLUDE 5

// The lines the statement took, with its '+' lines.
extern int g_statement_lines;

// A count that prepare_listing clears and each listing packet carries.
// Nothing else sets it or reads it.
extern short g_listing_count;

// A message in a listing packet, with the mnemonics a DSP message names.
typedef struct asmsh_listing_mark {
    short code, first, last;
} asmsh_listing_mark;

// A statement's listing packet: the lines it took, whether they came from
// an expansion, its STATEMENT_ kind, the include depth it began at, its
// ROW_ flags, its LISTING_ flags and label, and its messages.
typedef struct asmsh_listing_record {
    int lines;
    unsigned char expanded, kind;
    short level;
    unsigned char row_flags;
    char flags, label[3];
    short count;
    unsigned char saved;
    char marks;
    asmsh_listing_mark mark[MARK_LIMIT];
} asmsh_listing_record;
ASMSH_RECORD_SIZE(asmsh_listing_record, 200);

// A TAG_MARKS packet: the codes of further messages for the line.
typedef struct asmsh_mark_record {
    char count;
    short codes[MARK_LIMIT];
} asmsh_mark_record;
ASMSH_RECORD_SIZE(asmsh_mark_record, 62);

// Where the two packets are built and read, and whether a listing packet
// is staged, waiting for the statement's further messages.
extern asmsh_listing_record g_listing_record;
extern asmsh_mark_record g_mark_record;
extern unsigned char g_listing_staged;

// g_repeat_listing keeps a statement that was taken back from being
// listed twice. g_eof_listing is 1 once a file's end has prepared the
// last statement's listing, and 2 once that end was held back.
// g_listing_hold has queue_listing_record pass over one call.
extern unsigned char g_repeat_listing, g_eof_listing, g_listing_hold;

// The messages the first pass queued for the statement being listed.
extern asmsh_line_mark g_read_marks[MARK_LIMIT];
extern char g_read_mark_count;

#if defined(_MSC_VER)
// The run's message counts as the originals hold them, in one block.
// Where the originals reach a count from the block's address, MARKS(name)
// names it as the block's member, and a native build names its own
// global.
typedef struct asmsh_mark_state {
    unsigned char has_marks;
    int error_count, warning_count;
    char line_mark_count, read_mark_count;
    unsigned char field_0e[150];
} asmsh_mark_state;
extern asmsh_mark_state g_mark_state;
#define MARKS(member) g_mark_state.member

// The listing's state as the originals hold it, in one block, which
// RENDER(name) reaches in the same way.
typedef struct asmsh_render_state {
    int listing_page;
    short page_row;
    signed char page_kind;
    asmsh_symbol *reference_symbol;
    asmsh_references *reference_block;
    signed char reference_index;
    unsigned char row_flags;
    asmsh_value render_address;
    int render_remaining;
    char render_bytes[RENDER_BYTES];
    const char *render_cursor;
    unsigned char render_address_set;
    char listing_flags, listing_label[3];
    short listing_count;
    unsigned char page_break_pending, listing_saved;
} asmsh_render_state;
extern asmsh_render_state g_render_state;
#define RENDER(member) g_render_state.member
#else
#define MARKS(member) g_##member
#define RENDER(member) g_##member
#endif

// Set what the statement's rows show from where it stands: its flags, its
// label, and g_listing_saved, the copy of g_listing_status. In a branch that
// a conditional skips, the copy is EXPAND_COMMENT. Then drop
// EXPAND_KEEP_FIELD from g_listing_status, and clear g_listing_count.
void SHC_CDECL prepare_listing(void);

// Set g_listing_flags, and nothing else: LISTING_SKIPPED in a branch that a
// conditional skips, the flag of g_listing_kind, and LISTING_EXPANSION
// inside a macro call, an .AREPEAT or an .AWHILE.
void SHC_CDECL set_listing_flags(void);

// Set g_listing_label, and nothing else, from the source on top and the
// conditionals open. With no source left it is blank.
void SHC_CDECL set_listing_label(void);

// Set g_listing_kind to kind, a LISTING_KIND_. For the events whose lines
// the -EXPAND file comments out, add EXPAND_COMMENT to g_listing_status,
// and for a macro call with a label EXPAND_KEEP_FIELD too.
void SHC_CDECL choose_listing_kind(int kind);

// Stage the listing packet of a macro processor's line that is waiting:
// choose its kind by g_listing_event, stage it, and gather its messages.
// Then an event of EVENT_SKIPPING, EVENT_DIRECTIVE, EVENT_CALL or
// EVENT_CONDITIONAL becomes EVENT_STAGED. EVENT_END_CONDITIONAL becomes
// EVENT_NONE before the line is staged. Nothing is staged when no line
// waits, or when the source has ended, which drops the line it holds.
void SHC_CDECL finish_listing_event(void);

// Finish the waiting line as finish_listing_event does, and clear the
// event, the kind and the status.
void SHC_CDECL clear_listing(void);

// Finish the waiting line of a macro directive or a macro call, before the
// next line is read.
void SHC_CDECL finish_source_line(void);

// Move the line's messages into the staged packet, and set their count to
// 0. The packet holds MARK_LIMIT, and the messages past those are dropped.
// finish_line_marks does this only for a line that has messages.
void SHC_CDECL collect_line_marks(void);
void SHC_CDECL finish_line_marks(void);

// Queue the packet that is staged, and stage a new one for the line being
// read, with its messages. A full queue reports
// ASMSH_MEMORY_OVERFLOW_902.
void SHC_CDECL stage_listing_record(void);

// Queue the statement's listing packet: the staged one, or a new one with
// the statement's messages. A statement taken back queues none. With the
// staged packet, the statement's own messages stay for the next.
void SHC_CDECL queue_listing_record(void);

// Queue the line's messages as a TAG_MARKS packet, and clear them.
void SHC_CDECL queue_line_marks(void);

// Read a TAG_LISTING packet back into the statement's state, and its
// messages into g_read_marks, which they replace. The packet's own length
// is read, unchecked.
void SHC_CDECL read_listing_record(void);

// Read a TAG_MARKS packet and add its codes to g_read_marks, up to
// MARK_LIMIT. Only the codes are set: the mnemonics of an earlier
// statement's messages stay.
void SHC_CDECL read_line_marks(void);

// The page: its number, the rows on it, what it lists, and its size. A
// page is full MARGIN_ROWS short of its length.
#define PAGE_SOURCE 1
#define PAGE_SYMBOLS 3
#define PAGE_SECTIONS 4
#define MARGIN_ROWS 3
extern int g_listing_page;
extern short g_page_row, g_page_length, g_page_width;
extern signed char g_page_kind;

// Set once the command line has given the page's length or its width,
// which .FORM then leaves alone.
extern unsigned char g_page_lines_set, g_page_columns_set;

// 1 once .PAGE has asked for a page break after the statement.
extern unsigned char g_page_break_pending;

// .HEADING's title.
extern unsigned char g_title_text[60], g_title_length;

#if defined(_MSC_VER)
// .HEADING's title and .PROGRAM's name as the originals hold them, in one
// block, which their code reaches the name and the lengths from. A member
// has its global's name.
typedef struct asmsh_program_context {
    unsigned char title_text[60], title_length;
    unsigned char program_name[PROGRAM_NAME_BYTES];
    short program_length;
} asmsh_program_context;
extern asmsh_program_context g_program_context;
#endif

// The listing file, the row being built and the page's heading.
extern FILE *g_listing_stream;
extern char *g_listing_path;
extern unsigned char g_listing_buffer_line[512], g_page_buffer[512];

// A row's columns: the listing's line number, the address, the object
// bytes, the line's number in its file, the label and the text. The two
// widths are a line number's digits and an address's.
#define LINE_COLUMN 0
#define ADDRESS_COLUMN 6
#define BYTES_COLUMN 15
#define BYTES_END 31
#define FILE_LINE_COLUMN 32
#define LABEL_COLUMN 38
#define TEXT_COLUMN 42
#define NUMBER_WIDTH 5
#define ADDRESS_WIDTH 8

// Copy length bytes of text into the row from column on.
#define ROW_TEXT(column, text, length)                                         \
    copy_bytes((const unsigned char *)(text),                                  \
               g_listing_buffer_line + (column), length)

// Copy the line's label into the row.
#define COPY_LABEL()                                                           \
    do {                                                                       \
        g_listing_buffer_line[LABEL_COLUMN] = g_listing_label[0];              \
        g_listing_buffer_line[LABEL_COLUMN + 1] = g_listing_label[1];          \
        g_listing_buffer_line[LABEL_COLUMN + 2] = g_listing_label[2];          \
    } while (0)

// "4.0", the version a page's heading states.
extern const char g_assembler_version[];

// Return 1 if the statement's lines are listed, and else 0. A statement
// with messages is always listed while the listing is on. Otherwise
// ROW_HIDDEN, .LIST OFF, NOSOURCE and the option or the .LIST setting for
// what the line is each hide it.
int SHC_CDECL listing_visible(void);

// List a statement in the second pass: its lines, each with a row, then
// rows for the object bytes left, its messages, and a page break if .PAGE
// asked for one. A statement that is hidden still has its lines read, and
// written to the -EXPAND file.
void SHC_CDECL list_statement(void);

// Read the statement's next line and list its row: the listing's line
// number, the address and up to 8 object bytes if the row shows them, the
// line's number in its file, the label and the text.
void SHC_CDECL print_source_line(void);

// List a row of up to 8 more object bytes. A directive's are left out
// under NOSHOW=CODE or .LIST NOCODE.
void SHC_CDECL print_object_row(void);

// Write length object bytes as hex digits at out, and pass over them.
void SHC_CDECL format_object_bytes(unsigned char *out, int length);

// Add length bytes to the object bytes the statement lists, and cut their
// count to RENDER_KEPT. Once that many are held, add none. Nothing checks
// that the bytes fit: an append that passes RENDER_BYTES overruns
// g_render_bytes.
void SHC_CDECL append_render_bytes(const unsigned char *bytes,
                                   int length);

// Copy the line's text to out for a row of width columns. Tabs become
// blanks up to each eighth column, a character is never split, and trailing
// blanks are cut. out is terminated, so it takes width + 1 bytes.
// listing_euc reads the characters as EUC and listing_sjis as Shift JIS, and
// listing_text calls the one for the source's code.
void SHC_CDECL listing_text(unsigned char *out, int width);
void SHC_CDECL listing_euc(unsigned char *out, int width);
void SHC_CDECL listing_sjis(unsigned char *out, int width);

// Print the statement's messages, those the first pass queued and then
// this pass's: each as the file, the line, the code and the message's
// text, with the mnemonics of a DSP message. Each goes to standard output,
// the log and the listing, and counts as an error or, for a code from 700
// to 899, a warning. Of MARK_LIMIT or more, the first MARK_LIMIT - 1 are
// printed, and then ASMSH_TOO_MANY_ERRORS. Every message names the
// statement's line: a mark's own line and column are never read. The marks
// stay, for clear_listing_marks to clear.
void SHC_CDECL print_listing_diagnostics(void);

// Append " (first)" or " (first,last)" after a message at dest, for the
// DSP mnemonics first and last, whose ids the message carries. first of 0
// appends nothing. dest[-1] is the message's terminator, which becomes a
// blank. The search for an id takes the row it stops at, whether that holds
// the id or not. The originals search one row past the table of mnemonics,
// and the native build stops at its last.
void SHC_CDECL append_mnemonics(short first, short last,
                                char *dest);

// Write length words at out as their bytes, the high byte first.
void SHC_CDECL unpack_mnemonic(const int *words, char *out,
                               int length);

// Print text as a row of the listing of kind, a PAGE_ kind, if the
// listing is on. The first row opens the listing file. A new kind, or a
// full page, starts a page first. A text that starts with a form feed
// only starts a page of the source. A failed open or write reports
// ASMSH_LISTING_FILE_OUTPUT_ERROR.
void SHC_CDECL print_listing_line(const char *text, int kind);

// Start a page of kind: its heading with the assembler's version, the
// date and the page number, then the program's name and title or the
// list's name, and a list's column heads. A failed write reports
// ASMSH_LISTING_FILE_OUTPUT_ERROR.
void SHC_CDECL print_listing_page(int kind);

// Write text and a newline to standard output and the log.
void SHC_CDECL write_console_line(const char *text);

// Save the listing's state before a literal pool is written.
// restore_listing_marks puts back g_read_marks, the two counts of marks and
// g_has_marks, and nothing else. g_line_marks is never saved.
// clear_listing_marks clears g_has_marks and the two counts.
void SHC_CDECL save_listing_state(void);
void SHC_CDECL restore_listing_marks(void);
void SHC_CDECL clear_listing_marks(void);
extern asmsh_line_mark g_saved_marks[MARK_LIMIT];

// Where format_references stopped: its symbol, block and place.
extern asmsh_symbol *g_reference_symbol;
extern asmsh_references *g_reference_block;
extern signed char g_reference_index;

// Print the cross reference: every symbol of g_sorted_symbols but the
// literals' and the local labels, each with the lines that name it.
void SHC_CDECL print_symbols(void);

// Print the section list: each section's name, type and size, and the
// base of one that LOCATE placed.
void SHC_CDECL print_sections(void);

// Write symbol's name, section, kind and value at out, and return out
// plus 55. A name over 32 bytes is cut and marked with '*'.
unsigned char *SHC_CDECL format_symbol(asmsh_symbol *symbol,
                                       unsigned char *out);

// Write up to count of the lines that name symbol at out, 6 columns each,
// with '*' after the line that defines it. Return 1 if more remain, for
// the next call to go on from, and else 0.
int SHC_CDECL format_references(asmsh_symbol *symbol,
                                unsigned char *out, int count);

// Write section's row of the section list at out.
void SHC_CDECL format_section(asmsh_section *section,
                              unsigned char *out);

// Copy source to out, 255 bytes at most, and terminate it.
void SHC_CDECL copy_text_255(const char *source, char *out);

// The -EXPAND file: whether it is asked for, its stream, its path and the
// buffer of its name.
extern unsigned char g_expand_enabled;
extern FILE *g_expand_stream;
extern char *g_expand_path, g_expand_name[OPTION_ROOM(PATH_NAME_BYTES)];

// Write g_source_text to the -EXPAND file, which the first call opens. A
// line the macro processor consumed is written as a comment: with a ';'
// before it, or under EXPAND_KEEP_FIELD after its label. A failed open or
// write reports ASMSH_EXPAND_FILE_IO_ERROR.
void SHC_CDECL write_expansion_line(void);

#endif // ASMSH_LISTING_H
