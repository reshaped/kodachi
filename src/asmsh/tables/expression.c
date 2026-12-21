// The expression parser's tables: each byte's token, the grammar that
// accepts or refuses each token and atom, and the precedence of the
// operators.
#include "asmsh_expression.h"

// Each byte's token and split flags. Blanks and control bytes are
// TOKEN_BLANK, and so is ';', which ends an operand. The operators carry a
// bit that nothing reads.
#define OPERATOR_BIT 0x20
#define SPLITS_ALWAYS (SPLITS_EXPRESSION | SPLITS_OPERAND)
#define TOKEN(c)                                                               \
    ((c) <= ' ' || (c) == ';'   ? TOKEN_BLANK                                  \
     : (c) == '#'               ? TOKEN_IMMEDIATE                              \
     : (c) == '&'               ? TOKEN_AND                                    \
     : (c) == '('               ? TOKEN_OPEN                                   \
     : (c) == ')'               ? TOKEN_CLOSE                                  \
     : (c) == '*'               ? TOKEN_MULTIPLY                               \
     : (c) == '+'               ? TOKEN_PLUS                                   \
     : (c) == ','               ? TOKEN_COMMA                                  \
     : (c) == '-'               ? TOKEN_MINUS                                  \
     : (c) == '/'               ? TOKEN_DIVIDE                                 \
     : (c) == ':'               ? TOKEN_COLON                                  \
     : (c) == '<'               ? TOKEN_SHIFT_LEFT                             \
     : (c) == '>'               ? TOKEN_SHIFT_RIGHT                            \
     : (c) == '@'               ? TOKEN_AT                                     \
     : (c) == '^' || (c) == '~' ? TOKEN_XOR                                    \
     : (c) == '|'               ? TOKEN_OR                                     \
                                : 0)
#define SPLITS(c)                                                              \
    ((c) <= ' ' || (c) == ','                               ? SPLITS_ALWAYS    \
     : (c) == '#' || (c) == ':' || (c) == ';' || (c) == '@' ? SPLITS_OPERAND   \
     : TOKEN(c) ? SPLITS_ALWAYS | OPERATOR_BIT                                 \
                : 0)
#define BYTE(c) {TOKEN(c), SPLITS(c)}
#define OCTET(i)                                                               \
    BYTE(i), BYTE((i) + 1), BYTE((i) + 2), BYTE((i) + 3), BYTE((i) + 4),       \
        BYTE((i) + 5), BYTE((i) + 6), BYTE((i) + 7)
#define BLOCK(i) OCTET(i), OCTET((i) + 8), OCTET((i) + 16), OCTET((i) + 24)
unsigned char g_token_table[256][2] = {BLOCK(0),   BLOCK(32),  BLOCK(64),
                                       BLOCK(96),  BLOCK(128), BLOCK(160),
                                       BLOCK(192), BLOCK(224)};
#undef BLOCK
#undef OCTET
#undef BYTE
#undef SPLITS
#undef TOKEN
#undef SPLITS_ALWAYS
#undef OPERATOR_BIT

const char g_grammar_classes[][35] = {
#include "asmsh/grammar_classes.inc"
};

const char g_grammar_actions[][26] = {
#include "asmsh/grammar_actions.inc"
};

asmsh_transition g_grammar_lists[] = {
#include "asmsh/grammar_lists.inc"
};

const unsigned char g_precedence[][37] = {
#include "asmsh/precedence.inc"
};
