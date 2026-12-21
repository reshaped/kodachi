// Check SHCTIL's demangler and the readers it calls, before R31 and from R31
// on.
#include "shctil_demangle.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *SHC_CDECL stock_malloc(int n)
{
    return malloc((size_t)n);
}
void SHC_CDECL stock_free(void *p)
{
    free(p);
}
char *SHC_CDECL stock_strncpy(char *dst, const char *src, shc_size_t n)
{
    return strncpy(dst, src, n);
}
int SHC_CDECL stock_sprintf(char *dst, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start(ap, fmt);
    n = vsprintf(dst, fmt, ap);
    va_end(ap);
    return n;
}

static int s_failed;

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            printf("demangle.c:%d: %s\n", __LINE__, #cond);                    \
            s_failed++;                                                        \
        }                                                                      \
    } while (0)

// A name as demangle_cpp_symbol takes it, with its C++ before R31 and from
// R31 on. A null is a name that fails.
typedef struct example {
    const char *mangled;
    const char *before_r31;
    const char *from_r31;
} example;

#define BOTH(text) text, text

static const example s_examples[] = {
    // A name, its class and its form.
    {"__f__Fi", BOTH("f(int)")},
    {"__f__FiPc", BOTH("f(int,char*)")},
    {"__f__1AFi", BOTH("A::f(int)")},
    {"__f__Q2__1A1BFi", BOTH("A::B::f(int)")},
    {"__x__1A", BOTH("A::x")},
    {"__x__Q2__1A1B", BOTH("A::B::x")},
    {"__f__CFi", BOTH("f(int)const")},
    {"__f__1ACVFv", BOTH("A::f(void)const volatile")},
    // Constructors, destructors, operators and conversions. Outside a class
    // "__ct" is a name like any other, written without its first byte.
    {"___ct__1AFv", BOTH("A::A(void)")},
    {"___dt__1AFv", BOTH("A::~A(void)")},
    {"___pl__1AFi", BOTH("A::operator+(int)")},
    {"___opi__1AFv", BOTH("A::operator int(void)")},
    {"___ct__Fv", BOTH("_ct(void)")},
    // Types.
    {"__f__FUi", BOTH("f(unsigned int)")},
    {"__f__FPCc", BOTH("f(const char*)")},
    {"__f__FRi", BOTH("f(int&)")},
    {"__f__FRC3Foo", BOTH("f(const Foo&)")},
    {"__f__Fm3Bar", BOTH("f(enum Bar)")},
    {"__f__Fe", BOTH("f(...)")},
    {"__f__FQ2__1A1B", BOTH("f(A::B)")},
    {"__f__FA10_A20_i", BOTH("f(int[10][20])")},
    {"__f__FPA10_i", BOTH("f(int(*)[10])")},
    // Function types. One that returns a function type loses that type's
    // return type and a ")".
    {"__f__FPFi_v", BOTH("f(void(*)(int))")},
    {"__f__FPFi_PFv_v", BOTH("f(void(*)(int,(*)(void)))")},
    // Member pointers, and the space before the class.
    {"__f__FM3Fooi", BOTH("f(int Foo::*)")},
    {"__f__FM3FooPi", "f(int*Foo::*)", "f(int* Foo::*)"},
    {"__f__FMQ2__1A1BPiPi", "f(int*A::B::*,int *)", "f(int* A::B::*,int *)"},
    {"__f__FiM3FooT1", BOTH("f(int,intFoo::*)")},
    {"__f__FM3FooiPi", BOTH("f(int Foo::*,int *)")},
    // Back-references. Before R31 one is not itself an argument, so the T2
    // names the char. Inside a function type, T1 names that type's first
    // argument.
    {"__f__FiT1", BOTH("f(int,int)")},
    {"__f__FiPT1cT2", "f(int,int*,char,char)", "f(int,int*,char,int*)"},
    {"__f__FiPFcT1_icT2",
     BOTH("f(int,int(*)(char,char),char,int(*)(char,char))")},
    {"__f__FPFi_T1", BOTH(0)},
    {"__f__FiT9_1", BOTH(0)},
    // What R31 adds: a name that ends in '_', bool, and a list that a '_'
    // and digits end.
    {"__a___Fv", 0, "a_(void)"},
    {"__f__Fb", 0, "f(bool)"},
    {"__f__Fi_42", 0, "f(int)"}};

static void check_examples(void)
{
    char mangled[SHCTIL_DM_NAME_SIZE];
    const char *want;
    char *result;
    unsigned int i;
    short rc;

    for (i = 0; i < sizeof(s_examples) / sizeof(s_examples[0]); i++) {
#if SHC_RELEASE >= 5031
        want = s_examples[i].from_r31;
#else
        want = s_examples[i].before_r31;
#endif
        strcpy(mangled, s_examples[i].mangled);
        result = 0;
        rc = demangle_cpp_symbol(mangled, &result);
        if (want == 0 ? (rc != -1 || result != 0)
                      : (rc != 0 || strcmp(result, want) != 0)) {
            printf("%s: %d, %s\n", s_examples[i].mangled, rc,
                   result != 0 ? result : "no text");
            s_failed++;
        }
    }
}

static void check_readers(void)
{
    const unsigned char name[] = "Q2__1A1B";
    const unsigned char backref[] = "T12";
    char buf[32];
    char last[32];
    int n;

    CHECK(scan_qualified_name_raw(name, buf, &n) == 0);
    CHECK(n == 8 && strcmp(buf, "Q2__1A1B") == 0);
    CHECK(format_qualified_name(name, buf, &n) == 0);
    CHECK(n == 8 && strcmp(buf, "A::B") == 0);
    CHECK(demangle_class_prefix(name, buf, last) == 0);
    CHECK(strcmp(buf, "A::B::") == 0 && strcmp(last, "B") == 0);
    g_arg_types[0].kind = SHCTIL_DM_SLOT_FILLED;
    g_arg_types[0].text = "int";
#if SHC_RELEASE >= 5031
    CHECK(scan_backref_token(backref, buf, &n) == 0);
    CHECK(n == 2 && strcmp(buf, "T1") == 0);
    CHECK(resolve_arg_backref(backref, buf, &n) == 0);
    CHECK(n == 2 && strcmp(buf, "int") == 0);
#else
    CHECK(scan_backref_token(backref, buf, &n) == 0);
    CHECK(n == 3 && strcmp(buf, "T12") == 0);
    CHECK(resolve_arg_backref(backref, buf, &n) == -1);
#endif
    g_arg_types[0].kind = 0;
    g_arg_types[0].text = 0;
}

#if SHC_RELEASE >= 5031
// From R31 on, a number of more than SHCTIL_DM_MAX_DIGITS digits fails, and
// the name is cut at a '_' that ends its arguments, even where the rest then
// fails.
static void check_r31_limits(void)
{
    const unsigned char too_long[] = "Q00000000000000000001__1A";
    char args[] = "i_1024";
    char cut[] = "__f__Fi_42";
    char cut_failed[] = "__f__FiT9_1";
    char buf[32];
    char last[32];
    char *result;
    int n;

    CHECK(demangle_class_prefix(too_long, buf, last) == -1);
    CHECK(scan_qualified_name_raw(too_long, buf, &n) == -1);
    CHECK(format_qualified_name(too_long, buf, &n) == -1);
    CHECK(scan_length_prefixed_ident(too_long + 1, buf, &n) == -1);
    CHECK(extract_length_prefixed_ident(too_long + 1, buf, &n) == -1);
    CHECK(ensure_demangle_buf(SHCTIL_DM_BUF_TYPES) != -1);
    CHECK(demangle_function_args(args, SHCTIL_DM_BUF_TYPES) == 0);
    CHECK(strcmp(args, "i") == 0 && strcmp(args + 2, "1024") == 0);
    CHECK(demangle_cpp_symbol(cut, &result) == 0);
    CHECK(strcmp(cut, "__f__Fi") == 0);
    CHECK(demangle_cpp_symbol(cut_failed, &result) == -1);
    CHECK(strcmp(cut_failed, "__f__FiT9") == 0);
    // The T9 failed in demangle_type_list, which leaves pools 1 and 2 to its
    // caller.
    free_demangle_pools();
}
#endif

int main(void)
{
    init_demangler();
    check_examples();
    check_readers();
#if SHC_RELEASE >= 5031
    check_r31_limits();
#endif
    cleanup_demangler();
    return s_failed != 0;
}
