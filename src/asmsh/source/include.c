// .INCLUDE and the macro processor's directives: the include file's name,
// where it is found, and its place on the stack of sources.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

// The bytes allocated for an include entry, which uses the first 264.
#define ENTRY_ALLOCATION 524

// An absolute path: one that starts with a '\', or with a drive.
#define ABSOLUTE_PATH(path)                                                    \
    ((path)[0] == '\\' || ((path)[1] == ':' && (path)[2] == '\\'))

void SHC_CDECL dispatch_macro_directive(void)
{
    signed char directive;

    directive = g_operation->directive.code;
    switch (directive) {
    case DIRECTIVE_MACRO:
        g_listing_event = EVENT_DIRECTIVE;
        define_macro();
        clear_listing();
        break;
    case DIRECTIVE_AIF:
        conditional_if();
        break;
    case DIRECTIVE_AELSE:
        conditional_else();
        break;
    case DIRECTIVE_AENDI:
        conditional_end();
        break;
    case DIRECTIVE_INCLUDE:
        g_listing_event = EVENT_DIRECTIVE;
        include_directive();
        break;
    case DIRECTIVE_AELIF:
        conditional_elseif();
        break;
    case DIRECTIVE_AERROR:
        g_listing_event = EVENT_DIRECTIVE;
        conditional_error();
        break;
    case DIRECTIVE_AIFDEF:
        conditional_defined();
        break;
    case DIRECTIVE_ASSIGNA:
        g_listing_event = EVENT_DIRECTIVE;
        assign_number_variable();
        clear_listing();
        break;
    case DIRECTIVE_ASSIGNC:
        g_listing_event = EVENT_DIRECTIVE;
        assign_string_variable();
        break;
    case DIRECTIVE_EXITM:
        end_macro(1);
        break;
    case DIRECTIVE_ENDM:
        end_macro(1);
        break;
    case DIRECTIVE_AREPEAT:
        g_listing_event = EVENT_DIRECTIVE;
        start_repeat();
        break;
    case DIRECTIVE_AWHILE:
        g_listing_event = EVENT_DIRECTIVE;
        start_while();
        break;
    case DIRECTIVE_AENDR:
        end_iteration(ITERATION_REPEAT);
        break;
    case DIRECTIVE_AENDW:
        end_iteration(ITERATION_WHILE);
        break;
    case DIRECTIVE_ALIMIT:
        g_listing_event = EVENT_DIRECTIVE;
        set_while_limit();
        clear_listing();
        break;
    }
}

// How many include files are open, which is also the place of the next one's
// path.
#define LEVEL INCLUDES(include_level)
#define INCLUDE_PATH INCLUDES(include_paths)[LEVEL]

// The depth and the directory of each level, from 1.
#if defined(_MSC_VER)
#define INCLUDE_DEPTH(level) INCLUDES(include_depths)[(level) - 1]
#else
#define INCLUDE_DEPTH(level) g_include_depths[level]
#endif
#define INCLUDE_DIRECTORY(level) INCLUDES(include_directories)[(level) - 1]

void SHC_CDECL include_directive(void)
{
    // name_only is the name without its quotes. into, take and copy_at are
    // the places of its copy.
    char *take, *into, *copy_at;
    int byte;
    int inner_bytes;
    int pair;
    int name_start;
    short copied_size;
    asmsh_line_map *new_link;
    UNUSED_LOCAL(int empty_slot);
    char name_only[260];
    int offset;
    int ret;
    char *word;
    char after;
    int read_mode;
    int i;
    int token_bytes;

    if (INCLUDES(include_limit) <= LEVEL) {
        report_preprocessor_error(PP_INCLUDE_NEST_TOO_DEEP);
        ret = read_statement_token(READ_SKIP, &word, &token_bytes, &after);
        clear_listing();
        return;
    }
    read_mode = READ_OPERAND;
    token_bytes = 0;
    ret = read_statement_token(read_mode, &word, &token_bytes, &after);
    if (ret || !token_bytes) {
        report_preprocessor_error(PP_INVALID_INCLUDE_FILE);
        clear_listing();
        return;
    }
#if !defined(_MSC_VER)
    if (token_bytes > PATH_LIMIT) {
        report_preprocessor_error(PP_INVALID_INCLUDE_FILE);
        clear_listing();
        return;
    }
#endif
    for (i = 0; token_bytes > i; i++) {
        INCLUDE_PATH[i] = *word++;
    }
    if (after == ';') {
        ret = read_statement_token(READ_SKIP, &word, &token_bytes, &after);
    } else if (after == ',') {
        report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
        ret = read_statement_token(READ_SKIP, &word, &token_bytes, &after);
    } else {
        ret = read_statement_token(READ_REST, &word, &token_bytes, &after);
        if (ret == READ_EXTRA) {
            report_preprocessor_error(PP_UNNECESSARY_CHARACTER);
        }
    }
    INCLUDE_PATH[i] = 0;
    if (i != 1) {
        if (*(INCLUDE_PATH + i - 1) == '"' && INCLUDE_PATH[0] == '"') {
            into = INCLUDE_PATH;
            take = &INCLUDE_PATH[1];
            copy_at = name_only;
            for (inner_bytes = 0; i - 2 > inner_bytes; inner_bytes++) {
                *into++ = *take;
                *copy_at++ = *take++;
            }
            *into++ = 0;
            *into = 0;
            *copy_at = 0;
            // name_start finds the name's last '\', passing over the byte after
            // each Shift JIS lead byte.
            pair = 0;
            name_start = 0;
            for (offset = 0; inner_bytes > offset; offset++) {
                if (pair == 1) {
                    pair = 0;
                } else {
                    byte = name_only[offset] & 0xff;
                    if (name_only[offset] == '\\') {
                        name_start = offset;
                    } else if (SJIS_LEAD(byte)) {
                        pair = 1;
                    }
                }
            }
            for (offset = name_start; inner_bytes > offset; offset++) {
                if ((name_only[offset] & 0xff) >= 0x80 ||
                    name_only[offset] == ' ' || name_only[offset] == '-') {
                    report_preprocessor_error(PP_INVALID_INCLUDE_FILE);
                    clear_listing();
                    return;
                }
            }
            ret = open_include(INCLUDE_PATH, &INCLUDES(input_streams)[LEVEL]);
            if (!ret) {
                finish_listing_event();
                g_previous_line = 1;
                clear_listing();
                choose_listing_kind(LISTING_KIND_INCLUDE);
                if (g_source_node->count >= 2) {
                    // The open line entries close under a copy of the
                    // mapping in force, which then stays in its list.
                    copied_size = sizeof(*new_link);
                    new_link = malloc(copied_size);
                    if (!new_link) {
                        report_error(ASMSH_MEMORY_OVERFLOW_953, NULL);
                    }
#if !defined(_MSC_VER)
                    // The originals leave the copy's next as malloc gave
                    // it.
                    new_link->next = NULL;
#endif
                    g_source_node->map->next = new_link;
                    new_link->line = g_source_node->map->line;
                    new_link->file = g_source_node->map->file;
                    new_link->path = g_source_node->map->path;
                    new_link->previous = g_source_node->map;
                    g_source_node->map = new_link;
                    close_mapped_lines(0);
                    g_source_node->map = new_link->previous;
                } else {
                    close_mapped_lines(0);
                }
                g_source_node->count = 0;
                push_source(SOURCE_FILE);
                INCLUDE_DEPTH(LEVEL + 1) = g_conditional_depth;
                update_elf_scope(SCOPE_INCLUDE);
                INCLUDES(include_files)[LEVEL] = g_elf_source_id;
                g_elf_source_id++;
                INCLUDES(include_lines)[LEVEL] = 0;
                remember_include(INCLUDE_PATH);
                add_source_file(INCLUDE_PATH, name_only);
                track_source_name(NAME_INCLUDE, INCLUDE_PATH);
                add_source_node(NODE_INCLUDE);
                source_directory(INCLUDE_PATH, INCLUDE_DIRECTORY(LEVEL + 1));
                LEVEL++;
                g_packet.tag = DIRECTIVE_INCLUDE;
                queue_packet(TAG_DIRECTIVE, 1);
            } else if (ret == 1) {
                report_preprocessor_error(PP_CANNOT_OPEN_INCLUDE_FILE);
                clear_listing();
            } else {
                report_preprocessor_error(PP_INVALID_INCLUDE_FILE);
                clear_listing();
            }
        } else {
            report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_653);
            clear_listing();
        }
    } else {
        report_preprocessor_error(PP_SYNTAX_ERROR_IN_OPERAND_653);
        clear_listing();
    }
}

void SHC_CDECL mark_source_pending(void)
{
    g_source_pending = 1;
}

void SHC_CDECL remember_include(const char *path)
{
    asmsh_include_entry *p;
    int i;

    p = (asmsh_include_entry *)malloc(ENTRY_ALLOCATION);
    if (!p) {
        report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
    }
    p->next = NULL;
    for (i = 0;; i++) {
        p->path[i] = *path;
        if (!*path) {
            p->length = (short)i;
            break;
        }
        path++;
    }
    if (!g_include_first) {
        g_include_first = p;
    } else {
        g_include_next->next = p;
    }
    g_include_next = p;
}

short SHC_CDECL open_include(char *name, FILE **stream)
{
    char file[512], directory_path[PATH_LIMIT + 1], absolute[PATH_LIMIT + 1];
    short n, status = 0, size;
    char *dest;
    asmsh_include_path *link;

    dest = name;
    status = resolve_include_path(dest, file);
    if (!status) {
        if (!*file) {
            *stream = NULL;
        } else {
            *stream = fopen(file, g_initial_include_mode);
        }
        if (!*stream) {
            if (ABSOLUTE_PATH(name)) {
                return 1;
            }
            status = 1;
            link = INCLUDES(include_head);
            for (n = 0; n < INCLUDES(include_count); n++) {
                for (size = 0; link->path[size]; size++) {
                    directory_path[size] = link->path[size];
                }
                directory_path[size] = 0;
                status = join_include_path(name, directory_path, file);
                if (!status) {
                    if (LEVEL && !ABSOLUTE_PATH(directory_path)) {
                        status = join_include_path(
                            file, INCLUDE_DIRECTORY(LEVEL), absolute);
                        if (!status) {
                            for (size = 0; absolute[size]; size++) {
                                file[size] = absolute[size];
                            }
                            file[size] = 0;
                        } else {
                            status = 2;
                        }
                    }
                    if (!*file) {
                        *stream = NULL;
                    } else {
                        *stream = fopen(file, g_search_include_mode);
                    }
                    if (!*stream) {
                        status = 1;
                        link = link->next;
                    } else {
                        if (fclose(*stream)) {
                            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
                        }
                        *stream = open_source_stream(file);
                        status = 0;
                        break;
                    }
                } else {
                    status = 2;
                    break;
                }
            }
        } else {
            if (fclose(*stream)) {
                report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
            }
            *stream = open_source_stream(file);
        }
    } else {
        status = 2;
    }
    if (!status) {
        for (size = 0, dest = name; file[size]; size++, dest++) {
            *dest = file[size];
        }
        *dest = 0;
    }
    return status;
}

short SHC_CDECL resolve_include_path(const char *name, char *out)
{
    short code = 0;
    short i;

    if (LEVEL && !ABSOLUTE_PATH(name)) {
        code = join_include_path(name, INCLUDE_DIRECTORY(LEVEL), out);
        if (code) {
            code = 2;
        }
    } else {
        for (i = 0; name[i]; i++) {
            out[i] = name[i];
        }
        out[i] = 0;
    }
    return code;
}

void SHC_CDECL source_directory(const char *file, char *target)
{
    const char *source = file;
    char *cursor = target;
    char *base = target;

    while (*source) {
        if (*source == '\\' || *source == ':') {
            // R10's original sets base to cursor, then steps base past
            // the separator. With base = cursor + 1, R10's code is 2 bytes
            // shorter.
            base = cursor;
            base++;
        }
        *cursor++ = *source++;
    }
    *base = 0;
}

short SHC_CDECL join_include_path(const char *name, const char *prefix,
                                  char *destination)
{
    const char *component_name = name;
    char *dest_path = destination;
    const char *prefix_base = prefix;
    short pos, j;
    short rc = 0, len;
    short dir_count;
    short ongoing;
    char temp_path[512];
    // Where each name of the path begins, for a "..\" to go back to.
    short begins[260];
    int byte_now;
#if !defined(_MSC_VER)
    // The native build joins into result, and copies it to destination only
    // once it fits.
    char result[512];

    if (strlen(prefix_base) + strlen(component_name) >= sizeof(temp_path)) {
        return 1;
    }
    dest_path = result;
#endif

    for (pos = 0; *prefix_base; pos++, prefix_base++) {
        temp_path[pos] = *prefix_base;
    }
    for (; *component_name; pos++, component_name++) {
        temp_path[pos] = *component_name;
    }
    temp_path[pos] = 0;
    len = pos;
    dir_count = 0;
    begins[0] = 0;
    ongoing = 1;
    pos = 0;
    j = 0;
    if (temp_path[1] == ':') {
        for (; pos < 2; pos++, j++) {
            dest_path[j] = temp_path[pos];
        }
    }
    while (len >= pos && ongoing == 1) {
        if (temp_path[pos] == '.' && temp_path[pos + 1] == '.' &&
            temp_path[pos + 2] == '\\') {
            if (dir_count > 0) {
                j = begins[dir_count--];
            } else {
                dest_path[j++] = '.';
                dest_path[j++] = '.';
                dest_path[j++] = '\\';
            }
            pos += 3;
        } else if (temp_path[pos] == '.' && temp_path[pos + 1] == '\\') {
            pos += 2;
        } else if (temp_path[pos] == '\\') {
            dest_path[j++] = '\\';
            pos++;
        } else if (!temp_path[pos]) {
            dest_path[j] = 0;
            ongoing = 0;
        } else {
            begins[++dir_count] = j;
            for (;;) {
                byte_now = temp_path[pos] & 0xff;
                if (!temp_path[pos]) {
                    dest_path[j] = 0;
                    ongoing = 0;
                    break;
                } else if (SJIS_LEAD(byte_now)) {
#if !defined(_MSC_VER)
                    // The originals read past the terminator after a last
                    // lead byte.
                    if (pos + 1 == len) {
                        return 1;
                    }
#endif
                    // The lead byte is copied here and its second below,
                    // so a second byte of '\' doesn't end the name.
                    dest_path[j] = temp_path[pos];
                    pos++;
                    j++;
                } else if (temp_path[pos] == '\\') {
                    dest_path[j] = '\\';
                    pos++;
                    j++;
                    break;
                }
                dest_path[j] = temp_path[pos];
                pos++;
                j++;
            }
        }
    }
    if (j > PATH_LIMIT) {
        rc = 1;
    }
#if !defined(_MSC_VER)
    if (!rc) {
        memcpy(destination, result, j + 1);
    }
#endif
    return rc;
}
