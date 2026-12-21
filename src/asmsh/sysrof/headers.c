// The object file's opening: the kind table, then the header records it
// lists, from the attributes to the dependencies.
#include "asmsh_diagnostic.h"
#include "asmsh_file.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

// The kind table's bytes for the kinds of record. Byte n, up to KIND_LINES,
// has bit KIND_BIT(n) of g_record_kinds, and KIND_DEBUG_FILES has
// DEBUG_FILES_BIT.
#define KIND_ATTRIBUTES 3
#define KIND_MODULE 5
#define KIND_DEPENDENCIES 6
#define KIND_SECTIONS 7
#define KIND_IMPORTS 9
#define KIND_EXPORTS 10
#define KIND_SELECTIONS 11
#define KIND_DATA 12
#define KIND_RELOCATIONS 13
#define KIND_DEBUG_MODULE 14
#define KIND_DEBUG_HEADER 15
#define KIND_DEBUG_SYMBOLS 16
#define KIND_LINES 18
#define KIND_DEBUG_FILES 20
#define KIND_BIT(byte) (1U << (34 - (byte)))
#define DEBUG_FILES_BIT 0x8000

#if SHC_VC4
// R26's begin_object reads these from memory at each test, as VC4.0 at /O2
// does only for volatile objects. R10's code is the same either way.
#define OBJECT_PATH (*(const unsigned char *volatile *)&g_object_path)
#define RECORD_KINDS (*(volatile unsigned int *)&g_record_kinds)
#else
#define OBJECT_PATH g_object_path
#define RECORD_KINDS g_record_kinds
#endif

void SHC_CDECL begin_object(void)
{
    if (!OBJECT_MODE && (signed char)g_default_modes.object == SWITCH_OFF) {
        return;
    } else if (OBJECT_MODE == SWITCH_OFF) {
        return;
    }
    if (!((signed char)g_file_flags & FILE_OBJECT)) {
        if (!OBJECT_PATH) {
            select_output_path(PATH_OBJECT);
        }
        g_object_file =
            open_binary((const char *)g_object_path, g_object_write_mode);
        if (!g_object_file) {
            report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        }
        FILE_FLAGS |= FILE_OBJECT;
    }
    emit_kind_table();
    if (RECORD_KINDS & KIND_BIT(KIND_ATTRIBUTES)) {
        emit_attribute_record();
    }
    if (RECORD_KINDS & KIND_BIT(KIND_MODULE)) {
        emit_module_record();
    }
    if (RECORD_KINDS & KIND_BIT(KIND_DEPENDENCIES)) {
        emit_dependency_record();
    }
    if (RECORD_KINDS & KIND_BIT(KIND_SECTIONS)) {
        emit_section_records();
    }
    if (RECORD_KINDS & KIND_BIT(KIND_IMPORTS)) {
        emit_import_records();
    }
    if (RECORD_KINDS & KIND_BIT(KIND_EXPORTS)) {
        emit_export_records();
    }
    if (g_record_length) {
        flush_record();
    }
    g_section_index = NO_SELECTION;
}

#if defined(_MSC_VER)
// The originals reach the kind table's record through the writer's
// block.
#define g_record g_record_state.bytes
#define g_record_length g_record_state.length
#endif

// The kind table: its type, its length, a 0, a byte for each of KIND_COUNT
// kinds, and its checksum. A kind the object holds has KIND_PRESENT.
#define FIRST_KIND 3
#define KIND_TABLE_BYTES (FIRST_KIND + KIND_COUNT + 1)
#define KIND_PRESENT 0x80

void SHC_CDECL emit_kind_table(void)
{
    short format, sent;
    int record_found;
    asmsh_symbol *symbol;
    int i;
    const asmsh_section *owner;
    unsigned char checksum;

    g_record[0] = KIND_TABLE_RECORD | RECORD_LAST;
    g_record[1] = KIND_TABLE_BYTES;
    g_record[2] = 0;
    for (i = 0; i < KIND_COUNT; i++) {
        g_record[i + FIRST_KIND] =
            (unsigned char)((unsigned int)g_kind_defaults[i] << 7);
    }
    g_record_kinds = KIND_BIT(KIND_ATTRIBUTES) | KIND_BIT(KIND_MODULE) |
                     KIND_BIT(KIND_SELECTIONS) | KIND_BIT(KIND_DATA) |
                     KIND_BIT(KIND_RELOCATIONS);
    if ((!g_debug_mode && (signed char)g_default_modes.debug == DEBUG_DWARF) ||
        g_debug_mode == DEBUG_DWARF) {
        g_record[KIND_DEPENDENCIES] = KIND_PRESENT;
        g_record_kinds |= KIND_BIT(KIND_DEPENDENCIES);
    }
    if (g_sections) {
        g_record[KIND_SECTIONS] = KIND_PRESENT;
        g_record_kinds |= KIND_BIT(KIND_SECTIONS);
    }
    if (g_import_count) {
        g_record[KIND_IMPORTS] = KIND_PRESENT;
        g_record_kinds |= KIND_BIT(KIND_IMPORTS);
    }
    if (g_export_count) {
        g_record[KIND_EXPORTS] = KIND_PRESENT;
        g_record_kinds |= KIND_BIT(KIND_EXPORTS);
    }
    if (!g_debug_mode && ((signed char)g_default_modes.debug == DEBUG_SYSROF ||
                          (signed char)g_default_modes.debug == DEBUG_ON)) {
        format = FORMAT_SYSROF;
    } else if (g_debug_mode == DEBUG_SYSROF || g_debug_mode == DEBUG_ON) {
        format = FORMAT_SYSROF;
    } else {
        format = FORMAT_NONE;
    }
    if (format == FORMAT_SYSROF) {
#if SHC_VC4
        // R26's original stores these two bytes from a register that holds
        // -128, which VC4.0 at /O2 builds only from signed stores.
        ((signed char *)g_record)[KIND_DEBUG_MODULE] = -KIND_PRESENT;
        ((signed char *)g_record)[KIND_DEBUG_HEADER] = -KIND_PRESENT;
#else
        g_record[KIND_DEBUG_MODULE] = KIND_PRESENT;
        g_record[KIND_DEBUG_HEADER] = KIND_PRESENT;
#endif
        // Look for one symbol that emit_debug_symbols may write a record
        // for.
        record_found = 0;
        i = 0;
        while (i < SYMBOL_BUCKETS) {
            if (g_symbol_buckets[i]) {
                symbol = g_symbol_buckets[i];
                for (;;) {
                    if (symbol->flags & SYMBOL_DEBUG) {
                        if ((symbol->flags &
                             (SYMBOL_ALIAS | SYMBOL_REGISTER)) ==
                            (SYMBOL_ALIAS | SYMBOL_REGISTER)) {
                            record_found = 1;
                            break;
                        }
                        if ((symbol->flags &
                             (SYMBOL_DEFINED | SYMBOL_IMPORT)) ==
                                SYMBOL_IMPORT &&
                            (signed char)symbol->used == 1) {
                            record_found = 1;
                            break;
                        }
                        if ((symbol->flags & SYMBOL_LABEL_MASK) ==
                            SYMBOL_DEFINED) {
                            owner = symbol->section;
                            if (!owner) {
                                record_found = 1;
                                break;
                            } else if ((owner->flags & SECTION_TYPE) !=
                                       SECTION_DUMMY) {
                                record_found = 1;
                                break;
                            }
                        }
                        if (symbol->flags & SYMBOL_SECTION) {
                            owner = symbol->section;
                            if (!owner) {
                                record_found = 1;
                                break;
                            } else if ((owner->flags & SECTION_TYPE) !=
                                       SECTION_DUMMY) {
                                record_found = 1;
                                break;
                            }
                        }
                        if (symbol->flags & SYMBOL_EQU) {
                            owner = symbol->section;
                            if (!owner) {
                                record_found = 1;
                                break;
                            } else if ((owner->flags & SECTION_TYPE) !=
                                       SECTION_DUMMY) {
                                record_found = 1;
                                break;
                            }
                        }
                    }
                    if (symbol->next) {
                        symbol = symbol->next;
                    } else {
                        break;
                    }
                }
            }
            if (record_found == 1) {
                break;
            }
            i++;
        }
        if (record_found == 1) {
            g_record[KIND_DEBUG_SYMBOLS] = KIND_PRESENT;
            g_record_kinds |= KIND_BIT(KIND_DEBUG_SYMBOLS);
        }
        if (g_line_count) {
            g_record[KIND_LINES] = KIND_PRESENT;
            g_record_kinds |= KIND_BIT(KIND_LINES);
        }
        g_record[KIND_DEBUG_FILES] = KIND_PRESENT;
        g_record_kinds |= KIND_BIT(KIND_DEBUG_MODULE) |
                          KIND_BIT(KIND_DEBUG_HEADER) | DEBUG_FILES_BIT;
    }
    checksum = record_checksum(g_record, KIND_TABLE_BYTES - 1);
    g_record[KIND_TABLE_BYTES - 1] = checksum;
    sent = object_write(g_record, 1, KIND_TABLE_BYTES, g_object_file);
    if (sent != KIND_TABLE_BYTES) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
    }
    g_record_length = 0;
}

#if defined(_MSC_VER)
#undef g_record
#undef g_record_length

// The originals reach the run's date, the object file's name and the
// entry point through the blocks that hold them.
#define g_module_stamp g_source_state.module_stamp
#define g_object_name g_file_state.object_name
#define g_has_entry g_module_entry.has_entry
#define g_entry_id g_module_entry.entry_id
#define g_entry_address g_module_entry.entry_address
#define g_entry_section g_module_entry.entry_section
#endif

// The attribute record's first byte, with ATTRIBUTES_LITTLE added for
// little-endian output.
#define ATTRIBUTES_BASE 0x20
#define ATTRIBUTES_LITTLE 8

void SHC_CDECL emit_attribute_record(void)
{
    unsigned char record[256], octets[8];
    asmsh_value_words entry_place;
    unsigned char code;
    int source, err, j, its_length, idx, i;
    const signed char *letters;

    code = ATTRIBUTES_BASE;
    if (g_byte_order == ENDIAN_LITTLE ||
        (!g_byte_order && (signed char)g_default_order == ENDIAN_LITTLE)) {
        code = (unsigned char)((signed char)code | ATTRIBUTES_LITTLE);
    }
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    APPEND_TO(ATTRIBUTE_RECORD, g_module_stamp, STAMP_BYTES);
    record[0] = 0;
    record[1] = 1;
    APPEND_TO(ATTRIBUTE_RECORD, record, 2);
    code = 0;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    // The format's version is "0200".
    record[0] = '0';
    record[1] = '2';
    APPEND_TO(ATTRIBUTE_RECORD, record, 2);
    record[0] = '0';
    record[1] = '0';
    APPEND_TO(ATTRIBUTE_RECORD, record, 2);
    code = g_processor_id;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    code = g_module_flags;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    code = g_address_bits;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    code = g_module_bits;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    code = g_target_unit;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    if ((signed char)g_has_entry == 1) {
        code = 1;
        APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
        record[0] = 0;
        record[1] = 0;
        APPEND_TO(ATTRIBUTE_RECORD, record, 2);
        record[0] = (unsigned char)((short)g_entry_id >> 8);
        record[1] = (unsigned char)g_entry_id;
        APPEND_TO(ATTRIBUTE_RECORD, record, 2);
        if ((signed char)g_module_flags & MODULE_BANKED) {
            for (j = 0; j < g_module_bits / 8; j++) {
                record[j] = 0;
            }
            APPEND_TO(ATTRIBUTE_RECORD, record,
                      (unsigned char)(g_module_bits / 8));
        }
        if (g_entry_section->flags & SECTION_LOCATED) {
            // R10's original stores the result, which nothing reads.
            err = value_subtract(&g_entry_address, &g_entry_section->base,
                                 &entry_place.value);
            (void)err;
        } else {
            entry_place.value.high = g_entry_address.high;
            entry_place.value.low = g_entry_address.low;
        }
        SPLIT_VALUE(entry_place.signed_words[j], j, idx, code, octets);
        TAKE_LOW_WORD(record[j], octets, j, source);
        APPEND_TO(ATTRIBUTE_RECORD, record, 4);
    } else {
        code = 0;
        APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    }
    code = 0;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    code = 0;
    APPEND_TO(ATTRIBUTE_RECORD, &code, 1);
    if (g_program_length) {
        record[0] = (unsigned char)g_program_length;
        its_length = g_program_length & 0xff;
        // R10's original steps j beside i, one ahead of it. With i alone, its
        // code is 16 bytes shorter.
        for (i = 0, j = 1; i < its_length; i++, j++) {
            record[j] = g_program_name[i];
        }
    } else {
        for (i = 0; g_object_name[i]; i++) {
        }
        // split_source_path gives the stem's length above the extension's.
        // The stem starts that far before the extension.
        j = split_source_path(g_object_name, i);
        its_length = ((unsigned int)j >> 8) & 0xff;
        j = i - ((j & 0xff) + its_length);
        record[0] = (unsigned char)its_length;
        for (idx = 0; idx < its_length; idx++) {
            record[idx + 1] = ((const unsigned char *)g_object_name)[j];
            j++;
        }
    }
    APPEND_TO(ATTRIBUTE_RECORD, record, (unsigned char)(its_length + 1));
    letters = g_unit_producer;
    its_length = *g_unit_producer & 0xff;
    for (i = 1; i <= its_length; i++) {
        record[i] = *++letters;
    }
    record[0] = *g_unit_producer;
    its_length = (signed char)record[0] & 0xff;
    APPEND_TO(ATTRIBUTE_RECORD, record, (unsigned char)(its_length + 1));
}

// The most characters of the object file's path the module record reads.
#define PATH_READ_LIMIT (PATH_NAME_BYTES - 1)

void SHC_CDECL emit_module_record(void)
{
    unsigned char stem[PATH_NAME_BYTES], path_buffer[PATH_NAME_BYTES];
    unsigned char record[256], code;
    int has_dot = 0;
    int text_size, j, stem_length, final_length, i, path_end;
    const unsigned char *at;
    int extension_size, source;

    if (g_record_length) {
        flush_record();
    }
    code = MODULE_BASE;
    APPEND_TO(MODULE_RECORD, &code, 1);
    record[0] = (unsigned char)(g_section_count >> 8);
    record[1] = (unsigned char)g_section_count;
    APPEND_TO(MODULE_RECORD, record, 2);
    if (g_import_count > 0xffff) {
        report_error(ASMSH_IMPORT_SYMBOL_OVERFLOW, NULL);
    }
    record[0] = (unsigned char)(g_import_count >> 8);
    record[1] = (unsigned char)g_import_count;
    APPEND_TO(MODULE_RECORD, record, 2);
    if (g_export_count > 0xffff) {
        report_error(ASMSH_EXPORT_SYMBOL_OVERFLOW, NULL);
    }
    record[0] = (unsigned char)(g_export_count >> 8);
    record[1] = (unsigned char)g_export_count;
    APPEND_TO(MODULE_RECORD, record, 2);
    path_end = 0;
    at = g_object_path;
    for (j = 0; j < PATH_READ_LIMIT; j++, at++) {
        path_buffer[j] = *at;
        if (!(signed char)*at) {
            break;
        }
        path_end++;
    }
    // Measure the path's final part, back to a ':' or a '\\', and its
    // extension, from its last dot.
    i = path_end;
    extension_size = 0;
    final_length = 0;
    for (; i > 0; i--) {
        final_length++;
        if ((signed char)path_buffer[i - 1] == ':' ||
            (signed char)path_buffer[i - 1] == '\\') {
            final_length--;
            break;
        } else if ((signed char)path_buffer[i - 1] == '.') {
            if (!has_dot) {
                extension_size = final_length;
            }
            has_dot = 1;
        }
    }
    source = path_end - final_length;
    stem_length = path_end - (source + extension_size);
    // R10's original steps j in the body. Moving that step into the for
    // beside source++ changes 40 bytes of R10's code.
    for (j = 0; j < stem_length; source++) {
        stem[j] = path_buffer[source];
        j++;
    }
    record[0] = (unsigned char)stem_length;
    for (j = 0; j < stem_length; j++) {
        record[j + 1] = stem[j];
    }
    text_size = (signed char)record[0] & 0xff;
    APPEND_TO(MODULE_RECORD, record, (unsigned char)(text_size + 1));
    stem[j] = 0;
    at = (const unsigned char *)g_assembler_name;
    text_size = *g_assembler_name & 0xff;
    for (j = 1; j <= text_size; j++) {
        record[j] = *++at;
    }
    record[0] = (unsigned char)g_assembler_name[0];
    text_size = (signed char)record[0] & 0xff;
    APPEND_TO(MODULE_RECORD, record, (unsigned char)(text_size + 1));
    APPEND_TO(MODULE_RECORD, g_module_stamp, STAMP_BYTES);
    code = 0;
    APPEND_TO(MODULE_RECORD, &code, 1);
}

// A section header record's first byte, for a section LOCATE didn't
// place.
#define SECTION_RELOCATABLE 0x40

// The type nibble of the attributes' first byte, and the bit there that
// COMMON sets.
#define TYPE_BYTE_COMMON 0x40
#define TYPE_BYTE_DATA 0x10

void SHC_CDECL emit_section_records(void)
{
    unsigned char text[256], record[256];
    const asmsh_symbol *sym;
    int source_byte;
    int byte_pos, n;
    int count;
    int sections, written_count;
    unsigned char code;
    const unsigned char *p;
    int result_code;
    asmsh_value_words section_bytes;
    asmsh_section *item;

    item = g_sections;
    sections = (int)(g_section_count & 0xffff);
    written_count = 0;
    while (written_count < sections) {
        if ((item->flags & SECTION_TYPE) != SECTION_DUMMY) {
            if (g_record_length) {
                flush_record();
            }
            if (!(item->flags & SECTION_LOCATED)) {
                code = SECTION_RELOCATABLE;
            } else {
                code = 0;
            }
            APPEND_TO(SECTION_HEADER_RECORD, &code, 1);
            if ((signed char)g_module_flags & MODULE_BANKED) {
                for (byte_pos = 0; byte_pos < g_module_bits / 8; byte_pos++) {
                    record[byte_pos] = 0;
                }
                APPEND_TO(SECTION_HEADER_RECORD, record,
                          (unsigned char)(g_module_bits / 8));
            }
            SPLIT_VALUE(VALUE_WORDS(item->base)->words[byte_pos], byte_pos, n,
                        code, text);
            TAKE_LOW_WORD(record[byte_pos], text, byte_pos, source_byte);
            APPEND_TO(SECTION_HEADER_RECORD, record, 4);
            if (!(item->flags & SECTION_LOCATED)) {
                SPLIT_VALUE(VALUE_WORDS(item->end)->words[byte_pos], byte_pos,
                            n, code, text);
            } else {
                if (item->base.high > item->end.high) {
                    report_error(ASMSH_INTERNAL_ERROR_913, NULL);
                }
                // R10's original compares the end's low word, read as one of
                // its words, before the address's, which VC4.0 at /Od does
                // only from this spelling.
                if (item->base.high == item->end.high &&
                    VALUE_WORDS(item->end)->words[1] < item->base.low) {
                    report_error(ASMSH_INTERNAL_ERROR_913, NULL);
                }
                // R10's original stores the result, which nothing reads.
                result_code = value_subtract(&item->end, &item->base,
                                             &section_bytes.value);
                (void)result_code;
                SPLIT_VALUE(section_bytes.signed_words[byte_pos], byte_pos, n,
                            code, text);
            }
            TAKE_LOW_WORD(record[byte_pos], text, byte_pos, source_byte);
            APPEND_TO(SECTION_HEADER_RECORD, record, 4);
            SPLIT_VALUE(VALUE_WORDS(item->alignment)->signed_words[byte_pos],
                        byte_pos, n, code, text);
            TAKE_LOW_WORD(record[byte_pos], text, byte_pos, source_byte);
            APPEND_TO(SECTION_HEADER_RECORD, record, 4);
            record[0] = (unsigned char)((int)item->flags >> 16);
            record[1] = (unsigned char)(item->flags >> 8);
            record[2] = (unsigned char)item->flags;
            if ((record[0] & TYPE_BYTE_COMMON) == TYPE_BYTE_COMMON) {
                record[0] = (unsigned char)((signed char)record[0] & 0xf);
                record[0] =
                    (unsigned char)((signed char)record[0] | TYPE_BYTE_DATA);
            }
            APPEND_TO(SECTION_HEADER_RECORD, record, 3);
            // Both originals read the length again after the copy. With one
            // read, R10's code is 15 bytes shorter and R26's 12.
            sym = item->name;
            record[0] = (unsigned char)sym->length;
            count = (short)sym->length & 0xff;
            p = sym->name;
            for (byte_pos = 1; byte_pos <= count; byte_pos++, p++) {
                record[byte_pos] = *p;
            }
            count = (short)sym->length & 0xff;
            APPEND_TO(SECTION_HEADER_RECORD, record,
                      (unsigned char)(count + 1));
            written_count++;
        }
        item = item->next;
        if (!item) {
            break;
        }
    }
}

// An import's entry: its kind byte, then its counted name. A name longer
// than LONG_NAME_BYTES goes after its head in a call of its own.
#define IMPORT_ENTRY 0xc0
#define LONG_NAME_BYTES 32

void SHC_CDECL emit_import_records(void)
{
    asmsh_symbol *symbol;
    const unsigned char *name;
    unsigned char entry[256];
    int bucket_number, n, size, filled;

    if (g_record_length != 0) {
        flush_record();
    }
    bucket_number = 0;
    while (bucket_number < SYMBOL_BUCKETS) {
        if (g_symbol_buckets[bucket_number]) {
            symbol = g_symbol_buckets[bucket_number];
            for (;;) {
                if ((symbol->flags & (SYMBOL_DEFINED | SYMBOL_IMPORT)) ==
                        SYMBOL_IMPORT &&
                    (signed char)symbol->used == 1) {
                    filled = 0;
                    size = symbol->length & 0xff;
                    entry[filled++] = IMPORT_ENTRY;
                    if (size > LONG_NAME_BYTES) {
                        APPEND_TO(IMPORT_RECORD, entry, 1);
                        filled = 0;
                    }
                    entry[filled++] = (unsigned char)symbol->length;
                    name = symbol->name;
                    for (n = 0; n < size; n++) {
                        entry[filled + n] = *name++;
                    }
                    APPEND_TO(IMPORT_RECORD, entry,
                              (unsigned char)(filled + size));
                }
                if (symbol->next) {
                    symbol = symbol->next;
                } else {
                    break;
                }
            }
        }
        bucket_number++;
    }
}

// An export's entry: its section's id, or 0, then EXPORT_IN_SECTION and its
// offset there, or EXPORT_CONSTANT, a count of 4 and its value. Its counted
// name follows.
#define EXPORT_IN_SECTION 0x20
#define EXPORT_CONSTANT 0x40

void SHC_CDECL emit_export_records(void)
{
    asmsh_symbol *symbol;
    const asmsh_section *target;
    asmsh_value_words address;
    unsigned char block[256], octets[256];
    int size, k, entry_at, m, position, table_at;
    short listed;
    unsigned char scratch;
    const unsigned char *letters;

    if (g_record_length != 0) {
        flush_record();
    }
    g_record[1] = 0;
    for (table_at = 0; table_at < SYMBOL_BUCKETS; table_at++) {
        symbol = g_symbol_buckets[table_at];
        while (symbol) {
            if ((symbol->flags & SYMBOL_EXPORT) &&
                ((symbol->flags & SYMBOL_LABEL_MASK) == SYMBOL_DEFINED ||
                 (symbol->flags & SYMBOL_EQU))) {
                target = symbol->section;
                if (!target) {
                    listed = 1;
                } else if ((target->flags & SECTION_TYPE) != SECTION_DUMMY) {
                    listed = 1;
                } else {
                    listed = 0;
                }
                if (listed == 1) {
                    // Both originals test target again for each part of the
                    // entry. With one test, R10's code is 30 bytes shorter
                    // and R26's 22.
                    entry_at = 0;
                    if (target) {
                        block[entry_at++] =
                            (unsigned char)((short)symbol->section_id >> 8);
                        block[entry_at++] = (unsigned char)symbol->section_id;
                    } else {
                        block[entry_at++] = 0;
                        block[entry_at++] = 0;
                    }
                    if (!target) {
                        block[entry_at] = EXPORT_CONSTANT;
                    } else {
                        block[entry_at] = EXPORT_IN_SECTION;
                    }
                    entry_at++;
                    if (!target) {
                        address.value.high = symbol->value.high;
                        address.value.low = symbol->value.low;
                    } else {
                        value_subtract(&symbol->value, &target->base,
                                       &address.value);
                    }
                    SPLIT_VALUE(address.signed_words[k], k, m, scratch, octets);
                    if (!target) {
                        TAKE_LOW_WORD(block[k + entry_at + 1], octets, k,
                                      position);
                        block[entry_at] = 4;
                        entry_at += 5;
                    } else {
                        TAKE_LOW_WORD(block[k + entry_at], octets, k, position);
                        entry_at += 4;
                    }
                    size = symbol->length & 0xff;
                    if (size > LONG_NAME_BYTES) {
                        APPEND_TO(EXPORT_RECORD, block,
                                  (unsigned char)entry_at);
                        entry_at = 0;
                    }
                    block[entry_at++] = (unsigned char)symbol->length;
                    letters = symbol->name;
                    for (k = 0; k < size; k++) {
                        block[k + entry_at] = *letters;
                        letters++;
                    }
                    entry_at += size;
                    APPEND_TO(EXPORT_RECORD, block, (unsigned char)entry_at);
                }
            }
            symbol = symbol->next;
        }
    }
}

// The most bytes of a path the dependency record holds.
#define DEPENDENCY_PATH_BYTES 251

void SHC_CDECL emit_dependency_record(void)
{
    unsigned char buffer[256], current_path[256];
    int file_length, directory_length;
    asmsh_source_file *file;

    if (g_record_length != 0) {
        flush_record();
    }
    g_record[0] = DEPENDENCY_RECORD | RECORD_LAST;
    g_record_length = RECORD_HEAD;
    buffer[0] = 0x10;
    buffer[1] = 1;
    APPEND_TO(DEPENDENCY_RECORD, buffer, 2);
    buffer[0] = (unsigned char)((short)g_source_count >> 8);
    buffer[1] = (unsigned char)g_source_count;
    APPEND_TO(DEPENDENCY_RECORD, buffer, 2);
    // Each path follows the current directory's, which is always empty.
    current_path[0] = 0;
    directory_length = (int)strlen((const char *)current_path);
    for (file = g_source_files; file; file = file->next) {
        buffer[0] = 0;
        APPEND_TO(DEPENDENCY_RECORD, buffer, 1);
        file_length = file->length + directory_length;
        if (file_length > DEPENDENCY_PATH_BYTES) {
            buffer[0] = DEPENDENCY_PATH_BYTES;
            copy_bytes(current_path, buffer + 1, directory_length);
            copy_bytes(file->path, &buffer[directory_length + 1],
                       DEPENDENCY_PATH_BYTES - directory_length);
            file_length = DEPENDENCY_PATH_BYTES;
        } else {
            buffer[0] = (unsigned char)file_length;
            copy_bytes(current_path, buffer + 1, directory_length);
            copy_bytes(file->path, &buffer[directory_length + 1], file_length);
        }
        APPEND_TO(DEPENDENCY_RECORD, buffer, (unsigned char)(file_length + 1));
    }
    buffer[0] = 0;
    buffer[1] = 0;
    APPEND_TO(DEPENDENCY_RECORD, buffer, 2);
}
