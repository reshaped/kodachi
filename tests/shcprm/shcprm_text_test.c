// The SHCPRM bridge supplies main. Its character and line readers share
// the public FILE flags but report positions in the original byte stream.
#define _XOPEN_SOURCE 600
#include "shcprm_crt.h"
#include "shcprm_driver.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// SHCPRM copies both day bytes into the .cmn timestamp.
static void check_timestamp(void)
{
    long ninth = 913204800L, tenth = 913291200L;

    assert(setenv("TZ", "UTC0", 1) == 0);
    tzset();
    assert(!strcmp(stock_ctime(&ninth), "Wed Dec 09 12:00:00 1998\n"));
    assert(!strcmp(stock_ctime(&tenth), "Thu Dec 10 12:00:00 1998\n"));
}

void SHC_CDECL shcprm_main(int argc, char **argv)
{
    static const char input[] = "A\r\nB\r\032\377\r";
    char name[] = "shcprm-text-XXXXXX";
    char buf[4];
    FILE *out;
    shc_file *text;
    shc_file *binary;
    int fd;

    (void)argc;
    (void)argv;
    check_timestamp();
    fd = mkstemp(name);
    assert(fd >= 0);
    out = fdopen(fd, "wb");
    assert(out && fwrite(input, 1, sizeof input - 1, out) == sizeof input - 1);
    assert(fclose(out) == 0);
    text = stock_fopen(name, "r");
    binary = stock_fopen(name, "rb");
    assert(text && binary && remove(name) == 0);

    assert(!stock_fgets(buf, 0, text));
    assert(stock_fgets(buf, 1, text) == buf && !buf[0] &&
           stock_ftell(text) == 0);

    // CRLF occupies one byte of the buffer. A CR before Ctrl-Z also
    // fills the last slot, but leaves Ctrl-Z for the next call.
    assert(stock_fgets(buf, 3, text) == buf && !strcmp(buf, "A\n"));
    assert(stock_ftell(text) == 3 && !text->flag);
    assert(stock_fgets(buf, 3, text) == buf && !strcmp(buf, "B\r"));
    assert(stock_ftell(text) == 5 && !text->flag);
    assert(stock_filbuf(text) == EOF && text->flag == SHC_IOEOF);
    assert(!stock_fgets(buf, sizeof buf, text) && stock_ftell(text) == 6);

    // A seek clears DOS EOF. Byte 0xff still fits in the int result.
    // Looking past the final CR sets physical EOF while returning CR.
    assert(!stock_fseek(text, 0L, SEEK_CUR) && !text->flag);
    assert(stock_filbuf(text) == 255);
    assert(stock_fgets(buf, 2, text) == buf && !strcmp(buf, "\r"));
    assert(text->flag == SHC_IOEOF);
    stock_rewind(text);
    assert(!text->flag && stock_ftell(text) == 0);
    assert(stock_fgets(buf, sizeof buf, text) == buf && !strcmp(buf, "A\n"));
    assert(stock_fgets(buf, sizeof buf, text) == buf && !strcmp(buf, "B\r"));
    assert(text->flag == SHC_IOEOF && stock_filbuf(text) == EOF);

    assert(stock_fgets(buf, sizeof buf, binary) == buf &&
           !strcmp(buf, "A\r\n"));
    assert(stock_fgets(buf, sizeof buf, binary) == buf &&
           !strcmp(buf, "B\r\032"));
    assert(!binary->flag && stock_filbuf(binary) == 255);
    assert(!stock_fclose(binary) && !stock_fclose(text));
}
