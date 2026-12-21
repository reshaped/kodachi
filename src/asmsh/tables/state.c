// The initialized data that no table of its own holds: the constants of
// the object file, the .DWF file, the numbers, the literal pools and the
// REPEAT loops, and the variables that start with a value or point into
// the state.
#include "asmsh/text.h"
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_literal.h"
#include "asmsh_macro.h"
#include "asmsh_number.h"
#include "asmsh_operand.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

// Counted names: a length byte, then the text.
const signed char *g_assembler_name = (const signed char *)"\004A_SH";
const signed char *g_unit_producer = (const signed char *)"\002SH";

const signed char g_kind_defaults[KIND_COUNT] = {1, 0, 1, 0, 0, 0,
                                                 0, 0, 1, 1, 1};

const char g_elf_extension[] = ".DWF", g_elf_write_mode[] = "wb";
const char g_elf_read_mode[] = "rb", g_elf_producer[] = "A_SH";
const unsigned char g_elf_terminator[4] = {0, 0, 0, 4};
const unsigned char g_elf_scope_end[4] = {0, 0, 0, 4};
const unsigned char g_elf_empty_line[14] = {0, 0, 0, 0, 0xff, 0xff};
const unsigned char g_elf_empty_header[8] = {0,    0,    0,    22,
                                             0xff, 0xff, 0xff, 0xff};
const int g_elf_record_sizes[] = {
#include "asmsh/elf_record_sizes.inc"
};
const char *g_elf_section_names[] = {
#include "asmsh/elf_section_names.inc"
};

// Each name's offset follows the name before it and its terminator.
int g_elf_name_offsets[] = {
#include "asmsh/elf_name_offsets.inc"
};

const char g_decimal_limit[] = "4294967295";
const char g_alt_decimal_limit[] = "2147483648";
const asmsh_value g_cross_limit = {0xffffU, 0};
const asmsh_value g_zero = {0, 0};
const char g_single_marker[] = "s ", g_double_marker[] = "d ";
const asmsh_mantissa g_single_ulp = {0x100, 0, 0};
const asmsh_mantissa g_double_ulp = {0, 0x800, 0};

asmsh_size_suffix g_size_suffixes[] = {{"B", 1, 0}, {"W", 2, 1}, {"L", 4, 2},
                                       {"b", 1, 0}, {"w", 2, 1}, {"l", 4, 2}};
int g_size_suffix_count = sizeof(g_size_suffixes) / sizeof(g_size_suffixes[0]);

// By OP_ code, the class of each operator, or -1 for none.
const int g_evaluation_classes[] = {
#include "asmsh/evaluation_classes.inc"
};

const asmsh_evaluation_rule g_evaluation_rules[3][4] = {
#include "asmsh/evaluation_rules.inc"
};

char g_queued_literal_name[LITERAL_NAME_BYTES + 1] = "_$$     ";
char g_literal_name[LITERAL_NAME_BYTES + 1] = "_$$     ";
const char g_literal_format[] = "%05.5ld";
const unsigned short g_pool_branch_code = 0xa000, g_pool_nop_code = 9;
const unsigned short g_pool_alignment_code = 0;

const unsigned short g_ldrs_code = 0x8c00, g_ldre_code = 0x8e00;
const unsigned short g_setrc_imm = 0x8200, g_setrc_reg = 0x4014;
const char g_setrc_imm_text[] = TEXT_SETRC_IMM_TEXT;
const char g_setrc_reg_text[] = TEXT_SETRC_REG_TEXT;
const char g_setrc_suffix[] = TEXT_SETRC_SUFFIX;
const char g_repeat_opcode[] = TEXT_REPEAT_OPCODE;

const char g_string_functions[][8] = {
#include "asmsh/string_functions.inc"
};

const unsigned char g_end_source[8] = TEXT_END_SOURCE;
const char g_fatal_prefix[] = TEXT_FATAL_PREFIX;
#if SHC_RELEASE == 5010
const char g_diagnostic_format[] = "%s\n";
#endif
const char g_truncation_warning[] = TEXT_TRUNCATION_WARNING;
const char g_binary_suffix[] = "b";

char *g_months[12] = {
#include "asmsh/months.inc"
};

signed char g_branch = BRANCH_ASSEMBLED;

// Each buffer's first byte is a blank in the image.
asmsh_stream_state g_stream_state = {
    0, {0, 0, 0}, {0, 0, 0}, {{' '}, {' '}, {' '}}};

asmsh_section g_initial_section = {
    NULL,   NULL,   0,      SECTION_CODE | SECTION_LOW_BITS,
    {0, 0}, {0, 0}, {0, 4}, {0, 0},
    0,      0,      NULL,   0,
    0,      NULL,   NULL,   0};

int g_initial_operand_count = OPERAND_CONTEXTS;
asmsh_operand_context *g_operand_base = g_operand_pool;
asmsh_operand_context *g_initial_operand_last =
    g_operand_pool + OPERAND_CONTEXTS - 1;

asmsh_dsp_encoding g_dsp_encoding = {
    0,
    0,
    {g_dsp_operation_slots, g_dsp_operation_slots + 1, g_dsp_transfer_slots,
     g_dsp_transfer_slots + 1},
    0,
    0,
    0,
    0};

char *g_diagnostic_path = g_diagnostic_buffer;
#if defined(_MSC_VER)
// The originals hold g_path_pending and g_next_path together, as
// g_pending_path.
asmsh_pending_path g_pending_path = {0, g_next_buffer};
#else
int g_path_pending;
char *g_next_path = g_next_buffer;
#endif
