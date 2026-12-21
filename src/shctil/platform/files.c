// Read and write a stream's bytes, read its lines, and read the driver's
// response file.
#include "shctil_io.h"

int SHC_CDECL write_cmn_bytes(shc_file *fp, const void *buf, int len)
{
    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (len > 0) {
        return stock_fwrite(buf, len, 1, fp) != 0 ? len : -1;
    }
    return -1;
}

int SHC_CDECL read_cmn_bytes(shc_file *fp, void *buf, unsigned int size)
{
    int ret;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if ((int)size > 0) {
        ret = stock_fread(buf, 1, (int)size, fp);
        if (ret != 0) {
            return ret;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return (fp->flag & SHC_IOERR) ? -1 : 0;
        }
        // VC4.1, R10 to R03, builds the original only with a return of -1 here
        // too. With the last one shared, VC4.1 makes the function 7 bytes
        // shorter. VC6 takes either.
        return -1;
    }
    return -1;
}

// Ctrl-Z, the DOS end-of-file mark.
#define SHCTIL_CTRL_Z 0x1a

int SHC_CDECL read_text_line(char *buf, int size, shc_file *fp)
{
    int len;
    char *last;

    if (buf == 0 || fp == 0) {
        return -1;
    }
    if (size > 0) {
        if (stock_fgets(buf, size, fp) != 0) {
            for (len = 0; buf[len] != '\0'; len++) {
            }
#if !defined(_MSC_VER)
            // The original goes on to read buf[-1].
            if (len == 0) {
                return 0;
            }
#endif
            // VC6, R04 to R13, builds the original only with last. It computes
            // last into ECX, and makes every store below but one through ECX.
            // Without last, VC6 addresses each byte as [EAX+ESI-1]. VC4.1
            // takes either.
            last = &buf[len - 1];
            if (*last == '\n') {
                // R01 has R26's read_text_line: no CR or Ctrl-Z test.
                if (SHC_RELEASE >= 5103 && len >= 2 && buf[len - 2] == '\r') {
                    buf[len - 2] = '\n';
                    *last = '\0';
                    len--;
                }
                return len;
            }
            if ((fp->flag & SHC_IOEOF) == 0) {
                return -2;
            }
            if (len > 0) {
                if (SHC_RELEASE >= 5103 && *last == SHCTIL_CTRL_Z) {
                    // last points at this byte. VC6, R04 to R13, builds the
                    // original only with the NUL stored through buf. Through
                    // last, VC6 addresses that store with ECX, where the
                    // original has ESI. The newline's store builds the same
                    // either way. So does each store in R03, which VC4.1
                    // builds.
                    if (len == 1) {
                        buf[len - 1] = '\0';
                        len--;
                    } else {
                        *last = '\n';
                    }
                    return len;
                }
                if (len < size) {
                    buf[len] = '\n';
                    len++;
                    buf[len] = '\0';
                    return len;
                }
                return -2;
            }
            return 0;
        }
        if ((fp->flag & SHC_IOEOF) != 0) {
            return 0;
        }
        return -1;
    }
    return -1;
}

// The sizes read_response_argv_file gives fgets for the count line and for
// each argument line. Before R31, the count line is read into the
// arguments' buffer.
//
// fgets stores at most the size it is given, its NUL included. The extra
// byte in each buffer only reproduces the original's stack frame. Without
// it, VC4.1 makes the frame 8 bytes smaller in R31 and R32 and 4 bytes
// smaller in the other releases. VC6 makes it 4 bytes smaller in R04
// and builds R08 to R13 either way.
#if SHC_RELEASE >= 5108
#define SHCTIL_COUNT_READ_SIZE 251
#define SHCTIL_ARG_READ_SIZE 4098
#define SHCTIL_COUNT_LINE count_line
#elif SHC_RELEASE >= 5101
#define SHCTIL_COUNT_READ_SIZE 251
#define SHCTIL_ARG_READ_SIZE 4096
#define SHCTIL_COUNT_LINE count_line
#elif SHC_RELEASE >= 5031
#define SHCTIL_COUNT_READ_SIZE 128
#define SHCTIL_ARG_READ_SIZE 256
#define SHCTIL_COUNT_LINE count_line
#else
#define SHCTIL_COUNT_READ_SIZE 128
#define SHCTIL_ARG_READ_SIZE 128
#define SHCTIL_COUNT_LINE line
#endif

int SHC_CDECL read_response_argv_file(char ***argv_inout, int *argc_out)
{
    shc_file *fp;
    char **argv;
    short count;
    short len;
    char line[SHCTIL_ARG_READ_SIZE + 1];
#if SHC_RELEASE >= 5031
    char count_line[SHCTIL_COUNT_READ_SIZE + 1];
#endif

    fp = stock_fopen((*argv_inout)[1], g_str_mode_r);
    if (fp == 0) {
        return SHC_MSG_OPEN_FAILED;
    }
    if (stock_fgets(SHCTIL_COUNT_LINE, SHCTIL_COUNT_READ_SIZE, fp) == 0) {
#if !defined(_MSC_VER)
        stock_fclose(fp);
#endif
        return SHC_MSG_READ_FAILED;
    }
    count = (short)stock_atoi(SHCTIL_COUNT_LINE);
    argv = (char **)stock_malloc((count + 1) * (int)sizeof(char *));
    if (argv == 0) {
#if !defined(_MSC_VER)
        stock_fclose(fp);
#endif
        return SHC_MSG_MEMORY_OVERFLOW;
    }
    count = 0;
    while (stock_fgets(line, SHCTIL_ARG_READ_SIZE, fp) != 0) {
        len = (short)strlen(line);
        argv[count] = (char *)stock_malloc(len + 1);
        if (argv[count] == 0) {
#if !defined(_MSC_VER)
            while (count > 0) {
                stock_free(argv[--count]);
            }
            stock_free(argv);
            stock_fclose(fp);
#endif
            return SHC_MSG_MEMORY_OVERFLOW;
        }
        line[len - 1] = '\0';
        strcpy(argv[count], line);
        count++;
    }
    argv[count] = 0;
    *argv_inout = argv;
#if defined(_MSC_VER)
    // The original stores only the low 16 bits of *argc_out. Its high half
    // keeps what the caller left there.
    *(short *)argc_out = count;
#else
    *argc_out = count;
    stock_fclose(fp);
#endif
    return 0;
}
