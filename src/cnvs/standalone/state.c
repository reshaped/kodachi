// The native build's globals that tables.c and messages.c leave out,
// and six of its eight C runtime adapters. native/main.c holds the other
// two, stock_printf and stock_exit, which the tests replace. The native
// build's other C runtime calls, such as malloc and fopen, go straight
// to the host's library. The original holds these globals and its C
// runtime in its own image.
#include "cnvs_driver.h"
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <unistd.h>

cnvs_output *g_output;
int g_error;
unsigned char g_pages[2][CNVS_PAGE_BYTES];
unsigned char g_clear_page[CNVS_PAGE_BYTES];
cnvs_input_file g_input;
signed char g_sysrof_address_bytes;
unsigned char *g_record_data;
unsigned int(SHC_CDECL *g_field_reader)(const unsigned char *p);

signed char g_high_nibble;
signed char g_low_nibble;
signed char g_hex_digit;
union cnvs_hex_pair g_hex_text;
union cnvs_hex_pair g_encoded_pair;
unsigned short *g_hex_word;

unsigned char g_hex_byte;
const unsigned char *g_digit_cursor;
signed char g_srecord_byte_count;
unsigned char *g_output_cursor;
const unsigned short *g_checksum_cursor;
unsigned char g_checksum;
unsigned char g_record_sum;
short g_record_index;

unsigned char g_module_kind;
unsigned char g_has_entry;
unsigned int g_entry_segment;
cnvs_unit *g_units;
unsigned short g_unit_index;
unsigned short g_section_index;
unsigned short g_unit_count;
unsigned char g_segment_bytes;
cnvs_input *g_source = &g_input.records;

unsigned char g_payload[256];

unsigned char *g_srecord_cursor;

cnvs_stream g_report;
int g_little_endian;
cnvs_output g_first_output;
unsigned char g_segmented;
unsigned char g_segment_shift;
unsigned char g_forced_record_type;

const char *g_command_cursor;
unsigned short g_record_words[128];

unsigned int g_entry;
unsigned char g_append_s9;

unsigned char g_explicit_address;
unsigned char g_has_repeat;
unsigned char g_require_address;
unsigned int g_load_address;
unsigned int g_repeat_count;
unsigned int g_repeat_index;
unsigned char g_block_size;
unsigned char g_block[CNVS_BLOCK_LIMIT + 1];
unsigned char g_block_index;
unsigned short g_line_address_bytes;
unsigned int g_section_segment;

cnvs_output *g_initial_output;
unsigned char *g_payload_cursor;
cnvs_stream *g_log;
char g_input_path[258];
char g_report_path[130];
char g_command_line[CNVS_COMMAND_LIMIT + 1];
int g_response_option_index;
unsigned char g_log_requested;

int SHC_CDECL stock_seek(int descriptor, int offset, int origin)
{
    return (int)lseek(descriptor, offset, origin);
}

int SHC_CDECL stock_read(int descriptor, unsigned char *dst, unsigned int count)
{
    return (int)read(descriptor, dst, count);
}

int SHC_CDECL stock_access(const char *path, int mode)
{
    return access(path, mode);
}

int SHC_CDECL stock_open(const char *path, int mode, ...)
{
    if (mode != CNVS_READ_BINARY) {
        return -1;
    }
    return open(path, O_RDONLY);
}

int SHC_CDECL stock_close(int descriptor)
{
    return close(descriptor);
}

int SHC_CDECL stock_fprintf(FILE *stream, const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    result = vfprintf(stream, format, args);
    va_end(args);
    return result;
}
