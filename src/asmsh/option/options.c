// The options of the command line: the run of each, the scanner of their
// text, the look-up of their names, and the check of their paths.
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

#if SHC_RELEASE != 5010
// R26 holds one "r" and one "w" for all the files it opens, under the
// packets' queue's names.
#define g_obj_probe_read g_packet_read_mode
#define g_obj_probe_write g_packet_write_mode
#define g_lis_probe_read g_packet_read_mode
#define g_lis_probe_write g_packet_write_mode
#endif

#if defined(_MSC_VER)
// dispatch_option reaches the name buffers through their block.
#define g_object_name g_file_state.object_name
#define g_listing_buffer g_file_state.listing_buffer
#endif

// Finish the name of result bytes in name, and probe its file. A name
// without an extension gets suffix, and one that ends in a dot gets
// extension. A file that opens for reading passes, and one that doesn't is
// made and removed again. A name with two dots or no room for its suffix, or
// a file that can't be made, returns error from the caller.
#define PROBE_OUTPUT(name, suffix, extension, error, read_mode, write_mode)    \
    name[result] = 0;                                                          \
    size = split_source_path(name, result);                                    \
    if (size == PATH_TWO_DOTS) {                                               \
        return error;                                                          \
    }                                                                          \
    if (!(size & 0xff)) {                                                      \
        if (result > PATH_STEM_LIMIT) {                                        \
            return error;                                                      \
        }                                                                      \
        copy_bytes(suffix, (unsigned char *)&name[result], SUFFIX_BYTES);      \
    } else if ((size & 0xff) == 1) {                                           \
        if (result > PATH_STEM_LIMIT + 1) {                                    \
            return error;                                                      \
        }                                                                      \
        copy_bytes(extension, (unsigned char *)&name[result],                  \
                   SUFFIX_BYTES - 1);                                          \
    }                                                                          \
    created = 0;                                                               \
    file = fopen(name, read_mode);                                             \
    if (!file) {                                                               \
        file = fopen(name, write_mode);                                        \
        if (!file) {                                                           \
            return error;                                                      \
        }                                                                      \
        created = 1;                                                           \
    }                                                                          \
    result = fclose(file);                                                     \
    if (created == 1) {                                                        \
        deletion_result = remove_output_file(name);                            \
        (void)deletion_result;                                                 \
    }

// What a switch holds for selected_option: SWITCH_ON for on, and SWITCH_OFF
// for its NO form, whose code is one more.
#define SWITCH_FOR(on) ((unsigned char)(selected_option - ((on) - SWITCH_ON)))

int SHC_CDECL dispatch_option(void)
{
    char *item_at;
    char key_name[24], arg[260];
    int setting, size, selected_option, result, created, count, unquoted;
    FILE *file;
    // R10's original stores remove_output_file's result here.
    short deletion_result;

    g_option_cursor++;
    size = scan_option_arg(SCAN_WORD, g_option_cursor, 20, key_name, 1);
    if (!size) {
        return MALFORMED_OPTION;
    }
    g_option_cursor += size;
    selected_option = find_option(key_name, size);
    if (!selected_option) {
        return UNKNOWN_OPTION;
    } else {
        switch (selected_option) {
        case OPTION_OBJECT:
        case OPTION_NOOBJECT:
            g_object_mode = (signed char)SWITCH_FOR(OPTION_OBJECT);
            if (*g_option_cursor == '=') {
                if (selected_option == OPTION_NOOBJECT) {
                    return MALFORMED_OPTION;
                }
                g_option_cursor++;
                if (check_option_path(g_option_cursor) == 1) {
                    return PATH_REFUSED;
                }
                result = scan_option_arg(SCAN_FILE, g_option_cursor,
                                         PATH_NAME_BYTES, g_object_name, 0);
                if (!result) {
                    return OBJECT_FILE_FAILED;
                }
                g_option_cursor += result;
                unquoted = strip_outer_quotes(result, g_object_name);
                if (unquoted < 1 || unquoted > PATH_NAME_LIMIT) {
                    return OBJECT_FILE_FAILED;
                }
                result = unquoted;
                PROBE_OUTPUT(g_object_name, g_option_obj_suffix,
                             g_option_obj_extension, OBJECT_FILE_FAILED,
                             g_obj_probe_read, g_obj_probe_write)
                g_object_path = (const unsigned char *)g_object_name;
                if ((signed char)g_expand_enabled == 1) {
                    g_object_mode = SWITCH_OFF;
                    g_object_path = NULL;
                }
            } else {
                if ((signed char)g_expand_enabled == 1) {
                    g_object_mode = SWITCH_OFF;
                }
                g_object_path = NULL;
            }
            return 0;
        case OPTION_LIST:
        case OPTION_NOLIST:
            g_list_mode = SWITCH_FOR(OPTION_LIST);
            if (*g_option_cursor == '=') {
                if (selected_option == OPTION_NOLIST) {
                    return MALFORMED_OPTION;
                }
                g_option_cursor++;
                if (check_option_path(g_option_cursor) == 1) {
                    return PATH_REFUSED;
                }
                result = scan_option_arg(SCAN_FILE, g_option_cursor,
                                         PATH_NAME_BYTES, g_listing_buffer, 0);
                if (!result) {
                    return LISTING_FILE_FAILED;
                }
                g_option_cursor += result;
                unquoted = strip_outer_quotes(result, g_listing_buffer);
                if (unquoted < 1 || unquoted > PATH_NAME_LIMIT) {
                    return LISTING_FILE_FAILED;
                }
                result = unquoted;
                PROBE_OUTPUT(g_listing_buffer, g_option_lis_suffix,
                             g_option_lis_extension, LISTING_FILE_FAILED,
                             g_lis_probe_read, g_lis_probe_write)
                g_listing_path = g_listing_buffer;
            } else {
                g_listing_path = NULL;
            }
            return 0;
        case OPTION_DEBUG:
        case OPTION_NODEBUG:
            result = parse_debug_option(selected_option);
            return result;
        case OPTION_CROSS_REFERENCE:
        case OPTION_NOCROSS_REFERENCE:
            g_cross_reference = SWITCH_FOR(OPTION_CROSS_REFERENCE);
            return 0;
        case OPTION_SOURCE:
        case OPTION_NOSOURCE:
            g_source_mode = SWITCH_FOR(OPTION_SOURCE);
            return 0;
        case OPTION_SECTION:
        case OPTION_NOSECTION:
            g_section_mode = SWITCH_FOR(OPTION_SECTION);
            return 0;
        case OPTION_SHOW:
        case OPTION_NOSHOW:
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                result =
                    scan_option_arg(SCAN_WORD, g_option_cursor, 256, arg, 1);
                g_option_cursor += result;
                size = result;
                if (!size) {
                    return MALFORMED_OPTION;
                }
                if (*arg != '(') {
                    result = find_show_item(arg, size);
                    // Every item returns: nothing falls through to
                    // LINES.
                    switch ((short)result) {
                    case 0:
                        return UNKNOWN_SHOW_ITEM;
                    case SHOW_CONDITIONALS:
                        g_show_conditional = SWITCH_FOR(OPTION_SHOW);
                        return 0;
                    case SHOW_RESERVED:
                        g_show_reserved = SWITCH_FOR(OPTION_SHOW);
                        return 0;
                    case SHOW_CALLS:
                        g_show_calls = SWITCH_FOR(OPTION_SHOW);
                        return 0;
                    case SHOW_DEFINITIONS:
                        g_show_definitions = SWITCH_FOR(OPTION_SHOW);
                        return 0;
                    case SHOW_EXPANSIONS:
                        g_show_expansions = SWITCH_FOR(OPTION_SHOW);
                        return 0;
                    case SHOW_CODE:
                        g_show_code = SWITCH_FOR(OPTION_SHOW);
                        return 0;
                    }
                } else {
                    if (arg[size - 1] != ')') {
                        return MALFORMED_OPTION;
                    }
                    size -= 2;
                    item_at = arg + 1;
                    if (size <= 0) {
                        return MALFORMED_OPTION;
                    }
                    count = 0;
                    while (size >= 0) {
                        if (*item_at == ',' || *item_at == ')') {
                            result = find_show_item(key_name, count);
                            item_at++;
                            size--;
                            count = 0;
                            switch ((short)result) {
                            case 0:
                                return UNKNOWN_SHOW_ITEM;
                            case SHOW_CONDITIONALS:
                                g_show_conditional = SWITCH_FOR(OPTION_SHOW);
                                break;
                            case SHOW_RESERVED:
                                g_show_reserved = SWITCH_FOR(OPTION_SHOW);
                                break;
                            case SHOW_CALLS:
                                g_show_calls = SWITCH_FOR(OPTION_SHOW);
                                break;
                            case SHOW_DEFINITIONS:
                                g_show_definitions = SWITCH_FOR(OPTION_SHOW);
                                break;
                            case SHOW_EXPANSIONS:
                                g_show_expansions = SWITCH_FOR(OPTION_SHOW);
                                break;
                            case SHOW_CODE:
                                g_show_code = SWITCH_FOR(OPTION_SHOW);
                                break;
                            }
                        } else {
#if !defined(_MSC_VER)
                            // The originals write past key_name.
                            if (count >= (int)sizeof(key_name)) {
                                return UNKNOWN_SHOW_ITEM;
                            }
#endif
                            key_name[count++] = *item_at;
                            item_at++;
                            size--;
                        }
                    }
                    return 0;
                }
            } else {
                g_show_code = SWITCH_FOR(OPTION_SHOW);
                g_show_conditional = SWITCH_FOR(OPTION_SHOW);
                g_show_reserved = SWITCH_FOR(OPTION_SHOW);
                g_show_calls = SWITCH_FOR(OPTION_SHOW);
                g_show_definitions = SWITCH_FOR(OPTION_SHOW);
                g_show_expansions = SWITCH_FOR(OPTION_SHOW);
                return 0;
            }
            // fall through
        case OPTION_LINES:
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                result =
                    scan_option_arg(SCAN_WORD, g_option_cursor, 2, key_name, 1);
                if (!result) {
                    return LINES_REFUSED;
                }
                g_option_cursor += result;
                size = result;
                result = parse_decimal_field(key_name, size, &setting);
                if (result) {
                    return LINES_REFUSED;
                }
                if (setting < 20 || setting > 255) {
                    return LINES_REFUSED;
                }
                g_page_lines_set = 1;
                g_page_lines = (short)setting;
                return 0;
            } else {
                return MALFORMED_OPTION;
            }
        case OPTION_COLUMNS:
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                result =
                    scan_option_arg(SCAN_WORD, g_option_cursor, 3, key_name, 1);
                if (!result) {
                    return COLUMNS_REFUSED;
                }
                g_option_cursor += result;
                size = result;
                result = parse_decimal_field(key_name, size, &setting);
                if (result) {
                    return COLUMNS_REFUSED;
                }
                if (setting < 79 || setting > 255) {
                    return COLUMNS_REFUSED;
                }
                g_page_columns_set = 1;
                g_page_columns = (short)setting;
                return 0;
            } else {
                return MALFORMED_OPTION;
            }
        // No row of the tables gives the codes 19 to 22.
        case 19:
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                result =
                    scan_option_arg(SCAN_WORD, g_option_cursor, 9, key_name, 1);
                if (!result) {
                    return WIDTH_REFUSED;
                }
                g_option_cursor += result;
                size = result;
                result = parse_decimal_field(key_name, size, &setting);
                if (result) {
                    return WIDTH_REFUSED;
                }
                if (setting != 8 && setting != 16) {
                    return WIDTH_REFUSED;
                }
                g_width_a_set = 1;
                g_width_a = (unsigned char)(setting / 8);
                return 0;
            } else {
                return MALFORMED_OPTION;
            }
        case 20:
            if (*g_option_cursor == '=') {
                g_option_cursor++;
                result =
                    scan_option_arg(SCAN_WORD, g_option_cursor, 9, key_name, 1);
                if (!result) {
                    return WIDTH_REFUSED;
                }
                g_option_cursor += result;
                size = result;
                result = parse_decimal_field(key_name, size, &setting);
                if (result) {
                    return WIDTH_REFUSED;
                }
                if (setting != 8 && setting != 16) {
                    return WIDTH_REFUSED;
                }
                g_width_b_set = 1;
                g_width_b = (unsigned char)(setting / 8);
                return 0;
            } else {
                return MALFORMED_OPTION;
            }
        case 21:
        case 22:
            g_option_21 = SWITCH_FOR(21);
            return 0;
        case OPTION_CPU:
            result = parse_cpu_option();
            return result;
        case OPTION_INCLUDE:
            result = parse_include_option();
            return result;
        case OPTION_ASSIGNA:
            result = parse_assigna_option();
            return result;
        case OPTION_ASSIGNC:
            result = parse_assignc_option();
            return result;
        case OPTION_EUC:
        case OPTION_SJIS:
            result = select_input_code(selected_option);
            return result;
        case OPTION_EXPAND:
            result = parse_expand_option();
            return result;
        case OPTION_SECRET:
            result = parse_secret_option();
            return result;
        case OPTION_ENDIAN:
            result = parse_endian_option();
            return result;
        case OPTION_SUBCOMMAND:
            return OPTION_SUBCOMMAND;
        case OPTION_ABORT:
            result = parse_abort_option();
            return result;
        case OPTION_DEFINE:
            result = parse_define_option();
            return result;
        case OPTION_AUTO_LITERAL:
            g_auto_literal = 1;
            return 0;
        case OPTION_OUTCODE:
            result = parse_outcode_option();
            return result;
        case OPTION_ROUND:
            result = parse_round_option();
            return result;
        case OPTION_DENORMALIZE:
            result = parse_denormal_option();
            return result;
        case OPTION_PRIVATE:
            g_private_option = 1;
            return 0;
        case OPTION_EMULATION:
            g_emulation = 1;
            return 0;
        case OPTION_ERRORPATH:
            g_error_path = 1;
            return 0;
        case OPTION_LITERAL:
            result = parse_literal_option();
            return result;
        }
    }
#if !defined(_MSC_VER)
    // OPTION_LOG has no case: parse_log_option has taken every LOG out of
    // the arguments. The originals return what EAX holds, and the native
    // build what it holds there, selected_option less 1.
    return selected_option - 1;
#endif
}

int SHC_CDECL scan_option_arg(int mode, const char *text, int limit, char *out,
                              int fold)
{
    int quoted = 0;
    int length = 0;

    *out = 0;
    for (;;) {
        if (mode == SCAN_REST) {
            if (!*text) {
                return length;
            }
        } else if (mode == SCAN_FILE) {
            if (quoted == 1) {
                if ((*text >= 0 && *text < ' ') || *text == '/' ||
                    *text == '=') {
                    return length;
                }
                if (*text == '"') {
                    quoted = 0;
                }
            } else {
                if ((*text >= 0 && *text <= ' ') || *text == '/' ||
                    *text == '=' || *text == '-') {
                    return length;
                }
                if (*text == '"') {
                    quoted = 1;
                }
            }
        } else if (mode == SCAN_VALUE) {
            if (((*text >= 0 && *text < '\t') ||
                 (*text > '\t' && *text < ' ')) ||
                *text == '-' || *text == '/' || *text == ',') {
                return length;
            }
        } else if (mode == SCAN_WORD) {
            if ((*text >= 0 && *text <= ' ') || *text == '-' || *text == '/' ||
                *text == '=') {
                return length;
            }
        } else if (mode == SCAN_ITEM) {
            if (quoted == 1) {
                if ((*text >= 0 && *text < ' ') || *text == '/' ||
                    *text == ',') {
                    return length;
                }
                if (*text == '"') {
                    quoted = 0;
                }
            } else {
                if ((*text >= 0 && *text <= ' ') || *text == '-' ||
                    *text == '/' || *text == ',') {
                    return length;
                }
                if (*text == '"') {
                    quoted = 1;
                }
            }
        }
        if (length > limit) {
            return 0;
        }
        *out = *text;
        if (fold == 1 && *out >= 'a' && *out <= 'z') {
            *out -= 'a' - 'A';
        }
        length++;
        *++out = 0;
        text++;
    }
}

int SHC_CDECL find_option(const char *text, int length)
{
    int i;

    for (i = 0;; i++) {
        if (g_options[i].minimum != 0) {
            if (g_options[i].minimum <= length &&
                g_options[i].maximum >= length) {
                if (compare_name(text, g_options[i].name, length, 1) == 0) {
                    return g_options[i].code;
                }
            }
        } else {
            return 0;
        }
    }
}

int SHC_CDECL find_show_item(const char *text, int length)
{
    int i;

    for (i = 0;; i++) {
        if (g_show_items[i].minimum != 0) {
            if (g_show_items[i].minimum <= length &&
                g_show_items[i].maximum >= length) {
                if (compare_name(text, g_show_items[i].name, length, 1) == 0) {
                    return g_show_items[i].code;
                }
            }
        } else {
            return 0;
        }
    }
}

short SHC_CDECL check_option_path(const char *text)
{
    char buffer[260];
    int quote = 0;
    int index, chars, sjis_byte, last_part, trail;

    for (index = 0;; index++) {
#if !defined(_MSC_VER)
        if (index >= (int)sizeof(buffer)) {
            return 1;
        }
#endif
        buffer[index] = *text;
        if (quote == 1) {
            if ((*text >= 0 && *text < ' ') || *text == '/' || *text == ',') {
                break;
            } else if (*text == '"') {
                quote = 0;
            }
        } else {
            if ((*text >= 0 && *text <= ' ') || *text == '-' || *text == '/' ||
                *text == ',') {
                break;
            } else if (*text == '"') {
                quote = 1;
            }
        }
        text++;
    }
    chars = index;
    trail = 0;
    last_part = 0;
    for (index = 0; index < chars; index++) {
        if (trail == 1) {
            trail = 0;
        } else {
            sjis_byte = buffer[index] & 0xff;
            if (buffer[index] == '\\') {
                last_part = index;
            } else if (SJIS_LEAD(sjis_byte)) {
                trail = 1;
            }
        }
    }
    for (index = last_part; index < chars; index++) {
        if ((buffer[index] & 0xff) >= 0x80 || buffer[index] == ' ' ||
            buffer[index] == '-') {
            return 1;
        }
    }
    return 0;
}
