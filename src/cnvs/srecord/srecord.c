// Build S-records in a buffer of two-character words: the address, each
// data byte, the count and checksum, and the S0 record of a file's name.
#include "cnvs_srecord.h"
#include <string.h>

// A DOS 8.3 name's stem and extension, in bytes.
#define STEM_BYTES 8
#define EXTENSION_BYTES 3
// The width of an S0 record's zero address, in bytes.
#define HEADER_ADDRESS_BYTES 2
// The word of an S0 record where its name starts, after the tag, the
// count and the address.
#define HEADER_NAME_WORD (2 + HEADER_ADDRESS_BYTES)

unsigned char SHC_CDECL srecord_address_width(const unsigned int *address)
{
    unsigned int mask;
    unsigned char width;

    mask = 0xff000000U;
    width = 4;
    while (width > 2 && (mask & *address) == 0) {
        mask >>= 8;
        width--;
    }
    return width;
}

int SHC_CDECL write_srecord_address(signed char width,
                                    const unsigned int *address)
{
    signed char bytes[4];
    signed char *value;
    unsigned short *out;

    // On a little-endian host value[0] is the low byte. The loop writes
    // the low width bytes, most significant first. memcpy writes through
    // value. With bytes in its place, VC4.0 loads g_output before it saves
    // EBX and ESI. In the loop, either builds the same.
    value = bytes;
    memcpy(value, address, sizeof(bytes));
    out = g_output->record + 2;
    while (--width >= 0) {
        write_hex_byte(value[(int)width], (unsigned char *)out++);
    }
    return 0;
}

int SHC_CDECL write_hex_byte(signed char value, unsigned char *output)
{
    g_encoded_pair.packed = encode_hex_pair(value);
    output[0] = g_encoded_pair.digits[0];
    output[1] = g_encoded_pair.digits[1];
    return 0;
}

unsigned short SHC_CDECL encode_hex_pair(signed char value)
{
    g_high_nibble = (value >> 4) & 15;
    g_low_nibble = value & 15;
    if (g_high_nibble >= 10) {
        g_hex_text.digits[0] = g_high_nibble + 'A' - 10;
    } else {
        g_hex_text.digits[0] = g_high_nibble + '0';
    }
    if (g_low_nibble >= 10) {
        g_hex_text.digits[1] = g_low_nibble + 'A' - 10;
    } else {
        g_hex_text.digits[1] = g_low_nibble + '0';
    }
    // The original reads the word through a global pointer. With
    // g_hex_text.packed returned directly, VC4.0 emits 13 fewer bytes.
    g_hex_word = &g_hex_text.packed;
    return *g_hex_word;
}

int SHC_CDECL finish_srecord(short address_bytes, short data_bytes,
                             unsigned short *words)
{
    unsigned char *line;

    line = (unsigned char *)words;
    // The count covers the address, the data and the checksum. The
    // checksum complements the low byte of the sum of the count, address
    // and data.
    g_srecord_byte_count = address_bytes + data_bytes + 1;
    g_output_cursor = line + 2;
    write_hex_byte(g_srecord_byte_count, g_output_cursor);
    g_checksum_cursor = words + 1;
    g_record_sum = 0;
    for (g_record_index = 1; g_record_index <= g_srecord_byte_count;
         g_record_index++) {
        g_record_sum += decode_hex_pair(*g_checksum_cursor++);
    }
    g_checksum = ~g_record_sum;
    g_output_cursor = line + 2 * g_srecord_byte_count + 2;
    write_hex_byte(g_checksum, g_output_cursor);
    g_output_cursor += 2;
    *g_output_cursor++ = '\n';
    *g_output_cursor++ = 0;
    return 0;
}

unsigned char SHC_CDECL decode_hex_pair(unsigned short pair)
{
    // The next store to g_hex_byte overwrites this one unread. VC4.0 emits
    // both stores, as the original has them.
    g_hex_byte = 0;
    g_digit_cursor = (const unsigned char *)&pair;
    g_hex_byte = decode_hex_digit(*g_digit_cursor++) << 4;
    g_hex_byte |= decode_hex_digit(*g_digit_cursor);
    return g_hex_byte;
}

signed char SHC_CDECL decode_hex_digit(signed char digit)
{
    g_hex_digit = 0;
    if (digit >= '0' && digit <= '9') {
        g_hex_digit = digit - '0';
    } else if (digit >= 'A' && digit <= 'F') {
        g_hex_digit = digit - 'A' + 10;
    } else if (digit >= 'a' && digit <= 'f') {
        g_hex_digit = digit - 'a' + 10;
    }
    return g_hex_digit;
}

int SHC_CDECL emit_header_record(void)
{
    strcpy((char *)g_output->record, g_header_template);
    encode_output_name();
    finish_srecord(HEADER_ADDRESS_BYTES, STEM_BYTES + EXTENSION_BYTES,
                   g_output->record);
    write_srecord();
    return 0;
}

int SHC_CDECL encode_output_name(void)
{
    const char *name;
    signed char count;

    name = dos_filename(g_output->path);
    g_srecord_cursor = (unsigned char *)(g_output->record + HEADER_NAME_WORD);
    count = 0;
    while (*name && *name != '.' && *name != ';' && count < STEM_BYTES) {
        write_hex_byte(*name, g_srecord_cursor);
        g_srecord_cursor += 2;
        count++;
        name++;
    }
    // Skip what is left of the stem, then the dot.
    while (*name++ != '.') {
    }
    g_srecord_cursor =
        (unsigned char *)(g_output->record + HEADER_NAME_WORD + STEM_BYTES);
    count = 0;
    while (*name && *name != ';' && count < EXTENSION_BYTES) {
        write_hex_byte(*name, g_srecord_cursor);
        g_srecord_cursor += 2;
        count++;
        name++;
    }
    return 0;
}
