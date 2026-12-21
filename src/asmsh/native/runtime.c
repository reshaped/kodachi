// The native build's C runtime: the stock_ calls of the original's runtime,
// made of the host's stdio and POSIX calls.
#define _POSIX_C_SOURCE 200809L
#include "asmsh_crt.h"
#include "shc_dos_drive.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#undef fopen
#undef fclose
#undef remove

// The text files open for writing, each with a copy of its host path.
#define TEXT_FILES FOPEN_MAX
static struct {
    FILE *stream;
    char *path;
} written[TEXT_FILES];

// Rewrite the file at path with each LF as CR LF, as the original's
// runtime writes a text stream. A file that can't be read back, or held,
// stays as it is.
static void write_line_ends(const char *path)
{
    FILE *file;
    long size, i;
    char *text;

    file = fopen(path, "rb");
    if (!file) {
        return;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    rewind(file);
    text = malloc(size > 0 ? (size_t)size : 1);
    if (!text || size < 0 ||
        fread(text, 1, (size_t)size, file) != (size_t)size) {
        size = -1;
    }
    fclose(file);
    file = size < 0 ? NULL : fopen(path, "wb");
    if (file) {
        for (i = 0; i < size; ++i) {
            if (text[i] == '\n') {
                fputc('\r', file);
            }
            fputc(text[i], file);
        }
        fclose(file);
    }
    free(text);
}

FILE *SHC_CDECL stock_fopen(const char *name, const char *mode)
{
    char path[PATH_MAX];
    FILE *file, *text;
    int c, next, i;

    if (shc_host_path(name, path)) {
        return NULL;
    }
    if (strchr(mode, 'b')) {
        return fopen(path, mode);
    }
    if (mode[0] == 'r') {
        file = fopen(path, "rb");
        text = file ? tmpfile() : NULL;
        if (!text) {
            if (file) {
                fclose(file);
            }
            return NULL;
        }
        // A CR before an LF goes, and a Ctrl-Z ends the text.
        for (c = fgetc(file); c != EOF && c != 0x1a; c = next) {
            next = fgetc(file);
            if (c != '\r' || next != '\n') {
                fputc(c, text);
            }
        }
        fclose(file);
        rewind(text);
        return text;
    }
    file = fopen(path, mode);
    for (i = 0; file && i < TEXT_FILES; ++i) {
        if (!written[i].stream) {
            written[i].path = malloc(strlen(path) + 1);
            if (written[i].path) {
                strcpy(written[i].path, path);
                written[i].stream = file;
            }
            break;
        }
    }
    return file;
}

int SHC_CDECL stock_fclose(FILE *stream)
{
    int i, status;

    status = fclose(stream);
    for (i = 0; i < TEXT_FILES; ++i) {
        if (written[i].stream == stream) {
            write_line_ends(written[i].path);
            free(written[i].path);
            written[i].stream = NULL;
            break;
        }
    }
    return status;
}

int SHC_CDECL stock_remove(const char *name)
{
    char path[PATH_MAX];

    return shc_host_path(name, path) ? -1 : remove(path);
}

void SHC_CDECL stock_exit(int status)
{
    int i;

    for (i = 0; i < TEXT_FILES; ++i) {
        if (written[i].stream) {
            stock_fclose(written[i].stream);
        }
    }
    exit(status);
}

// VC4.0's classes of the C locale, for -128 to 255. A byte from 0x80 up
// has none, read either way.
#define CLASS(c)                                                               \
    ((c) < 0 || (c) > 0x7f        ? 0                                          \
     : (c) >= 'A' && (c) <= 'F'   ? CTYPE_UPPER | CTYPE_HEX                    \
     : (c) >= 'A' && (c) <= 'Z'   ? CTYPE_UPPER                                \
     : (c) >= 'a' && (c) <= 'f'   ? CTYPE_LOWER | CTYPE_HEX                    \
     : (c) >= 'a' && (c) <= 'z'   ? CTYPE_LOWER                                \
     : (c) >= '0' && (c) <= '9'   ? CTYPE_DIGIT | CTYPE_HEX                    \
     : (c) == ' '                 ? CTYPE_SPACE | CTYPE_BLANK                  \
     : (c) >= '\t' && (c) <= '\r' ? CTYPE_SPACE | CTYPE_CONTROL                \
     : (c) < ' ' || (c) == 0x7f   ? CTYPE_CONTROL                              \
                                  : CTYPE_PUNCT)
#define OCTET(i)                                                               \
    CLASS(i), CLASS((i) + 1), CLASS((i) + 2), CLASS((i) + 3), CLASS((i) + 4),  \
        CLASS((i) + 5), CLASS((i) + 6), CLASS((i) + 7)
#define BLOCK(i) OCTET(i), OCTET((i) + 8), OCTET((i) + 16), OCTET((i) + 24)
static const unsigned short classes[384] = {
    BLOCK(-128), BLOCK(-96), BLOCK(-64), BLOCK(-32), BLOCK(0),   BLOCK(32),
    BLOCK(64),   BLOCK(96),  BLOCK(128), BLOCK(160), BLOCK(192), BLOCK(224)};
#undef BLOCK
#undef OCTET
#undef CLASS

const unsigned short *stock_pctype = classes + 128;
int stock_mb_cur_max = 1;

int SHC_CDECL stock_isctype(int ch, int mask)
{
    return stock_pctype[ch] & mask;
}

int SHC_CDECL stock_tolower(int ch)
{
    return ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch;
}

char *SHC_CDECL stock_getcwd(char *out, int capacity)
{
    return shc_dos_getcwd(out, capacity);
}

char *SHC_CDECL stock_getdcwd(int drive, char *out, int capacity)
{
    return shc_dos_getdcwd(drive, out, capacity);
}

int SHC_CDECL stock_access(const char *name, int mode)
{
    char path[PATH_MAX];

    return shc_host_path(name, path) ? -1 : access(path, mode);
}

int SHC_CDECL stock_mkdir(const char *name)
{
    char path[PATH_MAX];

    return shc_host_path(name, path) ? -1 : mkdir(path, 0777);
}

unsigned long SHC_CDECL stock_process_id(void)
{
    return (unsigned long)getpid();
}
