// The output files written from the programs: the ELF file, with or without
// its debug sections, and the SYSROF file that output_sysrof writes.
#include "lnk_command.h"
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_sidecar.h"
#include "lnk_sysrof.h"
#include "lnk_tables.h"
#include "lnk_types.h"

void SHC_CDECL layout_programs(void)
{
    // VC4.1 builds R10's layout_programs only from this arm. R26's arm makes
    // it load the section count into ESI, where R10 has EDI. It also holds
    // the program in ECX, where R10 has EBP. VC5.0 builds R26's code only
    // from the other arm. This one makes it read the first header through a
    // copy of its address in EAX, not through ESI.
#if SHC_VC4
    int count = g_output_section_count;
    unsigned int offset = ELF_HEADER_SIZE + PROGRAM_HEADER_SIZE * count;
    lnk_phdr *p, *first;
    lnk_program *program;
    int i;

    for (i = 0; count > 0; --count, ++i) {
        program = g_output_sections[i].program;
        first = g_output_sections[i].program->first;
        p = program->first;
        program->size = first->memory_size;
        program->initialized = p->file_size;
        for (p = p->continuation; p; p = p->continuation) {
#else
    unsigned int offset =
        ELF_HEADER_SIZE + PROGRAM_HEADER_SIZE * g_output_section_count;
    lnk_program *program;
    lnk_phdr *first, *p;
    int i, count = g_output_section_count;

    for (i = 0; i < count; ++i) {
        program = g_output_sections[i].program;
        first = program->first;
        program->size = first->memory_size;
        program->initialized = first->file_size;
        for (p = first->continuation; p; p = p->continuation) {
#endif
            program->size += p->memory_size;
            program->initialized += p->file_size;
        }
        if (!program->initialized) {
            program->offset = 0;
        } else {
            while (offset % first->alignment) {
                ++offset;
                ++program->padding;
                ++g_program_padding;
            }
            program->offset = offset;
            offset += program->size;
        }
    }
}

void SHC_CDECL output_elf(void)
{
    const char *path, *dir, *temp, *out, *converted;
    int id, converted_id;
    void *in, *dest;

#if !defined(_MSC_VER)
    // FINISH_OUTPUT reads converted_id only for a little-endian output, which
    // sets it. The native compiler can't see that, and would warn of an unset
    // value.
    converted_id = 0;
#endif
    BEGIN_OUTPUT(g_temp_ext, 1);
    emit_elf_header();
    emit_program_headers();
    emit_programs();
    FINISH_OUTPUT(1);
}

void SHC_CDECL emit_elf_header(void)
{
    unsigned char bytes[ELF_HEADER_FRAME];
    unsigned char *p = bytes;
    int i;

    for (i = 0; i < EI_NIDENT; ++i) {
        *p = g_output_header.ident[i];
        ++p;
    }
    write_be16(&p, g_output_header.type);
    write_be16(&p, g_output_header.machine);
    write_be32(&p, g_output_header.version);
    write_be32(&p, g_output_header.entry);
    write_be32(&p, g_output_header.program_offset);
    write_be32(&p, g_output_header.section_offset);
    write_be32(&p, g_output_header.flags);
    write_be16(&p, g_output_header.header_size);
    write_be16(&p, g_output_header.program_size);
    write_be16(&p, g_output_header.programs);
    write_be16(&p, g_output_header.section_size);
    write_be16(&p, g_output_header.sections);
    write_be16(&p, g_output_header.names);
    write_object_bytes(bytes, ELF_HEADER_SIZE);
}

void SHC_CDECL emit_program_header(const lnk_phdr *header)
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
    write_object_bytes(bytes, PROGRAM_HEADER_SIZE);
}

void SHC_CDECL emit_program_data(const lnk_phdr *header, short initialized,
                                 unsigned int padding)
{
    lnk_data_block *p;
    unsigned int i;

    g_pad_byte = 0;
    // Both originals pad in each branch. With one padding loop ahead of the
    // test, VC4.1 and VC5.0 build one. The function is then 26 bytes shorter
    // in R10 and 18 in R26.
    if (initialized == 1) {
        p = header->chunks->first;
        while (padding > 0) {
            write_object_bytes(&g_pad_byte, 1);
            --padding;
        }
        for (; p; p = p->next) {
            write_object_bytes(p->data, p->length);
        }
    } else {
        while (padding > 0) {
            write_object_bytes(&g_pad_byte, 1);
            --padding;
        }
        for (i = 0; i < header->memory_size; ++i) {
            write_object_bytes(&g_pad_byte, 1);
        }
    }
}

void SHC_CDECL write_object_bytes(const void *src, unsigned int count)
{
    if (stock_fwrite(src, 1, count, g_object_file) != count) {
#if SHC_VC4
        // R10's original adds g_string_table to g_output_id in EAX between
        // the pushes of the two null arguments. VC4.1 does that only through
        // the volatile read. A plain read makes it build the name in ECX and
        // add after both pushes.
        const char *name = *(char *volatile *)&g_string_table + g_output_id;

        report_error(LNK_CANNOT_WRITE, name, 0, 0);
#elif SHC_VC5
        // VC5.0 builds R26's code, which adds in the same place, only through
        // offset. R10's arm makes it add before both pushes, and a plain sum
        // makes it load the two addends in the other order.
        int offset = g_output_id;
        report_error(LNK_CANNOT_WRITE, g_string_table + offset, 0, 0);
#else
        report_error(LNK_CANNOT_WRITE, g_string_table + g_output_id, 0, 0);
#endif
        fatal_exit();
    }
}

void SHC_CDECL free_programs(void)
{
    lnk_program_block *p, *next;

    for (p = g_program_blocks; p; p = next) {
        next = p->next;
        stock_free(p);
    }
}

void SHC_CDECL free_program_headers(void)
{
    lnk_phdr_block *p, *next;

    for (p = g_phdr_blocks; p; p = next) {
        next = p->next;
        stock_free(p);
    }
}

void SHC_CDECL output_sysrof(void)
{
    const char *path, *dir, *temp, *out, *converted;
    int id, converted_id;
    void *in, *dest;

    BEGIN_OUTPUT(g_temp_ext, 0);
    reset_output_tables();
    read_rof_programs();
    emit_rof_headers();
    emit_record_sections();
    // The end record, its checksum 0xfd included, so write_record takes it
    // complete.
    g_library_data[0] = END_RECORD | RECORD_LAST;
    g_library_data[1] = RECORD_OVERHEAD;
    g_library_data[2] = 0xfd;
    write_record(g_library_data, 1);
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_SYSROFPLUS_SIDECAR) {
        emit_sidecar();
    }
    if (OUTPUT_DEBUG_FORMAT == LNK_WRITE_SYSROFPLUS &&
        (g_debug == LNK_OPTION_ON || g_enable_sdebug == 1)) {
        report_error(LNK_NO_DEBUG_INFORMATION, 0, 0, 0);
    }
    free_programs();
    free_chunk_ranges();
    FINISH_OUTPUT(0);
}

void SHC_CDECL append_section_name(const char *src, unsigned int count)
{
    if (g_name_tail->length + count + 1 > LNK_CHUNK_CAPACITY) {
        lnk_data_block *block = (lnk_data_block *)alloc_block(LNK_DATA_BLOCK);
        g_name_tail->next = block;
        g_name_tail = block;
        g_name_tail->length = 0;
    }
    while (count > 0) {
        g_name_tail->data[g_name_tail->length] = *src++;
        ++g_name_pos;
        ++g_name_bytes;
        ++g_name_tail->length;
        --count;
    }
    ++g_name_pos;
    ++g_name_bytes;
    ++g_name_tail->length;
}

void SHC_CDECL output_debug_elf(void)
{
    const char *path, *dir, *temp, *out, *converted;
    unsigned int left;
    void *in, *dest;
    lnk_shdr_block *block;
    int id, converted_id;
    int i;

#if !defined(_MSC_VER)
    // As in output_elf, the native build clears converted_id.
    converted_id = 0;
#endif
    BEGIN_OUTPUT(g_debug_temp_ext, 1);
    emit_elf_header();
    emit_program_headers();
    emit_programs();
    emit_debug_data();
    emit_line_data();
    block = g_shdr_blocks;
    left = g_shdr_count;
    while (block && left > 0) {
        for (i = 0; i < LNK_BLOCK_ENTRIES; ++i) {
            if (!left) {
                break;
            }
            emit_section_header(&block->entries[i].header);
            --left;
        }
        block = block->next;
    }
    emit_section_names();
    FINISH_OUTPUT(1);
}

void SHC_CDECL free_section_headers(void)
{
    lnk_shdr_block *p, *next;

    for (p = g_shdr_blocks; p; p = next) {
        next = p->next;
        stock_free(p);
    }
}

void SHC_CDECL free_section_names(void)
{
    lnk_data_block *p, *next;

    for (p = g_name_blocks; p; p = next) {
        next = p->next;
        stock_free(p);
    }
}

void SHC_CDECL emit_section_header(const lnk_shdr *header)
{
    unsigned char bytes[SECTION_HEADER_FRAME];
    unsigned char *p = bytes;

    write_be32(&p, header->name);
    write_be32(&p, header->type);
    write_be32(&p, header->flags);
    write_be32(&p, header->address);
    write_be32(&p, header->offset);
    write_be32(&p, header->size);
    write_be32(&p, header->link);
    write_be32(&p, header->info);
    write_be32(&p, header->alignment);
    write_be32(&p, header->entry_size);
    write_object_bytes(bytes, SECTION_HEADER_SIZE);
}

void SHC_CDECL emit_debug_data(void)
{
    unsigned char *p;

    if (g_debug_spool.name) {
        unsigned int count;

        g_debug_spool.file = stock_fopen(g_debug_spool.name, g_elf_read_mode);
        if (!g_debug_spool.file) {
            report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
            fatal_exit();
        }
        p = (unsigned char *)stock_malloc(g_debug_spool.stored);
        if (!p) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        count = stock_fread(p, 1, g_debug_spool.stored, g_debug_spool.file);
        if (count < g_debug_spool.stored) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        write_object_bytes(p, g_debug_spool.stored);
        stock_free(p);
        if (stock_fclose(g_debug_spool.file)) {
            report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
            fatal_exit();
        }
        if (stock_remove(g_debug_spool.name)) {
            report_error(LNK_CANNOT_DELETE_STAGED, 0, 0, 0);
            fatal_exit();
        }
    }
    if (g_debug_spool.data) {
        write_object_bytes(g_debug_spool.data, g_debug_spool.used);
    }
    stock_free(g_debug_spool.data);
}

void SHC_CDECL emit_line_data(void)
{
    unsigned char *p;

    if (g_line_spool.name) {
        unsigned int count;

        g_line_spool.file = stock_fopen(g_line_spool.name, g_elf_read_mode);
        if (!g_line_spool.file) {
            report_error(LNK_CANNOT_OPEN_STAGED, 0, 0, 0);
            fatal_exit();
        }
        p = (unsigned char *)stock_malloc(g_line_spool.stored);
        if (!p) {
            report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
            fatal_exit();
        }
        count = stock_fread(p, 1, g_line_spool.stored, g_line_spool.file);
        if (count < g_line_spool.stored) {
            report_error(LNK_CANNOT_READ_STAGED, 0, 0, 0);
            fatal_exit();
        }
        write_object_bytes(p, g_line_spool.stored);
        stock_free(p);
        if (stock_fclose(g_line_spool.file)) {
            report_error(LNK_CANNOT_CLOSE_STAGED, 0, 0, 0);
            fatal_exit();
        }
        if (stock_remove(g_line_spool.name)) {
            report_error(LNK_CANNOT_DELETE_STAGED, 0, 0, 0);
            fatal_exit();
        }
    }
    if (g_line_spool.data) {
        write_object_bytes(g_line_spool.data, g_line_spool.used);
    }
    stock_free(g_line_spool.data);
}

void SHC_CDECL emit_section_names(void)
{
    lnk_data_block *p;

    for (p = g_name_blocks; p; p = p->next) {
        write_object_bytes(p->data, p->length);
    }
}

void SHC_CDECL emit_program_headers(void)
{
    lnk_phdr header;
    lnk_program *program;
    lnk_phdr *first;
    int count = g_output_section_count, i;

    // VC4.1 builds R10's loop only from this countdown. It tests count in ESI
    // and counts it down in the body. With i < count, it tests
    // g_output_section_count in memory and counts down at the foot.
    for (i = 0; count > 0; --count, ++i) {
        program = g_output_sections[i].program;
        first = program->first;
        header.type = first->type;
        header.offset = program->offset;
        header.virtual_address = first->virtual_address;
        header.physical_address = first->physical_address;
        // VC4.1 builds R10's file_size only from the conditional
        // expression, which stores EAX, the zero it tested. The if makes it
        // keep zero in EBX and store it on a branch of its own. VC5.0 builds
        // R26's file_size only from the if, which places the zero's store
        // ahead of the size's. The expression makes it place the size's store
        // first.
#if SHC_VC4
        header.file_size =
            program->initialized ? program->size : program->initialized;
#else
        if (!program->initialized) {
            header.file_size = 0;
        } else {
            header.file_size = program->size;
        }
#endif
        header.memory_size = program->size;
        header.flags = first->flags;
        header.alignment = first->alignment;
        emit_program_header(&header);
    }
}

void SHC_CDECL emit_programs(void)
{
    lnk_program *program;
    lnk_phdr *p;
    int count = g_output_section_count, i;

    // As in emit_program_headers, VC4.1 builds R10's loop only from the
    // countdown.
    for (i = 0; count > 0; --count, ++i) {
        program = g_output_sections[i].program;
        p = program->first;
        if (program->initialized) {
            if (p->chunks) {
                emit_program_data(p, 1, program->padding);
            } else {
                emit_program_data(p, 0, program->padding);
            }
            for (p = p->continuation; p; p = p->continuation) {
                if (p->chunks) {
                    emit_program_data(p, 1, 0);
                } else {
                    emit_program_data(p, 0, 0);
                }
            }
        }
    }
}

unsigned int SHC_CDECL program_file_bytes(void)
{
    unsigned int bytes = 0;
    // VC4.1 builds R10's sum only from this arm, which adds initialized
    // when it is 0. R26's if makes it compare initialized in memory and skip
    // the add. VC5.0 builds R26's code only from the if. This arm makes it
    // add a zeroed ECX instead of skipping.
#if SHC_VC4
    int count = g_output_section_count;
    unsigned int initialized;
    lnk_program *program;
    int i;

    for (i = 0; count > 0; --count, ++i) {
        program = g_output_sections[i].program;
        initialized = program->initialized;
        bytes += initialized == 0 ? initialized : program->size;
    }
#else
    lnk_program *program;
    int i, count = g_output_section_count;

    for (i = 0; i < count; ++i) {
        program = g_output_sections[i].program;
        if (program->initialized) {
            bytes += program->size;
        }
    }
#endif
    return bytes;
}
