// The .DWF file's section names, from their spill and their buffer, with
// their header. Alone in its source, as the other three writers are. R10
// builds it in one unit with elf/unit.c and elf/sections.c, in the order
// r10/sections.c gives.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"

int SHC_CDECL write_section_names(void)
{
    int file_offset, total, status, bytes;
    signed char c;
    UNUSED_LOCAL(int unused_word);

    file_offset = ftell(g_elf_file);
    total = 0;
    if (g_section_names.path[0]) {
        g_section_names.spill = fopen(g_section_names.path, "rb");
        while ((c = (char)fgetc(g_section_names.spill)) != EOF) {
            total++;
            status = fputc(c & 0xff, ELF_STREAM);
            if (status == EOF) {
                report_error(ASMSH_FILE_INPUT_ERROR, NULL);
                return 1;
            }
        }
    }
    bytes = (int)(g_section_names.end - g_section_names.start);
    status = (int)fwrite(g_section_names.start, 1, bytes, ELF_STREAM);
    if (bytes > status) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    total += bytes;
    status = write_elf_section_header(ELF_SHSTRTAB, file_offset, total);
    if (status) {
        return status;
    }
    return 0;
}
