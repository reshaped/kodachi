// A name as a statement spells it, read into the symbol table's form.
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"

#define IS_NAME_BYTE(c)                                                        \
    (IS_LETTER(c) || ((c) >= '0' && (c) <= '9') || (c) == '$' || (c) == '_')

// The longest local label, '?' and what follows it, and the digits of
// g_local_block that its spelling takes after it.
#define LOCAL_LABEL_LIMIT 16
#define LOCAL_BLOCK_DIGITS 6

char SHC_CDECL read_symbol_name(const char *text, int length,
                                asmsh_symbol_name *out)
{
    int index, count;
    const char *head;
    char status;

    status = 0;
    head = text;
    // Both originals leave through done here. With a return, R10's code is
    // 3 bytes longer and 10 of R26's bytes differ.
    if (length < 1) {
        status |= NAME_BAD;
        goto done;
    }
    out->size = 0;
    if (length <= SPELLING_SHORT_BYTES) {
        out->size = SPELLING_SHORT;
    } else if (length > SPELLING_SHORT_BYTES && length <= NAME_LIMIT) {
        out->size = SPELLING_LONG;
    } else if (length > NAME_LIMIT) {
        status |= NAME_TRUNCATED;
        length = NAME_LIMIT;
        out->size = SPELLING_CUT;
    }
    count = 1;
    // R10's original tests a name of one byte, and then each byte, with an
    // empty arm that jumps over the else. VC4.0 at /Od builds those jumps
    // only from the empty arms.
    if (IS_LETTER(*text) || *text == '$' || *text == '_') {
        if (length == 1) {
        } else {
            for (index = 1; length > index; ++index) {
                count++;
                ++text;
                if (IS_NAME_BYTE(*text)) {
                } else {
                    status |= NAME_BAD;
                    return status;
                }
            }
        }
        text = head;
        for (index = 0; index < count; ++index) {
            out->spelling[index] = *text;
            out->spelling[index + 1] = 0;
            ++text;
        }
        out->length = (short)count;
        out->line = g_source_line;
        out->file = g_file_number;
        if (!g_line_expanded) {
            out->origin = g_file_line;
        } else {
            out->origin = 0;
        }
        out->local = 0;
    } else if (*text == '?') {
        if (length == 1 || length > LOCAL_LABEL_LIMIT) {
            status |= NAME_BAD;
        } else {
            for (index = 1; length > index; ++index) {
                count++;
                ++text;
                if (IS_NAME_BYTE(*text)) {
                    status |= NAME_LOCAL;
                } else {
                    status |= NAME_BAD;
                    return status;
                }
            }
            text = head;
            for (index = 0; index < count; ++index) {
                out->spelling[index] = *text;
                ++text;
            }
            sprintf(out->spelling + index, "%06.6ld", (long)g_local_block);
            out->spelling[index + LOCAL_BLOCK_DIGITS] = 0;
            out->length = (short)(count + LOCAL_BLOCK_DIGITS);
            out->line = g_source_line;
            out->file = g_file_number;
            if (!g_line_expanded) {
                out->origin = g_file_line;
            } else {
                out->origin = 0;
            }
            out->local = 1;
        }
    } else {
        status |= NAME_BAD;
    }
done:
    return status;
}
