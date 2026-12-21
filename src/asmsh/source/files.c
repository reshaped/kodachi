// The readers of the files' lines in each pass: the primary inputs and
// the include files.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_macro.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_statement.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

// What the first pass's reader returns once an include file has ended.
#define INCLUDE_ENDED (-1)

// The bytes a reader asks fgets for, its terminator among them, when the
// line is converted, and when it isn't.
#define CONVERTED_BYTES 512
#define PLAIN_BYTES (SOURCE_LINE_BYTES + 1)

// Read stream's next line into g_source_text in the code the assembler
// works in. text becomes NULL at the stream's end.
#define READ_LINE(text, stream)                                                \
    if (g_effective_code == CODE_SJIS_AS_EUC) {                                \
        text = read_sjis_as_euc(g_source_text, stream);                        \
    } else if (g_effective_code == CODE_EUC_AS_SJIS) {                         \
        text = read_euc_as_sjis(g_source_text, stream);                        \
    } else {                                                                   \
        text = fgets(g_source_text, PLAIN_BYTES, stream);                      \
    }

#if !defined(_MSC_VER)
// Take the next primary input. The native build keeps a pointer to it
// after the name's terminator, in the host's order.
static void next_primary_input(void)
{
    const unsigned char *rest = g_primary_input;

    while (*rest) {
        rest++;
    }
    memcpy(&g_primary_input, rest + 1, sizeof(g_primary_input));
}
#endif

int SHC_CDECL read_first_pass_line(void)
{
    char *read_text;
    FILE *primary_stream;
    short encoding_code;
    int skip;
    UNUSED_LOCAL(int free_word);
    const asmsh_operation *mnemonic;
    int ret;
#if defined(_MSC_VER)
    unsigned int next;
#endif

#if !defined(_MSC_VER)
    read_text = NULL;
    encoding_code = 0;
#endif
    // R10's original jumps back here once it has closed a primary input. As
    // a loop, its code is 10 bytes longer.
retry:
    if (!((signed char)g_file_flags & FILE_PRIMARY)) {
        if (!g_primary_input) {
            copy_bytes(g_first_end_source, (unsigned char *)g_source_text, 8);
            g_pass_flags = (signed char)g_pass_flags | PASS_INPUT_ENDED;
        } else {
            push_source(SOURCE_FILE);
            primary_stream =
                fopen((const char *)g_primary_input, g_first_read_mode);
            if (!primary_stream) {
                report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
            }
            g_primary_stream = primary_stream;
            g_file_flags = (signed char)g_file_flags | FILE_PRIMARY;
            g_elf_root_source = g_elf_source_id;
            update_elf_scope(SCOPE_PRIMARY);
            g_elf_source_id++;
            g_primary_line = 0;
            add_source_file((const char *)g_primary_input,
                            (const char *)g_primary_input);
            track_source_name(NAME_PRIMARY, (const char *)g_primary_input);
            add_source_node(NODE_PRIMARY);
        }
    }
    if ((signed char)g_file_flags & FILE_PRIMARY) {
        if (g_include_level > 0) {
            if (!g_source->ended) {
                READ_LINE(read_text, g_input_streams[g_include_level - 1])
            }
            if (!read_text || g_source->ended) {
                g_source_text[0] = 0;
                if (g_listing_event == EVENT_STAGED &&
                    g_branch == BRANCH_ASSEMBLED) {
                    // The statement before is still to be listed: hold
                    // the file's end back for a call.
                    g_source->ended = 1;
                    return 0;
                }
                skip = 1;
                if (!g_source->ended) {
                    if ((signed char)g_statement_kind ==
                        STATEMENT_INSTRUCTION) {
                        skip = 0;
                    } else if ((signed char)g_statement_kind ==
                               STATEMENT_DIRECTIVE) {
                        mnemonic = g_operation;
                        if (mnemonic &&
                            mnemonic->directive.code < DIRECTIVE_MACRO) {
                            skip = 0;
                        }
                    }
                    if ((signed char)g_token_mode == READ_STATEMENT) {
                        skip = 1;
                    }
                } else {
                    g_eof_listing = 2;
                }
                if (!skip && !(signed char)g_eof_listing) {
                    prepare_listing();
                    g_eof_listing = 1;
                }
                g_source->ended = 0;
                close_open_conditionals(g_include_depths[g_include_level]);
                ret = close_source_stream(g_input_streams[g_include_level - 1]);
                if (ret == EOF) {
                    report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
                }
                g_include_level--;
                g_listing_pending = 0;
                clear_listing();
                pop_source();
                track_source_name(NAME_END, NULL);
                add_source_node(NODE_PARENT);
                update_elf_scope(SCOPE_END);
                g_include_pending = 1;
                return INCLUDE_ENDED;
            } else {
                g_include_lines[g_include_level - 1]++;
            }
        }
        if (g_include_level <= 0 && !g_source->ended) {
            READ_LINE(read_text, g_primary_stream)
        }
        if (!read_text || g_source->ended) {
            g_source_text[0] = 0;
            if (g_listing_event == EVENT_STAGED &&
                g_branch == BRANCH_ASSEMBLED) {
                g_source->ended = 1;
                return 0;
            }
            g_source->ended = 0;
            close_open_conditionals(0);
            ret = fclose(g_primary_stream);
            if (ret == EOF) {
                report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
            }
            pop_source();
            track_source_name(NAME_END, NULL);
            g_include_pending = 1;
            g_file_flags = (signed char)g_file_flags & ~FILE_PRIMARY;
#if defined(_MSC_VER)
            // The next input's address follows the name's terminator, 4
            // bytes with the high byte first.
            while ((signed char)*g_primary_input) {
                g_primary_input++;
            }
            g_primary_input++;
            next = ((unsigned int)(signed char)*g_primary_input++ << 24) &
                   0xff000000U;
            next |= ((unsigned int)(signed char)*g_primary_input++ << 16) &
                    0xff0000U;
            next |=
                ((unsigned int)(signed char)*g_primary_input++ << 8) & 0xff00U;
            next |= (unsigned int)(signed char)*g_primary_input & 0xffU;
            g_primary_input = (const unsigned char *)next;
#else
            next_primary_input();
#endif
            goto retry;
        } else {
            if (strlen(g_source_text) == SOURCE_LINE_BYTES &&
                g_source_text[SOURCE_LINE_LIMIT] != '\n') {
                report_error(ASMSH_SOURCE_STATEMENT_TOO_LONG, NULL);
            }
            g_source_text[SOURCE_LINE_LIMIT] = 0;
            if (g_effective_code == CODE_EUC ||
                g_effective_code == CODE_SJIS_AS_EUC) {
                encoding_code = scan_euc_code(g_source_text);
            } else if (g_effective_code == CODE_SJIS ||
                       g_effective_code == CODE_EUC_AS_SJIS) {
                encoding_code = scan_sjis_code(g_source_text);
            }
            if (encoding_code == 1) {
                report_error(ASMSH_ILLEGAL_CHARACTER_CODE, NULL);
            }
        }
    }
    if (!(signed char)g_source_node->has_map) {
        if (!g_include_level) {
            g_file_number = g_elf_root_source;
            g_file_line = ++g_primary_line;
        } else {
            g_file_number = g_include_files[g_include_level - 1];
            g_file_line = g_include_lines[g_include_level - 1];
        }
    } else {
        g_file_number = g_source_node->map->file;
        g_file_line = g_source_node->map->line;
    }
    return 0;
}

#if SHC_VC4
// R26's original compares each of these in memory, which VC4.0 at /O2
// does only for a volatile read. R10's reads g_line_expanded signed, with
// MOVSX.
#define LINE_EXPANDED (*(volatile signed char *)&g_line_expanded)
#define INCLUDE_LEVEL (*(volatile short *)&g_include_level)
#define EFFECTIVE_CODE (*(volatile char *)&g_effective_code)
#else
#define LINE_EXPANDED g_line_expanded
#define INCLUDE_LEVEL g_include_level
#define EFFECTIVE_CODE g_effective_code
#endif

void SHC_CDECL read_second_pass_line(void)
{
    int of_file = 0, cursor, result;
    short has_wide;

    if (!LINE_EXPANDED) {
        result = 1;
        while (result) {
            if (!INCLUDE_LEVEL) {
                result = read_primary();
            } else {
                result = read_include();
            }
        }
        of_file = 1;
    } else {
        unwind_includes();
        next_source_line();
        if (EFFECTIVE_CODE == CODE_SJIS_AS_EUC) {
            source_to_sjis();
        } else if (EFFECTIVE_CODE == CODE_EUC_AS_SJIS) {
            source_to_euc();
        }
    }
    for (cursor = 0;; cursor++) {
        if (g_source_text[cursor] == '\n') {
            g_source_text[cursor] = 0;
            break;
        } else if (!g_source_text[cursor]) {
            break;
        }
        if (cursor == SOURCE_LINE_LIMIT) {
            g_source_text[cursor] = 0;
            break;
        }
    }
    if (EFFECTIVE_CODE == CODE_EUC || EFFECTIVE_CODE == CODE_EUC_AS_SJIS) {
        has_wide = scan_euc_code(g_source_text);
    } else if (EFFECTIVE_CODE == CODE_SJIS ||
               EFFECTIVE_CODE == CODE_SJIS_AS_EUC) {
        has_wide = scan_sjis_code(g_source_text);
    }
    (void)has_wide;
    if (of_file == 1) {
        substitute_defines(DEFINES_REACHED, g_source_text);
    }
    g_source_line++;
    if ((signed char)g_source_pending == 1) {
        enter_include();
        g_source_pending = 0;
    }
}

int SHC_CDECL read_primary(void)
{
    char temp[CONVERTED_BYTES], *line;
    int k, err, exhausted;
    const char *file_name;
#if defined(_MSC_VER)
    const char *path;
    unsigned int next;
#endif
    FILE *fp_in;

#if !defined(_MSC_VER)
    line = NULL;
#endif
    if (!((signed char)g_file_flags & FILE_PRIMARY)) {
        if (g_primary_input) {
            fp_in = fopen((const char *)g_primary_input, g_primary_read_mode);
            if (!fp_in) {
                report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
            }
            g_primary_stream = fp_in;
            copy_text_255((const char *)g_primary_input, g_diagnostic_path);
            g_file_flags = (signed char)g_file_flags | FILE_PRIMARY;
            g_primary_line = 0;
        }
    }
    if ((signed char)g_file_flags & FILE_PRIMARY) {
        if (g_effective_code == CODE_EUC || g_effective_code == CODE_SJIS) {
            line = fgets(g_source_text, PLAIN_BYTES, g_primary_stream);
        } else if (g_effective_code == CODE_SJIS_AS_EUC ||
                   g_effective_code == CODE_EUC_AS_SJIS) {
            line = fgets(temp, CONVERTED_BYTES, g_primary_stream);
#if !defined(_MSC_VER)
            if (!line) {
                temp[0] = 0;
            }
#endif
            for (k = 0; k < SOURCE_LINE_LIMIT; k++) {
                if (!temp[k]) {
                    break;
                }
                g_source_text[k] = temp[k];
            }
            g_source_text[k] = 0;
        }
        if (line) {
            if (!g_source_node) {
                report_error(ASMSH_INTERNAL_ERROR_990, NULL);
            }
            if (!(signed char)g_source_node->mapped) {
                g_primary_line += 1;
                g_file_line = g_primary_line;
            } else {
                g_file_line = g_source_node->map->line;
            }
            exhausted = 0;
        } else {
            g_source_text[0] = 0;
            if (!g_source_node) {
                report_error(ASMSH_INTERNAL_ERROR_990, NULL);
            }
            if (!(signed char)g_source_node->mapped) {
                copy_text_255((const char *)g_primary_input, g_diagnostic_path);
            } else {
                file_name = g_source_node->map->path;
                if (file_name) {
                    copy_text_255(file_name, g_diagnostic_path);
                } else {
                    copy_text_255((const char *)g_primary_input,
                                  g_diagnostic_path);
                }
            }
            err = fclose(g_primary_stream);
            if (err) {
                report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
            }
            step_source_node(NODE_PRIMARY);
            g_file_flags = (signed char)g_file_flags & ~FILE_PRIMARY;
#if defined(_MSC_VER)
            path = (const char *)g_primary_input;
            while (*path) {
                path++;
            }
            path++;
            next = ((unsigned int)*path++ << 24) & 0xff000000U;
            next |= ((unsigned int)*path++ << 16) & 0x00ff0000U;
            next |= ((unsigned int)*path++ << 8) & 0x0000ff00U;
            next |= (unsigned int)*path & 0x000000ffU;
            g_primary_input = (const unsigned char *)next;
#else
            next_primary_input();
#endif
            exhausted = 1;
        }
    } else {
        copy_bytes(g_end_source, (unsigned char *)g_source_text, 8);
        g_pass_flags = (signed char)g_pass_flags | PASS_INPUT_ENDED;
        exhausted = 0;
    }
    return exhausted;
}

int SHC_CDECL read_include(void)
{
    int slot = INCLUDES(include_level) - 1;
    char temp[CONVERTED_BYTES], *line;
    int i, ended, close_failed;
    const char *name;

#if !defined(_MSC_VER)
    line = NULL;
#endif
    if (g_effective_code == CODE_EUC || g_effective_code == CODE_SJIS) {
        line = fgets(g_source_text, PLAIN_BYTES, INCLUDES(input_streams)[slot]);
    } else if (g_effective_code == CODE_SJIS_AS_EUC ||
               g_effective_code == CODE_EUC_AS_SJIS) {
        line = fgets(temp, CONVERTED_BYTES, INCLUDES(input_streams)[slot]);
#if !defined(_MSC_VER)
        if (!line) {
            temp[0] = 0;
        }
#endif
        for (i = 0; i < SOURCE_LINE_LIMIT; i++) {
            if (!temp[i]) {
                break;
            }
            g_source_text[i] = temp[i];
        }
        g_source_text[i] = 0;
    }
    if (line) {
        if (!(signed char)g_source_node->mapped) {
            INCLUDES(include_lines)[slot]++;
            g_file_line = INCLUDES(include_lines)[slot];
        } else {
            g_file_line = g_source_node->map->line;
        }
        if (PENDING(path_pending) == 1) {
            for (i = 0;; i++) {
                g_diagnostic_path[i] = PENDING(next_path)[i];
                if (!g_diagnostic_path[i]) {
                    break;
                }
            }
            PENDING(path_pending) = 0;
        }
        ended = 0;
    } else {
        g_source_text[0] = 0;
        close_failed = close_source_stream(INCLUDES(input_streams)[slot]);
        if (close_failed) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        INCLUDES(include_level)--;
        slot--;
        PENDING(path_pending) = 0;
        step_source_node(NODE_PARENT);
        if (!(signed char)g_source_node->mapped) {
            g_file_line = g_parent_lines[INCLUDES(include_level)];
            if (!INCLUDES(include_level)) {
                copy_text_255((const char *)g_primary_input, g_diagnostic_path);
            } else {
                copy_text_255(INCLUDES(include_paths)[slot], g_diagnostic_path);
            }
        } else {
            g_file_line = g_source_node->map->line;
            name = g_source_node->map->path;
            if (name) {
                copy_text_255(name, g_diagnostic_path);
            } else if (!INCLUDES(include_level)) {
                copy_text_255((const char *)g_primary_input, g_diagnostic_path);
            } else {
                copy_text_255(INCLUDES(include_paths)[slot], g_diagnostic_path);
            }
        }
        ended = 1;
    }
    return ended;
}

void SHC_CDECL enter_include(void)
{
    int slot = INCLUDES(include_level);
    FILE *file;
    const char *path;

    copy_bytes(INCLUDES(include_next)->path,
               (unsigned char *)INCLUDES(include_paths)[slot],
               INCLUDES(include_next)->length + 1);
    INCLUDES(include_next) = INCLUDES(include_next)->next;
    file = open_source_stream(INCLUDES(include_paths)[slot]);
    if (!file) {
        report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
    }
    INCLUDES(input_streams)[slot] = file;
    if (!(signed char)g_source_node->mapped) {
        copy_text_255(INCLUDES(include_paths)[slot], PENDING(next_path));
        g_parent_lines[INCLUDES(include_level)] = g_file_line;
    } else {
        path = g_source_node->map->path;
        if (path) {
            copy_text_255(path, PENDING(next_path));
        } else {
            copy_text_255(INCLUDES(include_paths)[slot], PENDING(next_path));
        }
        g_parent_lines[INCLUDES(include_level)] = g_source_node->map->line;
    }
    PENDING(path_pending) = 1;
    INCLUDES(include_lines)[slot] = 0;
    INCLUDES(include_level)++;
    step_source_node(NODE_INCLUDE);
}

void SHC_CDECL unwind_includes(void)
{
    int slot, close_failed;
    const char *path;
    UNUSED_LOCAL(int idle);

    while (g_include_level > g_statement_level) {
        slot = g_include_level - 1;
        close_failed = close_source_stream(INCLUDES(input_streams)[slot]);
        if (close_failed) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        g_include_level--;
        slot--;
        step_source_node(NODE_PARENT);
        if (!(signed char)g_source_node->mapped) {
            g_file_line = g_parent_lines[g_include_level];
            if (!g_include_level) {
                copy_text_255((const char *)g_primary_input, g_diagnostic_path);
            } else {
                copy_text_255(INCLUDES(include_paths)[slot], g_diagnostic_path);
            }
        } else {
            g_file_line = g_source_node->map->line;
            path = g_source_node->map->path;
            if (path) {
                copy_text_255(path, g_diagnostic_path);
            } else if (!g_include_level) {
                copy_text_255((const char *)g_primary_input, g_diagnostic_path);
            } else {
                copy_text_255(INCLUDES(include_paths)[slot], g_diagnostic_path);
            }
        }
    }
}
