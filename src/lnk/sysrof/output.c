// The SYSROF outputs a link writes from its input sections: the object, with
// or without its imports and exports, and the debug file.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// Whether output_rof_debug_records found an input with debug records, and
// marked the debug byte of the kind table.
#define HAS_DEBUG_RECORDS g_rof_header[ROF_KIND_DEBUG]

// Write the end record, its checksum 0xfd included. Then rewind and write the
// kind table, with the output's kinds and its checksum, over
// write_rof_header's placeholder.
#define END_RECORDS()                                                          \
    do {                                                                       \
        g_library_data[0] = END_RECORD | RECORD_LAST;                          \
        g_library_data[1] = RECORD_OVERHEAD;                                   \
        g_library_data[2] = 0xfd;                                              \
        write_record(g_library_data, 1);                                       \
        stock_rewind(g_object_file);                                           \
        write_record(g_rof_header, 0);                                         \
    } while (0)

// Copy the output's path into path, cut it after its last '.', and append
// g_dbg_extension. finish_command has given the output an extension, so the
// path holds a '.'. id is left holding g_output_id.
#define DEBUG_PATH()                                                           \
    do {                                                                       \
        id = g_output_id;                                                      \
        strcpy(path, g_string_table + id);                                     \
        for (i = 0; path[i]; ++i) {                                            \
        }                                                                      \
        while (path[i] != '.' && i > 0)                                        \
            --i;                                                               \
        path[i + 1] = 0;                                                       \
        strcat(path, g_dbg_extension);                                         \
    } while (0)

// Write the record being built in g_library_data, its length the bytes up to
// cursor and the checksum's.
#define WRITE_ROF(cursor)                                                      \
    do {                                                                       \
        g_library_data[1] = ROF_RECORD_BYTES(cursor);                          \
        write_record(g_library_data, 0);                                       \
    } while (0)

// Write the record being built as type, without RECORD_LAST, so that the next
// record continues it. Then start that record as type with RECORD_LAST.
#define SPLIT_ROF(cursor, type)                                                \
    do {                                                                       \
        g_library_data[0] = type;                                              \
        WRITE_ROF(cursor);                                                     \
        LNK_START_ROF(cursor, RECORD_LAST | type);                             \
    } while (0)

// Write the record being built without RECORD_LAST, so that the next
// continues it. Then start the next as type.
#define SPLIT_SYMBOL(type)                                                     \
    do {                                                                       \
        g_library_data[0] &= RECORD_TYPE;                                      \
        WRITE_ROF(p);                                                          \
        LNK_START_ROF(p, type);                                                \
    } while (0)

// Write an export's section number, its kind and its value. An
// EXPORT_CONSTANT's value is the counted constant at value. Any other kind's
// value is its offset, as write_field writes it.
#define EXPORT_VALUE()                                                         \
    do {                                                                       \
        write_be16(&p, info->section);                                         \
        *p++ = kind;                                                           \
        if (kind == EXPORT_CONSTANT) {                                         \
            copy_block(value, p, *value + 1);                                  \
            p += (unsigned char)*value + 1;                                    \
        } else                                                                 \
            write_field(&p, info->offset);                                     \
    } while (0)

// An extra export's bytes before its name: a 2-byte section, its kind
// EXPORT_CONSTANT, the constant's length 4, the 4-byte constant 0, and the
// name's length.
#define EXTRA_EXPORT_BYTES 9

// Set the part's length, and write it to g_object_file with its checksum.
// Append the same bytes to g_side_prefix, where the sidecar starts.
#define WRITE_ATTRIBUTE()                                                      \
    do {                                                                       \
        g_library_data[1] = ROF_RECORD_BYTES(p);                               \
        write_record(g_library_data, 0);                                       \
        copy_block(g_library_data, g_side_prefix + g_side_prefix_size,         \
                   p - g_library_data + 1);                                    \
        g_side_prefix_size += p - g_library_data + 1;                          \
    } while (0)

// START_ATTRIBUTE starts a part of the attribute record, ATTRIBUTE_RECORD with
// RECORD_LAST, with p past its length byte. CONTINUE_ATTRIBUTE writes the part
// so far without RECORD_LAST, so that the next part continues it, and starts
// that part.
#define START_ATTRIBUTE()                                                      \
    do {                                                                       \
        p = g_library_data;                                                    \
        *p++ = ATTRIBUTE_RECORD | RECORD_LAST;                                 \
        ++p;                                                                   \
    } while (0)
#define CONTINUE_ATTRIBUTE()                                                   \
    do {                                                                       \
        g_library_data[0] = ATTRIBUTE_RECORD;                                  \
        WRITE_ATTRIBUTE();                                                     \
        START_ATTRIBUTE();                                                     \
    } while (0)

void SHC_CDECL output_rof_object(void)
{
    const char *path, *dir, *out;
    void *in;
    const char *converted;
    int id, converted_id;
    const char *temp;
    void *dest;

    memset(g_rof_header, 0, ROF_HEADER_BYTES);
    BEGIN_OUTPUT(g_temp_ext, 0);
    g_rof_imports = 1;
    g_rof_exports = 1;
    output_rof_headers();
    output_rof_sections(g_rof_header);
    if ((OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF && g_debug == LNK_OPTION_ON) ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_DEBUG ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_DEBUG_1 ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_DEBUG_INDEX ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_MIXED_INDEX) {
        output_rof_debug_records();
    }
    END_RECORDS();
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF &&
        ((!HAS_DEBUG_RECORDS && g_debug == LNK_OPTION_ON) ||
         (!HAS_DEBUG_RECORDS && g_enable_sdebug == 1))) {
        report_error(LNK_NO_DEBUG_INFORMATION, 0, 0, 0);
    }
    FINISH_OUTPUT(0);
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_INDEX ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_DEBUG_INDEX ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_ROF_MIXED_INDEX) {
        emit_sidecar();
    }
}

void SHC_CDECL output_rof_pair(void)
{
    output_rof_absolute();
    if (g_debug != LNK_OPTION_OFF) {
        output_rof_debug_file();
    }
}

void SHC_CDECL output_rof_absolute(void)
{
    const char *temp, *path, *dir, *out, *converted;
    int id;
    void *in, *dest;
    int converted_id;

    memset(g_rof_header, 0, ROF_HEADER_BYTES);
    BEGIN_OUTPUT(g_temp_ext, 0);
    g_rof_imports = 0;
    g_rof_exports = 0;
    output_rof_headers();
    output_rof_sections(g_rof_header);
    END_RECORDS();
    FINISH_OUTPUT(0);
}

void SHC_CDECL output_rof_debug_file(void)
{
    char path[4100];
    const char *dir, *temp, *out;
    unsigned short i;
    int id, converted_id;
    void *in, *dest;

#if SHC_VC4
    // VC4.1 builds R10's output_rof_object, output_rof_absolute and
    // output_rof_debug_file only with the addresses of g_output_id and
    // g_string_table taken in this file. It then loads each afresh at
    // DEBUG_PATH, as R10's original does.
    (void)&g_output_id;
    (void)&g_string_table;
#endif
    memset(g_rof_header, 0, ROF_HEADER_BYTES);
    DEBUG_PATH();
    // BEGIN_NAMED_OUTPUT sets converted_id only for an ELF output, and
    // nothing here reads it. The sizeof keeps the host compiler from calling
    // it unused.
    (void)sizeof(converted_id);
    BEGIN_NAMED_OUTPUT(g_temp_ext, 0);
    g_rof_imports = 0;
    g_rof_exports = 1;
    output_rof_headers();
    output_rof_debug_records();
    END_RECORDS();
    if (!HAS_DEBUG_RECORDS && g_enable_sdebug == 1) {
        report_error(LNK_NO_DEBUG_INFORMATION, 0, 0, 0);
    }
    CLOSE_OUTPUT();
    temp = g_string_table + id;
    DEBUG_PATH();
    out = path;
    PUBLISH_OUTPUT();
}

void SHC_CDECL output_rof_headers(void)
{
    int i, id, number, count;
    lnk_input *input;
    lnk_module *module;
    lnk_input_section *section;

    g_rof_extra_count = 0;
    if (g_exclude == LNK_OPTION_ON && g_form != LNK_FORM_RELOCATABLE) {
        chain_rof_extras();
    }
    write_rof_header();
    emit_rof_attributes();
    count = g_input_count;
    for (i = 0, input = g_input_table; i < count; ++i, ++input) {
        if (input->exchange != 1) {
            for (id = input->first_module; id != -1; id = module->next) {
                module = &g_module_table[id];
                g_rof_module_id = id;
                output_rof_module(module);
                if ((g_debug_format == LNK_WRITE_ROF_INDEX ||
                     g_debug_format == LNK_WRITE_ROF_MIXED_INDEX) &&
                    module->dependencies != -1) {
                    copy_rof_dependencies(input, module);
                }
                for (number = module->first_section; number != -1;
                     number = section->next) {
                    section = &g_input_sections[number];
                    output_rof_section(section);
                }
                if (module->imports && g_rof_imports) {
                    output_rof_imports();
                }
                if ((module->exports ||
                     (!module->number && g_rof_extra_count)) &&
                    g_rof_exports) {
                    output_rof_exports();
                }
            }
        }
    }
}

void SHC_CDECL chain_rof_extras(void)
{
    int count = g_symbol_count;
    int i;
    lnk_symbol *symbol = g_symbol_table, *last;

#if !defined(_MSC_VER)
    // last is read only once a symbol is chained, which sets it. The native
    // compiler can't see that, and would warn of an unset value.
    last = NULL;
#endif
    g_rof_extra_head = -1;
    for (i = 0; i < count; i++, symbol++) {
        if ((symbol->state & (SYMBOL_DEFINED | SYMBOL_REFERENCED |
                              SYMBOL_IMPORT_USED | SYMBOL_DEFINE_APPLIED)) ==
            SYMBOL_REFERENCED) {
            ++g_rof_extra_count;
            if (g_rof_extra_head == -1) {
                g_rof_extra_head = i;
            } else {
                last->module = i;
            }
            last = symbol;
        }
    }
    if (g_rof_extra_count) {
        last->module = -1;
    }
}

void SHC_CDECL write_rof_header(void)
{
    // VC4.1 builds R10's header only by stepping p. It branches to store
    // 32 or 33, then stores 0 through EAX. The indexed stores make it store
    // 0 first and pick the length without a branch, by SBB. VC5.0 builds
    // R26's code only from the indexed stores, with SETNE into AL. Through
    // p, it uses CL.
#if SHC_VC4
    unsigned char *p;

    p = g_rof_header;
    *p++ = KIND_TABLE_RECORD | RECORD_LAST;
    if ((char)(g_rof_version >> 16) == '1') {
        *p++ = 32;
    } else {
        *p++ = 33;
    }
    *p = 0;
#else
    char len;

    g_rof_header[0] = KIND_TABLE_RECORD | RECORD_LAST;
    if ((char)(g_rof_version >> 16) == '1') {
        len = 32;
    } else {
        len = 33;
    }
    g_rof_header[1] = (unsigned char)len;
    g_rof_header[2] = 0;
#endif
    write_record(g_rof_header, 1);
}

void SHC_CDECL emit_rof_attributes(void)
{
    unsigned char *p, flags;
    unsigned char *name;
    int i, length, id;
    char basename[256];
    char *src;

    g_side_prefix_size = 0;
    g_rof_header[ROF_KIND_ATTRIBUTES] = ROF_KIND_HELD;
    if (g_form == LNK_FORM_RELOCATABLE) {
        if (g_elf_endian == 1) {
            g_rof_mode = ROF_MODE_LITTLE_ENDIAN;
        } else {
            g_rof_mode = ROF_MODE_BIG_ENDIAN;
        }
    } else {
        g_rof_mode = 0;
    }
    if (g_debug_format == LNK_WRITE_SYSROFPLUS_SIDECAR ||
        g_debug_format == LNK_WRITE_SYSROFPLUS) {
        g_output_modules = 1;
    }
    resolve_entry();

    // R26's original loads the offset before g_string_table, here and for each
    // name below. VC5.0 does so only through id. With one sum here, the
    // function is 3 bytes longer.
    id = g_output_id;
    src = g_string_table + id;
    i = 0;
    while (*src) {
        ++i;
        ++src;
    }
    while (i >= 0 && *src != ':' && *src != '\\') {
        --i;
#if !defined(_MSC_VER)
        // With no directory in the name, the originals step src to the byte
        // before it and back. The native build stops at its start.
        if (i < 0) {
            break;
        }
#endif
        --src;
    }
    length = 0;
#if !defined(_MSC_VER)
    if (i >= 0)
#endif
        ++src;
    while (*src != '.') {
#if !defined(_MSC_VER)
        // The originals copy until a '.', past the name's end or basename's
        // 256 bytes if need be. The native build stops at either.
        if (!*src || length == (int)sizeof(basename) - 1) {
            break;
        }
#endif
        basename[length++] = *src;
        ++src;
    }
    basename[length] = 0;
    if (length > NAME_LIMIT) {
        length = NAME_LIMIT;
    }
    id = resize_table(LNK_STRING_TABLE, length + 2);
    src = g_string_table + id;
    *src++ = (char)length;
    copy_block(basename, src, length);
    src[length] = 0;
    g_rof_basename = id;
    START_ATTRIBUTE();
    *p++ = (unsigned char)g_rof_mode;
    copy_block(g_linker_date, p, DATE_SIZE);
    p += DATE_SIZE;
    write_be16(&p, (unsigned short)g_output_modules);
    *p++ = (unsigned char)g_rof_revision;
    write_be32(&p, g_rof_version);
    *p++ = (unsigned char)g_cpu_code;
    flags = 0;
    if (g_banked_address == 1) {
        flags = ATTRIBUTE_BANKED;
    }
    flags |=
        (unsigned char)((unsigned int)g_field_width << ATTRIBUTE_WIDTH_SHIFT);
    *p++ = flags;
    *p++ = (unsigned char)g_address_width;
    *p++ = (unsigned char)g_bank_width;
    *p++ = (unsigned char)g_bank_shift;
    *p++ = (unsigned char)g_has_entry;
    if (g_has_entry == 1) {
        if (g_form == LNK_FORM_RELOCATABLE) {
            write_be16(&p, g_entry_module);
            write_be16(&p, g_entry_section);
        }
        if (g_banked_address == 1) {
            *p++ = (unsigned char)g_entry_bank;
        }
        write_field(&p, g_entry_address);
    }

    id = g_rof_name1;
    name = (unsigned char *)g_string_table + id;
    copy_block(name, p, *name + 1);
    p += *name + 1;
    id = g_rof_name2;
    name = (unsigned char *)g_string_table + id;
    copy_block(name, p, *name + 1);
    p += *name + 1;
    id = g_rof_basename;
    name = (unsigned char *)g_string_table + id;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) > RECORD_LIMIT) {
        CONTINUE_ATTRIBUTE();
    }
    copy_block(name, p, *name + 1);
    p += *name + 1;
    id = g_machine_id;
    name = (unsigned char *)g_string_table + id;
    if (ROF_RECORD_BYTES(p) + *name + 1 > RECORD_LIMIT) {
        CONTINUE_ATTRIBUTE();
    }
    copy_block(name, p, *name + 1);
    p += *name + 1;
    WRITE_ATTRIBUTE();
}

void SHC_CDECL output_rof_module(const lnk_module *module)
{
    unsigned char *p, *name;

    g_rof_header[ROF_KIND_MODULE] = ROF_KIND_HELD;
    LNK_START_ROF(p, MODULE_RECORD | RECORD_LAST);
    *p++ = 0;
    write_be16(&p, module->section_count);
    if (g_rof_imports) {
        write_be16(&p, module->imports);
    } else {
        write_be16(&p, 0);
    }
    if (g_rof_exports) {
        if (!module->number) {
            write_be16(&p, module->exports + g_rof_extra_count);
        } else {
            write_be16(&p, module->exports);
        }
    } else {
        write_be16(&p, 0);
    }
    name = (unsigned char *)g_string_table + module->name;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) > RECORD_LIMIT) {
        SPLIT_ROF(p, MODULE_RECORD);
    }
    copy_block(name, p, ROF_NAME_BYTES(name));
    p += ROF_NAME_BYTES(name);
    name = (unsigned char *)g_string_table + module->producer;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) + MODULE_TRAILER_SIZE >
        RECORD_LIMIT) {
        SPLIT_ROF(p, MODULE_RECORD);
    }
    copy_block(name, p, *name + 1);
    p += *name + 1;
    copy_block(module->date, p, DATE_SIZE);
    p += DATE_SIZE;
    *p++ = LINKER_NAME_SIZE;
    copy_block(g_linker_name, p, LINKER_NAME_SIZE);
    p += LINKER_NAME_SIZE;
    copy_block(g_linker_date, p, DATE_SIZE);
    p += DATE_SIZE;
    WRITE_ROF(p);
}

void SHC_CDECL output_rof_section(const lnk_input_section *section)
{
    lnk_output_section *output;
    int *map = g_section_map;
    unsigned char *p, *name;
    int address;

    g_rof_header[ROF_KIND_SECTIONS] = ROF_KIND_HELD;
    output = &g_output_sections[map[section->output]];
    LNK_START_ROF(p, SECTION_HEADER_RECORD | RECORD_LAST);
    if (g_form != LNK_FORM_RELOCATABLE &&
        (output->attributes & TYPE_MASK) != TYPE_DUMMY) {
        *p++ = 0;
    } else {
        *p++ = (unsigned char)(output->number >> 8);
    }
    address = section->address;
    if (g_banked_address == 1) {
        *p++ = (unsigned char)(address >> BANK_SHIFT);
        address &= OFFSET_MASK;
    }
    write_field(&p, address);
    write_field(&p, section->size);
    write_field(&p, section->alignment);
    *p++ = (unsigned char)output->attributes;
    *p++ = (unsigned char)output->permissions;
    *p++ = (unsigned char)output->flags;
    name = (unsigned char *)g_string_table + output->name;
    if (ROF_RECORD_BYTES(p) + ROF_NAME_BYTES(name) > RECORD_LIMIT) {
        SPLIT_ROF(p, SECTION_HEADER_RECORD);
    }
    copy_block(name, p, ROF_NAME_BYTES(name));
    p += ROF_NAME_BYTES(name);
    WRITE_ROF(p);
}

void SHC_CDECL output_rof_imports(void)
{
    unsigned char *p, *name;
    lnk_import *import;
    lnk_symbol *symbol;
    lnk_module *module;
    int count, i;
    int length;

    g_rof_header[ROF_KIND_IMPORTS] = ROF_KIND_HELD;
    module = &g_module_table[g_rof_module_id];
    count = module->imports;
    import = &g_import_table[module->first_import];
    p = g_library_data;
    *p = IMPORT_RECORD | RECORD_LAST;
    p += RECORD_DATA_OFFSET;
    for (i = 0; i < count; i++, import++) {
        symbol = &g_symbol_table[import->symbol];
        name = (unsigned char *)g_string_table + symbol->name;
        length = *name + 2;
        // Both originals copy the name in each branch. With one copy after the
        // branches, the function is 29 bytes shorter in R10 and 16 in R26.
        if (length + RECORD_OVERHEAD > RECORD_LIMIT) {
            if (i) {
                SPLIT_SYMBOL(IMPORT_RECORD | RECORD_LAST);
            }
            *p++ = (unsigned char)symbol->attributes;
            SPLIT_SYMBOL(IMPORT_RECORD | RECORD_LAST);
            copy_block(name, p, *name + 1);
            p += *name + 1;
        } else {
            if (p + length >= g_library_data + RECORD_LIMIT) {
                SPLIT_SYMBOL(IMPORT_RECORD | RECORD_LAST);
            }
            *p++ = (unsigned char)symbol->attributes;
            copy_block(name, p, *name + 1);
            p += *name + 1;
        }
    }
    WRITE_ROF(p);
}

void SHC_CDECL output_rof_exports(void)
{
    int id, number, i, count, length, index;
    int *entry;
    lnk_module *module;
    lnk_symbol *symbol;
    lnk_symbol_info *info;
    unsigned char *p, *name, kind;
    signed char *value;

    g_rof_header[ROF_KIND_EXPORTS] = ROF_KIND_HELD;
    id = g_rof_module_id;
    // id holds the same index. With id here, VC5.0 loads it straight into EBX.
    // R26 loads it into EAX first, then copies it to EBX.
    module = &g_module_table[g_rof_module_id];
    count = module->exports;
    number = module->number;
#if !defined(_MSC_VER)
    // When this is called for the extra exports alone, the module has no
    // exports for first_export to index. The native build leaves entry NULL
    // rather than form that pointer.
    entry = count ? &g_export_table[module->first_export] : NULL;
#else
    entry = &g_export_table[module->first_export];
#endif
    LNK_START_ROF(p, EXPORT_RECORD | RECORD_LAST);
    for (i = 0; i < count; ++entry, ++i) {
        index = *entry;
        symbol = &g_symbol_table[index];
        info = &g_symbol_aux_table[index];
        while (id != symbol->module ||
               (symbol->state & SYMBOL_EXPORT_WRITTEN)) {
            index = symbol->first;
            symbol = &g_symbol_table[index];
            info = &g_symbol_aux_table[index];
        }
        symbol->state |= SYMBOL_EXPORT_WRITTEN;
        kind = info->kind & EXPORT_KIND_MASK;
        if (kind == EXPORT_CONSTANT) {
            value = &symbol->size;
            length = (unsigned char)*value + EXPORT_ENTRY_VALUE_OFFSET + 1;
        } else {
            length = g_field_width + EXPORT_ENTRY_VALUE_OFFSET;
        }
        name = (unsigned char *)g_string_table + symbol->name;
        length += *name + 1;
        // The name is copied in each branch, as in output_rof_imports.
        if (length + RECORD_OVERHEAD > RECORD_LIMIT) {
            if (p != g_library_data + RECORD_DATA_OFFSET) {
                SPLIT_SYMBOL(EXPORT_RECORD | RECORD_LAST);
            }
            EXPORT_VALUE();
            SPLIT_SYMBOL(EXPORT_RECORD | RECORD_LAST);
            copy_block(name, p, *name + 1);
            p += *name + 1;
        } else {
            if (p + length >= g_library_data + RECORD_LIMIT) {
                SPLIT_SYMBOL(EXPORT_RECORD | RECORD_LAST);
            }
            EXPORT_VALUE();
            copy_block(name, p, *name + 1);
            p += *name + 1;
        }
    }
    if (!number && g_rof_extra_count) {
        index = g_rof_extra_head;
        while (index != -1) {
            symbol = &g_symbol_table[index];
            name = (unsigned char *)g_string_table + symbol->name;
            if (p + *name + EXTRA_EXPORT_BYTES >=
                g_library_data + RECORD_LIMIT) {
                SPLIT_SYMBOL(EXPORT_RECORD | RECORD_LAST);
            }
            write_be16(&p, 0);
            *p++ = EXPORT_CONSTANT;
            *p++ = 4;
            write_be32(&p, 0);
            copy_block(name, p, *name + 1);
            p += *name + 1;
            index = symbol->module;
            symbol->module = -1;
        }
    }
    WRITE_ROF(p);
}

void SHC_CDECL copy_rof_dependencies(const lnk_input *input,
                                     const lnk_module *module)
{
    const char *path;
    int error;

    g_rof_header[ROF_KIND_DEPENDENCIES] = ROF_KIND_HELD;
    path = g_string_table + input->name;
    g_record_file = stock_fopen(path, g_elf_read_mode);
    if (!g_record_file) {
        report_error(LNK_CANNOT_OPEN, path, 0, 0);
        fatal_exit();
    }
    if (stock_fseek(g_record_file, module->dependencies, FILE_START)) {
        report_error(LNK_CANNOT_READ, path, 0, 0);
        fatal_exit();
    }
    error = read_record(g_library_data);
    if (error) {
        report_error(error, path, 0, 0);
        fatal_exit();
    }
    while ((g_library_data[0] & RECORD_TYPE) == DEPENDENCY_RECORD) {
        write_record(g_library_data, 1);
        error = read_record(g_library_data);
        if (error) {
            report_error(error, path, 0, 0);
            fatal_exit();
        }
    }
    if (stock_fclose(g_record_file)) {
        report_error(LNK_CANNOT_CLOSE, path, 0, 0);
        fatal_exit();
    }
}

void SHC_CDECL output_rof_selection(int module, int section)
{
    unsigned char record[8], *p;

    g_rof_output_header[ROF_KIND_SELECTIONS] = ROF_KIND_HELD;
    p = record;
    *p++ = SELECTION_RECORD | RECORD_LAST;
    *p++ = SELECTION_RECORD_BYTES;
    write_be16(&p, module);
    write_be16(&p, section);
    write_record(record, 0);
}

void SHC_CDECL advance_rof_record(unsigned char **p, const char *path)
{
    int error;

    if (*p == g_library_data + g_library_data[1] - 1) {
        write_record(g_library_data, 0);
        error = read_record(g_library_data);
        if (error) {
            report_error(error, path, 0, 0);
            fatal_exit();
        }
        *p = g_library_data + RECORD_DATA_OFFSET;
    }
}
