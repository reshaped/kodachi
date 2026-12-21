// The records the second pass writes: the data and relocation records, the
// selection records between them, and the record writer they share.
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_expression.h"
#include "asmsh_file.h"
#include "asmsh_option.h"
#include "asmsh_sysrof.h"

#if SHC_VC4
// Copy *from to to. The originals read the high word, then point from at
// the low word to read that, which VC4.0 builds only from this spelling.
#define COPY_VALUE(to, from)                                                   \
    do {                                                                       \
        (to).high = (from)->high;                                              \
        (from) = (const asmsh_value *)&(from)->low;                            \
        (to).low = *(const unsigned int *)(from);                              \
    } while (0)
#else
#define COPY_VALUE(to, from) ((to) = *(from))
#endif

// Put the pending count in its byte of g_record, and clear the count once
// the record has gone out.
#define STORE_COUNT()                                                          \
    do {                                                                       \
        if (g_count_offset > 0xff) {                                           \
            report_error(ASMSH_INTERNAL_ERROR_914, NULL);                      \
        }                                                                      \
        g_record[g_count_offset & 0xff] = (unsigned char)g_byte_count;         \
    } while (0)
#define CLEAR_COUNT()                                                          \
    do {                                                                       \
        g_record_pending = 0;                                                  \
        g_count_offset = 0;                                                    \
        g_byte_count = 0;                                                      \
    } while (0)

void SHC_CDECL append_record(signed char kind, const unsigned char *data,
                             unsigned char size)
{
    int i, length;
#if SHC_VC4 && SHC_RELEASE == 5010
    int end;
#else
    short bytes;
#endif
    short position;

#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original reads size as a signed byte and masks it back to 8
    // bits, which VC4.0 at /Od builds as MOVSX and AND.
    length = (signed char)size & 0xff;
#else
    // R26's original keeps size in a short of its own, which VC4.0 at /O2
    // holds in the register the last sum adds to.
    bytes = size;
    length = bytes;
#endif
    if (RECORD_BODY_LIMIT - g_record_length < length) {
        g_record[0] = kind & (RECORD_LAST - 1);
        flush_record();
        g_record[0] = kind;
        g_record_length = RECORD_HEAD;
    }
    if (g_record_length == 0) {
        g_record[0] = kind;
        g_record_length = RECORD_HEAD;
    }
    position = g_record_length;
    for (i = 0; i < length; i++) {
        g_record[position] = *data;
        data++;
        position++;
    }
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original masks both terms of the sum, then sums the length and
    // size once more and drops the sum, which VC4.0 at /Od stores as
    // written.
    end = ((signed char)size & 0xff) + (g_record_length & 0xff);
    g_record_length = (short)(end & 0xff);
    end = ((g_record_length + 2) & 0xff) + ((signed char)size & 0xff);
#else
    g_record_length = (short)((bytes + g_record_length) & 0xff);
#endif
}

unsigned char SHC_CDECL record_checksum(const unsigned char *data, short length)
{
    signed char sum = 0;
    int i;

    for (i = 0; i < length; i++) {
        sum += (signed char)*data++;
    }
    sum ^= 0xff;
    return (unsigned char)sum;
}

void SHC_CDECL emit_object_data(void *entry, short start, short width,
                                unsigned char *data, int size,
                                const asmsh_value *repeat,
                                const asmsh_value *location,
                                unsigned char order)
{
    asmsh_value offset;
    int flushed;

    if ((g_section->flags & SECTION_TYPE) == SECTION_DUMMY) {
        return;
    }
    flushed = 0;
    // R10's original jumps past the else after the first return. VC4.0
    // builds that jump only for an else.
    if (!g_object_mode && (signed char)g_default_modes.object == SWITCH_OFF) {
        return;
    } else if (g_object_mode == SWITCH_OFF) {
        return;
    }
    if (!size) {
        return;
    }
    COPY_VALUE(offset, location);
    reorder_bytes(data, size, order);
    if ((short)g_section_index == g_section_id) {
        if (offset.high != g_record_location.high ||
            offset.low != g_record_location.low) {
            g_record_location.high = offset.high;
            g_record_location.low = offset.low;
            if (g_record_length) {
                if ((signed char)g_record_pending) {
                    STORE_COUNT();
                    flush_record();
                    flushed = 1;
                    CLEAR_COUNT();
                }
                if (g_relocation_length) {
                    flush_relocation_record();
                }
                if (flushed == 1) {
                    emit_selection_record();
                    flushed = 0;
                }
            } else if (g_relocation_length) {
                report_error(ASMSH_INTERNAL_ERROR_918, NULL);
            } else {
                emit_selection_record();
            }
        } else if (!g_record_length && !g_relocation_length) {
            emit_selection_record();
        }
        append_object_data(entry, start, width, data, size, repeat, &offset);
    } else {
        g_section_index = (unsigned short)g_section_id;
        g_record_location.high = offset.high;
        g_record_location.low = offset.low;
        if (g_record_length && (signed char)g_record_pending) {
            STORE_COUNT();
            flush_record();
            CLEAR_COUNT();
        }
        if (g_relocation_length) {
            flush_relocation_record();
        }
        emit_selection_record();
        append_object_data(entry, start, width, data, size, repeat, &offset);
    }
}

void SHC_CDECL reorder_bytes(unsigned char *data, int length,
                             unsigned char order)
{
    short first, pair, n, stop;
    unsigned char saved;

    if (!g_byte_order && (signed char)g_data_order != ENDIAN_LITTLE) {
        return;
    } else if (g_byte_order == ENDIAN_BIG) {
        return;
    }
    if ((signed char)order == ORDER_KEPT) {
        return;
    }
    // R10's original masks length to 16 bits before it narrows it, which
    // VC4.0 at /Od builds as an AND.
    n = (short)(length & 0xffff);
    if (n <= 0) {
        report_error(ASMSH_INTERNAL_ERROR_955, NULL);
    }
    if (n % 2 == 0) {
        if ((signed char)order == ORDER_REVERSED) {
            stop = (short)(n - 1);
            for (first = 0; first < stop; first++, stop--) {
                saved = data[stop];
                data[stop] = data[first];
                data[first] = saved;
            }
        } else if ((signed char)order == ORDER_HALFWORDS) {
            stop = (short)(n / 2);
            for (first = 0; first < stop; first++) {
                pair = (short)(first * 2);
                saved = data[pair + 1];
                data[pair + 1] = data[pair];
                data[pair] = saved;
            }
        } else {
            report_error(ASMSH_INTERNAL_ERROR_955, NULL);
        }
    }
}

#if defined(_MSC_VER)
// From here to append_object_data, the originals reach the writer's state
// through the block that holds it.
#define g_record_pending g_record_state.pending
#define g_count_offset g_record_state.count_offset
#define g_byte_count g_record_state.byte_count
#define g_section_index g_record_state.section_index
#define g_record_location g_record_state.location
#define g_record_length g_record_state.length
#define g_relocation_length g_record_state.relocation_length
#define g_record g_record_state.bytes
#define g_relocation_record g_record_state.relocation
#endif

void SHC_CDECL flush_record(void)
{
    short sent, bytes;
    unsigned char sum;

    g_record_length++;
    g_record[1] = (unsigned char)g_record_length;
    bytes = (short)((g_record_length & 0xff) - 1);
    sum = record_checksum(g_record, bytes);
    g_record[bytes] = sum;
    bytes++;
    sent = object_write(g_record, 1, bytes, g_object_file);
    if (bytes != sent) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
    }
    g_record_length = 0;
}

void SHC_CDECL flush_relocation_record(void)
{
    short sent, bytes;
    unsigned char sum;

    g_relocation_length++;
    g_relocation_record[1] = (unsigned char)g_relocation_length;
    bytes = (short)((g_relocation_length & 0xff) - 1);
    sum = record_checksum(g_relocation_record, bytes);
    g_relocation_record[bytes] = sum;
    bytes++;
    sent = object_write(g_relocation_record, 1, bytes, g_object_file);
    if (bytes != sent) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
    }
    g_relocation_length = 0;
}

// Append value's low word to g_record as four bytes, the high byte first.
#define APPEND_WORD(value, address)                                            \
    do {                                                                       \
        SPLIT_VALUE((value).signed_words[half], half, i, marker, octets);      \
        TAKE_LOW_WORD(four_bytes[k], octets, k, source);                       \
        append_fragment(0, four_bytes, 4, address);                            \
    } while (0)

// Open a data record in g_record at value's low word.
#define OPEN_DATA_RECORD(value, address)                                       \
    do {                                                                       \
        CLEAR_COUNT();                                                         \
        g_record[0] = DATA_RECORD | RECORD_LAST;                               \
        g_record_length = RECORD_HEAD;                                         \
        marker = DATA_ADDRESSED;                                               \
        append_fragment(0, &marker, 1, address);                               \
        APPEND_WORD(value, address);                                           \
    } while (0)

// Append the data, after the count byte that a record's first data
// reserves. Data up to limit bytes is counted here, and append_chunks
// counts longer data itself.
#define APPEND_DATA(kind, limit, address)                                      \
    do {                                                                       \
        if (!g_record_pending) {                                               \
            g_record_pending = 1;                                              \
            g_count_offset = g_record_length;                                  \
            g_record_length++;                                                 \
        }                                                                      \
        append_fragment(kind, data, size, address);                            \
        if (size <= (limit)) {                                                 \
            g_byte_count += size & 0xffff;                                     \
        }                                                                      \
    } while (0)

// Write one copy of a repeat at g_record_location, after the selection
// record that the last copy's relocation called for.
#define APPEND_COPY()                                                          \
    do {                                                                       \
        if (select_next == 1) {                                                \
            emit_selection_record();                                           \
            select_next = 0;                                                   \
        }                                                                      \
        if (!g_record_length) {                                                \
            OPEN_DATA_RECORD(*(asmsh_value_words *)&g_record_location,         \
                             &g_record_location);                              \
        }                                                                      \
        APPEND_DATA(0, DATA_CHUNK_BYTES, &g_record_location);                  \
        if (entry) {                                                           \
            select_next = emit_relocation(                                     \
                RELOCATION_COPY, start, width, size, entry,                    \
                ((asmsh_value_words *)&g_record_location)->words);             \
        }                                                                      \
        status = add_location(&g_record_location, &size_step.value);           \
    } while (0)

// The pointer append_object_data reads the repeat count through.
#if SHC_VC4 && SHC_RELEASE != 5010
#define REPEAT_AT cursor
#else
#define REPEAT_AT repeat
#endif

// Count n from 1 to the given word of copies.
#if SHC_VC4 && SHC_RELEASE != 5010
// R26's original reads the word once, into a register of its own, which
// VC4.0 at /O2 does only for a volatile read.
#define FOR_COPIES(word)                                                       \
    for (count = *(volatile unsigned int *)&copies.words[word], n = 1;         \
         n <= count; n++)
#else
#define FOR_COPIES(word) for (n = 1; n <= copies.words[word]; n++)
#endif

void SHC_CDECL append_object_data(void *entry, short start, short width,
                                  unsigned char *data, int size,
                                  const asmsh_value *repeat,
                                  const asmsh_value *location)
{
    unsigned int inner;
    unsigned char marker;
    unsigned int low_limit = 0xffffffffU;
    unsigned char four_bytes[8];
    asmsh_value_words copies;
    int source;
    asmsh_value_words record_address;
    unsigned long half;
    unsigned char octets[256];
    int status;
    long i;
    int select_next;
    asmsh_value_words size_step;
    int k;
    int sent = 0;
    unsigned int n;
#if SHC_VC4 && SHC_RELEASE != 5010
    unsigned int count;
    const asmsh_value *cursor;
#endif

    COPY_VALUE(record_address.value, location);
    size_step.signed_words[0] = 0;
    size_step.signed_words[1] = size;
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original reads the count through cursor, a copy of repeat,
    // which it steps to the count's low word and back. VC4.0 at /O2 builds
    // that only from this spelling.
    if ((cursor = repeat) != NULL) {
        copies.words[0] = cursor->high;
        cursor = (const asmsh_value *)&cursor->low;
        copies.words[1] = *(const unsigned int *)cursor;
        cursor = (const asmsh_value *)((const unsigned int *)cursor - 1);
    }
#elif SHC_VC4
    // R10's original steps repeat itself to the count's low word and back,
    // which VC4.0 at /Od builds only from this spelling.
    if (repeat) {
        copies.words[0] = repeat->high;
        repeat = (const asmsh_value *)&repeat->low;
        copies.words[1] = *(const unsigned int *)repeat;
        repeat = (const asmsh_value *)((const unsigned int *)repeat - 1);
    }
#else
    if (repeat) {
        copies.value = *repeat;
    }
#endif
    if (!REPEAT_AT || (!copies.words[0] && !copies.words[1])) {
        if (!g_record_length) {
            OPEN_DATA_RECORD(record_address, &record_address.value);
        }
        APPEND_DATA(0, DATA_CHUNK_BYTES, &record_address.value);
        if (entry) {
            select_next = emit_relocation(RELOCATION_SINGLE, start, width, size,
                                          entry, record_address.words);
        }
        status = add_location(&g_record_location, &size_step.value);
    } else if (entry || size > REPEAT_CHUNK_BYTES) {
        if (!g_record_length) {
            OPEN_DATA_RECORD(record_address, &record_address.value);
        }
        select_next = 0;
        // low_limit is the largest unsigned int, so a high word that is not
        // 0 never ends the copies.
        if (copies.words[0]) {
            FOR_COPIES(0)
            {
                for (inner = 0; low_limit >= inner; inner++) {
                    APPEND_COPY();
                }
            }
        }
        FOR_COPIES(1)
        {
            APPEND_COPY();
        }
    } else {
        if (g_record_length && g_record_pending) {
            STORE_COUNT();
            flush_record();
            sent = 1;
            CLEAR_COUNT();
        }
        if (g_relocation_length) {
            flush_relocation_record();
        }
        if (sent == 1) {
            emit_selection_record();
            sent = 0;
        }
        CLEAR_COUNT();
        g_record[0] = DATA_RECORD | RECORD_LAST;
        g_record_length = RECORD_HEAD;
        marker = DATA_ADDRESSED | DATA_REPEATED;
        append_fragment(0, &marker, 1, &record_address.value);
        APPEND_WORD(record_address, &record_address.value);
        APPEND_WORD(copies, &record_address.value);
        APPEND_DATA((signed char)FRAGMENT_REPEATED, REPEAT_CHUNK_BYTES,
                    &record_address.value);
        if (g_record_pending) {
            STORE_COUNT();
            flush_record();
            CLEAR_COUNT();
        }
        status = add_location(&g_record_location, &size_step.value);
    }
    // R10's original stores each of add_location's results, and nothing reads
    // them.
    (void)status;
}

#if defined(_MSC_VER)
#undef g_record_pending
#undef g_count_offset
#undef g_byte_count
#undef g_section_index
#undef g_record_location
#undef g_record_length
#undef g_relocation_length
#undef g_record
#undef g_relocation_record
#endif

#if SHC_VC4
// R26's emit_relocation loads g_byte_order again for its second test, and
// the relocation writers load a word of g_record_location again for each
// byte they take from it. VC4.0 at /O2 does that only for volatile objects.
// R10's code is the same either way.
#define ENDIAN_OPTION (*(volatile signed char *)&g_byte_order)
#define RECORD_WORD(word) (*(volatile int *)&g_record_location.word)
#else
#define ENDIAN_OPTION g_byte_order
#define RECORD_WORD(word) ((int)g_record_location.word)
#endif

int SHC_CDECL emit_relocation(unsigned char kind, short start, short width,
                              int size, void *entry,
                              const unsigned int *address)
{
    int result;

    if ((!ENDIAN_OPTION && (signed char)g_data_order != ENDIAN_LITTLE) ||
        ENDIAN_OPTION == ENDIAN_BIG) {
        result = emit_relocation_big_endian(kind, start, width, size, entry,
                                            address);
    } else {
        result = emit_relocation_little_endian(kind, start, width, size, entry,
                                               address);
    }
    return result;
}

// Give the relocation the range its expression's kind calls for, by
// SET_RANGE, or report ASMSH_INTERNAL_ERROR_932 for a kind without one.
#define CHOOSE_RANGE(p)                                                        \
    {                                                                          \
        if ((p)->kind == EXPR_SIGNED_HALVED) {                                 \
            SET_RANGE(RELOCATION_SIGNED);                                      \
        } else if ((p)->kind == EXPR_IMMEDIATE) {                              \
            SET_RANGE(RELOCATION_EITHER);                                      \
        } else if ((p)->kind == EXPR_EITHER_HALVED) {                          \
            SET_RANGE(RELOCATION_SIGNED);                                      \
        } else if ((p)->kind == EXPR_UNSIGNED ||                               \
                   (p)->kind == EXPR_UNSIGNED_HALVED ||                        \
                   (p)->kind == EXPR_UNSIGNED_QUARTERED) {                     \
            SET_RANGE(RELOCATION_UNSIGNED);                                    \
        } else {                                                               \
            report_error(ASMSH_INTERNAL_ERROR_932, NULL);                      \
        }                                                                      \
    }

// Lay out the field's address in octets, the high word's bytes first.
// Only the low word's are written, but the originals lay out both.
#define SPLIT_ADDRESS(high_word, low_word)                                     \
    {                                                                          \
        for (i = 0; i < 4; i++) {                                              \
            c = (unsigned char)((high_word) >> (24 - i * 8));                  \
            octets[i] = c;                                                     \
        }                                                                      \
        for (i = 0; i < 4; i++) {                                              \
            c = (unsigned char)((low_word) >> (24 - i * 8));                   \
            octets[i + 4] = c;                                                 \
        }                                                                      \
    }

// The bytes of a big-endian relocation before its expression: its type,
// its address, the field's first bit in its byte, and the field's width.
#define BIG_ENDIAN_HEAD 7

// The most bytes of a packed expression that a relocation holds after head
// bytes. A record's type, length and checksum take the other three.
#define EXPRESSION_ROOM(head) (RECORD_LIMIT - ((head) + 3))

// A big-endian relocation's type is its range alone.
#define SET_RANGE(range) (item[0] = (range))

int SHC_CDECL emit_relocation_big_endian(unsigned char kind, short start,
                                         short width, int size, void *entry,
                                         const unsigned int *address)
{
    const asmsh_expression *p;
    unsigned char item[256];
    int source;
    unsigned char c;
    asmsh_value advance;
    unsigned char octets[256];
    asmsh_value location;
    int at;
    unsigned char low_word[8];
    int status, i;
    int failure = 0;
    int j;
    int k, rc;
    int n, whole;
    short top_bit;
    unsigned char packed_data[256];
    asmsh_value_words field_place;

    (void)size;
    // R10's original stores failure's zero at entry, and nothing reads it.
    (void)failure;
    if (!g_relocation_length) {
        g_relocation_record[0] = RELOCATION_RECORD | RECORD_LAST;
        g_relocation_length = RECORD_HEAD;
    }
    if (!(signed char)kind) {
        location.high = *address++;
        location.low = *address;
        field_place.value.high = LOCATION.high;
        field_place.value.low = LOCATION.low;
        p = (const asmsh_expression *)entry;
        CHOOSE_RANGE(p);
        advance.high = 0;
        advance.low = (start / 8) & 0xffff;
        rc = add_location(&field_place.value, &advance);
        SPLIT_ADDRESS(field_place.signed_words[0], field_place.signed_words[1]);
    } else {
        location.high = g_record_location.high;
        location.low = g_record_location.low;
        p = (const asmsh_expression *)entry;
        CHOOSE_RANGE(p);
        SPLIT_ADDRESS(RECORD_WORD(high), RECORD_WORD(low));
    }
    TAKE_LOW_WORD(low_word[k], octets, k, source);
    // R10's original steps i beside j, one ahead of it. With j alone, its
    // code is 16 bytes shorter.
    for (i = 1, j = 0; j < 4; i++, j++) {
        item[i] = low_word[j];
    }
    top_bit = (short)(start % 8);
    item[5] = (unsigned char)top_bit;
    item[6] = (unsigned char)width;
    n = pack_expression(entry, packed_data);
    if (n > 0) {
        if (n > EXPRESSION_ROOM(BIG_ENDIAN_HEAD)) {
            report_error(ASMSH_OPERATION_TOO_COMPLEX, NULL);
            g_relocation_length = 0;
            status = 0;
        } else {
            at = BIG_ENDIAN_HEAD;
            for (i = 0; i < n; i++, at++) {
                item[at] = packed_data[i];
            }
            whole = n + BIG_ENDIAN_HEAD;
            rc = (signed char)append_fragment(FRAGMENT_RELOCATION, item, whole,
                                              &location);
            if (rc == RELOCATION_RECORD) {
                flush_relocation_record();
                status = 1;
            } else {
                status = 0;
            }
        }
    } else {
        report_error(ASMSH_OPERATION_TOO_COMPLEX, NULL);
        g_relocation_length = 0;
        status = 0;
    }
    return status;
}

// A little-endian relocation's type byte holds the field's last byte in
// its high nibble and the range in its low one. final_pair is that byte,
// counted from 0. A width of 0 reports ASMSH_INTERNAL_ERROR_955.
#undef SET_RANGE
#define SET_RANGE(range)                                                       \
    (item[0] = (unsigned char)((signed char)item[0] | (range)))
#define SET_FINAL_BYTE()                                                       \
    {                                                                          \
        if (!width) {                                                          \
            report_error(ASMSH_INTERNAL_ERROR_955, NULL);                      \
        } else if (width % 8 == 0) {                                           \
            final_pair = (short)(width / 8 - 1);                               \
        } else {                                                               \
            final_pair = (short)(width / 8);                                   \
        }                                                                      \
        item[0] = (unsigned char)((final_pair << 4) & 0xf0);                   \
    }

int SHC_CDECL emit_relocation_little_endian(unsigned char kind, short start,
                                            short width, int size, void *entry,
                                            const unsigned int *address)
{
    const asmsh_expression *p;
    unsigned char item[256];
    short pos;
    int source;
    unsigned char c;
    asmsh_value advance;
    short taken;
    unsigned char octets[256];
    asmsh_value location;
    int at;
    unsigned char low_word[8];
    int status;
    short to_cover;
    int i;
    int failure = 0;
    int j;
    int k, rc;
    short final_pair;
    int n, whole;
    unsigned char packed_data[256];
    short extent, shift;
    short data_bytes;
    asmsh_value_words field_place;

    // R10's original stores failure's zero at entry, and nothing reads it.
    (void)failure;
#if !defined(_MSC_VER)
    // A width of 0 reports ASMSH_INTERNAL_ERROR_955, which ends the run
    // before final_pair is read. The native compiler can't see that.
    final_pair = 0;
#endif
    if (!g_relocation_length) {
        g_relocation_record[0] = RELOCATION_RECORD | RECORD_LAST;
        g_relocation_length = RECORD_HEAD;
    }
    if (!(signed char)kind) {
        location.high = *address++;
        location.low = *address;
        field_place.value.high = LOCATION.high;
        field_place.value.low = LOCATION.low;
        p = (const asmsh_expression *)entry;
        SET_FINAL_BYTE();
        CHOOSE_RANGE(p);
        advance.high = 0;
        advance.low = size - (width + start) / 8;
        rc = add_location(&field_place.value, &advance);
        SPLIT_ADDRESS(field_place.signed_words[0], field_place.signed_words[1]);
    } else {
        location.high = g_record_location.high;
        location.low = g_record_location.low;
        p = (const asmsh_expression *)entry;
        SET_FINAL_BYTE();
        CHOOSE_RANGE(p);
        SPLIT_ADDRESS(RECORD_WORD(high), RECORD_WORD(low));
    }
    TAKE_LOW_WORD(low_word[k], octets, k, source);
    // R10's original steps i beside j, one ahead of it. With j alone, its
    // code is 16 bytes shorter.
    for (i = 1, j = 0; j < 4; i++, j++) {
        item[i] = low_word[j];
    }
    // A pair for each 8 bits of the field follows the type and the address: a
    // shift and a count. The first pair takes the bits left over, if any. Its
    // shift counts the bits from the end of the data to the pair's lowest, as
    // if the field began at the top of its byte.
    pos = 5;
    to_cover = width;
    extent = start;
    data_bytes = (short)size;
    while (to_cover > 0) {
        taken = (short)(to_cover % 8);
        if (!taken) {
            taken = 8;
        }
        to_cover -= taken;
        shift = (short)(data_bytes * 8 - (extent / 8) * 8 - taken);
        extent += taken;
        item[pos++] = (unsigned char)shift;
        item[pos++] = (unsigned char)taken;
    }
    n = pack_expression(entry, packed_data);
    if (n > 0) {
        if (n > EXPRESSION_ROOM(pos)) {
            report_error(ASMSH_OPERATION_TOO_COMPLEX, NULL);
            g_relocation_length = 0;
            status = 0;
        } else {
            at = pos;
            for (i = 0; i < n; i++, at++) {
                item[at] = packed_data[i];
            }
            whole = n + pos;
            rc = (signed char)append_fragment(FRAGMENT_RELOCATION, item, whole,
                                              &location);
            if (rc == RELOCATION_RECORD) {
                flush_relocation_record();
                status = 1;
            } else {
                status = 0;
            }
        }
    } else {
        report_error(ASMSH_OPERATION_TOO_COMPLEX, NULL);
        g_relocation_length = 0;
        status = 0;
    }
    return status;
}

// Append a byte, a halfword or a word to the packed expression, the high
// byte first.
#define PUT(x) (out_bytes[nbytes++] = (unsigned char)(x))
#define PUT_HALF(v)                                                            \
    PUT((v) >> 8);                                                             \
    PUT(v)
#define PUT_WORD(v)                                                            \
    PUT((v) >> 24);                                                            \
    PUT((v) >> 16);                                                            \
    PUT_HALF(v)

// Append an operator with a 1-byte width counted after it.
#define PUT_WIDTH(operator, width)                                             \
    PUT(operator);                                                             \
    PUT(1);                                                                    \
    PUT(width)

// Append the section operand held back, and hold none.
#define PUT_HELD()                                                             \
    PUT(held_section[0]);                                                      \
    PUT(held_section[1]);                                                      \
    PUT(held_section[2]);                                                      \
    held = 0

// Append a shift's count, held in the term's high word, as a counted
// constant of 1, 2 or 4 bytes.
#define PUT_COUNT()                                                            \
    if (!(term->value.high & 0xffffff00)) {                                    \
        PUT(1);                                                                \
        PUT(term->value.high);                                                 \
    } else if (!(term->value.high & 0xffff0000)) {                             \
        PUT(2);                                                                \
        PUT_HALF(term->value.high);                                            \
    } else {                                                                   \
        PUT(4);                                                                \
        PUT_WORD((int)term->value.high);                                       \
    }

// Append a check that the value is even, then a shift right by 1.
#define PUT_HALVING()                                                          \
    PUT(OPERATOR_CHECK_EVEN);                                                  \
    PUT_WIDTH(OPERATOR_SHIFT_RIGHT, 1)

int SHC_CDECL pack_expression(const asmsh_expression *request,
                              unsigned char *out)
{
    const asmsh_expression *expression;
    unsigned char out_bytes[288], held_section[4];
    asmsh_term *term;
    int i, nbytes, held;
    const asmsh_symbol *symbol;

    expression = request;
    nbytes = 1;
    held = 0;
    term = expression->first;
    if (!expression->count) {
        return 0;
    }
    for (i = 1; i <= expression->count; ++i) {
        switch (term->type) {
        case TERM_DROPPED:
            break;
        case TERM_VALUE:
            if (held == 1) {
                PUT_HELD();
            }
            switch (term->flags) {
            case 0:
                PUT(OPERAND_CONSTANT);
                PUT(4);
                PUT_WORD((int)term->value.low);
                break;
            case VALUE_ABSOLUTE:
                PUT(OPERAND_CONSTANT);
                PUT(4);
                symbol = TERM_SYMBOL(term);
                PUT_WORD((int)symbol->value.low);
                break;
            case VALUE_LOCATION:
                PUT(OPERAND_SECTION_ADDRESS);
                PUT_HALF(g_section_id);
                PUT(OPERAND_CONSTANT);
                PUT(4);
                PUT_WORD((int)term->value.low);
                PUT(OPERATOR_ADD);
                break;
            case VALUE_EXTERNAL:
                PUT(OPERAND_IMPORT);
                symbol = TERM_SYMBOL(term);
                PUT_HALF((short)symbol->section_id);
                break;
            case (signed char)VALUE_RELOCATABLE:
                symbol = TERM_SYMBOL(term);
                if (symbol->flags & SYMBOL_SECTION) {
                    held_section[0] = OPERAND_SECTION_ADDRESS;
                    held_section[1] =
                        (unsigned char)((short)symbol->section_id >> 8);
                    held_section[2] = (unsigned char)symbol->section_id;
                    held = 1;
                } else {
                    PUT(OPERAND_SECTION_ADDRESS);
                    PUT_HALF((short)symbol->section_id);
                    PUT(OPERAND_CONSTANT);
                    PUT(4);
                    PUT_WORD((int)symbol->value.low);
                    PUT(OPERATOR_ADD);
                }
                break;
            default:
                report_error(ASMSH_INTERNAL_ERROR_915, NULL);
            }
            break;
        case TERM_OPERATOR:
            if ((term->value.low & 0xff) == OP_SIZEOF) {
                if (held == 1) {
                    PUT(OPERAND_OUTPUT_SIZE);
                    PUT(held_section[1]);
                    PUT(held_section[2]);
                    held = 0;
                } else {
                    report_error(ASMSH_INTERNAL_ERROR_928, NULL);
                }
                break;
            } else if ((term->value.low & 0xff) == OP_STARTOF) {
                if (held == 1) {
                    PUT(OPERAND_OUTPUT_ADDRESS);
                    PUT(held_section[1]);
                    PUT(held_section[2]);
                    held = 0;
                } else {
                    report_error(ASMSH_INTERNAL_ERROR_928, NULL);
                }
                break;
            }
            if (held == 1) {
                PUT_HELD();
            }
            switch (term->value.low & 0xff) {
            case OP_MULTIPLY:
                PUT(OPERATOR_MULTIPLY);
                break;
            case OP_ADD:
                PUT(OPERATOR_ADD);
                break;
            case OP_SUBTRACT:
                PUT(OPERATOR_SUBTRACT);
                break;
            case OP_DIVIDE:
                PUT(OPERATOR_DIVIDE);
                break;
            case OP_NEGATE:
                PUT(OPERATOR_NEGATE);
                break;
            case OP_HIGH:
                PUT_WIDTH(OPERATOR_SHIFT_RIGHT, 8);
                PUT_WIDTH(OPERATOR_MASK, 8);
                break;
            case OP_LOW:
                PUT_WIDTH(OPERATOR_MASK, 8);
                break;
            case OP_SHIFT_RIGHT_2:
                PUT_WIDTH(OPERATOR_SHIFT_RIGHT, 2);
                break;
            case OP_SHIFT_LEFT_2:
                PUT_WIDTH(OPERATOR_SHIFT_LEFT, 2);
                break;
            case OP_SHIFT_RIGHT:
                PUT(OPERATOR_SHIFT_RIGHT);
                PUT_COUNT();
                break;
            case OP_SHIFT_LEFT:
                PUT(OPERATOR_SHIFT_LEFT);
                PUT_COUNT();
                break;
            case OP_HWORD:
                PUT_WIDTH(OPERATOR_SHIFT_RIGHT, 16);
                PUT_WIDTH(OPERATOR_MASK, 16);
                break;
            case OP_LWORD:
                PUT_WIDTH(OPERATOR_MASK, 16);
                break;
            default:
                report_error(ASMSH_INTERNAL_ERROR_916, NULL);
            }
            break;
        default:
            report_error(ASMSH_INTERNAL_ERROR_926, NULL);
        }
        if (nbytes > 0xff) {
            return 0;
        }
        term = term->next;
        if (!term) {
            break;
        }
    }
    if (held == 1) {
        PUT(held_section[0]);
        PUT(held_section[1]);
        PUT(held_section[2]);
    }
    if (expression->kind == EXPR_UNSIGNED_HALVED ||
        expression->kind == EXPR_SIGNED_HALVED) {
        PUT_HALVING();
    } else if (expression->kind == EXPR_UNSIGNED_QUARTERED) {
        PUT_HALVING();
        PUT_HALVING();
    }
    PUT(EXPRESSION_END);
    out_bytes[0] = (unsigned char)(nbytes - 1);
    for (i = 0; i < nbytes; i++) {
        *out++ = out_bytes[i];
    }
    return nbytes;
}

#if defined(_MSC_VER)
// The originals reach the writer's state here through its block too.
#define g_section_index g_record_state.section_index
#define g_record_length g_record_state.length
#define g_record g_record_state.bytes
#endif

// A selection record: its type, its length, two zero bytes, the section's
// index and the checksum.
#define SELECTION_BYTES 7

void SHC_CDECL emit_selection_record(void)
{
    short written;
    unsigned char sum;

    g_record[0] = SELECTION_RECORD | RECORD_LAST;
    g_record[1] = SELECTION_BYTES;
    g_record[2] = 0;
    g_record[3] = 0;
    g_record[4] = (unsigned char)((short)g_section_index >> 8);
    g_record[5] = (unsigned char)g_section_index;
    sum = record_checksum(g_record, SELECTION_BYTES - 1);
    g_record[SELECTION_BYTES - 1] = sum;
    written = object_write(g_record, 1, SELECTION_BYTES, g_object_file);
    if (written != SELECTION_BYTES) {
        report_error(ASMSH_OBJECT_FILE_OUTPUT_ERROR, NULL);
    }
    g_record_length = 0;
}

#if defined(_MSC_VER)
#undef g_section_index
#undef g_record_length
#undef g_record
#endif

#if SHC_VC4
// R26's originals store each byte of a new record's address and count it
// in g_record_length as they go, which VC4.0 at /O2 does only for volatile
// objects. R10's code is the same either way.
#define ADDRESS_BYTE(at) (((volatile unsigned char *)g_record)[at])
#define ADDRESS_LENGTH (*(volatile short *)&g_record_length)
#else
#define ADDRESS_BYTE(at) (g_record[at])
#define ADDRESS_LENGTH g_record_length
#endif

// Send on the data record with its count, if one is pending, then the
// relocation record, then a selection record if the data record went out.
// Then open a data record at the location's low word, after DATA_ADDRESSED,
// with its count byte pending. It overwrites a data record that had no
// count pending.
#define REOPEN_DATA_RECORD()                                                   \
    do {                                                                       \
        if (g_record_pending) {                                                \
            STORE_COUNT();                                                     \
            flush_record();                                                    \
            sent = 1;                                                          \
            CLEAR_COUNT();                                                     \
        }                                                                      \
        if (g_relocation_length) {                                             \
            flush_relocation_record();                                         \
        }                                                                      \
        if (sent == 1) {                                                       \
            emit_selection_record();                                           \
            sent = 0;                                                          \
        }                                                                      \
        g_record[0] = DATA_RECORD | RECORD_LAST;                               \
        g_record[RECORD_HEAD] = DATA_ADDRESSED;                                \
        g_record_length = RECORD_HEAD + 1;                                     \
        SPLIT_VALUE(location.signed_words[i], i, j, c, octets);                \
        pos = RECORD_HEAD + 1;                                                 \
        for (k = 3, source = 7; k >= 0; k--, source--) {                       \
            ADDRESS_BYTE(pos + k) = octets[source];                            \
            ADDRESS_LENGTH++;                                                  \
        }                                                                      \
        if (!g_record_pending) {                                               \
            g_record_pending = 1;                                              \
            g_count_offset = g_record_length;                                  \
            g_record_length++;                                                 \
        }                                                                      \
    } while (0)

unsigned char SHC_CDECL append_fragment(signed char kind,
                                        const unsigned char *data, int length,
                                        const asmsh_value *address)
{
    int source;
    unsigned char c;
    int pos;
    signed char octets[256];
    asmsh_value_words location;
    int chunk_size, i, chunks;
    int tail_bytes, j;
    int k;
    int sent;
    unsigned char outcome;

    sent = 0;
    if (!(kind & FRAGMENT_RELOCATION)) {
        if (kind & FRAGMENT_REPEATED) {
            chunks = (unsigned int)length / REPEAT_CHUNK_BYTES;
            if (length > REPEAT_CHUNK_BYTES) {
                chunk_size = REPEAT_CHUNK_BYTES;
                tail_bytes = length % REPEAT_CHUNK_BYTES;
                append_chunks(chunk_size, tail_bytes, data, chunks, address);
                return 0;
            }
        } else {
            chunks = (unsigned int)length / DATA_CHUNK_BYTES;
            if (length > DATA_CHUNK_BYTES) {
                chunk_size = DATA_CHUNK_BYTES;
                tail_bytes = length % DATA_CHUNK_BYTES;
                append_chunks(chunk_size, tail_bytes, data, chunks, address);
                return 0;
            }
        }
        COPY_VALUE(location.value, address);
        if (RECORD_BODY_LIMIT - (g_record_length & 0xff) < (length & 0xff)) {
            REOPEN_DATA_RECORD();
        }
        pos = g_record_length & 0xff;
        for (i = 0; i < length; i++) {
            g_record[pos] = *data;
            data++;
            pos++;
        }
        g_record_length += length;
        outcome = 0;
    } else {
        if (length > RECORD_BODY_LIMIT - RECORD_HEAD) {
            report_error(ASMSH_INTERNAL_ERROR_917, NULL);
        }
        if (RECORD_BODY_LIMIT - (g_relocation_length & 0xff) <
            (length & 0xff)) {
            if (g_record_length && g_record_pending) {
                STORE_COUNT();
                flush_record();
                CLEAR_COUNT();
            }
            g_relocation_record[0] = RELOCATION_RECORD;
            flush_relocation_record();
            g_relocation_record[0] = RELOCATION_RECORD | RECORD_LAST;
            g_relocation_length = RECORD_HEAD;
            outcome = RELOCATION_RECORD;
        } else {
            outcome = 0;
        }
        pos = g_relocation_length & 0xff;
        for (i = 0; i < length; i++) {
            g_relocation_record[pos] = *data;
            data++;
            pos++;
        }
        g_relocation_length += length;
    }
    return outcome;
}

void SHC_CDECL append_chunks(int length, int tail, const unsigned char *data,
                             int count, const asmsh_value *address)
{
    int source;
    unsigned char c;
    asmsh_value_words advance;
    int pos;
    signed char octets[256];
    asmsh_value_words location;
    int i, j;
    int k, rc;
    int n;
    int sent;

    sent = 0;
    COPY_VALUE(location.value, address);
    for (n = 0; n < count; n++) {
        if (RECORD_BODY_LIMIT - (g_record_length & 0xff) < (length & 0xff)) {
            REOPEN_DATA_RECORD();
        }
        g_record[0] = DATA_RECORD | RECORD_LAST;
        pos = g_record_length & 0xff;
        for (i = 0; i < length; i++) {
            g_record[pos] = *data;
            data++;
            pos++;
        }
        g_byte_count += length;
        g_record_length += length;
        advance.signed_words[0] = 0;
        advance.signed_words[1] = length;
        rc = add_location(&location.value, &advance.value);
    }
    if (tail > 0) {
        if (RECORD_BODY_LIMIT - (g_record_length & 0xff) < (tail & 0xff)) {
            REOPEN_DATA_RECORD();
        }
        pos = g_record_length & 0xff;
        for (i = 0; i < tail; i++) {
            g_record[pos] = *data;
            data++;
            pos++;
        }
        g_byte_count += tail;
        g_record_length += tail;
    }
    // R10's original stores add_location's result, which nothing reads.
    (void)rc;
}
