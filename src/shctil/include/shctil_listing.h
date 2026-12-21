// The listing file's page title (platform/title.c) and its trailer: the
// statistics pages and the command parameters (diag/stats_trailer.c).
#ifndef SHCTIL_LISTING_H
#define SHCTIL_LISTING_H

#include "shctil_crt.h"

// The listing, the request's list_path, open to append while
// emit_listing_trailer runs.
extern shc_file *g_listing_fp;

// Add the trailer to the listing and move the listing to its final name
// through finalize_listing_file. The trailer is the statistics pages, if
// the request's list_flags has SHC_LIST_STATISTICS, and then the command
// parameters. A failed open or close reports its message, which ends the
// run.
void SHC_CDECL emit_listing_trailer(void);

// The titles of the C compiler and, before R31, of the C++ compiler.
extern char *g_c_title_str;
#if SHC_RELEASE < 5031
extern char *g_cpp_title_str;
#endif
// "  ", between a title's time and its page. The fatal messages start with
// it too.
extern char g_str_two_spaces[];
// "PAGE ". format_listing_title adds the spaces that right-align the page
// number, and cuts them off again.
extern char g_page_label_buf[];
// format_page_number's digits and their count.
extern char g_page_num_buf[];
extern short g_page_num_len;

// Write a page's title line into buf and return its length without the
// newline. The line is the compiler's title, the request's timestamp, two
// spaces, "PAGE " and page_no at the right of four columns. Spaces pad the
// title to the request's list_width less the 31 columns that follow it, or
// to 97 columns for a list_width of 0. Before R31, a request with a C++
// block gets the C++ compiler's title. A negative page_no reports
// SHC_MSG_TITLE_FAILED, which ends the run. The request is g_cmn_info's.
short SHC_CDECL format_listing_title(char *buf, short page_no);

// Write val in decimal into g_page_num_buf, with a '-' before a negative
// one, and return the count of characters, which g_page_num_len gets too.
// A count of SHCTIL_PAGE_NUM_LIMIT or more returns -1, and no int has that
// many.
#define SHCTIL_PAGE_NUM_LIMIT 19
short SHC_CDECL format_page_number(int val);

// A row of the statistics pages. A row's line is label, then value at the
// right of the columns through value_col. A section's row puts mid and
// suffix between them.
typedef struct shctil_stats_row {
    char *label;
    // "): " after a section's name, or null.
    char *suffix;
    // Nothing reads it. A section's name starts in column 19, counted
    // from 1.
    short mid_col;
    // The line's width through value, or 0 for no padding.
    short value_col;
    // A section's name, or the line a fatal error takes the row for.
    char *mid;
    // A count in decimal or a size in hex, or null.
    char *value;
} shctil_stats_row;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shctil_stats_row) == 0x14 &&
                      SHC_OFFSETOF(shctil_stats_row, value_col) == 0x0a &&
                      SHC_OFFSETOF(shctil_stats_row, mid) == 0x0c &&
                      SHC_OFFSETOF(shctil_stats_row, value) == 0x10,
                  shctil_stats_row_layout);
#endif

// The rows, and those emit_listing_statistics picks out. Most of the
// others are headings and blank lines.
#define SHCTIL_STATS_ROW_COUNT 35
#define SHCTIL_STAT_ROW_INFO 9
#define SHCTIL_STAT_ROW_FATAL 10
#define SHCTIL_STAT_ROW_SOURCE_LINES 15
#define SHCTIL_STAT_ROW_PROGRAM 21
#define SHCTIL_STAT_ROW_CONST 22
#define SHCTIL_STAT_ROW_DATA 23
#define SHCTIL_STAT_ROW_BSS 24
#define SHCTIL_STAT_ROW_TOTAL_SIZE 26
#define SHCTIL_STAT_ROW_SYMBOLS 34
extern shctil_stats_row g_stats_rows[];

// A row's line, and what is left of a line cut at list_width.
extern char g_stat_line_buf[];
extern char g_stat_wrap_buf[];
// What the rows print: the request's counts in decimal, a section's name,
// its size in hex and the total size in hex.
extern char g_stat_err_buf[];
extern char g_stat_warn_buf[];
extern char g_stat_info_buf[];
extern char g_stat_lines_buf[];
extern char g_stat_secname_buf[];
extern char g_stat_secsize_buf[];
extern char g_stat_totalsize_buf[];
extern char g_stat_extref_buf[];
extern char g_stat_extdef_buf[];
extern char g_stat_intext_buf[];
// The bytes emit_listing_statistics clears of a line, a count, a section's
// name and a size. Each buffer is at least that long.
#define SHCTIL_STAT_LINE_CLEARED 140
#define SHCTIL_STAT_COUNT_CLEARED 12
#define SHCTIL_STAT_SECNAME_CLEARED 32
#define SHCTIL_STAT_SIZE_CLEARED 10
// " Byte(s)\n" after a size, and the names of the two sections that hold
// the data GBR reaches, "$G0" and "$G1".
extern char g_str_bytes_nl[];
extern char g_str_sec_g0[];
extern char g_str_sec_g1[];
// The indexes of a section's program, constant, data and BSS sizes in
// shc_cmn_section's sizes.
#define SHCTIL_SIZE_PROGRAM 0
#define SHCTIL_SIZE_CONST 1
#define SHCTIL_SIZE_DATA 2
#define SHCTIL_SIZE_BSS 3

// Write the statistics pages to g_listing_fp. They count the request's
// errors and warnings, and its information messages with message_all. They
// give the source lines compiled, each section's program, constant, data
// and BSS sizes, the total size, and the counts of external references,
// external definitions and all symbols. The program, constant and BSS
// sizes pass over a "$G0" section and those that follow it for GBR. The
// data sizes pass over each such section that holds no data. Once
// g_error_reported is 1, the pages end at the source lines. Once
// g_fatal_reported is 1, a fatal error follows the counts.
//
// Each page holds the request's list_length lines, the first its title,
// and blank lines fill out the last page. A list_length of 0 makes one
// page with no fill. A list_length of 1 holds the title alone, so the
// pages go on until format_listing_title refuses the page number. A line
// longer than list_width is written in two pieces. They count as two lines
// of the page, and no line break parts them. Where the last row's first
// piece ends a page, its second starts one more page, which has no title.
// A failed write reports SHC_MSG_WRITE_FAILED, which ends the run.
// g_til_info holds the request and must not be null.
void SHC_CDECL emit_listing_statistics(void);

// The command header and two blank lines.
extern char g_str_cmd_param_hdr[];
// The user's arguments joined, and the line of them being written.
// emit_command_parameters clears SHCTIL_CMD_CLEARED bytes of each.
extern char g_cmd_full_buf[];
extern char g_cmd_line_buf[];
#define SHCTIL_CMD_CLEARED 260
// "". emit_command_parameters appends it to its last line.
extern char g_str_empty[];

// Write the command parameters to g_listing_fp: the heading, then the
// driver's space and the user's arguments, g_saved_argv from
// SHC_FIRST_COMMAND_ARG on, with a space after each. A list_width that isn't 0
// breaks them into lines of that many bytes. Nothing holds the joined arguments
// to g_cmd_full_buf. A failed write reports SHC_MSG_WRITE_FAILED, which ends
// the run.
void SHC_CDECL emit_command_parameters(void);

#endif // SHCTIL_LISTING_H
