// The initialized data that the native and Windows builds both compile,
// all but the message table in messages.c.
#include "cnvs/text.h"
#include "cnvs_driver.h"

int g_page_cursor = -1; // The first record starts a page.
const char g_mode_wb[] = "wb";
const char g_mode_rb[] = "rb";

// An address width of 2 to 4 bytes indexes these tables, so entries 0
// and 1 go unread. The original's tables have no entry 0. Their index 0
// falls on a word of other data, just before the "" entry. Here a 0
// takes that word's place.
const char *g_elf_ends[] = {
#include "cnvs/elf_ends.inc"
};
const char *g_elf_data_types[] = {
#include "cnvs/elf_data_types.inc"
};
const char *g_elf_s9 = "S9";
const char *g_sysrof_data_types[] = {
#include "cnvs/sysrof_data_types.inc"
};
const char *g_sysrof_ends[] = {
#include "cnvs/sysrof_ends.inc"
};
const char *g_sysrof_s9 = "S9";
const char *g_header_template = TEXT_HEADER_TEMPLATE;

const cnvs_option g_options[CNVS_OPTION_COUNT] = {
#include "cnvs/options.inc"
};
const char g_extensions[][5] = {
#include "cnvs/extensions.inc"
};
const char g_response_separator[] = " ";
const char g_response_mode[] = "r";
const char g_elf_magic[] = "ELF";

const char *g_banner_title = TEXT_BANNER_TITLE;
const char *g_banner_copyright = TEXT_BANNER_COPYRIGHT;
const char *g_banner_license = TEXT_BANNER_LICENSE;
const char *g_banner_system = TEXT_BANNER_SYSTEM;
const char *g_completed = TEXT_COMPLETED;
const char *g_aborted = TEXT_ABORTED;
const char g_exit_message[] = TEXT_EXIT_MESSAGE;
const char g_banner_format[] = TEXT_BANNER_FORMAT;
