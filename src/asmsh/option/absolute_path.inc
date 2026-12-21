// The body of expand_path and absolute_path, which the originals hold twice.
// Its includer defines three macros:
//   ABSOLUTE_FUNCTION names the function.
//   ABSOLUTE_DONE     is what it returns once out has the path.
//   ABSOLUTE_FAILED   is what it returns for an empty path, or a directory
//                     that can't be read.

// The bytes a directory's path is read into.
#define DIRECTORY_BYTES 261

// Copy the directory at cursor to long_cursor, and end it with a backslash if
// it doesn't end with one. The second byte of a Shift JIS character is never
// that backslash. long_cursor is left where the next byte goes.
#define COPY_DIRECTORY()                                                       \
    do {                                                                       \
        slash = 0;                                                             \
        for (;;) {                                                             \
            value = (*long_cursor = *cursor) & 0xff;                           \
            if (!value) {                                                      \
                if (!slash) {                                                  \
                    *long_cursor++ = '\\';                                     \
                }                                                              \
                break;                                                         \
            } else if (SJIS_LEAD(value)) {                                     \
                *++long_cursor = *++cursor;                                    \
                slash = 0;                                                     \
            } else if (value == '\\') {                                        \
                slash = 1;                                                     \
            } else {                                                           \
                slash = 0;                                                     \
            }                                                                  \
            long_cursor++;                                                     \
            cursor++;                                                          \
        }                                                                      \
    } while (0)

int SHC_CDECL ABSOLUTE_FUNCTION(const char *path, char *out)
{
    char long_path[512], current[DIRECTORY_BYTES];
    int value;
    short which_drive;
    char *long_cursor;
    int slash;
    char *last_part;
    char *cursor;

    if (!*path) {
        return ABSOLUTE_FAILED;
    }
    long_cursor = long_path;
    cursor = current;
    if (path[1] == ':') {
        if (path[2] == '\\') {
            while ((*long_cursor++ = *path++) != 0) {
            }
        } else {
            // Drive A is 1.
            which_drive = (short)toupper(*path) - '@';
            if (!stock_getdcwd(which_drive, current, DIRECTORY_BYTES)) {
                return ABSOLUTE_FAILED;
            }
            COPY_DIRECTORY();
            path += 2;
            while ((*long_cursor++ = *path++) != 0) {
            }
        }
    } else {
        if (!stock_getcwd(current, DIRECTORY_BYTES)) {
            return ABSOLUTE_FAILED;
        }
        if (*path == '\\') {
            *long_cursor++ = current[0];
            *long_cursor++ = current[1];
            while ((*long_cursor++ = *path++) != 0) {
            }
        } else {
            COPY_DIRECTORY();
            while ((*long_cursor++ = *path++) != 0) {
            }
        }
    }
    long_cursor = long_path;
    // last_part starts in long_path, past the drive, where out should be. So
    // a "..\" before the first backslash copied writes there.
    last_part = long_cursor + 2;
    for (;;) {
        if (!(*out = *long_cursor)) {
            break;
        }
        if (*long_cursor == '\\' && long_cursor[1] == '.') {
            if (long_cursor[2] == '\\') {
                long_cursor += 2;
            } else if (long_cursor[2] == '.' && long_cursor[3] == '\\') {
                out = last_part;
                long_cursor += 3;
            } else {
                long_cursor++;
                out++;
            }
        } else {
            value = *long_cursor & 0xff;
            if (SJIS_LEAD(value)) {
                long_cursor++;
                if (!(*++out = *long_cursor)) {
                    break;
                }
            } else if (value == '\\') {
                last_part = out;
            }
            long_cursor++;
            out++;
        }
    }
    return ABSOLUTE_DONE;
}

#undef COPY_DIRECTORY
#undef DIRECTORY_BYTES
#undef ABSOLUTE_FUNCTION
#undef ABSOLUTE_DONE
#undef ABSOLUTE_FAILED
