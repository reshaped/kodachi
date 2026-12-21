// The operators that work on one operand: SIZEOF, STARTOF, the alignment
// tests, HIGH, LOW, HWORD and LWORD. With them is the expansion of the
// EQUs that kept their terms.
#include "asmsh_diagnostic.h"
#include "asmsh_expression.h"
#include "asmsh_number.h"

#if SHC_VC4
// R10's evaluate_sizeof tests for the operand's term with an unsigned
// jump, which VC4.0 at /Od builds from this comparison. R26's code is the
// same either way.
#define NO_TERM(item) ((unsigned int)(item)->next <= 0)
#else
#define NO_TERM(item) (!(item)->next)
#endif

int SHC_CDECL evaluate_sizeof(asmsh_term *item, int final, int *operation)
{
    asmsh_term *reference;
    const asmsh_section *named_section;
    int result;

    result = 0;
    if (final != 1) {
        if (!(item->flags & VALUE_UNDEFINED)) {
            if (NO_TERM(item)) {
                result = 1;
            } else {
                reference = item->next;
                if (!(reference->mode & MODE_SYMBOL)) {
                    return 1;
                } else if (!(TERM_SYMBOL(reference)->flags & SYMBOL_SECTION)) {
                    return 1;
                }
            }
        }
        item->value.high = 0;
        item->value.low = 0;
        item->flags |= VALUE_UNDEFINED;
    } else {
        if (NO_TERM(item)) {
            result = 1;
        } else {
            reference = item->next;
            if (!(reference->mode & MODE_SYMBOL)) {
                return 1;
            } else if (!(TERM_SYMBOL(reference)->flags & SYMBOL_SECTION)) {
                return 1;
            }
            named_section = TERM_SYMBOL(reference)->section;
            if ((named_section->flags & SECTION_TYPE) == SECTION_DUMMY) {
                value_subtract(&named_section->first_pass_end,
                               &named_section->base, &item->value);
                item->flags = 0;
                reference->flags = 0;
            } else {
                item->value.high = 0;
                item->value.low = 0;
                item->flags &= VALUE_RELATIVE;
                item->flags |= VALUE_RELOCATABLE;
                reference->flags &= VALUE_RELATIVE;
                reference->flags |= VALUE_RELOCATABLE;
                *operation = LINK_SIZEOF;
            }
        }
    }
    return result;
}

int SHC_CDECL evaluate_startof(asmsh_term *item, int final, int *operation)
{
    asmsh_term *reference;
    const asmsh_section *named_section;

    if (final != 1) {
        if (!(item->flags & VALUE_UNDEFINED)) {
            if (!item->next) {
                return 1;
            } else {
                reference = item->next;
                if (!(reference->mode & MODE_SYMBOL)) {
                    return 1;
                } else if (!(TERM_SYMBOL(reference)->flags & SYMBOL_SECTION)) {
                    return 1;
                }
            }
        }
        item->value.high = 0;
        item->value.low = 0;
        item->flags |= VALUE_UNDEFINED;
    } else {
        if (!item->next) {
            return 1;
        } else {
            reference = item->next;
            if (!(reference->mode & MODE_SYMBOL)) {
                return 1;
            } else if (!(TERM_SYMBOL(reference)->flags & SYMBOL_SECTION)) {
                return 1;
            }
            named_section = TERM_SYMBOL(reference)->section;
            if ((named_section->flags & SECTION_TYPE) == SECTION_DUMMY) {
                item->value.high = TERM_SYMBOL(reference)->value.high;
                item->value.low = TERM_SYMBOL(reference)->value.low;
                item->flags = 0;
                reference->flags = 0;
            } else {
                item->value.high = 0;
                item->value.low = 0;
                item->flags &= VALUE_RELATIVE;
                item->flags |= VALUE_RELOCATABLE;
                reference->flags &= VALUE_RELATIVE;
                reference->flags |= VALUE_RELOCATABLE;
                *operation = LINK_STARTOF;
            }
        }
    }
    return 0;
}

// The symbols that are no plain label: imports, registers, sections, .REG
// and .FREG names and literal pools.
#define NOT_PLAIN_LABEL                                                        \
    (SYMBOL_IMPORT | SYMBOL_REGISTER | SYMBOL_SECTION | SYMBOL_ALIAS |         \
     SYMBOL_LITERAL)

// Give item the value aligned if its label's address is a multiple of
// width, and !aligned if not. Return 1 from the evaluator for an operand
// the test refuses.
#define TEST_ALIGNMENT(width, aligned)                                         \
    do {                                                                       \
        if (!item->next) {                                                     \
            return 1;                                                          \
        } else {                                                               \
            reference = item->next;                                            \
            if (!(reference->mode & MODE_SYMBOL)) {                            \
                return 1;                                                      \
            } else if (TERM_SYMBOL(reference)->flags & NOT_PLAIN_LABEL) {      \
                return 1;                                                      \
            } else if (!TERM_SYMBOL(reference)->section) {                     \
                return 1;                                                      \
            }                                                                  \
            if (!(TERM_SYMBOL(reference)->section->flags & SECTION_LOCATED) && \
                (int)TERM_SYMBOL(reference)->section->alignment.low <          \
                    (width)) {                                                 \
                return 1;                                                      \
            }                                                                  \
            offset = TERM_SYMBOL(reference)->value.low;                        \
            if (offset & ((width) - 1)) {                                      \
                item->value.high = 0;                                          \
                item->value.low = !(aligned);                                  \
            } else {                                                           \
                item->value.high = 0;                                          \
                item->value.low = (aligned);                                   \
            }                                                                  \
            item->flags = item->flags & ~VALUE_UNRESOLVED;                     \
        }                                                                      \
    } while (0)

// Defer an operand still undefined: it takes 0 and keeps VALUE_UNDEFINED.
#define DEFER_ALIGNMENT()                                                      \
    do {                                                                       \
        item->value.high = 0;                                                  \
        item->value.low = 0;                                                   \
        item->flags = item->flags | VALUE_UNDEFINED;                           \
    } while (0)

// Nothing uses unused in the four tests. R10's frame holds a word for it,
// which VC4.0 at /Od reserves only while it is declared.
int SHC_CDECL evaluate_even(asmsh_term *item, int final, int *operation)
{
    const asmsh_term *reference;
    unsigned int offset;
    UNUSED_LOCAL(unsigned int unused);

    (void)operation;
    if (final != 1) {
        if (!(item->flags & VALUE_UNDEFINED)) {
            TEST_ALIGNMENT(2, 1);
        } else {
            DEFER_ALIGNMENT();
        }
    } else {
        TEST_ALIGNMENT(2, 1);
    }
    return 0;
}

int SHC_CDECL evaluate_odd(asmsh_term *item, int final, int *operation)
{
    const asmsh_term *reference;
    unsigned int offset;
    UNUSED_LOCAL(unsigned int unused);

    (void)operation;
    if (final != 1) {
        if (!(item->flags & VALUE_UNDEFINED)) {
            TEST_ALIGNMENT(2, 0);
        } else {
            DEFER_ALIGNMENT();
        }
    } else {
        TEST_ALIGNMENT(2, 0);
    }
    return 0;
}

int SHC_CDECL evaluate_even2(asmsh_term *item, int final, int *operation)
{
    const asmsh_term *reference;
    unsigned int offset;
    UNUSED_LOCAL(unsigned int unused);

    (void)operation;
    if (final != 1) {
        if (!(item->flags & VALUE_UNDEFINED)) {
            TEST_ALIGNMENT(4, 1);
        } else {
            DEFER_ALIGNMENT();
        }
    } else {
        TEST_ALIGNMENT(4, 1);
    }
    return 0;
}

int SHC_CDECL evaluate_odd2(asmsh_term *item, int final, int *operation)
{
    const asmsh_term *reference;
    unsigned int offset;
    UNUSED_LOCAL(unsigned int unused);

    (void)operation;
    if (final != 1) {
        if (!(item->flags & VALUE_UNDEFINED)) {
            TEST_ALIGNMENT(4, 0);
        } else {
            DEFER_ALIGNMENT();
        }
    } else {
        TEST_ALIGNMENT(4, 0);
    }
    return 0;
}

short SHC_CDECL expand_equates(asmsh_expression **expression)
{
    int found;
    int slot;
    asmsh_term *entry;
    int expanded_count;
    asmsh_term *entries;
    asmsh_term *write_at;
    const asmsh_term *saved;
    const asmsh_symbol *symbol;
    short result;

    found = 0;
    if (!(*expression)->first) {
        return 0;
    }
    g_expression_mode = (*expression)->first->subtype;
    expanded_count = 0;
    // R10's original retests saved in each loop. The earlier test
    // already determines the result. Without the retests, R10's code
    // is 20 bytes shorter.
    entry = (*expression)->first;
    for (slot = 0; slot < (*expression)->count; slot++) {
        if ((signed char)entry->kind == ATOM_SYMBOL) {
            symbol = TERM_SYMBOL(entry);
            if ((symbol->flags & SYMBOL_EQU) && symbol->saved) {
                saved = symbol->saved;
                if (saved) {
                    do {
                        found = 1;
                        expanded_count++;
                        saved++;
                    } while ((saved - 1)->next != SAVED_END);
                }
            } else {
                expanded_count++;
            }
        } else {
            expanded_count++;
        }
        entry = entry->next;
    }
    if (!found) {
        return 0;
    }
    entries = malloc(expanded_count * sizeof(asmsh_term));
    if (!entries) {
        report_error(ASMSH_MEMORY_OVERFLOW_958, NULL);
    }
    entry = (*expression)->first;
    write_at = entries;
    for (slot = 0; slot < (*expression)->count; slot++) {
        if ((signed char)entry->kind == ATOM_SYMBOL) {
            symbol = TERM_SYMBOL(entry);
            if ((symbol->flags & SYMBOL_EQU) && symbol->saved) {
                saved = symbol->saved;
                if (saved) {
                    do {
                        *write_at = *saved;
                        write_at->subtype = (signed char)g_expression_mode;
                        write_at->next = NULL;
                        write_at++;
                        saved++;
                    } while ((saved - 1)->next != SAVED_END);
                }
            } else {
                *write_at = *entry;
                write_at->next = NULL;
                write_at++;
            }
        } else {
            *write_at = *entry;
            write_at->next = NULL;
            write_at++;
        }
        entry = entry->next;
    }
    (write_at - 1)->next = SAVED_END;
    (*expression)->count = 0;
    result = restore_terms(entries, *expression);
    free(entries);
    return result;
}

int SHC_CDECL evaluate_high(asmsh_term *item, int final, int *operation)
{
    int status;

    status = 0;
    *operation = LINK_NONE;
    if (final != 1) {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low = (item->value.low >> 8) & 255;
        } else {
            item->flags |= VALUE_UNDEFINED;
        }
    } else {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low = (item->value.low >> 8) & 255;
        } else {
            item->flags &= VALUE_RELATIVE;
            item->flags |= VALUE_RELOCATABLE;
            *operation = LINK_HIGH;
        }
    }
    return status;
}

int SHC_CDECL evaluate_low(asmsh_term *item, int final, int *operation)
{
    int status;

    status = 0;
    *operation = LINK_NONE;
    if (final != 1) {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low &= 255;
        } else {
            item->flags |= VALUE_UNDEFINED;
        }
    } else {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low &= 255;
        } else {
            item->flags &= VALUE_RELATIVE;
            item->flags |= VALUE_RELOCATABLE;
            *operation = LINK_LOW;
        }
    }
    return status;
}

#if SHC_VC4
// R26's evaluate_hword masks the high half after shifting it down. VC4.0
// at /O2 keeps the mask only after a signed shift, which it makes a logical
// one.
#define HIGH_HALF(word) (((int)(word) >> 16) & 65535)
#else
#define HIGH_HALF(word) ((word) >> 16)
#endif

int SHC_CDECL evaluate_hword(asmsh_term *item, int final, int *operation)
{
    int status;

    status = 0;
    *operation = LINK_NONE;
    // R26's original loads the flags in each arm after the test of final.
    // VC4.0 at /O2 keeps the load below the test only when final is read as
    // volatile. R10's code is the same either way.
#if SHC_VC4
    if (*(volatile int *)&final != 1) {
#else
    if (final != 1) {
#endif
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low = HIGH_HALF(item->value.low);
        } else {
            item->flags |= VALUE_UNDEFINED;
        }
    } else {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low = HIGH_HALF(item->value.low);
        } else {
            item->flags &= VALUE_RELATIVE;
            item->flags |= VALUE_RELOCATABLE;
            *operation = LINK_HWORD;
        }
    }
    return status;
}

int SHC_CDECL evaluate_lword(asmsh_term *item, int final, int *operation)
{
    int status;

    status = 0;
    *operation = LINK_NONE;
    if (final != 1) {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low &= 65535;
        } else {
            item->flags |= VALUE_UNDEFINED;
        }
    } else {
        if (!(item->flags & VALUE_UNRESOLVED)) {
            item->value.high = 0;
            item->value.low &= 65535;
        } else {
            item->flags &= VALUE_RELATIVE;
            item->flags |= VALUE_RELOCATABLE;
            *operation = LINK_LWORD;
        }
    }
    return status;
}

#if !defined(_MSC_VER)
asmsh_symbol *SHC_CDECL term_symbol(const asmsh_term *term)
{
    asmsh_symbol *symbol;

    memcpy(&symbol, &term->value, sizeof(symbol));
    return symbol;
}
#endif
