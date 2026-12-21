// The row of a literal pool's padding before a long, in the second
// pass.
#include "asmsh/text.h"
#include "asmsh_code_row.h"
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

void SHC_CDECL emit_pool_padding(void)
{
    UNUSED_LOCAL(int unused[2]);
    int fill, print_listing;

    g_source_line++;
    read_pool_padding();
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original stores the cursor, then the size's high word, before
    // the code, as VC4.0 at /O2 does only for volatile objects.
    *(const char *volatile *)&g_render_cursor = RENDER(render_bytes);
    *(volatile unsigned int *)&g_statement_size.high = 0;
    RENDER(render_bytes)[0] = (char)(g_pool_alignment_code >> 8);
    RENDER(render_bytes)[1] = (char)g_pool_alignment_code;
    g_render_remaining = 2;
    g_statement_size.low = 2;
#else
    g_render_cursor = RENDER(render_bytes);
    STORE_CODE((short)g_pool_alignment_code);
#endif
    print_listing = listing_visible();
    if (print_listing) {
        if (!(signed char)g_render_address_set) {
            RENDER(render_address).high = LOCATION.high;
            RENDER(render_address).low = LOCATION.low;
        }
        LIST_CODE_ROW(TEXT_POOL_ALIGNMENT, 15, fill);
    }
    FINISH_CODE();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}
