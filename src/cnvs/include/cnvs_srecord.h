// Motorola S-records, built two ASCII characters to the word
// (srecord/srecord.c).
#ifndef CNVS_SRECORD_H
#define CNVS_SRECORD_H

#include "cnvs_io.h"

// The most data bytes CNVS puts in an S1, S2 or S3 record.
#define CNVS_LINE_BYTES 16

// The last start at which a full line fits an S1's or an S2's address. A
// line that starts past it takes the wider record, even for one byte.
#define CNVS_S1_LAST_START (0x10000U - CNVS_LINE_BYTES)
#define CNVS_S2_LAST_START (0x1000000U - CNVS_LINE_BYTES)

// A record word: two ASCII characters, digits[0] printed first. A
// record is an array of them. The tag comes first, then each byte as two
// hex digits, and last LF and NUL.
union cnvs_hex_pair {
    unsigned short packed;
    unsigned char digits[2];
};

// The record buffer every output shares.
extern unsigned short g_record_words[];
// Where the next data byte goes in the record being built.
extern unsigned char *g_srecord_cursor;
// -RECORD's choice: 1, 2 or 3 forces S1, S2 or S3. They take 2, 3 and
// 4 address bytes. 0 lets each line choose.
extern unsigned char g_forced_record_type;
// Set by -S9.
extern unsigned char g_append_s9;
// An S0 record with a zero address and a name of 11 blanks, its count
// still unset.
extern const char *g_header_template;

// The scratch values of the functions below, which the original keeps in
// globals. Nothing else reads them.
extern signed char g_high_nibble;
extern signed char g_low_nibble;
extern union cnvs_hex_pair g_hex_text;
extern unsigned short *g_hex_word;
extern union cnvs_hex_pair g_encoded_pair;
extern unsigned char g_hex_byte;
extern const unsigned char *g_digit_cursor;
extern signed char g_hex_digit;
extern signed char g_srecord_byte_count;
extern unsigned char *g_output_cursor;
extern const unsigned short *g_checksum_cursor;
extern unsigned char g_checksum;
extern unsigned char g_record_sum;
extern short g_record_index;

// Return 4, 3 or 2, the fewest bytes that hold *address but never
// fewer than 2. These are the address widths of S3, S2 and S1.
unsigned char SHC_CDECL
srecord_address_width(const unsigned int *address);
// Write the low width bytes of *address, most significant first, at
// words[2] of g_output's record. Return 0.
int SHC_CDECL write_srecord_address(signed char width,
                                    const unsigned int *address);
// Spell value in two uppercase hex digits at output[0] and output[1].
// Return 0.
int SHC_CDECL write_hex_byte(signed char value,
                             unsigned char *output);
// Return the word that spells value in two uppercase hex digits, the
// high nibble first.
unsigned short SHC_CDECL encode_hex_pair(signed char value);
// Finish a record whose tag is at words[0] and whose address and data start
// at words[2]. Write the byte count, address_bytes + data_bytes + 1, at
// words[1]. The checksum and then a word of LF and NUL follow the data. The
// buffer must hold address_bytes + data_bytes + 4 words. Only the sum of
// the lengths matters. For an end record, the caller passes 0 for
// address_bytes and the address width for data_bytes. Return 0.
int SHC_CDECL finish_srecord(short address_bytes, short data_bytes,
                             unsigned short *words);
// Return the byte that the two hex digits of a record word spell.
unsigned char SHC_CDECL decode_hex_pair(unsigned short pair);
// Return the value of a hex digit in either case, or 0 for any other
// character.
signed char SHC_CDECL decode_hex_digit(signed char digit);
// Write g_output's S0 record, which spells the output's file name as a
// DOS 8.3 name, padded with blanks. The stem ends at 8 bytes, a dot or a
// ';'. The extension ends at 3 bytes or a ';'. The name must hold a
// dot, as add_extension makes sure. Return 0.
int SHC_CDECL emit_header_record(void);
// Spell the output's file name into the S0 record at g_output's record,
// which already holds g_header_template. The name must hold a dot, or
// the scan for one reads past the name's end. Return 0.
int SHC_CDECL encode_output_name(void);

#endif // CNVS_SRECORD_H
