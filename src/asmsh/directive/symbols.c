// .EXPORT, .IMPORT and .GLOBAL in both passes.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"

// Put symbol's address in the packet. The originals write its four bytes,
// the high byte first. The native build copies it whole, at the host's
// width.
#if defined(_MSC_VER)
#define PUT_SYMBOL_LOCALS(counter) counter i;
#define PUT_SYMBOL(symbol)                                                     \
    for (i = 0; i < 4; i++) {                                                  \
        PACKET[i + 1] = (unsigned char)((int)(symbol) >> (24 - i * 8));        \
    }
#else
#define PUT_SYMBOL_LOCALS(counter)
#define PUT_SYMBOL(symbol)                                                     \
    copy_bytes((const unsigned char *)&(symbol), PACKET + 1, sizeof(symbol))
#endif

// .IMPORT and .GLOBAL note where they name a symbol not yet defined, which
// takes SYMBOL_DEBUG as a definition would. .EXPORT notes nothing.
#define NOTE_DECLARATION(symbol)                                               \
    if (!((symbol)->flags & SYMBOL_DEFINED)) {                                 \
        (symbol)->file = g_label.file;                                         \
        (symbol)->line = g_label.line;                                         \
        (symbol)->origin = g_label.origin;                                     \
        if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {                             \
            (symbol)->flags |= SYMBOL_DEBUG;                                   \
        }                                                                      \
    }
#define NOTE_NOTHING(symbol)

// The body of the three first-pass handlers. Each name is read into
// g_label, which then has the line's file, line and origin. counter is the
// type that the original counts the address's bytes in.
#define DECLARES (SYMBOL_EXPORT | SYMBOL_IMPORT | SYMBOL_GLOBAL)
// R10's originals only jump back here. VC4.0 at /Od gives a loop two more
// jumps. R10's originals also jump to separator from a failed name. With else
// arms there, R10's code for each handler is 10 bytes shorter.
#define QUEUE_SYMBOLS(flag, code, note, counter)                               \
    asmsh_symbol *target;                                                      \
    char found;                                                                \
    short status;                                                              \
    PUT_SYMBOL_LOCALS(counter)                                                 \
                                                                               \
    if (g_has_label) {                                                         \
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);       \
    }                                                                          \
    next_name:                                                                 \
    read_operand_field(1);                                                     \
    if (!g_field_status) {                                                     \
        if (!g_field_length) {                                                 \
            report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);       \
            goto separator;                                                    \
        }                                                                      \
        found = read_symbol_name(g_field_text, g_field_length, &g_label);      \
        if (found & NAME_BAD) {                                                \
            report_error(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_202,             \
                         g_field_text);                                        \
            goto separator;                                                    \
        } else if (found & NAME_LOCAL) {                                       \
            report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);                     \
            goto separator;                                                    \
        } else if (found & NAME_TRUNCATED) {                                   \
            report_error(ASMSH_SYMBOL_NAME_TOO_LONG, g_field_text);            \
        }                                                                      \
        status = lookup_symbol(LOOKUP_REFER, &g_label, &target);               \
        if (status & FOUND_REGISTER) {                                         \
            report_error(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201,             \
                         g_field_text);                                        \
            goto separator;                                                    \
        }                                                                      \
        if (target->flags & DECLARES) {                                        \
            report_error(ASMSH_MULTIPLE_SYMBOLS, g_field_text);                \
            target->flags |= SYMBOL_REDEFINED;                                 \
            goto separator;                                                    \
        }                                                                      \
        target->flags |= (flag);                                               \
        note(target);                                                          \
        PACKET[0] = (code);                                                    \
        PUT_SYMBOL(target);                                                    \
        queue_packet(TAG_DIRECTIVE, 1 + sizeof(target));                       \
    separator:                                                                 \
        if (g_field_separator == ',') {                                        \
            goto next_name;                                                    \
        }                                                                      \
    } else {                                                                   \
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);           \
    }                                                                          \
    g_row_flags = 0

void SHC_CDECL queue_export_symbols(void)
{
    QUEUE_SYMBOLS(SYMBOL_EXPORT, DIRECTIVE_EXPORT, NOTE_NOTHING, char);
}

void SHC_CDECL check_export_symbol(void)
{
    asmsh_symbol *symbol;
    asmsh_section *owner;
#if defined(_MSC_VER)
    unsigned int address;

    decode_words(PACKET + 1, &address, 1);
    symbol = (asmsh_symbol *)address;
#else
    copy_bytes(PACKET + 1, (unsigned char *)&symbol, sizeof(symbol));
#endif
    if (symbol->saved) {
        report_error(ASMSH_INVALID_EXPORT_SYMBOL, NULL);
        CLEAR_FLAG(symbol, SYMBOL_EXPORT);
        return;
    }
    if (!(symbol->flags & SYMBOL_DEFINED)) {
        report_error(ASMSH_UNDEFINED_EXPORT_SYMBOL, NULL);
        CLEAR_FLAG(symbol, SYMBOL_EXPORT);
        return;
    }
    if ((symbol->flags & SYMBOL_LABEL_MASK) == SYMBOL_DEFINED ||
        (symbol->flags & SYMBOL_EQU)) {
        owner = symbol->section;
        if (owner && (owner->flags & SECTION_TYPE) == SECTION_DUMMY) {
            report_error(ASMSH_INVALID_EXPORT_SYMBOL, NULL);
            CLEAR_FLAG(symbol, SYMBOL_EXPORT);
            symbol->flags |= SYMBOL_REDEFINED;
        }
    } else {
        report_error(ASMSH_INVALID_EXPORT_SYMBOL, NULL);
        CLEAR_FLAG(symbol, SYMBOL_EXPORT);
        symbol->flags |= SYMBOL_REDEFINED;
    }
}

void SHC_CDECL queue_import_symbols(void)
{
    QUEUE_SYMBOLS(SYMBOL_IMPORT, DIRECTIVE_IMPORT, NOTE_DECLARATION, int);
}

#if defined(_MSC_VER)
#define READ_SYMBOL(symbol)                                                    \
    address = 0;                                                               \
    for (i = 0; i < 4; i++) {                                                  \
        address |= ((signed char)PACKET[i + 1] & 0xffU) << (24 - 8 * i);       \
    }                                                                          \
    (symbol) = (asmsh_symbol *)address
#else
#define READ_SYMBOL(symbol)                                                    \
    copy_bytes(PACKET + 1, (unsigned char *)&(symbol), sizeof(symbol))
#endif

void SHC_CDECL check_import_symbol(void)
{
    asmsh_symbol *symbol;
#if defined(_MSC_VER)
    int i;
    unsigned int address;
#endif

    READ_SYMBOL(symbol);
    if (symbol->flags & SYMBOL_DEFINED) {
        report_error(ASMSH_INVALID_IMPORT_SYMBOL, NULL);
        CLEAR_FLAG(symbol, SYMBOL_IMPORT);
        symbol->flags |= SYMBOL_REDEFINED;
    }
}

void SHC_CDECL queue_global_symbols(void)
{
    QUEUE_SYMBOLS(SYMBOL_GLOBAL, DIRECTIVE_GLOBAL, NOTE_DECLARATION, int);
}

void SHC_CDECL check_global_symbol(void)
{
    asmsh_symbol *symbol;
#if defined(_MSC_VER)
    int i;
    unsigned int address;
#endif

    READ_SYMBOL(symbol);
    if (symbol->saved) {
        report_error(ASMSH_INVALID_EXPORT_SYMBOL, NULL);
        CLEAR_FLAG(symbol, SYMBOL_GLOBAL);
        return;
    }
    // begin_second_pass has made each global an export or an import where
    // it could.
    if (symbol->flags & SYMBOL_GLOBAL) {
        report_error(ASMSH_INVALID_EXPORT_SYMBOL, NULL);
        CLEAR_FLAG(symbol, SYMBOL_GLOBAL);
        symbol->flags |= SYMBOL_REDEFINED;
    }
}
