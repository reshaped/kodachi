// The object writer, which buffers each stream it knows, and the removal of
// an output.
#include "asmsh_file.h"
#include "asmsh_pass.h"
#include "asmsh_sysrof.h"

short SHC_CDECL object_write(const unsigned char *bytes, int size, int count,
                             FILE *file)
{
    unsigned char *buffer, *dest;
    int stored;
    int *length, *stream_size;
    int i;

    (void)size;
    if (file == g_packet_stream) {
        buffer = g_stream_state.buffer[STREAM_PACKETS];
        length = &g_stream_state.length[STREAM_PACKETS];
        stream_size = &g_stream_state.size[STREAM_PACKETS];
        g_stream_state.dirty |= 1 << STREAM_PACKETS;
    } else if (file == g_line_stream) {
        buffer = g_stream_state.buffer[STREAM_LINES];
        length = &g_stream_state.length[STREAM_LINES];
        stream_size = &g_stream_state.size[STREAM_LINES];
        g_stream_state.dirty |= 1 << STREAM_LINES;
    } else if (file == g_object_file) {
        buffer = g_stream_state.buffer[STREAM_OBJECT];
        length = &g_stream_state.length[STREAM_OBJECT];
        stream_size = &g_stream_state.size[STREAM_OBJECT];
        g_stream_state.dirty |= 1 << STREAM_OBJECT;
    } else {
        return 0;
    }
    for (i = 0; count > i; i++) {
        if (*length >= STREAM_BUFFER_BYTES) {
            stored = (int)fwrite(buffer, 1, *length, file);
            if (stored != *length) {
                return 0;
            }
            *length = 0;
        }
        dest = buffer + *length;
        *dest = *bytes++;
        (*length)++;
        (*stream_size)++;
    }
    return (short)count;
}

short SHC_CDECL object_read(unsigned char *bytes, int size, int count,
                            FILE *file)
{
    unsigned char *buffer, *src;
    int fetched;
    int *length, *stream_size;
    int i;

    (void)size;
    if (file == g_packet_stream) {
        buffer = g_stream_state.buffer[STREAM_PACKETS];
        length = &g_stream_state.length[STREAM_PACKETS];
        stream_size = &g_stream_state.size[STREAM_PACKETS];
        g_stream_state.dirty &= ~(1 << STREAM_PACKETS);
    } else if (file == g_line_stream) {
        buffer = g_stream_state.buffer[STREAM_LINES];
        length = &g_stream_state.length[STREAM_LINES];
        stream_size = &g_stream_state.size[STREAM_LINES];
        g_stream_state.dirty &= ~(1 << STREAM_LINES);
    } else {
        return -1;
    }
    for (i = 0; i < count; i++) {
        if (*length == 0) {
            if (*stream_size >= STREAM_BUFFER_BYTES) {
                fetched = (int)fread(buffer, 1, STREAM_BUFFER_BYTES, file);
                if (fetched != STREAM_BUFFER_BYTES) {
                    return -1;
                }
                *length = STREAM_BUFFER_BYTES;
            } else if (*stream_size != 0) {
                fetched = (int)fread(buffer, 1, *stream_size, file);
                if (fetched != *stream_size) {
                    return -1;
                }
                *length = STREAM_BUFFER_BYTES;
            } else {
                return -1;
            }
        }
        src = buffer + STREAM_BUFFER_BYTES - *length;
        *bytes++ = *src;
        (*length)--;
        if (*stream_size == 0) {
            return -1;
        }
        (*stream_size)--;
    }
    return (short)count;
}

short SHC_CDECL object_close(FILE *file)
{
    unsigned char *buffer;
    int *length;
    char unflushed = 0;
    int result;

    if (file == g_packet_stream) {
        if (g_stream_state.dirty & 1 << STREAM_PACKETS) {
            unflushed = 1;
            buffer = g_stream_state.buffer[STREAM_PACKETS];
            length = &g_stream_state.length[STREAM_PACKETS];
            g_stream_state.dirty &= ~(1 << STREAM_PACKETS);
        }
    } else if (file == g_line_stream) {
        if (g_stream_state.dirty & 1 << STREAM_LINES) {
            unflushed = 1;
            buffer = g_stream_state.buffer[STREAM_LINES];
            length = &g_stream_state.length[STREAM_LINES];
            g_stream_state.dirty &= ~(1 << STREAM_LINES);
        }
    } else if (file == g_object_file) {
        if (g_stream_state.dirty & 1 << STREAM_OBJECT) {
            unflushed = 1;
            buffer = g_stream_state.buffer[STREAM_OBJECT];
            length = &g_stream_state.length[STREAM_OBJECT];
            g_stream_state.dirty &= ~(1 << STREAM_OBJECT);
        }
    } else {
        return -1;
    }
    if (unflushed == 1 && *length != 0) {
        result = (int)fwrite(buffer, 1, *length, file);
        if (result != *length) {
            return -1;
        }
        *length = 0;
    }
    result = fclose(file);
    return (short)result;
}

short SHC_CDECL remove_output_file(const char *path)
{
    short result;

    // R10's original stores remove's result before it returns it, which
    // VC4.0 at /Od does only for a local.
    result = (short)remove(path);
    return result;
}
