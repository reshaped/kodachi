// The strings of the standalone tables that no other header owns: the
// modes each file is opened in, the extensions that names get, the CPUs'
// names and the words of options and directives (tables/strings.c).
//
// The originals have these as the literals of their code. Where several
// hold one text, R26's image keeps them in the same bytes, and R10's gives
// each use its own, so each has a name here.
#ifndef ASMSH_TABLES_H
#define ASMSH_TABLES_H

#include "asmsh_abi.h"

// "r", as each reader opens its file: the primary input in the first pass
// and the second, an input file's probe with its extension given and
// without, an include file and its return, the include's probes, and the
// two readings of a -SUBCOMMAND file and of a -WS file.
extern const char g_first_read_mode[], g_primary_read_mode[];
extern const char g_explicit_source_mode[], g_implicit_source_mode[];
extern const char g_source_open_mode[], g_source_resume_mode[];
extern const char g_initial_include_mode[], g_search_include_mode[];
extern const char g_sub_scan_mode[], g_sub_read_mode[];
extern const char g_ws_scan_mode[], g_ws_read_mode[];

// "w", as each writer opens its file: the listing, the -EXPAND file and
// its probe, the log's probe and the log, the packets' queue and the object
// file. Then "r" for the packets' queue, and "r" and "w" for the probes of
// OBJECT= and LIST=.
extern const char g_listing_write_mode[], g_expansion_write_mode[];
extern const char g_expand_write_mode[];
extern const char g_log_probe_mode[], g_log_open_mode[];
extern const char g_packet_write_mode[], g_object_write_mode[];
extern const char g_packet_read_mode[];
extern const char g_obj_probe_read[], g_obj_probe_write[];
extern const char g_lis_probe_read[], g_lis_probe_write[];

// "%s\n", as the listing and the -EXPAND file print a line.
extern const char g_listing_line_format[], g_expansion_line_format[];

// R10's copy of " .END ;" for the first pass's reader.
extern const unsigned char g_first_end_source[8];

// The extensions that names get. A suffix has the dot. An extension lacks it,
// for a name that already ends in a dot. The first seven complete an input's
// name, ".SRC", and the names that OBJECT=, LIST= and EXPAND= give, ".OBJ",
// ".LIS" and ".EXP". The rest make default names: -EXPAND's, the object
// file's, the listing's, and the three kinds of temporary names, ".TMP". A
// suffix takes SUFFIX_BYTES with its terminator.
#define SUFFIX_BYTES 5
extern const unsigned char g_source_suffix[];
extern const unsigned char g_option_obj_suffix[], g_option_obj_extension[];
extern const unsigned char g_option_lis_suffix[], g_option_lis_extension[];
extern const unsigned char g_expand_suffix[], g_expand_extension[];
extern const unsigned char g_default_expand_suffix[];
extern const unsigned char g_object_suffix[], g_listing_suffix[];
extern unsigned char g_temp_suffix[], g_line_temp_suffix[];
extern unsigned char g_spill_temp_suffix[];

// The CPUs' names as -CPU compares them, the same names as the reader of
// the SHCPU variable compares them, and the variable's name.
extern const char g_cpu_sh1[], g_cpu_sh2[], g_cpu_sh3[], g_cpu_sh4[];
extern const char g_cpu_7000[], g_cpu_7600[], g_cpu_sh3e[], g_cpu_sh2e[];
extern const char g_cpu_shdsp[], g_cpu_sh3dsp[];
extern const char g_shcpu_sh1[], g_shcpu_sh2[];
extern const char g_shcpu_sh3[], g_shcpu_sh4[];
extern const char g_shcpu_7000[], g_shcpu_7600[];
extern const char g_shcpu_sh3e[], g_shcpu_sh2e[];
extern const char g_shcpu_shdsp[], g_shcpu_sh3dsp[];
extern const char g_cpu_environment[];

// The words of .ENDIAN and .DEBUG, "WS", the ',' that joins the lines of a
// -SUBCOMMAND file, and SECRET_OPTION's "OBJECT".
extern const char g_big_order[], g_little_order[];
extern const char g_scope_on[], g_scope_off[];
extern const char g_ws_key[], g_filename_separator[];
extern char g_object_keyword[];

// The largest octal and decimal numbers of 32 bits, as -ASSIGNA compares
// digits, and the largest line .LINE takes, "65535".
extern const char g_octal_limit[], g_option_decimal_limit[];
extern const char g_line_maximum[];

// The log file's lines after its first, which are the banner's last three.
extern const char g_logged_copyright[], g_logged_company[];
extern const char g_logged_license[];

// What trace_macro is passed.
extern const char g_setc_start[], g_setc_end[];
extern const char g_getstr_start[], g_getstr_set[], g_getstr_return[];

// The names match_macro_end compares, ".ENDM", ".END" and ".MACRO", and
// their lengths.
extern const char g_macro_end_names[][7], g_macro_end_lengths[];

// What track_loop_statement does in each LOOP_ state, by the statement's
// TRACK_ kind less 1: the state it leads to, and whether it reports
// ASMSH_ILLEGAL_DIRECTIVE_IN_REPEAT_LOOP.
extern const signed char g_loop_transitions[][7], g_loop_errors[][7];

#endif // ASMSH_TABLES_H
