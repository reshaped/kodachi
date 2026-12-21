// The packet of a REPEAT between the passes.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"

void SHC_CDECL queue_repeat_record(void)
{
    short count;
    unsigned char message[sizeof(asmsh_repeat_record) + 2];
#if !defined(_MSC_VER)
    // g_packet has no pointer's alignment, so the native build fills a
    // record of its own and copies it there.
    asmsh_repeat_record local;
    asmsh_repeat_record *record = &local;
#else
    asmsh_repeat_record *record = (asmsh_repeat_record *)&g_packet;
#endif

    record->loop = g_section->loop;
    record->flags = g_listing_flags;
    record->label[0] = g_listing_label[0];
    record->label[1] = g_listing_label[1];
    record->label[2] = g_listing_label[2];
#if !defined(_MSC_VER)
    memcpy(&g_packet, record, sizeof(*record));
#endif
    ensure_packet_queue();
    message[0] = TAG_REPEAT;
    message[1] = sizeof(asmsh_repeat_record);
    copy_bytes((const unsigned char *)&g_packet, message + 2,
               sizeof(asmsh_repeat_record));
    count = queue_record(message, sizeof(message), &g_packet_queue);
    if (!count) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
}
