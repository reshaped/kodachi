// An input's records, read in order: its header, attributes, modules and
// section headers, with the names, dates and paths they carry.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_layout.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_symbols.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// A Shift-JIS lead byte, which the second byte of its character follows.
#define SJIS_LEAD(c)                                                           \
    (((c) >= 0x81 && (c) <= 0x9f) || ((c) >= 0xe0 && (c) <= 0xef))

// Report the program error 655, and exit.
#define BAD_PATH()                                                             \
    do {                                                                       \
        report_error(LNK_PROGRAM_ERROR, g_path_error, 0, 0);                   \
        fatal_exit();                                                          \
    } while (0)

// Copy the directory at dir to g_path_pos and end it with a backslash, if it
// lacks one. g_path_pos is left past them. A 0x5c that trails a Shift-JIS
// lead byte is no backslash.
#define COPY_DIR()                                                             \
    do {                                                                       \
        slash = 0;                                                             \
        for (;;) {                                                             \
            *g_path_pos = *dir;                                                \
            c = (unsigned char)*g_path_pos;                                    \
            if (!c) {                                                          \
                break;                                                         \
            }                                                                  \
            if (SJIS_LEAD(c)) {                                                \
                CHECK_TRAIL(dir);                                              \
                ++g_path_pos;                                                  \
                ++dir;                                                         \
                *g_path_pos = *dir;                                            \
                slash = 0;                                                     \
            } else {                                                           \
                slash = c == '\\';                                             \
            }                                                                  \
            ++g_path_pos;                                                      \
            ++dir;                                                             \
        }                                                                      \
        if (!slash) {                                                          \
            *g_path_pos = '\\';                                                \
            ++g_path_pos;                                                      \
        }                                                                      \
    } while (0)

// The native build refuses a lead byte that ends the directory. The originals
// take the terminator as its trail and copy on past it.
#if !defined(_MSC_VER)
#define CHECK_TRAIL(p)                                                         \
    do {                                                                       \
        if (!(p)[1]) {                                                         \
            BAD_PATH();                                                        \
        }                                                                      \
    } while (0)
#else
#define CHECK_TRAIL(p) ((void)0)
#endif

void SHC_CDECL process_inputs(int start, int count)
{
    int name, j, k, index, format, debug, error, modules, sections, skipped;
    int loaded;
    short keep;
    lnk_rof_input current;
    lnk_input *input;
    lnk_module *module;
    const char *path;
    void *file;

#if !defined(_MSC_VER)
    // Each input sets path and debug before it reads them. The native
    // compiler can't see that, and would warn of an unset value.
    path = 0;
    debug = 0;
#endif
    // The modules selected from one library are consecutive inputs. Each but
    // the last holds the next one's g_input_table index in its index field,
    // and the last holds -1. They share one open file and one g_input_index
    // until the last is read.
    g_input_index.records = 0;
    g_input_index.header = 0;
    g_input_index.entries = 0;
    g_input_index.names = 0;
    keep = 0;
    g_rof_input = &current;
    loaded = 0;
    for (index = start; count > 0; --count, ++index) {
        input = &g_input_table[index];
        input->first_module = -1;
        g_rof_input->index = index;
        if (input->kind == INPUT_FILE ||
            (input->kind == INPUT_MODULE && !keep)) {
            name = input->name;
            g_rof_input->name = name;
            path = g_string_table + name;
            g_record_file = stock_fopen(path, g_elf_read_mode);
            if (!g_record_file) {
                rof_input_error(LNK_CANNOT_OPEN);
            }
        }
        if (input->kind == INPUT_MODULE &&
            stock_fseek(g_record_file, input->position, FILE_START)) {
            report_error(LNK_CANNOT_READ, path, 0, 0);
            fatal_exit();
        }
        keep = input->index != -1;
        read_rof_header();
        format = rof_format();
        input->format = format;
        modules = read_rof_attributes(&debug);
        if (format == 0 || format == 1) {
            if ((input->kind == INPUT_MODULE && input->indexed == 1 &&
                 !loaded) ||
                (input->kind == INPUT_FILE && debug == DEBUG_FROM_RCT)) {
                if (input->kind == INPUT_FILE) {
                    sidecar_path(path, g_sidecar_path, SIDECAR_RCT);
                } else {
                    sidecar_path(path, g_sidecar_path, SIDECAR_LCT);
                }
                file = stock_fopen(g_sidecar_path, g_elf_read_mode);
                if (!file) {
                    if (input->kind == INPUT_FILE && debug == DEBUG_FROM_RCT) {
                        debug = DEBUG_NONE;
                    } else {
                        report_error(LNK_CANNOT_OPEN, g_sidecar_path, 0, 0);
                        fatal_exit();
                    }
                } else {
                    loaded = 1;
                    if (input->kind == INPUT_FILE) {
                        read_library_index(&g_input_index, file,
                                           g_sidecar_path);
                    } else {
                        read_module_index(&g_input_index, file, g_sidecar_path,
                                          input->date);
                    }
                    if (stock_fclose(file)) {
                        report_error(LNK_CANNOT_CLOSE, g_sidecar_path, 0, 0);
                        fatal_exit();
                    }
                }
            }
            if (input->kind == INPUT_MODULE) {
                if (input->indexed == 1) {
                    debug = DEBUG_FROM_LCT;
                } else {
                    debug = DEBUG_NONE;
                }
            }
        }
        for (j = 0; j < modules; ++j) {
            skipped = read_rof_module(format, debug, path);
            module = &g_module_table[g_rof_input->module];
            sections = module->section_count;
            if (skipped) {
                for (k = 0; k < sections; ++k) {
                    if ((g_library_data[0] & RECORD_TYPE) !=
                        SECTION_HEADER_RECORD) {
                        error = LNK_ILLEGAL_FILE_FORMAT;
                    } else {
                        error = read_record(g_library_data);
                        if (!error && (g_library_data[0] & RECORD_TYPE) ==
                                          SECTION_EXTRA_RECORD) {
                            error = read_record(g_library_data);
                        }
                    }
                    if (error) {
                        rof_input_error(error);
                    }
                }
                error = skip_symbols(g_rof_input->module);
                if (error) {
                    rof_input_error(error);
                }
            } else {
                for (k = 0; k < sections; ++k) {
                    read_rof_section_header(k);
                }
                if (module->imports) {
                    error = read_rof_imports(g_rof_input->module);
                    if (error) {
                        rof_input_error(error);
                    }
                }
                if (module->exports) {
                    error = read_rof_exports(g_rof_input->module);
                    if (error) {
                        rof_input_error(error);
                    }
                }
            }
        }
        input->position = stock_ftell(g_record_file) - g_library_data[1];
        if ((g_library_data[0] & RECORD_TYPE) == SELECTION_RECORD &&
            g_exclude == LNK_OPTION_ON) {
            error = scan_rof_relocations(input->first_module);
            if (error) {
                rof_input_error(error);
            }
        }
        if (!keep) {
            if (stock_fclose(g_record_file)) {
                rof_input_error(LNK_CANNOT_CLOSE);
            }
            free_input_index();
            loaded = 0;
        }
    }
#if !defined(_MSC_VER)
    // The native build clears g_rof_input, which points at this call's
    // current. The originals leave it pointing there.
    g_rof_input = 0;
#endif
}

void SHC_CDECL read_rof_header(void)
{
    int error = read_record(g_library_data);
    if (!error && (g_library_data[0] & RECORD_TYPE) != KIND_TABLE_RECORD) {
        error = LNK_ILLEGAL_FILE_FORMAT;
    }
    if (error) {
        rof_input_error(error);
    }
}

int SHC_CDECL read_rof_attributes(int *debug)
{
    const unsigned char *p;
    int error, count, index, offset;
    lnk_input *input;

    error = read_record(g_library_data);
    if (!error && (g_library_data[0] & RECORD_TYPE) != ATTRIBUTE_RECORD) {
        error = LNK_ILLEGAL_FILE_FORMAT;
    }
    if (!(g_library_data[ATTRIBUTE_FILE_TYPE_OFFSET] &
          ATTRIBUTE_FILE_TYPE_MASK)) {
        rof_input_error(LNK_ABSOLUTE_INPUT);
    } else if ((g_library_data[ATTRIBUTE_FILE_TYPE_OFFSET] &
                ATTRIBUTE_FILE_TYPE_MASK) == ATTRIBUTE_FILE_TYPE_RCT) {
        *debug = DEBUG_FROM_RCT;
    } else if ((g_library_data[ATTRIBUTE_FILE_TYPE_OFFSET] &
                ATTRIBUTE_FILE_TYPE_MASK) == ATTRIBUTE_FILE_TYPE_DWF) {
        *debug = DEBUG_FROM_DWF;
    }
    // Both originals read this record's bytes as signed chars. From here to the
    // entry's bank, a mask after each cast drops the sign extension. So no cast
    // changes a result. Without the casts, VC4.1 widens with XOR and MOV, where
    // R10 has MOVSX. VC5.0 then shifts with SHR, where R26 has SAR.
    g_elf_endian |= ((char)g_library_data[ATTRIBUTE_FILE_TYPE_OFFSET] >>
                     ATTRIBUTE_LITTLE_ENDIAN_SHIFT) &
                    1;
    memcpy(g_index_key, g_library_data + ATTRIBUTE_KEY, INDEX_KEY_SIZE);
    p = g_library_data + ATTRIBUTE_MODULES_OFFSET;
    count = read_be16(&p);
    if (!count) {
        error = LNK_ILLEGAL_RECORD_FORMAT;
    }
    if (error) {
        rof_input_error(error);
    }

    index = g_rof_input->index;
    input = &g_input_table[index];
    input->module_count = count;
    if (!index) {
        p = g_library_data + ATTRIBUTE_REVISION_OFFSET;
        g_output_modules = 0;
        g_rof_revision = (char)*p++ & 255U;
        g_rof_version = read_be32(&p);
        g_cpu_code = *p++;
        // The flags byte's banked bit fills g_cpu_flag's low half and leaves
        // its high half.
#if defined(_MSC_VER)
        *(short *)&g_cpu_flag =
            (short)(((char)*p >> ATTRIBUTE_BANKED_SHIFT) & 1);
        g_banked_address = *(unsigned short *)&g_cpu_flag;
#else
        g_cpu_flag =
            (g_cpu_flag & 0xffff0000U) | (*p >> ATTRIBUTE_BANKED_SHIFT);
        g_banked_address = g_cpu_flag & 0xffff;
#endif
        g_cpu_variant =
            ((char)*p++ >> ATTRIBUTE_WIDTH_SHIFT) & ATTRIBUTE_WIDTH_MASK;
        g_field_width = g_cpu_variant;
        g_address_width = *p++;
        g_bank_width = *p++;
        g_bank_shift = *p++;
        if (*p++) {
            p += 4;
            if (g_banked_address == 1) {
                p += g_bank_width / 8;
            }
            // g_cpu_variant equals g_field_width here. VC4.1 builds R10's
            // read_rof_attributes only by adding g_cpu_variant, which it
            // loads again. With g_field_width, it loads that variable
            // instead. VC5.0 builds R26's code alike from either.
            p += g_cpu_variant;
        }
        g_rof_name1 = read_rof_name(&p);
        g_rof_name2 = read_rof_name(&p);
        p += *p + 1;
        g_machine_id = read_rof_name(&p);
        g_has_entry = 0;
    } else {
        // Past its version, a later input must match the target's CPU, banked
        // addressing, and field and address widths. Under banked addresses,
        // its bank width and shift must match too.
        unsigned int version;

        p = g_library_data + ATTRIBUTE_VERSION_OFFSET;
        version = read_be32(&p);
        if ((unsigned int)g_rof_version == version) {
            if (g_cpu_code != g_library_data[ATTRIBUTE_CPU_OFFSET]) {
                error = LNK_CPU_TYPE_MISMATCH;
            }
            if (!error && g_banked_address !=
                              (((char)g_library_data[ATTRIBUTE_FLAGS_OFFSET] >>
                                ATTRIBUTE_BANKED_SHIFT) &
                               1)) {
                error = LNK_CPU_TYPE_MISMATCH;
            }
            if (!error && g_field_width !=
                              (((char)g_library_data[ATTRIBUTE_FLAGS_OFFSET] >>
                                ATTRIBUTE_WIDTH_SHIFT) &
                               ATTRIBUTE_WIDTH_MASK)) {
                error = LNK_CPU_TYPE_MISMATCH;
            }
            if (!error && g_address_width !=
                              g_library_data[ATTRIBUTE_ADDRESS_WIDTH_OFFSET]) {
                error = LNK_CPU_TYPE_MISMATCH;
            }
            if (!error && g_banked_address == 1 &&
                g_bank_width != g_library_data[ATTRIBUTE_BANK_WIDTH_OFFSET]) {
                error = LNK_CPU_TYPE_MISMATCH;
            }
            if (!error && g_banked_address == 1 &&
                g_bank_shift != g_library_data[ATTRIBUTE_BANK_SHIFT_OFFSET]) {
                error = LNK_ILLEGAL_FILE_FORMAT;
            }
            if (error) {
                rof_input_error(error);
            }
        } else {
            rof_input_error(LNK_FORMAT_VERSION_MISMATCH);
        }
    }

    if (g_library_data[ATTRIBUTE_HAS_ENTRY_OFFSET] == 1) {
        input->has_entry = 1;
        p = g_library_data + ATTRIBUTE_ENTRY_OFFSET;
        input->entry_module = read_be16(&p) + g_module_count;
        input->entry_section = read_be16(&p);
        if (g_banked_address == 1) {
            input->entry_bank = (char)*p & 255;
            ++p;
        }
        read_field(&p, &input->entry_address);
    } else {
        input->has_entry = 0;
    }
    if (!g_library_data[ATTRIBUTE_HAS_ENTRY_OFFSET]) {
        offset = ATTRIBUTE_ENTRY_OFFSET;
    } else {
        offset = ATTRIBUTE_ENTRY_OFFSET + 4;
        if (g_banked_address == 1) {
            offset += g_bank_width / 8;
        }
        offset += g_field_width;
    }
    p = g_library_data + offset;
    // These are two names' lengths. Both originals read them signed, so a
    // length from 128 to 254 moves p back.
    p += (char)*p + 1;
    p += (char)*p + 1;
    input->unit = read_rof_name(&p);
    limit_rof_name(input->unit);
    error = read_record(g_library_data);
    if (!error && (g_library_data[0] & RECORD_TYPE) == ATTRIBUTE_EXTRA_RECORD) {
        error = read_record(g_library_data);
    }
    if (error) {
        rof_input_error(error);
    }
    return count;
}

int SHC_CDECL read_rof_module(int format, int debug, const char *path)
{
    int index, length, skip, file, error, end, i;
    short language;
    const unsigned char *cursor;
    char name[256];
    lnk_input *input;
    lnk_module *module, *last;

#if !defined(_MSC_VER)
    // read_rof_module reads file only under the format and debug that set it.
    // The native compiler can't see that, and would warn of an unset value.
    file = -1;
#endif
    if ((g_library_data[0] & RECORD_TYPE) != MODULE_RECORD) {
        rof_input_error(LNK_ILLEGAL_FILE_FORMAT);
    }
    index = resize_table(LNK_MODULE_TABLE, 1);
    input = &g_input_table[g_rof_input->index];
    if (input->first_module == -1) {
        input->first_module = index;
    } else {
        last = &g_module_table[input->first_module];
        while (last->next != -1) {
            last = &g_module_table[last->next];
        }
        last->next = index;
    }
    g_rof_input->module = index;
    module = &g_module_table[index];
    skip = 0;

    length = g_library_data[MODULE_NAME_OFFSET];
    cursor = g_library_data + MODULE_NAME_OFFSET;
    strncpy(name, (const char *)g_library_data + MODULE_NAME_OFFSET + 1,
            length);
    name[length] = 0;
    module->name = read_rof_name(&cursor);
    limit_rof_name(module->name);
    language = rof_language((const char *)cursor);
    // Under formats 0 and 1, DEBUG_FROM_RCT and DEBUG_FROM_LCT find the
    // module's debug file in the index read last. DEBUG_FROM_DWF adds the
    // object's own .DWF file to g_index_modules.
    if (format == 0 || format == 1) {
        if (debug == DEBUG_FROM_RCT || debug == DEBUG_FROM_LCT) {
            file = find_index_module(name);
        } else if (debug == DEBUG_FROM_DWF) {
            resolve_input_path(path, g_object_path);
            sidecar_path(g_object_path, g_debug_path, SIDECAR_DWF);
            if ((int)strlen(g_debug_path) > PATH_BYTES) {
                BAD_PATH();
            }
            // Both originals store the NUL and scan for it before they copy.
            // With strcpy, VC4.1 and VC5.0 do neither. The function is then 19
            // bytes shorter in R10 and 5 in R26.
            g_module_debug_path[0] = 0;
            strcat(g_module_debug_path, g_debug_path);
            file = resize_table(LNK_INDEX_MODULES, 1);
            g_index_modules[file] = store_substring(
                g_module_debug_path, (int)strlen(g_module_debug_path));
        }
    }

    if (g_rename_seen == 1 || g_delete_seen == 1) {
        end = g_edit_count;
        for (i = g_saved_edit_count; i < end; ++i) {
            if (g_edit_table[i].operation == EDIT_RENAME &&
                g_edit_table[i].selector == SELECT_UNIT) {
                rename_module(index, &g_edit_table[i]);
            } else if (g_edit_table[i].operation == EDIT_DELETE &&
                       g_edit_table[i].selector == SELECT_UNIT) {
                skip = delete_module(index, &g_edit_table[i]);
                if (skip) {
                    break;
                }
            }
        }
    }
    if (!skip && !input->exchange) {
        skip = duplicate_module(index);
    }
    if (skip) {
        skip_rof_module(module);
        if (g_has_entry == 1 && g_entry_module == index) {
            g_has_entry = 0;
        }
    } else {
        cursor = g_library_data + MODULE_COUNTS_OFFSET;
        module->state = 0;
        module->next = -1;
        module->reserved_count = 0;
        module->section_count = read_be16(&cursor);
        module->first_section = -1;
        module->imports = read_be16(&cursor);
        module->first_import = -1;
        module->exports = read_be16(&cursor);
        module->first_export = -1;
        cursor += *cursor + 1;
        module->producer = read_rof_name(&cursor);
        copy_block(cursor, module->date, DATE_SIZE);
        module->number = -1;
        module->language = language;
        module->dependencies = -1;
        module->debug_file = -1;
        if (format == 0 || format == 1) {
            if (debug == DEBUG_FROM_RCT || debug == DEBUG_FROM_DWF ||
                debug == DEBUG_FROM_LCT) {
                module->debug_file = file;
            }
        }
        module->first_dependency = -1;
        module->dependency_count = 0;
    }
    error = read_record(g_library_data);
    if (!error && (g_library_data[0] & RECORD_TYPE) == DEPENDENCY_RECORD) {
        module->dependencies = stock_ftell(g_record_file) - g_library_data[1];
        read_dependencies(index);
    }
    if (error) {
        rof_input_error(error);
    }
    return skip;
}

short SHC_CDECL rof_language(const char *name)
{
    short language = 0;
    int i, length = (unsigned char)name[0];

    for (i = 0; i < PRODUCER_COUNT; ++i) {
        if (length == g_producers[i].length &&
            !strncmp(name + 1, g_producers[i].name, length)) {
            language = g_producers[i].language;
            break;
        }
    }
    return language;
}

void SHC_CDECL skip_rof_module(lnk_module *module)
{
    const unsigned char *p;

    // Both originals store this -1 with MOV WORD PTR [ESI],0xFFFF. From
    // state = -1, VC4.1 and VC5.0 store DI instead, the -1 they hold for
    // next.
    *(unsigned short *)&module->state = 0xffff;
    module->next = -1;
    p = g_library_data + MODULE_COUNTS_OFFSET;
    module->section_count = read_be16(&p);
    module->first_section = -1;
    module->imports = read_be16(&p);
    module->first_import = -1;
    module->exports = read_be16(&p);
    module->first_export = -1;
}

void SHC_CDECL read_rof_section_header(int number)
{
    int bank, attributes, index, id, next, error;
    short relative;
#if SHC_VC4
    // R10's original keeps size, address and alignment side by side in its
    // stack frame, as the struct does. R26's has relative among them. VC4.1
    // builds R10's frame only from the struct. Three locals make it swap the
    // address and size slots. VC5.0 builds R26's frame only from three
    // locals. The struct makes it keep relative at [ESP+0x14], not
    // [ESP+0x18], and move the three values' slots.
    struct {
        unsigned int size, address, alignment;
    } fields;
#define SECTION_VALUE(member) fields.member
#else
    unsigned int address, size, alignment;
#define SECTION_VALUE(member) member
#endif
    const unsigned char *p;
    lnk_input_section *section;
    lnk_module *module;

    if ((g_library_data[0] & RECORD_TYPE) != SECTION_HEADER_RECORD) {
        rof_input_error(LNK_ILLEGAL_FILE_FORMAT);
    }
    p = g_library_data + RECORD_DATA_OFFSET;
#if SHC_VC4
    // VC4.1 builds R10's relative only from the signed byte, with MOVSX.
    // The unsigned shift makes it use MOVZX. VC5.0 builds R26's only from
    // the shift, made in CH and kept on the stack. The signed byte makes it
    // build relative in BP and shrink its frame by 4 bytes.
    relative = (short)((signed char)*p++ * 256);
#else
    relative = (short)(*p++ << 8);
#endif
    bank = 0;
    if (g_banked_address == 1) {
        bank = *p++;
    }
    read_field(&p, &SECTION_VALUE(address));
    // bank holds one byte already. Both originals still mask it with an AND.
    // VC4.1 and VC5.0 leave that out where the mask isn't written.
    SECTION_VALUE(address) += (bank & 255) << 16;
    read_field(&p, &SECTION_VALUE(size));
    read_field(&p, &SECTION_VALUE(alignment));
    attributes = *p++ << 16;
    attributes |= *p++ << 8;
    attributes |= *p++;

    index = resize_table(LNK_INPUT_SECTIONS, 1);
    id = g_rof_input->module;
    module = &g_module_table[id];
    next = module->first_section;
    if (next == -1) {
        module->first_section = index;
    } else {
        do {
            section = &g_input_sections[next];
            next = section->next;
        } while (next != -1);
        section->next = index;
    }

    section = &g_input_sections[index];
    section->name = read_rof_name(&p);
    limit_rof_name(section->name);
    section->relative = relative;
    section->next = -1;
    section->next_in_output = -1;
    section->module = id;
    section->number = number;
    if (!relative) {
        section->address = SECTION_VALUE(address);
    } else {
        section->address = 0;
    }
    section->size = SECTION_VALUE(size);
    section->alignment = SECTION_VALUE(alignment);
#undef SECTION_VALUE
    section->attributes = attributes;
    section->output = -1;
    section->rom_copy = NO_ROM_COPY;
    error = read_record(g_library_data);
    if (!error && (g_library_data[0] & RECORD_TYPE) == SECTION_EXTRA_RECORD) {
        error = read_record(g_library_data);
    }
    if (error) {
        rof_input_error(error);
    }
}

int SHC_CDECL read_rof_name(const unsigned char **cursor)
{
#if SHC_VC4
    char *dest;
    int length, id;

    // The mask undoes R10's sign extension, so both arms count alike.
    // VC4.1 builds R10's count only from the signed char, with MOVSX into
    // EDI. The unsigned byte makes it clear EBX and load BL. VC5.0 builds
    // R26's code only from the other arm. This one swaps the base and index
    // of the terminator's store.
    length = ((signed char)**cursor + 1) & 255;
#else
    int length, id;
    char *dest;

    length = (**cursor + 1) & 255;
#endif
    id = resize_table(LNK_STRING_TABLE, length + 1);
    dest = g_string_table + id;
    copy_block(*cursor, dest, length);
    dest[length] = 0;
    *cursor += length;
    return id;
}

void SHC_CDECL limit_rof_name(int name)
{
    unsigned char *p = (unsigned char *)g_string_table + name;
    if (*p > NAME_LIMIT) {
        *p = NAME_LIMIT;
        p[NAME_LIMIT + 1] = 0;
        report_error(LNK_IDENTIFIER_TOO_LONG, (char *)p + 1, 0, 0);
    }
}

void SHC_CDECL rof_input_error(int code)
{
    const char *name = g_string_table + g_rof_input->name;

    report_error(code, name, 0, 0);
    fatal_exit();
}

void SHC_CDECL read_field(const unsigned char **src, unsigned int *value)
{
    if (g_field_width == 2) {
        *value = read_be16(src);
    } else {
        *value = read_be32(src);
    }
}

// ROF_FORMATS is g_rof_formats, read through a volatile in R10. R10
// updates the mask in memory in each branch. Without the volatile, VC4.1
// would share one read across the inner test.
#if SHC_VC4
#define ROF_FORMATS (*(volatile int *)&g_rof_formats)
#else
#define ROF_FORMATS g_rof_formats
#endif
int SHC_CDECL rof_format(void)
{
    int format;

    if (!g_library_data[ROF_KIND_DEPENDENCIES]) {
        if (!g_library_data[ROF_KIND_DEBUG]) {
            format = 2;
            ROF_FORMATS |= 4;
        } else {
            format = 1;
            ROF_FORMATS |= 2;
        }
    } else {
        format = 0;
        ROF_FORMATS |= 1;
    }
    return format;
}

#undef ROF_FORMATS
void SHC_CDECL sidecar_path(const char *src, char *dest, int kind)
{
    unsigned short i;

    strcpy(dest, src);
    for (i = 0; dest[i]; ++i) {
    }
    while (dest[i] != '.' && i > 0) {
        --i;
    }
    if (i) {
        dest[i] = 0;
    }
    strcat(dest, g_sidecar_extensions[kind]);
}

void SHC_CDECL parse_rof_date(const char *text, unsigned char *date)
{
    char digits[DATE_SIZE];
    short i;

    for (i = 0; i < DATE_SIZE; ++i) {
        digits[i] = (char)(text[i] - '0');
    }
    date[0] = (unsigned char)(digits[0] * 10 + digits[1]);
    date[1] = (unsigned char)(digits[2] * 10 + digits[3]);
    date[2] = (unsigned char)(digits[4] * 10 + digits[5]);
    date[3] = (unsigned char)(digits[6] * 10 + digits[7]);
    date[4] = (unsigned char)(digits[8] * 10 + digits[9]);
    date[5] = (unsigned char)(digits[10] * 10 + digits[11]);
}

void SHC_CDECL resolve_input_path(const char *path, char *out)
{
    const char *dir;
    char *parent;
    int slash, c;
    short drive;

    if (!*path) {
        BAD_PATH();
    }
    g_path_pos = g_path_buffer;
    dir = g_path_directory;
    if (path[1] == ':') {
        if (path[2] == '\\') {
#if !defined(_MSC_VER)
            // The originals copy a path of this form without measuring it.
            if (strlen(path) > PATH_BYTES) {
                BAD_PATH();
            }
#endif
            while ((*g_path_pos++ = *path++) != 0) {
            }
        } else {
            drive = (short)(stock_toupper(*path) - '@');
            if (!stock_getdcwd(drive, g_path_directory, PATH_BYTES)) {
                BAD_PATH();
            }
            COPY_DIR();
            path += 2;
            if (strlen(path) + strlen(g_path_directory) > PATH_BYTES) {
                BAD_PATH();
            } else {
                while ((*g_path_pos++ = *path++) != 0) {
                }
            }
        }
    } else {
        if (!stock_getcwd(g_path_directory, PATH_BYTES)) {
            BAD_PATH();
        }
        if (*path == '\\') {
            *g_path_pos++ = g_path_directory[0];
            *g_path_pos++ = g_path_directory[1];
            if (strlen(path) + 2 > PATH_BYTES) {
                BAD_PATH();
            } else {
                while ((*g_path_pos++ = *path++) != 0) {
                }
            }
        } else {
            COPY_DIR();
            if (strlen(path) + strlen(g_path_directory) > PATH_BYTES) {
                BAD_PATH();
            } else {
                while ((*g_path_pos++ = *path++) != 0) {
                }
            }
        }
    }

    g_path_pos = g_path_buffer;
    // parent starts at the backslash after the drive in g_path_buffer, not
    // in out. A .. while it is there sends the copy into g_path_buffer. out
    // keeps the bytes copied through the backslash before that ..,
    // unterminated.
    parent = g_path_buffer + 2;
    // parent marks the last backslash copied that no dot follows. A ..
    // moves out back to it and leaves it there, so a run of .. backs up only
    // one directory. A Shift-JIS trail byte can be 0x5c, so a lead byte's
    // trail skips the backslash and dot tests. A NUL trail still ends the
    // copy.
    // VC4.1 builds R10's loop only from while and continue. The for loop and
    // gotos make it keep out in ESI instead of EDX, and step g_path_pos in
    // memory with INC. VC5.0 builds R26's loop only from the gotos. The while
    // loop makes it repeat the copy and test at the loop's foot.
#if SHC_VC5
    for (;;) {
    next_char:
        if (!(*out = *g_path_pos)) {
            break;
        }
#else
    while ((*out = *g_path_pos) != 0) {
#endif
        if (*g_path_pos == '\\' && g_path_pos[1] == '.') {
            if (g_path_pos[2] == '\\') {
                g_path_pos += 2;
#if SHC_VC5
                goto next_char;
#else
                continue;
#endif
            } else if (g_path_pos[2] == '.' && g_path_pos[3] == '\\') {
                g_path_pos += 3;
                out = parent;
#if SHC_VC5
                goto next_char;
#else
                continue;
#endif
            }
            ++g_path_pos;
            ++out;
        } else {
            c = (unsigned char)*g_path_pos;
            if (SJIS_LEAD(c)) {
#if SHC_VC5
                if ((*++out = *++g_path_pos) == 0) {
                    break;
                }
                ++g_path_pos;
                ++out;
                goto next_char;
            } else {
                if (c == '\\') {
                    parent = out;
                }
                ++g_path_pos;
                ++out;
            }
#else
                ++g_path_pos;
                ++out;
                if ((*out = *g_path_pos) == 0) {
                    break;
                }
            } else if (c == '\\') {
                parent = out;
            }
            ++g_path_pos;
            ++out;
#endif
        }
    }
}
