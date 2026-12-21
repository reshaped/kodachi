// The macro processor's tables: the classes of bytes in names, arguments
// and strings, the string functions, and the conditionals' and the
// iterations' directives.
#include "asmsh/text.h"
#include "asmsh_macro.h"

// By a byte's class in g_name_class plus 1: whether it can start a name,
// and what it means after a name, after a plain argument and after a
// quoted one.
char g_quote_following[] = {
#include "asmsh/quote_following.inc"
};
char g_name_initial[] = {
#include "asmsh/name_initial.inc"
};
char g_name_following[] = {
#include "asmsh/name_following.inc"
};
char g_argument_end[] = {
#include "asmsh/argument_end.inc"
};

char g_name_class[128] = {
#include "asmsh/name_class.inc"
};

char g_macro_classes[128] = {
#include "asmsh/macro_classes.inc"
};

char g_quote_end[128] = {
#include "asmsh/quote_end.inc"
};

// The two bytes that end an argument, by the EXPAND_ mode. Nothing reads
// the third.
unsigned char g_macro_delimiters[5][4] = {
#include "asmsh/macro_delimiters.inc"
};

asmsh_string_function *g_string_function_handlers[] = {macro_len, macro_instr,
                                                       macro_substr};

char g_relations[6][3] = {
#include "asmsh/relations.inc"
};

// Each row is a state, and each column a STEP_ value.
const signed char g_condition_next[CONDITION_STATES][CONDITION_STEPS] = {
#include "asmsh/condition_next.inc"
};
const signed char g_condition_action[CONDITION_STATES][CONDITION_STEPS] = {
#include "asmsh/condition_action.inc"
};
const signed char g_condition_active[CONDITION_STATES][CONDITION_STEPS] = {
#include "asmsh/condition_active.inc"
};

// The directives a capture looks for, and what each means to an .AWHILE's
// capture and an .AREPEAT's, with its length.
char g_iteration_directives[5][9] = {
#include "asmsh/iteration_directives.inc"
};
char g_iteration_codes[5][3] = {
#include "asmsh/iteration_codes.inc"
};

const char g_expansion_trace[] = TEXT_EXPANSION_TRACE;
