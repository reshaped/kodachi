// The demangler's buffers, pools, stacks and scratch texts, and the literals
// it writes.
#include "lnk_demangle.h"
lnk_demangle_buffer g_demangle_result, g_demangle_function, g_demangle_type;
lnk_demangle_block *g_declarator_head, *g_declarator_tail;
lnk_demangle_block *g_argument_type_head, *g_argument_type_tail;
lnk_demangle_names *g_demangle_names;
int g_demangle_name_pos;
char g_parameter_text[DEMANGLE_POOL_BYTES],
    g_component_text[DEMANGLE_POOL_BYTES];
int g_parameter_pos, g_component_pos, g_argument_type_count;
lnk_type_argument g_parameters[DEMANGLE_STACK_ENTRIES],
    g_declarators_stack[DEMANGLE_STACK_ENTRIES],
    g_argument_types[DEMANGLE_STACK_ENTRIES];
const char g_demangle_space[] = " ";

char g_decoded_component[256], g_decoded_class[512];
const char g_demangle_separator[] = "::", g_member_suffix[] = "::*";
lnk_type_argument g_saved_names[DEMANGLE_STACK_ENTRIES];

char g_scope_component[512];

char g_side_qualifiers[1024], g_symbol_qualifiers[1024];
char g_side_scope[1024], g_symbol_scope[1024];
const char g_str_const[] = "const", g_str_volatile[] = "volatile";
const char g_str_operator_sp[] = "operator ";
const char g_str_lparen[] = "(", g_str_rparen[] = ")";
const char g_arg_sep[] = ",", g_enum_prefix[] = "enum ";
const char g_saved_fmt[] = "$$%03d";
