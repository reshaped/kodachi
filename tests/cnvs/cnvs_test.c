// CNVS's native unit tests. They replace stock_exit and stock_printf,
// which prints to the file a test sets and otherwise nowhere. Run them in
// an empty directory: the tests write and remove files there. With a
// SYSROF file as its argument, the program checks that file's records
// instead. A second argument names the original's output for the file.
#include "cnvs_driver.h"
#include <assert.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void SHC_CDECL stock_exit(int status)
{
    exit(status);
}

static void test_widths(void)
{
    unsigned char bytes[] = {0xff, 0x80, 0x12, 0x34};
    static const unsigned int expected[] = {0xffU, 0xff80U, 0xff8012U,
                                            0xff801234U};
    int width;

    g_error = 0;
    for (width = 1; width <= 4; width++) {
        select_width(width);
        assert(!g_error && g_field_reader(bytes) == expected[width - 1]);
    }
    select_width(0);
    assert(g_error == CNVS_BAD_FORMAT && g_field_reader == read_be32);
    g_error = 0;
    select_width(5);
    assert(g_error == CNVS_BAD_FORMAT && g_field_reader == read_be32);
    g_error = 0;
    g_record_data = bytes;
    assert(section_count() == 0x8012 && g_field_reader == read_be16);
    g_record_data = NULL;
}

static void test_records(void)
{
    unsigned short words[16];
    char *line;

    line = (char *)words;
    strcpy(line, "S1__1234ABCD");
    assert(finish_srecord(2, 2, words) == 0);
    assert(strcmp(line, "S1051234ABCD3C\n") == 0);
    strcpy(line, "S8__123456");
    assert(finish_srecord(0, 3, words) == 0);
    assert(strcmp(line, "S8041234565F\n") == 0);
    strcpy(line, "S3__8C010000FF");
    assert(finish_srecord(1, 4, words) == 0);
    assert(strcmp(line, "S3068C010000FF6D\n") == 0);
}

static void test_hex(void)
{
    static const char digits[] = "0123456789ABCDEF";
    unsigned char out[2];
    int i;

    for (i = 0; i < 256; i++) {
        assert(write_hex_byte((signed char)i, out) == 0);
        assert(decode_hex_pair(g_encoded_pair.packed) == i);
        assert(out[0] == digits[i >> 4]);
        assert(out[1] == digits[i & 15]);
        assert(decode_hex_digit(out[0]) == (i >> 4));
        assert(decode_hex_digit(out[1]) == (i & 15));
    }
    for (i = 'a'; i <= 'f'; i++) {
        assert(decode_hex_digit((signed char)i) == i - 'a' + 10);
    }
    assert(decode_hex_digit('g') == 0);
    assert(decode_hex_digit(':') == 0);
}

static void test_files(void)
{
    cnvs_output output;
    cnvs_input input;
    cnvs_stream file;
    unsigned short words[16];
    char buf[32];
    const char expected[] = "S9030000FC\n";

    memset(&output, 0, sizeof(output));
    strcpy(output.path, "record.mot");
    memset(&input, 0, sizeof(input));
    input.path = output.path;
    assert(open_input(&input) == 0 && !input.is_open &&
           g_error == CNVS_FILE_NOT_FOUND);
    g_error = 0;
    g_output = &output;
    output.record = words;
    strcpy((char *)words, "S9__0000");
    assert(finish_srecord(0, 2, words) == 0);
    assert(open_output(&output) == 0 && output.is_open);
    assert(write_srecord() == 0);
    assert(close_output(&output) == 0 && !output.is_open);
    assert(open_input(&input) == 0 && input.is_open);
    assert(read(input.descriptor, buf, sizeof(buf)) == sizeof(expected) - 1);
    assert(memcmp(buf, expected, sizeof(expected) - 1) == 0);
    assert(close_input(&input) == 0 && !input.is_open);
    assert(g_error == 0);
    memset(&file, 0, sizeof(file));
    file.path = output.path;
    open_input_stream(&file);
    assert(file.is_open && fgets(buf, sizeof(buf), file.stream) == buf);
    assert(strcmp(buf, expected) == 0);
    close_input_stream(&file);
    assert(!file.is_open);
    open_report_stream(&file);
    assert(file.is_open && ftell(file.stream) == 0);
    close_report_stream(&file);
    assert(!file.is_open && g_error == 0);
    assert(remove(output.path) == 0);
    g_output = NULL;
}

// Read each record of path through read_record and through stdio, and
// check that the two agree. Return the record count.
static unsigned int check_sysrof(const char *path)
{
    FILE *fp;
    unsigned char record[255], payload[253];
    unsigned int count, length, i, sum;
    cnvs_input *input;

    fp = fopen(path, "rb");
    assert(fp != NULL);
    input = &g_input.records;
    input->path = path;
    g_error = 0;
    g_page_cursor = -1;
    assert(open_input(input) == 0 && input->is_open);
    count = 0;
    while (fread(record, 1, 1, fp) == 1) {
        assert(fread(record + 1, 1, 1, fp) == 1);
        assert(record[1] >= 3);
        length = record[1] - 3;
        assert(fread(record + 2, 1, length + 1, fp) == length + 1);
        sum = 0;
        for (i = 0; i < record[1]; i++) {
            sum += record[i];
        }
        assert((sum & 255) == 255);
        payload[length] = 0xa5;
        assert(read_record(input, payload) == 0 && g_error == 0);
        assert(input->kind == (record[0] & 0x7f));
        assert(input->last_in_group == (record[0] >> 7));
        assert(input->payload_bytes == length);
        assert(memcmp(payload, record + 2, length) == 0 &&
               payload[length] == 0xa5);
        assert((input->next_cursor & 255) == (ftell(fp) & 255));
        if (ftell(fp) % 256 == 0) {
            assert(g_page_cursor == -1);
        }
        count++;
    }
    assert(feof(fp) && !ferror(fp));
    assert(fclose(fp) == 0);
    assert(close_input(input) == 0 && !input->is_open);
    return count;
}

static void test_sysrof_records(void)
{
    unsigned char record[255];
    unsigned int i, j, sum;
    FILE *fp;
    const char *path = "records.abs";

    fp = fopen(path, "wb");
    assert(fp != NULL);
    // Each record is 255 bytes, so the 256 records start at every offset
    // of a page.
    for (i = 0; i < 256; i++) {
        record[0] = (unsigned char)(i & 1 ? 0x9c : 0x1c);
        record[1] = 255;
        sum = record[0] + record[1];
        for (j = 2; j < 254; j++) {
            record[j] = (unsigned char)(i + j);
            sum += record[j];
        }
        record[254] = (unsigned char)~sum;
        assert(fwrite(record, 1, sizeof(record), fp) == sizeof(record));
    }
    assert(fwrite("\377\003\375", 1, 3, fp) == 3);
    assert(fclose(fp) == 0);
    assert(check_sysrof(path) == 257);
    assert(remove(path) == 0);

    // A length of 2, and a kind table of length 3 with no payload, each
    // report CNVS_BAD_FORMAT.
    for (i = 2; i <= 3; i++) {
        g_pages[0][0] = 0x80;
        g_pages[0][1] = (unsigned char)i;
        g_page_cursor = 0;
        g_error = 0;
        assert(read_record(&g_input.records, record) == 0 &&
               g_error == CNVS_BAD_FORMAT);
    }
    g_error = 0;
}

// Read path's module header and units, then free what that allocates.
// With fixture 1 it checks the values test_modules wrote. With fixture
// 1 or a stock_path, it also converts path. It compares the output with
// the fixture's lines, or with the file at stock_path.
static void check_unit_table(const char *path, int fixture,
                             const char *stock_path)
{
    unsigned short words[128];
    char line[128];
    FILE *fp;
    int c, expected;
    unsigned short i;
    int offset, page;

    g_error = 0;
    g_page_cursor = -1;
    g_record_data = g_payload;
    g_source->path = path;
    assert(read_sysrof_header() == 0 && g_error == 0);
    assert(g_source->is_open && g_unit_count && g_units);
    if (fixture) {
        assert(g_unit_count == 1 && g_units[0].section_count == 2);
        assert(g_segmented && g_segment_shift == 16 &&
               g_sysrof_address_bytes == 2);
        assert(g_units[0].section_segments[0] == 0x12 &&
               g_units[0].section_segments[1] == 0x34);
        assert(g_entry == 0x125678U);
    }
    offset = g_source->next_cursor;
    page = g_source->page_offset;
    rewind_sysrof();
    assert(!g_error && g_source->next_cursor == offset &&
           g_source->page_offset == page);
    if (fixture || stock_path) {
        const char *name = "sample.mot";
        FILE *stock = NULL;
        if (stock_path) {
            stock = fopen(stock_path, "rb");
            assert(stock);
            name = strrchr(stock_path, '/');
            name = name ? name + 1 : stock_path;
            assert(strlen(name) < sizeof(g_first_output.path));
            assert(strchr(name, '.') && strcmp(name, ".") &&
                   strcmp(name, ".."));
        }
        // A failed conversion removes every output, so convert in a new
        // directory.
        assert(mkdir("conversion", 0700) == 0 && chdir("conversion") == 0);
        memset(&g_first_output, 0, sizeof(g_first_output));
        strcpy(g_first_output.path, name);
        g_first_output.record = words;
        g_append_s9 = g_forced_record_type = 0;
        assert(convert_sysrof() == 0 && !g_error);
        fp = fopen(name, "rb");
        assert(fp);
        if (stock) {
            do {
                c = fgetc(fp);
                expected = fgetc(stock);
                if (expected == '\r') {
                    expected = fgetc(stock);
                    assert(expected == '\n');
                }
                assert(c == expected);
            } while (c != EOF);
            assert(!ferror(fp) && !ferror(stock));
            assert(fclose(stock) == 0);
        } else {
            assert(fgets(line, sizeof(line), fp));
            assert(strcmp(line, "S00E000073616D706C6520206D6F74DF\n") == 0);
            assert(fgets(line, sizeof(line), fp));
            assert(strcmp(line, "S206341234ABCD07\n") == 0);
            assert(fgets(line, sizeof(line), fp));
            assert(strcmp(line, "S8041256781B\n") == 0);
            assert(fgetc(fp) == EOF);
        }
        assert(fclose(fp) == 0 && remove(name) == 0);
        assert(chdir("..") == 0 && rmdir("conversion") == 0);
        g_first_output.record = NULL;
    }
    if (g_segmented) {
        // prepare_unit leaves a unit with no sections as malloc left it.
        // Only a unit with sections has a table to free. Read the unit
        // headers again to find those units.
        g_page_cursor = -1;
        g_source->page_offset = stock_seek(g_source->descriptor, 0, SEEK_SET);
        assert(g_source->page_offset == 0);
        for (i = 0; i < g_unit_count; i++) {
            select_record(CNVS_UNIT_HEADER, CNVS_SEARCH, CNVS_NO_STOP);
            assert(!g_error);
            if (section_count()) {
                free(g_units[i].section_segments);
            }
            while (!g_source->last_in_group) {
                select_record(CNVS_UNIT_HEADER, CNVS_NEXT, CNVS_NO_STOP);
                assert(!g_error);
            }
        }
    }
    assert(close_input(g_source) == 0 && !g_source->is_open);
    free(g_units);
    g_units = NULL;
    g_record_data = NULL;
    g_segmented = 0;
    g_unit_count = 0;
}

static void put_record(FILE *fp, unsigned int type, const unsigned char *data,
                       unsigned int n)
{
    unsigned int i, sum;

    assert(n <= 252);
    assert(fputc(type, fp) != EOF && fputc(n + 3, fp) != EOF);
    sum = type + n + 3;
    for (i = 0; i < n; i++) {
        assert(fputc(data[i], fp) != EOF);
        sum += data[i];
    }
    assert(fputc((unsigned char)~sum, fp) != EOF);
}

static void test_modules(void)
{
    static const unsigned char unit[] = {0, 0, 2};
    static const unsigned char first[] = {0, 0x12};
    static const unsigned char second[] = {0, 0x34};
    static const unsigned char section[] = {0, 0, 0, 1};
    static const unsigned char bytes[] = {0x80, 0x12, 0x34, 2, 0xab, 0xcd};
    unsigned char header[29];
    FILE *fp;

    memset(header, 0, sizeof(header));
    header[14] = 1;
    header[21] = 0x90;
    header[23] = 8;
    header[24] = 16;
    header[25] = 1;
    header[26] = 0x12;
    header[27] = 0x56;
    header[28] = 0x78;
    fp = fopen("seg.abs", "wb");
    assert(fp);
    put_record(fp, 0x80, header, 1);
    put_record(fp, 0x84, header, sizeof(header));
    put_record(fp, 0x8c, NULL, 0);
    put_record(fp, 0x06, unit, sizeof(unit));
    put_record(fp, 0x86, NULL, 0);
    put_record(fp, 0x08, first, sizeof(first));
    put_record(fp, 0x88, NULL, 0);
    put_record(fp, 0x88, second, sizeof(second));
    put_record(fp, 0x9a, section, sizeof(section));
    put_record(fp, 0x9c, bytes, sizeof(bytes));
    put_record(fp, 0xb0, NULL, 0);
    assert(fclose(fp) == 0);
    check_unit_table("seg.abs", 1, NULL);
    assert(remove("seg.abs") == 0);

    // The same module with no entry point, and one unit with no
    // sections.
    header[25] = 0;
    fp = fopen("empty.abs", "wb");
    assert(fp);
    put_record(fp, 0x80, header, 1);
    put_record(fp, 0x84, header, sizeof(header));
    put_record(fp, 0x86, header, 3);
    assert(fclose(fp) == 0);
    check_unit_table("empty.abs", 0, NULL);
    assert(!g_has_entry && !g_entry);
    assert(remove("empty.abs") == 0);
}

static void test_pages(void)
{
    unsigned char data[513];
    FILE *fp;

    memset(data, 0x11, 256);
    memset(data + 256, 0x22, 256);
    data[512] = 0x33;
    g_input.records.path = "pages.abs";
    fp = fopen(g_input.records.path, "wb");
    assert(fp != NULL);
    assert(fwrite(data, 1, sizeof(data), fp) == sizeof(data));
    assert(fclose(fp) == 0);
    assert(open_input(&g_input.records) == 0 && g_input.records.is_open);
    g_page_cursor = 0;
    assert(refill_at_boundary(&g_input.records) == 0);
    assert(g_input.records.page_offset == 0 && g_pages[0][255] == 0x11);
    g_page_cursor = 255;
    assert(refill_at_boundary(&g_input.records) == 0 &&
           g_input.records.page_offset == 0);
    g_page_cursor = 256;
    assert(refill_at_boundary(&g_input.records) == 0);
    assert(g_input.records.page_offset == 256 && g_pages[1][0] == 0x22);
    g_page_cursor = 512;
    assert(refill_at_boundary(&g_input.records) == 0 && g_page_cursor == 0);
    assert(g_input.records.page_offset == 512 && g_pages[0][0] == 0x33);
    assert(g_pages[0][1] == 0 && g_pages[1][0] == 0x22);
    assert(g_error == 0);
    assert(read_page(&g_input.records, 1) == 0 && g_error == CNVS_BAD_FORMAT);
    assert(close_input(&g_input.records) == 0 && !g_input.records.is_open);
    assert(remove(g_input.records.path) == 0);
}

static FILE *console;

int SHC_CDECL stock_printf(const char *format, ...)
{
    va_list args;
    int result;

    if (!console) {
        return 0;
    }
    va_start(args, format);
    result = vfprintf(console, format, args);
    va_end(args);
    return result;
}

static void test_scanner(void)
{
    static const struct {
        int mode;
        const char *text;
        const char *token;
        int leading;
    } cases[] = {{0, "  \"one-two\",three", "\"ONE-TWO\"", 2},
                 {0, "part:offset", "PART", 0},
                 {1, "\tRecord=s2", "RECORD", 1},
                 {2, "first second,third", "FIRST SECOND", 0},
                 {3, "\"my file.log\" /S9", "\"MY FILE.LOG\"", 0},
                 {3, "first-second", "FIRST", 0},
                 {3,
                  "\x81\x5c"
                  "test.abs ",
                  "\x81\x5c"
                  "TEST.ABS",
                  0},
                 {4, " \tfirst=second /a", "FIRST=SECOND /A", 2}};
    unsigned int i;
    int spaces;
    char token[32];

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        assert(
            scan_token(cases[i].mode, cases[i].text, 30, token, 1, &spaces) ==
            (int)strlen(cases[i].token) + cases[i].leading);
        assert(spaces == cases[i].leading &&
               strcmp(token, cases[i].token) == 0);
    }
    // After 0x81, 0x5C is a Shift-JIS trail byte and no backslash. So the
    // first name keeps 0x81 and fails. In the second, a real backslash
    // leaves the name "file.abs".
    assert(invalid_path("\x81\x5c"
                        "file.abs") == 1);
    assert(invalid_path("\x81\x5c"
                        "\\file.abs") == 0);
    assert(scan_token(1, "abc", 2, token, 0, &spaces) == 3 &&
           !strcmp(token, "abc"));
    assert(scan_token(1, "abcd", 2, token, 0, &spaces) == -1 &&
           !strcmp(token, "abc"));

    g_forced_record_type = 0;
    g_error = 0;
    g_command_cursor = " = s1 /S9";
    assert(g_options[1].apply(1) == 0 && g_forced_record_type == 1 && !g_error);
    assert(!strcmp(g_command_cursor, " /S9"));
    g_command_cursor = "=S2";
    assert(option_record(1) == 0 && g_forced_record_type == 2 && !g_error);
    g_command_cursor = "=S3";
    assert(option_record(1) == 0 && g_forced_record_type == 3 && !g_error);
    g_command_cursor = "=S4";
    assert(option_record(1) == 1 && g_forced_record_type == 3 &&
           g_error == CNVS_BAD_COMMAND);
    g_error = 0;
    g_command_cursor = " S1";
    assert(option_record(1) == 1 && g_error == CNVS_BAD_COMMAND);
    g_command_cursor = NULL;
    g_forced_record_type = 0;
    g_error = 0;
}

static void test_options(void)
{
    unsigned int value = 1;
    int i;

    for (i = 0; i < 4; i++) {
        assert(find_option(g_options[i].name, g_options[i].minimum) == i);
        assert(find_option(g_options[i].name, g_options[i].minimum - 1) == -1);
    }
    assert(find_option("SX", 2) == -1);
    assert(find_option("log", 3) == -1);
    assert(find_option("RECORDS", 7) == -1);
    g_error = 0;
    g_append_s9 = 0;
    assert(g_options[0].apply(0) == 0 && g_append_s9 == 1 && !g_error);
    assert(g_options[0].apply(0) == 0 && g_append_s9 == 1 && !g_error);
    assert(g_options[3].apply(3) == 1 && g_error == CNVS_BAD_COMMAND);
    g_append_s9 = 0;

    g_error = 0;
    assert(parse_hex_field("", &value) == 1 && g_error == CNVS_BAD_COMMAND &&
           value == 1);
    g_error = 0;
    assert(parse_hex_field("1a", &value) == 1 && g_error == CNVS_BAD_COMMAND &&
           value == 1);
    g_error = 0;
    assert(parse_hex_field("8C0180FE", &value) == 0 && value == 0x8c0180feU);
    assert(parse_hex_field("FFFFFFFF", &value) == 0 && value == 0xffffffffU);
    assert(parse_hex_field("100000000", &value) == 0 && !value && !g_error);
    assert(parse_hex_field("1000000001", &value) == 1 &&
           g_error == CNVS_BAD_COMMAND && !value);

    g_error = 0;
    g_output = &g_first_output;
    assert(append_output() == 0 && !g_error);
    assert(g_first_output.next == g_output && !g_output->next);
    assert(g_output->record == g_record_words && !g_output->has_prior_data);
    assert(!g_output->range_kind && !g_output->pending_bytes &&
           !g_output->range_bytes);
    assert(!g_output->first && !g_output->last && validate_output_range() == 0);
    g_output->range_kind = CNVS_ADDRESS_RANGE;
    g_output->first = 0xffff;
    assert(validate_output_range() == 1 && g_error == CNVS_BAD_RANGE);
    g_error = 0;
    g_output->range_kind = CNVS_SEGMENT_RANGE;
    g_output->last_segment = 1;
    assert(validate_output_range() == 0 && !g_error);
    g_output->first_segment = 1;
    assert(validate_output_range() == 1 && g_error == CNVS_BAD_RANGE);
    g_error = 0;
    g_output->last = 0xffff;
    assert(validate_output_range() == 0 && !g_error);
    g_output->last = 0x10000;
    assert(validate_output_range() == 1 && g_error == CNVS_BAD_RANGE);
    g_error = 0;
    g_output->last = 0xffff;
    g_output->first_segment = 2;
    assert(validate_output_range() == 1 && g_error == CNVS_BAD_RANGE);
    g_error = 0;
    free_outputs();
    g_first_output.next = NULL;
}

static void test_messages(void)
{
    FILE *expected = tmpfile();
    int byte;

    assert(expected);
    fputs(g_messages[-CNVS_BAD_COMMAND - 1].format, expected);
    fprintf(expected, g_messages[-CNVS_FILE_NOT_FOUND - 1].format, "in.abs");
    fprintf(expected, g_messages[-CNVS_EMPTY_RANGE - 1].format, "out.mot");
    fprintf(expected, g_messages[-CNVS_DUPLICATE_OPTION - 1].format, "S3");

    console = tmpfile();
    g_report.stream = tmpfile();
    assert(console && g_report.stream);
    g_report.is_open = 1;
    assert(report_error(CNVS_BAD_COMMAND, NULL) == 0 &&
           g_error == CNVS_BAD_COMMAND);
    assert(report_error(CNVS_FILE_NOT_FOUND, "in.abs") == 0 &&
           g_error == CNVS_FILE_NOT_FOUND);
    assert(report_error(CNVS_EMPTY_RANGE, "out.mot") == 0 && !g_error);
    assert(report_error(CNVS_DUPLICATE_OPTION, "S3") == 0 && !g_error);
    rewind(console);
    rewind(g_report.stream);
    rewind(expected);
    do {
        byte = fgetc(expected);
        assert(fgetc(console) == byte);
        assert(fgetc(g_report.stream) == byte);
    } while (byte != EOF);
    assert(fclose(expected) == 0);
    assert(fclose(console) == 0);
    console = NULL;
    close_report_stream(&g_report);
}

// The S0 records the original writes for three output names.
static void test_s0(void)
{
    static const char *names[] = {"sample.mot", "a.mot", "longsample.mot"};
    static const char *lines[] = {"S00E000073616D706C6520206D6F74DF\n",
                                  "S00E000061202020202020206D6F7460\n",
                                  "S00E00006C6F6E6773616D706D6F7440\n"};
    unsigned short words[32];
    cnvs_output output;
    unsigned int i;
    char buf[64];

    memset(&output, 0, sizeof(output));
    output.record = words;
    output.stream = tmpfile();
    assert(output.stream != NULL);
    g_output = &output;
    for (i = 0; i < 3; i++) {
        strcpy(output.path, names[i]);
        assert(emit_header_record() == 0);
    }
    rewind(output.stream);
    for (i = 0; i < 3; i++) {
        assert(fgets(buf, sizeof(buf), output.stream) == buf);
        assert(strcmp(buf, lines[i]) == 0);
    }
    assert(fgetc(output.stream) == EOF);
    assert(fclose(output.stream) == 0);
    g_output = NULL;
}

static void test_addresses(void)
{
    static const char *expected[] = {"S3__00EF____", "S3__AB00EF__",
                                     "S3__8CAB00EF"};
    unsigned int address = 0x8cab00efU;
    unsigned short words[8];
    cnvs_output output;
    int width;

    memset(&output, 0, sizeof(output));
    output.record = words;
    g_output = &output;
    for (width = 2; width <= 4; width++) {
        strcpy((char *)words, "S3__________");
        assert(write_srecord_address((signed char)width, &address) == 0);
        assert(strcmp((char *)words, expected[width - 2]) == 0);
    }
    g_output = NULL;
}

static void test_ends(void)
{
    static const unsigned int entries[] = {0x1234U, 0x123456U, 0x8c010000U};
    static const char *lines[] = {"S9031234B6\n", "S8041234565F\n",
                                  "S7058C0100006D\n"};
    cnvs_elf_header header;
    cnvs_output output;
    unsigned short words[16];
    char line[32];
    unsigned int i;
    int elf;

    memset(&header, 0, sizeof(header));
    memset(&output, 0, sizeof(output));
    output.record = words;
    g_output = &output;
    g_error = 0;
    for (elf = 0; elf <= 1; elf++) {
        for (i = 0; i < 3; i++) {
            g_entry = header.entry = entries[i];
            output.stream = tmpfile();
            assert(output.stream != NULL);
            g_append_s9 = 0;
            assert((elf ? emit_elf_extra_end(header)
                        : emit_sysrof_extra_end()) == 0);
            assert(ftell(output.stream) == 0);
            assert((elf ? emit_elf_end(&header) : emit_sysrof_end()) == 0);
            g_append_s9 = 1;
            assert((elf ? emit_elf_extra_end(header)
                        : emit_sysrof_extra_end()) == 0);
            rewind(output.stream);
            assert(fgets(line, sizeof(line), output.stream) == line);
            assert(strcmp(line, lines[i]) == 0);
            if (i != 0) {
                assert(fgets(line, sizeof(line), output.stream) == line);
                assert(strcmp(line, "S9030000FC\n") == 0);
            }
            assert(fgetc(output.stream) == EOF);
            assert(fclose(output.stream) == 0);
        }
    }
    g_output = NULL;
}

static void test_data_records(void)
{
    static const unsigned char payload[] = {0xc0, 0x12, 0x34, 0,
                                            2,    2,    0xab, 0xcd};
    static const char *lines[] = {"S1071234ABCDABCDC2\n", "S1051235CDAB3B\n",
                                  "S20800FFF1ABCDABCD17\n",
                                  "S30900001234ABCDABCDC0\n"};
    cnvs_output output;
    unsigned short words[32];
    char line[64];
    unsigned int i;
    unsigned int j;

    g_error = 0;
    g_sysrof_address_bytes = 2;
    g_input.records.payload_bytes = sizeof(payload);
    g_input.records.last_in_group = 1;
    g_output = &output;
    for (i = 0; i < sizeof(lines) / sizeof(lines[0]); ++i) {
        memset(&output, 0, sizeof(output));
        output.record = words;
        output.stream = tmpfile();
        assert(output.stream != NULL);
        g_forced_record_type = i == 3 ? 3 : 0;
        memcpy(g_payload, payload, sizeof(payload));
        if (i == 1) {
            output.range_kind = CNVS_ADDRESS_RANGE;
            output.first = 0x1235;
            output.last = 0x1236;
        } else if (i == 2) {
            // From 0xFFF1 a full line's last byte would pass 0xFFFF, so
            // the line takes S2.
            g_payload[1] = 0xff;
            g_payload[2] = 0xf1;
        }
        g_require_address = 1;
        assert(read_data_record() == 0 && !g_error);
        assert(g_explicit_address && !g_require_address && g_has_repeat);
        assert(g_repeat_count == 2 && g_block_size == 2 && !g_block_index);
        assert(g_block[0] == 0xab && g_block[1] == 0xcd && g_block[2] == 0);
        for (g_repeat_index = 1; g_repeat_index <= g_repeat_count;
             ++g_repeat_index) {
            g_block_index = 0;
            for (j = 0; j <= g_block_size; ++j) {
                // The extra call after the final data byte closes the line.
                if (g_repeat_index == 2 && j == g_block_size) {
                    assert(output.pending_bytes == (i == 1 ? 2 : 4));
                    assert(output.range_bytes == (i == 1 ? 2 : 0));
                    assert(ftell(output.stream) == 0);
                }
                assert(write_sysrof_data() == 0 && !g_error);
            }
            assert(g_block_index == g_block_size + 1);
            if (g_repeat_index == 1) {
                // After the first repeat a full output holds AB CD. Output
                // 1, ranged from 0x1235, holds only CD. It counts CD in
                // range_bytes too.
                assert(output.pending_bytes == (i == 1 ? 1 : 2));
                assert(output.range_bytes == (i == 1 ? 1 : 0));
                assert(!output.has_prior_data && ftell(output.stream) == 0);
            }
        }
        assert(g_load_address == (i == 2 ? 0xfff5U : 0x1238U));
        assert(output.pending_bytes == 0 && output.range_bytes == 0);
        assert(output.has_prior_data == (i == 1));
        rewind(output.stream);
        assert(fgets(line, sizeof(line), output.stream) == line);
        assert(strcmp(line, lines[i]) == 0);
        assert(fgetc(output.stream) == EOF);
        assert(fclose(output.stream) == 0);
    }
    g_forced_record_type = 0;
    g_srecord_cursor = NULL;
    g_output = NULL;
    g_require_address = 1;
    g_payload[0] = 0;
    assert(read_data_record() == 0 && g_error == CNVS_BAD_FORMAT &&
           g_require_address);
    g_error = 0;
    memcpy(g_payload, payload, sizeof(payload));
    g_input.records.payload_bytes--;
    assert(read_data_record() == 0 && g_error == CNVS_BAD_FORMAT);
    g_error = 0;
}

// Under a forced S1, a line from 0xFFF1 overflows, since a full line
// would pass 0xFFFF. A ranged output skips that check, so it writes
// the one byte at 0xFFF1 as S1.
static void test_sysrof_s1_limit(void)
{
    static const unsigned char block[] = {0x80, 0xff, 0xf1, 1, 0xab};
    cnvs_output output = {0};
    unsigned short words[32];
    char line[64];

    output.record = words;
    output.stream = tmpfile();
    assert(output.stream);
    g_output = &output;
    g_error = 0;
    g_forced_record_type = 1;
    g_sysrof_address_bytes = 2;
    g_input.records.payload_bytes = sizeof(block);
    g_input.records.last_in_group = g_require_address = 1;
    memcpy(g_payload, block, sizeof(block));
    assert(read_data_record() == 0 && !g_error);
    g_repeat_index = 1;
    assert(write_sysrof_data() == 0 && g_error == CNVS_ADDRESS_OVERFLOW);
    assert(!g_block_index && ftell(output.stream) == 0);
    g_error = 0;
    output.range_kind = CNVS_ADDRESS_RANGE;
    output.first = output.last = 0xfff1;
    assert(write_sysrof_data() == 0 && !g_error);
    assert(write_sysrof_data() == 0 && !g_error && output.has_prior_data);
    rewind(output.stream);
    assert(fgets(line, sizeof(line), output.stream) &&
           !strcmp(line, "S104FFF1AB60\n"));
    assert(fgetc(output.stream) == EOF && fclose(output.stream) == 0);
    g_output = NULL;
    g_srecord_cursor = NULL;
    g_forced_record_type = 0;
}

static void check_and_remove_output(const char *path, const char *expected)
{
    char bytes[256];
    FILE *fp = fopen(path, "rb");

    assert(fp);
    assert(fread(bytes, 1, sizeof(bytes), fp) == strlen(expected));
    assert(feof(fp) && !ferror(fp));
    assert(!memcmp(bytes, expected, strlen(expected)));
    assert(fclose(fp) == 0 && remove(path) == 0);
}

static void test_sysrof_outputs(void)
{
    static const unsigned char unit[] = {0, 0, 1};
    static const unsigned char section[] = {0, 0, 0, 0};
    static const unsigned char repeated[] = {0xc0, 0xff, 0xff, 0xf0, 0,   0,
                                             5,    3,    0x11, 0x22, 0x33};
    static const unsigned char continuation[] = {0,    6,    0x44, 0x55,
                                                 0x66, 0x77, 0x88, 0x99};
    static const unsigned char restart[] = {0x80, 0xff, 0xff, 0xf0,
                                            2,    0xab, 0xcd};
    unsigned char header[26] = {0};
    FILE *fp;

    // An unsegmented module of one unit, with three-byte address and
    // repeat fields.
    header[14] = 1;
    header[21] = 3 << 3;
    g_source->path = "blocks.abs";
    fp = fopen(g_source->path, "wb");
    assert(fp);
    put_record(fp, 0x80, header, 1);
    put_record(fp, 0x84, header, sizeof(header));
    put_record(fp, 0x86, unit, sizeof(unit));
    put_record(fp, 0x88, section, sizeof(section));
    put_record(fp, 0x9a, section, sizeof(section));
    put_record(fp, 0x1c, repeated, sizeof(repeated));
    put_record(fp, 0x1c, continuation, sizeof(continuation));
    put_record(fp, 0x9c, restart, sizeof(restart));
    put_record(fp, 0xb0, NULL, 0);
    assert(fclose(fp) == 0);

    g_error = g_forced_record_type = g_append_s9 = 0;
    g_page_cursor = -1;
    g_record_data = g_payload;
    assert(read_sysrof_header() == 0 && !g_error &&
           g_sysrof_address_bytes == 3);
    memset(&g_first_output, 0, sizeof(g_first_output));
    g_output = &g_first_output;
    g_output->record = g_record_words;
    strcpy(g_output->path, "sample.mot");
    assert(append_output() == 0 && !g_error);
    strcpy(g_output->path, "a.sx");
    g_output->range_kind = CNVS_ADDRESS_RANGE;
    g_output->first = 0xfffff1;
    g_output->last = 0x1000002;
    assert(convert_sysrof() == 0 && !g_error);

    // Five repeats of 11 22 33 leave one byte of the first line for the
    // next record's 44. The block at 0xFFFFF0 brings its own address. So
    // in both outputs it ends the short line before it.
    check_and_remove_output("sample.mot", "S00E000073616D706C6520206D6F74DF\n"
                                          "S214FFFFF0"
                                          "112233112233112233112233112233"
                                          "44BB\n"
                                          "S30A010000005566778899A1\n"
                                          "S206FFFFF0ABCD93\n"
                                          "S9030000FC\n");
    // The range drops 0x11 at 0xFFFFF0, so the first line starts at
    // 0xFFFFF1 and ends with 0x55. A line from there takes S3, as its
    // last byte lies past 0xFFFFFF. At the restart only 0xCD lies in
    // the range.
    check_and_remove_output("a.sx", "S00E00006120202020202020737820A5\n"
                                    "S31500FFFFF1"
                                    "2233112233112233112233112233"
                                    "445575\n"
                                    "S30701000001667719\n"
                                    "S30600FFFFF1CD3D\n"
                                    "S9030000FC\n");
    free_outputs();
    g_first_output.next = NULL;
    assert(close_input(g_source) == 0 && remove(g_source->path) == 0);
    free(g_units);
    g_units = NULL;
    g_unit_count = 0;
    g_record_data = NULL;
}

static void test_ranges(void)
{
    cnvs_output *second;

    second = calloc(1, sizeof(*second));
    assert(second != NULL);
    g_first_output.next = second;
    g_output = &g_first_output;
    g_error = 0;
    g_forced_record_type = 1;
    second->range_kind = CNVS_ADDRESS_RANGE;
    second->first = 0xffff;
    assert(prepare_outputs() == 0);
    assert(validate_elf_ranges() == 0);
    second->first++;
    assert(prepare_outputs() == 1 && g_error == CNVS_ADDRESS_OVERFLOW);
    g_error = 0;
    g_forced_record_type = 2;
    assert(prepare_outputs() == 0 && !g_error);
    second->range_kind = CNVS_SEGMENT_RANGE;
    assert(validate_elf_ranges() == 1 && g_error == CNVS_BAD_COMMAND);
    g_error = 0;
    assert(prepare_sysrof_ranges() == 1 && g_error == CNVS_BAD_COMMAND);
    g_error = 0;
    g_segmented = 1;
    g_segment_shift = 16;
    second->first = 4;
    second->last = 10;
    second->first_segment = 1;
    second->last_segment = 2;

    // At a segment range, prepare_outputs tests g_output's segment, not
    // the range's own. Only the second output's segment needs S2.
    g_forced_record_type = 1;
    g_first_output.first_segment = 0;
    assert(prepare_outputs() == 0 && !g_error);
    g_output = second;
    assert(prepare_outputs() == 1 && g_error == CNVS_ADDRESS_OVERFLOW);
    g_error = 0;
    g_output = &g_first_output;
    g_forced_record_type = 2;
    assert(prepare_sysrof_ranges() == 0 && !g_error);
    assert(second->first == 0x10004 && second->last == 0x2000a);

    console = tmpfile();
    assert(console != NULL);
    g_report.stream = tmpfile();
    assert(g_report.stream != NULL);
    g_report.is_open = 1;
    g_error = 0;
    assert(finish_conversion() == 0 && g_output == NULL);
    assert(ftell(g_report.stream) == (long)strlen(g_completed));
    g_first_output.next = NULL;
    g_error = -1;
    assert(finish_conversion() == 0);
    assert(ftell(g_report.stream) ==
           (long)(strlen(g_completed) + strlen(g_aborted)));
    assert(ftell(console) == ftell(g_report.stream));
    assert(fclose(console) == 0);
    console = NULL;
    close_report_stream(&g_report);
}

static void test_elf_conversion(void)
{
    cnvs_elf_header header;
    cnvs_segment *segments;
    unsigned short words[32];
    FILE *fp;

    memset(&header, 0, sizeof(header));
    header.phnum = 2;
    header.entry = 0x1234;
    segments = calloc(header.phnum, sizeof(*segments));
    assert(segments != NULL);
    segments[1].offset = 1;
    segments[1].filesz = 2;
    segments[1].vaddr = header.entry;
    g_input.buffered.path = "sample.abs";
    fp = fopen(g_input.buffered.path, "wb");
    assert(fp != NULL);
    assert(fwrite("\0\xab\xcd", 1, 3, fp) == 3);
    assert(fclose(fp) == 0);
    memset(&g_first_output, 0, sizeof(g_first_output));
    strcpy(g_first_output.path, "sample.mot");
    g_first_output.record = words;
    g_append_s9 = g_forced_record_type = 0;
    g_error = 0;
    assert(convert_elf(&header, segments) == 0);
    assert(g_first_output.has_prior_data && !g_input.buffered.is_open);
    check_and_remove_output(g_first_output.path,
                            "S00E000073616D706C6520206D6F74DF\n"
                            "S1051234ABCD3C\n"
                            "S9031234B6\n");
    // A segment with no file bytes skips the range test. So the output
    // stays, with no data record and no warning.
    header.phnum = 1;
    segments = calloc(1, sizeof(*segments));
    assert(segments != NULL);
    segments[0].vaddr = 0x2000;
    segments[0].memsz = 16;
    g_first_output.has_prior_data = 0;
    g_first_output.range_kind = CNVS_ADDRESS_RANGE;
    g_first_output.first = g_first_output.last = 0x1000;
    assert(convert_elf(&header, segments) == 0 && !g_error);
    assert(!g_first_output.has_prior_data && !g_input.buffered.is_open);
    check_and_remove_output(g_first_output.path,
                            "S00E000073616D706C6520206D6F74DF\n"
                            "S9031234B6\n");
    assert(remove(g_input.buffered.path) == 0);
    memset(&g_first_output, 0, sizeof(g_first_output));
}

static void test_elf_data(void)
{
    static const unsigned char payload[17] = {0xab, 0xcd};
    cnvs_output output;
    unsigned short words[32];
    char line[64];
    int i;

    memset(&output, 0, sizeof(output));
    output.record = words;
    output.stream = tmpfile();
    assert(output.stream != NULL);
    g_output = &output;
    g_error = g_forced_record_type = 0;
    output.range_kind = CNVS_ADDRESS_RANGE;
    output.first = 0x1234;
    output.last = 0x1235;
    assert(emit_elf_data(payload, 2, 0x1232) == CNVS_ELF_BELOW_RANGE);
    assert(emit_elf_data(payload, 2, 0x1236) == CNVS_ELF_RANGE_EMPTY);
    assert(ftell(output.stream) == 0);
    // Stopping on the last byte has the same effect as crossing it.
    // Leave one more byte in range and the very same line asks the
    // caller for another segment.
    assert(emit_elf_data(payload, 2, 0x1234) == CNVS_ELF_RANGE_DONE);
    assert(!output.has_prior_data);
    output.last = 0x1236;
    assert(emit_elf_data(payload, 2, 0x1234) == CNVS_ELF_NEXT_SEGMENT);
    assert(output.has_prior_data);
    output.last = 0x1235;
    output.has_prior_data = 0;
    assert(emit_elf_data(payload, sizeof(payload), 0x1234) ==
           CNVS_ELF_RANGE_DONE);
    assert(!output.has_prior_data);
    // The range drops AB at 0x1233 and keeps CD. payload[2], past the
    // segment's two bytes, would show in the line if the copy read on.
    assert(emit_elf_data(payload, 2, 0x1233) == CNVS_ELF_NEXT_SEGMENT);
    assert(output.has_prior_data);
    assert(emit_elf_data(payload, 2, 0x1236) == CNVS_ELF_RANGE_DONE);
    output.range_kind = CNVS_FULL_OUTPUT;
    output.has_prior_data = 0;
    g_forced_record_type = 1;
    assert(emit_elf_data(payload, 16, 0xfff0) == CNVS_ELF_NEXT_SEGMENT);
    // Under S1 even one byte at 0xFFF1 overflows, since a full line from
    // there would pass 0xFFFF.
    assert(emit_elf_data(payload, 1, 0xfff1) == CNVS_ELF_ERROR &&
           g_error == CNVS_ADDRESS_OVERFLOW);
    g_error = 0;
    assert(emit_elf_data(payload, 1, 0x10000) == CNVS_ELF_ERROR &&
           g_error == CNVS_ADDRESS_OVERFLOW);
    g_error = 0;
    g_forced_record_type = 2;
    assert(emit_elf_data(payload, 2, 0x1234) == CNVS_ELF_NEXT_SEGMENT);
    g_forced_record_type = 0;
    output.has_prior_data = 0;
    assert(emit_elf_data(payload, sizeof(payload), 0xfff1) ==
           CNVS_ELF_NEXT_SEGMENT);
    assert(output.has_prior_data);
    rewind(output.stream);
    for (i = 0; i < 3; i++) {
        assert(fgets(line, sizeof(line), output.stream) &&
               !strcmp(line, "S1051234ABCD3C\n"));
    }
    assert(fgets(line, sizeof(line), output.stream) &&
           !strcmp(line, "S1041234CDE8\n"));
    assert(fgets(line, sizeof(line), output.stream));
    assert(!strcmp(line, "S113FFF0ABCD000000000000000000000000000085\n"));
    assert(fgets(line, sizeof(line), output.stream) &&
           !strcmp(line, "S206001234ABCD3B\n"));
    assert(fgets(line, sizeof(line), output.stream));
    assert(!strcmp(line, "S21400FFF1ABCD000000000000000000000000000083\n"));
    assert(fgets(line, sizeof(line), output.stream) &&
           !strcmp(line, "S20501000100F8\n"));
    assert(fgetc(output.stream) == EOF);
    assert(fclose(output.stream) == 0);
    g_output = NULL;
}

static void test_elf(int little)
{
    unsigned char data[84];
    cnvs_elf_header header;
    cnvs_segment segment;
    cnvs_segment *segments;
    FILE *fp;

    memset(data, 0, sizeof(data));
    memcpy(data, "\177ELF", 4);
    data[4] = 1;
    data[5] = little ? 1 : 2;
    data[little ? 18 : 19] = 42;
    memcpy(data + 24, little ? "\x34\x12\x01\x8c" : "\x8c\x01\x12\x34", 4);
    data[little ? 28 : 31] = 52;
    data[little ? 42 : 43] = 32;
    data[little ? 44 : 45] = 1;
    data[little ? 52 : 55] = 1;
    data[little ? 56 : 59] = 84;
    memcpy(data + 60, data + 24, 4);
    data[little ? 81 : 82] = 16;

    fp = tmpfile();
    assert(fp != NULL);
    assert(fwrite(data, 1, sizeof(data), fp) == sizeof(data));
    rewind(fp);
    g_input.buffered.stream = fp;
    assert(read_elf_header(&header) == 0);
    assert(g_little_endian == little && header.machine == 42);
    assert(header.entry == 0x8c011234U && header.phoff == 52);
    assert(header.phnum == 1 && header.phentsize == 32);
    assert(read_elf_segment(&segment, header.phentsize) == 0);
    assert(segment.type == 1 && segment.offset == 84);
    assert(segment.vaddr == header.entry && segment.align == 4096);
    assert(ftell(fp) == 84);
    assert(fclose(fp) == 0);

    // Read two program headers through read_elf_headers. The second is
    // the first with its offset moved to 116.
    data[little ? 44 : 45] = 2;
    g_input.buffered.path = "program.abs";
    fp = fopen(g_input.buffered.path, "wb");
    assert(fp != NULL);
    assert(fwrite(data, 1, sizeof(data), fp) == sizeof(data));
    data[little ? 56 : 59] = 116;
    assert(fwrite(data + 52, 1, 32, fp) == 32);
    assert(fclose(fp) == 0);
    segments = NULL;
    g_error = 0;
    assert(read_elf_headers(&header, &segments) == 0);
    assert(!g_input.buffered.is_open && g_error == 0);
    assert(header.phnum == 2 && segments != NULL);
    assert(segments[0].offset == 84 && segments[1].offset == 116);
    assert(segments[0].vaddr == header.entry && segments[1].align == 4096);
    free(segments);
    assert(remove(g_input.buffered.path) == 0);
    segments = &segment;
    assert(read_elf_headers(&header, &segments) == 1);
    assert(!g_input.buffered.is_open && g_error == CNVS_OPEN_ERROR &&
           segments == &segment);
    g_error = 0;
}

static void test_format(void)
{
    static const struct {
        const char *bytes;
        unsigned int size;
        int format;
    } cases[] = {{"\177ELF", 4, CNVS_ELF},
                 {"\200abc", 4, CNVS_SYSROF},
                 {"\177EL", 3, -1},
                 {"\177ELX", 4, -1},
                 {"XELF", 4, -1}};
    unsigned int i;
    FILE *fp;

    g_input.buffered.path = "format.abs";
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        fp = fopen(g_input.buffered.path, "wb");
        assert(fp != NULL);
        assert(fwrite(cases[i].bytes, cases[i].size, 1, fp) == 1);
        assert(fclose(fp) == 0);
        g_error = 0;
        assert(detect_format() == cases[i].format);
        assert(g_error == (cases[i].format == -1 ? CNVS_BAD_FORMAT : 0));
        assert(!g_input.buffered.is_open);
    }
    assert(remove(g_input.buffered.path) == 0);
    g_error = 0;
    assert(detect_format() == -1 && g_error == CNVS_OPEN_ERROR);
    g_error = 0;
}

int main(int argc, char **argv)
{
    static const unsigned int addresses[] = {
        0U, 0xffffU, 0x10000U, 0xffffffU, 0x1000000U, 0xffffffffU};
    static const unsigned char widths[] = {2, 2, 3, 3, 4, 4};
    static const unsigned char data[] = {0xff, 0x80, 0x00, 0x41};
    unsigned int i;

    if (argc == 2 || argc == 3) {
        check_unit_table(argv[1], 0, argv[2]);
        if (argc == 3) {
            puts("Complete output matched after CRLF normalization");
        }
        printf("%u SYSROF records matched\n", check_sysrof(argv[1]));
        return 0;
    }
    assert(argc == 1);
    test_hex();
    test_records();
    test_files();
    test_scanner();
    test_options();
    test_messages();
    test_s0();
    test_addresses();
    test_ends();
    test_pages();
    test_sysrof_records();
    test_widths();
    test_data_records();
    test_sysrof_s1_limit();
    test_modules();
    test_sysrof_outputs();
    test_ranges();
    test_format();
    test_elf(0);
    test_elf(1);
    test_elf_conversion();
    test_elf_data();
    assert(read_be32(data) == 0xff800041U);
    assert(read_be24(data) == 0xff8000U);
    assert(read_be16(data) == 0xff80U);
    assert(read_byte(data) == 0xffU);

    for (i = 0; i < sizeof(addresses) / sizeof(addresses[0]); i++) {
        assert(srecord_address_width(&addresses[i]) == widths[i]);
    }
    assert(strcmp(dos_filename(""), "") == 0);
    assert(strcmp(dos_filename("a.abs"), "a.abs") == 0);
    assert(strcmp(dos_filename("D:a.abs"), "a.abs") == 0);
    assert(strcmp(dos_filename("D:\\dir\\a.abs"), "a.abs") == 0);
    assert(strcmp(dos_filename("D:\\dir\\"), "") == 0);
    // The scan never reads path[0], so a leading backslash stays.
    assert(strcmp(dos_filename("\\a.abs"), "\\a.abs") == 0);
    assert(strcmp(dos_filename("dir/a.abs"), "dir/a.abs") == 0);
    return 0;
}
