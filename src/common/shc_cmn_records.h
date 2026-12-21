// After the source file list come three lists of positions. The first two
// use the same 11-byte record. List order tells the reader whether body_offset
// refers to .ila or .asl. Switch positions come last. A signed 16-bit count
// precedes each list. Links and padding live only in the expanded nodes in
// shc_cmn_nodes.h.
#ifndef SHC_CMN_RECORDS_H
#define SHC_CMN_RECORDS_H
#include "shc_abi.h"

// The symbol number and assembly size start at unaligned offsets.
typedef struct shc_cmn_inline_record {
    char body_offset[4];
    char automatic;
    char sym_id[2];
    char asm_size[4];
} shc_cmn_inline_record;
typedef struct shc_cmn_switch_record {
    char file_offset[4];
    char switch_id[4];
    char label_id[4];
} shc_cmn_switch_record;

SHC_STATIC_ASSERT(sizeof(shc_cmn_inline_record) == 11 &&
                      sizeof(shc_cmn_switch_record) == 12,
                  cmn_payload_sizes);

// VC4 and VC6 copy four separate bytes. Pass byte arrays or pointers
// without side effects.
#define SHC_CMN_COPY_WORD(dst, src)                                            \
    ((dst)[0] = (src)[0], (dst)[1] = (src)[1], (dst)[2] = (src)[2],            \
     (dst)[3] = (src)[3])

#endif
