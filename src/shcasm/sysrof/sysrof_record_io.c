// Channel 1's records: their framing and the values that go into them, and the
// relocation entries staged for the relocation records.

#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_state.h"
#include "shcasm_sysrof.h"

// The bits of a relocation entry's flags.
#define RELOC_ALWAYS 0x04
#define RELOC_ABSOLUTE 0x03

// A record of one of these tags never splits what one append gives it.
#define KEEPS_APPENDS_WHOLE(tag)                                               \
    ((tag) == SHCASM_SYSROF_TAG_DEBUG_HEADER ||                                \
     (tag) == SHCASM_SYSROF_TAG_SYMBOL || (tag) == SHCASM_SYSROF_TAG_FILES ||  \
     (tag) == SHCASM_SYSROF_TAG_LINES || (tag) == SHCASM_SYSROF_TAG_PROLOG)

// Move the next byte at data into a channel's buffer. VC6, R04 to R13, builds
// the original only where the store itself steps cur. From the plain arm it
// steps data before the store, not after. At /Od, R26 and R28 build theirs
// only from the plain arm.
#if SHC_VC6
#define MOVE_DATA_BYTE(channel, data)                                          \
    do {                                                                       \
        *g_output_channels[channel].cur++ = *(const char *)(data);             \
        (data) = (const char *)(data) + 1;                                     \
    } while (0)
#else
#define MOVE_DATA_BYTE(channel, data)                                          \
    do {                                                                       \
        *g_output_channels[channel].cur = *(const char *)(data);               \
        (data) = (const char *)(data) + 1;                                     \
        g_output_channels[channel].cur++;                                      \
    } while (0)
#endif

void SHC_CDECL append_reloc_entry_header(int offset, short size, int rel)
{
    char flags;

    if ((char)g_request->little_endian == 0) {
        flags = (char)((rel != 0 ? 0 : RELOC_ABSOLUTE) | RELOC_ALWAYS);
    } else {
        flags = (char)((rel != 0 ? 0 : RELOC_ABSOLUTE) | ((size * 2) - 16) |
                       RELOC_ALWAYS);
    }
    append_reloc_expression_byte(flags);
    append_reloc_expression_long(offset);
    if ((char)g_request->little_endian == 0) {
        append_reloc_expression_byte(0);
        append_reloc_expression_byte((char)size);
    } else {
        switch (size) {
        case 32:
            append_reloc_expression_byte(24);
            append_reloc_expression_byte(8);
            append_reloc_expression_byte(16);
            append_reloc_expression_byte(8);
            // fall through
        case 16:
            append_reloc_expression_byte(8);
            append_reloc_expression_byte(8);
            // fall through
        case 8:
            append_reloc_expression_byte(0);
            append_reloc_expression_byte(8);
        }
    }
}

void SHC_CDECL append_object_record_bytes(const void *data, int len, int tag)
{
    short channel;
    short available_bytes;

    // R26 and R28 read the channel's number from a local. Without the local
    // they are 228 bytes shorter.
    channel = SHCASM_CHANNEL_OBJECT;
    if (g_object_record_tag != tag || g_object_record_break == 1) {
        if ((g_object_record_tag & SHCASM_SYSROF_TAG_MASK) !=
                (tag & SHCASM_SYSROF_TAG_MASK)
#if SHC_RELEASE >= 5032
            || tag == SHCASM_SYSROF_TAG_RELOC
#endif
        ) {
            *g_output_channels[channel].start |= (char)SHCASM_SYSROF_GROUP_END;
        }
        finish_object_record(g_object_record_tag);
        g_object_record_break = 0;
        g_object_record_tag = tag;
    }
    while (len > 0) {
        if (g_output_channels[channel].cur ==
            g_output_channels[channel].start) {
            if (((tag & 0xff) == SHCASM_SYSROF_TAG_DATA ||
                 (tag & 0xff) == SHCASM_SYSROF_REPEAT_DATA) &&
                g_object_need_section_select == 1) {
                g_output_channels[channel].cur +=
                    build_section_select_record(g_output_channels[channel].cur);
                finish_object_record(SHCASM_SYSROF_TAG_SELECT);
                g_object_need_section_select = 0;
            }
            // finish_object_record fills in the length, and a data record's
            // count.
            *g_output_channels[channel].cur =
                (char)(tag & SHCASM_SYSROF_TAG_MASK);
            g_output_channels[channel].cur += SHCASM_SYSROF_HEAD_BYTES;
            if (tag == SHCASM_SYSROF_TAG_DATA) {
                *g_output_channels[channel].cur = (char)SHCASM_DATA_HAS_OFFSET;
                g_output_channels[channel].cur++;
                store_u32_big_endian(
                    &g_section_object_offsets[g_current_section_kind],
                    g_output_channels[channel].cur);
                g_output_channels[channel].cur += 5;
            }
        }
        available_bytes = (short)(g_output_channels[channel].end -
                                  g_output_channels[channel].cur);
        if (available_bytes >= len) {
            while (len--) {
                MOVE_DATA_BYTE(channel, data);
            }
        } else {
            if ((tag != SHCASM_SYSROF_TAG_DATA || len > 4) &&
                !KEEPS_APPENDS_WHOLE(tag)) {
                len -= available_bytes;
                while (available_bytes--) {
                    MOVE_DATA_BYTE(channel, data);
                }
            }
            finish_object_record(tag);
        }
    }
}

void SHC_CDECL finish_object_record(int tag)
{
    short payload_size;
    short ch;
    short whole_length;

    // The originals read the channel's number from a local. Without it R26 and
    // R28 are 156 bytes shorter. In R10 and R32 to R03, 22 bytes differ.
    ch = SHCASM_CHANNEL_OBJECT;
    if (g_output_channels[ch].cur > g_output_channels[ch].start) {
        whole_length =
            (short)((g_output_channels[ch].cur - g_output_channels[ch].start) +
                    1);
        g_output_channels[ch].start[1] = (char)whole_length;
        if (tag == SHCASM_SYSROF_TAG_DATA) {
            g_section_data_bytes = (short)(g_section_data_bytes + whole_length);
            payload_size = (short)(whole_length - (SHCASM_DATA_HEAD_BYTES + 1));
            g_output_channels[ch].start[SHCASM_DATA_HEAD_BYTES - 1] =
                (char)payload_size;
            g_section_object_offsets[g_current_section_kind] += payload_size;
        }
        *g_output_channels[ch].cur = (char)compute_object_record_checksum();
        g_output_channels[ch].cur++;
        SHCASM_WRITE_BYTES(g_output_channels[ch].fp,
                           g_output_channels[ch].start, whole_length);
        g_output_channels[ch].cur = g_output_channels[ch].start;
    }
}

// These three pass tag on as a short, as the originals do. Without the cast,
// each is 1 byte shorter in VC4's releases, and VC6's code differs.
int SHC_CDECL append_object_record_byte(int value, int tag)
{
    char low_byte;

    low_byte = (char)value;
    append_object_record_bytes(&low_byte, 1, (short)tag);
    return 1;
}

int SHC_CDECL append_object_record_word(int value, int tag)
{
    short big_endian;

    // A little-endian host has value's low word at &value.
    store_u16_big_endian(&value, &big_endian);
    append_object_record_bytes(&big_endian, 2, (short)tag);
    return 2;
}

int SHC_CDECL append_object_record_long(int value, int tag)
{
    int big_endian;

    store_u32_big_endian(&value, &big_endian);
    append_object_record_bytes(&big_endian, 4, (short)tag);
    return 4;
}

int SHC_CDECL append_sized_value_to_data_record(const void *value,
                                                short size_code)
{
    int appended;

    switch (size_code) {
    case SHC_SIZE_BYTE:
        append_object_record_byte(*(const char *)value, SHCASM_SYSROF_TAG_DATA);
        appended = 1;
        break;
    case SHC_SIZE_WORD:
        append_object_record_word(*(const short *)value,
                                  SHCASM_SYSROF_TAG_DATA);
        appended = 2;
        break;
    case SHC_SIZE_LONG:
        append_object_record_long(*(const int *)value, SHCASM_SYSROF_TAG_DATA);
        appended = 4;
        break;
    default:
#if !defined(_MSC_VER)
        // For any other size, the original returns appended without setting
        // it.
        appended = 0;
#endif
        break;
    }
    return appended;
}

int SHC_CDECL append_sized_value_to_repeat_data_record(int value,
                                                       short size_code)
{
    int appended;

    switch (size_code) {
    case SHC_SIZE_BYTE:
        append_object_record_byte((char)value, SHCASM_SYSROF_REPEAT_DATA);
        appended = 1;
        break;
    case SHC_SIZE_WORD:
        append_object_record_word((short)value, SHCASM_SYSROF_REPEAT_DATA);
        appended = 2;
        break;
    case SHC_SIZE_LONG:
        append_object_record_long(value, SHCASM_SYSROF_REPEAT_DATA);
        appended = 4;
        break;
    default:
#if !defined(_MSC_VER)
        // For any other size, the original returns appended without setting
        // it.
        appended = 0;
#endif
        break;
    }
    return appended;
}

short SHC_CDECL compute_object_record_checksum(void)
{
    short sum;
    char *byte;

    sum = 0;
    byte = g_output_channels[SHCASM_CHANNEL_OBJECT].start;
    while (byte != g_output_channels[SHCASM_CHANNEL_OBJECT].cur) {
        sum = (short)(sum + *byte);
        byte++;
    }
    sum = (short)(~sum);
    return sum;
}

void SHC_CDECL append_reloc_expression_byte(int value)
{
    // A little-endian host has value's low byte at &value.
    append_reloc_expression_bytes((const char *)&value, 1);
}

void SHC_CDECL append_reloc_expression_word(int value)
{
    store_u16_big_endian(&value, &value);
    append_reloc_expression_bytes((const char *)&value, 2);
}

void SHC_CDECL append_reloc_expression_long(int value)
{
    store_u32_big_endian(&value, &value);
    append_reloc_expression_bytes((const char *)&value, 4);
}

void SHC_CDECL append_reloc_expression_bytes(const char *data, short len)
{
    if (data == 0) {
        append_reloc_record_bytes(
            g_object_expr_buffer,
            (short)(g_object_expr_cursor - g_object_expr_buffer));
        g_object_expr_cursor = g_object_expr_buffer;
        return;
    }
    if ((int)len > (int)(g_object_expr_end - g_object_expr_cursor)) {
        report_message_at_source_line(0, 0, SHCASM_MSG_EXPRESSION_OVERFLOW, 0,
                                      0);
    }
    while (len--) {
        *g_object_expr_cursor++ = *data++;
    }
}

void SHC_CDECL append_reloc_record_bytes(const char *data, short len)
{
    if ((int)len > (int)(g_object_data_end - g_object_data_cursor)) {
        flush_reloc_records();
    }
    while (len--) {
        *g_object_data_cursor++ = *data++;
    }
}

void SHC_CDECL flush_reloc_records(void)
{
    int size;

    size = (int)(g_object_data_cursor - g_object_data_buffer);
    append_object_record_bytes(g_object_data_buffer, size,
                               SHCASM_SYSROF_TAG_RELOC);
    g_object_data_cursor = g_object_data_buffer;
    g_object_need_section_select = 1;
}
