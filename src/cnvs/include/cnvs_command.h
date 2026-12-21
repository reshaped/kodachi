// The command line: its tokens and response file (driver/command.c), its
// options (driver/options.c), its paths (driver/paths.c) and the outputs
// it names (driver/outputs.c).
#ifndef CNVS_COMMAND_H
#define CNVS_COMMAND_H

#include "cnvs_io.h"

// The longest joined command, in bytes.
#define CNVS_COMMAND_LIMIT 4096
// The longest path a command takes, in bytes.
#define CNVS_PATH_LIMIT 128
// The size of a path token's buffer. A scan under a limit of
// CNVS_PATH_LIMIT + 2 stores at most 132 bytes.
#define CNVS_PATH_TOKEN_BYTES 136
// scan_token's limit for an option's name. It admits 11 bytes, the
// blanks before the name included.
#define CNVS_OPTION_SCAN_LIMIT 10

// The joined command, argv[0] first.
extern char g_command_line[CNVS_COMMAND_LIMIT + 1];
// The parser's place in g_command_line. An option's apply starts just
// after its name. It leaves the cursor at the delimiter after its value.
extern const char *g_command_cursor;
// What find_option made of the option that starts the command: its
// index, or -1. parse_command sets it to 0 first, which is also S9's
// index. Nothing but expand_response reads it.
extern int g_response_option_index;
// Set by -LOG.
extern unsigned char g_log_requested;
// The space that joins a response file's lines, and the file's fopen
// mode.
extern const char g_response_separator[];
extern const char g_response_mode[];

// Join argv, expand a response file at the command's start, and parse
// the command. The input comes first, then any outputs, then the
// options. A path after an option, or an option before the input,
// reports CNVS_BAD_COMMAND. With no output named, the output takes the
// input's name with .MOT for its extension. A name whose only dot is its
// first byte, as in "cnvs .abs", names itself as the output. Opening that
// output truncates the input. Return 1 on error.
int SHC_CDECL parse_command(int argc, char **argv);
// Join argv into g_command_line with single spaces, and point
// g_command_cursor just past argv[0] and its space. A lone argv[0], or
// a joined command over CNVS_COMMAND_LIMIT bytes, reports
// CNVS_BAD_COMMAND and returns 1.
int SHC_CDECL join_arguments(unsigned int argc, char **argv);

// Whether byte lies below 0x80. The scanners test it before comparing
// with a space. So a high byte, negative where plain char is signed,
// never ends a token.
#define CNVS_IS_ASCII(byte) ((signed char)(byte) >= 0)

// scan_token's modes, by the bytes that end a token. Every mode but REST
// also ends at a byte below 0x20, though a tab ends no LIST token.
// Between quotes, a field or path keeps spaces and '-'.
// A space, '-', '/', ',' or ':'.
#define CNVS_SCAN_FIELD 0
// A space, '-', '/' or '='.
#define CNVS_SCAN_OPTION 1
// '-', '/' or ','. Spaces stay in. CNVS never passes it.
#define CNVS_SCAN_LIST 2
// A space, '-', '/' or '='. A drive colon stays in.
#define CNVS_SCAN_PATH 3
// Only the end of the text.
#define CNVS_SCAN_REST 4

// Skip leading spaces and tabs in src and put their count in *leading.
// Copy up to mode's delimiter into token, keeping any quotes. Convert
// letters to uppercase if uppercase is 1. Allow limit + 2 bytes for token.
//
// On success, token holds a NUL-terminated string. Return the number of
// bytes consumed, including the skipped spaces and tabs. If a byte remains
// to store after limit + 1 bytes are consumed, return -1. token then holds
// a NUL-terminated prefix.
int SHC_CDECL scan_token(int mode, const char *src,
                         int limit, char *token,
                         int uppercase, int *leading);

// The longest line a response file may hold, without its newline.
#define CNVS_RESPONSE_LINE_LIMIT 300
// The most expand_response lets a response file count. The text after the
// last newline counts as a line, even when empty. Text mode reads a CR LF
// as one newline.
#define CNVS_RESPONSE_BUDGET 1000

// expand_response's results.
// No -WS starts the command.
#define CNVS_NO_RESPONSE 0
// An error, already reported.
#define CNVS_RESPONSE_ERROR 1
// The lines replaced the command.
#define CNVS_RESPONSE_EXPANDED 2

// Expand a response file. Return one of the results above. A command
// that starts with -WS=path takes the file's lines in place of the rest of
// g_command_line. The file is read in text mode, so a 0x1A byte ends it.
// Each line loses its leading and trailing blanks, and one space joins it
// to the text before.
//
// join_arguments leaves g_command_cursor past argv[0]. After expansion,
// the cursor points at the first line. When no line adds text, it points
// past the command's end, into the old command.
//
// A '-' or '/' followed at once by '-', '/', '=' or the command's end
// reports CNVS_BAD_COMMAND. So do a malformed -WS, a line over
// CNVS_RESPONSE_LINE_LIMIT bytes and a line with a blank outside quotes.
//
// The initial character count stops at a 0xFF byte, but the text after it
// still joins the command. A count of 0 reports CNVS_BAD_COMMAND. If the
// count plus one per line exceeds CNVS_RESPONSE_BUDGET, report
// CNVS_OUT_OF_MEMORY. Only the native build bounds the join: it reports
// CNVS_OUT_OF_MEMORY when the command would pass CNVS_COMMAND_LIMIT bytes.
// add_extension reports a path it refuses, and a failed open or close
// reports CNVS_OPEN_ERROR or CNVS_CLOSE_ERROR.
int SHC_CDECL expand_response(int argc, char **argv);

// A prefix of name selects this option if its length in bytes is between
// minimum and maximum, inclusive. apply takes the option's index and
// parses its value at g_command_cursor. It returns 1 on error.
typedef struct cnvs_option {
    unsigned char minimum;
    unsigned char maximum;
    const char *name;
    int(SHC_CDECL *apply)(int index);
} cnvs_option;

// WS's index in g_options.
#define CNVS_OPTION_WS 3
#define CNVS_OPTION_COUNT 4
extern const cnvs_option g_options[CNVS_OPTION_COUNT];

// Return the index of the option that the length bytes at name select,
// or -1. The comparison is exact, so the caller uppercases name.
int SHC_CDECL find_option(const char *name, int length);
// Set g_append_s9. A second -S9 warns CNVS_DUPLICATE_OPTION. Return 0.
int SHC_CDECL option_s9(int index);
// Parse -RECORD's =S1, =S2 or =S3 into g_forced_record_type. The value
// may be lowercase, and up to four blanks may stand between the '=' and
// it. Any other value reports CNVS_BAD_COMMAND and returns 1. A second
// -RECORD warns CNVS_DUPLICATE_OPTION, and the later one wins.
int SHC_CDECL option_record(int index);
// Parse -LOG's =path into g_report.path. Any number of blanks may stand
// before the '='. Other bytes may follow them up to the third byte, the
// blanks counted. Both go unread. A path that starts with one of ",:."
// or holds two dots reports CNVS_BAD_FILENAME. A second -LOG warns
// CNVS_DUPLICATE_OPTION, and the later one wins. Return 1 on error.
int SHC_CDECL option_log(int index);
// Report CNVS_BAD_COMMAND and return 1. Only expand_response takes
// -WS, at the command's start, and parse_command applies options only
// after the input.
int SHC_CDECL option_ws(int index);

// add_extension's kinds, each an index into g_extensions.
#define CNVS_EXT_RESPONSE 1
#define CNVS_EXT_OUTPUT 2
#define CNVS_EXT_INPUT 3
// ".SUB", ".MOT" and ".ABS", after an unused entry 0 of four spaces.
extern const char g_extensions[][5];

// Append g_extensions[kind] to path unless its last component has a dot.
// Components end at a backslash or ':'. The buffer must hold the path
// plus 5 bytes for the extension and its terminator.
// Return 0 on success. Report CNVS_BAD_FILENAME and return 1 if the last
// component has two dots or if a path that needs the extension exceeds
// CNVS_EXTENDABLE_PATH_LIMIT bytes.
int SHC_CDECL add_extension(char *path, int kind);
// Check the input path, length bytes long, and complete it in place.
// Remove its quotes, and append .ABS if it has no extension. The buffer
// must hold the unquoted path plus 5 bytes for the extension and its
// terminator. The file must exist. Copy the result to g_input, and leave
// it in path for the default output's name. Return 0 on success, or report
// the error and return 1.
int SHC_CDECL set_input_path(char *path, int length);
// Check and complete an output path in place as set_input_path does,
// using .MOT instead of .ABS. The output need not exist. If append is 1,
// add a new output first. Refuse a path that starts with ',', ':' or '='.
// Copy the result to g_output. An '=' after the path starts a range at
// g_command_cursor. Its bounds are first,last in hex, or segment:offset
// pairs. Return 0 on success, or report the error and return 1.
int SHC_CDECL set_output_path(char *path, unsigned char append,
                              int length);
// Return 1 if the path token at text is unusable, else 0. The token
// runs to a byte below 0x20 or '/'. Outside quotes, a space or '-' also
// ends it. Its file name follows the last backslash that is no Shift-JIS
// trail byte. The name must hold no byte of 0x80 or above, no space and
// no '-'. The native build also refuses a token of 260 bytes or more,
// which overruns the original's copy.
int SHC_CDECL invalid_path(const char *text);
// Strip the quotes around path's length bytes in place and return the
// new length. A quote at one end only, or a path of just one quote,
// returns -1. A path without quotes keeps its length. The native build
// also returns -1 for a length below 1, where the original reads
// path[-1].
int SHC_CDECL unquote_path(int length, char *path);

// Report CNVS_BAD_COMMAND and return 1 if an output has a segment
// range, which ELF has no use for.
int SHC_CDECL validate_elf_ranges(void);
// Check g_output's range: first must not lie above last, and a segment
// range's offsets must fit 16 bits. Otherwise report CNVS_BAD_RANGE and
// return 1. A segment range compares segments before offsets.
int SHC_CDECL validate_output_range(void);
// Allocate an output with no range, link it after g_output and make it
// g_output. On failure, report CNVS_OUT_OF_MEMORY and return 1.
int SHC_CDECL append_output(void);
// Parse text as hexadecimal (0-9, A-F) into *value. Report
// CNVS_BAD_COMMAND and return 1 for an empty field, an invalid character
// or a detected overflow. The parser checks for a decrease in the
// accumulated value only at the next digit. So "100000000" parses as 0,
// and "1FFFFFFFFF" as 0xFFFFFFFF.
int SHC_CDECL parse_hex_field(const char *text,
                              unsigned int *value);
// Free the outputs after g_first_output and leave g_output NULL.
// Leave g_first_output.next untouched. It stays NULL if no output
// followed g_first_output and dangles otherwise.
void SHC_CDECL free_outputs(void);
// Under -RECORD, report CNVS_ADDRESS_OVERFLOW and return 1 for an
// address range whose start needs a wider address. For a segment range,
// test only the segment base of the last output named (g_output), even for
// a range on an earlier output. A forced S3 takes any start.
int SHC_CDECL prepare_outputs(void);
// Report CNVS_BAD_COMMAND and return 1 for a range the input can't take.
// Otherwise add each segment range's segment bases to its bounds.
int SHC_CDECL prepare_sysrof_ranges(void);

#endif // CNVS_COMMAND_H
