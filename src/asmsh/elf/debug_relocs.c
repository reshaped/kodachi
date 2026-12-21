// Write the .DWF .rel.debug section from the spill file and buffer.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"

int SHC_CDECL write_debug_relocs(void)
{
    int position, padding, file_offset, total, rc;
    int wrote, block;
    UNUSED_LOCAL(int unused);

    block = ELF_RELOCATION_LIMIT;
    file_offset = ftell(g_elf_file);
    padding = file_offset % 4;
    if (padding) {
        for (position = 0; position < 4 - padding; position++) {
            if (fputc(0, ELF_STREAM) == EOF) {
                report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
                return 1;
            }
        }
        file_offset += position;
    }
    total = 0;
    if (ELF_SPILL(debug_relocs).path[0]) {
        ELF_SPILL(debug_relocs).spill =
            fopen(ELF_SPILL(debug_relocs).path, "rb");
        while (fread(g_relocation_buffer, ELF_RELOCATION_BYTES, block,
                     ELF_SPILL(debug_relocs).spill) == (unsigned int)block) {
            total += block * ELF_RELOCATION_BYTES;
            wrote = (int)fwrite(g_relocation_buffer, ELF_RELOCATION_BYTES,
                                block, g_elf_file);
            if (wrote < block) {
                report_error(ASMSH_FILE_INPUT_ERROR, NULL);
                return 1;
            }
        }
    }
    rc = (int)fwrite(ELF_SPILL(debug_relocs).entries, ELF_RELOCATION_BYTES,
                     ELF_SPILL(debug_relocs).count, g_elf_file);
    if (rc < ELF_SPILL(debug_relocs).count) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    total += ELF_SPILL(debug_relocs).count * ELF_RELOCATION_BYTES;
    rc = write_elf_section_header(ELF_REL_DEBUG, file_offset, total);
    if (rc) {
        return rc;
    }
    return 0;
}
