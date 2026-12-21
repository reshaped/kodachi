// parse_mangle, yacc's parser for the mangler's grammar, and its tables. Its
// actions build the mangled name from the encoders in mangle.c.
#include "lnk/text.h"
#include "lnk_crt.h"
#include "lnk_mangle.h"

// The originals' parser stacks start with STACK_CHUNK entries and grow by as
// many. ERROR_TOKEN is yacc's error token, which no state shifts.
#define STACK_CHUNK 150
#define ERROR_TOKEN 256

// parse_value is a parser stack value. It holds a token's text once shifted,
// or a node list once a rule's action sets it.
typedef union parse_value {
    const char *text;
    lnk_mangle_node *node;
} parse_value;

#if defined(_MSC_VER)
// The originals keep yacc's tables and state in these globals. A state whose
// g_yy_base is above -1000 has shifts. The token plus its g_yy_base indexes
// g_yy_actions. The entry there is the next state if that state's g_yy_check
// is the token. g_yy_check holds the symbol that enters each state, with a
// nonterminal negated. A state that doesn't shift reduces the rule
// g_yy_default gives. A default of 0 is a syntax error, and -2 looks the
// token up in g_yy_exceptions. g_yy_symbol is a rule's left side. g_yy_length
// is twice the rule's length, plus 1 when the rule has an action.
extern int g_yy_token;
extern int *g_yy_stack, *g_yy_state_top;
extern parse_value *g_yy_values, *g_yy_value_top, g_yy_result;
extern int g_yy_state, g_yy_rule, g_yy_errors, g_yy_errflag;
extern int g_yy_actions[], g_yy_base[], g_yy_goto[], g_yy_symbol[],
    g_yy_length[], g_yy_check[], g_yy_default[];
extern lnk_mangle_node *g_yy_first, *g_yy_second, *g_yy_third;
extern int g_yy_failed;

// Free both stacks and return status.
#define QUIT(status)                                                           \
    do {                                                                       \
        stock_free(g_yy_stack);                                                \
        stock_free(g_yy_values);                                               \
        return (status);                                                       \
    } while (0)

// Read a token into g_yy_token unless one waits there. A negative token from
// yylex reads as 0, the end.
#define FETCH()                                                                \
    do {                                                                       \
        if (g_yy_token < 0 && (g_yy_token = yylex()) < 0)                      \
            g_yy_token = 0;                                                    \
    } while (0)

// Set state to where nonterminal k leads from the state on top, *sp. j is
// k's g_yy_goto. The entry at j + *sp + 1 is that state if g_yy_check marks
// it with -k. Otherwise the entry at j is k's default.
#define GOTO_STATE()                                                           \
    do {                                                                       \
        if ((i = j + *sp + 1) >= LNK_ACTION_COUNT ||                           \
            g_yy_check[state = g_yy_actions[i]] != -k)                         \
            state = g_yy_actions[j];                                           \
    } while (0)
#endif

// Give node x the text code.
#define RENAME(x, code)                                                        \
    do {                                                                       \
        (x)->text = (code);                                                    \
        (x)->length = (int)strlen(code);                                       \
    } while (0)

// A row holds a state's g_yy_base, g_yy_check and g_yy_default, as described
// above. R10 has one more state, 48, which the bool token enters. The token is
// 274, and the state reduces rule 69, bool's.
const parse_state g_parser_states[113 + LNK_BOOL_RULE] = {
#include "lnk/parser_states.inc"
};

// A row holds a rule's left side, as g_yy_symbol does, and the number of
// symbols on its right. Rules 60 to 69, char to void and a qualified type
// name, have the same row. R10 adds bool's rule as 69, with that row too.
const production g_parser_rules[91 + LNK_BOOL_RULE] = {
#include "lnk/parser_rules.inc"
};

// g_parser_actions holds g_yy_actions, the states that shifts and gotos lead
// to. g_parser_goto_base holds g_yy_goto: where each nonterminal's gotos
// begin in g_parser_actions, with its default state first.
const short g_parser_actions[LNK_ACTION_COUNT] = {
#include "lnk/parser_actions.inc"
};
const short g_parser_goto_base[38] = {
#include "lnk/parser_goto_base.inc"
};

const char g_yy_ptr_code[] = "P", g_yy_ref_code[] = "R";
const char g_yy_call_code[] = "___cl__", g_yy_bracket_code[] = "___vc__";
const char g_yy_new_code[] = "___nwvc__", g_yy_delete_code[] = "___dlvc__";

// State 1's exception list, as parse_mangle reads it: token 0 accepts, and
// any other token is an error.
int g_yy_exceptions[6] = {
#include "lnk/yy_exceptions.inc"
};
const char g_yy_out_of_memory[] = TEXT_YY_OUT_OF_MEMORY;
const char g_yy_stack_error[] = TEXT_YY_STACK_ERROR;
const char g_yy_syntax_error[] = TEXT_YY_SYNTAX_ERROR;

int SHC_CDECL parse_mangle(void)
{
#if !defined(_MSC_VER)
    // The native build parses on fixed stacks, with one entry per byte of
    // g_mangle_input. It returns 1 for a parse deeper than that. Its locals
    // take the originals' global names, which the actions below share. A row
    // of g_parser_states holds a state's g_yy_base, g_yy_check and
    // g_yy_default. g_parser_rules holds each rule's g_yy_symbol and length,
    // without the action bit.
    int stack[sizeof(g_mangle_input)];
    parse_value g_yy_values[sizeof(g_mangle_input)], g_yy_result, *v;
    int top = 0, g_yy_token = -1, state, index, g_yy_rule, g_yy_failed;
    lnk_mangle_node *g_yy_first, *g_yy_second, *g_yy_third;
    stack[0] = 0;
    g_yy_values[0].node = NULL;
host_next:
    state = stack[top];
    if (g_parser_states[state].base > -1000) {
        if (g_yy_token < 0) {
            g_yy_token = yylex();
        }
        index = g_parser_states[state].base + g_yy_token;
        if (index >= 0 && index < LNK_ACTION_COUNT &&
            g_parser_states[g_parser_actions[index]].check == g_yy_token) {
            if (++top == (int)sizeof(g_mangle_input)) {
                return 1;
            }
            stack[top] = g_parser_actions[index];
            g_yy_values[top].text = g_token_value;
            g_yy_token = -1;
            goto host_next;
        }
    }
    g_yy_rule = g_parser_states[state].reduction;
    // The native build reads state 1's list in g_yy_exceptions at fixed
    // indexes, since it is the only one.
    if (g_yy_rule == -2) {
        if (g_yy_token < 0) {
            g_yy_token = yylex();
        }
        if (state != g_yy_exceptions[1]) {
            return 1;
        }
        index = g_yy_token == g_yy_exceptions[2] ? 3 : 5;
        return g_yy_exceptions[index] < 0 ? 0 : 1;
    }
    if (!g_yy_rule) {
        // No state shifts ERROR_TOKEN, so the originals' error recovery
        // returns 1 too.
        yyerror(g_yy_syntax_error);
        return 1;
    }
    g_yy_failed = 0;
    v = g_yy_values + top;
    g_yy_result = g_yy_values[top];
    top -= g_parser_rules[g_yy_rule].length;
    {
        int lhs = g_parser_rules[g_yy_rule].symbol;
        int first = g_parser_goto_base[lhs];
        index = first + stack[top] + 1;
        if (index >= LNK_ACTION_COUNT ||
            g_parser_states[g_parser_actions[index]].check != -lhs) {
            index = first;
        }
        state = g_parser_actions[index];
    }
#else
    unsigned size = STACK_CHUNK;
    register int n, k;
    register parse_value *v;
    register int state, i, r;
    register parse_value *vp;
    register int *sp;
    register int j;
    g_yy_values =
        (parse_value *)stock_malloc(STACK_CHUNK * sizeof(parse_value));
    g_yy_stack = (int *)stock_malloc(STACK_CHUNK * sizeof(int));
    if (!g_yy_values || !g_yy_stack) {
        yyerror(g_yy_out_of_memory);
        return 1;
    }
    // Both tops start one entry below their stack, since every push
    // preincrements.
    g_yy_value_top = g_yy_values - 1;
    g_yy_state_top = g_yy_stack - 1;
    g_yy_errflag = g_yy_errors = g_yy_rule = g_yy_state = 0;
    g_yy_token = -1;
again:
    vp = g_yy_value_top;
    sp = g_yy_state_top;
    state = g_yy_state;
stack:
    if (++sp >= g_yy_stack + size) {
        int a = sp - g_yy_stack, b = vp - g_yy_values, c = v - g_yy_values;
        size += STACK_CHUNK;
        g_yy_values = (parse_value *)stock_realloc(g_yy_values,
                                                   size * sizeof(parse_value));
        g_yy_stack = (int *)stock_realloc(g_yy_stack, size * sizeof(int));
        if (!g_yy_values || !g_yy_stack) {
            yyerror(g_yy_stack_error);
            return 1;
        }
        sp = g_yy_stack + a;
        vp = g_yy_values + b;
        v = g_yy_values + c;
    }
    *sp = state;
    *++vp = g_yy_result;
next:
    if ((i = g_yy_base[state]) > -1000) {
        FETCH();
        if ((i += g_yy_token) >= 0 && i < LNK_ACTION_COUNT &&
            g_yy_check[i = g_yy_actions[i]] == g_yy_token) {
            g_yy_token = -1;
            g_yy_result.text = g_token_value;
            state = i;
            if (g_yy_errflag > 0) {
                --g_yy_errflag;
            }
            goto stack;
        }
    }
    if ((k = g_yy_default[state]) == -2) {
        int *p;
        FETCH();
        for (p = g_yy_exceptions; p[0] != -1 || p[1] != state; p += 2)
            ;
        while ((j = *(p += 2)) >= 0) {
            if (j == g_yy_token) {
                break;
            }
        }
        if ((k = p[1]) < 0) {
            QUIT(0);
        }
    }
    if (!k) {
        switch (g_yy_errflag) {
        case 0:
            yyerror(g_yy_syntax_error);
            // Fall through to error recovery. No state shifts ERROR_TOKEN,
            // so the search below always ends in QUIT(1).
        case 1:
        case 2:
            g_yy_errflag = 3;
            while (sp >= g_yy_stack) {
                if ((j = g_yy_base[*sp] + ERROR_TOKEN) >= 0 &&
                    j < LNK_ACTION_COUNT &&
                    g_yy_check[i = g_yy_actions[j]] == ERROR_TOKEN) {
                    state = g_yy_actions[j];
                    goto stack;
                }
                --sp;
                --vp;
            }
            QUIT(1);
        case 3:
            if (!g_yy_token) {
                QUIT(1);
            }
            g_yy_token = -1;
            goto next;
        }
    }
    // r keeps the rule while k is reused for its left side. VC4.1 builds
    // R10's parse_mangle only with r declared. Without it, the reduction
    // holds the left side in ECX and its goto entry in EDX, where R10 has EDX
    // and ECX. It also forms LEA [EAX*4] in EDX instead of EBP. VC5.0 builds
    // R26's code alike without r.
    r = k;
    g_yy_rule = r;
    // A rule whose g_yy_length has bit 0 clear has no action. Its path
    // reduces, then goes back to stack, the label that pushes the new state.
    // R10's code loads the tables in one order on that path and in another
    // on the action path. Each path spells its reduction out in its own
    // order.
    v = vp;
    n = g_yy_length[r];
    if (!(n & 1)) {
        n >>= 1;
        vp -= n;
        k = g_yy_symbol[r];
        g_yy_result = vp[1];
        j = g_yy_goto[k];
        sp -= n;
        GOTO_STATE();
        goto stack;
    }
    n >>= 1;
    vp -= n;
    g_yy_result = vp[1];
    k = g_yy_symbol[r];
    sp -= n;
    j = g_yy_goto[k];
    GOTO_STATE();
    g_yy_state = state;
    g_yy_state_top = sp;
    g_yy_value_top = vp;
#endif

    // Each action reads the rule's symbols through v. The last is v[0], the
    // one before it v[-1], and so on.
    switch (g_yy_rule) {
    case 1:
        emit_mangled_name(v[0].node);
        break;
    case 2:
        emit_mangled_name(v[-1].node);
        break;
    case 3:
        g_yy_result.node = v[0].node;
        break;
    case 4:
        g_yy_first = append_node(v[-2].node, v[-1].node);
        g_yy_result.node = append_node(v[-3].node, g_yy_first);
        break;
    case 5:
        g_yy_first = append_node(v[-3].node, v[-2].node);
        g_yy_second = append_node(v[0].node, g_yy_first);
        g_yy_result.node = append_node(v[-4].node, g_yy_second);
        break;
    case 6:
        RENAME(v[0].node, g_yy_ptr_code);
        g_yy_result.node = v[0].node;
        break;
    case 7:
        RENAME(v[-1].node, g_yy_ptr_code);
        g_yy_result.node = append_node(v[0].node, v[-1].node);
        break;
    case 8:
        RENAME(v[0].node, g_yy_ref_code);
        g_yy_result.node = v[0].node;
        break;
    case 9:
        RENAME(v[-1].node, g_yy_ref_code);
        g_yy_result.node = append_node(v[0].node, v[-1].node);
        break;
    case 10:
        g_yy_first = qualify_name(v[-1].node);
        g_yy_result.node = append_node(v[0].node, g_yy_first);
        break;
    case 11:
        g_yy_first = qualify_name(v[-2].node);
        g_yy_second = append_node(v[-1].node, g_yy_first);
        g_yy_result.node = append_node(v[0].node, g_yy_second);
        break;
    case 12:
        g_yy_result.node = v[0].node;
        break;
    case 13:
        g_yy_result.node = append_node(v[-1].node, v[0].node);
        break;
    case 14:
        g_yy_result.node = make_node(KIND_CONST, v[0].text);
        break;
    case 15:
        g_yy_result.node = make_node(KIND_VOLATILE, v[0].text);
        break;
    case 16:
        g_yy_result.node = member_name(v[0].node);
        break;
    case 17:
        g_yy_result.node = destructor_name(v[-3].node, v[0].node, &g_yy_failed);
        // This return, like those of rules 48, 49 and 55, skips QUIT. The
        // originals' stacks stay allocated.
        if (g_yy_failed == 1) {
            return 1;
        }
        break;
    case 18:
        g_yy_first = qualify_name(v[-2].node);
        g_yy_result.node = append_node(v[0].node, g_yy_first);
        break;
    case 19:
        g_yy_result.node = v[0].node;
        break;
    case 20:
        g_yy_result.node = v[0].node;
        break;
    case 21:
        g_yy_result.node = append_node(v[-2].node, v[0].node);
        break;
    case 22:
        g_yy_result.node = v[0].node;
        break;
    case 23:
        g_yy_result.node = v[0].node;
        break;
    case 24:
        g_yy_result.node = v[0].node;
        break;
    case 25:
        g_yy_result.node = v[0].node;
        break;
    case 26:
        g_yy_result.node = v[0].node;
        break;
    case 27:
        RENAME(v[-2].node, g_yy_call_code);
        g_yy_result.node = v[-2].node;
        break;
    case 28:
        RENAME(v[-2].node, g_yy_bracket_code);
        g_yy_result.node = v[-2].node;
        break;
    case 29:
        g_yy_result.node = v[0].node;
        break;
    case 30:
        g_yy_result.node = v[0].node;
        break;
    case 31:
        RENAME(v[-3].node, g_yy_new_code);
        g_yy_result.node = v[-3].node;
        break;
    case 32:
        RENAME(v[-3].node, g_yy_delete_code);
        g_yy_result.node = v[-3].node;
        break;
    case 33:
        g_yy_first = append_separator(v[0].node);
        g_yy_result.node = append_node(v[-1].node, g_yy_first);
        break;
    case 34:
        g_yy_first = append_node(v[0].node, v[-1].node);
        g_yy_second = append_separator(g_yy_first);
        g_yy_result.node = append_node(v[-2].node, g_yy_second);
        break;
    case 35:
        g_yy_result.node = v[0].node;
        break;
    case 36:
        g_yy_result.node = append_node(v[0].node, v[-1].node);
        break;
    case 37:
        g_yy_result.node = v[0].node;
        break;
    case 38:
        pop_arguments();
        g_yy_first = append_underscore(v[-2].node);
        g_yy_second = append_node(v[-4].node, v[-3].node);
        g_yy_third = append_node(g_yy_second, g_yy_first);
        g_yy_result.node = append_node(v[0].node, g_yy_third);
        break;
    case 39:
        pop_arguments();
        g_yy_first = append_underscore(v[-1].node);
        g_yy_second = append_node(v[-3].node, v[-2].node);
        g_yy_result.node = append_node(g_yy_second, g_yy_first);
        break;
    case 40:
        g_yy_first = append_node(v[-3].node, v[-2].node);
        g_yy_second = append_node(g_yy_first, v[-1].node);
        g_yy_result.node = append_node(g_yy_second, v[0].node);
        break;
    case 41:
        g_yy_first = append_node(v[-2].node, v[-1].node);
        g_yy_result.node = append_node(g_yy_first, v[0].node);
        break;
    case 42:
        g_yy_result.node = v[-1].node;
        break;
    case 43:
        g_yy_first = append_node(v[-2].node, v[-1].node);
        g_yy_result.node = append_node(g_yy_first, v[0].node);
        break;
    case 44:
        g_yy_result.node = append_node(v[-1].node, v[0].node);
        break;
    case 45:
        g_yy_first = make_node(KIND_VOID, g_void_code);
        g_yy_result.node = encode_argument(g_yy_first);
        break;
    case 46:
        g_yy_result.node = v[0].node;
        break;
    case 47:
        g_yy_result.node = v[0].node;
        break;
    case 48:
        g_yy_result.node = append_argument(v[-1].node, v[0].node, &g_yy_failed);
        if (g_yy_failed == 1) {
            return 1;
        }
        break;
    case 49:
        g_yy_result.node = append_argument(v[-2].node, v[0].node, &g_yy_failed);
        if (g_yy_failed == 1) {
            return 1;
        }
        break;
    case 50:
        g_yy_result.node = encode_argument(v[0].node);
        break;
    case 51:
        g_yy_result.node = encode_next_argument(v[-2].node, v[0].node);
        break;
    case 52:
        g_yy_result.node = v[0].node;
        break;
    case 53:
        g_yy_result.node = append_node(v[0].node, v[-1].node);
        break;
    case 54:
        g_yy_result.node = v[0].node;
        break;
    case 55:
        g_yy_result.node = combine_types(v[-1].node, v[0].node, &g_yy_failed);
        if (g_yy_failed == 1) {
            return 1;
        }
        break;
    case 56:
        g_yy_result.node = v[0].node;
        break;
    case 57:
        g_yy_result.node = v[0].node;
        break;
    case 58:
        g_yy_result.node = make_node(KIND_CONST, v[0].text);
        break;
    case 59:
        g_yy_result.node = make_node(KIND_VOLATILE, v[0].text);
        break;
    case 60:
        g_yy_result.node = make_node(KIND_CHAR, v[0].text);
        break;
    case 61:
        g_yy_result.node = make_node(KIND_SHORT, v[0].text);
        break;
    case 62:
        g_yy_result.node = make_node(KIND_INT, v[0].text);
        break;
    case 63:
        g_yy_result.node = make_node(KIND_LONG, v[0].text);
        break;
    case 64:
        g_yy_result.node = make_node(KIND_SIGNED, v[0].text);
        break;
    case 65:
        g_yy_result.node = make_node(KIND_UNSIGNED, v[0].text);
        break;
    case 66:
        g_yy_result.node = make_node(KIND_FLOAT, v[0].text);
        break;
    case 67:
        g_yy_result.node = make_node(KIND_DOUBLE, v[0].text);
        break;
    case 68:
        g_yy_result.node = make_node(KIND_VOID, v[0].text);
        break;
#if SHC_RELEASE == 5010
    case 69:
        g_yy_result.node = make_node(KIND_BOOL, v[0].text);
        break;
#endif
    // R10's bool is rule 69, so from here each rule number and node kind is
    // LNK_BOOL_RULE higher there.
    case 69 + LNK_BOOL_RULE:
        g_yy_result.node = qualify_name(v[0].node);
        break;
    case 70 + LNK_BOOL_RULE:
        g_yy_first = length_name(v[0].node);
        g_yy_result.node = append_node(v[-1].node, g_yy_first);
        break;
    case 71 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_NUMBER, v[0].text);
        break;
    case 72 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_IDENTIFIER, v[0].text);
        break;
    case 73 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_LPAREN, v[0].text);
        break;
    case 74 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_RPAREN, v[0].text);
        break;
    case 75 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_LPAREN, v[0].text);
        break;
    case 76 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_RPAREN, v[0].text);
        break;
    case 77 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_LBRACKET, v[0].text);
        break;
    case 78 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_RBRACKET, v[0].text);
        break;
    case 79 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_ENUM, v[0].text);
        break;
    case 80 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_STAR, v[0].text);
        break;
    case 81 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_AMPERSAND, v[0].text);
        break;
    case 82 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_OPERATOR, v[0].text);
        break;
    case 83 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_DELETE, v[0].text);
        break;
    case 84 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_NEW, v[0].text);
        break;
    case 85 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_TILDE, v[0].text);
        break;
    case 86 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_OPERATOR_SYMBOL, v[0].text);
        break;
    case 87 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_ELLIPSIS, v[0].text);
        break;
    case 88 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_COMMA, v[0].text);
        break;
    case 89 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_SCOPE, v[0].text);
        break;
    case 90 + LNK_BOOL_RULE:
        g_yy_result.node = make_node(KIND_MEMBER_POINTER, v[0].text);
        break;
    }
#if !defined(_MSC_VER)
    if (++top == (int)sizeof(g_mangle_input)) {
        return 1;
    }
    stack[top] = state;
    g_yy_values[top] = g_yy_result;
    goto host_next;
#else
    goto again;
#endif
}
