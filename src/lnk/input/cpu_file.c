// The CPU file that CPU names: its header, which must match the target, and
// its memory ranges.
#include "lnk_crt.h"
#include "lnk_elf.h"
#include "lnk_input.h"
#include "lnk_io.h"
#include "lnk_tables.h"

// Read n bytes of g_cpu_file into dest. A short read returns from the
// function that uses this: LNK_ILLEGAL_CPU_FILE at end of file, or
// LNK_CANNOT_READ after an error.
#define READ_CPU(dest, n)                                                      \
    if (stock_fread((dest), 1, (n), g_cpu_file) != (n)) {                      \
        return g_cpu_file->flags & STREAM_EOF ? LNK_ILLEGAL_CPU_FILE           \
                                              : LNK_CANNOT_READ;               \
    }

// The size of a range record in the CPU file, whose fields are big-endian.
#define CPU_RANGE_BYTES 14

int SHC_CDECL read_cpu_header(void)
{
#if SHC_RELEASE == 5010
    char magic[4], bytes[6];
#else
    char magic[4], byte;
#endif

    READ_CPU(magic, 4);
    if (magic[0] != 'C' || magic[1] != 'P' || magic[2] != 'U' ||
        magic[3] != 'I') {
        return LNK_ILLEGAL_CPU_FILE;
    }
#if SHC_RELEASE == 5010
    // Six zero bytes match any target. R26 has no such case.
    READ_CPU(bytes, 6);
    if (!bytes[0] && !bytes[1] && !bytes[2] && !bytes[3] && !bytes[4] &&
        !bytes[5]) {
        return 0;
    }
    if ((char)g_cpu_code != bytes[0]) {
        goto mismatch;
    }
    if ((char)((bytes[1] & (ATTRIBUTE_WIDTH_MASK << ATTRIBUTE_WIDTH_SHIFT)) >>
               ATTRIBUTE_WIDTH_SHIFT) != (char)g_cpu_variant ||
        (char)((bytes[1] >> ATTRIBUTE_BANKED_SHIFT) & 1) != (char)g_cpu_flag) {
        goto mismatch;
    }
    if ((char)g_address_width != bytes[2]) {
        goto mismatch;
    }
    if ((char)g_bank_width != bytes[3]) {
        goto mismatch;
    }
    if ((char)g_bank_shift != bytes[4]) {
        goto mismatch;
    }
#else
    READ_CPU(&byte, 1);
    if ((char)g_cpu_code != byte) {
        goto mismatch;
    }
    READ_CPU(&byte, 1);
    if ((char)g_cpu_variant !=
            (char)((byte >> ATTRIBUTE_WIDTH_SHIFT) & ATTRIBUTE_WIDTH_MASK) ||
        (char)g_cpu_flag != (char)((byte >> ATTRIBUTE_BANKED_SHIFT) & 1)) {
        goto mismatch;
    }
    READ_CPU(&byte, 1);
    if ((char)g_address_width != byte) {
        goto mismatch;
    }
    READ_CPU(&byte, 1);
    if ((char)g_bank_width != byte) {
        goto mismatch;
    }
    READ_CPU(&byte, 1);
    if ((char)g_bank_shift != byte) {
        goto mismatch;
    }
    // The sixth byte after the magic is read and not compared.
    READ_CPU(&byte, 1);
#endif
    return 0;
    // Both originals share this return. VC4.1 and VC5.0 build it once only from
    // the jumps to mismatch. With a return at each test, the function is 35
    // bytes longer in R10 and 28 in R26.
mismatch:
    return LNK_CONFLICTING_DEVICE;
}

int SHC_CDECL read_cpu_records(void)
{
    unsigned char length[2], record[CPU_RANGE_BYTES];
    const unsigned char *p;
    unsigned short count, i;
    int index;

    READ_CPU(length, 2);
    p = length;
    count = read_be16(&p);
    index = resize_table(LNK_CPU_RECORD_TABLE, count);
    g_cpu_records = g_cpu_record_table;
    for (i = 0; i < count; ++i, ++index) {
        READ_CPU(record, CPU_RANGE_BYTES);
        p = record;
        g_cpu_records[index].kind = read_be16(&p);
        if (g_cpu_records[index].kind > LAST_MEMORY_KIND &&
            g_cpu_records[index].kind < RANGE_INACCESSIBLE) {
            resize_table(LNK_CPU_RECORD_TABLE, -count);
            return LNK_ILLEGAL_CPU_FILE;
        }
        g_cpu_records[index].first = read_be32(&p);
        g_cpu_records[index].last = read_be32(&p);
        g_cpu_records[index].attributes = read_be16(&p);
        g_cpu_records[index].index = read_be16(&p);
    }
    return 0;
}
