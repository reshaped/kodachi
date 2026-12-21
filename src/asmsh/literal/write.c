// Writing a section's literal pool, and the comparison of two literals'
// terms.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_literal.h"
#include "asmsh_number.h"
#include "asmsh_source.h"
#include "asmsh_symbol.h"

// Define the name of literal at its place, read into name, and queue the
// literal from the location, which moves on by size bytes. The name was
// marked SYMBOL_LITERAL when the literal took it, which would make the
// definition a redefinition: the mark is cleared for it, and set again.
// symbol takes the name's symbol.
#define QUEUE_LITERAL(literal, size, name, symbol)                             \
    do {                                                                       \
        g_source_line++;                                                       \
        sprintf(g_literal_name + 3, LITERAL_FORMAT, (long)(literal).number);   \
        read_symbol_name(g_literal_name, LITERAL_NAME_BYTES, &(name));         \
        lookup_symbol(LOOKUP_USE, &(name), &(symbol));                         \
        CLEAR_FLAG(symbol, SYMBOL_LITERAL);                                    \
        lookup_symbol(LOOKUP_DEFINE, &(name), &(symbol));                      \
        (symbol)->flags |= SYMBOL_LITERAL;                                     \
        queue_pool_literal(&(literal));                                        \
        g_statement_size.high = 0;                                             \
        g_statement_size.low = (size);                                         \
        advance_location();                                                    \
    } while (0)

// The pool in slot index.
#define WRITTEN LITERAL_POOL(index)

void SHC_CDECL write_literal_pool(int index, asmsh_section *section, int final)
{
    asmsh_literal *queued;
    int previous_size_high, previous_size_low, long_count, word_count,
        pool_bytes, k, total;
    unsigned int word_end;
    asmsh_symbol *target;
    asmsh_value offset, last_word;
    asmsh_symbol_name symbol_id;
    int error;

    previous_size_high = g_statement_size.high;
    previous_size_low = g_statement_size.low;
    queued = WRITTEN.literals;
    long_count = 0;
    word_count = 0;
    for (k = 0; k < (short)WRITTEN.count; ++k) {
        if (!(signed char)queued[k].shared) {
            if (!queued[k].is_long) {
                word_count++;
            } else {
                long_count++;
            }
        }
    }
    pool_bytes = long_count * 4 + word_count * 2;
    // Two bytes of padding go between the words and the longs if the words
    // end at an address that 4 doesn't divide.
    word_end = CURRENT_ADDRESS + word_count * 2;
    if ((word_end & 3) && long_count) {
        pool_bytes += 2;
    }
    g_source_line++;
    if ((signed char)WRITTEN.branch == 1) {
        g_source_line += 2;
        g_statement_size.high = 0;
        g_statement_size.low = 4;
        advance_location();
    }
    if ((word_end & 3) && long_count) {
        total = long_count + word_count + 1;
    } else {
        total = long_count + word_count;
    }
    queue_pool_start(index, total, pool_bytes, section);
    for (k = 0; k < (short)WRITTEN.count; ++k) {
        if (!(signed char)queued[k].shared && !queued[k].is_long) {
            QUEUE_LITERAL(queued[k], 2, symbol_id, target);
        }
    }
    if ((word_end & 3) && long_count) {
        g_source_line++;
        queue_pool_padding();
        g_statement_size.high = 0;
        g_statement_size.low = 2;
        advance_location();
    }
    for (k = 0; k < (short)WRITTEN.count; ++k) {
        if (!(signed char)queued[k].shared && queued[k].is_long) {
            QUEUE_LITERAL(queued[k], 4, symbol_id, target);
        }
    }
    // The originals test final's low half.
    if (!(short) final) {
        offset.high = 0;
        offset.low = 2;
        // Nothing reads error. R10's original stores the result, and VC4.0
        // at /Od builds the store only while it is written.
        error = value_subtract(&NAMED_LOCATION, &offset, &last_word);
        (void)error;
        // The originals pass the address of last_word's low word, which
        // track_loop_statement reads as the high word, with the frame's
        // next word as the low.
#if defined(_MSC_VER)
        track_loop_statement((asmsh_value *)&last_word.low, TRACK_DATA, 0);
#else
        track_loop_statement(&last_word, TRACK_DATA, 0);
#endif
    }
    g_label.line = ++g_source_line;
    WRITTEN.state = POOL_EMPTY;
    WRITTEN.count = 0;
    WRITTEN.branch = 0;
    g_statement_size.high = previous_size_high;
    g_statement_size.low = previous_size_low;
}

void SHC_CDECL flush_pool_at_label(void)
{
    if (g_section->pool) {
        switch (CURRENT_POOL.state) {
        case POOL_BRANCHED:
            CURRENT_POOL.state = POOL_WAITING;
            break;
        case POOL_DUE:
            WRITE_DUE_POOL();
            break;
        }
    }
}

int SHC_CDECL terms_differ(const asmsh_term *left, const asmsh_term *right,
                           int count)
{
    const asmsh_term *current;
    const asmsh_term *entry;
    int position;

    current = left;
    entry = right;
    for (position = 0; position < count; position++) {
        if (current->type != entry->type) {
            return 1;
        }
        if (current->subtype != entry->subtype) {
            return 1;
        }
        if ((current->flags & VALUE_UNRESOLVED) !=
            (entry->flags & VALUE_UNRESOLVED)) {
            return 1;
        }
        if (current->value.low != entry->value.low) {
            return 1;
        }
        current = current->next;
        entry = entry->next;
    }
    return 0;
}
