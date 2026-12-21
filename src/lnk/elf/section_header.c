// The section headers of the ELF output with debug sections.
// build_section_header has a file of its own because VC4.1 builds R10's
// original here. Below build.c's other functions, with the counts of names
// that build them, VC4.1 loads g_shdr_count before g_output_section_count
// for .shstrtab's offset. The original loads g_output_section_count first.
#include "lnk_elf.h"
#include "lnk_tables.h"
#include "lnk_types.h"

#define SHT_PROGBITS 1
#define SHT_STRTAB 3
#define SHT_NOBITS 8

void SHC_CDECL build_section_header(int index, int kind, unsigned int size)
{
    lnk_shdr_entry *entry;
    lnk_output_section *section;
    lnk_program *program;
    lnk_phdr *first;

    new_section_header(&entry);
    switch (kind) {
    case SHDR_SECTION:
        section = &g_output_sections[index];
        program = section->program;
        first = program->first;
        entry->header.name = program->name_offset;
        entry->header.flags = first->flags;
        if (!program->initialized) {
            entry->header.type = SHT_NOBITS;
        }
        // Both branches store SHT_PROGBITS. R10's and R26's originals still
        // test the section's type, so the test stays.
        else if (section->attributes & TYPE_MASK) {
            entry->header.type = SHT_PROGBITS;
        } else {
            entry->header.type = SHT_PROGBITS;
        }
        entry->header.address = first->virtual_address;
        entry->header.offset = program->offset;
        entry->header.size = program->size;
        entry->header.link = 0;
        entry->header.info = 0;
        entry->header.alignment = first->alignment;
        entry->header.entry_size = 0;
        break;
    case SHDR_LINE:
        entry->header.name = g_line_name_offset;
        entry->header.type = SHT_PROGBITS;
        entry->header.flags = 0;
        entry->header.address = 0;
        entry->header.offset = ELF_HEADER_SIZE +
                               PROGRAM_HEADER_SIZE * g_output_section_count +
                               size + g_debug_spool.total + g_program_padding;
        entry->header.size = g_line_spool.total;
        entry->header.link = 0;
        entry->header.info = 0;
        entry->header.alignment = 1;
        entry->header.entry_size = 0;
        break;
    case SHDR_DEBUG:
        entry->header.name = g_debug_name_offset;
        entry->header.type = SHT_PROGBITS;
        entry->header.flags = 0;
        entry->header.address = 0;
        entry->header.offset = ELF_HEADER_SIZE +
                               PROGRAM_HEADER_SIZE * g_output_section_count +
                               size + g_program_padding;
        entry->header.size = g_debug_spool.total;
        entry->header.link = 0;
        entry->header.info = 0;
        entry->header.alignment = 1;
        entry->header.entry_size = 0;
        break;
    case SHDR_NAMES:
        entry->header.name = g_names_offset;
        entry->header.type = SHT_STRTAB;
        entry->header.flags = 0;
        entry->header.address = 0;
        entry->header.offset =
            ELF_HEADER_SIZE + PROGRAM_HEADER_SIZE * g_output_section_count +
            size + SECTION_HEADER_SIZE * g_shdr_count + g_debug_spool.total +
            g_line_spool.total + g_program_padding;
        entry->header.size = g_name_bytes;
        entry->header.link = 0;
        entry->header.info = 0;
        entry->header.alignment = 1;
        entry->header.entry_size = 0;
        break;
    }
}
