// The command line's tables: the options and the words they take, the
// characters of numbers and names, and the banner, the log's lines and the
// messages.
#include "asmsh/text.h"
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_source.h"

// Names are padded with spaces. A zero row ends each list.
asmsh_option g_options[] = {
#include "asmsh/options.inc"
};

asmsh_option g_show_items[] = {
#include "asmsh/show_items.inc"
};

asmsh_option g_endian_options[] = {
#include "asmsh/endian_options.inc"
};

asmsh_option g_abort_options[] = {
#include "asmsh/abort_options.inc"
};

asmsh_option g_outcode_options[] = {
#include "asmsh/outcode_options.inc"
};

asmsh_option g_debug_options[] = {
#include "asmsh/debug_options.inc"
};

asmsh_option g_round_options[] = {
#include "asmsh/round_options.inc"
};

asmsh_option g_denormal_options[] = {
#include "asmsh/denormal_options.inc"
};

asmsh_literal_option g_literal_options[] = {
#include "asmsh/literal_options.inc"
};

const asmsh_literal_instruction g_literal_instructions[] = {
#include "asmsh/literal_instructions.inc"
};

const char g_code_table[][3] = {
#include "asmsh/code_table.inc"
};

#define OCTET(macro, i)                                                        \
    macro(i), macro((i) + 1), macro((i) + 2), macro((i) + 3), macro((i) + 4),  \
        macro((i) + 5), macro((i) + 6), macro((i) + 7)
#define BYTES(macro, i)                                                        \
    OCTET(macro, i), OCTET(macro, (i) + 8), OCTET(macro, (i) + 16),            \
        OCTET(macro, (i) + 24), OCTET(macro, (i) + 32),                        \
        OCTET(macro, (i) + 40), OCTET(macro, (i) + 48), OCTET(macro, (i) + 56)

#define BINARY (DIGIT_BINARY | DIGIT_OCTAL | DIGIT_DECIMAL | DIGIT_HEX)
#define OCTAL (DIGIT_OCTAL | DIGIT_DECIMAL | DIGIT_HEX)
#define DECIMAL (DIGIT_DECIMAL | DIGIT_HEX)
#define RADIXES(c)                                                             \
    ((c) == '0' || (c) == '1'   ? BINARY                                       \
     : (c) >= '2' && (c) <= '7' ? OCTAL                                        \
     : (c) == '8' || (c) == '9' ? DECIMAL                                      \
     : (c) >= 'A' && (c) <= 'F' ? DIGIT_HEX                                    \
                                : 0)
signed char g_digit_flags[256] = {BYTES(RADIXES, 0), BYTES(RADIXES, 64),
                                  BYTES(RADIXES, 128), BYTES(RADIXES, 192)};
#undef RADIXES
#undef DECIMAL
#undef OCTAL
#undef BINARY

#define NAME_BYTE(c)                                                           \
    (((c) >= 'A' && (c) <= 'Z') || ((c) >= 'a' && (c) <= 'z') || (c) == '_' || \
             (c) == '$'                                                        \
         ? STARTS_NAME | FOLLOWS_NAME                                          \
     : (c) >= '0' && (c) <= '9' ? FOLLOWS_NAME                                 \
                                : 0)
unsigned char g_name_flags[256] = {BYTES(NAME_BYTE, 0), BYTES(NAME_BYTE, 64),
                                   BYTES(NAME_BYTE, 128),
                                   BYTES(NAME_BYTE, 192)};
#undef NAME_BYTE
#undef BYTES
#undef OCTET

const char g_line_format[] = "%s\n";
#if SHC_RELEASE == 5010
const char g_log_line_format[] = "%s\n";
#endif
const char g_status_format[] = TEXT_STATUS_FORMAT;
const char g_ws_separator[] = ",";

const char g_assembler_version[] = TEXT_ASSEMBLER_VERSION;
const char g_copyright_year[] = TEXT_COPYRIGHT_YEAR;
const char g_banner_version[] = TEXT_BANNER_VERSION;
const char g_logged_version[] = TEXT_LOGGED_VERSION;
const char g_banner_copyright[] = TEXT_BANNER_COPYRIGHT;
const char g_banner_company[] = TEXT_BANNER_COMPANY;
const char g_banner_license[] = TEXT_BANNER_LICENSE;

const char g_missing_input[] = TEXT_MISSING_INPUT;
const char g_open_error[] = TEXT_OPEN_ERROR;
const char g_invalid_command[] = TEXT_INVALID_COMMAND;
const char g_memory_error[] = TEXT_MEMORY_ERROR;
