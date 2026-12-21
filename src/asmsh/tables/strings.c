// The strings and small tables that asmsh_tables.h declares. Where R26's
// image holds one string for several of them, each has its own here, as
// in R10's.
#include "asmsh/text.h"
#include "asmsh_tables.h"
#include "asmsh_types.h"

// The modes each file is opened in.
const char g_first_read_mode[] = "r", g_primary_read_mode[] = "r";
const char g_explicit_source_mode[] = "r", g_implicit_source_mode[] = "r";
const char g_source_open_mode[] = "r", g_source_resume_mode[] = "r";
const char g_initial_include_mode[] = "r", g_search_include_mode[] = "r";
const char g_sub_scan_mode[] = "r", g_sub_read_mode[] = "r";
const char g_ws_scan_mode[] = "r", g_ws_read_mode[] = "r";
const char g_listing_write_mode[] = "w", g_expansion_write_mode[] = "w";
const char g_expand_write_mode[] = "w";
const char g_log_probe_mode[] = "w", g_log_open_mode[] = "w";
const char g_packet_write_mode[] = "w", g_object_write_mode[] = "w";
const char g_packet_read_mode[] = "r";
const char g_obj_probe_read[] = "r", g_obj_probe_write[] = "w";
const char g_lis_probe_read[] = "r", g_lis_probe_write[] = "w";

const char g_listing_line_format[] = "%s\n";
const char g_expansion_line_format[] = "%s\n";

const unsigned char g_first_end_source[8] = TEXT_FIRST_END_SOURCE;

// The extensions.
const unsigned char g_source_suffix[] = ".SRC";
const unsigned char g_option_obj_suffix[] = ".OBJ";
const unsigned char g_option_obj_extension[] = "OBJ";
const unsigned char g_option_lis_suffix[] = ".LIS";
const unsigned char g_option_lis_extension[] = "LIS";
const unsigned char g_expand_suffix[] = ".EXP", g_expand_extension[] = "EXP";
const unsigned char g_default_expand_suffix[] = ".EXP";
const unsigned char g_object_suffix[] = ".OBJ";
const unsigned char g_listing_suffix[] = ".LIS";
unsigned char g_temp_suffix[] = ".TMP", g_line_temp_suffix[] = ".TMP";
unsigned char g_spill_temp_suffix[] = ".TMP";

// The CPUs' names.
const char g_cpu_sh1[] = "SH1", g_cpu_sh2[] = "SH2", g_cpu_sh3[] = "SH3";
const char g_cpu_sh4[] = "SH4", g_cpu_7000[] = "7000", g_cpu_7600[] = "7600";
const char g_cpu_sh3e[] = "SH3E", g_cpu_sh2e[] = "SH2E";
const char g_cpu_shdsp[] = "SHDSP", g_cpu_sh3dsp[] = "SH3DSP";
const char g_shcpu_sh1[] = "SH1", g_shcpu_sh2[] = "SH2";
const char g_shcpu_sh3[] = "SH3", g_shcpu_sh4[] = "SH4";
const char g_shcpu_7000[] = "7000", g_shcpu_7600[] = "7600";
const char g_shcpu_sh3e[] = "SH3E", g_shcpu_sh2e[] = "SH2E";
const char g_shcpu_shdsp[] = "SHDSP";
const char g_shcpu_sh3dsp[] = "SH3DSP";
const char g_cpu_environment[] = "SHCPU";

const char g_big_order[] = "BIG", g_little_order[] = "LITTLE";
const char g_scope_on[] = "ON", g_scope_off[] = "OFF";
const char g_ws_key[] = "WS", g_filename_separator[] = ",";
char g_object_keyword[] = "OBJECT";

const char g_octal_limit[] = "37777777777";
const char g_option_decimal_limit[] = "4294967295";
const char g_line_maximum[] = "65535";

const char g_logged_copyright[] = TEXT_LOGGED_COPYRIGHT;
const char g_logged_company[] = TEXT_LOGGED_COMPANY;
const char g_logged_license[] = TEXT_LOGGED_LICENSE;

const char g_setc_start[] = TEXT_SETC_START, g_setc_end[] = TEXT_SETC_END;
const char g_getstr_start[] = TEXT_GETSTR_START;
const char g_getstr_set[] = TEXT_GETSTR_SET;
const char g_getstr_return[] = TEXT_GETSTR_RETURN;

// Each name is padded with spaces to six bytes, and its length counts its
// letters.
const char g_macro_end_names[][7] = {
#include "asmsh/macro_end_names.inc"
};
const char g_macro_end_lengths[] = {
#include "asmsh/macro_end_lengths.inc"
};

// Each column is the loop's state before the statement. Every kind leads
// to the same states.
const signed char g_loop_transitions[][7] = {
#include "asmsh/loop_transitions.inc"
};
const signed char g_loop_errors[][7] = {
#include "asmsh/loop_errors.inc"
};
