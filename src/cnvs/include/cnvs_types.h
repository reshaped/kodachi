// The records and codes that CNVS's driver, readers and converters share.
#ifndef CNVS_TYPES_H
#define CNVS_TYPES_H

#include "shc_abi.h"
#include <stdio.h>

// The SYSROF input and the record read last.
typedef struct cnvs_input {
    const char *path;
    unsigned char is_open;
    int descriptor;
    // The file offset where the last page read began. Only read_page reads
    // it, to catch a failed seek.
    int page_offset;
    // g_page_cursor just past the checksum of the last record read, 1 to
    // 512. A record that ends a page leaves 256 or 512 here, though
    // g_page_cursor becomes -1. Nothing in CNVS reads it.
    int next_cursor;
    // The tag's low seven bits.
    signed char kind;
    // The bytes between the length byte and the checksum.
    unsigned char payload_bytes;
    // The tag's high bit, set on the last record of a group.
    unsigned char last_in_group;
} cnvs_input;

// An input or report read or written as a C stream.
typedef struct cnvs_stream {
    const char *path;
    unsigned char is_open;
    FILE *stream;
} cnvs_stream;

// The input, read as a stream for ELF and through a descriptor for
// SYSROF. Both views start with path and is_open, so each sees the
// other's.
typedef union cnvs_input_file {
    cnvs_input records;
    cnvs_stream buffered;
} cnvs_input_file;

// An output's range_kind. An address range suits ELF and unsegmented
// SYSROF, and a segment range suits segmented SYSROF.
#define CNVS_FULL_OUTPUT 0
#define CNVS_ADDRESS_RANGE 1
#define CNVS_SEGMENT_RANGE 2

// The longest path add_extension extends, and the bytes that path then
// fills with its four-byte extension and terminator.
#define CNVS_EXTENDABLE_PATH_LIMIT 125
#define CNVS_EXTENDED_PATH_BYTES (CNVS_EXTENDABLE_PATH_LIMIT + 5)

// One output file. Every output builds its records in g_record_words, so
// the converters write the outputs one at a time.
typedef struct cnvs_output {
    // The original's path holds a byte fewer than CNVS_EXTENDED_PATH_BYTES.
    // So a path of CNVS_EXTENDABLE_PATH_LIMIT bytes and its extension put
    // the terminator on is_open. open_output then sets is_open to 1.
#if !defined(_MSC_VER)
    char path[CNVS_EXTENDED_PATH_BYTES];
#else
    char path[CNVS_EXTENDED_PATH_BYTES - 1];
#endif
    unsigned char is_open;
    FILE *stream;
    // The data bytes in the output's open SYSROF line. A full output
    // counts every byte, and a ranged one each byte it accepts.
    unsigned char pending_bytes;
    unsigned short *record;
    // A segment range's segment numbers.
    unsigned char first_segment;
    unsigned char last_segment;
    // Inclusive bounds. prepare_sysrof_ranges adds the segment bases to
    // a segment range's offsets.
    unsigned int first;
    unsigned int last;
    signed char range_kind;
    // A ranged output counts each byte it accepts here as in
    // pending_bytes, and writing the line resets both. So the two stay
    // equal. A full output leaves it 0.
    unsigned char range_bytes;
    // Whether the output has written data, which only a ranged output
    // reads. SYSROF sets it as it writes a ranged line, and ELF as it
    // finishes a segment. An ELF segment whose data reaches last ends the
    // output without setting it, even when the data ends at last.
    unsigned char has_prior_data;
    struct cnvs_output *next;
} cnvs_output;

// report_error's codes. CNVS_EMPTY_RANGE and CNVS_DUPLICATE_OPTION are
// warnings.
#define CNVS_BAD_COMMAND (-1)
#define CNVS_FILE_NOT_FOUND (-2)
#define CNVS_OPEN_ERROR (-3)
#define CNVS_READ_ERROR (-4)
#define CNVS_WRITE_ERROR (-5)
#define CNVS_CLOSE_ERROR (-6)
#define CNVS_BAD_FORMAT (-7)
#define CNVS_BAD_FILENAME (-8)
#define CNVS_OUT_OF_MEMORY (-9)
#define CNVS_ADDRESS_OVERFLOW (-10)
#define CNVS_BAD_RANGE (-11)
#define CNVS_EMPTY_RANGE (-12)
#define CNVS_DUPLICATE_OPTION (-13)
#define CNVS_DELETE_ERROR (-14)

#endif // CNVS_TYPES_H
