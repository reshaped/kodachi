// What every header of the linker starts from: the checks of the original
// program's ABI that all of this toolchain's programs share, and the check
// of one record's size.
#ifndef LNK_ABI_H
#define LNK_ABI_H

#include "shc_abi.h"

// LNK_RECORD_SIZE(type, size) checks a record's size in the original
// program, whose pointers have 4 bytes. A native build checks nothing.
//
// The check's typedef takes its name from its line. Two headers' checks on
// one line declare one name, and VC4.1's and VC5.0's code moves with the
// number of names. So a check moved onto or off another header's checked
// line changes the code of every source that includes both.
#if !defined(_MSC_VER)
#define LNK_RECORD_SIZE(type, size) struct lnk_record_size_unchecked
#else
#define LNK_RECORD_SIZE(type, size) SHC_STATIC_ASSERT_SIZEOF(type, size)
#endif

// The tag a names line declares for a release it gives no names. Declared
// here, the tag is known wherever such a line stands, so the line adds
// nothing to what the Microsoft compilers count.
struct shc_no_names;

#endif // LNK_ABI_H
