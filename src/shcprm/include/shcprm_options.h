// The command line's options. options/option_scan.c is the lexer, and
// option_match.c holds the matchers that walk the option tables.
// option_values.c holds the tables' actions. option_subcmd.c holds the
// checks and pre_hooks of -subcommand and -ws, and records the subcommand
// files. option_validate.c holds the other value checks. io/request_state.c
// holds the other pre_hooks, which shcprm_request.h declares.
// option_resolve.c settles a pass once its options are read.
// standalone/shcprm_data.c holds the tables.
#ifndef SHCPRM_OPTIONS_H
#define SHCPRM_OPTIONS_H

#include "shcprm_crt.h"

// g_tok.kind, what the last scan read.
#define SHCPRM_TOKEN_END 0       // Nothing: the line is used up.
#define SHCPRM_TOKEN_TEXT 1      // Text, which mode ends.
#define SHCPRM_TOKEN_DELIMITER 2 // One of delim_chars alone.

// g_tok.mode, where the next scan ends a token of text.
#define SHCPRM_SCAN_WORD 1     // At a delimiter other than '/' and '-'.
#define SHCPRM_SCAN_VALUE 2    // As a word does, but past an '=' too.
#define SHCPRM_SCAN_TO_SPACE 3 // At white space. No code selects it.
#define SHCPRM_SCAN_TO_END 4   // At the end of the line.

// The option lexer's state.
typedef struct shcprm_tok_info {
    // The last token read, or null at the end.
    char *cur;
    // cur's length, or 0 at the end.
    int len;
    // cur in lower case, or null at the end.
    char *lower;
    // The token before cur.
    char *prev;
    // The token before prev.
    char *prev2;
    // What the last scan read, an SHCPRM_TOKEN_ value.
    short kind;
    // Where the next scan ends text, an SHCPRM_SCAN_ value.
    short mode;
    // The number a value check read from cur.
    long parsed_num;
    // "/" after white space starts an option.
    char *delim_slash;
    // "-" after white space also starts an option.
    char *delim_dash;
    // The offset in g_cmdline_buf of the first byte after a subcommand
    // file's text, or 0 outside one.
    short subcmd_end_pos;
    // The count of delimiters in delim_chars.
    short delim_count;
    // The delimiters, " /=,()-".
    char delim_chars[8];
    // The count of white-space bytes before cur.
    int leading_spaces;
    // Reads the next token into cur.
    void(SHC_CDECL *advance_fn)(void);
    // cur's offset in g_cmdline_buf.
    short tok_start_pos;
    // Where the next scan starts in g_cmdline_buf. Like the line's other
    // offsets, it wraps past 32767, a length a large subcommand file can give
    // the line. The scan then reads before the buffer.
    short lex_pos;
    // The count of tokens read so far. No code reads it.
    short token_count;
    // 1 once the line is used up.
    short lex_eof;
    // 1 when cur was in double quotes.
    unsigned char was_quoted;
    unsigned char pad_41[3];
} shcprm_tok_info;

// A row's kind, the token it takes. No code tests
// SHCPRM_KIND_DEFINE_VALUE, SHCPRM_KIND_NAME or SHCPRM_KIND_NUMBER.
#define SHCPRM_KIND_DEFINE_VALUE 0 // -define's value.
#define SHCPRM_KIND_KEYWORD 1      // The row's name.
#define SHCPRM_KIND_NAME 2         // A section's or a macro's name.
#define SHCPRM_KIND_PATH 3         // A path.
#define SHCPRM_KIND_INCLUDE_DIR 4  // An -include directory.
#define SHCPRM_KIND_NUMBER 5       // A number.
#define SHCPRM_KIND_REST_OF_LINE 6 // The rest of the line.

// What may follow a row's token, its arg_mode.
#define SHCPRM_ARG_NONE 1     // Nothing.
#define SHCPRM_ARG_REQUIRED 2 // The row's delim, then what the row takes.
#define SHCPRM_ARG_OPTIONAL 3 // The same, or nothing.

// The test parse_and_check_decimal makes of a number, a row's range_kind.
#define SHCPRM_RANGE_EXACT 1    // It is range_min.
#define SHCPRM_RANGE_BETWEEN 2  // It lies from range_min to range_max.
#define SHCPRM_RANGE_OR_EXTRA 3 // It lies there, or is range_extra.

// The level a matcher passes to a row's check and action. A row's kind
// doesn't fix its level: an SHCPRM_KIND_NUMBER row matches at
// SHCPRM_LEVEL_SUBOPTION in -inline=40, and at SHCPRM_LEVEL_VALUE in
// -show=length=40.
#define SHCPRM_LEVEL_OPTION 1    // By match_primary_option.
#define SHCPRM_LEVEL_SUBOPTION 2 // By match_suboption_list.
#define SHCPRM_LEVEL_VALUE 3     // By match_suboption_value.

// What an action does, its kind. No code reads it.
#define SHCPRM_ACTION_NUMBER 1    // Stores the number a check read.
#define SHCPRM_ACTION_VALUE 2     // Stores its fixed_value.
#define SHCPRM_ACTION_LIST_FLAG 3 // Sets or clears a -show keyword's bit.
#define SHCPRM_ACTION_TEXT 4      // Stores the token's text.

// fixed_value in an action that is not an SHCPRM_ACTION_VALUE.
#define SHCPRM_NO_FIXED_VALUE (-1)

// What a row does once it matches.
typedef struct shcprm_opt_action {
    // An SHCPRM_ACTION_ value.
    short kind;
    short reserved_02;
    // The value an SHCPRM_ACTION_VALUE stores.
    short fixed_value;
    // The target's size in bytes.
    short target_size;
    // Called with the action, the matcher's level and the matched row's
    // index.
    void(SHC_CDECL *apply_fn)(const struct shcprm_opt_action *, int, int);
    // The g_opt_ptrs member that points at the target.
    void **target_slot;
} shcprm_opt_action;

// The value a suboption takes after its "=".
typedef struct shcprm_val_opt {
    // An SHCPRM_KIND_ value.
    short kind;
    // SHCPRM_ARG_NONE in every row. No code reads it.
    short arg_mode;
    // A keyword's members, as in shcprm_sub_opt. No value is a keyword, so
    // every row has 0 in these four.
    char *name;
    short min_len;
    short max_len;
    int(SHC_CDECL *char_check_fn)(int);
    // Called with g_tok.cur, the row and the matcher's level. Returns 1
    // when the token passes.
    int(SHC_CDECL *val_check_fn)(const char *, const struct shcprm_val_opt *,
                                 int);
    // The range parse_and_check_decimal holds a number to, an SHCPRM_RANGE_
    // value or 0 for none.
    int range_kind;
    int range_min;
    int range_max;
    int range_extra;
    shcprm_opt_action *action;
} shcprm_val_opt;

// A suboption, what follows an option's "=". Its members through range_extra
// lie where shcprm_val_opt's do, so a value check takes either.
typedef struct shcprm_sub_opt {
    // An SHCPRM_KIND_ value.
    short kind;
    // An SHCPRM_ARG_ value, for the value after delim.
    short arg_mode;
    // A keyword row's keyword.
    char *name;
    // A keyword matches by at least this many bytes.
    short min_len;
    // Bytes past max_len need only pass char_check_fn.
    short max_len;
    int(SHC_CDECL *char_check_fn)(int);
    int(SHC_CDECL *val_check_fn)(const char *, const shcprm_val_opt *, int);
    // As in shcprm_val_opt.
    int range_kind;
    int range_min;
    int range_max;
    int range_extra;
    // The token before a value, "=".
    char *delim;
    // 1 once the row applies. Rows that share it count as one.
    short *seen_flag;
    // The value's table, unless arg_mode is SHCPRM_ARG_NONE.
    shcprm_val_opt *val_table;
    int val_count;
    // Applied at SHCPRM_LEVEL_SUBOPTION with the row's index, unless
    // arg_mode is SHCPRM_ARG_REQUIRED.
    shcprm_opt_action *action;
    // Runs before the row applies.
    void(SHC_CDECL *pre_hook)(void);
} shcprm_sub_opt;

// An option, a row of g_primary_opt_table.
typedef struct shcprm_primary_opt {
    // SHCPRM_KIND_KEYWORD in every row. No code reads it.
    short kind;
    // An SHCPRM_ARG_ value, for the suboptions after delim.
    short arg_mode;
    char *name;
    short min_len;
    short max_len;
    // 1 lets the option take several suboptions with commas between, which
    // parentheses may hold.
    short takes_list;
    short pad_0e;
    int(SHC_CDECL *char_check_fn)(int);
    char *delim;
    // 1 once the row applies. seen_flag[1] is 1 inside parentheses.
    short *seen_flag;
    // The suboptions' table.
    shcprm_sub_opt *sub_table;
    int sub_count;
    // Applied at SHCPRM_LEVEL_OPTION with the row's index, unless arg_mode
    // is SHCPRM_ARG_REQUIRED.
    shcprm_opt_action *action;
    void(SHC_CDECL *pre_hook)(void);
} shcprm_primary_opt;

// The count of g_primary_opt_table's rows.
#if SHC_RELEASE == 5010
#define SHCPRM_PRIMARY_OPT_COUNT 48
#elif SHC_RELEASE < 5031
#define SHCPRM_PRIMARY_OPT_COUNT 52
#elif SHC_RELEASE == 5031 || SHC_RELEASE == 5032
#define SHCPRM_PRIMARY_OPT_COUNT 53
#elif SHC_RELEASE == 5101
#define SHCPRM_PRIMARY_OPT_COUNT 56
#else
#define SHCPRM_PRIMARY_OPT_COUNT 57
#endif

// A subcommand file's path, a node of g_subcmd_stack.
typedef struct shcprm_subcmd_node {
    char *file_path;
    struct shcprm_subcmd_node *next;
} shcprm_subcmd_node;

// The lexer's state, and every option the compiler takes.
extern shcprm_tok_info g_tok;
extern shcprm_primary_opt g_primary_opt_table[];
// Each subcommand file named so far, newest first, even one that would not
// open. No output file may name one. finish_and_exit frees them. R10's
// Windows build keeps no list.
extern shcprm_subcmd_node *g_subcmd_stack;

// Return a new copy of src in lower case. A failed allocation exits.
char *SHC_CDECL dup_lowercase_string(const char *src);

// Read the next token into g_tok.cur. The old cur and prev become prev and
// prev2, and the old prev2 is freed. lower is cur in lower case, and len its
// length. At the end of the line, they are null and 0. The next scan reads a
// word, and parsed_num is 0 again. A token that starts at or past the end of
// a subcommand file's text clears subcmd_end_pos.
void SHC_CDECL advance_lexer_token(void);

// Read the file at path into a new buffer, after one space, with room for
// extra_len bytes of unread command line. Newlines and tabs become spaces.
// A byte 0xFF ends the text, as the file's end does. Return the text's
// length, which counts the space and not the NUL. A file that won't open
// sets *out_buf to null and returns 0. So does a failed close, which leaves
// the buffer allocated.
short SHC_CDECL read_subcommand_file(char **out_buf,
                                     const char *path,
                                     int extra_len);

// Return the next token of g_cmdline_buf, from lex_pos on, in a new
// buffer. The white space before it is skipped, and leading_spaces counts
// it. tok_start_pos is the token's offset, past any opening quote. At the
// end of the line, return null with kind SHCPRM_TOKEN_END and lex_eof 1.
//
// A delimiter alone is an SHCPRM_TOKEN_DELIMITER, except an '=' under
// SHCPRM_SCAN_VALUE. Any other token is SHCPRM_TOKEN_TEXT, and mode says
// where it ends. A value in double quotes ends at its closing quote, which
// the scan skips. Such a value sets was_quoted. From R03 on, a '"' starts
// a value in any mode.
char *SHC_CDECL scan_next_token(void);

// Make tok g_tok's current token. The old cur and prev become prev and
// prev2, and the old prev2 is freed. lower is freed and left null.
void SHC_CDECL push_token_history(char *tok);

// Join prev and cur into a new cur, with len its length, and free both.
// The old prev2 becomes prev, and prev2 is left null. lower still holds the old
// cur in lower case. Nothing changes when prev or cur is null.
void SHC_CDECL concat_prev_and_current_token(void);

// Return the current token's offset in g_cmdline_buf.
short SHC_CDECL get_token_start_offset(void);

// Put the file at path in place of the line's read part, and restart the
// scan at the new line's start. The file's text follows one space, so a
// "/" or "-" at its first byte still starts an option. subcmd_end_pos is the
// offset of the old line's unread tail in the new buffer. Return 1. When
// the file can't be read, keep the line and its positions, clear
// subcmd_end_pos and return 0.
int SHC_CDECL splice_subcommand_file(const char *path);

// "(", ")" and ",", which a suboption list may hold.
extern char g_str_lparen[];
extern char g_str_rparen[];
extern char g_str_comma[];

// Apply each option from the next token on. An option starts with a "/" or
// "-" after white space. g_tok keeps the first token that starts no option.
// Each option adds one to g_prm.parsed_count once its row has applied, so
// the -ws pre_hook sees the count without its own option. The seen flags
// are cleared at the end, so the next call may repeat an option.
void SHC_CDECL parse_option_switches(void);

// Read an option's name and apply the first of table's count rows that it
// names, whatever its case. A name must start with a row's first min_len
// bytes. Up to max_len, the rest must agree with the row's name, or the
// next row is tried. Any bytes after that need only pass char_check_fn. The
// row's pre_hook runs first, then its action, its suboption list after an
// "=", or both. g_tok is left at the token after the option. No match
// reports SHC_MSG_INVALID_PARAM. A row whose seen flag is set already
// reports SHCPRM_MSG_SPECIFIED_TWICE, a warning.
void SHC_CDECL match_primary_option(shcprm_primary_opt *table,
                                    int count);

// Apply the suboptions after an option's "=", from table's count rows.
//
// An SHCPRM_KIND_KEYWORD table takes the first row whose first min_len
// bytes the token has, and holds the token to that row's name as
// match_primary_option does. It tries no later row. Any other table applies
// its first row, once that row's val_check_fn passes the token. Alone in
// its table, an SHCPRM_KIND_PATH or SHCPRM_KIND_INCLUDE_DIR row has its
// token scanned as a value, and an SHCPRM_KIND_REST_OF_LINE row takes the
// rest of the line. A row that takes a value reads it through
// match_suboption_value.
//
// Where parent allows parentheses, commas separate suboptions and
// parentheses may enclose them. A mismatch reports SHC_MSG_INVALID_PARAM,
// and a repeated row reports SHCPRM_MSG_SPECIFIED_TWICE. The rows' seen
// flags are cleared at the end.
void SHC_CDECL match_suboption_list(shcprm_sub_opt *table,
                                    int count,
                                    shcprm_primary_opt *parent);

// Read a suboption's value, check it with table[0]'s val_check_fn and apply
// table[0]'s action. Then read the next token. A missing or rejected value
// reports SHC_MSG_INVALID_PARAM. A keyword table here is internal error
// SHCPRM_MSG_BAD_OPTION_ENTRY.
void SHC_CDECL match_suboption_value(shcprm_val_opt *table,
                                     int count,
                                     shcprm_sub_opt *parent);

// The extensions tried on a source name that has none. The C++ driver
// tries each of g_default_exts first. Before R31 the C driver tries
// g_c_ext (".c"). From R31 on the C driver tries the last entry in
// g_default_exts (".c"), then g_cpp_source_exts. A source whose extension
// is one of g_cpp_source_exts compiles as C++, unless -lang=c.
#if SHC_RELEASE >= 5031
#define SHCPRM_DEFAULT_EXT_COUNT 5
#define SHCPRM_CPP_SOURCE_EXT_COUNT 4
extern char *g_default_exts[SHCPRM_DEFAULT_EXT_COUNT];
extern char *g_cpp_source_exts[SHCPRM_CPP_SOURCE_EXT_COUNT];
#else
#define SHCPRM_DEFAULT_EXT_COUNT 4
extern char *g_default_exts[SHCPRM_DEFAULT_EXT_COUNT];
extern char *g_c_ext;
#endif

// Read the pass's source name from g_tok into the request's src_file, and
// count it in parsed_count. The end of the line reports
// SHCPRM_MSG_SOURCE_NOT_FOUND. A delimiter reports SHC_MSG_INVALID_PARAM,
// and so does a name past SHCPRM_PATH_LIMIT or with no white space before
// it. A quoted name in a subcommand file must pass is_valid_dos_basename.
// Any other name may hold no byte of 0x80 or more, no '-' and no space. A
// name whose file name is empty reports SHC_MSG_INVALID_PARAM.
//
// A name whose file name has an extension must open, or it reports
// SHCPRM_MSG_CANNOT_OPEN_SOURCE. A name without one takes the first of the
// extensions above under which it opens. When none opens, it reports
// SHCPRM_MSG_CANNOT_OPEN_SOURCE too. In R31 to R01 the C++ driver keeps the
// bare name instead, and reports nothing. From R01 on, the name with its
// extension reports SHC_MSG_INVALID_PARAM past SHCPRM_PATH_LIMIT. From R03
// on, -logo prints the banner before SHCPRM_MSG_SOURCE_NOT_FOUND and
// SHCPRM_MSG_CANNOT_OPEN_SOURCE.
void SHC_CDECL parse_source_filename(void);

// The output's extension: ".obj", or ".src" for -code=asmcode.
extern char g_str_dot_obj[];
extern char *g_asm_src_ext;
#if SHC_RELEASE >= 5026
// "double=float", which SHCPRM_MSG_DOUBLE_FLOAT_IGNORED names.
extern char g_str_double_float[];
#endif
#if SHC_RELEASE >= 5031
// "browser", which SHCPRM_MSG_BROWSER_IGNORED names.
extern char g_str_browser[];
#endif
#if SHC_RELEASE >= 5103
// "$", "$G0" and "$G1", the section names check_section_name refuses.
extern char g_str_dollar[];
extern char g_str_dollar_g0[];
extern char g_str_dollar_g1[];
#endif

// Settle what the pass's options leave open, once its source name is read.
// An output without a name takes the source's file name. The output's
// extension replaces the source's. A named output whose file name has no
// dot gets the extension added. The CPU is -cpu's, else SHCPU's, else the
// SH1. A -cpu that differs from SHCPU warns SHCPRM_MSG_SPECIFIED_TWICE.
void SHC_CDECL resolve_output_and_mode_options(void);

// The macros add_default_defines predefines.
extern char g_str_def_sh1[];
extern char g_str_def_sh2[];
extern char g_str_def_sh3[];
extern char g_str_def_sh3e[];
extern char g_str_def_sh4[];
extern char g_str_def_pic[];
extern char g_str_def_lit[];
extern char g_str_def_big[];
extern char g_str_def_flt[];
#if SHC_RELEASE >= 5026
extern char g_str_def_fps[];
extern char g_str_def_fpd[];
extern char g_str_def_don[];
extern char g_str_def_ron[];
extern char g_str_def_ecpp[];
#endif
#if SHC_RELEASE >= 5031
extern char g_str_def_sh2e[];
#endif

// Append the predefined macros to the request's macro list. The first names
// the CPU. Then come _PIC for -pic=1, and _LIT or _BIG for the byte order.
// Outside R10, the SH4 adds _FPS or _FPD for -fpu, _DON for -denormalize=on
// and _RON for -round=nearest. The other CPUs, and every CPU in R10, add
// _FLT for -double=float. Outside R10, -ecpp adds __embeddedcplusplus.
void SHC_CDECL add_default_defines(void);

// "SHCPU", and the values detect_env_shcpu compares it with.
extern char g_str_env_shcpu[];
extern char *g_shcpu_values[];

// Return the CPU that the SHCPU environment variable names, or
// SHCPRM_CPU_UNSET when SHCPU is unset. "SH1" and "7000" name the SH1,
// "SH2", "7600" and "SHDSP" the SH2, and "SH3" and "7700" the SH3. "SH3E"
// and "SH4" name themselves, and from R31 on so does "SH2E". Case matters.
// Any other value reports SHC_MSG_BAD_ENV_VAR. R26 and R28 take any other
// value as the SH4 instead. Their search stops before "SH4", and a search
// that fails ends at that entry.
short SHC_CDECL detect_env_shcpu(void);

// Two masks for each -show keyword, in the keywords' order. The first sets
// the keyword's bit of list_flags, and the second clears it for the
// keyword's negation.
extern unsigned short g_show_bitmasks[];
// "=" and "\\".
extern char g_str_eq[];
extern char g_str_backslash[];

// The most bytes of a source name, of a -preinclude file's name and of a
// path that check_path_length_and_chars checks. Neither -include nor
// -subcommand tests a path's length.
#if SHC_RELEASE >= 5101
#define SHCPRM_PATH_LIMIT 251
#else
#define SHCPRM_PATH_LIMIT 128
#endif

// The most bytes of a -section name that the request keeps.
#define SHCPRM_IDENT_LIMIT 31

// The -show keywords' action. At SHCPRM_LEVEL_SUBOPTION, an even row sets
// its g_show_bitmasks bit in the target, a short, and an odd row clears it.
// At SHCPRM_LEVEL_VALUE it stores g_tok.parsed_num in the target as an int,
// which no row asks of it. Any other level, and a suboption whose
// target_size is not 2, is internal error SHCPRM_MSG_BAD_FLAG_ACTION.
void SHC_CDECL set_or_clear_list_flag(const shcprm_opt_action *spec,
                                      int level, int row);

// Store g_tok.parsed_num in the target, an int, a short or a byte by
// target_size.
void SHC_CDECL store_parsed_number(const shcprm_opt_action *spec,
                                   int level, int row);

// Store fixed_value in the target, an int, a short or a byte by
// target_size.
void SHC_CDECL store_fixed_option_value(const shcprm_opt_action *spec,
                                        int level, int row);

// Free the target string and store a copy of g_tok.cur in its place.
void SHC_CDECL store_string_option(const shcprm_opt_action *spec,
                                   int level, int row);

// The -include action. Insert g_tok.cur as a directory of the command
// line. It follows the command line's earlier directories, ahead of the
// include variable's and the library's. The copy ends in a backslash,
// added unless the name already ends in one. A backslash after a lead byte
// belongs to a double-byte character, so it gets one added. In the
// original, an empty name and a lone backslash make these tests read before
// the token's buffer. The native build takes the byte there as a NUL.
void SHC_CDECL insert_include_dir(const shcprm_opt_action *spec,
                                  int level, int row);

// The -preinclude action. Append a copy of g_tok.cur, with its length, to
// the -preinclude list. A path longer than SHCPRM_PATH_LIMIT reports
// SHC_MSG_INVALID_PARAM, once its node is in the list.
void SHC_CDECL append_preinclude(const shcprm_opt_action *spec,
                                 int level, int row);

// The -define action. Append a copy of g_tok.cur, the macro's name, to the
// macro list. append_define_value adds any =value.
void SHC_CDECL append_define(const shcprm_opt_action *spec,
                             int level, int row);

// The action for -define's value. Append "=" and g_tok.cur to the text of
// the list's last macro, which must exist. A target that
// bind_option_pointers left unbound is internal error
// SHCPRM_MSG_BAD_OPTION_ENTRY.
void SHC_CDECL append_define_value(const shcprm_opt_action *spec,
                                   int level, int row);

// Return 1 when str holds at most SHCPRM_PATH_LIMIT bytes and
// check_path_token passes g_tok.cur, which the matchers give as str.
// Return 0 when not, and for a null str.
int SHC_CDECL check_path_length_and_chars(const char *str,
                                          const shcprm_val_opt *spec,
                                          int level);

// Return 1 when str is an identifier, and 0 when not. An identifier starts
// with a letter or '_' and goes on in letters, digits and '_'. From R03
// on, allow_dollar 1 admits '$' as well. The C runtime's character table
// decides what a letter is.
#if SHC_RELEASE >= 5103
int SHC_CDECL is_valid_c_identifier(const char *str,
                                    const shcprm_val_opt *spec,
                                    int level, int allow_dollar);
#else
int SHC_CDECL is_valid_c_identifier(const char *str,
                                    const shcprm_val_opt *spec,
                                    int level);
#endif

// The digits parse_and_check_decimal reads a number from, and the count of
// significant digits at which it refuses one.
extern char g_num_scratch[16];
#define SHCPRM_DECIMAL_TOO_MANY_DIGITS 8

// Return 1 when g_tok.cur is decimal digits and its number passes spec's
// range, with the number in g_tok.parsed_num. A byte that is no digit
// returns 0 with parsed_num 0. So does a number of
// SHCPRM_DECIMAL_TOO_MANY_DIGITS significant digits or more. A number
// outside the range returns 0 and stays in parsed_num.
//
// At SHCPRM_LEVEL_SUBOPTION and SHCPRM_LEVEL_VALUE, an SHCPRM_RANGE_BETWEEN
// number must lie within the inclusive limits, and an SHCPRM_RANGE_OR_EXTRA
// number within them or equal range_extra. Only SHCPRM_LEVEL_SUBOPTION
// checks SHCPRM_RANGE_EXACT, which requires range_min itself. Any other level
// is internal error SHCPRM_MSG_BAD_OPTION_ENTRY.
int SHC_CDECL parse_and_check_decimal(const char *unused,
                                      const shcprm_val_opt *spec,
                                      int level);

// Read str as hex digits into g_tok.parsed_num, and return 1. Return 0
// when str holds any other byte, and leave parsed_num as it was.
int SHC_CDECL parse_hex_value(const char *str,
                              const shcprm_val_opt *spec,
                              int level);

// Check g_tok.cur as a path. In a subcommand file, a quoted include
// directory (an SHCPRM_KIND_INCLUDE_DIR spec) passes as it is. Other
// quoted paths there must pass is_valid_dos_basename. Any other path may
// hold no byte of 0x80 or more, no '-' and no space. Return 1 when the
// path passes, and 0 when not.
int SHC_CDECL check_path_token(const char *unused,
                               const shcprm_val_opt *spec,
                               int level);

// The -define value check. Accept tok when it is an identifier or a
// number. A number is 0x or 0X and hex digits, or decimal digits with at
// most one '.'. Neither form needs a digit. A decimal number may follow a
// "-", which the lexer reads as a token of its own. The check then reads
// the number's token and joins the two in g_tok.cur. In the decimal form,
// a leading 0 without a '.' allows no 8 or 9, and no "-". Return 1 when
// tok passes, and 0 when not.
int SHC_CDECL check_define_value(const char *tok,
                                 const shcprm_val_opt *spec,
                                 int level);

// The -section name check. Return 1 when tok is an identifier, and 0 when
// not. From R03 on, the check allows '$' in an identifier. It then reports
// SHC_MSG_INVALID_PARAM for "$G0", "$G1" and "$". For a name longer than
// SHCPRM_IDENT_LIMIT bytes, g_tok.cur becomes a copy of its first
// SHCPRM_IDENT_LIMIT bytes. In the original, that copy has no NUL of its
// own, and the byte after it is what the allocator left. The native build's
// allocator leaves a NUL.
int SHC_CDECL check_section_name(const char *tok,
                                 const shcprm_val_opt *spec,
                                 int level);

// The -subcommand pre_hook reports SHC_MSG_INVALID_PARAM when -subcommand
// comes from a subcommand file. So a subcommand file cannot name another.
// require_ws_first calls it too.
void SHC_CDECL check_not_in_subcommand(void);

// Splice the subcommand file at path into the line, and return
// splice_subcommand_file's result. Except in R10's Windows build, a copy
// of path goes onto g_subcmd_stack first. It goes there even when the file
// cannot be read.
int SHC_CDECL push_subcommand_file(const char *path,
                                   const shcprm_val_opt *spec,
                                   int level);

// Report SHC_MSG_CREATE_FAILED for path when it names the source, a
// subcommand file or a -preinclude file. From R31 on, a file name alone
// makes a match. Before R31, the whole path must match. R10's Windows build
// makes none of these checks. Report SHC_MSG_CREATE_FAILED too when path
// cannot be opened for writing. Otherwise the file is created, closed and
// removed. A file already there is lost. A failed close reports
// SHC_MSG_CLOSE_FAILED, and a failed removal SHC_MSG_DELETE_FAILED.
void SHC_CDECL check_output_writable(char *path);

// The -subcommand value check. Report SHC_MSG_INVALID_PARAM when
// is_valid_dos_basename refuses path. Otherwise splice the file in through
// push_subcommand_file, and return its result.
int SHC_CDECL check_subcommand_file(const char *path,
                                    const shcprm_val_opt *spec,
                                    int level);

// The -ws pre_hook reports SHC_MSG_INVALID_PARAM when -ws comes from a
// subcommand file or follows an option or a source name.
void SHC_CDECL require_ws_first(void);

// Return whether an option or a source name has been read.
int SHC_CDECL has_parsed_any(void);

// Return 1 when a mapped argument's offset is past the start of the
// current token, the -ws value. Return 0 when none is, and for a null map.
// From argv[6] on, the map's offsets fall 1 + strlen(argv[5]) bytes short
// of the arguments' places in g_cmdline_buf. So argv[6], at offset 1, is
// never found, and a later argument only when its offset still passes the
// value's start.
int SHC_CDECL argument_follows_ws(void);

// The -ws value check. Free g_prm.cmdline_map and leave it null. Report
// SHC_MSG_INVALID_PARAM when argument_follows_ws finds an argument after
// the value. Otherwise splice the file in through push_subcommand_file.
//
// path is the rest of the line, so it ends with the space parse_command_line
// puts after each argument. Windows opens a file by its name without the spaces
// that end it, which is how the original finds the file. It records the
// name with the space, and check_output_writable compares outputs against
// that. The native build passes on a copy of path without those spaces.
void SHC_CDECL check_ws_file(const char *path,
                             const shcprm_val_opt *spec,
                             int level);

// Return 1 when the current token starts inside a subcommand file's text,
// and 0 when not.
int SHC_CDECL is_inside_subcommand(void);

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcprm_tok_info) == 0x44 &&
                      sizeof(shcprm_opt_action) == 0x10 &&
                      sizeof(shcprm_val_opt) == 0x28 &&
                      sizeof(shcprm_sub_opt) == 0x3c &&
                      sizeof(shcprm_primary_opt) == 0x2c &&
                      sizeof(shcprm_subcmd_node) == 8 &&
                      SHC_OFFSETOF(shcprm_sub_opt, val_check_fn) ==
                          SHC_OFFSETOF(shcprm_val_opt, val_check_fn) &&
                      SHC_OFFSETOF(shcprm_sub_opt, range_kind) ==
                          SHC_OFFSETOF(shcprm_val_opt, range_kind) &&
                      SHC_OFFSETOF(shcprm_sub_opt, range_extra) ==
                          SHC_OFFSETOF(shcprm_val_opt, range_extra),
                  shcprm_option_layouts);
#endif

#endif // SHCPRM_OPTIONS_H
