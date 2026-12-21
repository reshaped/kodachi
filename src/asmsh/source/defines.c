// The replacement of the names that .DEFINE and -DEFINE give strings.
#include "asmsh_diagnostic.h"
#include "asmsh_source.h"

#define LETTER(c) (((c) >= 'A' && (c) <= 'Z') || ((c) >= 'a' && (c) <= 'z'))
#define DIGIT(c) ((c) >= '0' && (c) <= '9')
#define NAME_START(c) (LETTER(c) || (c) == '_' || (c) == '$')
#define NAME_BYTE(c) (LETTER(c) || DIGIT(c) || (c) == '_' || (c) == '$')

// The room a line is rebuilt in, which the originals don't check.
#define REBUILT_BYTES 520

#if !defined(_MSC_VER)
// Copy value to temp + used up to the line's end, and return the bytes
// copied. The originals copy the whole value, past temp's end if it is
// long enough.
static int append_value(char *temp, int used, const char *value)
{
    int count = 0;

    while (used + count < SOURCE_LINE_BYTES && value[count]) {
        temp[used + count] = value[count];
        count++;
    }
    return count;
}
#define SUBSTITUTE()                                                           \
    length_diff += append_value(temp, src_pos + length_diff, node->value) - n
#else
#define SUBSTITUTE()                                                           \
    strcpy(&temp[src_pos + length_diff], node->value);                         \
    length_diff += node->length - n
#endif

// Copy the name as it stands into temp, and pass it. The originals hold this
// copy at each of the four places that keep a name. With one shared copy,
// R10's code is 136 bytes shorter and R26's 160.
#define KEEP_NAME()                                                            \
    strcpy(&temp[src_pos + length_diff], symbol);                              \
    src_pos += n

void SHC_CDECL substitute_defines(int mode, char *text)
{
    char symbol[SOURCE_LINE_BYTES + 1], temp[REBUILT_BYTES];
    int src_pos, n, first_letter, collate;
    int length_diff = 0, replaced = 0, is_digit;
    asmsh_defined_name *node;
    int ifdef_flag;

    if (!(signed char)g_define_active && !(signed char)g_define_reached) {
        return;
    }
    // R10's original stores this 0, which nothing reads.
    ifdef_flag = 0;
    ifdef_flag = is_aifdef(text);
    if (ifdef_flag == 1) {
        return;
    }
    is_digit = 0;
    for (src_pos = 0; src_pos < SOURCE_LINE_BYTES;) {
#if !defined(_MSC_VER)
        if (src_pos + length_diff >= SOURCE_LINE_BYTES) {
            break;
        }
#endif
        // R10's original stores this 0 too, which nothing reads.
        n = 0;
        if (!text[src_pos]) {
            temp[src_pos + length_diff] = 0;
            break;
        } else if (NAME_START(text[src_pos]) && !is_digit) {
            symbol[0] = text[src_pos];
            for (n = 1;; n++) {
#if !defined(_MSC_VER)
                if (src_pos + n >= SOURCE_LINE_BYTES) {
                    symbol[n] = 0;
                    break;
                }
#endif
                if (!NAME_BYTE(text[src_pos + n])) {
                    symbol[n] = 0;
                    break;
                }
                symbol[n] = text[src_pos + n];
            }
            first_letter = symbol[0] & 127;
            if (n < DEFINE_NAME_BYTES + 1) {
                if (g_defined_buckets[n].count &&
                    (signed char)g_defined_initial[first_letter] == 1) {
                    node = g_defined_buckets[n].first;
                    for (;;) {
                        if (!node) {
                            KEEP_NAME();
                            break;
                        }
                        // The first pass passes over a superseded name. The
                        // originals share one step to the next name, which
                        // VC4.0 builds only from the goto.
                        if (mode == DEFINES_NEWEST &&
                            ((signed char)node->flags & DEFINE_SUPERSEDED)) {
                            goto next;
                        }
                        collate = strcmp(node->name, symbol);
                        if (!collate) {
                            if (mode == DEFINES_NEWEST) {
                                replaced = 1;
                                SUBSTITUTE();
                                src_pos += n;
                                break;
                            } else if ((signed char)node->flags &
                                       DEFINE_REACHED) {
                                replaced = 1;
                                SUBSTITUTE();
                                src_pos += n;
                                break;
                            }
                        } else if (collate >= 1) {
                            KEEP_NAME();
                            break;
                        }
                    next:
                        node = node->next;
                    }
                } else {
                    KEEP_NAME();
                }
            } else {
                KEEP_NAME();
            }
        } else {
            if (DIGIT(text[src_pos])) {
                is_digit = 1;
            } else {
                is_digit = 0;
            }
            temp[src_pos + length_diff] = text[src_pos];
            src_pos++;
        }
    }
#if !defined(_MSC_VER)
    temp[src_pos + length_diff < SOURCE_LINE_LIMIT ? src_pos + length_diff
                                                   : SOURCE_LINE_LIMIT] = 0;
#endif
    if (mode == DEFINES_NEWEST && src_pos + length_diff >= SOURCE_LINE_BYTES) {
        report_error(ASMSH_EXPANSION_TOO_LONG_665, NULL);
        temp[SOURCE_LINE_LIMIT] = 0;
    }
    if (replaced == 1) {
        strcpy(text, temp);
    }
}
