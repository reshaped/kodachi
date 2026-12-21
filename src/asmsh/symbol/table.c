// The symbol table: its one lookup, the lines that name each symbol, and the
// register names the lookup tries first.
#include "asmsh_diagnostic.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_statement.h"
#include "asmsh_symbol.h"

// The longest register name, as g_register_names spells it.
#define REGISTER_NAME_BYTES 8

// The groups of g_sorted_symbols, by the first byte of a name.
#define GROUP_EXCLAMATION 0
#define GROUP_DOLLAR 1
#define GROUP_PERCENT 2
#define GROUP_LOCAL 3
#define GROUP_UPPER 4
#define GROUP_UNDERSCORE 30
#define GROUP_LOWER 31
#define GROUP_TILDE (SYMBOL_GROUPS - 1)

// What lookup_symbol does with a symbol it found or made. list_mode is
// SWITCH_OFF unless the listing and its cross reference are both on.
#define DEFINE_LABEL(symbol)                                                   \
    assign_symbol_value((symbol), &NAMED_LOCATION);                            \
    (symbol)->section_id = (unsigned short)g_section_id;                       \
    (symbol)->section = g_section;                                             \
    NOTE_SOURCE(symbol)
#define NOTE_SOURCE(symbol)                                                    \
    (symbol)->file = name->file;                                               \
    (symbol)->line = name->line;                                               \
    (symbol)->origin = name->origin
#define NOTE_LINE(symbol, definition)                                          \
    if (list_mode <= SWITCH_ON) {                                              \
        append_symbol_reference((symbol), (definition), name->line);           \
    }

// R10's original reads the name's length at each use, and R26's reads it
// once, for the register's key and the bucket.
#if SHC_VC4 && SHC_RELEASE != 5010
#define NAME_LENGTH length
#else
#define NAME_LENGTH (name->length)
#endif

short SHC_CDECL lookup_symbol(int mode, const asmsh_symbol_name *name,
                              asmsh_symbol **out)
{
    char register_key[REGISTER_NAME_BYTES];
#if SHC_VC4 && SHC_RELEASE != 5010
    short length;
#endif
    int group;
    char list_mode;
    int offset;
    int upper_word, start, high, lower_word, mid, home_index, span;
    unsigned char *letters;
    short result_code;
    asmsh_symbol *bucket_entry, *appended, *earlier;
    int prefix, order;
    asmsh_symbol *other;

    apply_shcpu();
    g_cpu_settled = 1;
    if (!g_opcodes_ready) {
        filter_opcodes();
        filter_registers();
        g_opcodes_ready = 1;
    }
#if SHC_VC4 && SHC_RELEASE != 5010
    length = name->length;
#endif
    if (NAME_LENGTH <= REGISTER_NAME_BYTES) {
        for (offset = 0; offset < NAME_LENGTH; offset++) {
            if (name->spelling[offset] >= 'a') {
                register_key[offset] = name->spelling[offset] - ('a' - 'A');
            } else {
                register_key[offset] = name->spelling[offset];
            }
        }
        for (; offset < REGISTER_NAME_BYTES; offset++) {
            register_key[offset] = ' ';
        }
        upper_word = (unsigned int)register_key[0] << 24;
        upper_word |= (int)((unsigned int)register_key[1] << 16);
        upper_word |= (int)((unsigned int)register_key[2] << 8);
        upper_word |= register_key[3];
        lower_word = (unsigned int)register_key[4] << 24;
        lower_word |= (int)((unsigned int)register_key[5] << 16);
        lower_word |= (int)((unsigned int)register_key[6] << 8);
        lower_word |= register_key[7];
        // The search ends when its bounds are a row apart, after testing
        // both. With no registers it reads the row before the table.
        start = 0;
        high = g_register_count - 1;
        for (;;) {
            mid = start + (high - start) / 2;
            if (mid == start) {
                if (g_register_names[start].name[0] == upper_word &&
                    g_register_names[start].name[1] == lower_word) {
                    *out = (asmsh_symbol *)&g_register_names[start];
                    result_code = FOUND_REGISTER;
                    result_code |= g_register_names[start].code & FOUND_CODE;
                    return result_code;
                }
                if (g_register_names[high].name[0] == upper_word &&
                    g_register_names[high].name[1] == lower_word) {
                    *out = (asmsh_symbol *)&g_register_names[high];
                    result_code = FOUND_REGISTER;
                    result_code |= g_register_names[high].code & FOUND_CODE;
                    return result_code;
                }
                break;
            }
            if (upper_word == g_register_names[mid].name[0]) {
                if (lower_word == g_register_names[mid].name[1]) {
                    *out = (asmsh_symbol *)&g_register_names[mid];
                    result_code = FOUND_REGISTER;
                    result_code |= g_register_names[mid].code & FOUND_CODE;
                    return result_code;
                }
                if (lower_word > g_register_names[mid].name[1]) {
                    start = mid;
                } else {
                    high = mid;
                }
            } else if (upper_word > g_register_names[mid].name[0]) {
                start = mid;
            } else {
                high = mid;
            }
        }
    }
    if (!(signed char)g_list_mode &&
        (signed char)g_default_modes.listing == SWITCH_ON) {
        list_mode = SWITCH_UNSET;
    } else if ((signed char)g_list_mode == SWITCH_ON) {
        list_mode = SWITCH_UNSET;
    } else {
        list_mode = SWITCH_OFF;
    }
    if (!list_mode) {
        if (!(signed char)g_cross_reference &&
            (signed char)g_default_modes.cross_reference != SWITCH_OFF) {
            list_mode = SWITCH_UNSET;
        } else if ((signed char)g_cross_reference == SWITCH_ON) {
            list_mode = SWITCH_UNSET;
        } else {
            list_mode = SWITCH_OFF;
        }
    }
    result_code = 0;
    home_index = 0;
    for (offset = 0; offset < NAME_LENGTH; offset++) {
        home_index += name->spelling[offset];
    }
    home_index &= SYMBOL_BUCKETS - 1;
    bucket_entry = g_symbol_buckets[home_index];
    if (bucket_entry) {
        // VC4.0 at /Od gives this loop, written as one, a jump less than
        // R10's original has, and the one of the sorted names two more.
    next_in_bucket:
        if (bucket_entry->length == name->length &&
            !compare_name((const char *)bucket_entry->name,
                          (char *)name->spelling, name->length, 0)) {
            *out = bucket_entry;
            switch (mode) {
            case LOOKUP_DEFINE:
                if (bucket_entry->flags & (SYMBOL_DEFINED | SYMBOL_LITERAL)) {
                    result_code = FOUND_REDEFINED;
                    bucket_entry->flags |= SYMBOL_REDEFINED;
                } else {
                    bucket_entry->flags |= SYMBOL_DEFINED;
                    if (name->local == 1) {
                        bucket_entry->flags |= SYMBOL_LOCAL;
                    }
                    if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
                        bucket_entry->flags |= SYMBOL_DEBUG;
                    } else {
                        CLEAR_FLAG(bucket_entry, SYMBOL_DEBUG);
                    }
                    DEFINE_LABEL(bucket_entry);
                }
                NOTE_LINE(bucket_entry, 1);
                break;
            case LOOKUP_USE:
                bucket_entry->used = 1;
                // fall through
            case LOOKUP_REFER:
                NOTE_LINE(bucket_entry, 0);
                break;
            case LOOKUP_DECLARE:
                NOTE_SOURCE(bucket_entry);
                NOTE_LINE(bucket_entry, 1);
                break;
            }
            return result_code;
        }
        // R10's original jumps to add from the else, though add comes
        // next. Without the else, its code is 10 bytes shorter.
        if (bucket_entry->next) {
            bucket_entry = bucket_entry->next;
            goto next_in_bucket;
        } else {
            goto add;
        }
    }
add:
    span = sizeof(*appended);
    appended = (asmsh_symbol *)pool_alloc(span);
    if (!appended) {
        report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
    }
    letters = (unsigned char *)appended;
    for (offset = 0; span > offset; offset++) {
        *letters++ = 0;
    }
    letters = pool_alloc(name->length);
    if (!letters) {
        report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
    }
    if (!bucket_entry) {
        g_symbol_buckets[home_index] = appended;
    } else {
        bucket_entry->next = appended;
    }
    bucket_entry = appended;
    if (list_mode <= SWITCH_ON) {
#if !defined(_MSC_VER)
        // The originals leave group unset for a name that starts with any
        // other byte. The native build lists such a name with '~'.
        group = GROUP_TILDE;
#endif
        if (name->spelling[0] >= 'A' && name->spelling[0] <= 'Z') {
            group = name->spelling[0] - 'A' + GROUP_UPPER;
        } else if (name->spelling[0] >= 'a' && name->spelling[0] <= 'z') {
            group = name->spelling[0] - 'a' + GROUP_LOWER;
        } else if (name->spelling[0] == '$') {
            group = GROUP_DOLLAR;
        } else if (name->spelling[0] == '_') {
            group = GROUP_UNDERSCORE;
        } else if (name->spelling[0] == '!') {
            group = GROUP_EXCLAMATION;
        } else if (name->spelling[0] == '%') {
            group = GROUP_PERCENT;
        } else if (name->spelling[0] == '?') {
            group = GROUP_LOCAL;
        } else if (name->spelling[0] == '~') {
            group = GROUP_TILDE;
        }
        if (!g_sorted_symbols[group]) {
            g_sorted_symbols[group] = appended;
            bucket_entry->sorted = NULL;
        } else {
            earlier = NULL;
            other = g_sorted_symbols[group];
        next_sorted:
            // The new name goes before the first name it sorts below. Where
            // one is the other's prefix, the shorter sorts first: offset is 1
            // while the new name is the longer.
            if (other->length >= name->length) {
                offset = 0;
                prefix = name->length;
            } else {
                offset = 1;
                prefix = other->length;
            }
            order =
                compare_name(name->spelling, (char *)other->name, prefix, 0);
            if ((!order && !offset) || order == KEY_SORTS_FIRST) {
                if (!earlier) {
                    bucket_entry->sorted = g_sorted_symbols[group];
                    g_sorted_symbols[group] = bucket_entry;
                } else {
                    bucket_entry->sorted = earlier->sorted;
                    earlier->sorted = bucket_entry;
                }
            } else if (other->sorted) {
                earlier = other;
                other = other->sorted;
                goto next_sorted;
            } else {
                bucket_entry->sorted = NULL;
                other->sorted = bucket_entry;
            }
        }
    }
    bucket_entry->name = letters;
    for (offset = 0; offset < name->length; offset++) {
        *letters++ = name->spelling[offset];
    }
    bucket_entry->length = name->length;
    bucket_entry->used = 0;
    *out = appended;
    switch (mode) {
    case LOOKUP_DEFINE:
        bucket_entry->flags = SYMBOL_DEFINED;
        if (g_debug_symbols <= DEBUG_SYMBOLS_ON) {
            bucket_entry->flags |= SYMBOL_DEBUG;
        } else {
            CLEAR_FLAG(bucket_entry, SYMBOL_DEBUG);
        }
        DEFINE_LABEL(bucket_entry);
        NOTE_LINE(bucket_entry, 1);
        break;
    case LOOKUP_USE:
        bucket_entry->used = 1;
        // fall through
    case LOOKUP_REFER:
        NOTE_LINE(bucket_entry, 0);
        break;
    case LOOKUP_DECLARE:
        NOTE_SOURCE(bucket_entry);
        NOTE_LINE(bucket_entry, 1);
    }
    if (name->local == 1) {
        bucket_entry->flags |= SYMBOL_LOCAL;
    }
    return result_code;
}

void SHC_CDECL append_symbol_reference(asmsh_symbol *symbol, int definition,
                                       int line)
{
    asmsh_references *tail, *node;
    int i;

    if (definition == 1) {
        line |= REFERENCE_DEFINES;
    }
    if (!symbol->references) {
        node = (asmsh_references *)pool_alloc(sizeof(asmsh_references));
        if (!node) {
            report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
        }
        symbol->references = node;
        tail = node;
        tail->next = NULL;
        tail->number[0] = line;
        for (i = 1; i < REFERENCE_LINES; i++) {
            tail->number[i] = 0;
        }
        return;
    }
    tail = symbol->references;
    while (tail->next) {
        tail = tail->next;
    }
    for (i = 0; i < REFERENCE_LINES; i++) {
        if (!tail->number[i]) {
            tail->number[i] = line;
            return;
        }
    }
    node = (asmsh_references *)pool_alloc(sizeof(asmsh_references));
    if (!node) {
        report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
    }
    tail->next = node;
    tail = node;
    tail->next = NULL;
    tail->number[0] = line;
    for (i = 1; i < REFERENCE_LINES; i++) {
        tail->number[i] = 0;
    }
}

void SHC_CDECL assign_symbol_value(asmsh_symbol *symbol,
                                   const asmsh_value *value)
{
    symbol->value.high = 0;
#if SHC_VC4
    // R10's original moves value to its low word, then reads it there.
    // VC4.0 at /Od builds that only as written. R26's code is the same
    // either way.
    value = (const asmsh_value *)&value->low;
    symbol->value.low = *(const unsigned int *)value;
#else
    symbol->value.low = value->low;
#endif
}

void SHC_CDECL assign_symbol_section(asmsh_symbol *symbol,
                                     const asmsh_value *value,
                                     unsigned short id,
                                     const asmsh_section *section)
{
    assign_symbol_value(symbol, value);
    symbol->section_id = id;
    symbol->section = (asmsh_section *)section;
}

void SHC_CDECL filter_registers(void)
{
#if SHC_VC4 && SHC_RELEASE != 5010
    asmsh_register_name *kept;
#endif
    int target, count, i;
#if SHC_VC4 && SHC_RELEASE != 5010
    int limit;
#endif

    switch ((signed char)g_cpu) {
    case CPU_SH1:
        target = CPU_TARGET(CPU_SH1);
        break;
    case CPU_SH2:
        target = CPU_TARGET(CPU_SH2);
        break;
    case CPU_SH3:
        target = CPU_TARGET(CPU_SH3);
        break;
    case CPU_SHDSP:
        target = CPU_TARGET(CPU_SHDSP);
        break;
    case CPU_SH3E:
        target = CPU_TARGET(CPU_SH3E);
        break;
    case CPU_SH4:
        target = CPU_TARGET(CPU_SH4);
        if ((signed char)g_emulation == 1) {
            target |= TARGET_EMULATION;
        }
        break;
    case CPU_SH2E:
        target = CPU_TARGET(CPU_SH2E);
        break;
    case CPU_SH3DSP:
        target = CPU_TARGET(CPU_SH3DSP);
        break;
    }
    count = 0;
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original reads the table's count once, into a local, and
    // stores through a pointer to the row that a name moves to.
    i = 0;
    limit = g_register_count;
    for (; i < limit; i++) {
        if (g_register_names[i].targets & target) {
            if (i != count) {
                kept = &g_register_names[count];
                kept->name[0] = g_register_names[i].name[0];
                kept->name[1] = g_register_names[i].name[1];
                kept->code = g_register_names[i].code;
            }
            count++;
        }
    }
#else
    for (i = 0; i < g_register_count; i++) {
        if (target & g_register_names[i].targets) {
            if (i != count) {
                g_register_names[count].name[0] = g_register_names[i].name[0];
                g_register_names[count].name[1] = g_register_names[i].name[1];
                g_register_names[count].code = g_register_names[i].code;
            }
            count++;
        }
    }
#endif
    g_register_count = count;
}
