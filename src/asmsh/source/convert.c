// The conversions between Shift JIS and EUC: of a file's lines as they are
// read, of a character, and of a kept line in place.
#include "asmsh_source.h"

// The bytes a reader asks fgets for, its terminator among them.
#define READ_BYTES 512

// The buffers' sizes. The originals read past their input's terminator,
// and a kana that grows to two bytes writes past their output's end, so the
// native build makes room for both and clears the buffers.
#if !defined(_MSC_VER)
#define READ_ROOM (READ_BYTES + 2)
#define LINE_ROOM (SOURCE_LINE_BYTES + 3)
#else
#define READ_ROOM READ_BYTES
#define LINE_ROOM (SOURCE_LINE_BYTES + 1)
#endif

char *SHC_CDECL read_sjis_as_euc(char *text, FILE *file)
{
    char in[READ_ROOM], output[READ_ROOM];
    int first_byte, low_byte, index, dst_index, i, converted, saved_code;
    char *read_result;

#if !defined(_MSC_VER)
    memset(in, 0, sizeof(in));
    memset(output, 0, sizeof(output));
#endif
    read_result = fgets(in, READ_BYTES, file);
#if !defined(_MSC_VER)
    if (!read_result) {
        return NULL;
    }
#endif
    first_byte = in[0] & 0xff;
    index = 1;
    dst_index = 0;
    while (dst_index < READ_BYTES) {
        low_byte = in[index++] & 0xff;
        saved_code = low_byte;
        converted = sjis_to_euc(&first_byte, &low_byte);
        if (converted) {
            output[dst_index++] = (char)first_byte;
            output[dst_index++] = (char)low_byte;
            if (converted == 2) {
                first_byte = saved_code;
            } else {
                first_byte = in[index++] & 0xff;
                if (!first_byte) {
                    output[dst_index] = (char)first_byte;
                    break;
                }
            }
        } else {
            output[dst_index++] = (char)first_byte;
            if (!first_byte) {
                break;
            }
            first_byte = low_byte;
        }
    }
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        if (i == SOURCE_LINE_BYTES) {
            text[i] = 0;
            break;
        }
        text[i] = output[i];
        if (!output[i]) {
            break;
        }
    }
#if !defined(_MSC_VER)
    return text;
#else
    // The originals return fgets's result, which points into in.
    return read_result;
#endif
}

int SHC_CDECL sjis_to_euc(int *lead, int *trail)
{
    if (sjis_to_jis(lead, trail)) {
        *lead |= 0x80;
        *trail |= 0x80;
        return 1;
    } else if (*lead >= 0xa1 && *lead <= 0xdf) {
        *trail = *lead;
        *lead = EUC_KANA;
        return 2;
    } else {
        return 0;
    }
}

int SHC_CDECL sjis_to_jis(int *lead, int *trail)
{
    if (((*lead >= 0x81 && *lead <= 0x9f) ||
         (*lead >= 0xe0 && *lead <= 0xfc)) &&
        *trail >= 0x40 && *trail <= 0xfc && *trail != 0x7f) {
        return decode_sjis_pair(lead, trail);
    }
    return 0;
}

int SHC_CDECL decode_sjis_pair(int *lead, int *trail)
{
    if (*lead <= 0x9f) {
        if (*trail < 0x9f) {
            *lead = *lead * 2 - 0xe1;
        } else {
            *lead = *lead * 2 - 0xe0;
        }
    } else {
        if (*trail < 0x9f) {
            *lead = *lead * 2 - 0x161;
        } else {
            *lead = *lead * 2 - 0x160;
        }
    }
    if (*trail < 0x7f) {
        *trail -= 0x1f;
    } else if (*trail < 0x9f) {
        *trail -= 0x20;
    } else {
        *trail -= 0x7e;
    }
    return 1;
}

char *SHC_CDECL read_euc_as_sjis(char *text, FILE *file)
{
    char output[READ_ROOM], in[READ_ROOM];
    int first_byte, low_byte, index, dst_index, i, count;
    char *read_result;

#if !defined(_MSC_VER)
    memset(output, 0, sizeof(output));
    memset(in, 0, sizeof(in));
#endif
    read_result = fgets(in, READ_BYTES, file);
#if !defined(_MSC_VER)
    if (!read_result) {
        return NULL;
    }
#endif
    first_byte = in[0] & 0xff;
    index = 1;
    dst_index = 0;
    while (index < READ_BYTES) {
        low_byte = in[index++] & 0xff;
        count = euc_to_sjis(&first_byte, &low_byte);
        if (count == 2) {
            output[dst_index++] = (char)first_byte;
            output[dst_index++] = (char)low_byte;
            first_byte = in[index++] & 0xff;
            if (!first_byte) {
                break;
            }
        } else {
            output[dst_index++] = (char)first_byte;
            if (count == 1) {
                first_byte = in[index++] & 0xff;
                if (!first_byte) {
                    break;
                }
            } else {
                first_byte = low_byte;
            }
        }
    }
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        if (i == SOURCE_LINE_BYTES) {
#if !defined(_MSC_VER)
            text[i] = 0;
#elif SHC_VC4 && SHC_RELEASE == 5010
            // R10's original reads text[256] here, and stores nothing.
            // VC4.0 at /Od makes that read only from a test.
            if (!text[i]) {
            } else {
            }
#endif
            break;
        }
        text[i] = output[i];
        if (!output[i]) {
            break;
        }
    }
#if !defined(_MSC_VER)
    return text;
#else
    return read_result;
#endif
}

int SHC_CDECL euc_to_sjis(int *lead, int *trail)
{
    if (*lead >= 0xa1 && *lead <= 0xfe && *trail >= 0xa1 && *trail <= 0xfe) {
        *lead -= 0x80;
        *trail -= 0x80;
        jis_to_sjis(lead, trail);
        return 2;
    } else if (*lead == EUC_KANA && *trail >= 0xa1 && *trail <= 0xdf) {
        *lead = *trail;
        return 1;
    }
    return 0;
}

void SHC_CDECL jis_to_sjis(int *lead, int *trail)
{
    int column;

    if (*lead % 2) {
        column = *trail > 0x5f ? 0x20 : 0x1f;
    } else {
        column = 0x7e;
    }
    *lead = (*lead >= 0x5f ? 0xb0 : 0x70) + ((*lead + 1) >> 1);
    *trail += column;
}

void SHC_CDECL source_to_sjis(void)
{
    char output[LINE_ROOM], in[LINE_ROOM];
    int first_byte, low_byte, index, dst_index, i, count;

#if !defined(_MSC_VER)
    memset(output, 0, sizeof(output));
    memset(in, 0, sizeof(in));
#endif
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        if (!(in[i] = g_source_text[i])) {
            break;
        }
    }
    first_byte = in[0] & 0xff;
    index = 1;
    dst_index = 0;
    while (index < SOURCE_LINE_BYTES + 1) {
        low_byte = in[index++] & 0xff;
        count = euc_to_sjis(&first_byte, &low_byte);
        if (count == 2) {
            output[dst_index++] = (char)first_byte;
            output[dst_index++] = (char)low_byte;
            first_byte = in[index++] & 0xff;
            if (!first_byte) {
                break;
            }
        } else {
            output[dst_index++] = (char)first_byte;
            if (count == 1) {
                first_byte = in[index++] & 0xff;
                if (!first_byte) {
                    break;
                }
            } else {
                first_byte = low_byte;
            }
        }
    }
#if !defined(_MSC_VER)
    output[SOURCE_LINE_BYTES] = 0;
#endif
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        g_source_text[i] = output[i];
        if (!output[i]) {
            break;
        }
    }
}

void SHC_CDECL source_to_euc(void)
{
    char in[LINE_ROOM], output[LINE_ROOM];
    int first_byte, low_byte, index, dst_index, i, converted, saved_code;

#if !defined(_MSC_VER)
    memset(in, 0, sizeof(in));
    memset(output, 0, sizeof(output));
#endif
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        if (!(in[i] = g_source_text[i])) {
            break;
        }
    }
    first_byte = in[0] & 0xff;
    index = 1;
    dst_index = 0;
    while (dst_index < SOURCE_LINE_BYTES + 1) {
        low_byte = in[index++] & 0xff;
        saved_code = low_byte;
        converted = sjis_to_euc(&first_byte, &low_byte);
        if (converted) {
            output[dst_index++] = (char)first_byte;
            output[dst_index++] = (char)low_byte;
            if (converted == 2) {
                first_byte = saved_code;
            } else {
                first_byte = in[index++] & 0xff;
                if (!first_byte) {
                    output[dst_index] = (char)first_byte;
                    break;
                }
            }
        } else {
            output[dst_index++] = (char)first_byte;
            if (!first_byte) {
                break;
            }
            first_byte = low_byte;
        }
    }
#if !defined(_MSC_VER)
    output[SOURCE_LINE_BYTES] = 0;
#endif
    for (i = 0; i < SOURCE_LINE_BYTES + 1; i++) {
        g_source_text[i] = output[i];
        if (!output[i]) {
            break;
        }
    }
}
