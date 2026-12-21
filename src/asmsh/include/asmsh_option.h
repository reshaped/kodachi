// The command line: its arguments and the files it names
// (option/arguments.c, option/paths.c), the options (option/options.c,
// option/assign.c, option/values.c), the subcommand files and the log
// (option/subcommand.c), and the target CPU (option/cpu.c,
// option/cpu_names.c). The option tables are the standalone program's
// (tables/options.c).
//
// A failure of the command line prints a message, "(0) : " and the number
// 10, 20, 30 or 40, and ends the run with FATAL_STATUS. The option parsers
// return 0 or a failure's number, and parse_arguments picks the message.
#ifndef ASMSH_OPTION_H
#define ASMSH_OPTION_H

#include "asmsh_file.h"

// What an option that can be turned off holds: nothing said, the option,
// or its NO form.
#define SWITCH_UNSET 0
#define SWITCH_ON 1
#define SWITCH_OFF 2

// The switches of the command line: OBJECT, LIST, SOURCE, CROSS_REFERENCE
// and SECTION, and SHOW's items. Nothing reads g_show_reserved.
extern signed char g_object_mode;
extern unsigned char g_list_mode, g_source_mode;
extern unsigned char g_cross_reference, g_section_mode;
extern unsigned char g_show_conditional, g_show_reserved, g_show_calls;
extern unsigned char g_show_definitions, g_show_expansions, g_show_code;

// The same switches as .OUTPUT and .PRINT set them, which hold where the
// command line says nothing. Unset here too, the listing and the debug
// information are off, and the rest are on.
typedef struct asmsh_default_modes {
    unsigned char object, debug, source, cross_reference, listing, section;
} asmsh_default_modes;
extern asmsh_default_modes g_default_modes;

// The debug information: DEBUG, NODEBUG, DEBUG=SYSROF or DEBUG=DWARF.
#define DEBUG_ON 1
#define DEBUG_OFF 2
#define DEBUG_SYSROF 3
#define DEBUG_DWARF 4
extern signed char g_debug_mode;

// ABORT's level: the object file is removed after a warning, or only after
// an error, which is the default.
#define ABORT_WARNING 1
#define ABORT_ERROR 2
extern char g_abort_level;

// 1 under SECRET_OPTION=OBJECT, which keeps the object file whatever the
// run reports.
extern signed char g_keep_object;

// The byte order: ENDIAN's, 0 if the option is absent, the order the data
// is written in, which .ENDIAN sets in the second pass, and the order the
// object file states, which the program's first .ENDIAN can set.
// g_endian_set is 1 once the first pass has met an .ENDIAN.
#define ENDIAN_BIG 1
#define ENDIAN_LITTLE 2
extern signed char g_byte_order;
extern unsigned char g_data_order, g_default_order, g_endian_set;

// ROUND's mode, a ROUND_ code, and DENORMALIZE's, a DENORMALIZE_ code. Each
// is 0 if its option is absent.
extern char g_round_mode, g_denormal_mode;

// OUTCODE's code, an OUTCODE_ one, or 0 if the option is absent, and the
// table that gives g_effective_code by g_input_code and it.
extern char g_outcode;
extern const char g_code_table[][3];

// 1 under PRIVATE, EMULATION and ERRORPATH. The first two offer
// instructions and register names on SH4, and the third prints a report's
// file as a full path.
extern unsigned char g_private_option, g_emulation, g_error_path;

// LINES and COLUMNS.
extern short g_page_lines, g_page_columns;

// The page's size and the listing's switches as the run starts, which
// each pass begins from.
extern short g_default_length, g_default_width;
extern unsigned char g_listing_option, g_page_option, g_title_option;
extern unsigned char g_default_listing, g_default_page, g_default_title;

// 1 once .PROGRAM has named the program.
extern char g_program_set;

// Options that no row of the tables selects: nothing sets these.
extern unsigned char g_width_a_set, g_width_a, g_width_b_set, g_width_b;
extern unsigned char g_option_21;

// The target CPU.
#define CPU_SH1 1
#define CPU_SH2 2
#define CPU_SH3 3
#define CPU_SHDSP 4
#define CPU_SH3E 5
#define CPU_SH4 6
#define CPU_SH2E 7
#define CPU_SH3DSP 8
extern unsigned char g_cpu;

// A CPU's bit in the targets of an instruction or a register's name.
#define CPU_TARGET(cpu) (1 << ((cpu) - 1))

// The CPU that -CPU chose, or 0. g_cpu_settled is 1 once a statement has
// used the CPU, after which .CPU is out of place.
extern unsigned char g_cpu_option, g_cpu_settled;

// Set the target CPU, if cpu is one.
void SHC_CDECL select_cpu(int cpu);

// Find the CPU that name spells, SH1 to SH3DSP, 7000 or 7600, and set
// *cpu. Return 0, or nonzero for a name that is none, with *cpu 0. The
// originals put the name in upper case in place, up to 6 bytes of it,
// which can lie past a short name's terminator. The native build changes
// a copy. A blank before the name defeats the match.
int SHC_CDECL lookup_cpu(int *cpu, char *name);

// Take the CPU from the SHCPU environment variable, unless -CPU chose one
// or the CPU is settled. A value that is no CPU reports
// ASMSH_ILLEGAL_ENVIRONMENT_VARIABLE.
void SHC_CDECL apply_shcpu(void);

// An option's name and its code, with the fewest and the most letters
// that spell it.
typedef struct asmsh_option {
    signed char minimum, maximum;
    char name[20];
    signed char code;
} asmsh_option;
ASMSH_RECORD_SIZE(asmsh_option, 23);

// The options, SHOW's items, and the words DEBUG, ROUND, DENORMALIZE,
// ENDIAN, ABORT and OUTCODE take. compare_name puts a table's names in upper
// case in place.
extern asmsh_option g_options[], g_show_items[];
extern asmsh_option g_debug_options[], g_round_options[];
extern asmsh_option g_denormal_options[];
extern asmsh_option g_endian_options[], g_abort_options[];
extern asmsh_option g_outcode_options[];

// The codes of the words that ROUND, DENORMALIZE and OUTCODE take.
#define ROUND_ZERO 1
#define ROUND_NEAREST 2
#define DENORMALIZE_ON 1
#define DENORMALIZE_OFF 2
#define OUTCODE_EUC 1
#define OUTCODE_SJIS 2

// The options' codes.
#define OPTION_OBJECT 1
#define OPTION_NOOBJECT 2
#define OPTION_LIST 3
#define OPTION_NOLIST 4
#define OPTION_DEBUG 5
#define OPTION_NODEBUG 6
#define OPTION_CROSS_REFERENCE 7
#define OPTION_NOCROSS_REFERENCE 8
#define OPTION_SOURCE 11
#define OPTION_NOSOURCE 12
#define OPTION_SECTION 13
#define OPTION_NOSECTION 14
#define OPTION_SHOW 15
#define OPTION_NOSHOW 16
#define OPTION_LINES 17
#define OPTION_COLUMNS 18
#define OPTION_CPU 23
#define OPTION_INCLUDE 26
#define OPTION_ASSIGNA 27
#define OPTION_ASSIGNC 28
#define OPTION_EUC 29
#define OPTION_SJIS 30
#define OPTION_EXPAND 31
#define OPTION_SECRET 32
#define OPTION_ENDIAN 33
#define OPTION_SUBCOMMAND 34
#define OPTION_LOG 35
#define OPTION_ABORT 36
#define OPTION_DEFINE 37
#define OPTION_AUTO_LITERAL 38
#define OPTION_OUTCODE 39
#define OPTION_ROUND 40
#define OPTION_DENORMALIZE 41
#define OPTION_PRIVATE 42
#define OPTION_EMULATION 43
#define OPTION_ERRORPATH 44
#define OPTION_LITERAL 45

// SHOW's items.
#define SHOW_CONDITIONALS 1
#define SHOW_RESERVED 2
#define SHOW_CALLS 3
#define SHOW_DEFINITIONS 4
#define SHOW_EXPANSIONS 5
#define SHOW_CODE 6

// A place LITERAL names, POOL, BRANCH, JUMP or RETURN, and its bit.
typedef struct asmsh_literal_option {
    char minimum, maximum;
    char name[10];
    unsigned int flag;
} asmsh_literal_option;
extern asmsh_literal_option g_literal_options[];

// The place in the argument being parsed.
extern const char *g_option_cursor;

// The primary inputs, as g_primary_input describes them.
extern char *g_input_files;

// The longest file name an option takes, without its quotes, and the
// longest that an extension of four bytes is added to.
#define PATH_NAME_LIMIT 128
#define PATH_STEM_LIMIT 124

// The command line's messages: no input file, a file that can't be
// opened, an invalid parameter and a failed allocation.
extern const char g_missing_input[], g_open_error[];
extern const char g_invalid_command[], g_memory_error[];

// The banner's lines on standard output, the log's first line, and the year
// that the copyright lines end with. R10's banner states another date than
// R26's.
extern const char g_banner_version[], g_logged_version[], g_banner_copyright[];
extern const char g_banner_company[], g_banner_license[], g_copyright_year[];

// The months' names, as ctime gives them.
extern char *g_months[12];

// Parse the command line: print the banner, take a -WS or a -SUBCOMMAND
// file's lines in, take the LOG options out, queue the input files, run
// each option, and stamp the run with the time. The input files come
// first, in the first argument, with ',' between them. Any failure prints
// its message and ends the run. A blank inside an argument drops the rest
// of that argument without a report.
void SHC_CDECL parse_arguments(int argc, char **argv);

// Read an input file's name at g_option_cursor, take its quotes off, and
// queue it as queue_input_file does. Return 0 or queue_input_file's
// failure, or before that INPUT_REFUSED for a name check_option_path
// refuses, INPUT_UNOPENED for an empty name or one over 131 bytes with its
// quotes, and INPUT_TOO_LONG for one over PATH_NAME_LIMIT bytes without
// them, an empty quoted name, or one quoted at one end only.
#define INPUT_TOO_LONG 1
#define INPUT_UNOPENED 2
#define INPUT_NO_MEMORY 3
#define INPUT_REFUSED 4
int SHC_CDECL parse_input_file(void);

// Add path, of length bytes, to the input files. A path without an
// extension gets ".SRC", written into path. The file must open, and the
// first input sets the output stem. Return 0, INPUT_TOO_LONG for a name
// whose part before the extension is over PATH_STEM_LIMIT bytes,
// INPUT_UNOPENED for a second dot or a file that doesn't open, or
// INPUT_NO_MEMORY for a failed allocation.
int SHC_CDECL queue_input_file(char *path, int length);

// Measure the last part of the path of length bytes at text, which begins
// after its last ':' or '\'. Return its extension's length with the dot in the
// low byte, and the length of its name above it, or PATH_TWO_DOTS for a
// second dot.
#define PATH_TWO_DOTS 0xff00
int SHC_CDECL split_source_path(const char *text, int length);

// Return 1 if the last part of the path at text holds a blank, a '-' or a
// byte from 0x80 up, and else 0. The path ends at a control byte, a '/' or
// a ',', and outside quotes at a blank or a '-' too. Its last part begins at
// its last backslash that isn't the second byte of a Shift JIS character.
// The originals copy the path into 260 bytes unchecked, and the native build
// returns 1 for a path of 260 bytes or more.
short SHC_CDECL check_option_path(const char *text);

// scan_option_arg's modes, by what ends the text. Every mode but SCAN_REST
// ends it at a control byte and at a '/'. SCAN_WORD ends it at a blank, a
// '-' and a '=' too. SCAN_VALUE ends it at a '-' and a ',', and takes blanks
// and tabs. SCAN_ITEM and SCAN_FILE read a name that '"' may quote, and
// leave the quotes in it. SCAN_ITEM ends it at a ',' and SCAN_FILE at a '=',
// even in quotes, and both at a blank and a '-' outside them. SCAN_REST ends
// it at the argument's end alone. No mode ends it at a byte from 0x80 up.
#define SCAN_ITEM 0
#define SCAN_WORD 1
#define SCAN_VALUE 2
#define SCAN_FILE 3
#define SCAN_REST 4

// Copy the text at text to out up to the byte that ends it in mode, in
// upper case if fold is 1. Return its length, or 0 for none and for a
// text over limit plus 1 bytes. out must hold limit plus 2 bytes, which
// some of the originals' buffers don't: OPTION_ROOM sizes those.
int SHC_CDECL scan_option_arg(int mode, const char *text,
                              int limit, char *out,
                              int fold);

// Return the code of the first option, or of SHOW's first item, that the
// length letters at text spell or abbreviate, or 0 for none. text must be in
// upper case, since compare_name folds only the table's name.
int SHC_CDECL find_option(const char *text, int length);
int SHC_CDECL find_show_item(const char *text, int length);

// What dispatch_option and the options' handlers return for a failure, beside
// an option's own code. parse_arguments prints message 20, with the file's
// name, for OBJECT_FILE_FAILED and LISTING_FILE_FAILED, message 40 for
// OPTION_INCLUDE, and message 30 for any other.
#define MALFORMED_OPTION 1
#define UNKNOWN_OPTION 3
#define LINES_REFUSED 4
#define COLUMNS_REFUSED 5
#define WIDTH_REFUSED 6
#define UNKNOWN_SHOW_ITEM 7
#define INCLUDE_PATH_TOO_LONG 8
#define ASSIGNA_REFUSED 9
#define ASSIGNC_REFUSED 10
#define OBJECT_FILE_FAILED 21
#define LISTING_FILE_FAILED 22
#define PATH_REFUSED 30

// Run the option at g_option_cursor, from its '-' or '/' on, and move past
// it. Return 0 or a failure. LINES takes 20 to 255 and COLUMNS 79 to 255.
// OBJECT= and LIST= return PATH_REFUSED for a path that check_option_path
// refuses, and OBJECT_FILE_FAILED or LISTING_FILE_FAILED for any other that
// can't be used. They probe a file that doesn't open for reading by creating
// it and removing it. A SUBCOMMAND here is out of place, and returns
// OPTION_SUBCOMMAND. The other options that take a value have handlers,
// whose results it returns. In the originals an OPTION_LOG returns nothing, and
// a SHOW item over 24 bytes overruns its buffer.
int SHC_CDECL dispatch_option(void);

// The handlers of the options that take a value. Each starts with
// g_option_cursor after the option's name, moves it past the value, and
// returns 0 or a failure. A missing '=' or an empty value is refused as a
// wrong one is, except by DEBUG.

// Take CPU's name, SH1, SH2, SH3, SH4, SH2E, SH3E, SHDSP or SH3DSP, or 7000
// for SH1 and 7600 for SH2: set g_cpu_option and select the CPU. Return
// MALFORMED_OPTION for any other name.
int SHC_CDECL parse_cpu_option(void);

// Give variables the values of ASSIGNA's or ASSIGNC's name=value pairs,
// which a ',' separates. .ASSIGNA and .ASSIGNC leave such a variable alone.
// ASSIGNA's value is a number, kept as decimal text, and ASSIGNC's a string.
// Return ASSIGNA_REFUSED or ASSIGNC_REFUSED for a name that validate_name
// refuses, ASSIGNA_REFUSED for a number that convert_option_number refuses,
// and MALFORMED_OPTION for anything else. The pairs before the one refused
// keep their values.
int SHC_CDECL parse_assigna_option(void);
int SHC_CDECL parse_assignc_option(void);

// Define the names of DEFINE's name=string pairs, which a ',' separates,
// through insert_define. Return MALFORMED_OPTION for a pair it refuses.
int SHC_CDECL parse_define_option(void);

// Add INCLUDE's directories, which a ',' separates, to the include paths, each
// with a '\' after it unless it ends in a '\' or a ':'. Return
// INCLUDE_PATH_TOO_LONG for a name of 255 bytes that needs the '\',
// MALFORMED_OPTION for an empty or a longer name, and OPTION_INCLUDE for a
// failed allocation.
int SHC_CDECL parse_include_option(void);

// Name the -EXPAND file, by default the first input's path with ".EXP" for
// its extension, and turn the object file off. The file is probed by making
// it and removing it, so a file of that name is lost. Return OPTION_EXPAND
// for a name that can't be used, a file that can't be made, or an input. An
// input counts as the file if its absolute path starts with the file's. One
// named without its directory escapes that test where the working
// directory's path has a lower-case letter, and the probe removes it. A path
// that expand_path can't make absolute, or a failed close of the probe, reports
// ASMSH_EXPAND_FILE_IO_ERROR.
int SHC_CDECL parse_expand_option(void);

// Take SECRET_OPTION's OBJECT, spelled whole, and set g_keep_object. Return
// OPTION_SECRET for any other word.
int SHC_CDECL parse_secret_option(void);

// Each of these five finds its word in a table, by the least letters its
// row asks for, and sets a global to the row's code: ENDIAN's word in
// g_endian_options sets g_byte_order, ABORT's in g_abort_options
// g_abort_level, OUTCODE's in g_outcode_options g_outcode, ROUND's in
// g_round_options g_round_mode, and DENORMALIZE's in g_denormal_options
// g_denormal_mode. Each returns its option's code for a word that no row
// has, and leaves the global as it was.
int SHC_CDECL parse_endian_option(void);
int SHC_CDECL parse_abort_option(void);
int SHC_CDECL parse_outcode_option(void);
int SHC_CDECL parse_round_option(void);
int SHC_CDECL parse_denormal_option(void);

// Let literal pools go at the places LITERAL names, POOL, BRANCH, JUMP and
// RETURN, which a ',' separates. The run's first LITERAL replaces the default
// g_literal_options_mask, every place, and each later one adds its places to
// it. Return OPTION_LITERAL for any other word.
int SHC_CDECL parse_literal_option(void);

// Set g_debug_mode: to DEBUG_OFF for NODEBUG, with option OPTION_NODEBUG, to
// DEBUG_ON for DEBUG alone, and for DEBUG= to the code of its word in
// g_debug_options, DEBUG_SYSROF or DEBUG_DWARF. Return OPTION_DEBUG for any
// other word.
int SHC_CDECL parse_debug_option(int option);

// Set g_input_code for EUC or SJIS, by option, OPTION_EUC or OPTION_SJIS.
// Return option if the other one came before it.
#define INPUT_UNSET 1
#define INPUT_EUC 2
#define INPUT_SJIS 3
int SHC_CDECL select_input_code(int option);

// Set g_effective_code from g_input_code and g_outcode.
void SHC_CDECL resolve_outcode(void);

// Return 0 if text is a name of 1 to 32 bytes, 1 for another length, and 2
// for '$' alone or a byte that g_name_flags doesn't allow in its place.
short SHC_CDECL validate_name(const char *text);

// For each byte, whether it can start a name, and whether it can follow the
// name's first byte.
#define STARTS_NAME 1
#define FOLLOWS_NAME 2
extern unsigned char g_name_flags[];

// Return the variable named name, making it if it is new, with an empty
// value and marked fixed. asmsh_macro.h has the variable's type.
struct asmsh_variable *SHC_CDECL bind_option(const char *name);

// Convert the number at text, with its radix prefix if it has one, to
// decimal text at value, which must hold 12 bytes. A number from 2^31 up
// comes out negative, as write_decimal writes it. Return 0, 1 for a number
// over 32 bits, and 2 for no digits or text after them.
short SHC_CDECL convert_option_number(const char *text,
                                      char *value);

// Set *base to the RADIX_ of the prefix at text, B', Q', D' or H', and
// return 2, or return 0 for none.
short SHC_CDECL option_radix(const char *text, short *base);

// Copy the digits of base at text to digits, without leading zeros, and
// return how many bytes of text they took. Zeros alone leave one zero.
short SHC_CDECL scan_option_digits(const char *text, short base,
                                   char *digits);

// Return 1 if digits, in base, pass 32 bits, and else 0.
short SHC_CDECL check_option_range(const char *digits, short base);

// Take the quotes off text if it starts and ends with one, and return its
// new length, or -1 for a quote at one end only. length must be 1 or
// more.
int SHC_CDECL strip_outer_quotes(int length, char *text);

// Make each "" in text one quote, and return the new length, or -1 for a
// quote that stands alone.
int SHC_CDECL collapse_quotes(int length, char *text);

// Write path to out in its absolute form as absolute_path of asmsh_sysrof.h
// does, with its limits and its faults, but return 0, or 1 for an empty path
// or a directory that can't be read.
int SHC_CDECL expand_path(const char *path, char *out);

// A directory that -INCLUDE names, ending in '\' or ':'.
typedef struct asmsh_include_path {
    char path[256];
    struct asmsh_include_path *next;
} asmsh_include_path;

// The directories, in the order of the command line.
extern asmsh_include_path *g_include_head, *g_include_tail;
extern short g_include_count;

// Empty the list of them.
void SHC_CDECL reset_include_paths(void);

// The -WS or -SUBCOMMAND file: its name, and its path and stream, which
// nothing reads.
extern char g_ws_name[PATH_NAME_BYTES], *g_ws_path;
extern FILE *g_ws_stream;
extern const char g_ws_separator[];

// The log file's name and its path.
extern char g_log_filename[OPTION_ROOM(PATH_NAME_BYTES)], *g_log_path;

// What the readers of the -WS, -SUBCOMMAND and -LOG files return for a
// file that can't be opened or made, a malformed option or line, and a
// failed allocation.
#define ARGUMENT_FILE_ERROR 20
#define ARGUMENT_SYNTAX_ERROR 30
#define ARGUMENT_MEMORY_ERROR 40

// Take a -WS=file that is the command line's one argument: read the file,
// and make its lines the argument. A ',' goes before a line unless the line
// is empty or starts with a '-' or a '/', or the argument is still empty.
// Blanks around a line are dropped. A line holds 300 bytes at most, and no
// blank outside quotes. *count and *args take the arguments to parse.
//
// Return -1 if there is no -WS, which sets neither, 0, or a failure:
// ARGUMENT_FILE_ERROR for a name that can't be used or a file that can't be
// opened, ARGUMENT_SYNTAX_ERROR for a malformed option or line, and
// ARGUMENT_MEMORY_ERROR for arguments over 32767 bytes or a failed
// allocation. A failed close reports ASMSH_SUBCOMMAND_FILE_INPUT_ERROR.
int SHC_CDECL parse_ws_option(int argc, char **argv,
                              int *count, char ***args);

// Take a -SUBCOMMAND=file at the end of the last argument, as
// parse_ws_option takes a -WS, but join the file's lines to the argument and
// take their quotes out. *count is argc, or argc less 1 when the option is
// all of the last of two arguments, so that the lines join the first. Return
// 0, or a failure as parse_ws_option does.
//
// In the originals, a file of one line with no newline overruns the
// arguments' allocation by a byte when it joins an argument that is not
// empty. In a file of either option, a byte of 0xff ends the count that
// sizes the allocation, and the lines after it overrun it. The native build
// has room for both.
int SHC_CDECL parse_subcommand(int argc, char **argv,
                               int *count, char ***args);

// Cut every LOG=file out of the arguments, and open the last as the log,
// with the banner as its first lines. Return 0, ARGUMENT_FILE_ERROR for a
// name that can't be used or a file that can't be made, or
// ARGUMENT_SYNTAX_ERROR for a malformed option. Each file is probed by
// creating it and removing it, so a file of that name is lost. A failed
// write or close reports ASMSH_LOG_FILE_OUTPUT_ERROR.
int SHC_CDECL parse_log_option(int argc, char **argv);

// g_object_mode and g_debug_mode as R26's begin_object, finish_object,
// close_object, finish_assembly and emit_diagnostic reach them: they load
// each again at each test, as VC4.0 at /O2 does only for a volatile
// object.
#if SHC_VC4
#define OBJECT_MODE (*(volatile signed char *)&g_object_mode)
#define DEBUG_MODE (*(volatile signed char *)&g_debug_mode)
#else
#define OBJECT_MODE g_object_mode
#define DEBUG_MODE g_debug_mode
#endif

#if !defined(_MSC_VER)
// The originals have two names for each of five objects, and each name's
// readers keep it. A pass begins from LINES and COLUMNS as the page's
// size, and from g_option_21, g_width_b and g_width_a as the listing's
// switches. The native build has the one object for each.
#define g_default_length g_page_lines
#define g_default_width g_page_columns
#define g_default_listing g_option_21
#define g_default_page g_width_b
#define g_default_title g_width_a
#endif

#endif // ASMSH_OPTION_H
