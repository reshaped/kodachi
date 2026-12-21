// The staged files: their names, beside the output or in HLNK_TMP's directory,
// and the copy that moves one staged in HLNK_TMP's directory into place.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_io.h"
#include "lnk_mangle.h"
#include "lnk_tables.h"

// A staged file's name holds five digits of the process ID. A longer ID
// gives its last five, and g_pid_format pads a shorter one. With LNK they
// make an eight-character base name.
#define PID_DIGITS 5

int SHC_CDECL temp_beside_output(const char *name, int id)
{
    int i, last, size, pos, start;

    g_names = g_string_table;
    last = 0;
    for (i = id; g_names[i]; ++i) {
        if (g_names[i] == '\\' || g_names[i] == ':') {
            last = i;
        }
    }
    start = pos = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
    g_names = g_string_table;
    i = id;
    size = 1;
    if (last) {
        while (i <= last) {
            g_names[pos++] = g_names[i++];
            ++size;
        }
    }
    for (i = 0; name[i]; ++i) {
        g_names[pos++] = name[i];
    }
    g_names[pos] = 0;
    resize_table(LNK_STRING_TABLE, size + i - STRING_BLOCK);
    return start;
}

int SHC_CDECL temp_in_directory(const char *dir, const char *name)
{
    int start, pos, size;

#if !defined(_MSC_VER)
    if (!*dir) {
        return store_string(name);
    }
#endif
    pos = resize_table(LNK_STRING_TABLE, STRING_BLOCK);
    g_names = g_string_table;
    start = pos;
    size = 1;
    while (*dir) {
        g_names[pos++] = *dir;
        ++dir;
        ++size;
    }
    // Both originals copy name in each branch. With one copy after the test,
    // VC4.1 and VC5.0 build one loop. The function is then 31 bytes shorter in
    // R10 and 16 in R26.
    if (g_names[pos - 1] != '\\') {
        ++size;
        g_names[pos++] = '\\';
        while (*name) {
            g_names[pos++] = *name;
            ++name;
            ++size;
        }
        g_names[pos] = 0;
    } else {
        while (*name) {
            g_names[pos++] = *name;
            ++name;
            ++size;
        }
        g_names[pos] = 0;
    }
    resize_table(LNK_STRING_TABLE, size - STRING_BLOCK);
    return start;
}

void SHC_CDECL copy_temp_file(lnk_stream *src, void *dest)
{
    for (;;) {
        char byte = (char)stock_fgetc(src);

        if (src->flags & STREAM_EOF) {
            break;
        }
        stock_fputc(byte, dest);
    }
}

void SHC_CDECL temp_basename(char *out, const char *extension)
{
    char digits[256];
    int pid, length;

    pid = stock_process_id();
    stock_sprintf(digits, g_length_format, pid);
    length = (int)strlen(digits);
    // R10's original formats and appends in each branch. With one strcat after
    // them, VC4.1 builds the sprintf call and the strcat once each. The
    // function is then 74 bytes shorter. VC5.0 builds R26's code from
    // either.
    if (length > PID_DIGITS) {
        stock_sprintf(out, g_suffix_format, digits + length - PID_DIGITS);
        strcat(out, extension);
    } else {
        stock_sprintf(out, g_pid_format, pid);
        strcat(out, extension);
    }
}
