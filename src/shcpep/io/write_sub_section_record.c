// Section directives reuse the file number for the section number.
#include "shcpep_output.h"

void SHC_CDECL write_sub_section_record(shc_file *out, const shcpep_psd *rec)
{
    write_sub_bytes(out, &rec->filno, sizeof(rec->filno));
}
