// Each subcommand line, read from the console or a SUBCOMMAND file.
// read_command_line has a file of its own because VC4.1 builds R10's
// original here. Below reader.c's other functions, with the counts of names
// that build them, it stores a new line's kind at [EAX+ECX+4], with the table
// as the base. The original stores it at [ECX+EAX+4], with the line's byte
// offset as the base.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_io.h"
#include "lnk_listing.h"
#include "lnk_tables.h"

#define STREAM ((lnk_stream *)g_subcommand_file)
#define NEXT_CHAR()                                                            \
    (--STREAM->count >= 0 ? (int)*STREAM->ptr++ : stock_filbuf(STREAM))

// Append c to the line at next. Past each STRING_BLOCK bytes the line
// reserves another block, which can move g_string_table.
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
// Echo the line from start while a SUBCOMMAND file is read, unless NOECHO
// was given.
#define ECHO_LINE()                                                            \
    do {                                                                       \
        if (g_subcommand_seen == 1 && g_echo != LNK_OPTION_OFF) {              \
            stock_printf(g_line_format, g_names + start);                      \
        }                                                                      \
    } while (0)

int SHC_CDECL read_command_line(void)
{
    int start, next, line, i;
    int used, length;
#if SHC_VC5
    unsigned int offset;
    lnk_subcommand_line *entry;
#endif
    int eof = -1;
    char ch;

    next = start = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
    g_names = g_string_table;
    // flags & STREAM_EOF is 0 or STREAM_EOF, never eof's -1, so this test
    // never passes. The loop below closes the file at its end. VC4.1 builds
    // R10's code with the -1 in eof. From a literal -1, it swaps EAX and ECX
    // in the loop that copies the line to g_command_buffer.
    if (g_subcommand_seen == 1 && (STREAM->flags & STREAM_EOF) == eof) {
        if (!stock_fclose(g_subcommand_file)) {
            g_subcommand_seen = 0;
            g_subcommand_file = stock_iob;
        } else {
            report_error(LNK_CANNOT_CLOSE, g_names + g_subcommand_id, 0, 0);
            return -1;
        }
    }
    used = 0;
    length = 1;
    line = resize_table(LNK_SUBCOMMAND_TABLE, 1);
    g_subcommand_lines = g_subcommand_table;
#if SHC_VC5
    // R26's original stores kind at [EAX+ECX+4], with the line's byte offset
    // as the base and the table as the index. VC5.0 builds that through
    // offset. From the plain store, it swaps the base and the index.
    offset = line * sizeof(lnk_subcommand_line);
    g_subcommand_lines[line].text = start;
    entry = (lnk_subcommand_line *)((char *)g_subcommand_lines + offset);
    entry->kind = -1;
#else
    g_subcommand_lines[line].text = start;
    g_subcommand_lines[line].kind = -1;
#endif

    for (;;) {
        ch = (char)NEXT_CHAR();
        if (ch == -1) {
#if SHC_VC4
            // R10's original tests for a read error first, with its own copy
            // of the LNK_CANNOT_READ_COMMAND report below. VC4.1 builds both
            // copies from this test. From R26's single test, it builds one,
            // and the function is 75 bytes shorter.
            if (STREAM->flags & STREAM_ERROR) {
                SAVE_CHAR(0);
                report_error(LNK_CANNOT_READ_COMMAND, 0, 0, 0);
                return -1;
            }
            if (g_subcommand_seen == 1) {
#else
            if (!(STREAM->flags & STREAM_ERROR) && g_subcommand_seen == 1) {
#endif
                if (STREAM->flags & STREAM_EOF) {
                    // A last line without a newline is finished and returned.
                    // If the file ends where a line would start, standard input
                    // takes over. Its line then fills the g_subcommand_table
                    // line this call has made.
                    if (length != 1) {
                        if (used >= STRING_BLOCK) {
                            // This growth only makes room for the
                            // terminator.
#if SHC_VC5
                            // R26's original moves g_string_table into
                            // g_names through EAX. VC5.0 builds that through
                            // the volatile pointer. From the plain store, it
                            // moves the table through ECX.
                            char *volatile *names = &g_names;
                            char *table;

                            resize_table(LNK_STRING_TABLE, STRING_BLOCK);
                            table = g_string_table;
                            *names = table;
#else
                            resize_table(LNK_STRING_TABLE, STRING_BLOCK);
                            g_names = g_string_table;
#endif
                            used = 0;
                        }
                        g_names[next] = 0;
                        ++used;
                        ++next;
                        ECHO_LINE();
                        if (!stock_fclose(g_subcommand_file)) {
                            g_subcommand_seen = 0;
                            g_subcommand_file = stock_iob;
                            resize_table(LNK_STRING_TABLE, used - STRING_BLOCK);
                        } else {
                            report_error(LNK_CANNOT_CLOSE,
                                         g_names + g_subcommand_id, 0, 0);
                            return -1;
                        }
                        goto finish;
                    }
                    if (!stock_fclose(g_subcommand_file)) {
                        g_subcommand_seen = 0;
                        g_subcommand_file = stock_iob;
                    } else {
                        resize_table(LNK_SUBCOMMAND_TABLE, -1);
                        report_error(LNK_CANNOT_CLOSE,
                                     g_names + g_subcommand_id, 0, 0);
                        return -1;
                    }
                    continue;
                }
                SAVE_CHAR(0);
                report_error(LNK_CANNOT_READ, g_names + g_subcommand_id, 0, 0);
                return -1;
            }
            SAVE_CHAR(0);
            report_error(LNK_CANNOT_READ_COMMAND, 0, 0, 0);
            return -1;
        }
        if (ch == '\n') {
            break;
        }
        SAVE_CHAR(ch);
        ++length;
    }
    SAVE_CHAR(0);
    resize_table(LNK_STRING_TABLE, used - STRING_BLOCK);
    ECHO_LINE();

finish:
    i = 0;
    for (;;) {
        if (!g_names[start + i]) {
            length = 1;
            g_names[start] = 0;
            break;
        }
        if (g_names[start + i] == ';') {
            return LNK_COMMENT_LINE;
        }
        if (g_names[start + i] != ' ' && g_names[start + i] != '\t') {
            break;
        }
        ++i;
    }
    if (length > LINE_LIMIT) {
        report_error(LNK_SUBCOMMAND_TOO_LONG, 0, 0, 0);
        return LNK_REJECTED;
    }
    for (i = 0; i < length; ++i) {
        g_command_buffer[i] = g_names[start + i];
        g_command_text[i] =
            g_names[start + i] >= 'a' && g_names[start + i] <= 'z'
                ? g_names[start + i] - 32
                : g_names[start + i];
    }
    g_command_pos = 0;
    while (g_command_buffer[g_command_pos] == ' ' ||
           g_command_buffer[g_command_pos] == '\t') {
        ++g_command_pos;
    }
    return 0;
}
