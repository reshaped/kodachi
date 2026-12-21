// The floating-point directives: .FDATA, .FDATAB and .FRES in both passes,
// and .FREG.
#include "asmsh_diagnostic.h"
#include "asmsh_directive.h"
#include "asmsh_driver.h"
#include "asmsh_dsp.h"
#include "asmsh_field.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_number.h"
#include "asmsh_option.h"
#include "asmsh_pass.h"
#include "asmsh_symbol.h"
#include "asmsh_sysrof.h"

// Begin a floating-point data statement, as the data directives begin,
// with the warning of ASMSH_OPTION_MISMATCH_FOR_FLOATING_DIRECTIVE: SH3E and
// SH2E have neither ROUND=NEAREST nor DENORMALIZE=ON.
#define BEGIN_FLOAT()                                                          \
    ensure_current_section();                                                  \
    flush_pool_at_data();                                                      \
    open_line_entry(LINE_STATEMENT);                                           \
    if (((signed char)g_cpu == CPU_SH3E || (signed char)g_cpu == CPU_SH2E) &&  \
        (g_round_mode == ROUND_NEAREST ||                                      \
         g_denormal_mode == DENORMALIZE_ON) &&                                 \
        !g_float_warning) {                                                    \
        report_error(ASMSH_OPTION_MISMATCH_FOR_FLOATING_DIRECTIVE, NULL);      \
        g_float_warning = 1;                                                   \
    }                                                                          \
    define_directive_label();                                                  \
    track_loop_statement(&LOCATION, TRACK_DATA, 0)

// Set entry to the statement's size, and report a single at an address that
// 4 doesn't divide, or a double where 8 doesn't.
#define SET_AND_CHECK_ALIGNMENT(entry)                                         \
    (entry) = g_suffix;                                                        \
    if ((signed char)(entry)->code == PRECISION_SINGLE &&                      \
        (LOCATION.low & 3)) {                                                  \
        report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, NULL);               \
    }                                                                          \
    if ((signed char)(entry)->code == PRECISION_DOUBLE &&                      \
        (LOCATION.low & 7)) {                                                  \
        report_error(ASMSH_ILLEGAL_DATA_AREA_ADDRESS_816, NULL);               \
    }

void SHC_CDECL queue_fdata(void)
{
    int words[3];
    char saved;
    int data_size, bytes_each, encoded_words, no_constant;
    const asmsh_suffix *suffix_row;

    BEGIN_FLOAT();
    saved = REQUIRED_SUFFIX;
    // A size's code is twice the bytes of its constant.
    read_suffix(&bytes_each, &REQUIRED_SUFFIX);
    bytes_each /= 2;
    suffix_row = g_suffix;
    // No size of .FDATA's is over 8 bytes, so this never holds.
    if (((signed char)g_cpu == CPU_SH3E || (signed char)g_cpu == CPU_SH2E) &&
        bytes_each > 8) {
        if (suffix_row->letter != ' ') {
            report_error(ASMSH_ILLEGAL_OPERATION_SIZE_807, NULL);
        }
        REQUIRED_SUFFIX = 'D';
        bytes_each = 8;
    }
    g_statement_size.high = 0;
    g_statement_size.low = bytes_each;
    g_row_flags = 0;
    PACKET[0] = DIRECTIVE_FDATA;
    PACKET[1] = (unsigned char)bytes_each;
    queue_packet(TAG_DIRECTIVE, 2);
    data_size = bytes_each + 1;
    encoded_words = bytes_each / 4;
    g_field_separator = ',';
    while (g_field_separator == ',') {
        SET_AND_CHECK_ALIGNMENT(suffix_row);
        no_constant = read_float_field(words);
        if (!no_constant) {
            g_row_flags = ROW_DATA;
            encode_words(words, PACKET + 1, encoded_words);
            queue_packet(TAG_FLOAT, data_size);
            advance_location();
        }
    }
    queue_packet(TAG_VALUE_END, 0);
    g_statement_size.high = 0;
    g_statement_size.low = 0;
    REQUIRED_SUFFIX = saved;
}

void SHC_CDECL write_fdata(void)
{
    int bytes;
    int lead_byte;
    int done;
    void *entry;
    char bit_from;
    char relocation_width;
    unsigned char direction;
    const asmsh_value *count;

    lead_byte = (char)PACKET[0];
    bytes = (char)PACKET[1];
    g_statement_size.high = 0;
    g_statement_size.low = bytes;
    g_render_address.high = LOCATION.high;
    g_render_address.low = LOCATION.low;
    entry = NULL;
    bit_from = 0;
    relocation_width = 0;
    direction = ORDER_REVERSED;
    count = NULL;
    done = 0;
    while (!done) {
        done = read_value_packet(lead_byte);
        if (!done) {
            emit_object_data(entry, bit_from, relocation_width, PACKET + 1,
                             bytes, count, &LOCATION, direction);
            advance_location();
            SET_RENDER_ADDRESS();
            append_render_bytes(PACKET + 1, bytes);
        }
    }
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}

void SHC_CDECL queue_fdatab(void)
{
    int words[3];
    char saved;
    int data_size;
    asmsh_field_result times;
    asmsh_value bytes_each;
    int refused, encoded_words, no_constant;
    const asmsh_suffix *suffix_row;

    BEGIN_FLOAT();
    saved = REQUIRED_SUFFIX;
    bytes_each.high = 0;
    read_suffix((int *)&bytes_each.low, &REQUIRED_SUFFIX);
    bytes_each.low = (int)bytes_each.low / 2;
    // Nothing reads this store. R10's original makes it.
    suffix_row = g_suffix;
    g_row_flags = 0;
    refused = read_scaled_field(&times, bytes_each.low, 0);
    if (!refused) {
        SET_AND_CHECK_ALIGNMENT(suffix_row);
        PACKET[0] = DIRECTIVE_FDATAB;
        PACKET[1] = (unsigned char)bytes_each.low;
        encode_words(times.words, PACKET + 2, 2);
        queue_packet(TAG_DIRECTIVE, 1 + VALUE_PACKET_BYTES);
    }
    if (g_field_separator == ',') {
        no_constant = read_float_field(words);
        if (!no_constant && !refused) {
            encoded_words = (int)bytes_each.low / 4;
            encode_words(words, PACKET + 1, encoded_words);
            data_size = bytes_each.low + 1;
            queue_packet(TAG_FLOAT, data_size);
            value_multiply(&bytes_each, &times.integer, &g_statement_size);
            g_row_flags = ROW_DATA;
        }
        if (g_field_separator) {
            check_field_end();
        }
    } else if (refused != SCALED_MISSING) {
        g_field_text = NULL;
        report_error(ASMSH_SYNTAX_ERROR_IN_DIRECTIVE, g_field_text);
    }
    if (!refused) {
        queue_packet(TAG_VALUE_END, 0);
    }
    REQUIRED_SUFFIX = saved;
}

void SHC_CDECL write_fdatab(void)
{
    unsigned char direction;
    int lead_byte;
    char bit_from;
    asmsh_value times;
    asmsh_value bytes_each;
    void *term;
    int last;
    char relocation_width;

    lead_byte = (char)PACKET[0];
    direction = ORDER_REVERSED;
    bytes_each.high = 0;
    bytes_each.low = (char)PACKET[1];
    decode_words(PACKET + 2, (unsigned int *)&times, 2);
    last = read_value_packet(lead_byte);
    if (!last) {
        term = NULL;
        bit_from = 0;
        relocation_width = 0;
        emit_object_data(term, bit_from, relocation_width, PACKET + 1,
                         bytes_each.low, &times, &LOCATION, direction);
        value_multiply(&bytes_each, &times, &g_statement_size);
        append_render_bytes(PACKET + 1, bytes_each.low);
        read_value_packet(lead_byte);
    }
}

void SHC_CDECL queue_fres(void)
{
    asmsh_field_result reserved_items;
    char specifier;
    asmsh_value bytes_each;
    int refused;
    const asmsh_suffix *suffix_row;

    BEGIN_FLOAT();
    bytes_each.high = 0;
    read_suffix((int *)&bytes_each.low, &specifier);
    bytes_each.low = (int)bytes_each.low / 2;
    g_row_flags = 0;
    refused = read_scaled_field(&reserved_items, bytes_each.low, 0);
    if (!refused) {
        SET_AND_CHECK_ALIGNMENT(suffix_row);
        g_row_flags = ROW_DATA;
        value_multiply(&reserved_items.integer, &bytes_each, &g_statement_size);
        PACKET[0] = DIRECTIVE_FRES;
        encode_words((const int *)&g_statement_size, PACKET + 1, 2);
        queue_packet(TAG_DIRECTIVE, VALUE_PACKET_BYTES);
    }
    if (g_field_separator) {
        check_field_end();
    }
}

void SHC_CDECL read_fres(void)
{
    const unsigned char *low_bytes;
    int length;

    decode_words(PACKET + 1, (unsigned int *)&g_statement_size, 2);
    low_bytes = PACKET + VALUE_PACKET_LOW;
    length = 4;
    append_render_bytes(low_bytes, length);
}

// lookup_symbol's code for each floating-point register: FR0 to FR15, DR0
// to DR14, XD0 to XD14 and FV0 to FV12. A .FREG name's value has a bit
// for its register: FRn's is bit n of the low word, DRn's bit 16 + n / 2,
// XDn's bit 24 + n / 2, and FVn's bit n / 4 of the high word.
#define CODE_FR0 0x40
#define CODE_FR15 0x4f
#define CODE_DR0 0x60
#define CODE_DR14 0x67
#define CODE_XD0 0x70
#define CODE_XD14 0x77
#define CODE_FV0 0x80
#define CODE_FV12 0x83

void SHC_CDECL assign_float_register(void)
{
    const char *operand_name;
    const char *source;
    short remaining;
    short length;
    short need_close;
    asmsh_value reg_mask;
    char flags;
    asmsh_section *target_section;
    asmsh_symbol_name given_name;
    short lookup;
    int status;
    unsigned short section_id;
    asmsh_symbol *dest;

    if ((signed char)g_cpu != CPU_SH3E && (signed char)g_cpu != CPU_SH4 &&
        (signed char)g_cpu != CPU_SH2E) {
        report_error(ASMSH_ILLEGAL_MNEMONIC, NULL);
        return;
    }
#include "register_operand.inc"
    if (lookup & FOUND_REGISTER) {
        lookup &= FOUND_CODE;
        reg_mask.high = 0;
        reg_mask.low = 0;
        if (lookup >= CODE_FR0 && lookup <= CODE_FR15) {
            reg_mask.low = 1U << (lookup - CODE_FR0);
        } else if (lookup >= CODE_DR0 && lookup <= CODE_DR14) {
            reg_mask.low = 1U << (lookup - (CODE_DR0 - 16));
        } else if (lookup >= CODE_XD0 && lookup <= CODE_XD14) {
            reg_mask.low = 1U << (lookup - (CODE_XD0 - 24));
        } else if (lookup >= CODE_FV0 && lookup <= CODE_FV12) {
            reg_mask.high = 1U << (lookup - CODE_FV0);
        } else {
            report_error(ASMSH_ILLEGAL_REGISTER_NAME_513, operand_name);
            return;
        }
    } else if ((dest->flags & (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)) ==
               (SYMBOL_FLOAT_REGISTER | SYMBOL_ALIAS)) {
        reg_mask.high = dest->value.high;
        reg_mask.low = dest->value.low;
    } else {
        report_error(ASMSH_ILLEGAL_REGISTER_NAME_513, operand_name);
        return;
    }
    status = check_field_end();
    (void)status;
    lookup = lookup_symbol(LOOKUP_DEFINE, &g_label, &dest);
    if (lookup & FOUND_REGISTER) {
        report_at(ASMSH_ILLEGAL_SYMBOL_OR_SECTION_NAME_201, g_label.line, 0);
        return;
    } else if (lookup & FOUND_REDEFINED) {
        report_at(ASMSH_MULTIPLE_SYMBOLS, g_label.line, 0);
        return;
    } else {
        dest->flags |= SYMBOL_FLOAT_REGISTER | SYMBOL_DEFINED | SYMBOL_ALIAS;
        section_id = 0;
        target_section = NULL;
        dest->value.high = reg_mask.high;
        dest->value.low = reg_mask.low;
        dest->section_id = section_id;
        dest->section = target_section;
        check_repeat_bound(dest, STATEMENT_DIRECTIVE,
                           g_operation->directive.code);
    }
}
