// Mangle and demangle the names in corpus/, the tables that the originals' own
// output confirmed.
#include "lnk_demangle.h"

#include <stdio.h>
#include <string.h>

struct mangle_case {
    const char *name;
    const char *mangled; // NULL when the name doesn't parse.
};

static const struct mangle_case s_mangled[] = {
#include "corpus/mangle.inc"
};

struct demangle_case {
    const char *mangled;
    const char *name; // The same text when mangled doesn't demangle.
};

static const struct demangle_case s_demangled[] = {
#include "corpus/demangle.inc"
};

// A name that doesn't parse can leave a token behind for the next call. After
// first, tries - 1 more tries at Game::start(int) fail, and the next gives
// mangled.
struct lookahead_case {
    const char *first;
    int tries;
    const char *mangled;
    const char *name;
};

static const struct lookahead_case s_lookahead[] = {
#include "corpus/lookahead.inc"
};

#define COUNT(table) ((int)(sizeof(table) / sizeof((table)[0])))

static int s_failed;

static void check_mangled(const char *name, const char *expected)
{
    char output[2048];
    int failed;

    failed = mangle_name(name, output) != 0;
    if (failed != (expected == NULL) ||
        (!failed && strcmp(output, expected) != 0)) {
        printf("%s gives %s, not %s\n", name, failed ? "nothing" : output,
               expected ? expected : "nothing");
        s_failed = 1;
    }
}

static void check_demangled(const char *mangled, const char *expected)
{
    const char *result;

    if (demangle_symbol(mangled, &result) != 0) {
        result = mangled;
    }
    if (strcmp(result, expected) != 0) {
        printf("%s gives %s, not %s\n", mangled, result, expected);
        s_failed = 1;
    }
}

// Use up what a rejected name left behind.
static void drain_tokens(void)
{
    char output[2048];

    while (mangle_name("drained", output) != 0) {
    }
}

int main(void)
{
    int i, k;

    init_demangle_buffers();
    for (i = 0; i < COUNT(s_mangled); i++) {
        check_mangled(s_mangled[i].name, s_mangled[i].mangled);
        drain_tokens();
    }
    for (i = 0; i < COUNT(s_demangled); i++) {
        check_demangled(s_demangled[i].mangled, s_demangled[i].name);
    }
    for (i = 0; i < COUNT(s_lookahead); i++) {
        check_mangled(s_lookahead[i].first, NULL);
        for (k = 1; k < s_lookahead[i].tries; k++) {
            check_mangled("Game::start(int)", NULL);
        }
        check_mangled("Game::start(int)", s_lookahead[i].mangled);
        check_demangled(s_lookahead[i].mangled, s_lookahead[i].name);
    }
    return s_failed ? 1 : 0;
}
