// The instructions: their mnemonics, the qualifiers after a '/', the sizes
// after a '.', and the forms that lead to each one's operand rules.
#include "asmsh_operand.h"
#include "asmsh_option.h"

// A blank size is the default for a statement without a suffix.
const asmsh_suffix g_size_lists[] = {
#include "asmsh/size_lists.inc"
};

// Each qualifier carries the bit used to select an opcode form.
const asmsh_qualifier g_qualifiers[] = {
#include "asmsh/qualifiers.inc"
};

const asmsh_operand_table g_operand_tables[] = {
#include "asmsh/operand_tables.inc"
};

const asmsh_opcode_form g_opcode_forms[] = {
#include "asmsh/opcode_forms.inc"
};

asmsh_opcode g_opcodes[] = {
#include "asmsh/opcodes.inc"
};

short g_opcode_count = sizeof(g_opcodes) / sizeof(g_opcodes[0]);
