// The mangler's node pool and texts, and the scanner's keywords. Here too are
// the tables of type codes, operators and special names, which the demangler
// reads.
#include "lnk/text.h"
#include "lnk_demangle.h"
int g_mangle_used, g_text_used, g_mangle_pos, g_argument_index;
lnk_mangle_node g_mangle_nodes[500];
lnk_type_argument g_type_arguments[ARGUMENT_ENTRIES];
char g_mangle_text[10000], g_token_text[512], g_mangled_name[1024],
    g_mangle_input[1024];
char g_qualified_name[1024], g_component[1024], g_component_list[1024],
    g_length_name[1024];
char g_wrapped_name[1024], g_suffix_buffer[1024], g_separator_buffer[1024];
char g_argument_text[1024], g_type_key[1024], g_reference_key[1024];
const char *g_token_value;
const char g_mangle_error[] = "800", g_void_code[] = "v",
           g_constructor[] = "___ct__";
const char g_name_sep[] = "__", g_underscore[] = "_";
const char g_depth_format[] = "Q%d__", g_length_format[] = "%d",
           g_reference_format[] = "T%d";

// g_mangle_tags gives each byte that begins a type code its class, which
// tag_class returns.
const lnk_mangle_tag g_mangle_tags[LNK_TAG_COUNT] = {
#include "lnk/mangle_tags.inc"
};
const lnk_keyword g_modifiers[LNK_MODIFIER_COUNT] = {
#include "lnk/modifiers.inc"
};
const lnk_keyword g_builtin_types[LNK_BUILTIN_COUNT] = {
#include "lnk/builtin_types.inc"
};
const lnk_keyword g_declarators[LNK_DECLARATOR_COUNT] = {
#include "lnk/declarators.inc"
};
const lnk_keyword g_specials[LNK_SPECIAL_COUNT] = {
#include "lnk/specials.inc"
};
const lnk_keyword g_operators[LNK_OPERATOR_COUNT] = {
#include "lnk/operators.inc"
};
const lnk_keyword g_keywords[LNK_KEYWORD_COUNT] = {
#include "lnk/keywords.inc"
};
const lnk_default_type g_default_types[DEFAULT_TYPE_COUNT] = {
#include "lnk/default_types.inc"
};

const char g_bad_rule[] = TEXT_BAD_RULE;
short g_identifier_status;

const char g_destructor[] = "___dt__";
