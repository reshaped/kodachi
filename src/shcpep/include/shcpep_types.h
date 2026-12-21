// SHCPEP keeps the code in nodes and the symbols in a separate table.
// Label numbers join the two. Only the readers and writers pack these
// records into bytes.
#ifndef SHCPEP_TYPES_H
#define SHCPEP_TYPES_H

#include "shc_backend.h"
#include "shc_cmn_wire.h"

// SHCPRM encodes SH3E as SH3 with an FPU. Only from R11 on does
// SHCPEP consult fpu_flags, when sizing a floating-point self move.
#define SHCPEP_CPU_SH1 0
#define SHCPEP_CPU_SH3 2
#define SHCPEP_CPU_SH4 4

// Each link holds up to two consecutive terms of a label expression.
// A zero lab1 ends an odd-length expression.
typedef struct shcpep_label_ref {
    struct shcpep_label_ref *next;
    short lab0, lab1;
} shcpep_label_ref;

// Displacements are in bytes. The low five bits of mode select the
// address form. Bit 7 marks a volatile access without changing it.
typedef struct shcpep_ea {
    char mode;
    signed char base, index;
    unsigned char misc;
    int disp;
    shcpep_label_ref *labels;
} shcpep_ea;

// A PSD record occupies one slot even when it has no operands. An
// instruction owns the operands its opcode takes. Directives use the
// same slots for inline data. Even the padding of a label or line
// record can reach a comparison or a dump. An ASM record gives the
// offset of the text and its declared size in bytes, zero if unknown.
#define SHCPEP_NO_TMP 0xff
typedef struct shcpep_psd {
    unsigned char op, flg, misc, tmp;
#if SHC_RELEASE >= 5103
    unsigned int extra_04;
#endif
    int sp_travel, expno;
    short filno;
    unsigned short linno;
    union {
        shcpep_ea *ea1;
        short labno;
        struct {
            short labno, pad_02;
        } lbl;
        struct {
            signed char state, pad_01;
            short pad_02;
        } lin;
        int casmin, body_offset;
    } u1;
    union {
        shcpep_ea *ea2;
        int val, asm_size;
    } u2;
} shcpep_psd;

// The same bit has different meanings on different opcodes. An ADD
// to SP retains the mixed-sign mark once a merge has combined a push
// and a release. SHCGEN marks releases with a nested or pending push
// or a call result on the stack.
#define SHCPEP_MIXED_SIGN_SP_ADD 0x08
#define SHCPEP_NESTED_STACK_RELEASE 0x20

// SHCGEN marks post-updates that SHCPEP may defer. The remapper marks
// records where it moved a register other than an argument. Both
// marks live in misc. On MOV_LOC, bit 7 selects a store of operand one
// over a load into operand two.
#define SHCPEP_POST_UPDATE 0x20
#define SHCPEP_REMAP_MARK 0x10
#define SHCPEP_MOV_LOC_STORE 0x80

// A delayed JUMPT or JUMPF carries HAS_DELAY_SLOT in misc. The
// instruction that fills a delay slot carries IN_DELAY_SLOT in flg.
#define SHCPEP_HAS_DELAY_SLOT 0x80
#define SHCPEP_IN_DELAY_SLOT 0x40

// Both MOVI passes ask whether the signed 32-bit difference fits a
// signed byte. Across the wrap from INT_MAX to INT_MIN the step is 1.
#define SHCPEP_MOVI_DELTA(value, base)                                         \
    ((int)((unsigned int)(value) - (unsigned int)(base)))
#define SHCPEP_FITS_SIGNED_BYTE(n) ((n) >= -128 && (n) <= 127)

// Calls, TRAPA and CASEJMP leave a node scan running.
#define SHCPEP_ENDS_NODE(op)                                                   \
    (((op) >= SHC_OP_JUMP && (op) <= SHC_OP_JUMPF) || (op) == SHC_OP_EXIT ||   \
     (op) == SHC_OP_RETURN || ((op) >= SHC_OP_BF && (op) <= SHC_OP_BRA) ||     \
     (op) == SHC_OP_JMP || ((op) >= SHC_OP_RTS && (op) <= SHC_OP_BF_S) ||      \
     (op) == SHC_OP_BRAF || (op) == SHC_OP_RTE)

// For these opcodes the slots can hold operand pointers. Either
// pointer may still be null. A directive with inline data must never
// take this path, even when its two words look like addresses.
#define SHCPEP_USES_EA_SLOTS(op)                                               \
    ((op) != SHC_OP_CASEJMP &&                                                 \
     ((op) < SHC_OP_LABEL || (op) > SHC_OP_FLABEL) && (op) != SHC_OP_CTBL &&   \
     (op) != SHC_OP_CENT && (op) != SHC_OP_LINE && (op) != SHC_OP_ASM &&       \
     (op) != SHC_OP_PROGRAM)

#define SHCPEP_IS_MOVE(op) ((op) == SHC_OP_MOV || (op) == SHC_OP_FMOV)

// Several R10 passes stop at width code 3 or at one of these opcodes.
// Opcode 0x2d has no mnemonic. Use BARRIER for a record or BARRIER_OP
// after checking the width. Both can read their argument repeatedly.
//
// The shared list has no outer parentheses. Grouping it after the
// width test shortens VC4.1's delete_store_load_pairs by three bytes.
#define SHCPEP_R10_BARRIER_OPS(op)                                             \
    (op) == SHC_OP_FRCHG || (op) == SHC_OP_FSCHG || (op) == SHC_OP_FIPR ||     \
        (op) == SHC_OP_FTRV || (op) == SHC_OP_FSCA || (op) == SHC_OP_FSRRA ||  \
        (op) == 0x2d || (op) == SHC_OP_FPRSET || (op) == SHC_OP_FCNVDS ||      \
        (op) == SHC_OP_FCNVSD
#define SHCPEP_R10_BARRIER_OP(op) (SHCPEP_R10_BARRIER_OPS(op))
#define SHCPEP_R10_BARRIER(rec)                                                \
    (((rec)->flg & SHC_SIZE_MASK) == 3 || SHCPEP_R10_BARRIER_OPS((rec)->op))

// A block starts at a head node. Follow next within it and next_block
// from head to head. Some scans visit all fifteen slots even when
// psd_count is smaller. An unlabeled transfer or inline assembly can
// close the block with target_labno still zero.
//
// Several scans in the originals stop on a null record pointer, though a
// slot's address is never null. Without the test, find_next_nonempty_block
// is four bytes shorter under VC4.1. Under VC6, 55 of its 89 bytes differ.
#define SHCPEP_NODE_CAPACITY 15
#define SHCPEP_LAST_SLOT (SHCPEP_NODE_CAPACITY - 1)
#define SHCPEP_BLOCK_END_WITHOUT_TARGET 1

typedef struct shcpep_node {
    unsigned char flags, psd_count;
    short byte_size;
    short labno, target_labno;
    struct shcpep_node *next_block;
    struct shcpep_node *next;
    shcpep_psd recs[SHCPEP_NODE_CAPACITY];
} shcpep_node;

// A switch borrows both markers from the code until they are deleted
// or the nodes that hold them are flushed.
typedef struct shcpep_sw_marker_pair {
    shcpep_psd *start;
    shcpep_psd *end;
} shcpep_sw_marker_pair;

#define SHCPEP_LABEL_BUCKETS 1021
// VC6 in R04 to R13 sign-extends the remainder's low word in branch and tail
// passes and label counts. Without the cast, 183 to 185 of
// decrement_label_ref_count's 216 bytes differ.
#if SHC_VC6
#define SHCPEP_BRANCH_BUCKET(labno) ((short)((labno) % SHCPEP_LABEL_BUCKETS))
#else
#define SHCPEP_BRANCH_BUCKET(labno) ((labno) % SHCPEP_LABEL_BUCKETS)
#endif
#define SHCPEP_LAST_LABEL_NO 0x7fff
#define SHCPEP_MSG_NO_LABEL_NUMBER 3016
#define SHCPEP_PINNED_REF_COUNT 0x7fff
#define SHCPEP_SYM_REF_COUNTED 0x20

typedef struct shcpep_sym_ref_edge {
    struct shcpep_sym_ref_edge *next;
    shcpep_node *block;
} shcpep_sym_ref_edge;

// The loader separates the kind from the high bits in flags.
// SHCPEP adds SYM_REF_COUNTED there. R01 keeps the extra attribute
// byte in attr_05. From R03 the low two bits go to attr_08 and the
// other six stay in attr_05. Only two classes carry a class_value.
typedef struct shcpep_symbol {
    char kind;
    unsigned char flags, attributes, attr_03;
    unsigned char pad_04, attr_05;
    short labno;
#if SHC_RELEASE >= 5103
    unsigned char attr_08, storage_class, pad_0a[2];
    unsigned int class_value;
#endif
    int value;
    char *name;
    short func_aux_idx, alias_labno;
    struct shcpep_symbol *hash_next;
    short section_id, pad_1a;
    int seq_no;
    shcpep_sym_ref_edge *ref_edges;
    int ref_count;
    shcpep_psd *def_record;
} shcpep_symbol;

#define SHCPEP_HAS_EXTRA_VALUE(sym)                                            \
    (((sym)->storage_class & 0xe0) == 0x60 ||                                  \
     ((sym)->storage_class & 0xe0) == 0x80)

// Labels made after the .asa load live in blocks. Their hash chains
// can also contain symbols from the original array.
#define SHCPEP_SYMBOLS_PER_BLOCK 32
typedef struct shcpep_sym_block {
    short count, total_count;
    struct shcpep_sym_block *next;
    shcpep_symbol syms[SHCPEP_SYMBOLS_PER_BLOCK];
} shcpep_sym_block;

// One remap covers the statements start_exp through end_exp. Only the
// two registers and the two statement numbers occupy the ten bytes on
// disk. The loader rebuilds the list.
typedef struct shcpep_remap_item {
    struct shcpep_remap_item *next;
    signed char var_reg;
    unsigned char scratch_reg;
    short pad_06;
    unsigned int start_exp, end_exp;
} shcpep_remap_item;

// From R03 on, the streams carry flags, reg_mask and label in ten bytes.
// Reading .asa reverses the calls. SHCASM restores their order.
// The low half of reg_mask covers R0 to R15, the high half FR0 to FR15.
typedef struct shcpep_call_record {
    struct shcpep_call_record *next;
    unsigned int flags, reg_mask;
    short label;
} shcpep_call_record;

#define SHCPEP_SAVE_MACL 1
#define SHCPEP_SAVE_MACH 2
#define SHCPEP_SAVE_FPUL 1
#define SHCPEP_SAVE_FPSCR 2

#define SHCPEP_AUX_EXPANDED_TAIL_CALL 0x0100
// A stack switch takes four bytes in the stream. Tag 0x80 supplies
// the full integer. For a symbol (0x81) or its address (0x83) only
// the signed label number survives.
#define SHCPEP_AUX_SP_KIND 0x1800
#define SHCPEP_AUX_SP_INTEGER 0x0800
#define SHCPEP_AUX_SP_SYMBOL 0x1000
#define SHCPEP_AUX_SP_ADDRESS 0x1800
#define SHCPEP_AUX_TRAPA_EXIT 0x2000
#define SHCPEP_AUX_INTERRUPT 0x4000
#define SHCPEP_OMIT_PR_SAVE 0x8000

union shcpep_stack_switch {
    int integer;
    short label;
};

// A function symbol's func_aux_idx selects its frame. max_frame
// includes stack travel. EXIT releases frame_size plus exit_sp_adjust,
// all in bytes. SHCASM counts the prologue instructions itself, so
// prolog_count never goes to disk. The entry copy into R0 takes R4
// through R7, with 0xff in r0_var_reg for no copy.
typedef struct shcpep_func_aux {
    int frame_size;
    unsigned short gpr_mask, fpr_mask;
    unsigned char sys_mask, pad_09;
    unsigned short flags;
    int max_frame;
    union shcpep_stack_switch sp;
    unsigned short remap_count; // The stream holds one byte.
    unsigned char trapa_vec, mac_mask;
    shcpep_remap_item *remap_list;
    int prolog_count, end_serial, exit_sp_adjust;
    unsigned char r0_var_reg;
#if SHC_RELEASE >= 5103
    unsigned char pad_29;
    short call_count;
    shcpep_call_record *calls;
    unsigned char used_routines[SHC_AS_ROUTINE_BYTES], pad_47, extra_48[0x34];
#else
    unsigned char pad_29[3], used_routines[SHC_AS_ROUTINE_BYTES], pad_43;
#endif
} shcpep_func_aux;

// ADD #imm,R15 takes a signed byte. At this many bytes and above, the
// epilogue loads the adjustment into R1 first.
#define SHCPEP_ADD_IMMEDIATE_LIMIT 128

// One chain preserves insertion order for output. The other finds
// duplicate literals in the same bucket.
#define SHCPEP_LITERAL_BUCKETS 127
typedef struct shcpep_pool_entry {
    struct shcpep_pool_entry *next_all;
    struct shcpep_pool_entry *hash_next;
    int value;
#if SHC_RELEASE >= 5103
    unsigned short reference_count;
    unsigned char unused_0e[6];
#endif
    shcpep_label_ref *labels;
} shcpep_pool_entry;

typedef struct shcpep_pool_table {
    shcpep_pool_entry *head;
    shcpep_pool_entry *tail;
    int count;
    shcpep_pool_entry *buckets[SHCPEP_LITERAL_BUCKETS];
} shcpep_pool_table;

// The graph borrows code from the node list. A null predecessor
// marks an entry with no known source. A fall-through comes from prev
// and takes no entry in preds.
typedef struct shcpep_flow_block shcpep_flow_block;

typedef struct shcpep_flow_edge {
    struct shcpep_flow_edge *next;
    shcpep_flow_block *block;
} shcpep_flow_edge;

struct shcpep_flow_block {
    shcpep_node *code;
    shcpep_flow_block *next;
    shcpep_flow_block *target;
    shcpep_flow_block *prev;
    shcpep_flow_edge *preds;
    // live_in counts reads before the first write. For memory it
    // also counts a read between two writes.
    unsigned int live_in[2], defs[2];
    unsigned char flags, visit_flags, pad_26[2];
};

#define SHCPEP_FLOW_NO_FALLTHROUGH 0x01
#define SHCPEP_FLOW_EXIT 0x02
#define SHCPEP_FLOW_CALL 0x04
#define SHCPEP_FLOW_ASM 0x08
#define SHCPEP_FLOW_LABEL_ONLY 0x10
#define SHCPEP_FLOW_CASEJMP 0x20
#define SHCPEP_FLOW_VOLATILE 0x40

// Scope and line markers leave both register effects and runs of
// labels intact. A function label must stay at the entry point.
#define SHCPEP_FLOW_IGNORED(op)                                                \
    ((op) == SHC_OP_DUMMY || (op) == SHC_OP_LINE || (op) == SHC_OP_BBGN ||     \
     (op) == SHC_OP_BEND)
#define SHCPEP_FLOW_TARGET_LABEL(op)                                           \
    ((op) == SHC_OP_LABEL || (op) == SHC_OP_DLABEL || (op) == SHC_OP_CLABEL)

// CALL numbers 1 through LAST_HELPER index SHCASM's runtime names.
// In R10 the numbers of U2D and D2U still name ordinary functions.
#define SHCPEP_HELPER_QUICK_MVN 0x11
#define SHCPEP_HELPER_SLOW_MVN 0x12
#define SHCPEP_HELPER_BFSLU 0x1e
#define SHCPEP_HELPER_QUICK_STRCMP1 0x49
#define SHCPEP_HELPER_SLOW_STRCMP1 0x4a
#define SHCPEP_HELPER_QUICK_EVN_MVN 0xaf
#define SHCPEP_HELPER_QUICK_ODD_MVN 0xb0
#define SHCPEP_HELPER_FTOD 0xb1
#define SHCPEP_HELPER_DTOF 0xb2
#define SHCPEP_HELPER_UTOF 0xb3
#define SHCPEP_HELPER_FTOU 0xb4
#define SHCPEP_HELPER_U2D 0xb5
#define SHCPEP_HELPER_D2U 0xb6

#if SHC_RELEASE == 5010
#define SHCPEP_LAST_HELPER SHCPEP_HELPER_FTOU
#define SHCPEP_HIGH_REG 0x40
#else
#define SHCPEP_LAST_HELPER SHCPEP_HELPER_D2U
#define SHCPEP_HIGH_REG 0x60
#endif
#define SHCPEP_REG_MEMORY 0x7f
#define SHCPEP_MEMORY_MASK 1U

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5103
#define SHCPEP_PSD_SIZE 0x1c
#define SHCPEP_SYMBOL_SIZE 0x34
#define SHCPEP_AUX_SIZE 0x7c
#define SHCPEP_POOL_ENTRY_SIZE 0x18
#define SHCPEP_SYMBOL_EXTRA 8
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcpep_func_aux, call_count) == 0x2a &&
                      SHC_OFFSETOF(shcpep_func_aux, calls) == 0x2c &&
                      SHC_OFFSETOF(shcpep_func_aux, used_routines) == 0x30 &&
                      SHC_OFFSETOF(shcpep_func_aux, extra_48) == 0x48,
                  pep_calls);
#else
#define SHCPEP_PSD_SIZE 0x18
#define SHCPEP_SYMBOL_SIZE 0x2c
#define SHCPEP_AUX_SIZE 0x44
#define SHCPEP_POOL_ENTRY_SIZE 0x10
#define SHCPEP_SYMBOL_EXTRA 0
SHC_STATIC_ASSERT(SHC_OFFSETOF(shcpep_func_aux, used_routines) == 0x2c,
                  pep_routines);
#endif
SHC_STATIC_ASSERT(sizeof(shcpep_label_ref) == 8 && sizeof(shcpep_ea) == 12 &&
                      sizeof(shcpep_psd) == SHCPEP_PSD_SIZE &&
                      sizeof(shcpep_sw_marker_pair) == 8 &&
                      SHC_OFFSETOF(shcpep_node, recs) == 16 &&
                      sizeof(shcpep_node) == 16 + 15 * SHCPEP_PSD_SIZE,
                  pep_code);
SHC_STATIC_ASSERT(
    sizeof(shcpep_symbol) == SHCPEP_SYMBOL_SIZE &&
        SHC_OFFSETOF(shcpep_symbol, labno) == 6 &&
        SHC_OFFSETOF(shcpep_symbol, value) == 8 + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_symbol, name) == 0x0c + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_symbol, func_aux_idx) ==
            0x10 + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_symbol, hash_next) == 0x14 + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_symbol, section_id) == 0x18 + SHCPEP_SYMBOL_EXTRA,
    pep_symbol);
SHC_STATIC_ASSERT(
    SHC_OFFSETOF(shcpep_symbol, ref_edges) == 0x20 + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_symbol, ref_count) == 0x24 + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_symbol, def_record) == 0x28 + SHCPEP_SYMBOL_EXTRA &&
        SHC_OFFSETOF(shcpep_sym_block, syms) == 8 &&
        sizeof(shcpep_sym_block) == 8 + 32 * SHCPEP_SYMBOL_SIZE,
    pep_symbol_refs);
SHC_STATIC_ASSERT(sizeof(shcpep_remap_item) == 0x10 &&
                      SHC_OFFSETOF(shcpep_remap_item, start_exp) == 8 &&
                      sizeof(shcpep_call_record) == 0x10 &&
                      SHC_OFFSETOF(shcpep_call_record, flags) == 4 &&
                      SHC_OFFSETOF(shcpep_call_record, reg_mask) == 8 &&
                      SHC_OFFSETOF(shcpep_call_record, label) == 12,
                  pep_lists);
SHC_STATIC_ASSERT(sizeof(union shcpep_stack_switch) == 4 &&
                      sizeof(shcpep_func_aux) == SHCPEP_AUX_SIZE &&
                      SHC_OFFSETOF(shcpep_func_aux, remap_list) == 0x18 &&
                      SHC_OFFSETOF(shcpep_func_aux, end_serial) == 0x20 &&
                      SHC_OFFSETOF(shcpep_func_aux, exit_sp_adjust) == 0x24 &&
                      SHC_OFFSETOF(shcpep_func_aux, r0_var_reg) == 0x28,
                  pep_frame);
SHC_STATIC_ASSERT(sizeof(shcpep_pool_entry) == SHCPEP_POOL_ENTRY_SIZE &&
                      SHC_OFFSETOF(shcpep_pool_table, buckets) == 0x0c,
                  pep_pool);
SHC_STATIC_ASSERT(sizeof(shcpep_flow_edge) == 8 &&
                      sizeof(shcpep_flow_block) == 0x28 &&
                      SHC_OFFSETOF(shcpep_flow_block, target) == 8 &&
                      SHC_OFFSETOF(shcpep_flow_block, preds) == 0x10 &&
                      SHC_OFFSETOF(shcpep_flow_block, live_in) == 0x14 &&
                      SHC_OFFSETOF(shcpep_flow_block, defs) == 0x1c &&
                      SHC_OFFSETOF(shcpep_flow_block, flags) == 0x24,
                  pep_graph);
#endif

#endif // SHCPEP_TYPES_H
