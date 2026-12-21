// The builtins: their IDs, names, argument checks and templates, and the
// macros that tell one builtin's calls apart.
#ifndef SHCGEN_BUILTIN_H
#define SHCGEN_BUILTIN_H

#include "shcgen_codegen.h"

// Builtin IDs, which index g_builtin_info. A builtin's name is
// g_builtin_names[id - 1]. R10 stops at fsrra, and its symbol table gives
// ld_ext through fsrra the ID 0x21.
#define SHCGEN_BUILTIN_SET_IMASK 0x01
#define SHCGEN_BUILTIN_GET_IMASK 0x02
#define SHCGEN_BUILTIN_SET_CR 0x03
#define SHCGEN_BUILTIN_GET_CR 0x04
#define SHCGEN_BUILTIN_SET_GBR 0x05
#define SHCGEN_BUILTIN_GET_GBR 0x06
#define SHCGEN_BUILTIN_GBR_READ_BYTE 0x07
#define SHCGEN_BUILTIN_GBR_READ_WORD 0x08
#define SHCGEN_BUILTIN_GBR_READ_LONG 0x09
#define SHCGEN_BUILTIN_GBR_WRITE_BYTE 0x0a
#define SHCGEN_BUILTIN_GBR_WRITE_WORD 0x0b
#define SHCGEN_BUILTIN_GBR_WRITE_LONG 0x0c
#define SHCGEN_BUILTIN_GBR_AND_BYTE 0x0d
#define SHCGEN_BUILTIN_GBR_OR_BYTE 0x0e
#define SHCGEN_BUILTIN_GBR_XOR_BYTE 0x0f
#define SHCGEN_BUILTIN_GBR_TST_BYTE 0x10
#define SHCGEN_BUILTIN_SET_VBR 0x11
#define SHCGEN_BUILTIN_GET_VBR 0x12
#define SHCGEN_BUILTIN_SLEEP 0x13
#define SHCGEN_BUILTIN_TAS 0x14
#define SHCGEN_BUILTIN_TRAPA 0x15
#define SHCGEN_BUILTIN_STRCPY 0x16
#define SHCGEN_BUILTIN_STRCMP 0x17
#define SHCGEN_BUILTIN_MACW 0x18
#define SHCGEN_BUILTIN_MACWL 0x19
#define SHCGEN_BUILTIN_MACL 0x1a
#define SHCGEN_BUILTIN_MACLL 0x1b
#define SHCGEN_BUILTIN_TRAPA_SVC 0x1c
#define SHCGEN_BUILTIN_ASM 0x1d
#define SHCGEN_BUILTIN_PREFETCH 0x1e
#define SHCGEN_BUILTIN_FABSF 0x1f
#define SHCGEN_BUILTIN_SQRTF 0x20
#define SHCGEN_BUILTIN_SET_FPSCR 0x21
#define SHCGEN_BUILTIN_GET_FPSCR 0x22
#define SHCGEN_BUILTIN_FIPR 0x23
#define SHCGEN_BUILTIN_FTRV 0x24
#define SHCGEN_BUILTIN_LD_EXT 0x25
#define SHCGEN_BUILTIN_ST_EXT 0x26
#define SHCGEN_BUILTIN_FTRVADD 0x27
#define SHCGEN_BUILTIN_FTRVSUB 0x28
#define SHCGEN_BUILTIN_ADD4 0x29
#define SHCGEN_BUILTIN_SUB4 0x2a
#define SHCGEN_BUILTIN_MTRX4MUL 0x2b
#define SHCGEN_BUILTIN_MTRX4MULADD 0x2c
#define SHCGEN_BUILTIN_MTRX4MULSUB 0x2d
#define SHCGEN_BUILTIN_FSCA 0x2e
#define SHCGEN_BUILTIN_FSRRA 0x2f
#define SHCGEN_BUILTIN_FABS 0x30
#define SHCGEN_BUILTIN_SQRT 0x31

// g_builtin_names holds SHCGEN_BUILTIN_COUNT names, with the "_builtin_" that
// begins each, then a null. g_builtin_ids holds the call ID of each, then a 0.
// An ID is the name's place from 1, but strcmp's is 0.
#if SHC_RELEASE == 5010
#define SHCGEN_BUILTIN_COUNT SHCGEN_BUILTIN_FSRRA
#else
#define SHCGEN_BUILTIN_COUNT SHCGEN_BUILTIN_SQRT
#endif
#define SHCGEN_BUILTIN_PREFIX_LENGTH 9
extern signed char g_builtin_ids[];
extern const char *g_builtin_names[];

// W and L select two- and four-byte elements. A trailing L adds a
// fourth argument that masks the second address after each product.
#define SHCGEN_MAC_USES_WORDS(id)                                              \
    ((id) == SHCGEN_BUILTIN_MACW || (id) == SHCGEN_BUILTIN_MACWL)
#define SHCGEN_MAC_USES_MASK(id)                                               \
    ((id) == SHCGEN_BUILTIN_MACWL || (id) == SHCGEN_BUILTIN_MACLL)
#define SHCGEN_MAC_IS_UNMASKED(id)                                             \
    ((id) == SHCGEN_BUILTIN_MACW || (id) == SHCGEN_BUILTIN_MACL)

// The inline strcpy limit counts bytes through the first NUL.
#define SHCGEN_STRCPY_ALIGNED_LIMIT 128

// Whether argument a is storage known to be four-byte aligned. Such an
// argument is an array whose type says so, a string literal or an automatic
// array. The string writer and the frame allocator align those, char arrays
// included. A pointer into one promises nothing. The type is tested first, so
// an array expression need name no symbol. saved receives a's type. width
// gives the bits the alignment test reads, which some callers take again from
// the node.
#define SHCGEN_STRING_CLASS(a) SHCGEN_NODE_SYMBOL(a).sclass
#define SHCGEN_ALIGNED_STRING_ARG(a, saved, width)                             \
    (((((saved) = (a)->type) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY &&      \
      SHCGEN_ALIGN_IS_4_FROM(saved, width)) ||                                 \
     ((a)->op == SHCGEN_IL_ID && (a)->symx > 0 &&                              \
      (SHCGEN_STRING_CLASS(a) == SHCGEN_SCLASS_STRING ||                       \
       (((saved) & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY &&                  \
        SHCGEN_STRING_CLASS(a) == SHCGEN_SCLASS_AUTO))))

// A row of g_builtin_table: a builtin's name without "_builtin_", the
// full name's length and the builtin's symbol ID. The table ends at a row
// whose name is null. lookup_builtin_function_id never reads name_len,
// which R10's fsrra row gives as 18 for a 14-byte name.
typedef struct shcgen_builtin_entry {
    const char *name;
    short name_len;
    short id;
} shcgen_builtin_entry;
extern shcgen_builtin_entry g_builtin_table[];

// Indexed by the call's desc->builtin, the builtin's ID. strcmp's is 0, an
// ordinary call, and emit_call_node chooses the routine it calls.
typedef struct shcgen_builtin_info_entry {
    unsigned int flags;             // SHCGEN_BUILTIN_* bits.
    shcgen_tmpl_header **templates; // First choice in g_builtin_tmpl_pool.
} shcgen_builtin_info_entry;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_builtin_info_entry, 0x08);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_builtin_info_entry, templates, 0x04);
#endif

// g_builtin_info's flags. CHECK_IMMEDIATE requires a constant argument.
// The argument must be a multiple of the width bit's 1, 2 or 4 bytes. In
// those units it must fit in eight unsigned bits. Any other argument draws
// a diagnostic and gives way to a value that fits. The low three bits give
// the argument's position from 1 in the operand list. That list holds the
// C arguments in reverse. Position SHCGEN_BUILTIN_IMM_LAST is the last
// operand before E_ARG. RESELECT selects the template again once the
// arguments have their storage.
#define SHCGEN_BUILTIN_IMM_POS_MASK 0x07
#define SHCGEN_BUILTIN_IMM_LAST 0x07
#define SHCGEN_BUILTIN_IMM_LONG 0x08
#define SHCGEN_BUILTIN_IMM_WORD 0x10
#define SHCGEN_BUILTIN_IMM_BYTE 0x20
#define SHCGEN_BUILTIN_RESELECT 0x40U
#define SHCGEN_BUILTIN_CHECK_IMMEDIATE 0x80U

// _builtin_trapa_svc takes the TRAPA immediate and the value for R0
// before its ordinary register arguments.
#define SHCGEN_TRAPA_FIXED_ARGS 2

// An entry for each ID from 0 to SHCGEN_BUILTIN_SQRT, which R10 leaves 0 past
// its last builtin, and one more of zeros.
#define SHCGEN_BUILTIN_INFO_COUNT (SHCGEN_BUILTIN_SQRT + 2)
extern shcgen_builtin_info_entry g_builtin_info[SHCGEN_BUILTIN_INFO_COUNT];

#endif
