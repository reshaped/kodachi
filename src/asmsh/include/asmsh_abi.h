// Every assembler header starts from this one. It includes the toolchain's
// shared checks for the original ABI. It also sets the sizes of the buffers
// for a path and for an option's text.
#ifndef ASMSH_ABI_H
#define ASMSH_ABI_H

#include "shc_abi.h"

// ASMSH_RECORD_SIZE(type, size) checks that sizeof(type) is size bytes.
// The sizes assume the original program's 4-byte pointers. A native build
// skips this check.
//
// The check's typedef takes its name from the type. SHC_STATIC_ASSERT_SIZEOF
// names its typedef by its line number instead. Checks at the same line of
// two headers would then share a name. VC4.0's code moves with the number of
// names it has read.
#if !defined(_MSC_VER)
#define ASMSH_RECORD_SIZE(type, size) struct asmsh_record_size_unchecked
#else
#define ASMSH_RECORD_SIZE(type, size)                                          \
    typedef int type##_size_check[sizeof(type) == (size) ? 1 : -1]
#endif

// The size of the originals' buffers for a file's path.
#define PATH_NAME_BYTES 130

// The size of a buffer that has bytes of them in the originals, and that
// scan_option_arg can write past, by two at most. In the originals those land
// in what follows the buffer, and the native build adds room for them.
#if defined(_MSC_VER)
#define OPTION_ROOM(bytes) (bytes)
#else
#define OPTION_ROOM(bytes) ((bytes) + 2)
#endif

// R10 builds every source at /Od. The sources keep these spellings where a
// plainer one changes the code VC4.0 builds for R10:
// - an else after a return, a break or a goto, for the jump past the else;
// - a for (;;) that tests its end in an if;
// - a for that does its work in its step;
// - a store that nothing reads;
// - a local that only copies another, or holds a value for one use.

// UNUSED_LOCAL(declaration) declares a local that no code reads or writes.
// It accounts for stack space in the originals' frames built at /Od: all of
// R10's, and R26's number/float.c. VC4.0 at /Od keeps such a local and places
// it by name. The native build leaves it out.
#if SHC_VC4
#define UNUSED_LOCAL(declaration) declaration
#else
#define UNUSED_LOCAL(declaration) struct asmsh_unused_local
#endif

// The tag a names line declares for a release it gives no names. Declared
// here, the tag is known to every such line below this header, so the line
// adds nothing to what VC4.0 counts. A "top" line stands above it, and
// declares the tag ahead of shc_abi.h's names.
struct shc_no_names;

#endif // ASMSH_ABI_H
