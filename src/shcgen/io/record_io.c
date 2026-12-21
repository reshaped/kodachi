// The stage files' reads and writes, each of which ends the run when it
// fails.
#include "shcgen_io.h"
#include "shcgen_request.h"

void SHC_CDECL read_bytes_or_fail(void *buf, unsigned int size, shcgen_file *in)
{
    int got;

    got = read_file_bytes(in, buf, size);
    if (got == -1) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
        return;
    }
    if ((unsigned int)got != size) {
        report_stage_message(SHCGEN_MSG_SHORT_RECORD, 1, 0, 0, 0);
    }
}

short SHC_CDECL read_count_or_fail(void *buf, unsigned int size,
                                   shcgen_file *in)
{
    short got;

    got = (short)read_file_bytes(in, buf, size);
    if (got == -1) {
        report_stage_message(SHCGEN_MSG_READ_FAILED, 1, 0, 0, 0);
    } else if (got != 0 && (unsigned int)got != size) {
        report_stage_message(SHCGEN_MSG_SHORT_RECORD, 1, 0, 0, 0);
    }
    return got;
}

void SHC_CDECL write_bytes_or_fail(const void *buf, unsigned int size,
                                   shcgen_file *out)
{
    if (write_file_bytes(out, buf, (int)size) == -1) {
        report_stage_message(SHCGEN_MSG_WRITE_FAILED, 1, 0, 0, 0);
    }
}
