// The test for an .AIFDEF line, whose names .DEFINE doesn't replace.
#include "asmsh_source.h"

#define BLANK(c) ((c) == ' ' || (c) == '\t')
#define FIELD_END(c) (!(c) || (c) == ';')

// The bytes of ".AIFDEF".
#define AIFDEF_LENGTH 7

int SHC_CDECL is_aifdef(const char *text)
{
    char symbol[8];
    char character;
#if !(SHC_VC4 && SHC_RELEASE == 5010)
    const char *op;
#endif
    int count, index = 0;
#if SHC_VC4 && SHC_RELEASE == 5010
    int pos, found = 0;
#endif

    character = *text;
    if (BLANK(character)) {
        for (count = 1; count < SOURCE_LINE_LIMIT; count++) {
            character = text[count];
            if (!BLANK(character)) {
                break;
            }
        }
        if (FIELD_END(character)) {
            // The line holds no field.
        } else {
            index = count;
            for (count++; count < SOURCE_LINE_LIMIT; count++) {
                character = text[count];
                if (BLANK(character) || FIELD_END(character)) {
                    break;
                }
            }
            // A label: the operation field begins past the byte after its
            // ':', which no test reads. So "  L:;.AIFDEF" passes as one.
            if (text[count - 1] == ':') {
#if !defined(_MSC_VER)
                // The originals read on past the terminator.
                if (count >= SOURCE_LINE_LIMIT || !text[count]) {
                    return 0;
                }
#endif
                index = 0;
                for (count++; count < SOURCE_LINE_LIMIT; count++) {
                    character = text[count];
                    if (FIELD_END(character)) {
                        break;
                    } else if (!BLANK(character)) {
                        index = count;
                        break;
                    }
                }
            }
        }
    } else if (!character || character == '+' || character == ';') {
        // An empty line, a '+' line and a comment hold no field.
    } else {
        for (count = 1; count < SOURCE_LINE_LIMIT; count++) {
            character = text[count];
            if (BLANK(character) || FIELD_END(character)) {
                break;
            }
        }
        if (FIELD_END(character)) {
            // A label alone holds no operation field.
        } else {
            for (count++; count < SOURCE_LINE_LIMIT; count++) {
                character = text[count];
                if (FIELD_END(character)) {
                    break;
                } else if (!BLANK(character)) {
                    index = count;
                    break;
                }
            }
        }
    }
#if !defined(_MSC_VER)
    // The originals read the byte after a field of fewer than 7 bytes
    // from past the line's end.
    if (index &&
        (index >= SOURCE_LINE_LIMIT || strlen(text + index) < AIFDEF_LENGTH)) {
        return 0;
    }
#endif
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original indexes text and returns through found. VC4.0 at /Od
    // makes that code only from this spelling.
    if (index) {
        character = text[index + AIFDEF_LENGTH];
        if (strlen(text + index) >= AIFDEF_LENGTH &&
            (!character || BLANK(character) || character == ';' ||
             character == '.')) {
            for (pos = 0; pos < AIFDEF_LENGTH; pos++) {
                if (text[index + pos] >= 'a' && text[index + pos] <= 'z') {
                    symbol[pos] = text[index + pos] - ('a' - 'A');
                } else {
                    symbol[pos] = text[index + pos];
                }
            }
            if (!strncmp(".AIFDEF", symbol, AIFDEF_LENGTH)) {
                found = 1;
            } else {
                found = 0;
            }
        } else {
            found = 0;
        }
    } else {
        found = 0;
    }
    return found;
#else
    if (index) {
        op = text + index;
        character = op[AIFDEF_LENGTH];
        if (strlen(op) >= AIFDEF_LENGTH &&
            (!character || BLANK(character) || character == ';' ||
             character == '.')) {
            for (count = 0; count < AIFDEF_LENGTH; count++) {
                character = op[count];
                if (character >= 'a' && character <= 'z') {
                    character -= 'a' - 'A';
                }
                symbol[count] = character;
            }
            return !strncmp(".AIFDEF", symbol, AIFDEF_LENGTH);
        }
        return 0;
    }
    return 0;
#endif
}
