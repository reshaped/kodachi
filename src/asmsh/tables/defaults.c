// The state a run starts in, before its options.
#include "asmsh_elf.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_operand.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

int g_pending_token = TOKEN_NONE, g_saved_token = TOKEN_NONE;
unsigned char g_parse_flags = PARSE_FINISHED;
int g_expression_mode = EXPRESSION_PLAIN;
int g_parse_width = 4;
char g_required_suffix = 'S';
char g_default_radix = RADIX_DECIMAL;
unsigned char g_rewind_lines = 1;
unsigned char g_pass = 1;

// The attribute record's target bytes before .CPU or -CPU sets them.
unsigned char g_processor_id = 8, g_module_flags = 32, g_address_bits = 32;
unsigned char g_cpu = CPU_SH1;
unsigned char g_default_order = ENDIAN_BIG;
// Without -EUC or -SJIS, the source is Shift JIS.
char g_input_code = INPUT_UNSET, g_effective_code = CODE_SJIS;
signed char g_elf_scope_mode = SCOPE_PRIMARY;
unsigned int g_literal_options_mask = 0xffffffffU;
short g_page_lines = 60, g_page_columns = 132;
unsigned char g_width_a = 1, g_width_b = 1;

short g_pool_block_size = 1024;

// Unused classes keep their slots with size zero. For BLOCK_CONDITION_VALUE,
// acquire_block rounds 262 bytes up to 264, the size of asmsh_condition_value.
#define CLASS(bytes) {NULL, bytes, CLEARED_BY_HALVES}
asmsh_block_class g_block_classes[BLOCK_CLASSES] = {
    CLASS(0), CLASS(0), CLASS(0), CLASS(0), CLASS(0), CLASS(0),
    CLASS(262),
    CLASS(0),
    CLASS(sizeof(asmsh_macro_call)),
    CLASS(sizeof(asmsh_macro_value)),
    CLASS(sizeof(asmsh_macro_definition)),
    CLASS(sizeof(asmsh_variable)),
    CLASS(sizeof(asmsh_macro_parameter)),
    CLASS(sizeof(asmsh_macro_block)),
    CLASS(0), CLASS(0),
    CLASS(sizeof(asmsh_source)),
    CLASS(sizeof(asmsh_conditional)),
    CLASS(sizeof(asmsh_iteration)),
    CLASS(sizeof(asmsh_while_condition))};
#undef CLASS
