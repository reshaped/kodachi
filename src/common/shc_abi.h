// The Windows tools run on little-endian x86. Their C records use four-byte
// pointers and longs, signed char and MSVC's default /Zp8 packing. Native
// builds keep the host's pointer and long widths, so a record containing
// either can have different offsets and stride.
#ifndef SHC_ABI_H
#define SHC_ABI_H

// VC4 counts this include and each declaration below in every unit. Every
// program's ties were settled with that count. One more or one fewer can
// change any program's code.
#include "shc_release.h"
#if !defined(_MSC_VER)
#include <stddef.h>
#define SHC_OFFSETOF(type, member) offsetof(type, member)
#else
// VC4's <stddef.h> declares errno. The extra symbol can change which
// register the optimizer uses as the base of an indexed address.
#define SHC_OFFSETOF(type, member) ((unsigned int)&(((type *)0)->member))
#endif

#ifdef __cplusplus
extern "C" {
#endif

// With x86 __cdecl the caller removes the arguments from the stack.
#if defined(_MSC_VER)
#define SHC_CDECL __cdecl
#elif defined(__GNUC__) || defined(__clang__)
#if defined(__i386__) || defined(_M_IX86)
#define SHC_CDECL __attribute__((cdecl))
#else
#define SHC_CDECL
#endif
#else
#define SHC_CDECL
#endif

// GCC's -pedantic rejects a 1-byte bitfield type unless SHC_EXTENSION leads.
#if defined(__GNUC__) && !defined(__clang__)
#define SHC_EXTENSION __extension__
#else
#define SHC_EXTENSION
#endif

#define SHC_PTR_WIDTH 4

#if !defined(_MSC_VER) && defined(__cplusplus)
#define SHC_STATIC_ASSERT(cond, tag) static_assert(cond, #tag)
#elif !defined(_MSC_VER)
#define SHC_STATIC_ASSERT(cond, tag) _Static_assert(cond, #tag)
#else
// VC4 counts each assertion as a name. A failed test gives a negative size.
#define SHC_STATIC_ASSERT_3(cond, tag, line)                                   \
    typedef int shc_static_assert_##tag##_##line[(cond) ? 1 : -1]
#define SHC_STATIC_ASSERT_2(cond, tag, line)                                   \
    SHC_STATIC_ASSERT_3(cond, tag, line)
#define SHC_STATIC_ASSERT(cond, tag) SHC_STATIC_ASSERT_2(cond, tag, __LINE__)
#endif
#define SHC_STATIC_ASSERT_SIZEOF(type, expected)                               \
    SHC_STATIC_ASSERT(sizeof(type) == (expected), size_check)
#define SHC_STATIC_ASSERT_OFFSETOF(type, member, expected)                     \
    SHC_STATIC_ASSERT(SHC_OFFSETOF(type, member) == (expected), offset_check)

// One assertion checks both sizes, since a second would add a name.
SHC_STATIC_ASSERT(sizeof(char) == 1 && sizeof(short) == 2,
                  abi_sizeof_char_short);
SHC_STATIC_ASSERT(sizeof(int) == 4, abi_sizeof_int);
#ifdef _MSC_VER // A host's plain char may be unsigned.
SHC_STATIC_ASSERT((char)0xffU < 0, abi_char_is_signed);
#endif
#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(long) == 4, abi_sizeof_long_x86);
SHC_STATIC_ASSERT(sizeof(void *) == SHC_PTR_WIDTH, abi_sizeof_pointer_x86);
#endif

typedef enum shc_abi_enum_probe {
    SHC_ABI_ENUM_PROBE_LO = 0,
    SHC_ABI_ENUM_PROBE_HI = 1
} shc_abi_enum_probe;
SHC_STATIC_ASSERT(sizeof(shc_abi_enum_probe) == sizeof(int), abi_sizeof_enum);

struct shc_abi_pack_probe_a {
    char a;
    int b;
}; // With /Zp8 the int starts at offset 4.
struct shc_abi_pack_probe_b {
    short a;
    double b;
}; // /Zp8 starts the double at offset 8, and a four-byte limit at 4.
SHC_STATIC_ASSERT(sizeof(struct shc_abi_pack_probe_a) == 8, abi_default_pack_a);
SHC_STATIC_ASSERT(sizeof(struct shc_abi_pack_probe_b) == 16,
                  abi_default_pack_b);

// shc_abi_probe.c defines the next two functions, and no matching build calls
// them. Their prototypes stay, since VC4 counts each as a name.

// Return a mask with a bit set for each property that the running process
// shares with the Windows tools. For the tools' Win32 ABI, all seven bits
// are set. A 64-bit process clears bit 1.
//
//   0  plain char is signed
//   1  pointers occupy four bytes
//   2  int occupies four bytes
//   3  short occupies two bytes
//   4  the probe enum occupies four bytes
//   5  both probe records have their /Zp8 sizes
//   6  the least significant byte comes first
unsigned int SHC_CDECL shc_abi_fingerprint(void);

// Return SHC_ABI_IDENTIFIER, which names the Windows ABI even in a native
// build.
#define SHC_ABI_IDENTIFIER "x86-win32-msvc40/cdecl/zp8/Joff/le-32bit"
const char *SHC_CDECL shc_abi_identifier(void);

#ifdef __cplusplus
}
#endif

#endif // SHC_ABI_H
