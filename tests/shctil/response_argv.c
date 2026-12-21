// Exercise ownership and error handling of the SHCTIL response-file reader.
#include "shctil_io.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

char g_str_mode_r[] = "r";
static shc_file stream;
#if SHC_RELEASE >= 5101
#define TEST_PART                                                              \
    "0123456789012345678901234567890123456789012345678901234567890123"
#define TEST_ARG TEST_PART TEST_PART TEST_PART TEST_PART ".cmn"
#elif SHC_RELEASE >= 5031
#define TEST_ARG                                                               \
    "0123456789012345678901234567890123456789012345678901234567890123456789"   \
    "0123456789012345678901234567890123456789012345678901234567890123456789"   \
    ".cmn"
#else
#define TEST_ARG "sample.cmn"
#endif
static const char *lines[] = {"2\n", "shctil\n", TEST_ARG "\n"};
static int opened, closed, line, allocations, live, fail_at;
#if SHC_RELEASE >= 5031
static int reading_count;
#endif

shc_file *SHC_CDECL stock_fopen(const char *path, const char *mode)
{
    assert(strcmp(mode, "r") == 0);
    if (strcmp(path, "missing") == 0) {
        return 0;
    }
    opened++;
#if SHC_RELEASE >= 5031
    reading_count = 1;
#endif
    line = strcmp(path, "empty") == 0 ? 3 : 0;
    return &stream;
}

int SHC_CDECL stock_fclose(shc_file *fp)
{
    assert(fp == &stream && opened > closed);
    closed++;
    return 0;
}

char *SHC_CDECL stock_fgets(char *buf, int size, shc_file *fp)
{
    assert(fp == &stream && opened > closed);
#if SHC_RELEASE >= 5108
    assert(size == (reading_count ? 251 : 4098));
#elif SHC_RELEASE >= 5101
    assert(size == (reading_count ? 251 : 4096));
#elif SHC_RELEASE >= 5031
    assert(size == (reading_count ? 128 : 256));
#else
    assert(size == 128);
#endif
#if SHC_RELEASE >= 5031
    reading_count = 0;
#endif
    return line < 3 ? strcpy(buf, lines[line++]) : 0;
}

int SHC_CDECL stock_atoi(const char *str)
{
    return atoi(str);
}

void *SHC_CDECL stock_malloc(int size)
{
    if (++allocations == fail_at) {
        return 0;
    }
    live++;
    return malloc((size_t)size);
}

void SHC_CDECL stock_free(void *address)
{
    assert(address != 0 && live > 0);
    live--;
    free(address);
}

int main(void)
{
    char *input[] = {"shctil", "missing", 0};
    char **argv = input;
    int argc = 2;

    assert(read_response_argv_file(&argv, &argc) == SHC_MSG_OPEN_FAILED);
    assert(!opened && !closed && !live);
    input[1] = "empty";
    assert(read_response_argv_file(&argv, &argc) == SHC_MSG_READ_FAILED);
    assert(opened == 1 && closed == 1 && !live);
    input[1] = "args.til";
    for (fail_at = 1; fail_at <= 3; fail_at++) {
        allocations = 0;
        assert(read_response_argv_file(&argv, &argc) ==
               SHC_MSG_MEMORY_OVERFLOW);
        assert(argv == input && argc == 2 && !live && opened == closed);
    }

    fail_at = 0;
    assert(read_response_argv_file(&argv, &argc) == 0);
    assert(opened == 5 && closed == 5 && live == 3);
    assert(argc == 2 && argv != input && argv[2] == 0);
    assert(strcmp(argv[0], "shctil") == 0 && strcmp(argv[1], TEST_ARG) == 0);
    stock_free(argv[1]);
    stock_free(argv[0]);
    stock_free(argv);
    assert(!live);
    return 0;
}
