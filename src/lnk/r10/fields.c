// R10's reads and writes of a sidecar or a .LCT index, a field at a time. Each
// integer is big-endian in the file, and each record's padding is written as
// zeros. R32 and R03 ship R10's linker. R26 reads and writes each structure as
// it lies in memory, in sidecar/write.c and library/index.c.
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_tables.h"
#include "lnk_types.h"

void SHC_CDECL write_elf_header(const lnk_ehdr *header, const char *path,
                                void *stream, short temporary)
{
    unsigned char bytes[ELF_HEADER_FRAME];
    unsigned char *p = bytes;
    int i;

    for (i = 0; i < EI_NIDENT; ++i) {
        *p++ = header->ident[i];
    }
    write_be16(&p, header->type);
    write_be16(&p, header->machine);
    write_be32(&p, header->version);
    write_be32(&p, header->entry);
    write_be32(&p, header->program_offset);
    write_be32(&p, header->section_offset);
    write_be32(&p, header->flags);
    write_be16(&p, header->header_size);
    write_be16(&p, header->program_size);
    write_be16(&p, header->programs);
    write_be16(&p, header->section_size);
    write_be16(&p, header->sections);
    write_be16(&p, header->names);
    write_elf_bytes(bytes, ELF_HEADER_SIZE, path, stream, temporary);
}

void SHC_CDECL write_elf_program(const lnk_disk_phdr *header, const char *path,
                                 void *stream, short temporary)
{
    unsigned char bytes[PROGRAM_HEADER_FRAME];
    unsigned char *p = bytes;

    write_be32(&p, header->type);
    write_be32(&p, header->offset);
    write_be32(&p, header->virtual_address);
    write_be32(&p, header->physical_address);
    write_be32(&p, header->file_size);
    write_be32(&p, header->memory_size);
    write_be32(&p, header->flags);
    write_be32(&p, header->alignment);
    write_elf_bytes(bytes, PROGRAM_HEADER_SIZE, path, stream, temporary);
}

void SHC_CDECL write_side_info(const char *path, void *stream, short temporary)
{
    unsigned char bytes[sizeof(g_side_info)];
    unsigned char *p;
    int offset;

    g_side_info[LNK_SIDE_MARK] = LNK_INDEX_MARK;
    // R10's original reads each count again from memory for the names'
    // offset below. VC4.1 does too when it reads the counts through their
    // addresses. Read plainly, they stay in registers until the offset, and
    // VC4.1 pushes EBX, ESI, EDI and EBP.
    g_side_info[LNK_SIDE_MODULES] = *&g_stamp_count;
    g_side_info[LNK_SIDE_SECTIONS] = *&g_side_section_count;
    g_side_info[LNK_SIDE_SYMBOLS] = *&g_side_symbol_count;
    g_side_info[LNK_SIDE_DEPENDENCIES] = *&g_dependency_count;
    g_side_info[LNK_SIDE_AREAS] = *&g_area_count;
    g_side_info[LNK_SIDE_NAME_SIZE] = g_side_name_bytes;
    if (g_debug_format == LNK_WRITE_ELF_SIDECAR) {
        if (!g_phdr_count) {
            offset = sizeof(lnk_ehdr);
        } else {
            offset = sizeof(lnk_ehdr) +
                     sizeof(lnk_disk_phdr) * g_output_header.programs;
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

    p = bytes;
    write_be32(&p, g_side_info[LNK_SIDE_MARK]);
    write_be32(&p, g_side_info[LNK_SIDE_MODULES]);
    write_be32(&p, g_side_info[LNK_SIDE_SECTIONS]);
    write_be32(&p, g_side_info[LNK_SIDE_SYMBOLS]);
    write_be32(&p, g_side_info[LNK_SIDE_DEPENDENCIES]);
    write_be32(&p, g_side_info[LNK_SIDE_AREAS]);
    write_be32(&p, g_side_info[LNK_SIDE_NAME_SIZE]);
    write_be32(&p, g_side_info[LNK_SIDE_NAMES_OFFSET]);
    write_elf_bytes(bytes, sizeof(g_side_info), path, stream, temporary);
}

void SHC_CDECL write_side_stamps(const char *path, void *stream,
                                 short temporary)
{
    unsigned char bytes[sizeof(lnk_index_entry)];
    unsigned char *p;
    lnk_stamp_block *block;
    lnk_index_entry *entry;
    int i, j;

    if (g_side_info[LNK_SIDE_MODULES]) {
        for (block = g_stamp_head; block; block = block->next) {
            for (i = 0; i < block->count; ++i) {
                entry = &block->entries[i];
                p = bytes;
                write_be32(&p, entry->name);
                for (j = 0; j < PACKED_DATE_SIZE; ++j) {
                    *p++ = entry->date[j];
                }
                for (j = 0; j < (int)sizeof(entry->padding); ++j) {
                    *p++ = 0;
                }
                write_be32(&p, entry->file);
                write_elf_bytes(bytes, sizeof(lnk_index_entry), path, stream,
                                temporary);
            }
        }
    }
}

void SHC_CDECL write_side_sections(const char *path, void *stream,
                                   short temporary)
{
    unsigned char bytes[sizeof(lnk_sidecar_section)];
    unsigned char *p;
    lnk_sidecar_sections *block;
    lnk_sidecar_section *entry;
    int i, j;

    if (g_side_info[LNK_SIDE_SECTIONS]) {
        for (block = g_side_section_head; block; block = block->next) {
            for (i = 0; i < block->count; ++i) {
                entry = &block->entries[i];
                p = bytes;
                write_be32(&p, entry->name);
                write_be32(&p, entry->module);
                write_be32(&p, entry->address);
                write_be32(&p, entry->last);
                write_be16(&p, entry->index);
                for (j = 0; j < 2; ++j) {
                    *p++ = 0;
                }
                write_elf_bytes(bytes, sizeof(lnk_sidecar_section), path,
                                stream, temporary);
            }
        }
    }
}

void SHC_CDECL write_side_symbols(const char *path, void *stream,
                                  short temporary)
{
    unsigned char bytes[sizeof(lnk_sidecar_symbol)];
    unsigned char *p;
    lnk_sidecar_symbols *block;
    lnk_sidecar_symbol *entry;
    int i, j;

    if (g_side_info[LNK_SIDE_SYMBOLS]) {
        for (block = g_side_symbol_head; block; block = block->next) {
            for (i = 0; i < block->count; ++i) {
                entry = &block->entries[i];
                p = bytes;
                write_be32(&p, entry->name);
                write_be32(&p, entry->module);
                write_be32(&p, entry->value);
                *p++ = entry->kind;
                for (j = 0; j < 3; ++j) {
                    *p++ = 0;
                }
                write_elf_bytes(bytes, sizeof(lnk_sidecar_symbol), path, stream,
                                temporary);
            }
        }
    }
}

void SHC_CDECL write_side_dependencies(const char *path, void *stream,
                                       short temporary)
{
    unsigned char bytes[sizeof(lnk_dependency_entry)];
    unsigned char *p;
    lnk_dependency_block *block;
    lnk_dependency_entry *entry;
    int i;

    if (g_side_info[LNK_SIDE_DEPENDENCIES]) {
        for (block = g_dependency_head; block; block = block->next) {
            for (i = 0; i < block->count; ++i) {
                entry = &block->entries[i];
                p = bytes;
                write_be32(&p, entry->name);
                write_be32(&p, entry->module);
                write_elf_bytes(bytes, sizeof(lnk_dependency_entry), path,
                                stream, temporary);
            }
        }
    }
}

void SHC_CDECL write_side_areas(const char *path, void *stream, short temporary)
{
    unsigned char bytes[sizeof(lnk_area)];
    unsigned char *p;
    lnk_area *area = g_area_table;
    unsigned int i;

    if (g_side_info[LNK_SIDE_AREAS]) {
        for (i = 0; (unsigned int)g_area_count > i; ++i, ++area) {
            p = bytes;
            write_be32(&p, area->address);
            write_be32(&p, area->last);
            write_be32(&p, area->count);
            write_be32(&p, area->name);
            write_elf_bytes(bytes, sizeof(lnk_area), path, stream, temporary);
        }
    }
}

void SHC_CDECL write_side_names(const char *path, void *stream, short temporary)
{
    lnk_data_block *block;

    if (g_side_info[LNK_SIDE_NAME_SIZE]) {
        for (block = g_side_name_head; block; block = block->next) {
            write_elf_bytes(block->data, block->length, path, stream,
                            temporary);
        }
    }
}

void SHC_CDECL read_library_header(lnk_index_header *header, const char *name,
                                   void *file)
{
    const unsigned char *p;
    void *bytes;

    p = stock_malloc(sizeof(*header));
    if (!p) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    bytes = (void *)p;
    // R10 loads p again for this call. VC4.1 does so only when the call names
    // p. bytes holds the same address. With bytes, this reader and the three
    // below are each 4 bytes shorter.
    if (stock_fread((void *)p, sizeof(*header), 1, file) != 1) {
#if !defined(_MSC_VER)
        stock_free(bytes);
#endif
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
    header->mark = read_be32(&p);
    header->modules = read_be32(&p);
    header->sections = read_be32(&p);
    header->symbols = read_be32(&p);
    header->dependencies = read_be32(&p);
    header->areas = read_be32(&p);
    header->name_size = read_be32(&p);
    header->names_offset = read_be32(&p);
    stock_free(bytes);
}

void SHC_CDECL read_library_entries(lnk_index_entry *entry, const char *name,
                                    void *file, unsigned int count)
{
    const unsigned char *p;
    void *bytes;
    unsigned int i, j;
    unsigned int size;

#if !defined(_MSC_VER)
    if (count > (unsigned int)-1 / sizeof(*entry)) {
        report_error(LNK_PROGRAM_ERROR, g_index_error, 0, 0);
        fatal_exit();
    }
#endif
    size = count * sizeof(*entry);
    p = stock_malloc(size);
    if (!p) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    bytes = (void *)p;
    if (stock_fread((void *)p, size, 1, file) != 1) {
#if !defined(_MSC_VER)
        stock_free(bytes);
#endif
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
    for (i = 0; i < count; i++, entry++) {
        entry->name = read_be32(&p);
        for (j = 0; j < PACKED_DATE_SIZE; j++) {
            entry->date[j] = *p++;
        }
        p += sizeof(entry->padding);
        entry->file = read_be32(&p);
    }
    stock_free(bytes);
}

void SHC_CDECL read_module_header(lnk_module_index_header *header,
                                  const char *name, void *file)
{
    void *bytes;
    const unsigned char *p;
    unsigned int i;

    p = stock_malloc(sizeof(*header));
    if (!p) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    bytes = (void *)p;
    if (stock_fread((void *)p, sizeof(*header), 1, file) != 1) {
#if !defined(_MSC_VER)
        stock_free(bytes);
#endif
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
    for (i = 0; i < sizeof(header->date); ++i) {
        header->date[i] = *p++;
    }
    header->count = read_be32(&p);
    header->name_size = read_be32(&p);
    stock_free(bytes);
}

void SHC_CDECL read_module_entries(lnk_module_index_entry *entries,
                                   const char *name, void *file,
                                   unsigned int count)
{
    void *bytes;
    const unsigned char *p;
    unsigned int i, j;

    p = stock_malloc(sizeof(*entries) * count);
    if (!p) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    bytes = (void *)p;
    if (stock_fread((void *)p, sizeof(*entries) * count, 1, file) != 1) {
#if !defined(_MSC_VER)
        stock_free(bytes);
#endif
        report_error(LNK_CANNOT_READ, name, 0, 0);
        fatal_exit();
    }
    for (i = 0; i < count; ++i, ++entries) {
        entries->name = read_be32(&p);
        for (j = 0; j < sizeof(entries->key); ++j) {
            entries->key[j] = *p++;
        }
        p += sizeof(entries->padding);
        entries->file = read_be32(&p);
        entries->reserved = read_be32(&p);
    }
    stock_free(bytes);
}
