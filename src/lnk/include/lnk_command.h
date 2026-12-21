// The link's commands. command/reader.c reads a command line or a subcommand.
// line.c reads each subcommand line, from the console or a SUBCOMMAND file.
// syntax.c matches a command's arguments to its syntax. commands.c and rom.c
// carry out the commands. arguments.c parses INPUT's files and holds what the
// other commands share.
#ifndef LNK_COMMAND_H
#define LNK_COMMAND_H

#include "lnk_types.h"

// A subcommand, which also names its command-line option.
typedef struct lnk_command {
    // The shortest abbreviation lookup_command accepts, in capitals.
    const char *prefix;
    const char *name;
    // The lnk_syntax rows parse_command_arguments walks for the arguments.
    const void *syntax;
    // Apply the parsed g_arguments. END returns LNK_COMMAND_END, to link and
    // read on. EXIT returns LNK_COMMAND_EXIT, to link and stop. For a
    // subcommand, LNK_COMMAND_ABORT or -1 abandons the link. Any other result
    // goes on to the next subcommand. For an option, any nonzero result
    // abandons the link.
    int(SHC_CDECL *apply)(void);
} lnk_command;

// The commands and options, by number.
extern const lnk_command g_commands[];

// A command's number, which is its index in g_commands and g_ws_commands.
#define LNK_COMMAND_OUTPUT 0
#define LNK_COMMAND_NOOUTPUT 1
#define LNK_COMMAND_LIBRARY 2
#define LNK_COMMAND_NOLIBRARY 3
#define LNK_COMMAND_PRINT 4
#define LNK_COMMAND_NOPRINT 5
#define LNK_COMMAND_START 6
#define LNK_COMMAND_ENTRY 7
#define LNK_COMMAND_AUTOPAGE 8
#define LNK_COMMAND_NOAUTOPAGE 9
#define LNK_COMMAND_CPU 10
#define LNK_COMMAND_SUBCOMMAND 11
#define LNK_COMMAND_FORM 12
#define LNK_COMMAND_DEBUG 13
#define LNK_COMMAND_NODEBUG 14
#define LNK_COMMAND_DEFINE 15
#define LNK_COMMAND_UDF 16
#define LNK_COMMAND_NOUDF 17
#define LNK_COMMAND_ECHO 18
#define LNK_COMMAND_NOECHO 19
#define LNK_COMMAND_ROM 20
#define LNK_COMMAND_EXCLUDE 21
#define LNK_COMMAND_NOEXCLUDE 22
#define LNK_COMMAND_ALIGN_SECTION 23
#define LNK_COMMAND_CHECK_SECTION 24
#define LNK_COMMAND_CPUCHECK 25
#define LNK_COMMAND_UDFCHECK 26
#define LNK_COMMAND_LOG 27
#define LNK_COMMAND_SDEBUG 28
#define LNK_COMMAND_ELF 29
#define LNK_COMMAND_SYSROF 30
#define LNK_COMMAND_SYSROFPLUS 31
#define LNK_COMMAND_FSYMBOL 32
#define LNK_COMMAND_LIST 33
#define LNK_COMMAND_RENAME 34
#define LNK_COMMAND_DELETE 35
#define LNK_COMMAND_INPUT 36
#define LNK_COMMAND_EXCHANGE 37
#define LNK_COMMAND_END 38
#define LNK_COMMAND_EXIT 39
#define LNK_COMMAND_DIRECTORY 40
#define LNK_COMMAND_ABORT 41

// An option on the command line names a command up to FSYMBOL, and a
// subcommand names any. The readers take the last number of the kind they
// read.
#define LNK_LAST_OPTION LNK_COMMAND_FSYMBOL
#define LNK_LAST_SUBCOMMAND LNK_COMMAND_ABORT

// What parse_command_arguments reads after -WS=: neither options nor a
// subcommand.
#define LNK_WS_ARGUMENTS 100

// A subcommand line holds fewer than LINE_LIMIT characters. Expanding its
// $names stops at column LINE_LIMIT, so an expanded line may hold one more.
#define LINE_LIMIT 511

// What a command returns after it reports its error, for the reader to go on
// to the next. A syntax row gives it as the state that ends a walk in error.
#define LNK_REJECTED 129

// What read_command_line returns for a line that holds only a comment.
#define LNK_COMMENT_LINE 146

// A row of a command's argument syntax. parse_command_arguments matches tag at
// the scan position, then goes to row match or row miss. A row with a nonzero
// ignore matches without storing an argument. State LNK_REJECTED ends the walk
// in error. LNK_COMPLETE and LNK_ENDED end it at the command's end.
typedef struct lnk_syntax {
    int tag, match, miss, ignore;
} lnk_syntax;

// What a syntax row matches. A tag that is a character matches that
// character, in capitals. parse_command_arguments stores each matched
// field's tag with its value, and LNK_TAG_END after the last.
#define LNK_TAG_END 38
#define LNK_TAG_PATH 132
#define LNK_TAG_UNIT 133
#define LNK_TAG_ADDRESS 134
#define LNK_TAG_BANK 135
#define LNK_TAG_NOTHING 136
#define LNK_TAG_KEYWORD 137
#define LNK_TAG_SYMBOL 138
#define LNK_TAG_MODULE 139
#define LNK_TAG_SECTION 140
#define LNK_TAG_UN_PREFIX 141
#define LNK_TAG_ER_PREFIX 142
#define LNK_TAG_ED_PREFIX 143
#define LNK_TAG_HASH 144
#define LNK_TAG_DEFINE_SYMBOL 145
#define LNK_TAG_CPP_NAME 147
#define LNK_TAG_GROUP_COLON 148
#define LNK_TAG_QUOTED_PATH 149
#define LNK_TAG_QUOTED_MODULE 150
#define LNK_TAG_QUOTED_UNIT 151
#define LNK_TAG_WS_LINE 152
#define LNK_TAG_QUOTED_DIRECTORY 153
#define LNK_TAG_DIRECTORY 154

// The states that end a walk of the rows, besides LNK_REJECTED. Both end the
// command, and the walk treats them alike.
#define LNK_COMPLETE 130
#define LNK_ENDED 131

// A parsed argument: its syntax tag, and for a name its string offset.
typedef struct lnk_argument {
    int tag;
    int value;
} lnk_argument;

// The current command's parsed arguments, g_argument_count of them.
// parse_command_arguments writes LNK_TAG_END in the entry after the last before
// it matches each syntax row. A command can end on a row that stores an
// argument, as OUTPUT's path does. The entry after that argument then goes
// unwritten.
extern lnk_argument *g_arguments;
extern int g_argument_count;
extern lnk_argument *g_argument_table, *g_old_arguments;
extern int g_argument_capacity;

// Paths and module names are copied to g_field_text before they are
// stored. A module name starts at its second byte, after its length. A
// quoted C++ name is mangled into g_field_mangled, after a length byte.
extern char g_field_text[], g_field_mangled[1024];

// The command lookup_command last matched, and the one before it.
extern int g_current_command, g_previous_command;

// The linker's arguments. g_link_argv has room for LINK_ARGUMENTS of them, and
// run_linker copies them in without checking the count. g_interactive is 1 once
// commands come from the prompt or a SUBCOMMAND file instead.
#define LINK_ARGUMENTS 4100
extern const char *g_link_argv[LINK_ARGUMENTS];
extern int g_interactive, g_link_argc;

// Whether commands come from a SUBCOMMAND file, that file's path, and the
// scan position in the command buffers.
extern int g_subcommand_seen, g_subcommand_id, g_command_pos;

// The SUBCOMMAND file, or standard input.
extern void *g_subcommand_file;

// The command line as given, and the same line with its letters in capitals.
// Each buffer holds COMMAND_LIMIT bytes of a command and a terminator.
#define COMMAND_BUFFER_SIZE 4100
#define COMMAND_LIMIT (COMMAND_BUFFER_SIZE - 1)
extern char g_command_buffer[COMMAND_BUFFER_SIZE],
    g_command_text[COMMAND_BUFFER_SIZE];
extern int g_continue_pos;
extern const char g_command_prompt[];
extern const char g_continuation_prompt[];
extern const char g_command_entry[];
extern const char g_read_mode[];

// The -WS= and /WS= switches. g_ws_mode is 1 when the command line's only
// argument begins with one in either case, and 0 otherwise.
extern const char g_ws_switches[2][5];
extern int g_ws_mode;
extern const lnk_command g_ws_command, g_ws_commands[];

// Each switch is 1 once given, and a repeat reports LNK_DUPLICATE_OPTION.
extern short g_check_section, g_align_section, g_cpucheck, g_udfcheck;

// An option with a NO form is 0 until either is given. It is LNK_OPTION_ON
// after the option and LNK_OPTION_OFF after its NO form.
#define LNK_OPTION_ON 1
#define LNK_OPTION_OFF 2
extern int g_autopage, g_debug, g_exclude;
extern int g_echo, g_udf;

// Whether a format switch was given, and the format, which is SYSROF by
// default.
#define LNK_FORMAT_SYSROF 1
#define LNK_FORMAT_SYSROFPLUS 2
#define LNK_FORMAT_ELF 3
extern int g_format_seen, g_format;

// The mode is LNK_OPTION_ON after OUTPUT and LNK_OPTION_OFF after NOOUTPUT.
// The output path is a string offset, or -1 to name it after the first input.
// g_saved_output_id keeps OUTPUT's path to name the FSYMBOL file.
extern int g_output_mode, g_output_id;
extern int g_saved_output_id;

// LNK_OPTION_ON after LIBRARY and LNK_OPTION_OFF after NOLIBRARY.
extern int g_library_mode;

// The mode is LNK_OPTION_ON after PRINT and LNK_OPTION_OFF after NOPRINT. The
// listing path is a string offset, or -1 for standard output.
extern int g_print_mode, g_print_id;

// g_form is 0 until FORM is given, then FORM=A, absolute, or FORM=R,
// relocatable.
#define LNK_FORM_ABSOLUTE 1
#define LNK_FORM_RELOCATABLE 2
extern int g_form, g_fsymbol;
extern int g_entry_seen, g_entry_id;
extern int g_log_seen, g_log_id, g_enable_sdebug;
// g_string_table, as the commands and the messages hold it to name files.
extern char *g_names;
extern int g_cpu_seen, g_cpu_id;
// A link holds at most DIRECTORY_LIMIT DIRECTORY definitions.
#define DIRECTORY_LIMIT 16
extern short g_directory_seen;
extern int g_delete_seen, g_rename_seen, g_input_seen;
// The input files named so far, at most FILE_LIMIT.
#define FILE_LIMIT 65535
extern int g_file_count;

// g_edit_table's count when the inputs were last processed.
extern int g_saved_edit_count;

// The START addresses, g_start_record_count of them. append_start grows the
// array START_RECORD_BLOCK records at a time.
#define START_RECORD_BLOCK 100
extern lnk_start_record *g_start_records;
extern unsigned int g_start_record_count;

// The pairs the ROM commands added, at most LNK_ROM_PAIR_LIMIT.
#define LNK_ROM_PAIR_LIMIT 64
extern int g_rom_pair_count;

// The extension set_extension gives a path of each kind.
extern const char g_extensions[][5];
#define EXTENSION_ABS 1
#define EXTENSION_REL 2
#define EXTENSION_OBJ 3
#define EXTENSION_LIB 4
#define EXTENSION_MAP 5
#define EXTENSION_CPU 6
#define EXTENSION_FSY 7

// Outcomes in lnk_definition.resolved. EXCLUDE skips a referenced
// symbol before checking its address when no active module uses its
// import. Only DEFINE_APPLIED appears in the DEFINE listing.
#define DEFINE_PENDING 0
#define DEFINE_APPLIED 1
#define DEFINE_UNUSED 2    // No reference, or an earlier DEFINE took it.
#define DEFINE_REDEFINED 3 // A module defines this symbol.
#define DEFINE_NO_TARGET 4 // The symbol to copy has no definition.
#define DEFINE_EXCLUDED 5  // EXCLUDE passed the symbol over.

// Read and apply one link's commands. Return LNK_COMMAND_END after END,
// LNK_COMMAND_EXIT after EXIT, or LNK_COMMAND_ABORT to abandon the link. The
// first link starts with the command line, which becomes g_invocation_table's
// first line. A lone argument that starts with -WS= or /WS= opens the
// SUBCOMMAND file it names. Otherwise parse_link_options applies the
// arguments. A command line with inputs and no SUBCOMMAND is the whole link,
// and ends as EXIT would. Any other link goes on at the prompt, from standard
// input or the SUBCOMMAND file.
int SHC_CDECL run_link_commands(void);

// Apply the command line in the command buffers, after the LNK that starts
// them. Files before the first option are INPUT's. The options apply in order,
// and the files' modules are read after them. SUBCOMMAND opens its file after
// that. A repeated SUBCOMMAND reports LNK_DUPLICATE_OPTION, and its path
// replaces the earlier one. Return 0, or -1 once a step fails, which abandons
// the link.
int SHC_CDECL parse_link_options(void);

// Parse the line in the command buffers as a subcommand. Look its command up
// among all of g_commands. Record it as the kind of the line's
// g_subcommand_table entry. Once check_command_order passes the command, expand
// directories in its arguments if it takes a path. LOG and DIRECTORY are the
// exceptions. Then make INPUT's blanks commas, and parse the arguments into
// g_arguments. Return 0 to apply the command, LNK_REJECTED after a reported
// error, or -1 to abandon the link.
int SHC_CDECL parse_subcommand(void);

// Find the word at g_command_pos among g_commands[0] to g_commands[limit]. It
// matches the first command whose prefix it begins with and whose name begins
// with it. On a match, move g_command_pos past the word and return 0.
// g_current_command becomes the match, and g_previous_command its old value.
// Otherwise report LNK_ILLEGAL_SUBCOMMAND and return LNK_REJECTED. With limit
// LNK_LAST_SUBCOMMAND, a match that '=', '/' or '-' follows fails too, with
// g_command_pos left past it.
int SHC_CDECL lookup_command(int limit);

// Return 0 if the command just looked up may follow the one before. Otherwise
// report why and return LNK_REJECTED. After RENAME or DELETE, only another of
// them, INPUT, EXCHANGE or ABORT may follow. Another command reports
// LNK_ILLEGAL_SEQUENCE, and g_current_command goes back to g_previous_command.
// Under FORM=R, START, ROM, EXCLUDE, NOEXCLUDE and FSYMBOL report
// LNK_ILLEGAL_SUBCOMMAND. EXCLUDE and NOEXCLUDE report LNK_ILLEGAL_SEQUENCE
// once a module is read. END or EXIT before any input reports
// LNK_ILLEGAL_PARAMETER and returns -1.
int SHC_CDECL check_command_order(void);

// Read the next line of the SUBCOMMAND file, or of standard input without one,
// into g_string_table. Log it as a new g_subcommand_table line of kind -1.
// While a file is read, echo the line unless NOECHO was given. Copy the line to
// g_command_buffer, and in capitals to g_command_text. Return 0, with
// g_command_pos at its first nonblank. A line of blanks alone, however long, is
// copied as an empty line. A line whose first nonblank is ';' returns
// LNK_COMMENT_LINE. Any other line of LINE_LIMIT characters or more reports
// LNK_SUBCOMMAND_TOO_LONG and returns LNK_REJECTED. Lines that return
// LNK_COMMENT_LINE or LNK_REJECTED aren't copied. At the file's end, go back to
// standard input. A read error, or the end of standard input, reports
// LNK_CANNOT_READ_COMMAND and returns -1. A 0xff byte reads as the end of the
// stream, and in the file reports LNK_CANNOT_READ instead. A file that won't
// close reports LNK_CANNOT_CLOSE and returns -1.
int SHC_CDECL read_command_line(void);

// Turn the blanks between INPUT's arguments in s into commas, in place, until
// a ';' or the terminator. A run of blanks after an argument takes a comma on
// its first blank. It takes none after a comma, or before a comma, a '(', a
// ';' or the terminator. A member list's blanks stay. A list in an argument
// ends the argument. The run after its ')' may be empty, and then the byte
// after the ')' takes the comma. A list after a run stays with the argument
// before the run. The scan reads on past a terminator that follows a run or
// ends a list. The scan also reads on past a ';' that ends a list after a run.
// separate_quoted_arguments also leaves the blanks inside double quotes. It
// doesn't see a quote in a member list. Nor does it see one right after a
// list's ')', where the comma goes.
void SHC_CDECL separate_arguments(char *s);
void SHC_CDECL separate_quoted_arguments(char *s);

// Return 1 and set g_ws_mode if the first argument starts with -WS= or
// /WS= in either case. Return 0 otherwise. run_link_commands calls this
// only for a command line of one argument, so g_link_argv[1] is there to
// read.
int SHC_CDECL detect_ws_mode(void);

// Open the rest of the command line, after the switch, as a SUBCOMMAND file.
// Its commands are read with g_ws_commands' syntax. Return 0, or -1 after a
// reported failure, which abandons the link.
int SHC_CDECL apply_ws_option(void);

// invalid_basename returns 1 if a path's last component has a space, a '-' or
// a byte from 0x80. Otherwise it returns 0. The last component follows the
// last backslash or colon. Only its bytes before its first control character
// count, and its terminator counts as one.
short SHC_CDECL invalid_basename(const char *path);

// Continue the command at a '&' that only blanks, or blanks and a ';' comment,
// follow. Read the next line into the command buffers, to parse on from its
// first nonblank. Comment lines are skipped. A new line that starts with such a
// '&' continues in turn. Directories in it are expanded, and INPUT's blanks
// made commas, as parse_subcommand does. Return 0, or LNK_REJECTED for a line
// too long. Return -1 when reading fails, or when a further continuation
// returns anything but 0. A '&' with more after it is left for the parser, and
// returns 0.
int SHC_CDECL continue_command(void);

// Skip blanks at g_command_pos. Return 0 if a ';' comment follows a blank, or
// LNK_REJECTED otherwise. The blank may be the byte before g_command_pos, so
// the caller must have consumed one.
int SHC_CDECL end_of_command(void);

// Complete the options after a link's last command.
//
// NOOUTPUT leaves the output unnamed, unless an OUTPUT came after it. Otherwise
// an output with no name takes the first input's, up to its extension. An
// output name without an extension gets .REL under FORM=R, or .ABS.
//
// Under FSYMBOL, the FSYMBOL file takes OUTPUT's name, or else the first
// input's. It ends in .FSY, which replaces the name's last component from its
// first dot.
//
// Under FORM=R, CPU is dropped with LNK_INVALID_CPU_OPTION. Otherwise CPU's
// file is read into g_cpu_record_table. A malformed file reports
// LNK_ILLEGAL_CPU_FILE. A file for another target reports
// LNK_CONFLICTING_DEVICE. Either way the link goes on without it. A file that
// won't open, read or close reports LNK_CANNOT_OPEN, LNK_CANNOT_READ or
// LNK_CANNOT_CLOSE and returns -1.
//
// NOUDF without FORM=R then reports LNK_INVALID_UDF_OPTION, unless CPU's file
// was read whole and closed. Free the argument table and return 0.
int SHC_CDECL finish_command(void);

// Match syntax's rows, from row 0, to the fields at g_command_pos, for command:
// LNK_LAST_OPTION for an option, LNK_LAST_SUBCOMMAND for a subcommand, or
// LNK_WS_ARGUMENTS. Each match gives the field's entry in g_arguments its row's
// tag, and counts it. A row with ignore set does neither. Its field's value, if
// any, still goes to the entry, where SUBCOMMAND reads its path. Return 0 at
// the command's end. A failure reports its code and returns LNK_REJECTED.
// Unless an option's '=' or a subcommand name's end is at fault, it puts
// g_current_command back to g_previous_command. So does a continuation line
// that fails, which returns continue_command's status, LNK_REJECTED or -1. When
// g_arguments is full before a row, a failed growth reports LNK_MEMORY_OVERFLOW
// and returns -1.
int SHC_CDECL parse_command_arguments(int command,
                                      const lnk_syntax *syntax);

// Match tag's field at g_command_pos. On a match, move past it and return 0. A
// field with a value stores it at g_arguments[g_argument_count]. The value is a
// string offset, or an address's number. A banked address takes two entries,
// the bank's tagged LNK_TAG_BANK. Keywords are read in capitals. Names and
// paths keep their case. Otherwise return the code to report. A bad section
// name returns LNK_ILLEGAL_SECTION_NAME, and a bad symbol name
// LNK_ILLEGAL_SYMBOL_NAME. LNK_TAG_DEFINE_SYMBOL returns LNK_SYNTAX_ERROR
// instead when the name's first character can't start a symbol. A bad address
// returns what read_command_address does. LNK_TAG_HASH returns LNK_REJECTED for
// a nonempty field other than its '#'. Any other miss returns
// LNK_SYNTAX_ERROR. A bad name or address is still stored as typed, for its
// message. A failed growth of the argument table reports LNK_MEMORY_OVERFLOW
// and returns -1. Only LNK_TAG_HASH reads command, which is
// LNK_LAST_SUBCOMMAND for a subcommand.
int SHC_CDECL match_command_field(int tag, int command);

// What read_command_address reads: an address or a bank, or the offset after
// a bank. LNK_LAST_BANK is the highest bank.
#define LNK_ADDRESS_OR_BANK 144
#define LNK_BANK_OFFSET 145
#define LNK_LAST_BANK 255

// Read the hexadecimal number at g_command_pos in g_command_text into *value.
// It must start with a decimal digit. Leading zeros don't count toward its
// width. With part LNK_ADDRESS_OR_BANK it is an address of up to 32 bits. It
// can instead be a bank from 0 to LNK_LAST_BANK, which a ':' follows. Any
// other part reads an offset of up to 16 bits. Return 0, with g_command_pos at
// the delimiter after the number. Return LNK_TAG_BANK for a bank, with
// g_command_pos past its ':'. On failure leave *value unchanged, and return
// the code to report. An address or bank without a leading digit returns
// LNK_SYNTAX_ERROR. A bank past LNK_LAST_BANK returns LNK_PAGE_EXCEEDED. Any
// other bad character, or a number too wide, returns LNK_INVALID_ADDRESS.
int SHC_CDECL read_command_address(int *value, int part);

// Each returns 1 if the character at p is in its class, or 0. A delimiter
// is NUL, a tab, a space or one of ( ) , - / @.
int SHC_CDECL is_delimiter(const char *p);
int SHC_CDECL is_decimal_digit(const char *p);
// is_word_start takes a letter or _, and is_symbol_start also takes $.
int SHC_CDECL is_word_start(const char *p);
int SHC_CDECL is_symbol_start(const char *p);
// is_symbol_char takes a letter, a digit, _ or $.
int SHC_CDECL is_symbol_char(const char *p);
// is_hex_letter takes A to F in either case.
int SHC_CDECL is_hex_letter(const char *p);

// Free the argument table, and clear g_arguments, g_argument_table,
// g_old_arguments and g_argument_capacity. The native tests run link after
// link, aborted ones included, and an abort releases the table too. With the
// pointers cleared, neither a second release nor the next link's first growth
// reaches the freed table. The originals only free the table.
void SHC_CDECL release_command_arguments(void);

// Add INPUT's files to g_input_table and read their modules. The RENAME and
// DELETE edits given since the last input apply to them. Return 0, or
// LNK_REJECTED after a reported error, with no module read.
int SHC_CDECL command_input(void);

// Take OUTPUT's path for the output, and keep it in g_saved_output_id to name
// the FSYMBOL file. Without a path, g_output_id is -1, and finish_command names
// the output after the first input. A repeat reports LNK_DUPLICATE_OPTION, and
// puts g_current_command back to g_previous_command, but still takes effect.
// Return 0.
int SHC_CDECL command_output(void);

// Append each LIBRARY path to g_library_table, with .LIB if it has no
// extension. Count each in g_file_count. LIBRARY after NOLIBRARY reports
// LNK_DUPLICATE_OPTION, and a repeated LIBRARY adds to the list. Return 0, with
// g_library_mode LNK_OPTION_ON. A path that doesn't exist reports
// LNK_FILE_NOT_FOUND. A link that already counts FILE_LIMIT files reports
// LNK_TOO_MANY_INPUTS. Either failure removes this command's paths, puts
// g_current_command back to g_previous_command and returns LNK_REJECTED.
int SHC_CDECL command_library(void);

// Take PRINT's path, with .MAP if it has no extension, for the listing. PRINT
// # lists to standard output, with g_print_id -1. A repeat reports
// LNK_DUPLICATE_OPTION, and puts g_current_command back to g_previous_command,
// but still takes effect. Return 0.
int SHC_CDECL command_print(void);

// Append a START entry to g_start_table for each list of sections, and its
// sections to g_section_table. A list ends at its address, or at a ':' that
// joins it to the next list. Lists joined so make a group. Each entry of a
// group takes the group's address. A section that START already places reports
// LNK_DUPLICATE_SECTION_NAME and is left out. A list left with no sections is
// dropped. The last list may have no address, and then takes address 0.
// append_start records each address. On a record that repeats an earlier one,
// drop it and every entry and section this command added. Report
// LNK_DUPLICATE_START and return LNK_REJECTED. The command's earlier records
// stay. Otherwise return 0.
int SHC_CDECL command_start(void);

// Set g_entry_id to the string offset of ENTRY's symbol. A repeat reports
// LNK_DUPLICATE_OPTION, and the last symbol wins. Return 0.
int SHC_CDECL command_entry(void);

// Take CPU's file, with .CPU if it has no extension, for finish_command to
// read. A repeat reports LNK_DUPLICATE_OPTION. Return 0, or LNK_REJECTED after
// reporting LNK_FILE_NOT_FOUND if the file doesn't exist.
int SHC_CDECL command_cpu(void);

// Add EXCHANGE's file to g_input_table as an exchange input, with .OBJ if it
// has no extension. Then read it. The RENAME and DELETE edits given since the
// last input apply to it, and to no later input. Given module names, only those
// modules stay in the link. Return 0. A missing file reports
// LNK_FILE_NOT_FOUND. A name that no module has reports LNK_UNIT_NOT_FOUND. The
// file's modules, the exchange record and its selections are then dropped. The
// file's g_input_table entry stays, with no modules. Either failure returns
// LNK_REJECTED, and puts g_current_command back to g_previous_command.
int SHC_CDECL command_exchange(void);

// Open SUBCOMMAND's file, which read_command_line then reads commands from.
// Return 0. SUBCOMMAND while a SUBCOMMAND file is read reports
// LNK_NESTED_SUBCOMMAND. A missing file reports LNK_FILE_NOT_FOUND. Either
// returns LNK_REJECTED. A file that exists but won't open reports
// LNK_CANNOT_OPEN and returns -1.
int SHC_CDECL command_subcommand(void);

// Record in g_directory_table the path that DIRECTORY gives name, for
// parse_subcommand to put in place of $name. Past DIRECTORY_LIMIT definitions,
// report LNK_TOO_MANY_DIRECTORIES instead. Either way, set g_directory_seen and
// return 0.
int SHC_CDECL command_directory(void);

// Set g_log_id to LOG's path. LOG's syntax requires one, so the -1 for none is
// never set. A repeat reports LNK_DUPLICATE_OPTION, puts g_current_command back
// to g_previous_command, and is otherwise ignored. Return 0.
int SHC_CDECL command_log(void);

// Append each section FSYMBOL names to g_fsymbol_table, and set g_fsymbol. A
// section already named reports LNK_DUPLICATE_SECTION_NAME and is left out.
// Return 0.
int SHC_CDECL command_fsymbol(void);

// Set g_form to LNK_FORM_ABSOLUTE for FORM=A, or to LNK_FORM_RELOCATABLE for
// FORM=R. FORM=R after START, ROM or EXCLUDE reports LNK_ILLEGAL_SUBCOMMAND and
// leaves g_form as it was. FORM=R after FSYMBOL reports LNK_ILLEGAL_SUBCOMMAND
// and leaves g_form 0, as if no FORM had been given. Both return LNK_REJECTED.
// A repeat reports LNK_DUPLICATE_OPTION, then sets g_form as a first FORM
// would. Every FORM not rejected returns 0.
int SHC_CDECL command_form(void);

// Apply ABORT: set g_abort_requested and return LNK_COMMAND_ABORT, which
// abandons the link.
int SHC_CDECL command_abort(void);

// Print what LIST names to standard output: M the map, U the undefined
// symbols and X the cross-references. Return 0.
int SHC_CDECL command_list(void);

// Append an edit to g_edit_table for each item RENAME gives, with operation
// EDIT_RENAME. After UN=, name is the unit and replacement its new name, and
// selector is SELECT_UNIT. Otherwise name is a unit, qualifier one of its
// symbols and replacement the symbol's new name. The selector is SELECT_EXPORT
// after ED=, for a definition, and SELECT_IMPORT after ER=, for a reference.
// Set g_rename_seen and return 0.
int SHC_CDECL command_rename(void);

// Append an edit to g_edit_table for each item DELETE gives, with operation
// EDIT_DELETE. After UN=, name is the unit, and selector is SELECT_UNIT.
// Otherwise ED= gave a unit in name and one of its definitions in qualifier,
// and selector is SELECT_EXPORT. Set g_delete_seen and return 0.
int SHC_CDECL command_delete(void);

// Append a definition to g_definition_table for each symbol DEFINE gives. An
// address makes kind DEFINITION_ADDRESS. A bank and the offset after it make
// DEFINITION_BANK. Another symbol's name makes DEFINITION_SYMBOL, with that
// name in target. A quoted C++ symbol name sets special. Return 0.
int SHC_CDECL command_define(void);

// Add a pair to g_rom_table for each source and destination ROM gives. A name
// already in a pair, or a destination that repeats its own source, reports
// LNK_DUPLICATE_SECTION_NAME. Its pair is left out. Return 0. A pair past
// LNK_ROM_PAIR_LIMIT reports LNK_TOO_MANY_ROMS instead, removes this command's
// pairs and returns LNK_REJECTED.
int SHC_CDECL command_rom(void);

// A switch given again reports LNK_DUPLICATE_OPTION under its name, and still
// takes effect. A switch and its NO form share one state. It is LNK_OPTION_ON
// after the switch and LNK_OPTION_OFF after the NO form. Either form, once the
// state is set, reports LNK_DUPLICATE_OPTION under the switch's name. LIBRARY
// alone reports it only after NOLIBRARY. NOLIBRARY also drops the paths that
// LIBRARY gave before it, which g_file_count still counts. ELF, SYSROF and
// SYSROFPLUS share g_format_seen. Any of them after the first reports
// LNK_DUPLICATE_OPTION under its own name, and the last one given sets
// g_format.
int SHC_CDECL command_autopage(void);
int SHC_CDECL command_noautopage(void);
int SHC_CDECL command_check_section(void);
int SHC_CDECL command_align_section(void);
int SHC_CDECL command_debug(void);
int SHC_CDECL command_nodebug(void);
int SHC_CDECL command_echo(void);
int SHC_CDECL command_noecho(void);
int SHC_CDECL command_udf(void);
int SHC_CDECL command_noudf(void);
int SHC_CDECL command_exclude(void);
int SHC_CDECL command_noexclude(void);
int SHC_CDECL command_cpucheck(void);
int SHC_CDECL command_udfcheck(void);
int SHC_CDECL command_elf(void);
int SHC_CDECL command_sysrof(void);
int SHC_CDECL command_sysrofplus(void);
int SHC_CDECL command_nooutput(void);
int SHC_CDECL command_nolibrary(void);
int SHC_CDECL command_noprint(void);
int SHC_CDECL command_sdebug(void);

// Complete the link's options through finish_command. Return LNK_COMMAND_END
// for END and LNK_COMMAND_EXIT for EXIT. Return -1 if finish_command fails,
// and the command loop then abandons the link.
int SHC_CDECL command_end(void);
int SHC_CDECL command_exit(void);

// Replace each $name in line that a backslash follows with the path that
// DIRECTORY gave name. A $name that no DIRECTORY defines stays. The scan starts
// past the blanks at g_command_pos. The result replaces line from g_command_pos
// + skip, and the bytes before stay. It stops at a ';', and copies the comment
// from there as it is. The line holds at most LINE_LIMIT characters. A $name, a
// path or the text between that doesn't fit is cut. A cut reports
// LNK_LINE_TOO_LONG unless listing is nonzero. When a part ends exactly at the
// limit, the text after it is dropped unreported.
void SHC_CDECL expand_directories(char *line, int skip,
                                  int listing);

// Add an input to g_input_table for each object file and library module the
// INPUT arguments name. Return 0. A path followed by member names gives one
// input per member, chained by index. select_library_inputs finds each member
// in the library. A missing file reports LNK_FILE_NOT_FOUND, and a missing
// member LNK_MODULE_NOT_FOUND. Any argument met once g_file_count reaches
// FILE_LIMIT reports LNK_TOO_MANY_INPUTS. These three failures drop the inputs
// this call added, restore g_file_count and g_current_command, and return
// LNK_REJECTED. The originals link a quoted member after a chain's second or
// later member to that chain, and search the whole chain again. The native
// build fails that member the same way, with no message. select_library_inputs
// exits instead on a library it can't open or read.
int SHC_CDECL parse_inputs(void);

// Append g_extensions[kind] to the path at *path_id if its last component
// has no extension. That component follows the last backslash or colon.
// EXTENSION_FSY first cuts the component at its first dot. So a.b.c becomes
// a.FSY. The new path goes into the string table, and its offset into
// *path_id. Return 0.
int SHC_CDECL set_extension(int *path_id, int kind);

// Copy text and its terminator to the string table. Return its offset. The
// text must fit in STRING_BLOCK bytes with its terminator. store_string
// reserves that much and gives back what it doesn't use. Nothing checks a
// longer text, which runs past the reservation.
int SHC_CDECL store_string(const char *text);

// Copy length bytes of text and a terminator to the string table. Return
// its offset.
int SHC_CDECL store_substring(const char *text, int length);

// Set the module of each of exchange's count selections to input's module of
// the same name. Stop at the first selection with none, and return its index.
// Return -1 once every selection has its module.
int SHC_CDECL resolve_exchange(int exchange, int input,
                               int count);

// Append a record of start's group, bank and address to g_start_records,
// where duplicate_start and placement read it. Its size starts at 0. The
// records grow START_RECORD_BLOCK at a time, and running out of memory is
// fatal.
void SHC_CDECL append_start(const lnk_start *start);

// Return -1 if the last START record repeats an earlier one's address and
// bank, or 0. The caller appends the record first. With no records, the
// unsigned g_start_record_count - 1 would wrap, and the loop would read past
// the table.
int SHC_CDECL duplicate_start(void);

// Return -1 if START already places the section at string offset name,
// or 0.
int SHC_CDECL duplicate_section(int name);

// Return -1 if the section at string offset name is already in a ROM pair,
// or 0. side is ROM_SOURCE or ROM_DESTINATION. A destination is also checked
// against its own pair's source.
#define ROM_SOURCE 1
#define ROM_DESTINATION 2
int SHC_CDECL duplicate_rom(int side, int name);

// Return -1 if FSYMBOL already names the section at string offset name,
// or 0.
int SHC_CDECL duplicate_fsymbol(int name);

#endif // LNK_COMMAND_H
