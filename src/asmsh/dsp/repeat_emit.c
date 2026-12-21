// REPEAT's second pass.
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_listing.h"
#include "asmsh_pass.h"
#include "asmsh_statement.h"

void SHC_CDECL emit_repeat(void)
{
    asmsh_repeat_loop *loop;
    short faulted;
#if !defined(_MSC_VER)
    // g_packet has no pointer's alignment, so the native build reads the
    // record from a copy.
    static asmsh_repeat_record record;

    memcpy(&record, &g_packet, sizeof(record));
    g_repeat_record = &record;
#else
    g_repeat_record = (asmsh_repeat_record *)&g_packet;
#endif
    loop = g_repeat_record->loop;
    faulted = check_repeat_range(loop);
    if (faulted == 1) {
        if (!(signed char)loop->form) {
            g_statement_size.high = 0;
            g_statement_size.low = REPEAT_BYTES;
        } else {
            g_statement_size.high = 0;
            g_statement_size.low = COUNTED_REPEAT_BYTES;
        }
        advance_location();
        g_statement_size.high = 0;
        g_statement_size.low = 0;
        print_listing_diagnostics();
        return;
    }
    g_listing_flags = g_repeat_record->flags;
    g_listing_label[0] = g_repeat_record->label[0];
    g_listing_label[1] = g_repeat_record->label[1];
    g_listing_label[2] = g_repeat_record->label[2];
    g_row_flags = ROW_DATA;
    emit_ldrs(loop);
    emit_ldre(loop);
    if ((signed char)loop->form) {
        emit_setrc(loop);
    }
}
