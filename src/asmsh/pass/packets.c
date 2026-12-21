// The packets' queue: a packet is written as one record, its tag and its
// length first, and read back as two, the tag and the length, then the
// data.
#include "asmsh_diagnostic.h"
#include "asmsh_file.h"
#include "asmsh_memory.h"
#include "asmsh_pass.h"
#include "asmsh_tables.h"

#if SHC_VC4
// R26's original ORs the bit into memory, as VC4.0 at /O2 does only for a
// volatile store. From a plain one it loads the byte, ORs it in AL and
// stores it back.
#define OPEN_PACKETS()                                                         \
    (*(volatile unsigned char *)&g_file_flags =                                \
         (unsigned char)((signed char)g_file_flags | FILE_PACKETS))
#else
#define OPEN_PACKETS() (g_file_flags |= FILE_PACKETS)
#endif

void SHC_CDECL queue_packet(int tag, int size)
{
    asmsh_packet packet;
    short written;

    ensure_packet_queue();
    packet.tag = (unsigned char)tag;
    packet.length = (unsigned char)size;
    copy_bytes(PACKET, packet.data, size);
    written =
        queue_record((const unsigned char *)&packet, size + 2, &g_packet_queue);
    if (!written) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
}

void SHC_CDECL write_packet(int tag, const void *data, int size)
{
    short written;

    g_packet.tag = (unsigned char)tag;
    g_packet.length = (unsigned char)size;
    copy_bytes(data, g_packet.data, size);
    written = queue_record(PACKET, size + 2, &g_packet_queue);
    if (!written) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
}

void SHC_CDECL ensure_packet_queue(void)
{
    FILE *stream;

    if (!((signed char)g_file_flags & FILE_PACKETS)) {
        if ((signed char)g_pass == 1) {
            if (!g_elf_temp_path) {
                select_output_path(PATH_PACKETS);
            }
            stream = open_record_queue(&g_packet_queue, g_packet_write_mode);
            if (!stream) {
                report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
            }
            g_packet_stream = stream;
            OPEN_PACKETS();
        } else {
            stream = open_record_queue(&g_packet_queue, g_packet_read_mode);
            if (!stream) {
                report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
            }
            g_packet_stream = stream;
            OPEN_PACKETS();
        }
    }
}

int SHC_CDECL next_packet_tag(void)
{
    int kind;
    short size;

    ensure_packet_queue();
    size = next_record(PACKET, 2, &g_packet_queue);
#if !defined(_MSC_VER)
    if (size <= 0) {
        return -1;
    }
#else
    // next_record returns 0 at the queue's end, and never -1, so the
    // originals go on to the tag the packet read last left in g_packet.
    if (size == -1) {
        return -1;
    }
#endif
    switch ((signed char)g_packet.tag) {
    case TAG_OPERANDS:
        kind = TAG_OPERANDS;
        break;
    case TAG_DIRECTIVE:
        kind = TAG_DIRECTIVE;
        break;
    case TAG_LISTING:
        kind = TAG_LISTING;
        break;
    case TAG_MARKS:
        kind = TAG_MARKS;
        break;
    case TAG_POOL:
        kind = TAG_POOL;
        break;
    case TAG_DSP:
        kind = TAG_DSP;
        break;
    case TAG_REPEAT:
        kind = TAG_REPEAT;
        break;
    default:
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
#if !defined(_MSC_VER)
        // The report ends the run. The return is for a compiler that can't
        // know it, and would find kind unset.
        return -1;
#endif
    }
    return kind;
}

// read_record_bytes returns 0 or the bytes it read, never -1: here and in
// the readers below, the originals' test of -1 never reports.
void SHC_CDECL load_directive_packet(void)
{
    short received;

    if ((signed char)g_packet.length) {
        received = read_record_bytes(
            PACKET, (signed char)g_packet.length & 0xff, &g_packet_queue);
        if (received == -1) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
    }
}

void SHC_CDECL read_packet(int tag, void *data)
{
    short received;

    received = next_record(PACKET, 2, &g_packet_queue);
    if (received == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    if ((signed char)g_packet.tag != (signed char)tag) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    received = read_record_bytes(data, (signed char)g_packet.length & 0xff,
                                 &g_packet_queue);
    if (received == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
}

void SHC_CDECL queue_dsp_packet(int tag, int size)
{
    asmsh_packet packet;
    short written;

    ensure_packet_queue();
    packet.tag = (unsigned char)tag;
    packet.length = (unsigned char)size;
    copy_bytes(PACKET, packet.data, size);
    written =
        queue_record((const unsigned char *)&packet, size + 2, &g_packet_queue);
    if (!written) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
}

void SHC_CDECL load_dsp_packet(void)
{
    short size, received;
    UNUSED_LOCAL(int unused_slot);

    size = (signed char)g_packet.length & 0xff;
    if (size) {
        received = read_record_bytes(PACKET, size, &g_packet_queue);
        if (received == -1) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
    }
}

void SHC_CDECL load_repeat_packet(void)
{
    short size, received;
    UNUSED_LOCAL(int unused_slot);

    size = (signed char)g_packet.length & 0xff;
    if (size) {
        received = read_record_bytes(PACKET, size, &g_packet_queue);
        if (received == -1) {
            report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
        }
    }
}
