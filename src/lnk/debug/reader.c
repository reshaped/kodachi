// prepare_debug_data, which reads each module's debug file and relocates its
// .debug and .line into the output's, and the readers of its ELF headers,
// sections and relocations.
#include "lnk_crt.h"
#include "lnk_debug.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_tables.h"
#include "lnk_types.h"

int SHC_CDECL prepare_debug_data(void)
{
    lnk_debug_file input;
    lnk_ehdr header;
    const char *name;
    lnk_input *file;
    int i, count, module, j, present;
    lnk_shdr *section;

    input.debug_base = 0;
    input.line_base = 0;
    input.last_module = 0;
    present = 0;
    g_debug_spool.data = stock_malloc(LNK_SPOOL_CAPACITY);
    if (!g_debug_spool.data) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    g_line_spool.data = stock_malloc(LNK_SPOOL_CAPACITY);
    if (!g_line_spool.data) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }

    count = g_input_count;
    for (i = 0; i < count; ++i) {
        file = g_input_table + i;
        if (file->exchange == 1) {
            continue;
        }
        for (module = file->first_module; module != -1;
             module = input.module->next) {
            input.module = g_module_table + module;
            if (input.module->debug_file == -1 || file->format != 0) {
                continue;
            }
            name = g_string_table + g_index_modules[input.module->debug_file];
            strip_debug_drive(&name);
            input.name = name;
            input.file = stock_fopen(input.name, g_elf_read_mode);
            if (!input.file) {
                report_error(LNK_CANNOT_OPEN, input.name, 0, 0);
                fatal_exit();
            } else {
                present = 1;
#if !defined(_MSC_VER)
                // In the originals, a section a file lacks keeps the last
                // file's fields, its pointer freed. The native build clears
                // those fields before each file, all but line_size, which
                // nothing reads.
                input.line_relocs = NULL;
                input.debug_relocs = NULL;
                input.debug_strings.data = NULL;
                input.line = input.debug = NULL;
                input.debug_size = 0;
                input.line_count = input.debug_count = 0;
#endif
                read_debug_header(&input, &header);
                read_debug_sections(&input, header);
                section = &input.sections[header.names].header;
                read_debug_bytes(&input, section, &input.strings.data);
                for (j = 1; j < header.sections; ++j) {
                    section = &input.sections[j].header;
                    switch (debug_section_index(input.strings.text +
                                                section->name)) {
                    // R10's original lists .shstrtab, .comment and .enum_val
                    // in its jump table to do nothing. Without these cases,
                    // VC4.1's table loses its last two entries. The function
                    // is then 8 bytes shorter. VC5.0 builds R26's
                    // prepare_debug_data alike with or without them.
                    case DEBUG_SECTION_SHSTRTAB:
                    case DEBUG_SECTION_COMMENT:
                    case DEBUG_SECTION_ENUM_VAL:
                        break;
                    case DEBUG_SECTION_DEBUG:
                        read_debug_bytes(&input, section, &input.debug);
                        input.debug_size = section->size;
                        break;
                    case DEBUG_SECTION_LINE:
                        read_debug_bytes(&input, section, &input.line);
                        input.line_size = section->size;
                        break;
                    case DEBUG_SECTION_REL_DEBUG:
                        input.debug_count = load_debug_relocs(&input, section);
                        break;
                    case DEBUG_SECTION_REL_LINE:
                        input.line_count = load_line_relocs(&input, section);
                        break;
                    case DEBUG_SECTION_STR_DEBUG:
                        read_debug_bytes(&input, section,
                                         &input.debug_strings.data);
                        break;
                    case -1:
                        report_error(LNK_ILLEGAL_FILE_FORMAT, input.name, 0, 0);
                        fatal_exit();
                        break;
                    }
                }
#if !defined(_MSC_VER)
                // For a file without .debug, the originals go on with the
                // last file's, freed, or with an unset one for the first
                // file. The native build refuses the file.
                if (!input.debug_size) {
                    report_error(LNK_ILLEGAL_FILE_FORMAT, input.name, 0, 0);
                    fatal_exit();
                }
#endif
                input.range_count = build_debug_ranges(&input);
                relocate_line_records(&input);
                if (i == count - 1 && input.module->next == -1) {
                    input.last_module = 1;
                }
                relocate_debug_records(&input);
                free_debug_ranges(input.ranges);
                stock_free(input.debug);
                stock_free(input.line);
                stock_free(input.strings.data);
                stock_free(input.debug_strings.data);
                stock_free(input.line_relocs);
                stock_free(input.debug_relocs);
#if !defined(_MSC_VER)
                // The originals never free the section headers.
                stock_free(input.sections);
#endif
                if (stock_fclose(input.file)) {
                    report_error(LNK_CANNOT_CLOSE, input.name, 0, 0);
                    fatal_exit();
                }
            }
        }
    }
    return present;
}

void SHC_CDECL read_debug_header(lnk_debug_file *input, lnk_ehdr *header)
{
    char magic[4];
    unsigned char *data;
    const unsigned char *p;
    int i;

    magic[0] = 0x7f;
    magic[1] = 'E';
    magic[2] = 'L';
    magic[3] = 'F';
    data = stock_malloc(ELF_HEADER_SIZE);
    if (!data) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    p = data;
    if ((int)stock_fread(data, 1, ELF_HEADER_SIZE, input->file) <
        ELF_HEADER_SIZE) {
        if (!(((lnk_stream *)input->file)->flags & STREAM_ERROR)) {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        } else {
            report_error(LNK_CANNOT_READ, input->name, 0, 0);
        }
        fatal_exit();
    }
    if (strncmp((const char *)data, magic, 4)) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    }
    for (i = 0; i < EI_NIDENT; ++i) {
        header->ident[i] = *p++;
    }
    header->type = read_be16(&p);
    header->machine = read_be16(&p);
    header->version = read_be32(&p);
    header->entry = read_be32(&p);
    header->program_offset = read_be32(&p);
    header->section_offset = read_be32(&p);
    header->flags = read_be32(&p);
    header->header_size = read_be16(&p);
    header->program_size = read_be16(&p);
    header->programs = read_be16(&p);
    header->section_size = read_be16(&p);
    header->sections = read_be16(&p);
    header->names = read_be16(&p);
    stock_free(data);
}

void SHC_CDECL read_debug_sections(lnk_debug_file *input, lnk_ehdr header)
{
    unsigned char *data;
    const unsigned char *p;
    int got;
    lnk_shdr_entry *entry;
    int i;

    data = stock_malloc(header.section_size * header.sections);
    if (!data) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    p = data;
    entry = stock_malloc(sizeof(*entry) * header.sections);
    if (!entry) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    input->sections = entry;
    got = stock_fread(data, 1, header.section_size * header.sections,
                      input->file);
    if (got < header.section_size * header.sections) {
        if (!(((lnk_stream *)input->file)->flags & STREAM_ERROR)) {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        } else {
            report_error(LNK_CANNOT_READ, input->name, 0, 0);
        }
        fatal_exit();
    }
    for (i = 0; i < header.sections; ++i, ++entry) {
        entry->header.name = read_be32(&p);
        entry->header.type = read_be32(&p);
        entry->header.flags = read_be32(&p);
        entry->header.address = read_be32(&p);
        entry->header.offset = read_be32(&p);
        entry->header.size = read_be32(&p);
        entry->header.link = read_be32(&p);
        entry->header.info = read_be32(&p);
        entry->header.alignment = read_be32(&p);
        entry->header.entry_size = read_be32(&p);
    }
    stock_free(data);
}

void SHC_CDECL read_debug_bytes(lnk_debug_file *input, const lnk_shdr *section,
                                unsigned char **data)
{
    unsigned char *p;
    unsigned int bytes;

    if (stock_fseek(input->file, section->offset, FILE_START)) {
        report_error(LNK_CANNOT_READ, input->name, 0, 0);
        fatal_exit();
    }
    p = stock_malloc(section->size);
    if (!p) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    // R10's first branch makes its own report, exit and return. VC4.1 builds
    // that only with fatal_exit in each branch. With one fatal_exit after the
    // branches, VC4.1 jumps from the first branch into the second's call.
    // VC5.0 builds R26's code either way.
    bytes = stock_fread(p, 1, section->size, input->file);
    if (bytes < (unsigned int)section->size) {
        if (!(((lnk_stream *)input->file)->flags & STREAM_ERROR)) {
            report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
            fatal_exit();
        } else {
            report_error(LNK_CANNOT_READ, input->name, 0, 0);
            fatal_exit();
        }
    }
    *data = p;
}

int SHC_CDECL debug_section_index(const char *name)
{
    int i;
    int result = -1;

    for (i = 0; i < g_debug_section_count; ++i) {
        if (!strcmp(g_debug_section_names[i], name)) {
            result = i;
            break;
        }
    }
    return result;
}

unsigned int SHC_CDECL load_debug_relocs(lnk_debug_file *input,
                                         const lnk_shdr *section)
{
    unsigned char *data;
    unsigned int remainder, count;
    lnk_debug_reloc *relocs;

#if !defined(_MSC_VER)
    // Each use of remainder and count follows a store or fatal_exit, which
    // never returns. The native compiler can't see that, and would warn of
    // an unset value.
    remainder = count = 0;
#endif
    read_debug_bytes(input, section, &data);
    if (!section->entry_size) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    } else {
        remainder = (unsigned int)section->size % section->entry_size;
    }
    if (remainder) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    } else {
        count = (unsigned int)section->size / section->entry_size;
    }
    relocs = stock_malloc(sizeof(*relocs) * count);
    if (!relocs) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    input->debug_relocs = relocs;
    read_debug_relocs(data, relocs, count);
    stock_free(data);
    return count;
}

void SHC_CDECL read_debug_relocs(const unsigned char *p,
                                 lnk_debug_reloc *relocs, unsigned int count)
{
    unsigned int i;

    for (i = 0; i < count; ++i, ++relocs) {
        relocs->offset = read_be32(&p);
        relocs->info = read_be32(&p);
    }
}

unsigned int SHC_CDECL load_line_relocs(lnk_debug_file *input,
                                        const lnk_shdr *section)
{
    unsigned char *data;
    unsigned int remainder, count;
    lnk_line_reloc *relocs;

#if !defined(_MSC_VER)
    // Each use of remainder and count follows a store or fatal_exit, which
    // never returns. The native compiler can't see that, and would warn of
    // an unset value.
    remainder = count = 0;
#endif
    read_debug_bytes(input, section, &data);
    if (!section->entry_size) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    } else {
        remainder = (unsigned int)section->size % section->entry_size;
    }
    if (remainder) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, input->name, 0, 0);
        fatal_exit();
    } else {
        count = (unsigned int)section->size / section->entry_size;
    }
    relocs = stock_malloc(sizeof(*relocs) * count);
    if (!relocs) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    input->line_relocs = relocs;
    read_line_relocs(data, relocs, count, input->line_base);
    stock_free(data);
    return count;
}

void SHC_CDECL read_line_relocs(const unsigned char *data,
                                lnk_line_reloc *relocs, unsigned int count,
                                unsigned int base)
{
    // Both originals copy data to a local, and read_be32 steps the copy. VC4.1
    // and VC5.0 make the copy only through p. Advancing data instead of p
    // shortens the function by 14 bytes in R10 and 1 byte in R26.
    const unsigned char *p = data;
    unsigned int i;

    for (i = 0; i < count; ++i, ++relocs) {
        relocs->offset = read_be32(&p);
        relocs->info = read_be32(&p);
        relocs->source = relocs->offset - 4;
        relocs->target = base + relocs->source;
    }
}

void SHC_CDECL write_debug_bytes(const unsigned char **src, unsigned int size,
                                 void *file)
{
#if !defined(_MSC_VER)
    // With 64-bit pointers, an int step would go back for a size over
    // INT_MAX.
    unsigned int advance = size;
#else
    // VC4.1 keeps the buffer pointer in ECX, as R10 does, only with this
    // signed step apart from size. With 32-bit pointers both steps agree.
    int advance = (int)size;
#endif

    if (stock_fwrite(*src, 1, size, file) != size) {
        report_error(LNK_CANNOT_WRITE_STAGED, 0, 0, 0);
        fatal_exit();
    }
    *src += advance;
}

void SHC_CDECL copy_debug_bytes(unsigned char **dest, const unsigned char **src,
                                int length)
{
    int i;

    for (i = 0; i < length; ++i) {
        (*dest)[i] = (*src)[i];
    }
    *dest += length;
    *src += length;
}

void SHC_CDECL free_debug_ranges(lnk_range_block *block)
{
    lnk_range_block *next;

    while (block) {
        next = block->next;
        stock_free(block);
        block = next;
    }
}

void SHC_CDECL strip_debug_drive(const char **path)
{
    const char *p = *path;
    int i;

    for (i = 0; p[i]; ++i) {
        if (p[i] == ':' && p[i + 1] == '/') {
            *path = p + i + 1;
            break;
        }
    }
}
