// The commands read: the command line and its options, each subcommand line
// from the console or a SUBCOMMAND file, its command, and its continuations.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// -WS= and /WS= are WS_SWITCH_LENGTH characters. LNK, a space and the
// switch come before the path, at WS_PATH_POS in the command buffer.
#define WS_SWITCH_LENGTH 4
#define WS_PATH_POS 8
// The command line starts with LNK, whose PROGRAM_NAME_LENGTH bytes the
// comma pass skips.
#define PROGRAM_NAME_LENGTH 3

// Abandon the link with LNK_COMMAND_ABORT. The originals then exit, so they
// leave the argument table. The native tests run on, so their build frees
// it.
#if defined(_MSC_VER)
#define abort_commands() LNK_COMMAND_ABORT
#else
static int abort_commands(void)
{
    release_command_arguments();
    return LNK_COMMAND_ABORT;
}
#endif

int SHC_CDECL run_link_commands(void)
{
    char name[4] = {'L', 'N', 'K', 0};
    int offset;
    int id, i, status;
    int ws = 0;

    g_file_count = 0;
    g_current_command = -1;
    g_previous_command = -1;
    g_argument_capacity = 0;
    g_rom_pair_count = 0;
    if (!g_interactive) {
        if (g_link_argc == 2) {
            ws = detect_ws_mode();
        }
        id = resize_table(LNK_INVOCATION_TABLE, 1);
        g_invocations = g_invocation_table;
        g_invocations[id] = store_string(name);
        // The terminator before each argument becomes a space. LNK and its
        // arguments then read as one line where each argument's string starts
        // right after that space. resize_table starts a g_string_table
        // reservation further on rather than let it cross a 64 KiB bank's end.
        // The copy below then puts the bytes skipped in the line, or stops at a
        // zero among them.
        for (i = 1; g_link_argc > i; ++i) {
            offset = g_tables[LNK_STRING_TABLE].count - 1;
            g_names[offset] = ' ';
            store_string(g_link_argv[i]);
        }
        // The command buffers take COMMAND_LIMIT bytes of the command line.
        // The copy drops the rest without a message.
        i = 0;
        offset = g_invocations[id];
        for (; g_names[offset] && i != COMMAND_LIMIT; ++i, ++offset) {
            g_command_buffer[i] = g_names[offset];
            g_command_text[i] = g_names[offset] >= 'a' && g_names[offset] <= 'z'
                                    ? g_names[offset] - 32
                                    : g_names[offset];
        }
        g_command_buffer[i] = 0;
        g_command_text[i] = 0;
        if (g_link_argc == 2 && ws == 1) {
            if (apply_ws_option()) {
                return abort_commands();
            }
        } else {
            // A blank between the files before the first option becomes a
            // comma. A blank beside a comma, or before an option, stays.
            // Blanks in a '(' member list stay, up to its ')' or a tab.
            for (i = PROGRAM_NAME_LENGTH; g_command_buffer[i]; ++i) {
#if SHC_VC4
                // R10 reads the byte once, into c, for the separator tests.
                // Its list scan tests for the end after each step. VC4.1 gives
                // R10's code only from this shape.
                char c = g_command_buffer[i];

                if (c == '-' || c == '/') {
                    break;
                }
                if (i != PROGRAM_NAME_LENGTH &&
                    (c == '(' || c == ' ' || c == '\t')) {
                    if (c == '(') {
                        if (g_command_buffer[i]) {
                            do {
                                if (g_command_buffer[i] == '\t' ||
                                    g_command_buffer[i] == ')') {
                                    break;
                                }
                                ++i;
                            } while (g_command_buffer[i]);
                        }
#else
                if (g_command_buffer[i] == '-' || g_command_buffer[i] == '/') {
                    break;
                }
                if (i != PROGRAM_NAME_LENGTH &&
                    (g_command_buffer[i] == '(' || g_command_buffer[i] == ' ' ||
                     g_command_buffer[i] == '\t')) {
                    if (g_command_buffer[i] == '(') {
                        while (g_command_buffer[i] &&
                               g_command_buffer[i] != '\t' &&
                               g_command_buffer[i] != ')') {
                            ++i;
                        }
#endif
#if !defined(_MSC_VER)
                        // A list with no ')' or tab runs to the terminator.
                        // The originals step past it and test the next byte.
                        // The native build stops at the terminator.
                        if (!g_command_buffer[i]) {
                            break;
                        }
#endif
                    } else {
                        char next = g_command_buffer[i + 1];

                        if (next != '-' && next != '/' && next != ',' &&
                            g_command_buffer[i - 1] != ',') {
                            g_command_buffer[i] = ',';
                            g_command_text[i] = ',';
                        }
                    }
                }
            }
            if (g_link_argc > 1) {
                if (!parse_link_options()) {
                    if (!g_subcommand_seen && g_input_seen) {
                        return finish_command() == -1 ? abort_commands()
                                                      : LNK_COMMAND_EXIT;
                    }
                } else {
                    return abort_commands();
                }
            }
        }
    }
    g_interactive = 1;
    for (;;) {
        if (g_subcommand_seen != 1 || g_echo != LNK_OPTION_OFF) {
            stock_printf(g_command_prompt);
        }
        switch (read_command_line()) {
        case 0:
            break;
        case LNK_REJECTED:
        case LNK_COMMENT_LINE:
            continue;
        default:
            return abort_commands();
        }
        if (!g_command_text[g_command_pos]) {
            continue;
        }
        status = parse_subcommand();
        if (status) {
            if (status == LNK_REJECTED) {
                continue;
            }
            return abort_commands();
        }
        switch (g_commands[g_current_command].apply()) {
        case LNK_COMMAND_END:
            return LNK_COMMAND_END;
        case LNK_COMMAND_EXIT:
            return LNK_COMMAND_EXIT;
        case LNK_COMMAND_ABORT:
        case -1:
            return abort_commands();
        }
    }
}

int SHC_CDECL parse_link_options(void)
{
    const lnk_syntax *syntax;
    int deferred = 0;

    g_command_pos = PROGRAM_NAME_LENGTH;
    if (g_command_buffer[g_command_pos]) {
        while (g_command_buffer[g_command_pos] == ' ' ||
               g_command_buffer[g_command_pos] == '\t') {
            ++g_command_pos;
        }
        if (g_command_buffer[g_command_pos] != '/' &&
            g_command_buffer[g_command_pos] != '-') {
            g_current_command = LNK_COMMAND_INPUT;
            syntax = g_commands[g_current_command].syntax;
            if (parse_command_arguments(LNK_LAST_OPTION, syntax)) {
                return -1;
            }
            if (parse_inputs()) {
                return -1;
            }
        }
        for (;;) {
            while (g_command_buffer[g_command_pos] == ' ' ||
                   g_command_buffer[g_command_pos] == '\t') {
                ++g_command_pos;
            }
            if (g_command_text[g_command_pos] == '/' ||
                g_command_text[g_command_pos] == '-') {
                ++g_command_pos;
                while (g_command_buffer[g_command_pos] == ' ' ||
                       g_command_buffer[g_command_pos] == '\t') {
                    ++g_command_pos;
                }
                if (!g_command_buffer[g_command_pos]) {
                    report_error(LNK_ILLEGAL_PARAMETER, 0, 0, 0);
                    return -1;
                }
            } else if (!g_command_buffer[g_command_pos]) {
                break;
            }
            if (lookup_command(LNK_LAST_OPTION)) {
                return -1;
            }
            if (check_command_order()) {
                return -1;
            }
            syntax = g_commands[g_current_command].syntax;
            if (parse_command_arguments(LNK_LAST_OPTION, syntax)) {
                return -1;
            }
            if (g_current_command == LNK_COMMAND_SUBCOMMAND) {
                if (deferred == 1) {
                    report_error(LNK_DUPLICATE_OPTION,
                                 g_commands[LNK_COMMAND_SUBCOMMAND].name, 0, 0);
                }
                deferred = 1;
                g_subcommand_id = g_arguments[0].value;
            } else {
                if (g_commands[g_current_command].apply()) {
                    return -1;
                }
            }
        }
        if (g_input_count) {
            process_inputs(0, g_input_count);
            g_saved_edit_count = g_edit_count;
            g_delete_seen = 0;
            g_rename_seen = 0;
            g_input_seen = 1;
        }
        if (deferred) {
            g_arguments[0].value = g_subcommand_id;
            if (g_commands[LNK_COMMAND_SUBCOMMAND].apply()) {
                return -1;
            }
        }
    }
    return 0;
}

int SHC_CDECL parse_subcommand(void)
{
    int status, i, start;
    const lnk_syntax *syntax;

    while (g_command_buffer[g_command_pos] == ' ' ||
           g_command_buffer[g_command_pos] == '\t') {
        ++g_command_pos;
    }
    start = g_command_pos;
    if (!lookup_command(LNK_LAST_SUBCOMMAND)) {
        g_subcommand_lines = g_subcommand_table;
        g_subcommand_lines[g_subcommand_count - 1].kind = g_current_command;
        g_subcommand_lines[g_subcommand_count - 1].continuation = 0;
        status = check_command_order();
        if (!status) {
            if (g_directory_seen == 1 &&
                (g_current_command == LNK_COMMAND_OUTPUT ||
                 g_current_command == LNK_COMMAND_LIBRARY ||
                 g_current_command == LNK_COMMAND_PRINT ||
                 g_current_command == LNK_COMMAND_CPU ||
                 g_current_command == LNK_COMMAND_SUBCOMMAND ||
                 g_current_command == LNK_COMMAND_INPUT ||
                 g_current_command == LNK_COMMAND_EXCHANGE)) {
                expand_directories(g_command_buffer, 1, 0);
                for (i = 0; g_command_buffer[i]; ++i) {
                    g_command_text[i] =
                        g_command_buffer[i] >= 'a' && g_command_buffer[i] <= 'z'
                            ? g_command_buffer[i] - 32
                            : g_command_buffer[i];
                }
                g_command_text[i] = 0;
            }
            // INPUT is the only command whose name starts with I.
            if (g_command_text[start] == 'I') {
                while (g_command_text[start] != ' ' &&
                       g_command_text[start] != '\t' &&
                       g_command_text[start] != '\n' && g_command_text[start]) {
                    ++start;
                }
                if (g_ws_mode == 1) {
                    separate_quoted_arguments(g_command_text + start);
                    separate_quoted_arguments(g_command_buffer + start);
                } else {
                    separate_arguments(g_command_text + start);
                    separate_arguments(g_command_buffer + start);
                }
            }
            if (g_ws_mode == 1) {
                syntax = g_ws_commands[g_current_command].syntax;
            } else {
                syntax = g_commands[g_current_command].syntax;
            }
            status = parse_command_arguments(LNK_LAST_SUBCOMMAND, syntax);
            switch (status) {
            case -1:
                return -1;
            case LNK_REJECTED:
                return LNK_REJECTED;
            default:
                return 0;
            }
        }
        if (status == -1) {
            return -1;
        }
    }
    return LNK_REJECTED;
}

int SHC_CDECL lookup_command(int limit)
{
    int j, i, start;
    const lnk_command *command;

    start = g_command_pos;
    for (i = 0; i <= limit; i++) {
        command = &g_commands[i];
        j = 0;
        while (is_word_start(g_command_text + g_command_pos)) {
            if (g_command_text[g_command_pos] != command->prefix[j]) {
                break;
            }
            j++;
            g_command_pos++;
        }
        if (command->prefix[j]) {
            g_command_pos = start;
            continue;
        }
        if (!is_word_start(g_command_text + g_command_pos)) {
            if (limit == LNK_LAST_SUBCOMMAND &&
                (g_command_text[g_command_pos] == '=' ||
                 g_command_text[g_command_pos] == '/' ||
                 g_command_text[g_command_pos] == '-')) {
                break;
            }
            g_previous_command = g_current_command;
            g_current_command = i;
            return 0;
        }
        while (is_word_start(g_command_text + g_command_pos)) {
            if (g_command_text[g_command_pos] != command->name[j]) {
                break;
            }
            j++;
            g_command_pos++;
        }
        if (!is_word_start(g_command_text + g_command_pos)) {
            if (limit == LNK_LAST_SUBCOMMAND &&
                (g_command_text[g_command_pos] == '=' ||
                 g_command_text[g_command_pos] == '/' ||
                 g_command_text[g_command_pos] == '-')) {
                break;
            }
            g_previous_command = g_current_command;
            g_current_command = i;
            return 0;
        }
        g_command_pos = start;
    }
    report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
    return LNK_REJECTED;
}

int SHC_CDECL check_command_order(void)
{
    // RENAME and DELETE edit the modules that the next INPUT or EXCHANGE
    // reads. Only those four commands or ABORT may follow them.
    if ((g_previous_command == LNK_COMMAND_RENAME ||
         g_previous_command == LNK_COMMAND_DELETE) &&
        g_current_command != LNK_COMMAND_INPUT &&
        g_current_command != LNK_COMMAND_EXCHANGE &&
        g_current_command != LNK_COMMAND_RENAME &&
        g_current_command != LNK_COMMAND_DELETE &&
        g_current_command != LNK_COMMAND_ABORT) {
        g_current_command = g_previous_command;
        report_error(LNK_ILLEGAL_SEQUENCE, 0, 0, 0);
        return LNK_REJECTED;
    }
    // START, ROM and FSYMBOL each repeat the FORM=R check in a case of its
    // own. VC4.1 gives each its own jump target, as in R10, and VC5.0 folds
    // them together, as in R26.
    switch (g_current_command) {
    case LNK_COMMAND_START:
        if (g_form == LNK_FORM_RELOCATABLE) {
            report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
            return LNK_REJECTED;
        }
        break;
    case LNK_COMMAND_ROM:
        if (g_form == LNK_FORM_RELOCATABLE) {
            report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
            return LNK_REJECTED;
        }
        break;
    case LNK_COMMAND_EXCLUDE:
    case LNK_COMMAND_NOEXCLUDE:
        if (g_module_count) {
            report_error(LNK_ILLEGAL_SEQUENCE, 0, 0, 0);
            return LNK_REJECTED;
        }
        if (g_form == LNK_FORM_RELOCATABLE) {
            report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
            return LNK_REJECTED;
        }
        break;
    case LNK_COMMAND_FSYMBOL:
        if (g_form == LNK_FORM_RELOCATABLE) {
            report_error(LNK_ILLEGAL_SUBCOMMAND, 0, 0, 0);
            return LNK_REJECTED;
        }
        break;
    case LNK_COMMAND_END:
    case LNK_COMMAND_EXIT:
        if (!g_input_seen) {
            report_error(LNK_ILLEGAL_PARAMETER, 0, 0, 0);
            return -1;
        }
        break;
    }
    return 0;
}

void SHC_CDECL separate_arguments(char *s)
{
    int i, n;

    i = 0;
    while (s[i] == ' ' || s[i] == '\t') {
        i++;
    }
    while (s[i] != ';' && s[i] && s[i] != '\n') {
        if (s[i] == '(' || s[i] == ' ' || s[i] == '\t') {
            if (s[i] == '(') {
                while (s[i] && s[i] != '\n' && s[i] != ';') {
                    if (s[i] == ')') {
                        i++;
                        break;
                    }
                    i++;
                }
            }
            n = 0;
            while (s[i] == ' ' || s[i] == '\t') {
                n++;
                i++;
            }
            if (s[i - n - 1] != ',' && s[i] != ',' && s[i] != '(' && s[i] &&
                s[i] != ';') {
                s[i - n] = ',';
            } else if (s[i] == ';') {
                break;
            } else if (s[i] == '(') {
                // The i++ below steps past the list's ')', or past a ';' or
                // terminator that ends it. The scan then goes on.
                while (s[i] && s[i] != '\n' && s[i] != ';' && s[i] != ')') {
                    i++;
                }
            }
        }
        i++;
    }
}

void SHC_CDECL separate_quoted_arguments(char *s)
{
    int i, n, quoted;

    quoted = 0;
    i = 0;
    while (s[i] == ' ' || s[i] == '\t') {
        i++;
    }
    while (s[i] != ';' && s[i] && s[i] != '\n') {
        if (s[i] == '"') {
            quoted = !quoted;
        }
        if (s[i] == '(' || s[i] == ' ' || s[i] == '\t') {
            if (s[i] == '(') {
                while (s[i] && s[i] != '\n' && s[i] != ';') {
                    if (s[i] == ')') {
                        i++;
                        break;
                    }
                    i++;
                }
            }
            if (!quoted) {
                n = 0;
                while (s[i] == ' ' || s[i] == '\t') {
                    n++;
                    i++;
                }
                // Both originals test for a quote in each branch. With one
                // test after them, the function is 9 bytes longer under VC4.1
                // and 32 shorter under VC5.0.
                if (s[i - n - 1] != ',' && s[i] != ',' && s[i] != '(' && s[i] &&
                    s[i] != ';') {
                    s[i - n] = ',';
                    if (s[i] == '"') {
                        i--;
                    }
                } else {
                    if (s[i] == ';') {
                        break;
                    } else if (s[i] == '(') {
                        while (s[i] && s[i] != '\n' && s[i] != ';' &&
                               s[i] != ')') {
                            i++;
                        }
                    }
                    if (s[i] == '"') {
                        i--;
                    }
                }
            }
        }
        i++;
    }
}

int SHC_CDECL detect_ws_mode(void)
{
    char prefix[10];
    int i, match;

    for (i = 0; g_link_argv[1][i] && i < WS_SWITCH_LENGTH; ++i) {
        prefix[i] = g_link_argv[1][i] >= 'a' && g_link_argv[1][i] <= 'z'
                        ? g_link_argv[1][i] - 32
                        : g_link_argv[1][i];
    }
    prefix[i] = 0;
    if (i < WS_SWITCH_LENGTH) {
        return 0;
    }
    match = 0;
    for (i = 0; i < 2; ++i) {
        if (!strncmp(prefix, g_ws_switches[i], WS_SWITCH_LENGTH)) {
            match = 1;
            g_ws_mode = 1;
            break;
        }
    }
    return match;
}

int SHC_CDECL apply_ws_option(void)
{
    g_command_pos = WS_PATH_POS;
    if (parse_command_arguments(LNK_WS_ARGUMENTS, g_ws_command.syntax)) {
        return -1;
    }
    g_subcommand_id = g_arguments[0].value;
    if (g_ws_command.apply()) {
        return -1;
    }
    return 0;
}

short SHC_CDECL invalid_basename(const char *path)
{
    const char *p = path;
    const char *base = path;
    char trail = 0;
    // VC4.1 builds R10's code only with c a short, compared in AX. An int c
    // makes it compare EAX, which takes 3 more bytes. VC5.0 builds R26's code
    // only with c an int. A short makes it compare AX.
#if SHC_VC4
    short c;
#else
    int c;
#endif

    // c takes the byte as a signed char, from -128 to 127. Neither Shift-JIS
    // lead-byte range can then match. Since trail stays 0, a backslash that is
    // a trail byte still starts the last component.
    for (; *p; ++p) {
        if (!trail) {
            c = (signed char)*p;
            if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xef)) {
                trail = 1;
            }
            if (*p == '\\' || *p == ':') {
                base = p + 1;
            }
        } else {
            trail = 0;
        }
    }
    while ((unsigned char)*base < 0x80) {
        if (*base == ' ' || *base == '-') {
            break;
        }
        // *base >= 0 always holds here, since the loop stops at any byte from
        // 0x80 up. Both originals test it, with TEST AL,AL and JL. VC4.1 and
        // VC5.0 drop the test where it isn't written.
        if ((*base >= 0 && *base < ' ') || *base == 0x7f) {
            return 0;
        }
        ++base;
    }
    return 1;
}

int SHC_CDECL continue_command(void)
{
    int status, i;
    lnk_subcommand_line *lines;

    g_continue_pos = g_command_pos;
    if (g_command_text[g_command_pos] == '&') {
        ++g_command_pos;
        if (end_of_command() && g_command_text[g_command_pos]) {
            g_command_pos = g_continue_pos;
            return 0;
        }
        do {
            stock_printf(g_continuation_prompt);
            status = read_command_line();
            if (!status && g_command_text[g_command_pos] == '&') {
                if (continue_command()) {
                    return -1;
                }
            }
        } while (status == LNK_COMMENT_LINE);
        g_continue_pos = g_command_pos;
        // Mark g_subcommand_table's last line. A failed read leaves its error's
        // message there, and a further continuation leaves the line it read.
        lines = g_subcommand_table;
        lines[g_subcommand_count - 1].kind = g_current_command;
        lines[g_subcommand_count - 1].continuation = 1;
        if (g_directory_seen == 1 &&
            (g_current_command == LNK_COMMAND_OUTPUT ||
             g_current_command == LNK_COMMAND_LIBRARY ||
             g_current_command == LNK_COMMAND_PRINT ||
             g_current_command == LNK_COMMAND_CPU ||
             g_current_command == LNK_COMMAND_SUBCOMMAND ||
             g_current_command == LNK_COMMAND_INPUT ||
             g_current_command == LNK_COMMAND_EXCHANGE)) {
            expand_directories(g_command_buffer, 0, 0);
            for (i = 0; g_command_buffer[i]; ++i) {
                g_command_text[i] =
                    g_command_buffer[i] >= 'a' && g_command_buffer[i] <= 'z'
                        ? g_command_buffer[i] - 32
                        : g_command_buffer[i];
            }
            g_command_text[i] = 0;
        }
        if (g_current_command == LNK_COMMAND_INPUT) {
            if (g_ws_mode == 1) {
                separate_quoted_arguments(g_command_text);
                separate_quoted_arguments(g_command_buffer);
            } else {
                separate_arguments(g_command_text);
                separate_arguments(g_command_buffer);
            }
        }
        return status;
    }
    return 0;
}

int SHC_CDECL end_of_command(void)
{
    while (g_command_buffer[g_command_pos] == ' ' ||
           g_command_buffer[g_command_pos] == '\t') {
        ++g_command_pos;
    }
    if ((g_command_text[g_command_pos - 1] == ' ' ||
         g_command_text[g_command_pos - 1] == '\t') &&
        g_command_text[g_command_pos] == ';') {
        return 0;
    }
    return LNK_REJECTED;
}
