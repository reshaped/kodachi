// The linker's run from its arguments to its exit (driver/main.c): the links
// it reads and makes, the writer it picks for each, the date it stamps and
// the LOG file.
#ifndef LNK_DRIVER_H
#define LNK_DRIVER_H

#include "lnk_crt.h"
#include "lnk_types.h"

// HLNK_TMP, which names the directory for staged files, and their
// extension.
extern const char g_temp_env[], g_temp_ext[];

// The staged file's name, which temp_basename writes.
extern char g_temp_name[];

// The final line printed by fatal_exit.
extern const char g_abort_message[];

// The writer select_debug_format chose from the format and debug switches,
// or 0 if none fits. Each code names what run_linker writes: a SYSROF object
// (ROF), an absolute object and its debug file (ROF_PAIR), an ELF file, or a
// SYSROF+ file. An _INDEX code also writes an .RCT index beside it, and a
// _SIDECAR code a .CTR sidecar. A code ending _1 or _2 writes as its plain
// twin does. It differs only in the object formats that chose it.
extern int g_debug_format;
#define LNK_WRITE_ROF_INDEX 1 // With the inputs' dependencies.
#define LNK_WRITE_ROF_DEBUG 2 // With the inputs' debug records.
#define LNK_WRITE_ROF 3       // With debug records only under DEBUG.
#define LNK_WRITE_ROF_PAIR 4
#define LNK_WRITE_ROF_PAIR_2 5
#define LNK_WRITE_ELF_SIDECAR 6
#define LNK_WRITE_ELF 7
#define LNK_WRITE_DEBUG_ELF 8
#define LNK_WRITE_DEBUG_ELF_2 9
#define LNK_WRITE_SYSROFPLUS_SIDECAR 10
#define LNK_WRITE_SYSROFPLUS 11
#define LNK_WRITE_ROF_DEBUG_1 12
#define LNK_WRITE_ROF_DEBUG_INDEX 13 // With debug records.
// As LNK_WRITE_ROF_INDEX and LNK_WRITE_ROF_DEBUG_INDEX together.
#define LNK_WRITE_ROF_MIXED_INDEX 14
#define LNK_WRITE_ROF_BARE 15 // With none, even under DEBUG.

// The C library's static localtime result, as set_link_date took it. It
// holds that time only until the next stock_localtime call, such as
// output_fsymbol's.
extern lnk_time *g_link_time;

// The decimal digits date_field writes.
extern const char g_date_digits[];

// g_debug_modes gives the debug mode by g_enable_sdebug, 0 or 1, and then by
// g_debug, which has DEBUG_SETTINGS values: 0, LNK_OPTION_ON and
// LNK_OPTION_OFF. g_debug_tables gives the writer by FORM=R or not, then by the
// object formats seen, then by output format and debug mode. In a row of
// g_debug_tables, each output format takes DEBUG_MODES cells, one for each
// mode. select_debug_format reads both.
#define DEBUG_SETTINGS 3
#define DEBUG_MODES 3
extern const int g_debug_modes[2][DEBUG_SETTINGS];
extern const int g_debug_tables[2][7][10];

// The LOG file: 0 until write_log opens it, and LNK_LOG_FAILED if that
// failed.
extern lnk_stream *g_log_stream;
#define LNK_LOG_FAILED ((lnk_stream *)-1)

// The banner's four lines, which the linker prints as it starts and
// write_log writes again, each through the format g_log_text. The LOG file
// opens in g_log_mode. close_log writes g_log_done or g_log_abort, then the
// exit status through g_log_status.
extern const char g_log_text[], g_log_mode[], g_log_version[],
    g_log_copyright[];
extern const char g_log_systems[], g_log_license[], g_log_abort[], g_log_done[],
    g_log_status[];

// What run_linker prints after its last link, and the text of the program
// error it reports for a writer it doesn't know.
extern const char g_completed_message[], g_format_error[];

// Each table's descriptor and its layout, by table number.
extern lnk_table g_tables[];
extern lnk_layout g_layout[];

// Each table's growth unit and record size, which initialize_tables copies
// into g_layout. A slot no code uses holds -1 in both.
extern const int g_table_quantum[], g_table_stride[];

// The string table's previous allocation, kept through one growth because
// the text being stored can point into it.
extern unsigned char *g_saved_strings;

// Choose g_debug_format by FORM, the format and debug switches, and the
// object formats seen. Return 0, or -1 if no writer fits, as when no object
// format was seen.
short SHC_CDECL select_debug_format(void);

// Read commands and link, again after each END, until EXIT. It ends in
// exit_linker and never returns.
void SHC_CDECL run_linker(int argc, const char **argv);

// Stamp g_linker_date with the local time as YYMMDDhhmmss.
void SHC_CDECL set_link_date(void);

// Write the low width decimal digits of value at p, without a terminator.
void SHC_CDECL date_field(int value, char *p, int width);

// Finish any PRINT listing, print g_abort_message, and exit through
// exit_linker as an abort.
void SHC_CDECL fatal_exit(void);

// Write g_subcommand_table's lines to the LOG file. The first call opens it.
// That call first writes the banner and the messages of g_invocation_table
// after its command line. Return 0, or 1 if the file does not open. That
// failure reports LNK_CANNOT_OPEN, sets g_abort_requested and leaves
// g_log_stream LNK_LOG_FAILED. A later call takes LNK_LOG_FAILED for an open
// stream and writes g_subcommand_table's lines through it, in the originals and
// the native build alike.
short SHC_CDECL write_log(void);

// Write the completion or abort line and the exit status, and close the LOG
// file. The file must be open. A failed write reports LNK_CANNOT_WRITE and a
// failed close LNK_CANNOT_CLOSE, and either sets g_abort_requested.
void SHC_CDECL close_log(short aborted);

// Exit with g_abort_requested as the process's exit code. The parameter
// status is nonzero for a link that aborts, and 0 for one that completes.
// With LOG given, an abort writes the log through write_log, then closes it
// with the abort line. A completion closes it with the completion line. A log
// whose open failed is left alone.
void SHC_CDECL exit_linker(short status);

#endif // LNK_DRIVER_H
