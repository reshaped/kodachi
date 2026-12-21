// Write the .DWF .str_debug section from the spill file and buffer.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"

int SHC_CDECL write_debug_strings(void)
{
    int file_offset, total, status, bytes;
    signed char c;

    file_offset = ftell(g_elf_file);
    total = 0;
    if (ELF_SPILL(debug_strings).path[0]) {
        ELF_SPILL(debug_strings).spill =
            fopen(ELF_SPILL(debug_strings).path, "rb");
        while ((c = (char)fgetc(ELF_SPILL(debug_strings).spill)) != EOF) {
            total++;
            status = fputc(c & 0xff, ELF_STREAM);
            if (status == EOF) {
                report_error(ASMSH_FILE_INPUT_ERROR, NULL);
                return 1;
            }
        }
    }
    bytes =
        (int)(ELF_SPILL(debug_strings).end - ELF_SPILL(debug_strings).start);
    status = (int)fwrite(ELF_SPILL(debug_strings).start, 1, bytes, ELF_STREAM);
    if (bytes > status) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
        return 1;
    }
    total += bytes;
    status = write_elf_section_header(ELF_STR_DEBUG, file_offset, total);
    if (status) {
        return status;
    }
    return 0;
}
