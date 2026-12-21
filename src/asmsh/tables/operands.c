// The rules that take an instruction's operands, the fields they fill and
// the templates the fields go into. g_operand_tables gives each
// instruction's first rule list.
#include "asmsh_operand.h"

// A length byte followed by the two instruction bytes, high byte first.
const unsigned char g_operand_templates[][3] = {
#include "asmsh/operand_templates.inc"
};

const asmsh_operand_field g_operand_fields[] = {
#include "asmsh/operand_fields.inc"
};

// Only FMAC takes a third operand.
const asmsh_operand_rule g_third_operand_rules[] = {
#include "asmsh/third_operand_rules.inc"
};

const asmsh_operand_rule g_second_operand_rules[] = {
#include "asmsh/second_operand_rules.inc"
};

// A rule either fills fields in a template or names the next operand list.
const asmsh_operand_rule g_operand_rules[] = {
#include "asmsh/operand_rules.inc"
};
