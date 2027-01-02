// All four reports use RAM addresses. An end is the first excluded byte.
#include "sh4.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void map(FILE *out, const struct image *im)
{
    static const char *const kinds[] = {"unknown", "code",   "word", "long",
                                        "case.w",  "case.l", "fill"};
    static const char *const reasons[] = {"-",    "boundary", "save", "pointer",
                                          "jump", "call",     "entry"};

    fputs("# start     end         kind     function    evidence\n", out);
    for (uint32_t start = 0; start < im->size;) {
        const struct word *w = at(im, start);
        uint32_t end = start + 2;
        while (end < im->size && at(im, end)->kind == w->kind &&
               at(im, end)->owner == w->owner && !at(im, end)->reason) {
            end += 2;
        }
        if (end > im->size) {
            end = im->size;
        }
        fprintf(out, "0x%08x  0x%08x  %-7s  ", im->base + start, im->base + end,
                kinds[w->kind]);
        if (w->kind == UNKNOWN || w->kind == FILL) {
            fputs("-           -\n", out);
        } else {
            fprintf(out, "0x%08x  %s\n", im->base + w->owner,
                    reasons[w->reason]);
        }
        start = end;
    }
}

static void symbols(FILE *out, const struct image *im)
{
    for (uint32_t pc = 0; pc < im->size; pc += 2) {
        const struct word *w = at(im, pc);
        if (w->reason) {
            fprintf(out, "0x%08x  fun_%08x\n", im->base + pc, im->base + pc);
        } else if (w->kind == UNKNOWN && (w->marks & REFERENCED)) {
            fprintf(out, "0x%08x  dat_%08x\n", im->base + pc, im->base + pc);
        }
        if (w->kind == UNKNOWN && (w->marks & ODD_REFERENCE)) {
            fprintf(out, "0x%08x  dat_%08x\n", im->base + pc + 1,
                    im->base + pc + 1);
        }
    }
}

static void reference(FILE *out, uint32_t from, uint32_t to, const char *what)
{
    fprintf(out, "0x%08x  0x%08x  %s\n", from, to, what);
}

static void references(FILE *out, const struct image *im)
{
    fputs("# from      to          kind\n", out);
    for (uint32_t pc = 0; pc + 2 <= im->size; pc += 2) {
        uint32_t from = im->base + pc;
        const struct word *w = at(im, pc);
        if (w->kind != CODE) {
            uint32_t dest = data_pointer(im, pc);
            if (dest) {
                reference(out, from, dest, "pointer");
            }
            continue;
        }
        if (!(w->marks & REACHED)) {
            continue;
        }
        uint16_t op = half(im, pc);
        if (literal(op) || mova(op)) {
            reference(out, from, im->base + pool(im, pc),
                      mova(op)        ? "mova"
                      : op >> 12 == 9 ? "mov.w"
                                      : "mov.l");
        }
        enum flow flow = flow_of(op);
        if (flow == BRA || flow == BSR || flow == COND || flow == COND_SLOT) {
            reference(out, from, im->base + branch(pc, op),
                      flow == BSR ? "call" : "branch");
        }
        if (flow == BRAF || flow == BSRF || flow == JMP || flow == JSR) {
            bool call = flow == BSRF || flow == JSR;
            struct dispatch sw;
            uint32_t dest;
            if ((w->marks & SWITCH) && dispatch(im, pc, &sw)) {
                for (unsigned i = 0; i < sw.count; ++i) {
                    uint32_t pos = sw.table + sw.width * i;
                    reference(out, im->base + pos,
                              im->base + case_target(im, pc, pos, sw.width),
                              "case");
                }
            } else if ((w->marks & RESOLVED) && indirect(im, pc, &dest)) {
                reference(out, from, dest, call ? "call" : "jump");
            } else {
                fprintf(out, "0x%08x  R%-9u  %s\n", from, (op >> 8) & 15,
                        call ? "call" : "jump");
            }
        }
        uint32_t slot_targets[2];
        unsigned slot_count = slot_pools(im, pc, slot_targets);
        for (unsigned i = 0; i < slot_count; ++i) {
            uint16_t slot = half(im, pc + 2);
            reference(out, from + 2, slot_targets[i],
                      mova(slot)        ? "mova"
                      : slot >> 12 == 9 ? "mov.w"
                                        : "mov.l");
        }
    }
}

static bool program(const struct word *w)
{
    return w->kind != UNKNOWN || (w->marks & SPAN);
}

static void splits(FILE *out, const struct image *im)
{
    fputs("# source                 section  start       end\n", out);
    for (uint32_t start = 0; start < im->size;) {
        bool code = program(at(im, start));
        uint32_t end = start + 2;
        while (end < im->size && program(at(im, end)) == code &&
               !(at(im, end)->marks & SPLIT)) {
            end += 2;
        }
        if (end > im->size) {
            end = im->size;
        }
        if (code) {
            fprintf(out, "src/unit_%08x.c      P        ", im->base + start);
        } else {
            fputs("-                        ?        ", out);
        }
        fprintf(out, "0x%08x  0x%08x\n", im->base + start, im->base + end);
        start = end;
    }
}

bool report(const struct image *im, const char *directory)
{
    static const struct {
        char name[sizeof "symbols.txt"];
        void (*write)(FILE *, const struct image *);
    } files[] = {{"map.txt", map},
                 {"symbols.txt", symbols},
                 {"refs.txt", references},
                 {"splits.txt", splits}};
    if (!directory) {
        map(stdout, im);
        if (fflush(stdout) || ferror(stdout)) {
            perror("stdout");
            return false;
        }
        return true;
    }
    if (mkdir(directory, 0777)) {
        perror(directory);
        return false;
    }
    size_t size = strlen(directory) + 1 + sizeof files[0].name;
    char *path = malloc(size);
    unsigned i = 0;
    if (!path) {
        perror("kodachi");
        goto failed;
    }
    while (i < sizeof files / sizeof *files) {
        snprintf(path, size, "%s/%s", directory, files[i].name);
        FILE *out = fopen(path, "wx");
        if (!out) {
            perror(path);
            goto failed;
        }
        files[i++].write(out, im);
        bool error = ferror(out);
        if (fclose(out) || error) {
            perror(path);
            goto failed;
        }
    }
    free(path);
    return true;
failed:
    while (i) {
        snprintf(path, size, "%s/%s", directory, files[--i].name);
        remove(path);
    }
    free(path);
    rmdir(directory);
    return false;
}
