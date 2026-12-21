// The readers of an object's or a library's records, and of the entries they
// hold: a library's header, modules and symbols, and a module's imports and
// exports.
#include "lnk_crt.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_tables.h"

// MOVE_DOWN moves bytes from src down to dest, and the two may overlap. The
// entry readers use it to join an entry that two records split. The originals
// call memcpy. VC4.1 and VC5.0 compile it to a forward copy, which moves down
// safely. Other compilers promise no order, so they take memmove.
#if SHC_VC4 || SHC_VC5
#define MOVE_DOWN(dest, src, bytes) memcpy(dest, src, bytes)
#else
#define MOVE_DOWN(dest, src, bytes) memmove(dest, src, bytes)
#endif

int SHC_CDECL read_import(unsigned char **entry)
{
    int status;

    if (g_library_pos == g_library_end) {
        status = read_record(g_library_data);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[0] & RECORD_TYPE) != IMPORT_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_pos = RECORD_DATA_OFFSET;
        g_library_end = g_library_data[1] - 1;
    }
    *entry = g_library_data + g_library_pos;
    g_library_pos += IMPORT_ENTRY_NAME_OFFSET;
    if (g_library_pos == g_library_end) {
        g_library_data[RECORD_DATA_OFFSET] =
            g_library_data[g_library_pos - IMPORT_ENTRY_NAME_OFFSET];
        status = read_record(g_library_data + IMPORT_JOIN_OFFSET);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[IMPORT_JOIN_OFFSET] & RECORD_TYPE) !=
            IMPORT_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_end = g_library_data[IMPORT_JOIN_OFFSET + 1] - 1 +
                        IMPORT_ENTRY_NAME_OFFSET;
        MOVE_DOWN(g_library_data + IMPORT_JOIN_OFFSET,
                  g_library_data + IMPORT_JOIN_OFFSET + RECORD_DATA_OFFSET,
                  256);
        g_library_pos = IMPORT_JOIN_OFFSET;
        *entry = g_library_data + RECORD_DATA_OFFSET;
    }
    g_library_pos += g_library_data[g_library_pos] + 1;
    if (g_library_end >= g_library_pos) {
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

int SHC_CDECL read_export(unsigned char **entry)
{
    int size, pos, status;

    if (g_library_pos == g_library_end) {
        status = read_record(g_library_data);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[0] & RECORD_TYPE) != EXPORT_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_pos = RECORD_DATA_OFFSET;
        g_library_end = g_library_data[1] - 1;
    }
    *entry = g_library_data + g_library_pos;
    g_library_pos += EXPORT_ENTRY_KIND_OFFSET;
    switch (g_library_data[g_library_pos] & EXPORT_KIND_MASK) {
    case EXPORT_ENTRY:
    case EXPORT_DATA:
        ++g_library_pos;
        g_library_pos += g_field_width;
        size = EXPORT_ENTRY_VALUE_OFFSET + g_field_width;
        break;
    // The originals read the constant's length signed, with MOVSX. A length
    // from 128 to 254 moves g_library_pos back.
    case EXPORT_CONSTANT:
        g_library_pos++;
        size = EXPORT_ENTRY_VALUE_OFFSET + 1 +
               (signed char)g_library_data[g_library_pos];
        g_library_pos += 1 + (signed char)g_library_data[g_library_pos];
        break;
    default:
        g_library_pos++;
        size = EXPORT_ENTRY_VALUE_OFFSET;
        break;
    }
    // Both originals sign-extend size's low 16 bits for the copy below, with
    // MOVSX. VC4.1 and VC5.0 do so only from the cast.
    if ((pos = g_library_pos) == g_library_end) {
        MOVE_DOWN(g_library_data + RECORD_DATA_OFFSET,
                  g_library_data + (pos - size), (short)size);
        status = read_record(g_library_data + size + RECORD_DATA_OFFSET);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[size + RECORD_DATA_OFFSET] & RECORD_TYPE) !=
            EXPORT_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_end =
            g_library_data[size + RECORD_DATA_OFFSET + 1] - 1 + size;
        MOVE_DOWN(g_library_data + size + RECORD_DATA_OFFSET,
                  g_library_data + size + RECORD_DATA_OFFSET +
                      RECORD_DATA_OFFSET,
                  256);
        g_library_pos = size + RECORD_DATA_OFFSET;
        *entry = g_library_data + RECORD_DATA_OFFSET;
    }
    g_library_pos += g_library_data[g_library_pos] + 1;
    if (g_library_end >= g_library_pos) {
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

int SHC_CDECL skip_symbols(int module)
{
    int imports, exports, i, result;
    unsigned char *entry;

    g_symbol_modules = g_module_table;
    imports = g_symbol_modules[module].imports;
    exports = g_symbol_modules[module].exports;
    if (imports) {
        if ((g_library_data[0] & RECORD_TYPE) != IMPORT_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
    } else if (exports) {
        if ((g_library_data[0] & RECORD_TYPE) != EXPORT_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
    } else {
        return 0;
    }
    g_library_pos = RECORD_DATA_OFFSET;
    g_library_end = g_library_data[1] - 1;
    if (g_library_end <= RECORD_DATA_OFFSET) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    if (imports) {
        for (i = 0; i < imports; i++) {
            result = read_import(&entry);
            if (result) {
                return result;
            }
        }
        if (g_library_pos != g_library_end) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
    }
    if (exports) {
        for (i = 0; i < exports; i++) {
            result = read_export(&entry);
            if (result) {
                return result;
            }
        }
    }
    if (g_library_pos == g_library_end) {
        if ((result = read_record(g_library_data)) == LNK_CANNOT_READ) {
            return result;
        }
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

int SHC_CDECL library_header(unsigned char **entry)
{
    int status;
    int i;

    if (g_library_pos == g_library_end) {
        status = read_record(g_library_data);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[0] & RECORD_TYPE) != LIBRARY_HEADER_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_pos = RECORD_DATA_OFFSET;
        g_library_end = g_library_data[1] - 1;
    }
    // R10's original steps past the flags byte with INC, then adds the rest to
    // reach the date. VC4.1 builds that only from the separate step.
    *entry = g_library_data + g_library_pos++;
    g_library_pos += LIBRARY_DATE_OFFSET - 1;
    for (i = 0; i < DATE_SIZE; i++) {
        g_library_date[i] = g_library_data[g_library_pos + i];
    }
    g_library_pos += LIBRARY_NAME_OFFSET - LIBRARY_DATE_OFFSET;
    g_library_pos += g_library_data[g_library_pos] + 1;
    if (g_library_end == g_library_pos) {
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

int SHC_CDECL library_module(unsigned char **entry)
{
    int status;
    if (g_library_pos == g_library_end) {
        status = read_record(g_library_data);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[0] & RECORD_TYPE) != LIBRARY_MODULE_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_pos = RECORD_DATA_OFFSET;
        g_library_end = g_library_data[1] - 1;
    }
    *entry = g_library_data + g_library_pos;
    g_library_pos += MODULE_ENTRY_NAME_OFFSET;
    if (g_library_pos == g_library_end) {
        MOVE_DOWN(g_library_data + RECORD_DATA_OFFSET,
                  g_library_data + g_library_pos - MODULE_ENTRY_NAME_OFFSET,
                  MODULE_ENTRY_NAME_OFFSET);
        status = read_record(g_library_data + MODULE_JOIN_OFFSET);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[MODULE_JOIN_OFFSET] & RECORD_TYPE) !=
            LIBRARY_MODULE_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_end = g_library_data[MODULE_JOIN_OFFSET + 1] - 1 +
                        MODULE_ENTRY_NAME_OFFSET;
        MOVE_DOWN(g_library_data + MODULE_JOIN_OFFSET,
                  g_library_data + MODULE_JOIN_OFFSET + RECORD_DATA_OFFSET,
                  256);
        g_library_pos = MODULE_JOIN_OFFSET;
        *entry = g_library_data + RECORD_DATA_OFFSET;
    }
    g_library_pos += g_library_data[g_library_pos] + 1;
    if (g_library_end >= g_library_pos) {
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

int SHC_CDECL library_symbol(unsigned char **entry)
{
    int status;
    if (g_library_pos == g_library_end) {
        status = read_record(g_library_data);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[0] & RECORD_TYPE) != LIBRARY_SYMBOL_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_pos = RECORD_DATA_OFFSET;
        g_library_end = g_library_data[1] - 1;
    }
    *entry = g_library_data + g_library_pos;
    g_library_pos += SYMBOL_ENTRY_NAME_OFFSET;
    if (g_library_pos == g_library_end) {
        MOVE_DOWN(g_library_data + RECORD_DATA_OFFSET,
                  g_library_data + g_library_pos - SYMBOL_ENTRY_NAME_OFFSET,
                  SYMBOL_ENTRY_NAME_OFFSET);
        status = read_record(g_library_data + SYMBOL_JOIN_OFFSET);
        if (status == LNK_CANNOT_READ) {
            return status;
        }
        if ((g_library_data[SYMBOL_JOIN_OFFSET] & RECORD_TYPE) !=
            LIBRARY_SYMBOL_RECORD) {
            return LNK_ILLEGAL_FILE_FORMAT;
        }
        g_library_end = g_library_data[SYMBOL_JOIN_OFFSET + 1] - 1 +
                        SYMBOL_ENTRY_NAME_OFFSET;
        MOVE_DOWN(g_library_data + SYMBOL_JOIN_OFFSET,
                  g_library_data + SYMBOL_JOIN_OFFSET + RECORD_DATA_OFFSET,
                  256);
        g_library_pos = SYMBOL_JOIN_OFFSET;
        *entry = g_library_data + RECORD_DATA_OFFSET;
    }
    g_library_pos += g_library_data[g_library_pos] + 1;
    if (g_library_end >= g_library_pos) {
        return 0;
    }
    return LNK_ILLEGAL_FILE_FORMAT;
}

// RECORD_FAILURE() makes read_record return LNK_CANNOT_READ for a read that
// gets no bytes. R10's original returns at each failed read. R26's jumps to
// one return at the end. Neither compiler turns one form into the other.
// With the jump, VC4.1 shares one return. With a return at each read,
// VC5.0 repeats it at each.
#if SHC_VC5
#define RECORD_FAILURE() goto read_failure
#else
#define RECORD_FAILURE() return LNK_CANNOT_READ
#endif

int SHC_CDECL read_record(unsigned char *buffer)
{
    int first, second, third;
    unsigned char last;

    if (!stock_fread(buffer, 1, RECORD_DATA_OFFSET, g_record_file)) {
        RECORD_FAILURE();
    }
    last = buffer[0] & RECORD_LAST;
    g_record_bytes = first = buffer[1];
    if (first < RECORD_OVERHEAD) {
        return LNK_ILLEGAL_FILE_FORMAT;
    }
    if ((buffer[0] & RECORD_TYPE) != ATTRIBUTE_RECORD &&
        (buffer[0] & RECORD_TYPE) != MODULE_RECORD &&
        (buffer[0] & RECORD_TYPE) != SECTION_HEADER_RECORD) {
        // VC5.0 builds R26's code only from this jump to the last return. With
        // this read tested as those below are, 249 of the function's 361 bytes
        // differ.
        if (stock_fread(buffer + RECORD_DATA_OFFSET, 1,
                        first - RECORD_DATA_OFFSET, g_record_file)) {
            goto done;
        }
        RECORD_FAILURE();
    } else {
        if (!stock_fread(buffer + RECORD_DATA_OFFSET, 1,
                         first - RECORD_DATA_OFFSET, g_record_file)) {
            RECORD_FAILURE();
        }
        if (!last) {
            if (!stock_fread(buffer + first - 1, 1, RECORD_DATA_OFFSET,
                             g_record_file)) {
                RECORD_FAILURE();
            }
            last = buffer[first - 1] & RECORD_LAST;
            second = buffer[first];
            g_record_bytes = first + second - RECORD_OVERHEAD;
            if (!stock_fread(buffer + first - 1, 1, second - RECORD_DATA_OFFSET,
                             g_record_file)) {
                RECORD_FAILURE();
            }
            if (!last) {
                if (!stock_fread(buffer + first + second - RECORD_OVERHEAD - 1,
                                 1, RECORD_DATA_OFFSET, g_record_file)) {
                    RECORD_FAILURE();
                }
                third = buffer[first + second - RECORD_OVERHEAD];
                g_record_bytes = first + second + third - 2 * RECORD_OVERHEAD;
                if (!stock_fread(buffer + first + second - RECORD_OVERHEAD - 1,
                                 1, third - RECORD_DATA_OFFSET,
                                 g_record_file)) {
                    RECORD_FAILURE();
                }
            }
        }
    }
done:
    return 0;
#if SHC_VC5
read_failure:
    return LNK_CANNOT_READ;
#endif
}
