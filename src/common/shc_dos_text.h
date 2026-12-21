// DOS text input for the native tools. The bridges pass the address of
// the int flag field in the program's FILE. CNVS keeps the same bits in
// a local int and clears it when it rewinds the response file.
#ifndef SHC_DOS_TEXT_H
#define SHC_DOS_TEXT_H

#include <stdio.h>

#define SHC_DOS_EOF 0x10
#define SHC_DOS_ERROR 0x20
#define SHC_DOS_CTRL_Z 0x1a

// Return the host stream's indicators in the Microsoft CRT's bit positions.
// The bridges replace the flags after a seek or rewind. This clears a
// Ctrl-Z end of file even when the host still has bytes to read.
static int shc_dos_file_flags(FILE *stream)
{
    int flags;

    flags = 0;
    if (feof(stream)) {
        flags |= SHC_DOS_EOF;
    }
    if (ferror(stream)) {
        flags |= SHC_DOS_ERROR;
    }
    return flags;
}

// Return a byte as an int, or EOF on Ctrl-Z, physical EOF or error.
// Keep the flags between reads. Ctrl-Z sets SHC_DOS_EOF without
// setting the host's end-of-file indicator.
static int shc_dos_getc(FILE *stream, int *flags)
{
    int ch;
    int after_cr;

    if (*flags & SHC_DOS_EOF) {
        return EOF;
    }
    ch = fgetc(stream);
    if (ch == SHC_DOS_CTRL_Z) {
        *flags |= SHC_DOS_EOF;
        return EOF;
    }
    if (ch == '\r') {
        // Only LF belongs to this CR. Leave even Ctrl-Z for the next
        // read. A CR at physical EOF sets the flag and still returns CR.
        after_cr = fgetc(stream);
        if (after_cr == '\n') {
            ch = '\n';
        } else if (after_cr != EOF) {
            ungetc(after_cr, stream);
        }
    }
    *flags |= shc_dos_file_flags(stream);
    return ch;
}

// Capacity includes the terminating NUL. CR LF takes one byte of buf.
// A capacity of one returns an empty string without reading the stream.
// Return buf even for an unterminated last line. Return null for a
// nonpositive capacity, EOF before any byte, or a failed read.
static char *shc_dos_fgets(char *buf, int capacity, FILE *stream, int *flags)
{
    int used;
    int ch;

    if (capacity <= 0) {
        return 0;
    }
    used = 0;
    while (used < capacity - 1) {
        ch = shc_dos_getc(stream, flags);
        if (ch == EOF) {
            if (used == 0 || (*flags & SHC_DOS_ERROR)) {
                return 0;
            }
            break;
        }
        buf[used++] = (char)ch;
        if (ch == '\n') {
            break;
        }
    }
    buf[used] = '\0';
    return buf;
}

#endif // SHC_DOS_TEXT_H
