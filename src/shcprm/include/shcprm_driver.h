// The run: its state, and the passes that turn the command line into one
// request for each source file (driver/driver_entry.c).
#ifndef SHCPRM_DRIVER_H
#define SHCPRM_DRIVER_H

#include "shcprm_crt.h"

// An argument's place in the line, for -ws. parse_command_line gives
// argv[5] offset 0 and argv[6] offset 1, whatever argv[5]'s length. An
// arg_index of 0 ends the map.
typedef struct shcprm_arg_offset {
    short arg_index;
    short offset;
} shcprm_arg_offset;

// The run's state: the requests it builds and the severity it ends with.
// From R28 on, it also holds the text the lexer scans.
typedef struct shcprm_global_state {
    // The request save_pass_request last saved. Before that, the template
    // from R32 on, else null.
    shc_cmn_info *cmn_info;
#if SHC_RELEASE == 5028 || SHC_RELEASE >= 5031
    // Each argument from argv[5] on, between spaces. A -subcommand file's
    // text replaces what was read.
    char *cmdline_buf;
#else
    // The request each pass starts from.
    shc_cmn_info *default_request;
#endif
    // The request of this pass's source file.
    shc_cmn_info *request;
    // Bytes no code reads. R26, R31 and R32 have none.
#if SHC_RELEASE >= 5104
    unsigned char reserved_0c[20];
#elif SHC_RELEASE >= 5101
    unsigned char reserved_0c[4];
#elif SHC_RELEASE == 5010 || SHC_RELEASE == 5028
    unsigned char reserved_0c[8];
#endif
    // 1 while a token is left after a pass's options, the next pass's
    // source name.
    short more_sources;
    // The severity that ends the run, or 0.
    short exit_severity;
    // 1 when argv[2] is the C++ driver's tag.
    short cpp_driver;
    // Counts the options and source names read.
    short parsed_count;
    // The last nonzero driver_flags a pass read.
    unsigned int active_flags;
    // Points at g_opt_ptrs.warn_count.
    int **warning_count_slot;
    // The .stk file argv[1] names, which lists each pass's .cmn file.
    shc_file *stk_fp;
    // The directory the library variable names.
    char *lib_dir;
    // A copy of g_str_usr_tmp. No code reads it.
    char *default_tmp_dir;
    // The banner's version and copyright lines. Each request has a copy of
    // them.
    char *banner_title;
    char *banner_copyright;
    // The map that parse_command_line builds and -ws reads.
    shcprm_arg_offset *cmdline_map;
#if SHC_RELEASE >= 5032
    // The .stk file's name up to its first period. Every request's temp_id
    // points at it. Through R04, make_temp_name puts it in each temporary
    // file's name.
    char *temp_id;
#endif
#if SHC_RELEASE == 5028 || SHC_RELEASE >= 5031
    // The request each pass starts from.
    shc_cmn_info *default_request;
#endif
} shcprm_global_state;

extern shcprm_global_state g_prm;

// The line the lexer scans. From R28 on, the Windows build's
// symbol g_cmdline_buf lies on g_prm.cmdline_buf. The native build lacks
// it, so the name is the member.
#if (SHC_RELEASE == 5028 || SHC_RELEASE >= 5031) && !defined(_MSC_VER)
#define g_cmdline_buf g_prm.cmdline_buf
#else
extern char *g_cmdline_buf;
#endif

// The compiler's own version and copyright lines, which the driver's must
// equal.
extern char g_str_default_ver[];
extern char g_str_default_copyright[];
// The tag the C++ driver passes as argv[2], "_shcplusplus_".
extern char g_str_cpp_tag[];
// " ", which joins the arguments.
extern char g_str_space[];
// "/usr/tmp", or R10's "/usr/tmp/".
extern char g_str_usr_tmp[];
#if SHC_RELEASE >= 5101
// 1 once -logo has printed the banner.
extern int g_logo_shown;
#endif

// Write each pass's request as a .cmn file, then end the run through
// finish_and_exit. -help ends the run where it is read, with
// SHCPRM_STATUS_HELP. A message from SHC_STAGE_STATUS_ERROR to
// SHC_STAGE_STATUS_INTERNAL ends it where it is reported. A pass whose
// driver_flags holds SHC_CMN_TRAILER_ONLY ends it once its .cmn file is
// written. No later source name then gets a .cmn file. Before R01, print
// SHCPRM's phase line to stderr first. From R01 on, the banner waits for
// -logo.
void SHC_CDECL shcprm_main(int argc, char **argv);

// Install the signal handlers, then read the response file argv[1] names.
// Its first line is a count. The lines after it replace argv. The new
// argv[1] is the .stk file, which g_prm.stk_fp opens for writing.
// argv[2] is the driver's tag. argv[3] and argv[4] are the banner's
// version and copyright lines, with each '_' turned back into a space.
// argv[5] is the driver's space, and the user's arguments follow it.
// g_cmdline_buf joins argv[5] and every argument after it, with a space
// before the first and after each.
//
// Every failure ends the run. A response file that can't be read reports
// read_response_argv_file's message. Fewer than five arguments report
// SHCPRM_MSG_MISSING_ARGUMENTS, and a .stk file that won't open reports
// SHC_MSG_OPEN_FAILED. A banner other than the compiler's own reports
// SHC_MSG_VERSION_MISMATCH, except from the C++ driver before R31.
//
// With exactly five arguments, the map's scan reads argv[6], one slot past
// the vector's null. The map then has room for one entry, and its end is
// written past that entry.
void SHC_CDECL parse_command_line(char **argv, int argc);

// Read the options before the first source name into the default request.
// Then make a pass for each source name: read the name and the options
// after it, settle the pass's outputs and paths, and save its request. Each
// pass starts from a copy of the defaults, their warning count included. So
// a warning among the defaults counts in every pass, and a warning after a
// source name only in that name's pass.
void SHC_CDECL run_option_passes(void);

// End the run. Close the .stk file, and free the subcommand files' list,
// the pass's request, the line and its map. The close is not checked, so a
// .stk file that could not be written changes no status.
//
// The run's status is g_prm.exit_severity. When that is 0 and the request
// g_opt_ptrs binds has counted a warning, it is SHC_STAGE_STATUS_WARNING.
// Only the last pass's count is seen, since each pass starts from the
// defaults' count. A nonzero driver_action, SHCPRM_STATUS_HELP or
// SHCPRM_STATUS_TRAILER, replaces a status no worse than a warning. Exit
// with SHC_STAGE_EXIT_CODE of the status.
void SHC_CDECL finish_and_exit(int driver_action);

// Zero the run's severity, flags and more_sources, and bind the warning
// count through g_opt_ptrs. Copy the library directory into g_prm.lib_dir.
// The variable is SHC_LIB, but R26 and R28 read SHCPP_LIB for the C++
// driver. An unset variable reports SHC_MSG_BAD_ENV_VAR, as does a
// value too long. An empty value makes lib_dir "". Point the two request
// pointers at their records and zero both.
void SHC_CDECL init_driver_state(void);

// Keep the pass's driver_flags in g_prm.active_flags when they are
// nonzero. When the kept flags hold SHC_CMN_TRAILER_ONLY, end the run
// through finish_and_exit with SHCPRM_STATUS_TRAILER.
void SHC_CDECL end_pass(void);

// Set g_prm.more_sources when a token is left after the pass's options,
// and clear it at the end of the line. From R01 on, first print the banner
// when the request has -logo, once in the run.
void SHC_CDECL update_more_sources(void);

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5104
#define SHCPRM_GLOBAL_RESERVED 20
#elif SHC_RELEASE >= 5101
#define SHCPRM_GLOBAL_RESERVED 4
#elif SHC_RELEASE == 5010 || SHC_RELEASE == 5028
#define SHCPRM_GLOBAL_RESERVED 8
#else
#define SHCPRM_GLOBAL_RESERVED 0
#endif
SHC_STATIC_ASSERT(sizeof(shcprm_arg_offset) == 4 &&
                      SHC_OFFSETOF(shcprm_global_state, request) == 0x08 &&
                      SHC_OFFSETOF(shcprm_global_state, more_sources) ==
                          0x0c + SHCPRM_GLOBAL_RESERVED &&
                      SHC_OFFSETOF(shcprm_global_state, cmdline_map) ==
                          0x30 + SHCPRM_GLOBAL_RESERVED,
                  shcprm_global_state_layout);
#undef SHCPRM_GLOBAL_RESERVED
#endif

#endif // SHCPRM_DRIVER_H
