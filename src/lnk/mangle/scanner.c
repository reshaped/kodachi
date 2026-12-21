// The mangler's scanner: yylex and its keyword actions, and lex's yylook and
// yyback.
#include "lnk_crt.h"
#include "lnk_mangle.h"

// These are the token codes yylex returns and parse_mangle's tables check.
// Token 0 ends the input, and a byte below 0x80 with no rule of its own is its
// own token. TOKEN_OPERATOR_SYMBOL stands for each of the 32 operators without
// a code of their own. R10 inserts TOKEN_BOOL at 0x112, so there every code
// from TOKEN_ENUM on is LNK_BOOL_RULE higher.
#define TOKEN_NUMBER 0x101
#define TOKEN_CONST 0x102
#define TOKEN_VOLATILE 0x103
#define TOKEN_IDENTIFIER 0x104
#define TOKEN_OPERATOR 0x105
#define TOKEN_OPERATOR_SYMBOL 0x106
#define TOKEN_NEW 0x107
#define TOKEN_DELETE 0x108
#define TOKEN_CHAR 0x109
#define TOKEN_SHORT 0x10a
#define TOKEN_INT 0x10b
#define TOKEN_LONG 0x10c
#define TOKEN_SIGNED 0x10d
#define TOKEN_UNSIGNED 0x10e
#define TOKEN_FLOAT 0x10f
#define TOKEN_DOUBLE 0x110
#define TOKEN_VOID 0x111
#define TOKEN_BOOL 0x112
#define TOKEN_ENUM 0x112
#define TOKEN_COMMA 0x113
#define TOKEN_AMPERSAND 0x114
#define TOKEN_STAR 0x115
#define TOKEN_ELLIPSIS 0x116
#define TOKEN_SCOPE 0x117
#define TOKEN_TILDE 0x118
#define TOKEN_MEMBER_POINTER 0x119
#define TOKEN_NEWLINE 0x11a
#define TOKEN_LPAREN 0x11b
#define TOKEN_RPAREN 0x11c
#define TOKEN_LBRACKET 0x11d
#define TOKEN_RBRACKET 0x11e

// KEYWORD is a keyword rule's action. It sets g_token_value to the keyword's
// encoding and returns token. Rules 3 to 34 keep a case each, as lex wrote
// them, though all return TOKEN_OPERATOR_SYMBOL. VC4.1 builds R10's copy of
// the action in each case only from the separate cases. VC5.0 builds R26's
// one-level jump table only from them. Merged, both compilers index the jump
// table through a byte table, and VC4.1 keeps one copy of the action.
#define KEYWORD(rule, token)                                                   \
    case rule:                                                                 \
        lookup_keyword();                                                      \
        return token

#if defined(_MSC_VER)
// An entry of g_transitions belongs to the state verify indexes in g_states.
// It leads to the state advance indexes, and an advance of 0 ends the scan.
typedef struct lex_transition {
    int verify, advance;
} lex_transition;

// rows locates a state's row in g_transitions. rows at g_transitions itself
// means the state has no row. A row above g_transitions is read by the byte.
// rows below g_transitions marks a compressed row, which starts as far above
// g_transitions as rows is below. A compressed row is read by the byte, then
// by the byte's class in g_classes. other is the state to try next, or NULL.
// stops is NULL, or points at the 0-ended list of rules the state accepts.
typedef struct lex_state {
    lex_transition *rows;
    struct lex_state *other;
    int *stops;
} lex_state;

// GET reads a pushed-back byte first, then the input. INPUT reads a byte with
// GET and counts a line end. It reads the input's end, -1, as 0. UNPUT pushes
// ch back, uncounting a line end.
#define GET() (g_push > g_buf ? *--g_push : next_mangle_char())
#define INPUT()                                                                \
    ((((g_current = GET()) == '\n') ? (++g_line, g_current) : g_current) == -1 \
         ? 0                                                                   \
         : g_current)
#define UNPUT(ch)                                                              \
    {                                                                          \
        g_current = (ch);                                                      \
        if (g_current == '\n')                                                 \
            --g_line;                                                          \
        *g_push++ = g_current;                                                 \
    }

// Take the transition at cell. An advance of 0 pushes the byte back and ends
// the scan. Any other state becomes the current one, on top of g_history.
#define ADVANCE()                                                              \
    if (cell->advance + g_states == g_states) {                                \
        UNPUT(*--last);                                                        \
        break;                                                                 \
    }                                                                          \
    *sp++ = state = cell->advance + g_states;                                  \
    continue

// LAST_TRANSITION indexes the last entry of g_transitions that a probe
// reads.
#define LAST_TRANSITION 292
#endif

int SHC_CDECL yywrap(void)
{
    return 1;
}

void SHC_CDECL yyerror(const char *message)
{
    (void)message;
}

int SHC_CDECL yylex(void)
{
    int rule;

    while ((rule = yylook()) >= 0) {
        switch (rule) {
        case 0:
            if (yywrap()) {
                return 0;
            }
            break;
            KEYWORD(1, TOKEN_STAR + LNK_BOOL_RULE);
            KEYWORD(2, TOKEN_AMPERSAND + LNK_BOOL_RULE);
            KEYWORD(3, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(4, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(5, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(6, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(7, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(8, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(9, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(10, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(11, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(12, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(13, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(14, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(15, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(16, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(17, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(18, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(19, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(20, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(21, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(22, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(23, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(24, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(25, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(26, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(27, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(28, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(29, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(30, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(31, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(32, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(33, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(34, TOKEN_OPERATOR_SYMBOL);
            KEYWORD(35, TOKEN_CONST);
            KEYWORD(36, TOKEN_VOLATILE);
            KEYWORD(37, TOKEN_CHAR);
            KEYWORD(38, TOKEN_SHORT);
            KEYWORD(39, TOKEN_INT);
            KEYWORD(40, TOKEN_LONG);
            KEYWORD(41, TOKEN_SIGNED);
            KEYWORD(42, TOKEN_UNSIGNED);
            KEYWORD(43, TOKEN_FLOAT);
            KEYWORD(44, TOKEN_DOUBLE);
            KEYWORD(45, TOKEN_VOID);
            KEYWORD(46, TOKEN_OPERATOR);
            KEYWORD(47, TOKEN_NEW);
            KEYWORD(48, TOKEN_DELETE);
            KEYWORD(49, TOKEN_ENUM + LNK_BOOL_RULE);
#if LNK_BOOL_RULE
            KEYWORD(50, TOKEN_BOOL);
#endif
            KEYWORD(50 + LNK_BOOL_RULE, TOKEN_ELLIPSIS + LNK_BOOL_RULE);
            KEYWORD(51 + LNK_BOOL_RULE, TOKEN_SCOPE + LNK_BOOL_RULE);
            KEYWORD(52 + LNK_BOOL_RULE, TOKEN_MEMBER_POINTER + LNK_BOOL_RULE);
            KEYWORD(53 + LNK_BOOL_RULE, TOKEN_COMMA + LNK_BOOL_RULE);
            KEYWORD(54 + LNK_BOOL_RULE, TOKEN_TILDE + LNK_BOOL_RULE);
            KEYWORD(55 + LNK_BOOL_RULE, TOKEN_LBRACKET + LNK_BOOL_RULE);
            KEYWORD(56 + LNK_BOOL_RULE, TOKEN_RBRACKET + LNK_BOOL_RULE);
            KEYWORD(57 + LNK_BOOL_RULE, TOKEN_LPAREN + LNK_BOOL_RULE);
            KEYWORD(58 + LNK_BOOL_RULE, TOKEN_RPAREN + LNK_BOOL_RULE);
        case 59 + LNK_BOOL_RULE:
            save_token();
            return TOKEN_NUMBER;
        case 60 + LNK_BOOL_RULE:
            // save_identifier refuses an identifier longer than
            // LONGEST_IDENTIFIER bytes, and empties g_token_text. Such an
            // identifier ends the input as token 0, and the parse ends with
            // what came before it.
            if ((g_identifier_status = save_identifier()) == 0) {
                return TOKEN_IDENTIFIER;
            }
            return g_token_text[0];
        case 61 + LNK_BOOL_RULE:
            // A space or a tab separates tokens.
            break;
        case 62 + LNK_BOOL_RULE:
            // A byte below 0x80 that no other rule matches is a token of its
            // own. Where char is signed, a higher byte returns negative, and
            // the originals' parse_mangle reads that as the end.
            return g_token_text[0];
        case 63 + LNK_BOOL_RULE:
            return TOKEN_NEWLINE + LNK_BOOL_RULE;
        case -1:
            break;
        default:
            stock_fprintf(g_lex_output, g_bad_rule, rule);
            break;
        }
    }
    return 0;
}

void SHC_CDECL lookup_keyword(void)
{
    int i;
    for (i = 0; i < LNK_KEYWORD_COUNT; i++) {
        if (strcmp(g_token_text, g_keywords[i].name) == 0) {
            g_token_value = g_keywords[i].encoding;
        }
    }
}

short SHC_CDECL save_identifier(void)
{
    if ((int)strlen(g_token_text) > LONGEST_IDENTIFIER) {
        g_token_text[0] = 0;
        return -1;
    }
    g_token_value = save_text(g_token_text);
    return 0;
}

void SHC_CDECL save_token(void)
{
    g_token_value = save_text(g_token_text);
}

// This yylook is the originals'. The native build takes its own from
// standalone/lexer.c, which holds the tables in a compact form.

#if defined(_MSC_VER)
// g_history holds the state after each byte of the token being scanned.
// g_push points past the bytes pushed back in g_buf. g_previous, the byte
// before the token being scanned, picks the state the token starts in. yylook
// sets it to a token's last byte, or to a byte it drops when no rule matches.
// g_more, which no rule sets, would make the next token extend this one.
extern lex_transition g_transitions[], *g_last_transition;
extern lex_state g_states[], *g_initial, *g_entry, *g_history[], **g_accept,
    **g_match;
extern int g_more, g_previous, g_current, g_line, *g_rules, g_yyleng;
extern char *g_push, g_buf[], g_classes[], g_extra[];

int SHC_CDECL yylook(void)
{
    register lex_state *state, **sp;
    register lex_transition *row, *cell;
    register int ch;
    register char *last;
    int first = 1;

    if (!g_more) {
        last = g_token_text;
    } else {
        g_more = 0;
        last = g_token_text + g_yyleng;
    }
    for (;;) {
        sp = g_history;
        state = g_initial;
        g_entry = state;
        if (g_previous == '\n') {
            ++state;
        }
        for (;;) {
            row = state->rows;
            // Past the first byte, a state with no row ends the token unless
            // its other state has one.
            if (row == g_transitions && !first) {
                if (!state->other) {
                    break;
                }
                if (state->other->rows == g_transitions) {
                    break;
                }
            }
            *last++ = ch = INPUT();
            first = 0;
        retry:
            if ((int)row > (int)g_transitions) {
                row += ch;
                if (row <= g_last_transition &&
                    g_states + row->verify == state) {
                    cell = row;
                    ADVANCE();
                }
            } else if ((int)row < (int)g_transitions) {
                row = g_transitions + (g_transitions - row);
                cell = row + ch;
                if (cell <= g_last_transition &&
                    g_states + cell->verify == state) {
                    ADVANCE();
                }
                cell = row + g_classes[ch];
                if (cell <= g_last_transition &&
                    g_states + cell->verify == state) {
                    ADVANCE();
                }
            }
            if ((state = state->other) &&
                (row = state->rows) != g_transitions) {
                goto retry;
            }
            UNPUT(*--last);
            break;
        }

        // Back up to the longest prefix a state accepts, and push back the
        // bytes after it.
        while (sp-- > g_history) {
            *last-- = 0;
            if (*sp && (g_rules = (*sp)->stops) && *g_rules > 0) {
                g_accept = sp;
                if (g_extra[*g_rules]) {
                    while (yyback((*sp)->stops, -*g_rules) != 1 &&
                           sp > g_history) {
                        --sp;
                        UNPUT(*last--);
                    }
                }
                g_previous = *last;
                g_match = sp;
                g_yyleng = last - g_token_text + 1;
                g_token_text[g_yyleng] = 0;
                return *g_rules++;
            }
            UNPUT(*last);
        }
        // No state accepts a prefix. At the input's end, empty the pushback
        // and return 0. Otherwise drop the first byte and scan again.
        if (!g_token_text[0]) {
            g_push = g_buf;
            return 0;
        }
        g_previous = g_token_text[0] = INPUT();
        last = g_token_text;
    }
}

// g_last_transition points at entry LAST_TRANSITION, and a probe past it
// finds nothing. A token starts in g_initial, state 1, and the first starts
// as if after a line end. g_line counts lines from 1, and g_push at g_buf
// leaves nothing pushed back.
lex_transition *g_last_transition = &g_transitions[LAST_TRANSITION];
lex_state *g_initial = &g_states[1];
int g_line = 1;
char *g_push = g_buf;
int g_previous = '\n';
#endif
void *g_lex_output = g_stock_stdout;

int SHC_CDECL yyback(int *list, int rule)
{
    if (!list) {
        return 0;
    }
    while (*list) {
        if (*list++ == rule) {
            return 1;
        }
    }
    return 0;
}
