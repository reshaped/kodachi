// A command's fields matched against its syntax rows, with the address reader
// and character tests they use, and the checks once a link's commands end.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_mangle.h"
#include "lnk_tables.h"

// The argument table grows ARGUMENT_BLOCK entries at a time.
#define ARGUMENT_BLOCK 100

// A name stored after its length byte and cut to NAME_LIMIT characters ends
// at NAME_END. LNK_IDENTIFIER_TOO_LONG reports a name that is cut.
#define NAME_END (NAME_LIMIT + 1)

// A quoted C++ name may have CPP_NAME_LIMIT characters. A longer one is an
// illegal symbol name, LNK_ILLEGAL_SYMBOL_NAME.
#define CPP_NAME_LIMIT 512

#define SKIP_SPACE()                                                           \
    do {                                                                       \
        while (g_command_buffer[g_command_pos] == ' ' ||                       \
               g_command_buffer[g_command_pos] == '\t') {                      \
            ++g_command_pos;                                                   \
        }                                                                      \
    } while (0)

// FOLDED reads the byte at g_command_pos in capitals. RAW reads it as
// typed. ARG is the entry a field's value goes to.
#define FOLDED g_command_text[g_command_pos]
#define RAW g_command_buffer[g_command_pos]
#define DELIMITER() is_delimiter(g_command_text + g_command_pos)
#define ARG g_arguments[g_argument_count]

// Append c to the string at next. Past each STRING_BLOCK bytes the string
// reserves another block, which can move g_string_table. SAVE_CHAR then reloads
// g_names. Offsets such as next survive the move. CLOSE_FIELD terminates the
// string and gives back the bytes it left unused.
#define SAVE_CHAR(c)                                                           \
    do {                                                                       \
        if (used >= STRING_BLOCK) {                                            \
            resize_table(LNK_STRING_TABLE, STRING_BLOCK);                      \
            g_names = g_string_table;                                          \
            used = 0;                                                          \
        }                                                                      \
        g_names[next] = (c);                                                   \
        ++used;                                                                \
        ++next;                                                                \
    } while (0)
#define CLOSE_FIELD()                                                          \
    do {                                                                       \
        SAVE_CHAR(0);                                                          \
        resize_table(LNK_STRING_TABLE, used - STRING_BLOCK);                   \
    } while (0)
#define SAVE_REST()                                                            \
    do {                                                                       \
        while (!DELIMITER()) {                                                 \
            SAVE_CHAR(RAW);                                                    \
            ++g_command_pos;                                                   \
        }                                                                      \
        CLOSE_FIELD();                                                         \
    } while (0)
#define REQUIRE_TEXT()                                                         \
    do {                                                                       \
        if (DELIMITER()) {                                                     \
            resize_table(LNK_STRING_TABLE, -STRING_BLOCK);                     \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
    } while (0)

// R26 reads g_command_buffer as g_command_text plus the distance between
// the buffers. VC5.0 emits that only for this arithmetic on addresses as
// unsigned longs. R10 and the native build index g_command_buffer.
#if SHC_VC5
#define RAW_DELTA()                                                            \
    ((unsigned long)g_command_buffer - (unsigned long)g_command_text)
#define RAW_BYTE(i)                                                            \
    (*(const char *)((unsigned long)g_command_text + ((i) + delta)))
#define SET_RAW_DELTA()                                                        \
    do {                                                                       \
        base = (unsigned long)g_command_text;                                  \
        delta = (unsigned long)g_command_buffer - base;                        \
    } while (0)
#else
#define RAW_BYTE(i) g_command_buffer[i]
#define SET_RAW_DELTA() ((void)0)
#endif

// Copy a quoted field as typed to g_field_text at offset, and set count to its
// length. The closing quote stays for the next row. An empty field, or one with
// no closing quote, returns LNK_SYNTAX_ERROR.
#define READ_QUOTED(offset, count)                                             \
    do {                                                                       \
        closed = 0;                                                            \
        count = 0;                                                             \
        while (FOLDED) {                                                       \
            SET_RAW_DELTA();                                                   \
            if (FOLDED == '"') {                                               \
                closed = 1;                                                    \
                break;                                                         \
            }                                                                  \
            index = g_command_pos;                                             \
            g_field_text[(offset) + count] = RAW_BYTE(index);                  \
            ++g_command_pos;                                                   \
            ++count;                                                           \
        }                                                                      \
        g_field_text[(offset) + count] = 0;                                    \
        if (!closed || !count) {                                               \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
    } while (0)

// The arms accept and store a field in the shape each compiler needs.
//
// R26's cases return at once or jump to a shared tail. VC5.0 builds R26's
// code only from those jumps. With R10's shape, VC5.0 tests the module
// name's length again in LNK_TAG_MODULE. It also lays the cases out in
// another order.
//
// R10 stores each value in its own case and breaks out of the switch on
// tag. VC4.1 builds that from the #else arm, which puts each value in
// status first. With ARG.value = store_substring(...), VC4.1 swaps ECX and
// EDX in the store.
#if SHC_VC5
#define ACCEPT_FIELD() return 0
#define ACCEPT_AT_OK() goto ok
#define STORE_FIELD(size)                                                      \
    {                                                                          \
        status = store_substring(g_field_text, size);                          \
        goto result;                                                           \
    }
#define READ_PREFIX(a, b)                                                      \
    {                                                                          \
        resize_table(LNK_STRING_TABLE, -STRING_BLOCK);                         \
        if (DELIMITER() || FOLDED != (a)) {                                    \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        ++g_command_pos;                                                       \
        if (FOLDED != (b)) {                                                   \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        ++g_command_pos;                                                       \
        SKIP_SPACE();                                                          \
        if (FOLDED == '=') {                                                   \
            ++g_command_pos;                                                   \
            return 0;                                                          \
        }                                                                      \
        return LNK_SYNTAX_ERROR;                                               \
    }

// R26 reads ED= and ER= with their own macro, so VC5.0 shares their '='
// test. UN= keeps the one in READ_PREFIX.
#define READ_EDIT_PREFIX(letter)                                               \
    {                                                                          \
        resize_table(LNK_STRING_TABLE, -STRING_BLOCK);                         \
        if (DELIMITER()) {                                                     \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        if (FOLDED != 'E') {                                                   \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        if (g_command_text[++g_command_pos] != (letter)) {                     \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        ++g_command_pos;                                                       \
        SKIP_SPACE();                                                          \
        if (FOLDED == '=') {                                                   \
            ++g_command_pos;                                                   \
            return 0;                                                          \
        }                                                                      \
        return LNK_SYNTAX_ERROR;                                               \
    }
#else
#define ACCEPT_FIELD() break
#define ACCEPT_AT_OK() break
#define STORE_FIELD(size)                                                      \
    {                                                                          \
        status = store_substring(g_field_text, size);                          \
        ARG.value = status;                                                    \
        break;                                                                 \
    }

// Match the letters a and b, then blanks and an '='. Nothing is stored.
#define READ_PREFIX(a, b)                                                      \
    {                                                                          \
        resize_table(LNK_STRING_TABLE, -STRING_BLOCK);                         \
        if (DELIMITER()) {                                                     \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        if (FOLDED == (a)) {                                                   \
            ++g_command_pos;                                                   \
            if (FOLDED == (b)) {                                               \
                ++g_command_pos;                                               \
                SKIP_SPACE();                                                  \
                if (FOLDED == '=') {                                           \
                    ++g_command_pos;                                           \
                    break;                                                     \
                }                                                              \
            }                                                                  \
        }                                                                      \
        return LNK_SYNTAX_ERROR;                                               \
    }
#define READ_EDIT_PREFIX(letter) READ_PREFIX('E', letter)
#endif

// Store g_field_text's module name, with its length in the first byte. A name
// over NAME_LIMIT characters reports LNK_IDENTIFIER_TOO_LONG and is cut. One
// that invalid_basename refuses returns LNK_SYNTAX_ERROR.
#define STORE_MODULE()                                                         \
    {                                                                          \
        if (length > NAME_LIMIT) {                                             \
            g_field_text[NAME_END] = 0;                                        \
            report_error(LNK_IDENTIFIER_TOO_LONG, g_field_text + 1, 0, 0);     \
            length = NAME_LIMIT;                                               \
        }                                                                      \
        if (invalid_basename(g_field_text + 1) == 1) {                         \
            return LNK_SYNTAX_ERROR;                                           \
        }                                                                      \
        g_field_text[0] = (char)length;                                        \
        ++length;                                                              \
        STORE_FIELD(length);                                                   \
    }
#if defined(_MSC_VER)
#define release_command_arguments() stock_free(g_argument_table)
#else
void SHC_CDECL release_command_arguments(void)
{
    stock_free(g_argument_table);
    g_arguments = g_argument_table = g_old_arguments = 0;
    g_argument_capacity = 0;
}

// Undo a growth whose allocation failed. The old table is current again, at
// its own capacity. A failed growth in parse_command_arguments abandons the
// link, and the abort frees this table. When match_command_field's growth for
// a banked address fails, the link can go on with it.
static void restore_argument_table(void)
{
    g_argument_table = g_old_arguments;
    g_old_arguments = 0;
    g_argument_capacity -= ARGUMENT_BLOCK;
}
#endif

// Store the first input's name as a new string, and set id to its offset.
// The string ends before the first '.' of the name's last component. When
// both uses run, the second starts with finish_command's found and dot as
// the first left them. Both scan one name, so the second leaves dot where it
// was.
#define STORE_INPUT_STEM(id)                                                   \
    do {                                                                       \
        next = resize_table(LNK_STRING_TABLE, STRING_BLOCK);                   \
        g_names = g_string_table;                                              \
        (id) = next;                                                           \
        first = i = g_inputs[0].name;                                          \
        while (g_string_table[i]) {                                            \
            if (!found) {                                                      \
                if (g_string_table[i] == '.') {                                \
                    found = 1;                                                 \
                    dot = i;                                                   \
                }                                                              \
            } else if (g_string_table[i] == '\\' ||                            \
                       g_string_table[i] == ':') {                             \
                found = 0;                                                     \
            }                                                                  \
            ++i;                                                               \
        }                                                                      \
        size = 1;                                                              \
        while (first < dot) {                                                  \
            g_names[next] = g_names[first];                                    \
            ++first;                                                           \
            ++next;                                                            \
            ++size;                                                            \
        }                                                                      \
        g_names[next] = 0;                                                     \
        resize_table(LNK_STRING_TABLE, size - STRING_BLOCK);                   \
    } while (0)

int SHC_CDECL finish_command(void)
{
    int first, i, dot, found = 0;
    int next, size, error;

#if !defined(_MSC_VER)
    // INPUT and EXCHANGE give every input name an extension. The scan
    // therefore sets dot before any read of it. The native build zeroes it
    // as well.
    dot = 0;
#endif

    if (g_output_mode != LNK_OPTION_OFF) {
        if (g_output_id == -1) {
            STORE_INPUT_STEM(g_output_id);
        }
        if (g_form == LNK_FORM_RELOCATABLE) {
            set_extension(&g_output_id, EXTENSION_REL);
        } else {
            set_extension(&g_output_id, EXTENSION_ABS);
        }
    }
    if (g_fsymbol == 1) {
        if (g_saved_output_id == -1) {
            STORE_INPUT_STEM(g_saved_output_id);
        }
        set_extension(&g_saved_output_id, EXTENSION_FSY);
    }
    if (g_cpu_seen) {
        if (g_form != LNK_FORM_RELOCATABLE) {
            g_cpu_file = stock_fopen(g_names + g_cpu_id, g_elf_read_mode);
            if (!g_cpu_file) {
                report_error(LNK_CANNOT_OPEN, g_names + g_cpu_id, 0, 0);
                return -1;
            }
            error = read_cpu_header();
            if (!error) {
                error = read_cpu_records();
            }
            if (!error) {
                if (stock_fclose(g_cpu_file) == 0) {
                    release_command_arguments();
                    return 0;
                }
                g_names = g_string_table;
                report_error(LNK_CANNOT_CLOSE, g_names + g_cpu_id, 0, 0);
                g_cpu_seen = 0;
                return -1;
            } else if (error == LNK_CANNOT_READ) {
                g_names = g_string_table;
                report_error(LNK_CANNOT_READ, g_names + g_cpu_id, 0, 0);
                if (stock_fclose(g_cpu_file) == 0) {
                    return -1;
                }
                g_names = g_string_table;
                report_error(LNK_CANNOT_CLOSE, g_names + g_cpu_id, 0, 0);
                g_cpu_seen = 0;
                return -1;
            } else {
                report_error(error, 0, 0, 0);
                if (stock_fclose(g_cpu_file) == 0) {
                    g_cpu_seen = 0;
                } else {
                    g_names = g_string_table;
                    report_error(LNK_CANNOT_CLOSE, g_names + g_cpu_id, 0, 0);
                    g_cpu_seen = 0;
                    return -1;
                }
            }
        } else {
            g_cpu_seen = 0;
            report_error(LNK_INVALID_CPU_OPTION, 0, 0, 0);
        }
    }
    if (g_form != LNK_FORM_RELOCATABLE && g_udf == LNK_OPTION_OFF) {
        report_error(LNK_INVALID_UDF_OPTION, 0, 0, 0);
    }
    release_command_arguments();
    return 0;
}

#undef STORE_INPUT_STEM

int SHC_CDECL parse_command_arguments(int command, const lnk_syntax *syntax)
{
    int state, status;
    const lnk_syntax *row;

    // An option's value follows an '=', though INPUT's may come without
    // one. A subcommand's name must end at a blank or the line's end.
    if (command == LNK_LAST_OPTION) {
        SKIP_SPACE();
        if (g_command_buffer[g_command_pos] == '=') {
            ++g_command_pos;
            SKIP_SPACE();
            if (g_command_buffer[g_command_pos] == '/' ||
                g_command_buffer[g_command_pos] == '-' ||
                !g_command_buffer[g_command_pos]) {
                report_error(LNK_SYNTAX_ERROR, 0, 0, 0);
                return LNK_REJECTED;
            }
        } else if (g_current_command != LNK_COMMAND_INPUT &&
                   g_command_buffer[g_command_pos] != '/' &&
                   g_command_buffer[g_command_pos] != '-' &&
                   g_command_buffer[g_command_pos]) {
            report_error(LNK_SYNTAX_ERROR, 0, 0, 0);
            return LNK_REJECTED;
        }
    } else if (command == LNK_LAST_SUBCOMMAND &&
               g_command_text[g_command_pos] != ' ' &&
               g_command_text[g_command_pos] != '\t' &&
               g_command_text[g_command_pos]) {
        report_error(LNK_SYNTAX_ERROR, 0, 0, 0);
        return LNK_REJECTED;
    }

    state = 0;
    g_argument_count = 0;
    for (;;) {
        g_continue_pos = g_command_pos;
        if (g_argument_count >= g_argument_capacity) {
            g_argument_capacity += ARGUMENT_BLOCK;
            g_old_arguments = g_argument_table;
            g_argument_table = (lnk_argument *)stock_malloc(
                g_argument_capacity * sizeof(lnk_argument));
            if (!g_argument_table) {
#if !defined(_MSC_VER)
                restore_argument_table();
#endif
                report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                return -1;
            }
            copy_block(g_arguments, g_argument_table,
                       g_argument_count * sizeof(lnk_argument));
            g_arguments = g_argument_table;
            // A link's first growth, to ARGUMENT_BLOCK entries, has no old
            // table to free.
            if (g_argument_capacity != ARGUMENT_BLOCK) {
                stock_free(g_old_arguments);
            }
        }
        row = &syntax[state];
        // A quoted path, unit name, module name or DIRECTORY path keeps its
        // leading blanks, as does the rest of a -WS= command. A quoted C++
        // name loses the blanks after its opening quote.
        if (row->tag != LNK_TAG_QUOTED_PATH &&
            row->tag != LNK_TAG_QUOTED_UNIT &&
            row->tag != LNK_TAG_QUOTED_MODULE &&
            row->tag != LNK_TAG_QUOTED_DIRECTORY &&
            row->tag != LNK_TAG_WS_LINE) {
            SKIP_SPACE();
        }
        // LNK_TAG_END ends the arguments, until a field takes its entry.
        g_arguments[g_argument_count].tag = LNK_TAG_END;
        if (command == LNK_LAST_SUBCOMMAND) {
            status = continue_command();
            if (status) {
                g_current_command = g_previous_command;
                return status;
            }
        }
        // match_command_field returns -1 when the native build's growth for
        // a bank's offset fails. The field then counts as a miss.
        status = match_command_field(row->tag, command);
        if (!status) {
            if (!row->ignore) {
                g_arguments[g_argument_count].tag = row->tag;
                ++g_argument_count;
            }
            state = row->match;
        } else {
            state = row->miss;
        }
        // LNK_COMPLETE and LNK_ENDED end the command. A subcommand's line
        // must end there, or go on with a comment. After an option, the
        // command line must end there or go on to the next option.
        // LNK_REJECTED ends the command in error, and reports the code the
        // field returned.
        switch (state) {
        case LNK_COMPLETE:
        case LNK_ENDED:
            if (command == LNK_LAST_SUBCOMMAND) {
                if (end_of_command() && g_command_buffer[g_command_pos]) {
                    g_current_command = g_previous_command;
                    report_error(LNK_SYNTAX_ERROR, 0, 0, 0);
                    return LNK_REJECTED;
                }
            } else {
                SKIP_SPACE();
                if (g_command_buffer[g_command_pos] &&
                    g_command_buffer[g_command_pos] != '/' &&
                    g_command_buffer[g_command_pos] != '-') {
                    g_current_command = g_previous_command;
                    report_error(LNK_SYNTAX_ERROR, 0, 0, 0);
                    return LNK_REJECTED;
                }
            }
            return 0;
        case LNK_REJECTED:
            if (status == LNK_ILLEGAL_SECTION_NAME ||
                status == LNK_ILLEGAL_SYMBOL_NAME) {
                g_names = g_string_table;
                report_error(status,
                             g_names + g_arguments[g_argument_count].value + 1,
                             0, 0);
            } else if (status == LNK_INVALID_ADDRESS) {
                g_names = g_string_table;
                report_error(status,
                             g_names + g_arguments[g_argument_count].value, 0,
                             0);
            } else {
                report_error(status, 0, 0, 0);
            }
            g_current_command = g_previous_command;
            return LNK_REJECTED;
        }
        // A miss scans again from where its field began. LNK_PAGE_EXCEEDED or
        // LNK_INVALID_ADDRESS fails the command, even where the miss state is
        // another row.
        if (status) {
            if (status == LNK_INVALID_ADDRESS) {
                g_current_command = g_previous_command;
                g_names = g_string_table;
                report_error(LNK_INVALID_ADDRESS,
                             g_names + g_arguments[g_argument_count].value, 0,
                             0);
                return LNK_REJECTED;
            }
            if (status == LNK_PAGE_EXCEEDED) {
                g_current_command = g_previous_command;
                report_error(LNK_PAGE_EXCEEDED, 0, 0, 0);
                return LNK_REJECTED;
            }
            g_command_pos = g_continue_pos;
        }
    }
}

int SHC_CDECL match_command_field(int tag, int command)
{
    int first, next, used, length, count, saved, status;
    short closed;
#if SHC_VC5
    unsigned long delta, base, index;
#else
    int index;
#endif

    memset(g_field_text, 0, COMMAND_BUFFER_SIZE);
    // LNK_TAG_NOTHING is an empty field, which always matches.
    if (tag == LNK_TAG_NOTHING) {
        return 0;
    }
    used = 0;
    // Fields copied to g_field_text reserve nothing here. Every other tag
    // reserves a block, and a field that stores nothing gives it back.
    // LNK_TAG_ADDRESS keeps it when its growth for a bank's offset fails. Only
    // the native build grows the argument table there.
    if (tag != LNK_TAG_PATH && tag != LNK_TAG_UNIT && tag != LNK_TAG_MODULE &&
        tag != LNK_TAG_QUOTED_PATH && tag != LNK_TAG_QUOTED_UNIT &&
        tag != LNK_TAG_QUOTED_MODULE && tag != LNK_TAG_QUOTED_DIRECTORY &&
        tag != LNK_TAG_DIRECTORY && tag != LNK_TAG_WS_LINE) {
        first = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
    } else {
        first = 0;
    }
    next = first;
    g_names = g_string_table;
    switch (tag) {
    case LNK_TAG_KEYWORD: // A keyword, stored in capitals.
        REQUIRE_TEXT();
        while (!DELIMITER()) {
            SAVE_CHAR(FOLDED);
            ++g_command_pos;
        }
        CLOSE_FIELD();
        ARG.value = first;
        ACCEPT_FIELD();
    case LNK_TAG_PATH: // A path, whose last component invalid_basename must
                       //                           accept.
        if (DELIMITER()) {
            return LNK_SYNTAX_ERROR;
        }
        saved = g_command_pos;
        count = 0;
        while (!DELIMITER()) {
            g_field_text[count] = RAW;
            ++g_command_pos;
            ++count;
        }
        g_field_text[count] = 0;
        if (invalid_basename(g_field_text) == 1) {
            g_command_pos = saved;
            return LNK_SYNTAX_ERROR;
        }
        ARG.value = store_substring(g_field_text, count);
        ACCEPT_FIELD();
    // A quoted path, whose last component invalid_basename must accept.
    case LNK_TAG_QUOTED_PATH:
        READ_QUOTED(0, count);
        if (invalid_basename(g_field_text) == 1) {
            return LNK_SYNTAX_ERROR;
        }
        ARG.value = store_substring(g_field_text, count);
        ACCEPT_AT_OK();
    case LNK_TAG_UNIT: // A module name, which a '.' ends.
        if (DELIMITER()) {
            return LNK_SYNTAX_ERROR;
        }
        length = 0;
        while (!DELIMITER()) {
            if (RAW == '.') {
                break;
            }
            g_field_text[1 + length] = RAW;
            ++g_command_pos;
            ++length;
        }
        g_field_text[1 + length] = 0;
        STORE_MODULE();
    // A section name or a symbol name. The name is stored after a length byte.
    // A ':' may end it. A lone '$' is a bad name.
    case LNK_TAG_SYMBOL:
    case LNK_TAG_SECTION:
    case LNK_TAG_DEFINE_SYMBOL:
        saved = g_command_pos;
        // saved equals g_command_pos here. VC5.0 builds R26's
        // match_command_field only with saved in this test. With DELIMITER(),
        // VC5.0 lays the function out in another order, and 2,999 of its
        // 4,128 bytes differ.
        if (is_delimiter(g_command_text + saved)) {
            resize_table(LNK_STRING_TABLE, -STRING_BLOCK);
            return LNK_SYNTAX_ERROR;
        }
        SAVE_CHAR(0);
        if (is_symbol_start(g_command_text + g_command_pos)) {
            length = 0;
            while (!DELIMITER() &&
                   is_symbol_char(g_command_text + g_command_pos)) {
                SAVE_CHAR(RAW);
                ++g_command_pos;
                ++length;
            }
            ARG.value = first;
            if (!DELIMITER() && FOLDED != ':') {
                SAVE_REST();
                if (tag != LNK_TAG_SYMBOL && tag != LNK_TAG_DEFINE_SYMBOL) {
                    return LNK_ILLEGAL_SECTION_NAME;
                }
                return LNK_ILLEGAL_SYMBOL_NAME;
            }
            CLOSE_FIELD();
            if (length > NAME_LIMIT) {
                g_names = g_string_table;
                g_names[first + NAME_END] = 0;
                report_error(LNK_IDENTIFIER_TOO_LONG, g_names + first + 1, 0,
                             0);
                length = NAME_LIMIT;
            } else if (length == 1 &&
                       g_command_text[g_command_pos - 1] == '$') {
                if (tag == LNK_TAG_SYMBOL || tag == LNK_TAG_DEFINE_SYMBOL) {
                    return LNK_ILLEGAL_SYMBOL_NAME;
                }
                return LNK_ILLEGAL_SECTION_NAME;
            }
            g_names = g_string_table;
            g_names[first] = (char)length;
            ACCEPT_FIELD();
        }
        ARG.value = first;
        SAVE_REST();
        if (tag == LNK_TAG_SYMBOL) {
            return LNK_ILLEGAL_SYMBOL_NAME;
        }
        if (tag == LNK_TAG_SECTION) {
            return LNK_ILLEGAL_SECTION_NAME;
        }
        return LNK_SYNTAX_ERROR;
    case LNK_TAG_CPP_NAME: // A quoted C++ name, stored mangled after a length
                           //                               byte.
        SAVE_CHAR(0);
        closed = 0;
        length = 0;
        while (FOLDED) {
            if (FOLDED == '"') {
                closed = 1;
                break;
            }
            SAVE_CHAR(RAW);
            ++g_command_pos;
            ++length;
        }
        CLOSE_FIELD();
        g_names = g_string_table;
        g_names[first] = (char)length;
        if (!closed) {
            return LNK_SYNTAX_ERROR;
        }
        if (length > CPP_NAME_LIMIT) {
            ARG.value = first;
            return LNK_ILLEGAL_SYMBOL_NAME;
        }
        // mangle_name returns an int in R26, but R26's original tests only AX
        // here. VC5.0 tests AX only with the cast, and EAX without it.
        if ((short)mangle_name(g_names + first + 1, g_field_mangled + 1) == 0) {
            length = (int)strlen(g_field_mangled + 1);
            if (length > NAME_LIMIT) {
                g_field_mangled[NAME_END] = 0;
                g_field_mangled[0] = (char)NAME_LIMIT;
                report_error(LNK_IDENTIFIER_TOO_LONG, g_names + first + 1, 0,
                             0);
            } else {
                g_field_mangled[0] = (char)length;
            }
            ARG.value = store_string(g_field_mangled);
            ACCEPT_FIELD();
        }
        ARG.value = first;
        return LNK_ILLEGAL_SYMBOL_NAME;
    case LNK_TAG_ADDRESS: // An address, or a bank, a ':' and an offset.
        saved = g_command_pos;
        REQUIRE_TEXT();
        status = read_command_address(&ARG.value, LNK_ADDRESS_OR_BANK);
        if (status == LNK_TAG_BANK) {
            ARG.tag = LNK_TAG_BANK;
#if !defined(_MSC_VER)
            // The originals test the bank's own entry, which always has room,
            // so they never grow the table here. With the bank in the table's
            // last entry, they write the offset one entry past the table. The
            // native build tests the offset's entry instead.
            if (g_argument_count + 1 >= g_argument_capacity) {
#else
            if (g_argument_count >= g_argument_capacity) {
#endif
                g_argument_capacity += ARGUMENT_BLOCK;
                g_old_arguments = g_argument_table;
                g_argument_table = (lnk_argument *)stock_malloc(
                    g_argument_capacity * sizeof(lnk_argument));
                if (!g_argument_table) {
#if !defined(_MSC_VER)
                    restore_argument_table();
#endif
                    report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
                    return -1;
                }
#if !defined(_MSC_VER)
                copy_block(g_arguments, g_argument_table,
                           (g_argument_count + 1) * sizeof(lnk_argument));
#else
                copy_block(g_arguments, g_argument_table,
                           g_argument_count * sizeof(lnk_argument));
#endif
                g_arguments = g_argument_table;
                if (g_argument_capacity != ARGUMENT_BLOCK) {
                    stock_free(g_old_arguments);
                }
            }
            ++g_argument_count;
            status = read_command_address(&ARG.value, LNK_BANK_OFFSET);
            if (status) {
                --g_argument_count;
                ARG.tag = LNK_TAG_END;
            }
        }
        if (status) {
            ARG.value = first;
            g_command_pos = saved;
            SAVE_REST();
        } else {
            resize_table(LNK_STRING_TABLE, -STRING_BLOCK);
        }
        return status;
    case LNK_TAG_MODULE: // A module name, dots and all.
        if (DELIMITER()) {
            return LNK_SYNTAX_ERROR;
        }
        length = 0;
        while (!DELIMITER()) {
            g_field_text[1 + length] = RAW;
            ++g_command_pos;
            ++length;
        }
        g_field_text[1 + length] = 0;
#if SHC_VC5
        goto module_name;
#else
        STORE_MODULE();
#endif
    // UN=, ED= and ER=, which store nothing.
    case LNK_TAG_UN_PREFIX:
        READ_PREFIX('U', 'N');
    case LNK_TAG_ED_PREFIX:
        READ_EDIT_PREFIX('D');
    case LNK_TAG_ER_PREFIX:
        READ_EDIT_PREFIX('R');
    // A '#' alone. In a subcommand the line must end after it. After an option,
    // the next option may follow. Any other field returns LNK_REJECTED. An
    // empty one returns LNK_SYNTAX_ERROR.
    case LNK_TAG_HASH:
        resize_table(LNK_STRING_TABLE, -STRING_BLOCK);
        if (DELIMITER()) {
            return LNK_SYNTAX_ERROR;
        }
        if (FOLDED == '#') {
            ++g_command_pos;
            SKIP_SPACE();
            if (command == LNK_LAST_SUBCOMMAND) {
                if (!FOLDED) {
                    ACCEPT_AT_OK();
                }
#if SHC_VC5
                return LNK_REJECTED;
#endif
            } else if (!FOLDED || FOLDED == '-' || FOLDED == '/') {
                ACCEPT_AT_OK();
            }
        }
        return LNK_REJECTED;
    // A quoted module name.
    case LNK_TAG_QUOTED_MODULE:
    case LNK_TAG_QUOTED_UNIT:
        READ_QUOTED(1, length);
#if SHC_VC5
    module_name:
#endif
        STORE_MODULE();
    case LNK_TAG_WS_LINE: // The rest of the line after -WS=, as typed.
        count = 0;
#if SHC_VC5
        if (FOLDED) {
            delta = RAW_DELTA();
            do {
                index = g_command_pos;
                g_field_text[count] = RAW_BYTE(index);
                g_command_pos = (int)index + 1;
                ++count;
            } while (FOLDED);
        }
#else
        while (FOLDED) {
            g_field_text[count] = RAW;
            ++g_command_pos;
            ++count;
        }
#endif
        g_field_text[count] = 0;
        if (!count) {
            return LNK_SYNTAX_ERROR;
        }
        STORE_FIELD(count);
    case LNK_TAG_QUOTED_DIRECTORY: // A quoted DIRECTORY path, with no
                                   //                                       invalid_basename test.
        READ_QUOTED(0, count);
#if SHC_VC5
        ARG.value = store_substring(g_field_text, count);
        goto ok;
#else
        STORE_FIELD(count);
#endif
    // A DIRECTORY path, with no invalid_basename test.
    case LNK_TAG_DIRECTORY:
        if (DELIMITER()) {
            return LNK_SYNTAX_ERROR;
        }
        count = 0;
        while (!DELIMITER()) {
            g_field_text[count] = RAW;
            ++g_command_pos;
            ++count;
        }
        g_field_text[count] = 0;
        STORE_FIELD(count);
    case LNK_TAG_GROUP_COLON: // The ':' between START's groups.
        resize_table(LNK_STRING_TABLE, -STRING_BLOCK);
#if SHC_VC5
        if (FOLDED != ':') {
            return LNK_SYNTAX_ERROR;
        }
        goto consumed;
#else
        if (FOLDED == ':') {
            ++g_command_pos;
            return 0;
        }
        return LNK_SYNTAX_ERROR;
#endif
    default: // A single character, the tag itself, matched in capitals.
        resize_table(LNK_STRING_TABLE, -STRING_BLOCK);
        if (FOLDED == (char)tag) {
#if SHC_VC5
        consumed:
#endif
            ++g_command_pos;
#if SHC_VC5
        ok:
#endif
            return 0;
        }
#if !SHC_VC5
        return LNK_SYNTAX_ERROR;
#endif
    }
#if SHC_VC5
    return LNK_SYNTAX_ERROR;

result:
    ARG.value = status;
#endif
    return 0;
}

int SHC_CDECL read_command_address(int *value, int part)
{
    int digits, number;

    if (part == LNK_ADDRESS_OR_BANK) {
        if (!is_decimal_digit(g_command_text + g_command_pos)) {
            return LNK_SYNTAX_ERROR;
        }
#if SHC_VC5
        // R26's original keeps the return of LNK_INVALID_ADDRESS at the
        // function's end. VC5.0 puts it there only with the jump to
        // read_digits. From R10's shape it returns right after the test.
    } else if (is_decimal_digit(g_command_text + g_command_pos)) {
        goto read_digits;
    } else {
        return LNK_INVALID_ADDRESS;
    }

read_digits:
#else
    } else if (!is_decimal_digit(g_command_text + g_command_pos)) {
        return LNK_INVALID_ADDRESS;
    }
#endif
    digits = 0;
    number = 0;
    while (!is_delimiter(g_command_text + g_command_pos)) {
        if (part == LNK_ADDRESS_OR_BANK) {
            if (g_command_text[g_command_pos] == ':') {
                if (number <= LNK_LAST_BANK && number >= 0) {
                    ++g_command_pos;
                    *value = number;
                    return LNK_TAG_BANK;
                } else {
                    return LNK_PAGE_EXCEEDED;
                }
            }
            // One more digit would take an address past 32 bits, or an
            // offset past 16.
            if (number > 0xfffffff || number < 0) {
                return LNK_INVALID_ADDRESS;
            }
        } else if (number > 0xfff) {
            return LNK_INVALID_ADDRESS;
        }
        number = (int)((unsigned int)number << 4);
        if (is_decimal_digit(g_command_text + g_command_pos)) {
            number += g_command_text[g_command_pos] - '0';
        } else if (is_hex_letter(g_command_text + g_command_pos)) {
            number += g_command_text[g_command_pos] - 'A' + 10;
        } else {
            return LNK_INVALID_ADDRESS;
        }
        ++g_command_pos;
        ++digits;
    }
    if (!digits) {
        return LNK_SYNTAX_ERROR;
    }
    *value = number;
    return 0;
}

int SHC_CDECL is_delimiter(const char *p)
{
    if (*p == '\0' || *p == '\t' || *p == ' ' || *p == '(' || *p == ')' ||
        *p == ',' || *p == '-' || *p == '/' || *p == '@') {
        return 1;
    }
    return 0;
}

// This file's range tests spell their ends as the characters just outside
// them, with < and >. R26's code compares the signed byte with those
// characters, such as '9' + 1 and '0' - 1.
int SHC_CDECL is_decimal_digit(const char *p)
{
    if (*p < '9' + 1 && *p > '0' - 1) {
        return 1;
    }
    return 0;
}

int SHC_CDECL is_word_start(const char *p)
{
    if ((*p < 'Z' + 1 && *p > 'A' - 1) || (*p < 'z' + 1 && *p > 'a' - 1) ||
        *p == '_') {
        return 1;
    }
    return 0;
}

int SHC_CDECL is_symbol_start(const char *p)
{
    if ((*p < 'Z' + 1 && *p > 'A' - 1) || (*p < 'z' + 1 && *p > 'a' - 1) ||
        *p == '_' || *p == '$') {
        return 1;
    }
    return 0;
}

int SHC_CDECL is_symbol_char(const char *p)
{
    if ((*p < '9' + 1 && *p > '0' - 1) || (*p < 'Z' + 1 && *p > 'A' - 1) ||
        (*p < 'z' + 1 && *p > 'a' - 1) || *p == '_' || *p == '$') {
        return 1;
    }
    return 0;
}

int SHC_CDECL is_hex_letter(const char *p)
{
    if ((*p < 'F' + 1 && *p > 'A' - 1) || (*p < 'f' + 1 && *p > 'a' - 1)) {
        return 1;
    }
    return 0;
}
