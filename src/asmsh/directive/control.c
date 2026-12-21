// The directives that steer the assembly: .END in both passes, the pools
// still pending at the end, .LINE, .COMMAND and .DEFINE.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_elf.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

// Whether value lies in section: at or past its base, and below its
// end.
#if SHC_VC4 && SHC_RELEASE != 5010
// R26's original loads value's high word once for the two comparisons. VC4.0
// at /O2 compares it in memory, unless a volatile read loads it first.
#define LOAD_HIGH_WORDS(section, value)                                        \
    bound = (section)->base.high;                                              \
    upper = *(volatile unsigned int *)&(value).high
#define IN_SECTION(section, value)                                             \
    ((bound < upper ||                                                         \
      (bound == upper && (section)->base.low <= (value).low)) &&               \
     ((section)->end.high > upper ||                                           \
      ((section)->end.high == upper && (section)->end.low > (value).low)))
#else
#define LOAD_HIGH_WORDS(section, value)
#define IN_SECTION(section, value)                                             \
    (((section)->base.high < (value).high ||                                   \
      ((section)->base.high == (value).high &&                                 \
       (section)->base.low <= (value).low)) &&                                 \
     ((section)->end.high > (value).high ||                                    \
      ((section)->end.high == (value).high &&                                  \
       (section)->end.low > (value).low)))
#endif

// Make value, in section, the program's entry point.
#define SET_ENTRY(section, value)                                              \
    g_has_entry = 1;                                                           \
    g_entry_id = (section)->id;                                                \
    g_entry_address.high = (value).high;                                       \
    g_entry_address.low = (value).low;                                         \
    g_entry_section = (section)

void SHC_CDECL queue_end_directive(void)
{
#if SHC_VC4 && SHC_RELEASE != 5010
    unsigned int upper, bound;
#endif
    asmsh_expression *entry_point;
    short size;
    asmsh_line_map *saved;
    signed char j;
    asmsh_section *owner_section;
    int status;
    signed char i;
    asmsh_value plain_value;
    short parse_status;
    asmsh_value normalized;
    signed char at;
    short id;

    ensure_current_section();
    close_expansion_line(1);
    if (g_source_node->count >= 2) {
        size = (short)sizeof(*saved);
        saved = malloc(size);
        if (!saved) {
            report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
        }
        g_source_node->map->next = saved;
        saved->line = g_source_node->map->line;
        saved->file = g_source_node->map->file;
        saved->path = g_source_node->map->path;
        saved->previous = g_source_node->map;
        g_source_node->map = saved;
        close_mapped_lines(0);
        g_source_node->map = saved->previous;
    } else {
        close_mapped_lines(0);
    }
    g_source_node->count = 0;
    place_pending_pools();
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    raise_section_end();
    if ((signed char)g_pass_flags & PASS_INPUT_ENDED) {
        report_error(ASMSH_END_NOT_FOUND, NULL);
    }
    read_operand_field(1);
    if (!g_field_status && g_field_length) {
        parse_status = (short)parse_expression(PARSE_EXPRESSION, g_field_text,
                                               g_field_length, &entry_point, 4);
        if (!parse_status) {
            if (entry_point->kind == EXPR_VALUE) {
                normalized.high = entry_point->value.high;
                normalized.low = entry_point->value.low;
                status = normalize_word(&normalized);
                if (status) {
                    report_error(ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                 g_field_text);
                } else if (!(entry_point->flags & VALUE_NOT_PLAIN)) {
                    // A number must lie in a CODE section that LOCATE
                    // placed.
                    owner_section = g_sections;
                    // R10's original ends this arm with a jump past the
                    // report. VC4.0 at /Od builds that jump for the else,
                    // and none for a loop.
                next_section:
                    if (owner_section) {
                        if ((owner_section->flags & SECTION_LOCATED) &&
                            !(owner_section->flags & SECTION_TYPE)) {
                            LOAD_HIGH_WORDS(owner_section, normalized);
                            if (IN_SECTION(owner_section, normalized)) {
                                SET_ENTRY(owner_section, normalized);
                                goto done;
                            }
                        }
                        owner_section = owner_section->next;
                        goto next_section;
                    } else {
                        report_error(ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                     g_field_text);
                    }
                } else if (entry_point->flags & VALUE_NOT_ADDRESS) {
                    report_error(ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                 g_field_text);
                } else if (!(entry_point->place & PLACE_COMBINED)) {
                    // An address must lie in its own section, a CODE
                    // one.
                    read_operand_value(entry_point, &plain_value, &id,
                                       &owner_section);
                    if (owner_section) {
                        if (!(owner_section->flags & SECTION_TYPE)) {
                            LOAD_HIGH_WORDS(owner_section, normalized);
#if SHC_VC4 && SHC_RELEASE != 5010
                            // R26's original holds the report before the
                            // entry, and R10's after it.
                            if (!IN_SECTION(owner_section, normalized)) {
                                report_error(
                                    ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                    g_field_text);
                            } else {
                                SET_ENTRY(owner_section, normalized);
                            }
#else
                            if (IN_SECTION(owner_section, normalized)) {
                                SET_ENTRY(owner_section, normalized);
                            } else {
                                report_error(
                                    ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                    g_field_text);
                            }
#endif
                        } else {
                            report_error(ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                         g_field_text);
                        }
                    } else {
                        report_error(ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                     g_field_text);
                    }
                } else {
                    report_error(ASMSH_ILLEGAL_EXECUTION_START_ADDRESS,
                                 g_field_text);
                }
            } else {
                report_error(ASMSH_ILLEGAL_OPERAND_506, g_field_text);
            }
        }
    done:
        status = check_field_end();
    } else if (!g_field_status) {
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    // The packet holds the entry's address, its words high first, each
    // word's high byte first.
    PACKET[0] = DIRECTIVE_END;
    PACKET[1] = g_has_entry;
    for (i = 0; i < 2; ++i) {
        for (j = 0; j < 4; ++j) {
            at = (signed char)(i * 4 + j + 2);
            PACKET[(int)at] =
                (unsigned char)(((const int *)&g_entry_address)[(int)i] >>
                                (24 - j * 8));
        }
    }
    queue_packet(TAG_DIRECTIVE, 1 + VALUE_PACKET_BYTES);
    g_pass_flags = (unsigned char)((signed char)g_pass_flags | PASS_ENDED);
    if (!(signed char)g_has_entry) {
        g_row_flags = 0;
    } else {
        g_row_flags = ROW_CODE | ROW_UNREAD;
    }
}

#if SHC_VC4
// R26's original stores the row's count, then copies the entry's low word
// and its section, one after the other. VC4.0 at /O2 does so only if the
// count and the section are volatile. The original sets the pass's flag in
// memory, where VC4.0 sets a plain one in AL.
#define RENDER_REMAINING (*(volatile int *)&g_render_remaining)
#define ENTRY_SECTION (*(asmsh_section *volatile *)&g_entry_section)
#define PASS_FLAGS (*(volatile unsigned char *)&g_pass_flags)
#else
#define RENDER_REMAINING g_render_remaining
#define ENTRY_SECTION g_entry_section
#define PASS_FLAGS g_pass_flags
#endif

void SHC_CDECL read_end_directive(void)
{
#if SHC_VC4 && SHC_RELEASE == 5010
    signed char i;
#endif

    raise_section_end();
    if ((signed char)PACKET[1] == 1) {
        RENDER_REMAINING = 4;
#if SHC_VC4 && SHC_RELEASE == 5010
        // R10's original copies the low word a byte at a time.
        for (i = 0; i < 4; i++) {
            g_render_bytes[(int)i] = PACKET[i + 1 + VALUE_PACKET_LOW];
        }
#else
        memcpy(g_render_bytes, PACKET + 1 + VALUE_PACKET_LOW, 4);
#endif
        g_section = ENTRY_SECTION;
    }
    PASS_FLAGS = (unsigned char)((signed char)g_pass_flags | PASS_ENDED);
}

// The pools' slots, from 1. Slot 0 holds the totals.
#define POOLS (&g_pool_slots[1].pool)

void SHC_CDECL place_pending_pools(void)
{
    int i;
#if defined(_MSC_VER)
    int j, word, byte;
#endif

    if (g_section->pool) {
        switch (POOLS[g_section->pool - 1].state) {
        case POOL_WAITING:
        case POOL_BRANCHED:
            POOLS[g_section->pool - 1].branch = 1;
            write_literal_pool(g_section->pool, g_section, 1);
            break;
        case POOL_DUE:
            POOLS[g_section->pool - 1].branch = 0;
            write_literal_pool(g_section->pool, NULL, 1);
            break;
        }
        g_pool_slots[0].totals.pools--;
        free(POOLS[g_section->pool - 1].literals);
        POOLS[g_section->pool - 1].literals = NULL;
        POOLS[g_section->pool - 1].section = NULL;
        g_section->pool = 0;
    }
    for (i = 0; i < POOL_LIMIT; i++) {
        if (POOLS[i].literals) {
            switch (POOLS[i].state) {
            case POOL_WAITING:
            case POOL_BRANCHED:
                POOLS[i].branch = 1;
                break;
            }
            if (POOLS[i].state) {
                // Return to the pool's section, in both passes, and write
                // the pool at its end.
                PACKET[0] = DIRECTIVE_SECTION;
#if defined(_MSC_VER)
                word = (int)POOLS[i].section;
                for (j = 0; j < 4; ++j) {
                    byte = (word >> (24 - j * 8)) & 0xff;
                    PACKET[j + 1] = (unsigned char)byte;
                }
#else
                // The native build queues the pointer whole, at the host's
                // width.
                copy_bytes((const unsigned char *)&POOLS[i].section, PACKET + 1,
                           sizeof(POOLS[i].section));
#endif
                queue_packet(TAG_DIRECTIVE, 1 + sizeof(POOLS[i].section));
                raise_section_end();
                activate_section(POOLS[i].section);
                write_literal_pool(i + 1, POOLS[i].section, 1);
            }
            g_pool_slots[0].totals.pools--;
            free(POOLS[i].literals);
            POOLS[i].literals = NULL;
            POOLS[i].section->pool = 0;
            POOLS[i].section = NULL;
        }
    }
}

// The digits of g_line_maximum, the greatest line .LINE takes.
#define LINE_DIGITS 5

// The .LINE handler's refusal of its operand.
#define REFUSE_LINE()                                                          \
    {                                                                          \
        report_error(ASMSH_ILLEGAL_OPERAND_523, g_field_text);                 \
        return;                                                                \
    }

void SHC_CDECL queue_line_mapping(void)
{
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original reads the number through number_cursor. VC4.0 at /O2
    // settles its registers by the order of these declarations. With at
    // below line_number, it keeps at in DX while it copies an include
    // file's path. With slot above at, it adds the two addresses of that
    // path's byte in different orders, and so works the address out at
    // each read. No count of names above the function brings out either
    // with at declared after digit_count and slot beside its use.
    char *scan;
    short filename_set, new_file, remaining, digit_count, file_chars;
    short compare_result, size;
    unsigned short line_number;
    int slot;
    short at;
    char digit_text[10];
    char path[260];
    char *number_cursor, *file_copy, *file_start, *saved_num;
    asmsh_line_map *line;
    int backslash, i, c;
    unsigned int skip;
    const char *source_path;
#else
    short file_chars;
    unsigned short line_number;
    short compare_result, size, new_file;
    asmsh_line_map *line;
    char *file_copy;
    int i;
    char path[260];
    short digit_count, at;
    int backslash;
    short remaining, filename_set;
    char digit_text[10];
    unsigned int skip;
    const char *source_path;
    char *scan;
    int c;
    char *file_start, *saved_num;
    int slot;
#define number_cursor scan
#endif

    filename_set = 0;
    new_file = 0;
    g_row_flags = 0;
    if (g_has_label) {
        report_at(ASMSH_ILLEGAL_SYMBOL_DEFINITION_811, g_label.line, 0);
    }
    if (g_macro_depth > 0 || g_awhile_depth > 0 || g_arepeat_depth > 0) {
        report_error(ASMSH_ILLEGAL_LINE_POSITION, NULL);
        return;
    }
    read_operand_field(1);
    if (g_field_status || !g_field_length) {
        REFUSE_LINE();
    }
    scan = g_field_text;
    remaining = g_field_length;
    if (*scan == '"') {
        filename_set = 1;
        ++scan;
        if (!--remaining) {
            REFUSE_LINE();
        }
        for (;;) {
            if (*scan == '"') {
                REFUSE_LINE();
            } else {
                // R10's original stores file_start and saved_num, which
                // nothing reads.
                file_start = scan;
                (void)file_start;
                file_chars = 0;
                break;
            }
        }
        for (;;) {
            if (*scan == '"') {
                if (!file_chars) {
                    REFUSE_LINE();
                }
                break;
            } else {
#if !defined(_MSC_VER)
                if (file_chars >= (int)sizeof(path) - 1) {
                    REFUSE_LINE();
                }
#endif
                path[file_chars] = *scan;
                ++file_chars;
                path[file_chars] = 0;
                ++scan;
                if (!--remaining) {
                    REFUSE_LINE();
                }
            }
        }
        // Find the last '\\'. A Shift JIS byte after a lead byte can be
        // 0x5c, so it is passed over.
        skip = 0;
        backslash = 0;
        for (i = 0; file_chars > i; ++i) {
            if (skip == 1) {
                skip = 0;
            } else {
                c = path[i] & 0xff;
                if (path[i] == '\\') {
                    backslash = i;
                } else if (SJIS_LEAD(c)) {
                    skip = 1;
                }
            }
        }
        for (i = backslash; file_chars > i; ++i) {
            if ((path[i] & 0xff) >= 0x80 || path[i] == ' ' || path[i] == '-') {
                REFUSE_LINE();
            }
        }
        if (g_field_separator != ',') {
            REFUSE_LINE();
        }
        read_operand_field(1);
        if (g_field_status || !g_field_length) {
            REFUSE_LINE();
        }
        scan = g_field_text;
        remaining = g_field_length;
    }
#if SHC_VC4 && SHC_RELEASE != 5010
    number_cursor = scan;
#endif
    for (;;) {
        if (*number_cursor != ' ' && *number_cursor != '\t') {
            saved_num = number_cursor;
            (void)saved_num;
            digit_count = 0;
            break;
        } else {
            ++number_cursor;
            if (!--remaining) {
                REFUSE_LINE();
            }
        }
    }
    for (;;) {
        if (*number_cursor == ' ' || *number_cursor == '\t') {
            if (!digit_count) {
                REFUSE_LINE();
            }
            break;
        } else if (*number_cursor >= '0' && *number_cursor <= '9') {
            digit_text[digit_count] = *number_cursor;
            ++digit_count;
            digit_text[digit_count] = 0;
            if (digit_count > LINE_DIGITS) {
                REFUSE_LINE();
            }
            ++number_cursor;
            if (!--remaining) {
                break;
            }
        } else {
            REFUSE_LINE();
        }
    }
#if SHC_VC4 && SHC_RELEASE != 5010
    scan = number_cursor;
#else
#undef number_cursor
#endif
    if (g_field_separator == ',') {
        REFUSE_LINE();
    }
    for (;;) {
        if (!remaining) {
            break;
        }
        if (!*scan || *scan == ';') {
            break;
        }
        if (*scan == ' ' || *scan == '\t') {
            ++scan;
            --remaining;
        } else {
            report_error(ASMSH_TOO_MANY_OPERANDS_OR_ILLEGAL_COMMENT,
                         g_field_text);
            break;
        }
    }
    if (digit_count == LINE_DIGITS &&
        (compare_result = (short)strcmp(digit_text, g_line_maximum)) > 0) {
        REFUSE_LINE();
    }
    line_number = 0;
    for (at = 0;; ++at) {
        if (!digit_text[at]) {
            break;
        }
        line_number =
            (unsigned short)(line_number * 10 + (digit_text[at] - '0'));
    }
    if (!line_number) {
        REFUSE_LINE();
    }
#if !defined(_MSC_VER)
    // The native build refuses a drive before it allocates the link. The
    // originals refuse it after, and leak the link.
    if (filename_set && path[1] == ':' && path[2] != '\\') {
        REFUSE_LINE();
    }
#endif
    size = sizeof(*line);
    line = malloc(size);
    if (!line) {
        report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
    }
#if !defined(_MSC_VER)
    line->next = NULL;
#endif
    line->line = line_number;
    if (filename_set == 1) {
#if defined(_MSC_VER)
        if (path[1] == ':' && path[2] != '\\') {
            REFUSE_LINE();
        }
#endif
        if (g_source_node->first &&
            !(compare_result = (short)strcmp(path, g_source_node->map->path))) {
            line->path = g_source_node->map->path;
        } else {
            size = sizeof(path);
            file_copy = malloc(size);
            if (!file_copy) {
                report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
            }
            for (at = 0;; ++at) {
                file_copy[at] = path[at];
                if (!path[at]) {
                    break;
                }
            }
            line->path = file_copy;
            add_source_file(path, path);
            new_file = 1;
            track_source_name(NAME_MAPPED, path);
            update_elf_scope(SCOPE_LINE);
        }
    } else if (!g_source_node->first) {
        size = sizeof(path);
        file_copy = malloc(size);
        if (!file_copy) {
            report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
        }
        if (g_include_level == 0) {
            source_path = (const char *)g_primary_input;
            for (at = 0;; ++at) {
                file_copy[at] = *source_path;
                if (!*source_path) {
                    break;
                }
                ++source_path;
            }
        } else {
            slot = (int)g_include_level - 1;
            for (at = 0;; ++at) {
                file_copy[at] = *(g_include_paths[slot] + at);
#if SHC_VC4 && SHC_RELEASE != 5010
                // R26's original works the byte's address out again for
                // this test. VC4.0 at /O2 keeps it in EDX, unless the byte
                // is volatile.
                if (!((volatile char *)g_include_paths[slot])[at]) {
#else
                if (!*(g_include_paths[slot] + at)) {
#endif
                    break;
                }
            }
        }
        line->path = file_copy;
    } else {
        line->path = g_source_node->map->path;
    }
    if (new_file == 1) {
        line->file = g_elf_source_id;
        g_elf_source_id++;
    } else {
        line->file = g_file_number;
    }
    if (!g_source_node->first) {
        g_source_node->first = line;
        line->previous = NULL;
    } else {
        g_source_node->map->next = line;
        line->previous = g_source_node->map;
    }
    g_source_node->map = line;
    g_source_node->has_map = 1;
    close_mapped_lines(0);
    g_source_node->count++;
    g_line_pending = 1;
    PACKET[0] = DIRECTIVE_LINE;
    queue_packet(TAG_DIRECTIVE, 1);
}

void SHC_CDECL read_line_mapping(void)
{
    UNUSED_LOCAL(unsigned char unused[4]);

    g_mapping_pending = 1;
}

void SHC_CDECL skip_command(void)
{
    asmsh_symbol *target;
    int found;

    g_row_flags = 0;
    if (g_has_label) {
        ensure_current_section();
        flush_pool_at_data();
        if (g_label_local != 1) {
            open_line_entry(LINE_STATEMENT);
        }
        found = lookup_symbol(LOOKUP_DEFINE, &g_label, &target);
        if (found & FOUND_REGISTER) {
            report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line,
                      0);
        } else if (found & FOUND_REDEFINED) {
            report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        } else {
            g_row_flags = ROW_LABEL;
            if (g_label_local != 1) {
                begin_local_block();
            }
        }
    }
    read_operand_field(1);
    if (g_field_status || !g_field_length) {
        return;
    }
    while (FIELD_SEPARATOR == ',') {
        read_operand_field(1);
    }
}

void SHC_CDECL queue_define(void)
{
    char string[SOURCE_LINE_BYTES + 1], *text;
    int invalid = 0, complete, number, i;

    g_row_flags = 0;
    if (!g_has_label) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
        return;
    } else if (g_label_local == 1) {
        report_error(ASMSH_ILLEGAL_LOCAL_LABEL, NULL);
        return;
    }
    if (g_label.spelling[0] == '$' && !g_label.spelling[1]) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
        return;
    }
    if (g_label.size == SPELLING_LONG || g_label.size == SPELLING_CUT) {
        g_label.length = DEFINE_NAME_BYTES;
        g_label.spelling[DEFINE_NAME_BYTES] = 0;
        if (g_label.size == SPELLING_LONG) {
            report_error(ASMSH_SYMBOL_NAME_TOO_LONG, NULL);
        }
    }
    read_operand_field(1);
    if (g_field_status || !g_field_length) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
        return;
    }
    text = g_field_text;
    if (*text != '"') {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
        return;
    }
    text++;
    complete = 0;
    for (number = 0, i = 0; number < SOURCE_LINE_BYTES - 1;
         ++number, ++i, ++text) {
        if (*text == '"') {
            if (!complete) {
                i--;
                complete = 1;
            } else {
                complete = 0;
                string[i] = '"';
            }
        } else if (!*text) {
            if (!complete) {
                invalid = 1;
            }
            string[i] = 0;
            break;
        } else if (*text == ';') {
            if (complete == 1) {
                string[i] = 0;
                break;
            }
            string[i] = ';';
        } else {
            if (complete == 1) {
                if (*text != '\t' && *text != ' ') {
                    invalid = 1;
                }
                string[i] = 0;
                break;
            }
            string[i] = *text;
        }
    }
#if !defined(_MSC_VER)
    // A string that runs the scan's whole 255 bytes gets no terminator in
    // the originals. The native build ends it here.
    string[i] = 0;
#endif
    if (*text && *text != ';' && !invalid) {
        text++;
        while (*text && *text != ';') {
            if (*text != '\t' && *text != ' ') {
                report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
                break;
            }
            ++text;
        }
    }
    if (invalid == 1) {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_SOURCE_STATEMENT_603);
    } else {
        insert_define(0, g_label.spelling, string);
        PACKET[0] = DIRECTIVE_DEFINE;
        queue_packet(TAG_DIRECTIVE, 1);
    }
}

void SHC_CDECL read_define(void)
{
    g_define_pending = 1;
}
