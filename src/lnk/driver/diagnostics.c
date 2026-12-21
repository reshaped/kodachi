// report_error, which prints a code's message and keeps it for the listing and
// the log, and the forms of it that print a C++ name demangled.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_demangle.h"
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_listing.h"
#include "lnk_tables.h"

// The first error's code and the first fatal error's. A code from FIRST_ERROR
// on sets g_abort_requested.
#define FIRST_ERROR LNK_ILLEGAL_SUBCOMMAND
#define FIRST_FATAL LNK_ILLEGAL_PARAMETER

// Growing g_string_table can move it. The strings report_error formats may
// point into the old block, which stays allocated until the next growth. REBASE
// moves such a pointer to the same offset in the new block.
#if !defined(_MSC_VER)
#define REBASE(name) ((name) = moved_name(name, old, size))
#else
#define REBASE(name)                                                           \
    do {                                                                       \
        if ((name) >= old && (name) < old + size)                              \
            (name) = g_string_table + ((name) - old);                          \
    } while (0)
#endif

#if !defined(_MSC_VER)
static const char *moved_name(const char *name, const char *old, int size)
{
    int i;

    // C orders pointers only within one array, and name may point outside
    // the old block. The native build instead compares name for equality
    // with each byte of that block.
    if (name && old) {
        for (i = 0; i < size; ++i) {
            if (name == old + i) {
                return g_string_table + i;
            }
        }
    }
    return name;
}

#endif
void SHC_CDECL report_error(int code, const char *first, const char *second,
                            const char *third)
{
    char *old;
#if SHC_VC4
    // R10's original keeps size in a stack slot, and VC4.1 does so only
    // for a volatile. R26's code is the same either way.
    volatile int size;
#else
    int size;
#endif
    int start, index;

#if !defined(_MSC_VER)
    if (code < 0 || code >= LNK_MESSAGE_COUNT) {
        return;
    }
#endif
    // Reporting grows g_string_table, and a failed growth reports
    // LNK_MEMORY_OVERFLOW. That report therefore recurses at most once.
    if (g_last_error == LNK_MEMORY_OVERFLOW) {
        return;
    }
    g_last_error = code;
    // Under NOUDF in relocatable form, LNK_UNDEFINED_SYMBOL is neither
    // printed nor stored. g_abort_requested holds only 0 or 1, so each store
    // of 0 below changes nothing.
    if (code == LNK_UNDEFINED_SYMBOL) {
        if (g_udf != LNK_OPTION_OFF || g_form != LNK_FORM_RELOCATABLE) {
            if (g_abort_requested != 1) {
                g_abort_requested = 0;
            }
            stock_printf(g_messages[code], first, second, third);
            stock_printf(g_newline);
        }
    } else {
        if (code >= FIRST_FATAL) {
            g_abort_requested = 1;
        } else if (g_abort_requested != 1 && code >= FIRST_ERROR) {
            g_abort_requested = 1;
        } else if (g_abort_requested != 1) {
            g_abort_requested = 0;
        }
        stock_printf(g_messages[code], first, second, third);
        stock_printf(g_newline);
    }
    if (code == LNK_UNDEFINED_SYMBOL && g_udf == LNK_OPTION_OFF &&
        g_form == LNK_FORM_RELOCATABLE) {
        return;
    }
    old = g_string_table;
    size = g_tables[LNK_STRING_TABLE].capacity;
    start = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
    if (old != g_string_table) {
        REBASE(first);
        REBASE(second);
#if SHC_VC4
        // R10 compares third from a register, then keeps its offset from
        // old in the argument's stack slot. VC4.1 does the same only with
        // arg's volatile read and both stores to third. The casts to unsigned
        // int would cut a 64-bit pointer, so the native build uses REBASE.
        {
            const char *arg = *(const char *volatile *)&third;
            if (old <= arg && (const char *)old + size > arg) {
                third = (const char *)((unsigned int)third - (unsigned int)old);
                third = g_string_table + (unsigned int)third;
            }
        }
#else
        REBASE(third);
#endif
    }
    g_names = g_string_table;
    stock_sprintf(g_names + start, g_messages[code], first, second, third);
    index = strlen(g_names + start) + 1;
    resize_table(LNK_STRING_TABLE, index - STRING_BLOCK);
    if (!g_interactive) {
        index = resize_table(LNK_INVOCATION_TABLE, 1);
        g_invocations = g_invocation_table;
        g_invocations[index] = start;
    } else {
        index = resize_table(LNK_SUBCOMMAND_TABLE, 1);
        g_subcommand_lines = g_subcommand_table;
        g_subcommand_lines[index].text = start;
        g_subcommand_lines[index].kind = -1;
    }
}

void SHC_CDECL symbol_error(int code, const char *name, const char *second,
                            const char *third, short special)
{
    const char *result;

    if (special == 1) {
        if (!demangle_symbol(name, &result)) {
            report_error(code, result, second, third);
        } else {
            report_error(code, name, second, third);
        }
    } else {
        report_error(code, name, second, third);
    }
}

void SHC_CDECL symbol_pair_error(int code, const char *first,
                                 const char *second, const char *third,
                                 short special)
{
    const char *decoded_first, *decoded_second;
    const char *one = first, *two = second;
    short status;

    if (special == 1) {
        status = demangle_symbol(one, &decoded_first);
        // demangle_symbol reuses one buffer, so first is copied before
        // second is demangled, and freed after the report.
        if (!status) {
            one = stock_malloc(strlen(decoded_first) + 1);
            if (!one) {
                report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                fatal_exit();
            } else {
                strcpy((char *)one, decoded_first);
            }
        }
        if (!demangle_symbol(two, &decoded_second)) {
            two = decoded_second;
        }
    }
    report_error(code, one, two, third);
    if (special == 1 && !status) {
        stock_free((void *)one);
    }
}
