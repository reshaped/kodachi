// Write the sidecar bytes for r10/fields.c.
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_io.h"
#include "lnk_sidecar.h"

void SHC_CDECL write_elf_bytes(const unsigned char *bytes, unsigned int size,
                               const char *path, void *stream, short temporary)
{
    if (stock_fwrite(bytes, 1, size, stream) != size) {
        if (!temporary) {
            report_error(LNK_CANNOT_WRITE, path, 0, 0);
        } else {
            report_error(LNK_CANNOT_WRITE_STAGED, 0, 0, 0);
        }
        fatal_exit();
    }
}
