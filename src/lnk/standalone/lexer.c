// The native build's yylook, and lex's tables as rows of shorts that it walks.
// mangle/scanner.c holds the originals' yylook and the yylex both builds
// share.
#include "lnk_mangle.h"

// A state's row starts at offset's magnitude in transitions, and a state with
// offset 0 has none. A positive offset's row is read by the byte. A negative
// one's is read by the byte, then by the byte's class in classes. fallback is
// the state to try next, or 0. rule is the first rule the state accepts, or 0.
// No rule rejects its match or has trailing context, so the first is enough.
typedef struct lex_state {
    short offset, fallback, rule;
} lex_state;

// An entry of transitions belongs to state verify and leads to state advance.
// An advance of 0 ends the token.
typedef struct lex_transition {
    short verify, advance;
} lex_transition;

// transitions holds TRANSITION_COUNT entries. A token starts in START_STATE,
// or in LINE_START_STATE when it follows a line end.
#define TRANSITION_COUNT 293
#define START_STATE 1
#define LINE_START_STATE 2

// The bool keyword adds four states in R10.
static const lex_state states[131 + 4 * LNK_BOOL_RULE] = {
#include "lnk/states.inc"
};

static const lex_transition transitions[TRANSITION_COUNT] = {
#include "lnk/transitions.inc"
};

// classes maps each byte below 128 to the byte that stands for its class in a
// compressed row. Digits map to '0' (48), and letters and _ to 'A' (65). Tab
// and space map to '\t' (9), and a line end to '\n' (10). NUL maps to 0, and
// every other byte to 1.
static const unsigned char classes[128] = {
#include "lnk/classes.inc"
};

// Return the state byte ch leads to from state. When state's row has no entry
// for ch, try its fallback, and so on. Return 0 when none has one.
static int advance(int state, int ch)
{
    int base, index;

    while (state) {
        base = states[state].offset;
        if (base) {
            index = (base < 0 ? -base : base) + ch;
            if (index < TRANSITION_COUNT &&
                transitions[index].verify == state) {
                return transitions[index].advance;
            }
            if (base < 0) {
                index = classes[ch] - base;
                if (index < TRANSITION_COUNT &&
                    transitions[index].verify == state) {
                    return transitions[index].advance;
                }
            }
        }
        state = states[state].fallback;
    }
    return 0;
}

// pushback holds the bytes yylook read but didn't use, which read_character
// returns before new input. They are the byte that ended a token and those
// after the longest match. previous is the last token's last byte, and a line
// end at first. reset_mangler clears neither. The originals' reset_mangler
// leaves g_push and g_previous as they were too. So a parse that fails
// mid-name leaves its lookahead for the next name to read first. That can be
// the 0 that ended the input.
static unsigned char pushback[sizeof(g_token_text)];
static unsigned int pushed;
static int previous = '\n';

// Return the last byte pushed back, or else the next of g_mangle_input. The
// input's end and a position outside it read as 0. Where char is signed, 0xFF
// reads as 0 too. There the bytes from 0x80 to 0xFE read as negative.
static int read_character(void)
{
    int ch;

    if (pushed) {
        return pushback[--pushed];
    }
    if (g_mangle_pos < 0 || g_mangle_pos >= (int)sizeof(g_mangle_input)) {
        return 0;
    }
    ch = next_mangle_char();
    return ch == -1 ? 0 : ch;
}

// A byte from 0x80 up is read and dropped. It ends the token before it, or
// the input when it would begin one. Where char is signed, 0xFF reads as the
// input's end instead.
int SHC_CDECL yylook(void)
{
    short history[sizeof(g_token_text)];
    unsigned int length = 0;
    int ch, state, fallback, rule;

    state = previous == '\n' ? LINE_START_STATE : START_STATE;
    for (;;) {
        // Once the token has a byte, a state with no row ends it unless its
        // fallback has one.
        fallback = states[state].fallback;
        if (length && !states[state].offset &&
            (!fallback || !states[fallback].offset)) {
            break;
        }
        ch = read_character();
        if (ch < 0 || ch >= 128) {
            break;
        }
        state = advance(state, ch);
        if (!state) {
            pushback[pushed++] = (unsigned char)ch;
            break;
        }
        if (length >= sizeof(g_token_text) - 1) {
            g_token_text[0] = 0;
            pushed = 0;
            return -1;
        }
        history[length] = (short)state;
        g_token_text[length++] = (char)ch;
    }

    // Back up to the longest prefix a state accepts, and push back the bytes
    // after it. pushback can't overflow. It holds sizeof(g_token_text) bytes,
    // and a call reads no more than that before it returns. A call pushes
    // back no more bytes than it reads, and it reads the pending ones first.
    while (length) {
        rule = states[history[length - 1]].rule;
        if (rule) {
            previous = g_token_text[length - 1];
            g_token_text[length] = 0;
            return rule;
        }
        pushback[pushed++] = (unsigned char)g_token_text[--length];
    }
    g_token_text[0] = 0;
    pushed = 0;
    return 0;
}
