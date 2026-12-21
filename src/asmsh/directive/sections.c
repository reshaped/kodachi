// The sections: the one a program starts in, the list of them, the current
// one and its end, and an alignment's rounding.
#include "asmsh_diagnostic.h"
#include "asmsh_field.h"
#include "asmsh_memory.h"
#include "asmsh_symbol.h"

// What a P defined before keeps of its flags when it becomes the initial
// section's name.
#define KEPT_FLAGS                                                             \
    (SYMBOL_EXPORT | SYMBOL_IMPORT | SYMBOL_GLOBAL | SYMBOL_REDEFINED)

// The sections an object counts. A section's id is 16 bits, and a DUMMY
// section's is 0.
#define SECTION_LIMIT 65535

void SHC_CDECL ensure_current_section(void)
{
    asmsh_symbol_name request;
    int status;
    asmsh_symbol *p_symbol;

    if (!g_section_state) {
        request.spelling[0] = 'P';
        request.spelling[1] = 0;
        request.length = 1;
        request.line = 0;
        request.file = 0;
        request.origin = 0;
        request.local = 0;
        g_section_state = SECTIONS_LISTED;
        g_section_count = 1;
        status = lookup_symbol(LOOKUP_DEFINE, &request, &p_symbol);
        if (status & FOUND_REDEFINED) {
            report_error(ASMSH_MULTIPLE_P_DEFINITIONS, NULL);
            p_symbol->flags &= KEPT_FLAGS;
            p_symbol->value.high = 0;
            p_symbol->value.low = 0;
            p_symbol->file = 0;
            p_symbol->line = 0;
            p_symbol->origin = 0;
        }
        g_initial_section.name = p_symbol;
        p_symbol->section_id = 0;
        p_symbol->section = &g_initial_section;
        if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
            p_symbol->flags |= SYMBOL_DEFINED | SYMBOL_DEBUG | SYMBOL_SECTION;
        } else {
            p_symbol->flags |= SYMBOL_DEFINED | SYMBOL_SECTION;
        }
    }
}

asmsh_section *SHC_CDECL append_section(asmsh_section *section)
{
    asmsh_section *copy;
    int size;

    if ((section->flags & SECTION_TYPE) == SECTION_DUMMY) {
        section->id = 0;
    } else if ((int)g_section_count >= SECTION_LIMIT) {
        report_error(ASMSH_SECTION_OVERFLOW, NULL);
    }
    size = sizeof(*copy);
    copy = (asmsh_section *)pool_alloc(size);
    if (!copy) {
        report_error(ASMSH_MEMORY_OVERFLOW_907, NULL);
    }
    copy_bytes((const unsigned char *)section, (unsigned char *)copy, size);
    if (g_section_state == SECTIONS_FIRST) {
        g_sections = copy;
        g_section_tail = copy;
        g_section_state = SECTIONS_LISTED;
    } else {
        g_section_tail->next = copy;
        g_section_tail = copy;
    }
    if ((section->flags & SECTION_TYPE) != SECTION_DUMMY) {
        g_section_count++;
    }
    return copy;
}

void SHC_CDECL raise_section_end(void)
{
    signed char update;

    // Both originals set update and then test it. With one condition that
    // tests in the same order, R10's code is 33 bytes shorter and R26's 4.
    update = 0;
    if (g_location.high == g_section->end.high) {
        if (g_location.low > g_section->end.low) {
            update = 1;
        }
    } else if (g_location.high > g_section->end.high) {
        update = 1;
    }
    if (update == 1) {
        g_section->end.high = g_location.high;
        g_section->end.low = g_location.low;
    }
}

void SHC_CDECL activate_section(asmsh_section *section)
{
    g_section = section;
    g_section_id = (short)section->id;
    g_location.high = section->end.high;
    g_location.low = section->end.low;
}

void SHC_CDECL normalize_alignment(unsigned int *words)
{
    unsigned int *word;
    unsigned int above;
    int bit;

    // R10's original steps words from the high word to the low as it stores
    // them. It also jumps past the else after the return in each loop, and
    // VC4.0 at /Od builds that jump only for an else.
    word = words;
    if (!*word) {
        word++;
        if (!*word) {
            report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
            *words++ = 0;
            *words = 1;
        } else if (*word & 0x80000000U) {
            if (*word & 0x7fffffff) {
                report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
                *words++ = 1;
                *words = 0;
            }
        } else {
            above = 0x80000000U;
            bit = 0x40000000;
            for (;;) {
                if (*word & bit) {
                    if (*word ^ bit) {
                        report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
                        *words++ = 0;
                        *words = above;
                    }
                    return;
                } else {
                    above >>= 1;
                    bit >>= 1;
                }
            }
        }
    } else if (*word & 0x80000000U) {
        report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
        *words++ = 0;
        *words = 1;
    } else if (*word & 0x40000000) {
        if (*word != 0x40000000) {
            report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
            *words++ = 0x80000000U;
            *words = 0;
        } else {
            word++;
            if (*word) {
                report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
                *words++ = 0x80000000U;
                *words = 0;
            }
        }
    } else {
        above = 0x40000000;
        bit = 0x20000000;
        for (;;) {
            if (*word & bit) {
                if (*word ^ bit) {
                    report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
                    *words++ = above;
                    *words = 0;
                } else {
                    word++;
                    if (*word) {
                        report_error(ASMSH_ILLEGAL_BOUNDARY_VALUE_510, NULL);
                        *words++ = above;
                        *words = 0;
                    }
                }
                return;
            } else {
                above >>= 1;
                bit >>= 1;
            }
        }
    }
}
