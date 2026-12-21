// The object bytes a statement lists.
#include "asmsh_listing.h"
#include "asmsh_memory.h"

void SHC_CDECL append_render_bytes(const unsigned char *bytes, int length)
{
    if (RENDER(render_remaining) < RENDER_KEPT) {
        int count = length;

        copy_bytes(
            bytes,
            (unsigned char *)&RENDER(render_bytes)[RENDER(render_remaining)],
            count);
        RENDER(render_remaining) += count;
        if (RENDER(render_remaining) > RENDER_KEPT) {
            RENDER(render_remaining) = RENDER_KEPT;
        }
    }
}
