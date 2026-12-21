// The directives' handlers, as each pass runs them.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_pass.h"

void SHC_CDECL run_directive_first_pass(void)
{
    asmsh_directive_handler *handler;

    handler = g_operation->directive.first_pass;
    if (!handler) {
        report_error(ASMSH_INTERNAL_ERROR_930, NULL);
    }
    handler();
}

#if SHC_VC4
// The originals read a row's code through its address. For R26, VC4.0 at
// /O2 then loads the packet's code at each row, where it loads it once,
// before the loop, if the row's is a plain member.
#define CODE_OF(row) ((signed char)((const unsigned char *)&(row).code)[0])
#else
#define CODE_OF(row) ((row).code)
#endif

void SHC_CDECL run_directive_second_pass(void)
{
    int i;
    asmsh_directive_handler *handler;
#if SHC_RELEASE == 5010
    signed char wanted;

    // R10's original copies the packet's code to a local before the
    // search. R26's reads it at each row.
    wanted = g_packet.tag;
#else
#define wanted ((signed char)g_packet.tag)
#endif
#if !defined(_MSC_VER)
    // The originals call an unset pointer for a code that no row has. The
    // native build reports it as a row without a handler.
    handler = NULL;
#endif

    // g_directives is sorted by name, so the code is found row by row.
    for (i = 0; i < g_directive_count; i++) {
        if (CODE_OF(g_directives[i]) == wanted) {
            handler = g_directives[i].second_pass;
            if (!handler) {
                report_error(ASMSH_INTERNAL_ERROR_930, NULL);
            }
            break;
        }
    }
#if !defined(_MSC_VER)
    if (!handler) {
        report_error(ASMSH_INTERNAL_ERROR_930, NULL);
    }
#endif
    handler();
}
