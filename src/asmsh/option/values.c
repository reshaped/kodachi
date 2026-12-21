// The options that take a value: the include paths, the input's code, the
// -EXPAND file, the words of the choices, and the places a literal pool
// may go.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

int SHC_CDECL parse_include_option(void)
{
    char path[260];
    short length;
    asmsh_include_path *dir;
    short position;
    int status = 0;

    if (*g_option_cursor == '=') {
        g_option_cursor++;
        for (;;) {
            length = (short)scan_option_arg(SCAN_ITEM, g_option_cursor, 257,
                                            path, 0);
            g_option_cursor += length;
#if !defined(_MSC_VER)
            // The originals pass an empty name on, and strip_outer_quotes
            // reads the byte before it. The name is refused either way.
            if (!length) {
                status = MALFORMED_OPTION;
                break;
            }
#endif
            length = (short)strip_outer_quotes(length, path);
            if (length > 0 && length < 256) {
                if (path[length - 1] != '\\' && path[length - 1] != ':') {
                    if (length == 255) {
                        status = INCLUDE_PATH_TOO_LONG;
                        break;
                    } else {
                        path[length] = '\\';
                        path[length + 1] = 0;
                    }
                }
                dir = (asmsh_include_path *)pool_alloc(
                    sizeof(asmsh_include_path));
                if (dir) {
                    for (position = 0; path[position]; position++) {
                        dir->path[position] = path[position];
                    }
                    dir->path[position] = 0;
                    dir->next = 0;
                    if (!g_include_count) {
                        g_include_head = dir;
                    } else {
                        g_include_tail->next = dir;
                    }
                    g_include_tail = dir;
                    g_include_count++;
                } else {
                    return OPTION_INCLUDE;
                }
                if (*g_option_cursor != ',') {
                    break;
                } else {
                    g_option_cursor++;
                }
            } else {
                status = MALFORMED_OPTION;
                break;
            }
        }
    } else {
        status = MALFORMED_OPTION;
    }
    return status;
}

int SHC_CDECL select_input_code(int option)
{
    if (option == OPTION_EUC) {
        if (g_input_code == INPUT_SJIS) {
            return OPTION_EUC;
        }
        g_input_code = INPUT_EUC;
    } else {
        if (g_input_code == INPUT_EUC) {
            return OPTION_SJIS;
        }
        g_input_code = INPUT_SJIS;
    }
    return 0;
}

#if SHC_RELEASE != 5010
// R26 holds one ".EXP" and one "w" for all their uses, under the names of
// EXPAND='s suffix and the packets' queue's mode.
#define g_default_expand_suffix g_expand_suffix
#define g_expand_write_mode g_packet_write_mode
#endif

#if defined(_MSC_VER)
// parse_expand_option reaches g_expand_name through its block.
#define g_expand_name g_dwi_state.expand_name
#endif

int SHC_CDECL parse_expand_option(void)
{
    char upper_input[132], file_path[392], input_path[392];
    int any_result, parts, unquoted, length, buffer_length;
    unsigned char *out_pos;
    short err;
    char *input_entry, *read_cursor, *tail;
    FILE *fp;
#if defined(_MSC_VER)
    unsigned int encoded_next;
#endif

    // R10's original stores buffer_length and err, which nothing reads.
    // any_result holds the name's length, then expand_path's and fclose's
    // results.
    if (*g_option_cursor == '=') {
        g_option_cursor++;
        if (check_option_path(g_option_cursor) == 1) {
            return OPTION_EXPAND;
        }
        any_result = scan_option_arg(SCAN_FILE, g_option_cursor,
                                     PATH_NAME_BYTES, g_expand_name, 0);
        if (!any_result) {
            return OPTION_EXPAND;
        } else {
            buffer_length = any_result;
        }
        g_option_cursor += any_result;
        unquoted = strip_outer_quotes(any_result, g_expand_name);
        if (unquoted < 1 || unquoted > PATH_NAME_LIMIT) {
            return OPTION_EXPAND;
        }
        any_result = unquoted;
        buffer_length = any_result;
        if (g_expand_name[any_result - 1] == ':' ||
            g_expand_name[any_result - 1] == '\\') {
            return OPTION_EXPAND;
        }
        g_expand_name[any_result] = 0;
        parts = split_source_path(g_expand_name, any_result);
        if (parts == PATH_TWO_DOTS) {
            return OPTION_EXPAND;
        }
        if (!(parts & 0xff)) {
            if (any_result > PATH_STEM_LIMIT) {
                return OPTION_EXPAND;
            }
            copy_bytes(g_expand_suffix,
                       (unsigned char *)&g_expand_name[any_result],
                       SUFFIX_BYTES);
            buffer_length += SUFFIX_BYTES - 1;
        } else if ((parts & 0xff) == 1) {
            if (any_result > PATH_STEM_LIMIT + 1) {
                return OPTION_EXPAND;
            }
            copy_bytes(g_expand_extension,
                       (unsigned char *)&g_expand_name[any_result],
                       SUFFIX_BYTES - 1);
            buffer_length += SUFFIX_BYTES - 2;
        }
    } else {
        copy_bytes((const unsigned char *)g_input_files,
                   (unsigned char *)g_expand_name, g_input_prefix_length);
        out_pos = (unsigned char *)&g_expand_name[g_input_prefix_length];
        copy_bytes(g_default_expand_suffix, out_pos, SUFFIX_BYTES);
        buffer_length = g_input_prefix_length + (SUFFIX_BYTES - 1);
    }
    (void)buffer_length;
    input_entry = g_input_files;
    any_result = expand_path(g_expand_name, file_path);
    if (any_result) {
        report_error(ASMSH_EXPAND_FILE_IO_ERROR, NULL);
    }
    for (length = 0; file_path[length]; length++) {
    }
    // The file's path and each input's name are put in upper case, but not
    // the directory that expand_path joins the name to.
    while (input_entry) {
        read_cursor = input_entry;
        tail = upper_input;
        for (;;) {
            if (!*read_cursor) {
                *tail = 0;
                break;
            } else if (*read_cursor >= 'a' && *read_cursor <= 'z') {
                *tail = *read_cursor - ('a' - 'A');
            } else {
                *tail = *read_cursor;
            }
            read_cursor++;
            tail++;
        }
        read_cursor = upper_input;
        any_result = expand_path(read_cursor, input_path);
        if (any_result) {
            report_error(ASMSH_EXPAND_FILE_IO_ERROR, NULL);
        }
        if (!compare_name(input_path, file_path, length, 1)) {
            return OPTION_EXPAND;
        }
        while (*input_entry) {
            input_entry++;
        }
        input_entry++;
#if defined(_MSC_VER)
        encoded_next = ((unsigned int)*input_entry++ << 24) & 0xff000000U;
        encoded_next |= ((unsigned int)*input_entry++ << 16) & 0xff0000U;
        encoded_next |= ((unsigned int)*input_entry++ << 8) & 0xff00U;
        encoded_next |= *input_entry & 0xff;
        input_entry = (char *)encoded_next;
#else
        memcpy(&input_entry, input_entry, sizeof(char *));
#endif
    }
    fp = fopen(g_expand_name, g_expand_write_mode);
    if (!fp) {
        return OPTION_EXPAND;
    } else {
        any_result = fclose(fp);
        if (any_result) {
            report_error(ASMSH_EXPAND_FILE_IO_ERROR, NULL);
        }
        err = remove_output_file(g_expand_name);
        (void)err;
    }
    g_expand_path = g_expand_name;
    g_expand_enabled = 1;
    g_object_path = NULL;
    g_object_mode = SWITCH_OFF;
    return 0;
}

int SHC_CDECL parse_secret_option(void)
{
    char argument[OPTION_ROOM(256)];
    int scanned, code;

    if (*g_option_cursor != '=') {
        return OPTION_SECRET;
    }
    g_option_cursor++;
    scanned = scan_option_arg(SCAN_WORD, g_option_cursor, 256, argument, 1);
    if (!scanned) {
        return OPTION_SECRET;
    }
    g_option_cursor += scanned;
    code = OPTION_SECRET;
    switch (scanned) {
    case 6:
        scanned = compare_name(g_object_keyword, argument, 6, 1);
        if (!scanned) {
            g_keep_object = 1;
            code = 0;
            // R10's original leaves the switch from here, and again
            // below. Without this break, its code is 5 bytes shorter.
            break;
        }
        break;
    }
    return code;
}

// Read the word after the '=' at g_option_cursor into token, with limit as
// scan_option_arg's, and set dest to the code of the first row of table that
// the word abbreviates. Return 0 from the caller, or error for an empty word
// or one that abbreviates none. The caller declares token, scanned, slot and
// word_length.
#define PARSE_CHOICE(table, limit, error, dest)                                \
    g_option_cursor++;                                                         \
    scanned = scan_option_arg(SCAN_WORD, g_option_cursor, limit, token, 1);    \
    if (!scanned) {                                                            \
        return error;                                                          \
    }                                                                          \
    g_option_cursor += scanned;                                                \
    word_length = scanned;                                                     \
    for (slot = 0;; slot++) {                                                  \
        if (table[slot].minimum) {                                             \
            if (table[slot].minimum <= word_length &&                          \
                table[slot].maximum >= word_length &&                          \
                !compare_name(token, table[slot].name, word_length, 1)) {      \
                dest = table[slot].code;                                       \
                return 0;                                                      \
            }                                                                  \
        } else {                                                               \
            return error;                                                      \
        }                                                                      \
    }

int SHC_CDECL parse_endian_option(void)
{
    char token[8];
    int scanned, slot, word_length;

    if (*g_option_cursor != '=') {
        return OPTION_ENDIAN;
    }
    PARSE_CHOICE(g_endian_options, 6, OPTION_ENDIAN, g_byte_order);
}

int SHC_CDECL parse_abort_option(void)
{
    char token[12];
    int scanned, slot, word_length;

    if (*g_option_cursor != '=') {
        return OPTION_ABORT;
    }
    PARSE_CHOICE(g_abort_options, 8, OPTION_ABORT, g_abort_level);
}

int SHC_CDECL parse_outcode_option(void)
{
    char token[12];
    int scanned, slot, word_length;

    if (*g_option_cursor != '=') {
        return OPTION_OUTCODE;
    }
    PARSE_CHOICE(g_outcode_options, 4, OPTION_OUTCODE, g_outcode);
}

void SHC_CDECL resolve_outcode(void)
{
    char in_code, out_code;

    in_code = g_input_code;
    out_code = g_outcode;
    g_effective_code = g_code_table[(int)in_code][(int)out_code];
}

int SHC_CDECL parse_debug_option(int option)
{
    char token[8];
    int scanned, slot, word_length;

    if (option == OPTION_NODEBUG) {
        g_debug_mode = DEBUG_OFF;
        return 0;
    }
    if (*g_option_cursor != '=') {
        g_debug_mode = DEBUG_ON;
        return 0;
    }
    PARSE_CHOICE(g_debug_options, 6, OPTION_DEBUG, g_debug_mode);
}

int SHC_CDECL parse_round_option(void)
{
    char token[OPTION_ROOM(8)];
    int scanned, slot, word_length;

    if (*g_option_cursor != '=') {
        return OPTION_ROUND;
    }
    PARSE_CHOICE(g_round_options, 7, OPTION_ROUND, g_round_mode);
}

int SHC_CDECL parse_denormal_option(void)
{
    char token[8];
    int scanned, slot, word_length;

    if (*g_option_cursor != '=') {
        return OPTION_DENORMALIZE;
    }
    PARSE_CHOICE(g_denormal_options, 3, OPTION_DENORMALIZE, g_denormal_mode);
}

// Take text's first byte off. The originals' strcpy copies onto its own
// source, which C leaves undefined: R26's inline copy and R10's call to
// the runtime both copy from the first byte up. The native build moves
// the bytes.
#if defined(_MSC_VER)
#define DROP_FIRST(text) strcpy((text), (text) + 1)
#else
#define DROP_FIRST(text) memmove((text), (text) + 1, strlen(text))
#endif

int SHC_CDECL strip_outer_quotes(int length, char *text)
{
    int first, last, result;

    first = text[0] == '"';
    last = text[length - 1] == '"';
    // Both originals test the byte again, where first holds the answer.
    // With first, R10's code is 5 bytes shorter and 39 of R26's bytes
    // differ.
    if (text[0] == '"' && length == 1) {
        return -1;
    }
    if (first == 1 && !last) {
        result = -1;
    } else if (!first && last == 1) {
        result = -1;
    } else if (first == 1 && last == 1) {
        text[length - 1] = 0;
        DROP_FIRST(text);
        result = length - 2;
    } else {
        result = length;
    }
    return result;
}

int SHC_CDECL collapse_quotes(int length, char *text)
{
    int i;
    int pending;
    int result = length;

    pending = 0;
    for (i = 0; i < length; i++) {
        if (*text == '"') {
            if (pending == 1) {
                DROP_FIRST(text);
                result--;
                pending = 0;
            } else {
                text++;
                pending = 1;
            }
        } else {
            if (pending == 1) {
                result = -1;
                break;
            }
            text++;
        }
    }
    if (pending == 1) {
        result = -1;
    }
    return result;
}

int SHC_CDECL parse_literal_option(void)
{
    char option[12];
    int i, consumed, size;

    if (*g_option_cursor != '=') {
        return OPTION_LITERAL;
    }
    // The first LITERAL replaces the default, every place, and the others
    // add to it.
    if (!(signed char)g_literal_selected) {
        g_literal_options_mask = 0;
    }
    for (;;) {
        g_option_cursor++;
        consumed = scan_option_arg(SCAN_VALUE, g_option_cursor, 10, option, 1);
        if (!consumed) {
            return OPTION_LITERAL;
        }
        g_option_cursor += consumed;
        size = consumed;
        for (i = 0;; i++) {
            if (g_literal_options[i].minimum) {
                if (g_literal_options[i].minimum <= size &&
                    g_literal_options[i].maximum >= size &&
                    !compare_name(option, g_literal_options[i].name, size, 1)) {
                    g_literal_options_mask |= g_literal_options[i].flag;
                    g_literal_selected = 1;
                    break;
                }
            } else {
                return OPTION_LITERAL;
            }
        }
        if (*g_option_cursor != ',') {
            break;
        }
    }
    return 0;
}
