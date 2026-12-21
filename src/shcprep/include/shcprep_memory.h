// SHCPREP's own copies, fills, compares, substring search and byte swaps
// (platform/memory.c). The scanner can move overlapping text. The record
// and arithmetic routines also work in 4-byte words, at any byte
// alignment.
#ifndef SHCPREP_MEMORY_H
#define SHCPREP_MEMORY_H

#include "shc_abi.h"

// Copy n bytes from src, allowing overlap. Return dst.
void *SHC_CDECL c_memmove(void *dst, const void *src,
                          unsigned int n);

// Clear count 4-byte words at dst. A count below one does nothing.
//
// Callers that set a cleared field to 0 again do so because the originals
// make that store.
void SHC_CDECL zero_dwords(void *dst, int count);

// Copy count 4-byte words from src to dst in increasing address order.
// Where the ranges overlap, a later read can see a byte the copy has
// already written.
void SHC_CDECL copy_dwords(const void *src, void *dst,
                           int count);

// n rounded up to whole 4-byte words, the unit in which names are
// allocated and cleared.
#define SHCPREP_WORD_BYTES(n) (((n) + 3) & ~3)

// Return a new copy of len bytes from src, rounding up to four bytes
// with zeros. A multiple of four gets no extra NUL. Allocation failure
// reports SHC_MSG_MEMORY_OVERFLOW at the current source line and ends
// the run with SHC_STAGE_STATUS_FATAL. During keyword and predefined
// macro initialization the report instead faults because g_cur_file_ctx
// is still null.
char *SHC_CDECL alloc_aligned_copy(int len, char *src);

// Return 0 for equal lengths and equal bytes, 1 for any difference.
int SHC_CDECL compare_sized_strings(int len1, int len2,
                                    const char *s1,
                                    const char *s2);

// Return a pointer to the first match in haystack. An empty needle or a
// missing match returns null.
const char *SHC_CDECL find_substring(const char *haystack,
                                     const char *needle);

// Reverse four or two bytes from src into dst and return 0. src and dst
// may be the same address. Neither address needs alignment in the
// native build.
short SHC_CDECL bswap32_to_ptr(const void *src, void *dst);
short SHC_CDECL bswap16_to_ptr(const void *src, void *dst);

#endif // SHCPREP_MEMORY_H
