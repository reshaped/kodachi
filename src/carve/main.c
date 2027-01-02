// Load one raw program. Its first byte need not be an instruction.
#include "carve.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOAD_ADDRESS 0x8c010000U
#define SH2_LOAD_ADDRESS 0x06004000U

static void usage(FILE *out)
{
    fputs("Usage: kodachi carve [--sh2] [--base HEX] [--entry HEX]... [-o DIR] "
          "IMAGE\n"
          "\n"
          "Find likely code and literal pools in a little-endian Dreamcast\n"
          "SH-4 or big-endian SH-2 image.\n"
          "Use an unpacked program, such as 1ST_READ.BIN or 0.BIN.\n"
          "\n"
          "  --sh2        Decode big-endian SH-2 instead of little-endian "
          "SH-4\n"
          "  --base HEX   Load address (default 8c010000, or 06004000 with "
          "--sh2)\n"
          "  --entry HEX  Trace code from a known function address\n"
          "  -o DIR       Write the map, symbols, references and splits to a "
          "new directory\n"
          "\n"
          "Without -o, print the map on standard output. End addresses are "
          "exclusive.\n",
          out);
}

static bool address(const char *s, uint32_t *out)
{
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    if (!*s || s[strspn(s, "0123456789abcdefABCDEF")]) {
        return false;
    }
    errno = 0;
    unsigned long value = strtoul(s, NULL, 16);
    if (errno || value > UINT32_MAX || (value & 1)) {
        return false;
    }
    *out = (uint32_t)value;
    return true;
}

static bool load(struct image *im, const char *path)
{
    FILE *input = fopen(path, "rb");
    if (!input) {
        perror(path);
        return false;
    }
    long size = fseek(input, 0, SEEK_END) ? -1 : ftell(input);
    if (size < 0 || fseek(input, 0, SEEK_SET)) {
        perror(path);
        fclose(input);
        return false;
    }
    if (!size || size > MAX_IMAGE ||
        (unsigned long)size > UINT32_MAX - im->base) {
        fprintf(stderr,
                "%s: expected 1 to 33554432 bytes with a 32-bit end address\n",
                path);
        fclose(input);
        return false;
    }
    uint8_t *bytes = malloc((size_t)size);
    if (!bytes) {
        perror(path);
        fclose(input);
        return false;
    }
    size_t read = fread(bytes, 1, (size_t)size, input);
    if (fclose(input) || read != (size_t)size) {
        fprintf(stderr, "%s: couldn't read the whole image\n", path);
        free(bytes);
        return false;
    }
    im->size = (uint32_t)size;
    im->bytes = bytes;
    return true;
}

static int run(int argc, char **argv, uint32_t *entries)
{
    struct image im = {.base = LOAD_ADDRESS};
    const char *image = NULL;
    const char *directory = NULL;
    bool have_base = false;
    int count = 0;
    if (argc == 2 && !strcmp(argv[1], "--help")) {
        usage(stdout);
        return 0;
    }
    if (argc < 3 || strcmp(argv[1], "carve")) {
        usage(stderr);
        return 2;
    }
    for (int i = 2; i < argc; i++) {
        const char *arg = argv[i];
        if (!strcmp(arg, "--help")) {
            usage(stdout);
            return 0;
        }
        if (!strcmp(arg, "--sh2")) {
            im.sh2 = true;
        } else if (!strcmp(arg, "--base") || !strcmp(arg, "--entry")) {
            uint32_t value;
            if (++i == argc || !address(argv[i], &value)) {
                fprintf(
                    stderr,
                    "kodachi: %s needs an even 32-bit hexadecimal address\n",
                    arg);
                return 2;
            }
            if (!strcmp(arg, "--base")) {
                im.base = value;
                have_base = true;
            } else {
                entries[count++] = value;
            }
        } else if (!strcmp(arg, "-o") && !directory && i + 1 < argc) {
            directory = argv[++i];
        } else if (!image && arg[0] != '-') {
            image = arg;
        } else {
            usage(stderr);
            return 2;
        }
    }
    if (!have_base && im.sh2) {
        im.base = SH2_LOAD_ADDRESS;
    }
    if (!image) {
        usage(stderr);
        return 2;
    }
    if (!load(&im, image)) {
        return 1;
    }
    int status = 1;
    im.words = calloc((im.size + 1) / 2, sizeof *im.words);
    if (!im.words) {
        perror("kodachi");
        goto done;
    }
    for (int i = 0; i < count; ++i) {
        if (!anchor(&im, entries[i])) {
            fprintf(stderr,
                    "kodachi: invalid entry at 0x%08x (invalid or missing "
                    "instruction or delay slot)\n",
                    entries[i]);
            status = 2;
            goto done;
        }
    }
    if (!carve(&im)) {
        perror("kodachi");
    } else if (report(&im, directory)) {
        status = 0;
    }
done:
    free(im.words);
    free((void *)im.bytes);
    return status;
}

int main(int argc, char **argv)
{
    uint32_t *entries = calloc((size_t)argc, sizeof *entries);
    if (!entries) {
        perror("kodachi");
        return 1;
    }
    int status = run(argc, argv, entries);
    free(entries);
    return status;
}
