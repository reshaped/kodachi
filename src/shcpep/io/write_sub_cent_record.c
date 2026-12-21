// A switch table has one CENT per value in the interval.
#include "shcpep_output.h"

void SHC_CDECL write_sub_cent_record(shc_file *out, const shcpep_psd *rec)
{
    write_sub_bytes(out, &rec->u1.labno, sizeof(rec->u1.labno));
}
