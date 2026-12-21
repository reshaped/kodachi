// The symbol table's entries, as sym_reader.c makes them from SYM, with the
// names, the lists of symbols and the interrupt options they own. Register and
// frame assignment fill in a local's storage once its function begins.
#ifndef SHCGEN_SYMBOL_H
#define SHCGEN_SYMBOL_H

#include "shcgen_node.h"

typedef struct shcgen_sym_entry shcgen_sym_entry;
typedef struct shcgen_param_block shcgen_param_block;
typedef struct shcgen_label_block shcgen_label_block;
typedef struct shcgen_child_block shcgen_child_block;
typedef struct shcgen_local_block shcgen_local_block;
typedef struct shcgen_interrupt_options shcgen_interrupt_options;

// A parameter's state: IN_REG when its argument arrives in a register, and
// TRANSFER when the prologue moves it to home, whose first byte is a register
// with REG_HOME and which is a frame offset without. Until the prologue, the
// symbol's storage is the incoming address.
#define SHCGEN_PARAM_IN_REG 1
#define SHCGEN_PARAM_TRANSFER 2
#define SHCGEN_PARAM_REG_HOME 4

// The blocks that SYM's lists of symbol numbers are read into. A function
// lists its parameters and its labels without a goto. A scope lists its
// child scopes and its locals. Each number includes SHCGEN_SYMBOL_BIAS. A
// list is one allocation, linked by next, and its last block, if it has a slot
// left, ends at a -1.
#define SHCGEN_PARAM_BLOCK_SLOTS 4
#define SHCGEN_LABEL_BLOCK_SLOTS 2
#define SHCGEN_CHILD_BLOCK_SLOTS 6
#define SHCGEN_LOCAL_BLOCK_SLOTS 4

struct shcgen_param_block {
    shcgen_param_block *next;
    unsigned char address_taken[SHCGEN_PARAM_BLOCK_SLOTS];
    short symno[SHCGEN_PARAM_BLOCK_SLOTS];
    unsigned char state[SHCGEN_PARAM_BLOCK_SLOTS];
    int home[SHCGEN_PARAM_BLOCK_SLOTS];
};

struct shcgen_label_block {
    shcgen_label_block *next;
    short symno[SHCGEN_LABEL_BLOCK_SLOTS];
};

struct shcgen_child_block {
    shcgen_child_block *next;
    short symno[SHCGEN_CHILD_BLOCK_SLOTS];
};

struct shcgen_local_block {
    shcgen_local_block *next;
    unsigned char address_taken[SHCGEN_LOCAL_BLOCK_SLOTS];
    short symno[SHCGEN_LOCAL_BLOCK_SLOTS];
};

// #pragma interrupt's options: SHCGEN_INTR_* bits, sp= as a value or a
// symbol number, and tn=. SYM gives tn four bytes, and ASA one.
#define SHCGEN_INTR_TN 1
#define SHCGEN_INTR_SP 2
#define SHCGEN_INTR_SP_SYMBOL 4
#define SHCGEN_INTR_SP_ADDRESS 8

struct shcgen_interrupt_options {
    unsigned char flags;
    union {
        int val;
        short symno;
    } sp;
    int tn;
};

// A SYM symbol, as SHCFRT, the C front end, writes it. In info and detail,
// a function definition keeps its parameters and its labels without a
// goto. A scope keeps its child scopes and its locals. A string keeps size,
// its array's bytes, and string_length, its bytes through the first NUL.
// prototype_count is the parameter count of the function's prototype,
// which can differ from its definition's.
struct shcgen_sym_entry {
    unsigned char flags;
    signed char sclass;
    unsigned char type;
    unsigned char has_initializer;
    unsigned char sym_flags;
    unsigned char attr;
    short section_id;
    char *name;
    union {
        int size;
        int builtin_id; // An external function's builtin ID, or 0.
        shcgen_param_block *params; // A function definition's parameters.
        shcgen_child_block *children;
    } info;
    union {
        shcgen_label_block *labels;
        shcgen_local_block *locals;
        int string_length;
    } detail;
    shcgen_interrupt_options *interrupt;
    unsigned char ret_type;
    unsigned char prototype_count;
    unsigned char pad_1a[2];
    short func_index;
    signed char reg; // #pragma global_register's, or -1 for memory.
    unsigned char extra_flags;
    shcgen_ea storage;
    int section_offset; // Where the symbol's data is in its section.
};

// The sizes and offsets the original's code has, which the block readers and
// the symbol table's users share.
#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_param_block, 0x24);
SHC_STATIC_ASSERT_SIZEOF(shcgen_label_block, 0x08);
SHC_STATIC_ASSERT(sizeof(shcgen_child_block) == 0x10 &&
                      sizeof(shcgen_local_block) == 0x10,
                  scope_block_sizes);
SHC_STATIC_ASSERT_SIZEOF(shcgen_interrupt_options, 0x0c);
SHC_STATIC_ASSERT(sizeof(shcgen_sym_entry) == 0x30 &&
                      SHC_OFFSETOF(shcgen_sym_entry, interrupt) == 0x14 &&
                      SHC_OFFSETOF(shcgen_sym_entry, prototype_count) == 0x19,
                  function_symbol_layout);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_sym_entry, attr, 0x05);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_sym_entry, name, 0x08);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_sym_entry, storage, 0x20);
SHC_STATIC_ASSERT_OFFSETOF(shcgen_sym_entry, section_offset, 0x2c);
#endif

// The symbol that node n names: an ID's, a FUNC's or a block's. A node's symx
// is SHCMDL's number, and the table reserves its first SHCGEN_SYMBOL_BIAS
// entries for the runtime routines.
#define SHCGEN_NODE_SYMBOL(n)                                                  \
    g_symbol_table[SHCGEN_ABS_INDEX((int)(n)->symx + SHCGEN_SYMBOL_BIAS)]

// Storage classes, which SHCFRT writes as SYM's record kinds. Frame
// allocation makes a local AUTO when its type needs a frame slot.
// Strings, scopes and labels have record kinds of their own.
#define SHCGEN_SCLASS_GLOBAL 1
#define SHCGEN_SCLASS_EXTERN 2
#define SHCGEN_SCLASS_FILE_STATIC 3
#define SHCGEN_SCLASS_BLOCK_STATIC 4
#define SHCGEN_SCLASS_AUTO 5
#define SHCGEN_SCLASS_REGISTER 6
#define SHCGEN_SCLASS_PARAM 7
#define SHCGEN_SCLASS_REG_PARAM 8
#define SHCGEN_SCLASS_STRING 9
#define SHCGEN_SCLASS_SCOPE 10
#define SHCGEN_SCLASS_LABEL 11

// Bits of flags. The SYM reader sets PRESENT and BUILTIN, and the
// parameter and local lists set ADDRESS_TAKEN. A reference from code, an
// initializer or an interrupt's sp= sets REFERENCED. The SUD and BSS
// writers set EMITTED, so that a symbol's storage is allocated once.
#define SHCGEN_SYM_PRESENT 0x80
#define SHCGEN_SYM_EMITTED 0x40
#define SHCGEN_SYM_ADDRESS_TAKEN 0x20
#define SHCGEN_SYM_BUILTIN 0x10
#define SHCGEN_SYM_REFERENCED 0x08

// Whether a symbol has a section_offset, its data being in a section of this
// file. A global definition, a static or a string literal has one. global_index
// indexes the symbol that the SHCGEN_SCLASS_GLOBAL test reads, which a caller
// can read apart from index.
#define SHCGEN_COPY_HAS_SECTION_OFFSET_FROM(index, global_index)               \
    (g_symbol_table[index].sclass == SHCGEN_SCLASS_FILE_STATIC ||              \
     g_symbol_table[global_index].sclass == SHCGEN_SCLASS_GLOBAL ||            \
     g_symbol_table[index].sclass == SHCGEN_SCLASS_STRING ||                   \
     g_symbol_table[index].sclass == SHCGEN_SCLASS_BLOCK_STATIC)
#define SHCGEN_COPY_HAS_SECTION_OFFSET(index)                                  \
    SHCGEN_COPY_HAS_SECTION_OFFSET_FROM(index, index)

// A block copy's template and its emitter both align the copy by these.
// SHCGEN_COPY_KNOWN_ALIGN is whether ea's address mod 4 is known here. It is
// for a frame slot, for direct memory without labels, and for direct memory at
// one symbol with a section offset. SHCGEN_COPY_ALIGN_OFFSET's low two bits
// are then the address's. Callers read no more of it, so its sum may wrap.
#define SHCGEN_COPY_KNOWN_ALIGN(ea)                                            \
    (SHCGEN_EA_IS_FRAME(ea) ||                                                 \
     (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels == 0) ||   \
     (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels != 0 &&    \
      SHCGEN_EA_LAB1(ea) == 0 &&                                               \
      SHCGEN_COPY_HAS_SECTION_OFFSET(SHCGEN_EA_LAB0(ea))))
#define SHCGEN_COPY_SYMBOL_OFFSET(index, disp)                                 \
    ((unsigned int)g_symbol_table[index].section_offset + (unsigned int)(disp))
#define SHCGEN_COPY_ALIGN_OFFSET(ea)                                           \
    ((SHCGEN_EA_IS_FRAME(ea) ||                                                \
      (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels == 0))    \
         ? (unsigned int)(ea)->disp                                            \
         : SHCGEN_COPY_SYMBOL_OFFSET(SHCGEN_EA_LAB0(ea), (ea)->disp))

// Bits of sym_flags, which SHCFRT sets for a function. NONFIXED marks a
// parameter list that isn't fixed: one with no prototype, an ellipsis, or a
// count other than the prototype's. CALLS_TRAPA_SVC and CALLS_INLASM mark a
// function that makes that call. INLINE_ASM marks a #pragma inline_asm
// function, whose body is assembly in .asl.
#define SHCGEN_SYMFLAG_NONFIXED 0x01
#define SHCGEN_SYMFLAG_VARIADIC 0x02
#define SHCGEN_SYMFLAG_NO_PR_SAVE 0x04
#define SHCGEN_SYMFLAG_INTERRUPT 0x10
#define SHCGEN_SYMFLAG_CALLS_TRAPA_SVC 0x20
#define SHCGEN_SYMFLAG_INLINE_ASM 0x40
#define SHCGEN_SYMFLAG_CALLS_INLASM 0x80

// Bits of attr, most of them a #pragma's: gbr_base, gbr_base1, noregsave,
// noregalloc, regsave, abs16 and align8. SKIP_BODY skips a function's body, and
// an initializer that takes the function's address clears it.
#define SHCGEN_ATTR_GBR_BASE 0x01
#define SHCGEN_ATTR_GBR_BASE1 0x02
#define SHCGEN_ATTR_GBR_MASK 0x03
#define SHCGEN_ATTR_NOREGSAVE 0x04
#define SHCGEN_ATTR_NOREGALLOC 0x08
#define SHCGEN_ATTR_REGSAVE 0x10
#define SHCGEN_ATTR_ABS16 0x20
#define SHCGEN_ATTR_ALIGN8 0x40
#define SHCGEN_ATTR_SKIP_BODY 0x80

// Bits of extra_flags. #pragma align32 sets ALIGN32. From R03 on, an
// initializer sets ASA_REFERENCE in each symbol it refers to, and STRING_INIT
// in its own where its first value is a string.
#define SHCGEN_EXTRA_ASA_REFERENCE 0x02
#define SHCGEN_EXTRA_ALIGN32 0x04
#define SHCGEN_EXTRA_STRING_INIT 0x80

// From R01 on, a section's alignment[] holds each data stream's largest
// requested alignment in bytes, indexed by these. 0 leaves SHCASM its
// default. SHCGEN_RAISE_ALIGNMENT raises a stream's entry to 32 for
// EXTRA_ALIGN32, or else to 8 for ATTR_ALIGN8. Before R01 a section has no
// such entries, and the macro does nothing.
#define SHCGEN_CONST_ALIGNMENT 1
#define SHCGEN_DATA_ALIGNMENT 2
#define SHCGEN_BSS_ALIGNMENT 3
#if SHC_RELEASE >= 5101
#define SHCGEN_RAISE_ALIGNMENT(section, stream, extra, attr)                   \
    do {                                                                       \
        if (((extra) & SHCGEN_EXTRA_ALIGN32) != 0 &&                           \
            (section)->alignment[stream] < 32) {                               \
            (section)->alignment[stream] = 32;                                 \
        } else if (((attr) & SHCGEN_ATTR_ALIGN8) != 0 &&                       \
                   (section)->alignment[stream] < 8) {                         \
            (section)->alignment[stream] = 8;                                  \
        }                                                                      \
    } while (0)
#else
#define SHCGEN_RAISE_ALIGNMENT(section, stream, extra, attr) ((void)(extra))
#endif

#endif // SHCGEN_SYMBOL_H
