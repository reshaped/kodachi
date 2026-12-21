// The names process_name knows: the registers of every CPU, and the
// operators and '$' that it reads as names.
#include "asmsh_expression.h"
#include "asmsh_option.h"
#include "asmsh_statement.h"

asmsh_register_name g_register_names[] = {
#include "asmsh/register_names.inc"
};

int g_register_count = sizeof(g_register_names) / sizeof(g_register_names[0]);

// Each code's term, the kind of register, its number and its width. A
// code no register has is 0, as are A0G, A1, A1G, M0 and M1.
asmsh_register_token g_register_tokens[256] = {
#include "asmsh/register_tokens.inc"
};
