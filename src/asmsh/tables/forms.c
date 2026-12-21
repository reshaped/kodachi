// match_operand_rule compares an operand's signature against these forms.
// The assembler emits g_invalid_instruction for a rejected statement.
#include "asmsh_operand.h"

const short g_operand_attributes[32] = {
#include "asmsh/operand_attributes.inc"
};

const short g_operand_metadata[12] = {
#include "asmsh/operand_metadata.inc"
};

// The last form has every bit set, including both pointers.
const asmsh_operand_form g_operand_forms[] = {
#include "asmsh/operand_forms.inc"
};

const char g_invalid_instruction[3] = {
#include "asmsh/invalid_instruction.inc"
};
