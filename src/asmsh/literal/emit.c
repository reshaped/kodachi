// The second pass's writer of a literal pool.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_pass.h"
#include "asmsh_source.h"

void SHC_CDECL emit_pool(void)
{
    asmsh_value held_size;
    short expected;
    asmsh_section *named_section;
    short jumped;
    short distance;
    UNUSED_LOCAL(int unused_room[2]);
    UNUSED_LOCAL(int empty);
    int saved_line;
    int i;
    UNUSED_LOCAL(int idle_word);
    UNUSED_LOCAL(int free_word);
    char *path;
    short read_status;

    save_listing_state();
    // Both originals save the high word alone, and R10's saves it in both
    // words and restores it from both.
    held_size.high = g_statement_size.high;
    held_size.low = g_statement_size.high;
    clear_listing_marks();
    read_status =
        read_record_bytes((unsigned char *)&g_pool_start,
                          (signed char)g_packet.length & 0xff, &g_packet_queue);
    if (read_status == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    expected = g_pool_start.count;
    jumped = g_pool_start.branch;
    g_listing_label[0] = g_pool_start.label[0];
    g_listing_label[1] = g_pool_start.label[1];
    g_listing_label[2] = g_pool_start.label[2];
    g_listing_flags = (char)g_pool_start.flags;
    g_row_flags = ROW_DATA;
    distance = g_pool_start.size;
    named_section = g_pool_start.section;
    print_pool_start(named_section);
    if (jumped == 1) {
        emit_pool_branch(distance, named_section);
    }
    saved_line = g_file_line;
    path = g_diagnostic_path;
    for (i = 0; i < expected;) {
        read_status = next_record(PACKET, 2, &g_packet_queue);
        if (read_status == -1) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
        switch ((signed char)g_packet.tag) {
        case TAG_LITERAL:
            emit_pool_literal();
            i++;
            break;
        case TAG_POOL_PADDING:
            emit_pool_padding();
            i++;
            break;
        }
    }
    g_file_line = saved_line;
    g_diagnostic_path = path;
    print_pool_end(named_section);
    restore_listing_marks();
    g_statement_size.high = held_size.high;
    g_statement_size.high = held_size.low;
}
