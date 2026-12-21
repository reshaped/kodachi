// The end of the object file: the last data, the SYSROF debug records, the
// line records and the end record.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

#if SHC_VC4
// R26's originals read these from memory at each test, as VC4.0 at /O2 does
// only for volatile objects. R10's code is the same either way.
#define DEFAULT_DEBUG_MODE (*(volatile signed char *)&g_default_modes.debug)
#define COUNT_OFFSET (*(volatile short *)&g_count_offset)
#define BYTE_COUNT (*(volatile short *)&g_byte_count)
#else
#define DEFAULT_DEBUG_MODE ((signed char)g_default_modes.debug)
#define COUNT_OFFSET g_count_offset
#define BYTE_COUNT g_byte_count
#endif

// The short debug section record that ends a SYSROF run's debug records:
// its type, its length, 0x80 and its checksum.
#define CLOSING_BYTES 4
#define CLOSING_CHECKSUM 0xc9

void SHC_CDECL finish_object(void)
{
    unsigned char closing[CLOSING_BYTES];
    short code, sent;

    if (g_record_length && (signed char)g_record_pending) {
        if (COUNT_OFFSET > 0xff) {
            report_error(ASMSH_INTERNAL_ERROR_914, NULL);
        }
        g_record[COUNT_OFFSET & 0xff] = (unsigned char)BYTE_COUNT;
        flush_record();
        g_record_pending = 0;
        g_count_offset = 0;
        g_byte_count = 0;
    }
    if (g_relocation_length) {
        flush_relocation_record();
    }
    if (!OBJECT_MODE && (signed char)g_default_modes.object == SWITCH_OFF) {
        code = 0;
    } else if (OBJECT_MODE == SWITCH_OFF) {
        code = 0;
    } else {
        code = 1;
    }
    if (!code) {
        // Both originals test FILE_LINES before they clear it. Without the
        // test, R10's code is 15 bytes shorter and R26's 13.
        if (FILE_FLAGS & FILE_LINES) {
            FILE_FLAGS &= ~FILE_LINES;
        }
        return;
    }
    if (!DEBUG_MODE && DEFAULT_DEBUG_MODE == DEBUG_SYSROF) {
        code = FORMAT_SYSROF;
    } else if (DEBUG_MODE == DEBUG_SYSROF || DEBUG_MODE == DEBUG_ON) {
        code = FORMAT_SYSROF;
    } else if (!DEBUG_MODE && DEFAULT_DEBUG_MODE == DEBUG_DWARF) {
        code = FORMAT_DWARF;
    } else if (DEBUG_MODE == DEBUG_DWARF) {
        code = FORMAT_DWARF;
    } else if (!DEBUG_MODE && DEFAULT_DEBUG_MODE == DEBUG_ON) {
        code = FORMAT_SYSROF;
    } else {
        code = FORMAT_NONE;
    }
    if (code == FORMAT_SYSROF) {
        emit_debug_module();
        emit_debug_files();
        emit_debug_header();
        emit_debug_symbols();
        closing[0] = DEBUG_SECTION_RECORD | RECORD_LAST;
        closing[1] = CLOSING_BYTES;
        closing[2] = 0x80;
        closing[3] = CLOSING_CHECKSUM;
        sent = object_write(closing, 1, CLOSING_BYTES, g_object_file);
        if (sent != CLOSING_BYTES) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        }
    }
    close_object();
    if (code == FORMAT_DWARF) {
        write_elf_output();
    }
}

#if defined(_MSC_VER)
// The originals reach the run's date through the block that holds it.
#define g_module_stamp g_source_state.module_stamp
#endif

// The debug module record's first bytes: its type, its length, MODULE_BASE
// and two zero bytes. The count of sections follows.
#define DEBUG_MODULE_HEAD 5

// Put the low word of the value whose words word_at gives, by k, in
// payload, the high byte first.
#define LOW_WORD(word_at)                                                      \
    do {                                                                       \
        SPLIT_VALUE(word_at, k, idx, code, octets);                            \
        TAKE_LOW_WORD(payload[k], octets, k, source);                          \
    } while (0)

void SHC_CDECL emit_debug_module(void)
{
    asmsh_value_words section_length;
    signed char assembler_copy[16];
    long idx;
    int i, limit, source, k;
    unsigned char octets[8], payload[8];
    unsigned char code;
    asmsh_section *entry;
    const signed char *name_at;
    int err;

    g_record[0] = DEBUG_MODULE_RECORD | RECORD_LAST;
    g_record[2] = MODULE_BASE;
    g_record[3] = 0;
    g_record[4] = 0;
    g_record[DEBUG_MODULE_HEAD] = (unsigned char)(g_section_count >> 8);
    g_record[DEBUG_MODULE_HEAD + 1] = (unsigned char)g_section_count;
    g_record_length = DEBUG_MODULE_HEAD + 2;
    if (g_sections) {
        entry = g_sections;
        limit = (int)(g_section_count & 0xffff);
        i = 0;
        while (i < limit) {
            if ((entry->flags & SECTION_TYPE) != SECTION_DUMMY) {
                payload[0] = (unsigned char)((short)entry->id >> 8);
                payload[1] = (unsigned char)entry->id;
                APPEND_TO(DEBUG_MODULE_RECORD, payload, 2);
                if ((signed char)g_module_flags & MODULE_BANKED) {
                    for (k = 0; k < g_module_bits / 8; k++) {
                        payload[k] = 0;
                    }
                    APPEND_TO(DEBUG_MODULE_RECORD, payload,
                              (unsigned char)(g_module_bits / 8));
                }
                LOW_WORD(VALUE_WORDS(entry->base)->words[k]);
                APPEND_TO(DEBUG_MODULE_RECORD, payload, 4);
                if (entry->flags & SECTION_LOCATED) {
                    // R10's original stores the result, which nothing
                    // reads.
                    err = value_subtract(&entry->end, &entry->base,
                                         &section_length.value);
                    (void)err;
                    LOW_WORD(section_length.signed_words[k]);
                    APPEND_TO(DEBUG_MODULE_RECORD, payload, 4);
                } else {
                    LOW_WORD(VALUE_WORDS(entry->end)->words[k]);
                    APPEND_TO(DEBUG_MODULE_RECORD, payload, 4);
                }
                i++;
            }
            entry = entry->next;
            if (!entry) {
                break;
            }
        }
        assembler_copy[0] = *g_assembler_name;
        // R10's original stores g_assembler_name and then steps it. As
        // g_assembler_name + 1, its code is 2 bytes shorter.
        name_at = g_assembler_name;
        name_at++;
        for (k = 1; k <= assembler_copy[0]; k++) {
            assembler_copy[k] = *name_at;
            name_at++;
        }
        APPEND_TO(DEBUG_MODULE_RECORD, (unsigned char *)assembler_copy,
                  (unsigned char)(assembler_copy[0] + 1));
        APPEND_TO(DEBUG_MODULE_RECORD, g_module_stamp, STAMP_BYTES);
    }
    if (g_record_length != 0) {
        flush_record();
    }
}

void SHC_CDECL emit_debug_files(void)
{
    unsigned char buffer[256];
    asmsh_source_file *file;

    g_record[0] = DEBUG_FILE_RECORD | RECORD_LAST;
    g_record_length = RECORD_HEAD;
    buffer[0] = 0x10;
    buffer[1] = 1;
    APPEND_TO(DEBUG_FILE_RECORD, buffer, 2);
    buffer[0] = (unsigned char)((short)g_source_count >> 8);
    buffer[1] = (unsigned char)g_source_count;
    APPEND_TO(DEBUG_FILE_RECORD, buffer, 2);
    for (file = g_source_files; file; file = file->next) {
        buffer[0] = 0;
        APPEND_TO(DEBUG_FILE_RECORD, buffer, 1);
        buffer[0] = (unsigned char)file->length;
        copy_bytes(file->path, buffer + 1, file->length);
        APPEND_TO(DEBUG_FILE_RECORD, buffer, (unsigned char)(file->length + 1));
    }
    if (g_record_length != 0) {
        flush_record();
    }
}

void SHC_CDECL emit_debug_header(void)
{
    unsigned char data[256];
    int n;
    unsigned char zero;

    g_record[0] = DEBUG_SECTION_RECORD | RECORD_LAST;
    g_record_length = RECORD_HEAD;
    zero = 0;
    APPEND_TO(DEBUG_SECTION_RECORD, &zero, 1);
    // Both originals store zero again. Without the store, each one's code is
    // 4 bytes shorter.
    zero = 0;
    APPEND_TO(DEBUG_SECTION_RECORD, &zero, 1);
    data[0] = 0;
    data[1] = 0;
    APPEND_TO(DEBUG_SECTION_RECORD, data, 2);
    for (n = 0; n < 4; n++) {
        data[n] = 0;
    }
    APPEND_TO(DEBUG_SECTION_RECORD, data, 4);
    for (n = 0; n < 4; n++) {
        data[n] = 0;
    }
    APPEND_TO(DEBUG_SECTION_RECORD, data, 4);
    zero = 0;
    APPEND_TO(DEBUG_SECTION_RECORD, &zero, 1);
    data[0] = 0x10;
    data[1] = 1;
    APPEND_TO(DEBUG_SECTION_RECORD, data, 2);
    if (g_record_length != 0) {
        flush_record();
    }
}

// What a symbol's debug record describes, or AS_NOTHING for a symbol that
// gets none. AS_ADDRESS serves a section's name, a label and an EQU in a
// section.
#define AS_NOTHING 0
#define AS_IMPORT 1
#define AS_REGISTER 2
#define AS_ADDRESS 3
#define AS_CONSTANT 4

// The first byte of a symbol's record, and of a constant's.
#define SYMBOL_ENTRY 3
#define CONSTANT_ENTRY 30

#define APPEND(field, length) APPEND_TO(DEBUG_SYMBOL_RECORD, (field), (length))

// Append the symbol's counted name.
#define APPEND_NAME()                                                          \
    do {                                                                       \
        letters = (const char *)symbol->name;                                  \
        record[0] = (unsigned char)symbol->length;                             \
        for (idx = 1; idx <= symbol->length; idx++) {                          \
            record[idx] = (unsigned char)*letters++;                           \
        }                                                                      \
        APPEND(record, (unsigned char)(symbol->length + 1));                   \
    } while (0)

// Append the entry's first byte, the symbol's number, its name and two zero
// bytes.
#define APPEND_HEAD(entry)                                                     \
    do {                                                                       \
        c = (entry);                                                           \
        APPEND(&c, 1);                                                         \
        if (symbol_count > 0xffff) {                                           \
            report_error(ASMSH_SYMBOL_OVERFLOW, NULL);                         \
        }                                                                      \
        record[0] = (unsigned char)((short)current >> 8);                      \
        record[1] = (unsigned char)current;                                    \
        APPEND(record, 2);                                                     \
        current++;                                                             \
        symbol_count++;                                                        \
        APPEND_NAME();                                                         \
        pad_pair[0] = 0;                                                       \
        pad_pair[1] = 0;                                                       \
        APPEND(pad_pair, 2);                                                   \
    } while (0)

// Append kind_octet, a DEBUG_ kind, and four zero bytes.
#define APPEND_KIND()                                                          \
    do {                                                                       \
        APPEND(&kind_octet, 1);                                                \
        for (idx = 0; idx < 4; idx++) {                                        \
            field[idx] = 0;                                                    \
        }                                                                      \
        APPEND(field, 4);                                                      \
    } while (0)

void SHC_CDECL emit_debug_symbols(void)
{
    int reg_word;
    int octet_at;
    int hash_index, nchars, m, err;
    unsigned short current;
    asmsh_value_words symbol_offset;
    int reg;
    asmsh_section *own_section;
    unsigned char record[256], field[8], pad_pair[2], c, kind_octet;
    int scan;
    int type;
    const char *letters;
    int symbol_count;
    int idx;
    asmsh_symbol *symbol;

    // current is the number written, which wraps at 16 bits. symbol_count
    // counts the same symbols in an int, so that the 65536th reports.
    current = 1;
    symbol_count = 1;
    hash_index = 0;
    while (hash_index < SYMBOL_BUCKETS) {
        if (g_symbol_buckets[hash_index]) {
            symbol = g_symbol_buckets[hash_index];
            for (;;) {
                if (symbol->flags & SYMBOL_LITERAL) {
                    type = AS_NOTHING;
                } else if (symbol->flags & SYMBOL_LOCAL) {
                    type = AS_NOTHING;
                } else if (!(symbol->flags & SYMBOL_DEBUG)) {
                    type = AS_NOTHING;
                } else if (symbol->flags & SYMBOL_IMPORT) {
                    if ((signed char)symbol->used == 1) {
                        type = AS_IMPORT;
                    } else {
                        type = AS_NOTHING;
                    }
                } else if ((symbol->flags & (SYMBOL_ALIAS | SYMBOL_REGISTER)) ==
                           (SYMBOL_ALIAS | SYMBOL_REGISTER)) {
                    type = AS_REGISTER;
                } else if (symbol->flags & SYMBOL_SECTION) {
                    type = AS_ADDRESS;
                } else if (symbol->flags & SYMBOL_EQU) {
                    if (!symbol->saved) {
                        own_section = symbol->section;
                        if (own_section) {
                            type = AS_ADDRESS;
                        } else {
                            type = AS_CONSTANT;
                        }
                    } else {
                        type = AS_NOTHING;
                    }
                } else if ((symbol->flags & SYMBOL_LABEL_MASK) ==
                           SYMBOL_DEFINED) {
                    type = AS_ADDRESS;
                } else {
                    type = AS_NOTHING;
                }
                if (type == AS_ADDRESS) {
                    own_section = symbol->section;
                    if (own_section &&
                        (own_section->flags & SECTION_TYPE) == SECTION_DUMMY) {
                        type = AS_NOTHING;
                    }
                }
                if (!symbol->origin) {
                    type = AS_NOTHING;
                }
                g_record[0] = DEBUG_SYMBOL_RECORD | RECORD_LAST;
                g_record_length = RECORD_HEAD;
                if (type == AS_IMPORT) {
                    APPEND_HEAD(SYMBOL_ENTRY);
                    kind_octet = DEBUG_IMPORT;
                    APPEND_KIND();
                    APPEND_NAME();
                } else if (type == AS_REGISTER) {
                    APPEND_HEAD(SYMBOL_ENTRY);
                    kind_octet = DEBUG_REGISTER;
                    APPEND_KIND();
                    // A .REG name's value has the bit of its register.
                    reg_word = (int)symbol->value.low;
                    reg = 0;
                    for (m = 0; m < 16; m++) {
                        if ((reg_word >> m) & 1) {
                            break;
                        }
                        reg++;
                    }
                    if (reg < 10) {
                        record[0] = 2;
                        record[1] = 'R';
                        record[2] = (unsigned char)('0' + reg);
                        nchars = 3;
                    } else {
                        record[0] = 3;
                        record[1] = 'R';
                        record[2] = '1';
                        record[3] = (unsigned char)('0' + reg - 10);
                        nchars = 4;
                    }
                    APPEND(record, (unsigned char)nchars);
                } else if (type == AS_ADDRESS) {
                    APPEND_HEAD(SYMBOL_ENTRY);
                    if (symbol->flags & SYMBOL_EXPORT) {
                        kind_octet = DEBUG_EXPORT;
                    } else {
                        own_section = symbol->section;
                        if (own_section) {
                            if (own_section->flags & SECTION_COMMON) {
                                kind_octet = DEBUG_COMMON;
                            } else {
                                kind_octet = DEBUG_ADDRESS;
                            }
                        } else {
                            kind_octet = DEBUG_ADDRESS;
                        }
                    }
                    APPEND_KIND();
                    record[0] = (unsigned char)((short)symbol->section_id >> 8);
                    record[1] = (unsigned char)symbol->section_id;
                    APPEND(record, 2);
                    own_section = symbol->section;
                    if (!own_section) {
                        symbol_offset.value.high = symbol->value.high;
                        symbol_offset.value.low = symbol->value.low;
                    } else {
                        // R10's original stores the result, which nothing
                        // reads.
                        err = value_subtract(&symbol->value, &own_section->base,
                                             &symbol_offset.value);
                        (void)err;
                    }
                    SPLIT_VALUE(symbol_offset.signed_words[idx], idx, octet_at,
                                c, record);
                    TAKE_LOW_WORD(field[idx], record, idx, scan);
                    APPEND(field, 4);
                    if (symbol->flags & SYMBOL_EXPORT) {
                        APPEND_NAME();
                    }
                } else if (type == AS_CONSTANT) {
                    // A constant's entry gives its value after a count of 4,
                    // then the byte 3, a word of 4 and 63.
                    APPEND_HEAD(CONSTANT_ENTRY);
                    SPLIT_VALUE(VALUE_WORDS(symbol->value)->signed_words[idx],
                                idx, octet_at, c, record);
                    field[0] = 4;
                    for (idx = 4, scan = 7; idx > 0; idx--, scan--) {
                        field[idx] = record[scan];
                    }
                    APPEND(field, 5);
                    c = 3;
                    APPEND(&c, 1);
                    for (idx = 0; idx < 7; idx++) {
                        record[idx] = 0;
                    }
                    record[7] = 4;
                    TAKE_LOW_WORD(field[idx], record, idx, scan);
                    APPEND(field, 4);
                    c = 63;
                    APPEND(&c, 1);
                }
                if (type != AS_NOTHING) {
                    record[0] = (unsigned char)(symbol->file >> 8);
                    record[1] = (unsigned char)symbol->file;
                    APPEND(record, 2);
                    if (symbol->origin & 0xffff0000U) {
                        report_error(ASMSH_SOURCE_LINE_NUMBER_OVERFLOW, NULL);
                    } else {
                        record[0] = (unsigned char)(symbol->origin >> 8);
                        record[1] = (unsigned char)symbol->origin;
                    }
                    // The originals append the origin as type 4, not as
                    // DEBUG_SYMBOL_RECORD.
                    append_record(4, record, 2);
                    record[0] = 0x10;
                    record[1] = 1;
                    APPEND(record, 2);
                    if (g_record_length) {
                        flush_record();
                    }
                } else {
                    g_record_length = 0;
                }
                if (symbol->next) {
                    symbol = symbol->next;
                } else {
                    break;
                }
            }
        }
        hash_index++;
    }
}

#if SHC_VC4
// close_object's original reads the default debug mode by a name of its
// own.
#undef DEFAULT_DEBUG_MODE
#define DEFAULT_DEBUG_MODE (*(volatile signed char *)&g_default_debug_mode)
#endif

// The end record: its type, its length and its checksum.
#define END_BYTES 3
#define END_CHECKSUM 0xfd

// Write the end record, close the object file and clear FILE_OBJECT.
#define END_OBJECT()                                                           \
    do {                                                                       \
        record[0] = END_RECORD | RECORD_LAST;                                  \
        record[1] = END_BYTES;                                                 \
        record[2] = END_CHECKSUM;                                              \
        status = object_write(record, 1, END_BYTES, g_object_file);            \
        if (status != END_BYTES) {                                             \
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);                \
        }                                                                      \
        status = object_close(g_object_file);                                  \
        if (status == -1) {                                                    \
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);                \
        }                                                                      \
        FILE_FLAGS &= ~FILE_OBJECT;                                            \
    } while (0)

void SHC_CDECL close_object(void)
{
    unsigned char buffer[256], record[256];
    int j, i;
    short with_lines, status;

    if (g_record_length) {
        flush_record();
    }
    if (FILE_FLAGS & FILE_LINES) {
        if (!DEBUG_MODE && DEFAULT_DEBUG_MODE != DEBUG_SYSROF &&
            DEFAULT_DEBUG_MODE != DEBUG_ON) {
            with_lines = 0;
        } else if (DEBUG_MODE == DEBUG_OFF || DEBUG_MODE == DEBUG_DWARF) {
            with_lines = 0;
        } else {
            with_lines = 1;
        }
        if (!with_lines) {
            END_OBJECT();
            FILE_FLAGS &= ~FILE_LINES;
            return;
        }
        g_line_stream = open_record_queue(&LINE_QUEUE, "r");
        if (!g_line_stream) {
            report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
        }
        // Both originals set FILE_LINES, which is set already. Without the
        // store, R10's code is 14 bytes shorter and R26's 7.
        FILE_FLAGS |= FILE_LINES;
    } else {
        END_OBJECT();
        return;
    }
    g_record[0] = LINE_RECORD | RECORD_LAST;
    g_record_length = RECORD_HEAD;
    buffer[0] = (unsigned char)(g_line_count >> 8);
    buffer[1] = (unsigned char)g_line_count;
    APPEND_TO(LINE_RECORD, buffer, 2);
    for (j = 0; j < g_line_count; j++) {
        status = next_record(record, LINE_OPEN_BYTES, &LINE_QUEUE);
        if (status != LINE_OPEN_BYTES) {
            report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
            break;
        }
        status = next_record(record + LINE_OPEN_BYTES, LINE_CLOSE_BYTES,
                             &LINE_QUEUE);
        if (status != LINE_CLOSE_BYTES) {
            report_error(ASMSH_MEMORY_OVERFLOW_905, NULL);
            break;
        }
        // The record takes the file, line and section, each offset's low
        // word and the flag's two bytes, then the start's low word again
        // when the flag is 1.
        for (i = 0; i < 6; i++) {
            buffer[i] = record[i];
        }
        for (i = 6; i < 10; i++) {
            buffer[i] = record[i + 4];
        }
        for (i = 10; i < 14; i++) {
            buffer[i] = record[i + 8];
        }
        for (i = 14; i < 16; i++) {
            buffer[i] = record[i + 8];
        }
        if ((signed char)buffer[15] == 1) {
            for (i = 16; i < 20; i++) {
                buffer[i] = record[i - 6];
            }
        }
        APPEND_TO(LINE_RECORD, buffer, (unsigned char)i);
    }
    record[0] = 0x10;
    record[1] = 1;
    APPEND_TO(LINE_RECORD, record, 2);
    if (g_record_length) {
        flush_record();
    }
    END_OBJECT();
    FILE_FLAGS &= ~FILE_LINES;
}
