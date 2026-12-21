// The sidecar: emit_sidecar gathers its tables, and write_sidecar writes
// them beside the output.
#include "shc_release.h"
// R10's emit_sidecar matches only with g_symbol_modules met before the
// headers' names. Without it, VC4.1 swaps the base and index of two loads
// through g_symbol_modules.
#if SHC_VC4
extern struct lnk_module *g_symbol_modules;
#endif
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// Write count items of size bytes from data to stream. A short write reports
// LNK_CANNOT_WRITE for the sidecar, or LNK_CANNOT_WRITE_STAGED for a file
// staged under HLNK_TMP. Either exits.
#define SIDE_WRITE(data, size, count)                                          \
    do {                                                                       \
        if (stock_fwrite(data, size, count, stream) !=                         \
            (unsigned int)(count)) {                                           \
            if (!dir)                                                          \
                report_error(LNK_CANNOT_WRITE, g_side_output, 0, 0);           \
            else                                                               \
                report_error(LNK_CANNOT_WRITE_STAGED, 0, 0, 0);                \
            fatal_exit();                                                      \
        }                                                                      \
    } while (0)

void SHC_CDECL emit_sidecar(void)
{
    void *block;
    lnk_side_name_key *key;
    int module, include;
    lnk_sidecar_sections *side_section;
    lnk_data_block *area;
    int format, i;
    lnk_stamp_block *stamp;
    lnk_sidecar_symbols *side_symbol;
    lnk_dependency_block *dependency;

#if !defined(_MSC_VER)
    // The _SIDECAR writer codes allocate these, and the _INDEX codes never
    // read them. Another code would store them unset in the originals, and
    // null in the native build.
    side_section = 0;
    side_symbol = 0;
    dependency = 0;
#endif
    g_symbol_modules = g_module_table;
    g_inputs = g_input_table;
    stamp = stock_malloc(sizeof(lnk_stamp_block));
    if (!stamp) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    stamp->next = 0;
    stamp->count = 0;
    area = stock_malloc(sizeof(lnk_data_block));
    if (!area) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    area->next = 0;
    area->length = 1;
    area->data[0] = 0;
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR ||
        g_debug_format == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        side_section = stock_malloc(sizeof(lnk_sidecar_sections));
        if (!side_section) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        side_section->next = 0;
#if SHC_VC4
        // R10 reads side_section back from the stack to clear count. VC4.1
        // does so only through the volatile read.
        (*(lnk_sidecar_sections *volatile *)&side_section)->count = 0;
#else
        side_section->count = 0;
#endif
        side_symbol = stock_malloc(sizeof(lnk_sidecar_symbols));
        if (!side_symbol) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        side_symbol->next = 0;
        side_symbol->count = 0;
        // VC4.1 builds R10's code only with this address tested in block. With
        // dependency tested, it clears ECX before EAX in the loop below that
        // unmarks the symbols.
        dependency = block = stock_malloc(sizeof(lnk_dependency_block));
        if (!block) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        dependency->next = 0;
        dependency->count = 0;
    }
    g_stamp_head = stamp;
    g_stamp_tail = stamp;
    g_stamp_pos = 0;
    g_stamp_count = 0;
    g_side_name_head = area;
    g_side_name_tail = area;
    g_side_name_pos = 1;
    g_side_name_bytes = 1;
    g_area_table = 0;
    g_areas = 0;
    g_area_pos_index = 0;
    g_area_count = 0;
    // R10's original clears each position and count in both branches. With
    // g_dependency_pos and g_dependency_count cleared once after them, VC4.1
    // makes the function 12 bytes shorter.
    if (g_debug_format != LNK_WRITE_ROF_INDEX &&
        g_debug_format != LNK_WRITE_ROF_DEBUG_INDEX &&
        g_debug_format != LNK_WRITE_ROF_MIXED_INDEX) {
        g_side_section_head = side_section;
        g_side_section_tail = side_section;
        g_side_section_pos = 0;
        g_side_section_count = 0;
        g_side_symbol_head = side_symbol;
        g_side_symbol_tail = side_symbol;
        g_side_symbol_pos = 0;
        g_side_symbol_count = 0;
        g_dependency_head = dependency;
        g_dependency_tail = dependency;
        g_dependency_pos = 0;
        g_dependency_count = 0;
    } else {
        g_side_section_head = 0;
        g_side_section_tail = 0;
        g_side_section_pos = 0;
        g_side_section_count = 0;
        g_side_symbol_head = 0;
        g_side_symbol_tail = 0;
        g_side_symbol_pos = 0;
        g_side_symbol_count = 0;
        g_dependency_head = 0;
        g_dependency_tail = 0;
        g_dependency_pos = 0;
        g_dependency_count = 0;
    }
    g_side_info[LNK_SIDE_MARK] = 0;
    g_side_info[LNK_SIDE_MODULES] = 0;
    g_side_info[LNK_SIDE_SECTIONS] = 0;
    g_side_info[LNK_SIDE_SYMBOLS] = 0;
    g_side_info[LNK_SIDE_DEPENDENCIES] = 0;
    g_side_info[LNK_SIDE_AREAS] = 0;
    g_side_info[LNK_SIDE_NAME_SIZE] = 0;
    g_side_info[LNK_SIDE_NAMES_OFFSET] = 0;
    for (i = 0; i < SYMBOL_BUCKETS; i++) {
        g_side_name_keys[i] = 0;
    }
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR ||
        g_debug_format == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        for (i = 0; i < g_symbol_count; i++) {
            g_symbols[i].state &= ~SYMBOL_LISTED;
        }
    }
    for (i = 0; i < g_input_count; i++) {
        if (!g_inputs[i].exchange) {
            include = 0;
            if (g_form == LNK_FORM_RELOCATABLE) {
                format = g_inputs[i].format;
                if (format == 0 || format == 1) {
                    include = 1;
                }
            } else if (g_inputs[i].format == 0) {
                include = 1;
            }
            if (include == 1) {
                for (module = g_inputs[i].first_module; module != -1;
                     module = g_symbol_modules[module].next) {
                    if (g_symbol_modules[module].debug_file != -1) {
                        append_module_stamp(module);
                        if (g_debug_format == LNK_WRITE_ELF_SIDECAR ||
                            g_debug_format == LNK_WRITE_SYSROFPLUS_SIDECAR) {
                            append_dependencies(module);
                            append_side_sections(module);
                            append_side_symbols(module);
                        }
                    }
                }
            }
        }
    }
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR ||
        g_debug_format == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        build_areas();
    }
    write_sidecar();
    for (i = 0; i < SYMBOL_BUCKETS; i++) {
        key = g_side_name_keys[i];
        while (key) {
            block = key;
            key = key->next;
            stock_free(block);
        }
    }
    stamp = g_stamp_head;
    while (stamp) {
        block = stamp;
        stamp = stamp->next;
        stock_free(block);
    }
    area = g_side_name_head;
    while (area) {
        block = area;
        area = area->next;
        stock_free(block);
    }
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR ||
        g_debug_format == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        // VC4.1 builds R10's loop only with a variable of its own. With
        // side_section, which the volatile read above keeps in memory, the
        // function is 14 bytes longer.
        lnk_sidecar_sections *entry = g_side_section_head;
        while (entry) {
            block = entry;
            entry = entry->next;
            stock_free(block);
        }
        side_symbol = g_side_symbol_head;
        while (side_symbol) {
            block = side_symbol;
            side_symbol = side_symbol->next;
            stock_free(block);
        }
        dependency = g_dependency_head;
        while (dependency) {
            block = dependency;
            dependency = dependency->next;
            stock_free(block);
        }
        stock_free(g_area_table);
    }
}

void SHC_CDECL write_sidecar(void)
{
    char *names = g_string_table;
    char temp[16];
    lnk_disk_phdr program;
    lnk_ehdr header;
    const char *dir;
    lnk_stream *in;
    void *stream, *out;
    char *path;
#if SHC_RELEASE == 5010
    short temporary;
#else
    lnk_stamp_block *stamp;
    lnk_sidecar_sections *section;
    lnk_sidecar_symbols *symbol;
    lnk_dependency_block *dependency;
    lnk_data_block *name;
#endif
    int offset;

    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ELF_SIDECAR ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        sidecar_path(names + g_output_id, g_side_output, SIDECAR_CTR);
    } else {
        sidecar_path(names + g_output_id, g_side_output, SIDECAR_RCT);
    }
    temp_basename(temp, g_side_temp_ext);
    dir = stock_getenv(g_temp_env);
    if (dir) {
        offset = temp_in_directory(dir, temp);
        path = g_string_table + offset;
#if SHC_RELEASE == 5010
        temporary = 1;
#endif
    } else {
#if SHC_RELEASE == 5010
        temporary = 0;
#endif
        path = g_side_output;
    }
    stream = stock_fopen(path, g_elf_write_mode);
    if (!stream) {
        if (!dir) {
            report_error(LNK_CANNOT_OPEN, g_side_output, 0, 0);
        } else {
            report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
        }
        fatal_exit();
    }
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR) {
        order_elf_header(&g_output_header, &header);
#if SHC_RELEASE == 5010
        write_elf_header(&header, g_side_output, stream, temporary);
        write_elf_programs(&program, g_side_output, stream, temporary);
#else
        SIDE_WRITE(&header, sizeof(header), 1);
        // R26's original makes a call in each branch. With one call that passes
        // dir != 0, VC5.0 forms the flag with SETNE. The function is then 13
        // bytes shorter.
        if (!dir) {
            write_elf_programs(&program, g_side_output, stream, 0);
        } else {
            write_elf_programs(&program, g_side_output, stream, 1);
        }
#endif
    } else {
        SIDE_WRITE(g_side_prefix, g_side_prefix_size, 1);
    }
#if SHC_RELEASE == 5010
    write_side_info(g_side_output, stream, temporary);
    write_side_stamps(g_side_output, stream, temporary);
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ELF_SIDECAR ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        write_side_sections(g_side_output, stream, temporary);
        write_side_symbols(g_side_output, stream, temporary);
        write_side_dependencies(g_side_output, stream, temporary);
        write_side_areas(g_side_output, stream, temporary);
    }
    write_side_names(g_side_output, stream, temporary);
#else
    g_side_info[LNK_SIDE_MARK] = LNK_INDEX_MARK;
    g_side_info[LNK_SIDE_MODULES] = g_stamp_count;
    g_side_info[LNK_SIDE_SECTIONS] = g_side_section_count;
    g_side_info[LNK_SIDE_SYMBOLS] = g_side_symbol_count;
    g_side_info[LNK_SIDE_DEPENDENCIES] = g_dependency_count;
    g_side_info[LNK_SIDE_AREAS] = g_area_count;
    g_side_info[LNK_SIDE_NAME_SIZE] = g_side_name_bytes;
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR) {
        if (!g_phdr_count) {
            offset = sizeof(header);
        } else {
            offset =
                sizeof(header) + sizeof(program) * g_output_header.programs;
        }
    } else {
        offset = g_side_prefix_size;
    }
    g_side_info[LNK_SIDE_NAMES_OFFSET] =
        offset + sizeof(g_side_info) +
        sizeof(lnk_index_entry) * g_side_info[LNK_SIDE_MODULES] +
        sizeof(lnk_sidecar_section) * g_side_info[LNK_SIDE_SECTIONS] +
        sizeof(lnk_sidecar_symbol) * g_side_info[LNK_SIDE_SYMBOLS] +
        sizeof(lnk_dependency_entry) * g_side_info[LNK_SIDE_DEPENDENCIES] +
        sizeof(lnk_area) * g_side_info[LNK_SIDE_AREAS];
    SIDE_WRITE(g_side_info, sizeof(g_side_info), 1);
    if (g_side_info[LNK_SIDE_MODULES]) {
        for (stamp = g_stamp_head; stamp; stamp = stamp->next) {
            SIDE_WRITE(stamp->entries, sizeof(lnk_index_entry), stamp->count);
        }
    }
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_ELF_SIDECAR ||
        OUTPUT_DEBUG_FORMAT == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        if (g_side_info[LNK_SIDE_SECTIONS]) {
            for (section = g_side_section_head; section;
                 section = section->next) {
                SIDE_WRITE(section->entries, sizeof(lnk_sidecar_section),
                           section->count);
            }
        }
        if (g_side_info[LNK_SIDE_SYMBOLS]) {
            for (symbol = g_side_symbol_head; symbol; symbol = symbol->next) {
                SIDE_WRITE(symbol->entries, sizeof(lnk_sidecar_symbol),
                           symbol->count);
            }
        }
        if (g_side_info[LNK_SIDE_DEPENDENCIES]) {
            for (dependency = g_dependency_head; dependency;
                 dependency = dependency->next) {
                SIDE_WRITE(dependency->entries, sizeof(lnk_dependency_entry),
                           dependency->count);
            }
        }
        if (g_side_info[LNK_SIDE_AREAS]) {
            // SIDE_WRITE, except that LNK_CANNOT_WRITE_STAGED is passed the
            // path, which its message doesn't print.
            if (stock_fwrite(g_area_table, sizeof(lnk_area), g_area_count,
                             stream) != (unsigned int)g_area_count) {
                if (!dir) {
                    report_error(LNK_CANNOT_WRITE, g_side_output, 0, 0);
                } else {
                    report_error(LNK_CANNOT_WRITE_STAGED, g_side_output, 0, 0);
                }
                fatal_exit();
            }
        }
    }
    if (g_side_info[LNK_SIDE_NAME_SIZE]) {
        for (name = g_side_name_head; name; name = name->next) {
            SIDE_WRITE(name->data, 1, name->length);
        }
    }
#endif
    if (stock_fclose(stream)) {
        if (!dir) {
            report_error(LNK_CANNOT_CLOSE, g_side_output, 0, 0);
        } else {
            report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
        }
        fatal_exit();
    }
    if (dir) {
        in = stock_fopen(path, g_elf_read_mode);
        if (!in) {
            report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
            fatal_exit();
        }
        out = stock_fopen(g_side_output, g_elf_write_mode);
        if (!out) {
            report_error(LNK_CANNOT_OPEN, g_side_output, 0, 0);
            fatal_exit();
        }
        copy_temp_file(in, out);
        if (stock_fclose(in)) {
            report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
            fatal_exit();
        }
        if (stock_fclose(out)) {
            report_error(LNK_CANNOT_CLOSE, g_side_output, 0, 0);
            fatal_exit();
        }
        if (stock_remove(path)) {
            report_error(LNK_CANNOT_DELETE_STAGED, 0, 0, 0);
            fatal_exit();
        }
    }
}

void SHC_CDECL order_elf_header(const lnk_ehdr *source, lnk_ehdr *dest)
{
    int i;

    for (i = 0; i < EI_NIDENT; i++) {
        dest->ident[i] = source->ident[i];
    }
    dest->type = order_elf_half(source->type);
    dest->machine = order_elf_half(source->machine);
    dest->version = order_elf_word(source->version);
    dest->entry = order_elf_word(source->entry);
    dest->program_offset = order_elf_word(source->program_offset);
    dest->section_offset = order_elf_word(source->section_offset);
    dest->flags = order_elf_word(source->flags);
    dest->header_size = order_elf_half(source->header_size);
    dest->program_size = order_elf_half(source->program_size);
    dest->programs = order_elf_half(source->programs);
    dest->section_size = order_elf_half(source->section_size);
    dest->sections = order_elf_half(source->sections);
    dest->names = order_elf_half(source->names);
}

unsigned int SHC_CDECL order_elf_word(unsigned int value)
{
    if (g_elf_endian == 1) {
        return ((value & 0xff) << 24) + ((value & 0xff00) << 8) +
               ((value & 0xff0000) >> 8) + (value >> 24);
    }
    return value;
}

unsigned short SHC_CDECL order_elf_half(unsigned short value)
{
    if (g_elf_endian == 1) {
#if SHC_VC4
        // VC4.1 builds R10's swap only from this return: it shifts AX, and
        // reloads the argument into CX. From the store to value, it swaps in
        // CX and moves the result to AX. VC5.0 builds R26's code only from the
        // store. From the return, it tests g_elf_endian in memory and masks
        // the argument to 16 bits.
        return ((value & 0xff) << 8) + (value >> 8);
#else
        value = ((value & 0xff) << 8) + (value >> 8);
#endif
    }
    return value;
}

void SHC_CDECL write_elf_programs(lnk_disk_phdr *dest, const char *path,
                                  void *stream, short temporary)
{
#if SHC_VC4
    // VC4.1 builds R10's write_elf_programs only from this arm and the next
    // two. It tests the count in EAX and keeps it in a stack slot, and it
    // picks file_size's argument in EAX. R26's arms make it compare the count
    // in memory, and push 0 or the size on two branches. VC5.0 builds R26's
    // code only from its own arms. R10's make it pick the argument in EAX
    // too.
    int count = g_output_section_count;
#endif
    int i;
    lnk_program *program;
    lnk_phdr *header;
#if SHC_VC4
    unsigned int size;

    for (i = 0; count > 0; count--, i++) {
#else
    int count = g_output_section_count;

    for (i = 0; i < count; i++) {
#endif
        program = g_output_sections[i].program;
        header = program->first;
        dest->type = order_elf_word(header->type);
        dest->offset = order_elf_word(program->offset);
        dest->virtual_address = order_elf_word(header->virtual_address);
        dest->physical_address = order_elf_word(header->physical_address);
#if SHC_VC4
        size = program->initialized;
        if (size) {
            size = program->size;
        }
        dest->file_size = order_elf_word(size);
#else
        if (!program->initialized) {
            dest->file_size = order_elf_word(0);
        } else {
            dest->file_size = order_elf_word(program->size);
        }
#endif
        dest->memory_size = order_elf_word(program->size);
        dest->flags = order_elf_word(header->flags);
        dest->alignment = order_elf_word(header->alignment);
#if SHC_RELEASE == 5010
        write_elf_program(dest, path, stream, temporary);
#else
        if (stock_fwrite(dest, PROGRAM_HEADER_SIZE, 1, stream) != 1) {
            if (!temporary) {
                report_error(LNK_CANNOT_WRITE, path, 0, 0);
            } else {
                report_error(LNK_CANNOT_WRITE_STAGED, 0, 0, 0);
            }
            fatal_exit();
        }
#endif
    }
}
