// The statement's operands as a stream of bytes, for the macro processor's
// directives.
#include "asmsh_macro.h"

int SHC_CDECL operand_stream(int mode)
{
    int more, status, value;

    switch (mode) {
    case STREAM_RESET:
        g_stream_pending = 1;
        g_stream_length = 0;
        g_stream_status = READ_TOKEN;
        g_stream_delimiter = 0;
        g_stream_remaining = 0;
        g_stream_cursor = g_stream_data;
        g_stream_out = g_stream_data;
        return -1;
    case STREAM_PEEK:
        if (g_stream_pending == 1 && !g_stream_status) {
            if (g_stream_delimiter == ',') {
                operand_stream(STREAM_RESET);
            }
            g_stream_pending = 0;
            more = 1;
            // Read on past empty tokens that have no delimiter to add.
            do {
                g_stream_status =
                    read_statement_token(READ_OPERAND, &g_stream_text,
                                         &g_stream_length, &g_stream_delimiter);
                if (g_stream_status == READ_END) {
                    break;
                }
                g_stream_remaining = g_stream_length;
                while (g_stream_remaining--) {
                    *g_stream_out++ = *g_stream_text++;
                }
                g_stream_remaining = g_stream_length;
                if (g_stream_remaining) {
                    more = 0;
                }
                if (g_stream_delimiter == ';') {
                    g_stream_status = read_statement_token(
                        READ_SKIP, &g_stream_text, &g_stream_length,
                        &g_stream_delimiter);
                    if (g_stream_status == READ_END) {
                        break;
                    }
                } else if (g_stream_delimiter) {
                    *g_stream_out++ = g_stream_delimiter;
                    g_stream_remaining++;
                    more = 0;
                }
            } while (more);
        }
        if (g_stream_status == READ_END && g_stream_remaining <= 0) {
            return 0;
        }
        return *g_stream_cursor;
    case STREAM_NEXT:
        g_stream_cursor++;
        g_stream_remaining--;
        if (g_stream_remaining > 0) {
            value = *g_stream_cursor;
        } else {
            g_stream_pending = 1;
            value = operand_stream(STREAM_PEEK);
        }
        return value;
    case STREAM_BACK:
        g_stream_cursor--;
        g_stream_remaining++;
        if (g_stream_cursor < g_stream_data) {
            value = 0;
        } else {
            value = *g_stream_cursor;
        }
        return value;
    case STREAM_REST:
        SKIP_OPERAND_BLANKS();
        status = READ_TOKEN;
        if (g_stream_remaining <= 0) {
            if (g_stream_status != READ_END) {
                status =
                    read_statement_token(READ_REST, &g_stream_text,
                                         &g_stream_length, &g_stream_delimiter);
            }
        } else if (*g_stream_cursor == ';') {
            if (g_stream_status != READ_END) {
                read_statement_token(READ_SKIP, &g_stream_text,
                                     &g_stream_length, &g_stream_delimiter);
            }
        } else if (*g_stream_cursor == ',') {
            if (g_stream_status != READ_END) {
                read_statement_token(READ_SKIP, &g_stream_text,
                                     &g_stream_length, &g_stream_delimiter);
            }
            status = READ_EXTRA;
        } else {
            status = READ_EXTRA;
        }
        return status;
    case STREAM_STEP:
        g_stream_cursor++;
        g_stream_remaining--;
        if (g_stream_remaining > 0) {
            value = *g_stream_cursor;
        } else {
            g_stream_status = READ_END;
            g_stream_remaining = -1;
            value = 0;
        }
        return value;
    case STREAM_REWIND:
        // Nothing passes this mode. It takes the writer's condition, a
        // record, for the text to rewind.
        g_stream_cursor = (char *)g_iteration_writer->condition;
        g_stream_text = NULL;
        while (*g_stream_cursor) {
            g_stream_cursor++;
            g_stream_remaining--;
        }
        g_stream_cursor = (char *)g_iteration_writer->condition;
        return -1;
    }
#if !defined(_MSC_VER)
    // The originals return no value for any other mode.
    return 0;
#endif
}
