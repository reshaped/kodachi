// Test how the driver reads text lines, names and opens temporary
// files, and reports messages. Stubs stand in for the CRT. The stub for
// fread aborts. Those for the other file calls, getenv and sprintf assert
// their arguments.
#define _POSIX_C_SOURCE 200809L
#include "shc_types.h"
#include <assert.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>

char *get_env_dir(const char *, int *);
char *make_temp_name(const char *);
shc_file *open_temp_file(void);
short report_cmn_message(const char *, int, int, const char *);
void report_message_file_error_and_exit(int);

shc_cmn_info *g_cmn_info;
shc_file g_stdout_file;
shc_temp_slot g_temp_files[SHC_TEMP_FILE_SLOTS];
int g_temp_file_count, g_temp_pid_digits, g_temp_pid, g_temp_seq;
char *g_cur_temp_path, *g_temp_name_buf;
// The longest directory get_env_dir returns, counting its backslash. It is
// written out, not taken from SHC_ENV_DIR_LIMIT, so that a change to that
// limit fails here.
#if SHC_RELEASE >= 5101
#define ENV_DIR_LIMIT 227
#else
#define ENV_DIR_LIMIT 111
#endif
char g_env_dir_buf[ENV_DIR_LIMIT + 1], g_fatal_code_buf[16];
char g_tmp_path_buf[SHC_DRIVER_TEMP_SIZE];
char g_mode_wbp[] = "wb+", g_ext_tmp[] = ".tmp", g_env_tmp_name[] = "SHC_TMP";
char g_fmt_tmp_name[] = "%s%d.%d", g_fmt_tmp_id[] = "%s%d%s.%d";
char g_str_mode_ab[] = "ab", g_fmt_pct_d[] = "%d";
char g_str_nl_indent[] = "\n  ",
     g_str_line0_sep[] = "(0) : ", g_str_space_dbx[] = " ";
char *g_fatal_internal_msg = "internal";
char *g_fatal_msg_table[1000];

static char directory[ENV_DIR_LIMIT + 2] = "T";
static shc_file temp, msg;
static unsigned char wire[320];
static size_t used, allocated;
static int removed, closed, exit_status;
static jmp_buf exiting;

#if SHC_RELEASE == 5031
// R31 sizes the name buffer with tmpnam and uses only the PID and sequence.
static const char temp_path[] = "T\\319.1.tmp";
char *stock_tmpnam(char *buf)
{
    assert(!buf);
    return "stub.tmp";
}
#else
static const char temp_path[] = "T\\319unit.1.tmp";
#endif

void *stock_malloc(int n)
{
    allocated = (size_t)n;
    return malloc(allocated);
}
void stock_free(void *p)
{
    free(p);
}
int stock_getpid(void)
{
    return 319;
}

char *stock_getenv(const char *name)
{
    assert(!strcmp(name, "SHC_TMP"));
    return directory;
}

int stock_sprintf(char *out, const char *format, ...)
{
    int n;
    size_t capacity =
        out == g_fatal_code_buf ? sizeof(g_fatal_code_buf) : allocated;
    va_list ap;
    va_start(ap, format);
    n = vsnprintf(out, capacity, format, ap);
    assert(n >= 0 && (size_t)n < capacity);
    va_end(ap);
    return n;
}

shc_file *stock_fopen(const char *path, const char *mode)
{
    if (!strcmp(mode, "wb+")) {
        assert(!strcmp(path, temp_path));
        return &temp;
    }
    assert(!strcmp(path, "unit.msg") && !strcmp(mode, "ab"));
    return &msg;
}

int stock_fclose(shc_file *fp)
{
    assert(fp == &temp || fp == &msg);
    if (fp == &temp) {
        closed++;
    }
    return 0;
}

int stock_remove(const char *s)
{
    assert(closed == 1 && !strcmp(s, temp_path));
    removed++;
    return 0;
}

int stock_fwrite(const void *buf, int size, int count, shc_file *fp)
{
    assert(fp == &msg && count == 1 && used + (size_t)size <= sizeof(wire));
    memcpy(wire + used, buf, (size_t)size);
    used += (size_t)size;
    return 1;
}

int stock_fputs(const char *s, shc_file *fp)
{
    assert(fp == &g_stdout_file && s);
    return 0;
}

void stock_exit(int status)
{
    exit_status = status;
    longjmp(exiting, 1);
}

int stock_fread(void *buf, int size, int count, shc_file *fp)
{
    (void)buf;
    (void)size;
    (void)count;
    (void)fp;
    abort();
}
static const char *line_input;

char *stock_fgets(char *buf, int size, shc_file *fp)
{
    assert(fp == &temp);
    if (!line_input) {
        return 0;
    }
    assert(strlen(line_input) < (size_t)size);
    return strcpy(buf, line_input);
}

int read_text_line(char *buf, int max_len, shc_file *fp);

static void check_lines(void)
{
    char line[16];

    temp.flag = 0;
    line_input = "abc";
    assert(read_text_line(line, 16, &temp) == -2);
    temp.flag = SHC_IOEOF;
    assert(read_text_line(line, 16, &temp) == 4 && !strcmp(line, "abc\n"));
    line_input = "a\r\n";
#if SHC_RELEASE >= 5103
    assert(read_text_line(line, 16, &temp) == 2 && !strcmp(line, "a\n"));
    line_input = "a\032";
    assert(read_text_line(line, 16, &temp) == 2 && !strcmp(line, "a\n"));
    line_input = "\032";
    assert(read_text_line(line, 16, &temp) == 0 && !line[0]);
#else
    assert(read_text_line(line, 16, &temp) == 3 && !strcmp(line, "a\r\n"));
    line_input = "a\032";
    assert(read_text_line(line, 16, &temp) == 3 && !strcmp(line, "a\032\n"));
#endif
    line_input = 0;
    assert(read_text_line(line, 16, &temp) == 0);
    temp.flag = 0;
    assert(read_text_line(line, 16, &temp) == -1);
}

static void check_directory(void)
{
    int ok;
    memset(directory, 'x', ENV_DIR_LIMIT + 1);
    assert(get_env_dir("SHC_TMP", &ok) == 0 && !ok);
    directory[ENV_DIR_LIMIT] = '\0';
    assert(get_env_dir("SHC_TMP", &ok) == 0 && ok);
    directory[ENV_DIR_LIMIT - 1] = '\\';
    assert(get_env_dir("SHC_TMP", &ok) && ok &&
           !strcmp(g_env_dir_buf, directory));
    directory[ENV_DIR_LIMIT - 1] = '\0';
    assert(get_env_dir("SHC_TMP", &ok) && ok &&
           strlen(g_env_dir_buf) == ENV_DIR_LIMIT);
    strcpy(directory, "T");
}

int main(void)
{
    static shc_cmn_info info;
    static shc_cmn_file_tag file;
    static const unsigned char expected[] = {0xd1, 7, 0x34, 0x12, 0,   0, 0,
                                             0,    5, 0,    2,    'x', 0};
    char text[260];
    char *path;

    check_lines();
    check_directory();
    path = make_temp_name(0);
    assert(!strcmp(path, "T\\319.0"));
    free(path);
    report_cmn_message(0, 0, 2001, 0);
    assert(used == 0);
    g_cmn_info = &info;
    info.src_file = "a.c";
    info.msg_path = "unit.msg";
#if SHC_RELEASE >= 5032
    info.temp_id = "unit";
#endif
    file.name = "a.c";
    file.tag = 5;
    info.file_tags = &file;
    assert(open_temp_file() == &temp);
    assert(g_temp_file_count == 1 && !g_cur_temp_path);
    report_cmn_message("a.c", 0x1234, 2001, "x");
    assert(used == sizeof(expected) && !memcmp(wire, expected, used));
    assert(info.err_count == 1);
    used = 0;
    report_cmn_message(0, 1, 100, 0);
    assert(!used && !info.info_count);
    info.message_all = 1;
    report_cmn_message("unknown", 1, 100, 0);
    assert(used == 11 && !wire[8] && !wire[10] && info.info_count == 1);
    used = 0;
    memset(text, 'z', sizeof(text) - 1);
    text[sizeof(text) - 1] = 0;
    // A record holds at most 255 bytes of text. This text of 259 bytes is
    // cut to 255, without its NUL, after the record's first 11 bytes.
    report_cmn_message(0, 1, 5000, text);
    assert(used == 266 && wire[10] == 255 && wire[265] == 'z' &&
           info.warn_count == 1);
    if (!setjmp(exiting)) {
        report_message_file_error_and_exit(4000);
        abort();
    }
    // 4000 ends the run as a stage would, with SHC_STAGE_STATUS_INTERNAL and
    // SHC_STAGE_MESSAGE_PRINTED, which SHC_STAGE_EXIT_CODE makes
    // (5 | 0x10) * 2 + 1.
    assert(exit_status == 43 && removed == 1 && closed == 1);
    assert(!g_temp_file_count && !g_temp_files[0].fp);
    return 0;
}
