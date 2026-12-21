// The types and numbers SHCASM's sources share. SHCASM writes what the compiler
// was asked for, a SYSROF object file or assembly source. It reads the symbol
// stream, .asa or .asb, and lays the code out from .ofa or .ofb and from .lit.
// Then it schedules and expands the instructions of .sua or .sub. A listing can
// go with either output, and from R03 on an inter-module profile, .iop.
#ifndef SHCASM_TYPES_H
#define SHCASM_TYPES_H

#include "shc_backend.h"
#include "shc_cmn_wire.h"

// A zero in the Windows map's [names] section emits this declaration.
// Declare the tag here first so VC4 sees a familiar name each time and
// leaves its identifier count alone.
struct shc_no_names;

// shc_cmn_info.cpu. The SH-2E and the SH-3E have the numbers of the SH-2 and
// the SH-3, and set SHCASM_FPU_PRESENT in fpu_flags.
#define SHCASM_CPU_SH1 0
#define SHCASM_CPU_SH2 1
#define SHCASM_CPU_SH3 2
#define SHCASM_CPU_SH4 4

#define SHCASM_FPU_SINGLE 0x01
#define SHCASM_FPU_DOUBLE 0x02
#define SHCASM_FPU_MASK (SHCASM_FPU_SINGLE | SHCASM_FPU_DOUBLE)
#define SHCASM_FPU_PRESENT 0x04

#define SHCASM_IS_SH3E(req)                                                    \
    ((req)->cpu == SHCASM_CPU_SH3 && ((req)->fpu_flags & SHCASM_FPU_PRESENT))

// What shc_cmn_info.code_mode asks for.
#define SHCASM_OUTPUT_OBJECT 1
#define SHCASM_OUTPUT_SOURCE 2

// Indexes into g_output_channels. The spool carries layout's size decisions to
// expansion.
#define SHCASM_CHANNEL_SPOOL 0
#define SHCASM_CHANNEL_OBJECT 1
#define SHCASM_CHANNEL_TEXT 2
#define SHCASM_CHANNEL_LISTING 3
#define SHCASM_CHANNEL_COUNT 4

// The four kinds of data a section holds. They index its sizes, alignments,
// location counters and output section numbers.
#define SHCASM_CODE 0
#define SHCASM_CONST 1
#define SHCASM_DATA 2
#define SHCASM_BSS 3
#define SHCASM_SECTION_KINDS 4

// The request's $G0 section, which #pragma gbr_base fills. R10's list has the
// default section's "$8" twin before it.
#if SHC_RELEASE == 5010
#define SHCASM_G0_SECTION(req) ((req)->section_list->next->next)
#else
#define SHCASM_G0_SECTION(req) ((req)->section_list->next)
#endif

// The assembler's own state for a section of the request.
#define SHCASM_SECTION_OBJ(sec) ((shcasm_section_obj *)(sec)->aux)

// Bits of shc_cmn_info.list_flags, from -show.
#define SHCASM_LIST_SOURCE 0x0001
#define SHCASM_LIST_OBJECT 0x0002
#define SHCASM_LIST_INCLUDE 0x0008
#define SHCASM_LIST_EXPANSION 0x0010
#define SHCASM_LIST_SHOW_SOURCE (SHCASM_LIST_SOURCE | SHCASM_LIST_EXPANSION)

// Bits of shc_cmn_info.extra_back, from -extra=back. SHCASM_FORCE_ASB or
// SHCASM_FORCE_ASA alone picks that symbol stream. With both or neither, the
// stream is .asb with optimization and .asa without.
#define SHCASM_FORCE_ASB 0x0040
#define SHCASM_NO_SIGNAL_HANDLERS 0x0400
#define SHCASM_FORCE_ASA 0x2000
#define SHCASM_SOURCE_COMMENTS 0x4000

// Bits of shc_cmn_info.extra_assembler, from -extra=asm.
// Neither scheduler runs.
#define SHCASM_NO_SCHEDULING 0x0001
#define SHCASM_TRACE_LAYOUT 0x0002
#define SHCASM_COMMENT_SOURCE_LINE 0x0004
#define SHCASM_TRACE_SCHEDULER 0x0008
// R10's one bit does both: the pipeline scheduler issues by groups, and FADD,
// FSUB, FMUL and FDIV are expanded.
#define SHCASM_R10_SCHEDULE_BY_GROUP 0x0040
#define SHCASM_R10_EXPAND_FLOAT_OPS 0x0040
#define SHCASM_R10_DELAYED_CONDS 0x0100
#define SHCASM_R10_PREFIX_SHIFTS 0x0200
#define SHCASM_NOP_AFTER_R0_MOVE 0x0400
#define SHCASM_CODE_ALIGN32 0x0800
#define SHCASM_SYNTHESIZE_IMMEDIATE 0x1000
#define SHCASM_DELAYED_CONDITIONALS 0x2000

// shc_cmn_info.abs16, from -abs16: the runtime helpers or every symbol.
#define SHCASM_ABS16_RUN 0x01
#define SHCASM_ABS16_ALL 0x02

// The runtime helpers have symbol IDs 1 to SHCASM_LAST_RUNTIME_SYMBOL. The IDs
// of the program's symbols follow: each is its number in the .db1, .db2 and
// .reg files plus SHCASM_LAST_RUNTIME_SYMBOL. R10 has two helpers fewer.
#if SHC_RELEASE == 5010
#define SHCASM_LAST_RUNTIME_SYMBOL 0xb4
#else
#define SHCASM_LAST_RUNTIME_SYMBOL 0xb6
#endif
// A set of helpers, with helper 1 at the first byte's top bit. A table indexed
// by a helper's ID has an entry for each bit.
#define SHCASM_RUNTIME_BITMAP_BYTES 32
#define SHCASM_RUNTIME_INDEX_SLOTS 256

// The last registers of the XF and XD banks.
#define SHCASM_REG_XF15 0x4f
#define SHCASM_REG_XD14 0x5e

// Registers past SHC_REG_FPSCR in g_register_names and g_ss_reg_names.
// R10's g_register_names lacks FP.
#define SHCASM_REG_TBIT 0x6d
#define SHCASM_REG_SSR 0x71
#define SHCASM_REG_SPC 0x72
#define SHCASM_REG_TRA 0x73

// Opcodes that SHC_OP_* doesn't name. Operands start at
// SHCASM_OP_FIRST_HAS_EA, and machine instructions at
// SHCASM_OP_FIRST_MACHINE.
#define SHCASM_OP_FIRST_MACHINE 0x40
#define SHCASM_OP_FIRST_HAS_EA 0x20
#define SHCASM_OP_DIV0S 0x75
#define SHCASM_OP_DIV0U 0x76
#define SHCASM_OP_R10_DUMMY 0x2d

// The access width after SHC_SIZE_LONG: a 64-bit FMOV on the SH-4, or double
// precision in an FPRSET.
#define SHCASM_SIZE_QUAD 3

// Bits of a record's flags. A branch with SHCASM_HAS_DELAY_SLOT counts its
// slot's first halfword in its own size. The instruction in the slot has
// SHCASM_IN_DELAY_SLOT, and counts only the bytes it adds past that. The layout
// records of MOV_LOC, MOVA_LC, MOVI, FMOV_IMM and FPRSET keep that bit in
// flags2. SHCASM_EMIT_POOL_AFTER has the emitter write the literal pool after
// the instruction. The schedulers move nothing across an instruction with
// SHCASM_SCHEDULE_BARRIER, the first bit under another name.
#define SHCASM_HAS_DELAY_SLOT 0x80
#define SHCASM_SCHEDULE_BARRIER SHCASM_HAS_DELAY_SLOT
#define SHCASM_IN_DELAY_SLOT 0x40
#define SHCASM_EMIT_POOL_AFTER 0x10
#define SHCASM_CALL_ADJUSTS_SP 0x04

// Bits of an instruction record's flags2. SHCASM_MOV_LOC_STORE makes a MOV_LOC
// store op1's register to op2's frame slot, and not load it. SHCASM_ZERO_EXTEND
// makes a MOVI of a byte or word zero-extend its result. A layout record has
// the first in its flags. relax_movi_record looks for the second there too, but
// nothing sets it on a MOVI's.
#define SHCASM_MOV_LOC_STORE 0x80
#define SHCASM_ZERO_EXTEND 0x40

// A branch, and an operand that is relative to PC, count from the instruction's
// address plus this.
#define SHCASM_PC_BIAS 4

// @(disp,Rn) reaches Rn plus 0 to 15 steps of the access width.
#define SHCASM_DISP4_STEPS 16
#define SHCASM_FITS_DISP4(disp, size)                                          \
    ((disp) > 0 && (disp) < (SHCASM_DISP4_STEPS << (size)))

// What a MOV or an ADD takes as an immediate, and what a word of a literal pool
// holds.
#define SHCASM_FITS_BYTE(value) ((value) >= -128 && (value) <= 127)
#define SHCASM_FITS_WORD(value) ((value) >= -32768 && (value) <= 32767)

// What an FPRSET does to FPSCR: it clears PR, the precision, and SZ, the
// transfer size. Then it sets PR for double precision.
#define SHCASM_FPSCR_PR 0x00080000
#define SHCASM_FPSCR_CLEAR_PR_SZ 0xffe7ffff

// The bits of 16.0f, which R10 expands and sizes FMUL and FDIV with.
#define SHCASM_FLOAT_SIXTEEN 0x41800000

// The bytes that an inline assembly block of declared size 0 gets, in layout
// and in emission.
#define SHCASM_ASM_RESERVE 4096

// The emitter flushes the staged relocations once g_section_data_bytes and the
// margin together pass the limit.
#define SHCASM_RELOC_FLUSH_MARGIN 0x200
#define SHCASM_RELOC_FLUSH_LIMIT 0x800

// The rows and columns of the tables of MOV_LOC's code size. A row is a way to
// reach the frame slot. With R0 as the scratch register, a wide displacement
// goes in R0 for @(R0,R15). Any other scratch register takes the whole address.
// A column is the width, the direction and the register's bank.
#define SHCASM_R0_WIDE 0
#define SHCASM_R0_IMM8 1
#define SHCASM_R0_DISP4 2
#define SHCASM_R0_ZERO 3
#define SHCASM_SCRATCH_IMM8 4
#define SHCASM_SCRATCH_DISP4 5
#define SHCASM_SCRATCH_ZERO 6
#define SHCASM_SCRATCH_WIDE 7

#define SHCASM_LOAD_BYTE 0
#define SHCASM_LOAD_WORD 1
#define SHCASM_LOAD_LONG 2
#define SHCASM_STORE_BYTE 3
#define SHCASM_STORE_WORD 4
#define SHCASM_STORE_LONG 5
#define SHCASM_LOAD_FR 6
#define SHCASM_STORE_FR 7

// From R03 on, bits of a record's iop_flags[0], which say what the .iop file
// collects from the instruction.
#define SHCASM_IOP_ADDED_LABEL 0x01
#define SHCASM_IOP_INDIRECT_BRANCH 0x02
#define SHCASM_IOP_FRAME_POOL_REF 0x04
#define SHCASM_IOP_POOL_REF 0x08
#define SHCASM_IOP_BANK_MOVE 0x10
#define SHCASM_IOP_POSITIVE_FRAME_LIT 0x20
#define SHCASM_IOP_LITERAL_SITE 0x40
#define SHCASM_IOP_SAVE_RESTORE 0x80

// The kind of the label that relaxation creates for a literal pool. The stream
// has no symbol of this kind.
#define SHCASM_SYM_POOL_LABEL 15

// Bits of a symbol's attr_flags, from the pragmas that name it. gbr_base puts
// it in $G0 and gbr_base1 in $G1, and either addresses it from GBR.
// SHCASM_SYM_ATTR_ABS16 gives it a 16-bit address.
#define SHCASM_SYM_ATTR_G0 0x01
#define SHCASM_SYM_ATTR_G1 0x02
#define SHCASM_SYM_ATTR_GBR_MASK (SHCASM_SYM_ATTR_G0 | SHCASM_SYM_ATTR_G1)
#define SHCASM_SYM_ATTR_NOREGSAVE 0x04
#define SHCASM_SYM_ATTR_NOREGALLOC 0x08
#define SHCASM_SYM_ATTR_REGSAVE 0x10
#define SHCASM_SYM_ATTR_ABS16 0x20

// In a symbol's scope_flags, beside the stream's SHC_AS_FLAGS: the debug
// writer marks a symbol that the .dwi file gets.
#define SHCASM_SYM_IN_DWI 0x10

// The reg_no of a symbol that memory holds, as most are.
#define SHCASM_SYM_IN_MEMORY (-1)

// A type_code's kind bits. The stream follows a structure's or an array's type
// code with its size.
#define SHCASM_TYPE_KIND_MASK 0xe0
#define SHCASM_TYPE_STRUCT 0x60
#define SHCASM_TYPE_ARRAY 0x80

// The sizes of the hash tables and of what is allocated in blocks.
#define SHCASM_SYMBOL_HASH_SIZE 1021
#define SHCASM_CHUNK_SYMBOLS 32
#define SHCASM_LAST_LABEL_NO 0x7fff
#define SHCASM_LITERAL_BUCKETS 127
#define SHCASM_POOL_BYTES 0x400
#define SHCASM_POOL_CLASSES 32

// The exit codes, and the first numbers of the messages that end the run as
// fatal and as internal errors.
#define SHCASM_EXIT_ERROR SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_ERROR)
#define SHCASM_EXIT_FATAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL)
#define SHCASM_EXIT_INTERNAL SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERNAL)
#define SHCASM_EXIT_INTERRUPT SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_INTERRUPT)
#define SHCASM_EXIT_FATAL_SIGNAL                                               \
    SHC_STAGE_EXIT_CODE(SHC_STAGE_STATUS_FATAL_SIGNAL)

#define SHCASM_FIRST_FATAL_MESSAGE 3000
#define SHCASM_FIRST_INTERNAL_MESSAGE 4000

// SHCASM's own messages. shc_cmn_wire.h has those that the stages share.
#define SHCASM_MSG_SECTION_NAME_TOO_LONG 2710
#define SHCASM_MSG_ADDEND_OUT_OF_RANGE 2712
#define SHCASM_MSG_NO_LABEL_NUMBER 3016
#define SHCASM_MSG_MISALIGNED_DISPLACEMENT 3100
#define SHCASM_MSG_SECTION_OVERFLOW 3201
#define SHCASM_MSG_TOO_MANY_LINE_ENTRIES 3202
#define SHCASM_MSG_UNBREAKABLE_LINE 3203
#define SHCASM_MSG_FRAME_OVERFLOW 3204
#define SHCASM_MSG_NO_SIZE_CLASS 4840
#define SHCASM_MSG_NOT_IN_CHUNK 4842
#define SHCASM_MSG_FREED_TWICE 4843
#define SHCASM_MSG_NO_SUCH_SECTION 4845
#define SHCASM_MSG_LITERAL_COUNT 4850
#define SHCASM_MSG_SHARED_PIC_LITERAL 4851
#define SHCASM_MSG_BAD_SYMBOL_RECORD 4890
#define SHCASM_MSG_BAD_SYMBOL_ATTR 4891
#define SHCASM_MSG_UNKNOWN_SYMBOL_KIND 4892
#define SHCASM_MSG_UNKNOWN_RECORD 4893
#define SHCASM_MSG_NO_SUCH_OPERAND 4894
#define SHCASM_MSG_UNKNOWN_PSEUDO_OP 4895
#define SHCASM_MSG_UNKNOWN_OPERAND_MODE 4896
#define SHCASM_MSG_BAD_OPERAND_SIZE 4897
#define SHCASM_MSG_IMMEDIATE_SIZE 4898
#define SHCASM_MSG_LABEL_REF_MISSING 4899
#define SHCASM_MSG_LOAD_REQUEST_FAILED 4900
#define SHCASM_MSG_STORE_REQUEST_FAILED 4901
#define SHCASM_MSG_PATH_MISSING 4910
#define SHCASM_MSG_INLINE_ASM_IN_OBJECT 4911
#define SHCASM_MSG_NO_INSTRUCTION_FORMAT 4920
#define SHCASM_MSG_ODD_DISPLACEMENT 4921
#define SHCASM_MSG_OUT_OF_RANGE 4922
#define SHCASM_MSG_BAD_OPERAND 4923
#define SHCASM_MSG_NARROW_RELOC_DATA 4924
#define SHCASM_MSG_BAD_ALIGNMENT_FILL 4925
#define SHCASM_MSG_PRED_COUNT_NEGATIVE 4930
#define SHCASM_MSG_UNKNOWN_SIZE_KIND 4932
#define SHCASM_MSG_NO_POOL_LITERAL 4940
#define SHCASM_MSG_BAD_POOL_SIZE_KIND 4941
#define SHCASM_MSG_SEEK_FAILED 4950
#define SHCASM_MSG_UNKNOWN_DEBUG_RECORD 4951
#define SHCASM_MSG_FILE_NUMBER_MISSING 4952
#define SHCASM_MSG_EXPRESSION_OVERFLOW 4960
#define SHCASM_MSG_NO_SUCH_SYMBOL 4970
#define SHCASM_MSG_G0_START_LOOKUP 4971
#define SHCASM_MSG_UNKNOWN_LAYOUT_TAG 4980
#define SHCASM_MSG_MISSING_SWITCH_ENTRY 4981
#define SHCASM_MSG_IOP_WRITE_FAILED 4999

// What shc_cmn_section.aux points at: the section's numbers in the output, its
// location counters and its offsets in the object file, by section kind. Then
// come the bytes that layout's two passes have saved in its code.
typedef struct shcasm_section_obj {
    short sec_num[SHCASM_SECTION_KINDS];
    int loc[SHCASM_SECTION_KINDS];
    int obj_off[SHCASM_SECTION_KINDS];
    unsigned int shrink_pass0;
    unsigned int shrink_pass1;
} shcasm_section_obj;

// A label ID as the backend stream holds it.
typedef struct shcasm_label_bytes {
    char low;
    char high;
} shcasm_label_bytes;

// One or two terms of a sum of labels. A positive ID adds its symbol, and a
// negative one subtracts the symbol of its magnitude. A sym2 of 0 is no term.
// In an operand's only node, a sym2 of SHC_LABEL_GBR_BASE subtracts the start
// of $G0. The immediate and memory encoders take it as a request for a
// relocation against the symbol.
typedef struct shcasm_label_ref {
    struct shcasm_label_ref *next;
    short sym1;
    short sym2;
} shcasm_label_ref;

// An instruction's operand. mode_flags holds the SHC_EA_* mode, and
// SHC_EA_VOLATILE for a volatile access. A reg or index_reg of -1 means the
// operand has none.
typedef struct shcasm_ea_operand {
    char mode_flags;
    signed char reg;
    signed char index_reg;
    char pad_03;
    int offset;
    shcasm_label_ref *labels;
} shcasm_ea_operand;
#define SHCASM_EA_MODE(ea) ((ea)->mode_flags & SHC_EA_MODE_MASK)

// An instruction or pseudo-op, from the stream through expansion and the
// schedulers to the emitter. Copies of a record share its operands, which the
// emitter frees. stmt_id is the serial of the statement the code comes from, or
// 0 for none. On a CTBL record, file_no counts the table's 4-byte entries. The
// opcode says which members of u1 and u2 hold.
typedef struct shcasm_inst_record {
    char opcode;
    char flags;
    char flags2;
    char scratch_reg;
#if SHC_RELEASE >= 5103
    char iop_flags[4];
#endif
    int stack_adj;
    int stmt_id;
    short file_no;
    unsigned short line_no;
    union {
        shcasm_ea_operand *op1;
        short label_id;
        int switch_min;
        char stmt_kind;
        int inline_offset;
    } u1;
    union {
        shcasm_ea_operand *op2;
        int switch_count;
        int inline_size;
        unsigned int inline_bytes;
    } u2;
} shcasm_inst_record;

// An instruction's or a layout record's opcode. The char that holds it can be
// signed.
#define SHCASM_OPCODE(rec) ((rec)->opcode & 0xff)

// A change to R15 that no immediate operand shows, such as a register's or a
// runtime helper's. Expansion and emission queue these on g_debug_sp_list in
// instruction order, and track_debug_prolog_sp_change takes them.
typedef struct shcasm_sp_adjustment {
    struct shcasm_sp_adjustment *next;
    int value;
} shcasm_sp_adjustment;

struct shcasm_relax_record;

// A symbol, from the symbol stream or created while SHCASM runs. Through u24,
// layout's pass zero chains a label's records. Once a literal pool is placed,
// its label holds the address of the pool's longwords there.
typedef struct shcasm_sym_entry {
    char kind;        // SHC_AS_* or SHCASM_SYM_POOL_LABEL.
    char scope_flags; // SHC_AS_FLAGS bits and SHCASM_SYM_IN_DWI.
    char attr_flags;  // SHCASM_SYM_ATTR_* bits.
    char reg_no;      // The register that holds it, or -1 for none.
    char pad_04;
    unsigned char extra_flags;
    union {
        short id;
        char bytes[2];
    } sym_id;
#if SHC_RELEASE >= 5103
    unsigned char extra_kind;
    unsigned char type_code;
    short pad_0a;
    int type_value; // A structure's or an array's size.
#endif
    union {
        int value;
        char bytes[4];
    } addr;
    char *name;
    short aux_index; // A function's index in g_aux_record_table.
    short pad_12;
    struct shcasm_sym_entry *hash_next;
    union {
        short id;
        char bytes[2];
    } section;
    short section_num;  // The output section's number.
    unsigned int order; // Its place in the symbol stream, from 1.
    int pad_20;
    union {
        struct shcasm_relax_record *record_list;
        int long_pool_addr;
    } u24;
    int obj_index; // Its import or export number in the object file.
} shcasm_sym_entry;

// A block of the symbols that SHCASM creates, listed from
// g_created_symbol_chunks. Only the first block's total_count is kept: it
// counts the entries of every block.
typedef struct shcasm_sym_chunk {
    short count;
    short total_count;
    struct shcasm_sym_chunk *next;
    shcasm_sym_entry entries[SHCASM_CHUNK_SYMBOLS];
} shcasm_sym_chunk;

// The statements over which scratch_reg holds var_reg's variable, both ends
// included. SHCPEP applies these lists. SHCASM reads a function's into
// remap_list in reverse, and nothing uses it there.
typedef struct shcasm_remap_range {
    struct shcasm_remap_range *next;
    unsigned char var_reg;
    unsigned char scratch_reg;
    unsigned char pad_06[2];
    unsigned int start_exp;
    unsigned int end_exp;
} shcasm_remap_range;

#if SHC_RELEASE >= 5103
// A call that a function makes. The list has a function's calls in the reverse
// of the symbol stream's order, and so does the .iop file.
typedef struct shcasm_aux_call {
    struct shcasm_aux_call *next;
    unsigned int flags;
    unsigned int reg_mask;
    unsigned short label;
} shcasm_aux_call;

// What the encoder collects in a function for the IOP file: where the function
// saves and restores registers, with is_pr for PR, where it uses frame
// literals, its moves of the other FPU bank and its FPU instructions.
typedef struct iop_register_use {
    int offset;
    int is_pr;
    struct iop_register_use *next;
} iop_register_use;

typedef struct iop_literal_use {
    int offset;
    unsigned char flag;
    struct iop_literal_use *next;
} iop_literal_use;

typedef struct iop_location {
    int offset;
    struct iop_location *next;
} iop_location;

typedef struct iop_register_uses {
    iop_register_use *head;
    iop_register_use *tail;
    int count;
} iop_register_uses;

typedef struct iop_literal_uses {
    iop_literal_use *head;
    iop_literal_use *tail;
    int count;
} iop_literal_uses;

typedef struct iop_locations {
    iop_location *head;
    iop_location *tail;
    int count;
} iop_locations;

typedef struct shcasm_iop_function {
    unsigned int gp_mask;
    unsigned int fp_mask;
    int has_pushes;
    iop_register_uses *pushes;
    int has_pops;
    iop_register_uses *pops;
    int has_literals;
    iop_literal_uses *literals;
    int has_bank_moves;
    iop_locations *bank_moves;
    int has_fp;
    iop_locations *fp;
    int field_78;
} shcasm_iop_function;
#endif

// A function's frame, from the symbol stream. A symbol's aux_index gives its
// place in g_aux_record_table. The sizes are in bytes.
typedef struct shcasm_aux_rec {
    int frame_size;
    short save_mask_gp; // The saved registers, bit n for Rn.
    short save_mask_fp; // The saved registers, bit n for FRn.
    char sys_mask;      // SHC_SAVE_FPUL and SHC_SAVE_FPSCR.
    char pad_09;
    short flags;   // SHC_AUX_* bits.
    int max_frame; // frame_size plus the peak of what the code pushes.
    union {
        int int_val;
        short sym_id;
    } u10; // An interrupt function's stack, as SHC_AUX_SP_MASK says.
    unsigned short remap_count; // The stream holds one byte of it.
    unsigned char trapa_vec;    // SHC_AUX_TRAPA_EXIT's vector.
    char mac_mask;              // SHC_SAVE_MACL and SHC_SAVE_MACH.
    shcasm_remap_range *remap_list;
    int prolog_count;         // Its entries in g_dbg_prolog_stream.
    int end_serial;           // Its last statement's serial.
    int exit_sp_adjust;       // What its exit adds to R15 past the frame.
    unsigned char r0_var_reg; // The register its entry copies to R0, or
                              // 0xff.
#if SHC_RELEASE >= 5103
    char pad_29;
    short call_count;
    shcasm_aux_call *calls;
#else
    char pad_29[3];
#endif
    char rtlib_bits[SHC_AS_ROUTINE_BYTES];
    char pad_43;
#if SHC_RELEASE >= 5103
    shcasm_iop_function iop;
#endif
} shcasm_aux_rec;

// The bits of R0 or FR0, and of R15 or FR15, in a save mask.
#define SHCASM_SAVES_REG0 0x0001
#define SHCASM_SAVES_REG15 0x8000

// Whether a function switches to a stack of its own on entry.
#define SHCASM_SWITCHES_STACK(aux)                                             \
    (((aux).flags & SHC_AUX_INTERRUPT) && ((aux).flags & SHC_AUX_SP_MASK))

// A literal awaiting its pool: value plus the terms of labels, a copy of its
// own. next gives the order of emission, and hash_next the bucket's chain.
typedef struct shcasm_pool_literal {
    struct shcasm_pool_literal *next;
    struct shcasm_pool_literal *hash_next;
    int value;
#if SHC_RELEASE >= 5103
    short reference_count;
#if SHC_RELEASE >= 5104
    unsigned char iop_flags;
    unsigned char pad_0f;
#else
    short pad_0e;
#endif
    int literal_no;
#endif
    shcasm_label_ref *labels;
} shcasm_pool_literal;

typedef struct shcasm_literal_table {
    shcasm_pool_literal *head;
    shcasm_pool_literal *tail;
    int count;
    shcasm_pool_literal *buckets[SHCASM_LITERAL_BUCKETS];
} shcasm_literal_table;

// pool_alloc's chunk for blocks of one size. SHCASM_POOL_BYTES bytes of blocks
// follow the header. free_list chains the blocks freed, and free_ptr is the
// next block that was never given out.
typedef struct shcasm_pool_chunk {
    struct shcasm_pool_chunk *next;
    char *free_ptr;
    char *end;
    void *free_list;
    int free_count;
} shcasm_pool_chunk;

// A block size and the chunks that serve it.
typedef struct shcasm_pool_class_entry {
    short elem_size;
    short pad_02;
    shcasm_pool_chunk *chunks;
} shcasm_pool_class_entry;

// A table of block sizes, listed from g_pool_size_classes.
typedef struct shcasm_pool_class_block {
    short count;
    short pad_02;
    struct shcasm_pool_class_block *next;
    shcasm_pool_class_entry entries[SHCASM_POOL_CLASSES];
} shcasm_pool_class_block;

// An output channel or the spool. The buffer runs from start to end, with cur
// at the next byte. spilled is 1 once the file fp backs the buffer.
typedef struct shcasm_output_channel {
    char *start;
    char *end;
    char *cur;
    short spilled;
    short flags;
    short buf_size;
    short pad_12;
    shc_file *fp;
    char *mode;
} shcasm_output_channel;

// The array and comparison that sort_array hands to quicksort_range.
typedef struct shcasm_sort_ctx {
    char *base;
    int elem_size;
    int(SHC_CDECL *compare)(const void *a, const void *b);
} shcasm_sort_ctx;

#if defined(_M_IX86) || defined(__i386__)
#if SHC_RELEASE >= 5103
#define SHCASM_INST_RECORD_SIZE 0x1c
#define SHCASM_SYM_ENTRY_SIZE 0x34
#define SHCASM_SYM_CHUNK_SIZE 0x688
#define SHCASM_AUX_REC_SIZE 0x7c
#define SHCASM_POOL_LITERAL_SIZE 0x18
#define SHCASM_SYM_EXTRA 8
#define SHCASM_REC_EXTRA 4
#else
#define SHCASM_INST_RECORD_SIZE 0x18
#define SHCASM_SYM_ENTRY_SIZE 0x2c
#define SHCASM_SYM_CHUNK_SIZE 0x588
#define SHCASM_AUX_REC_SIZE 0x44
#define SHCASM_POOL_LITERAL_SIZE 0x10
#define SHCASM_SYM_EXTRA 0
#define SHCASM_REC_EXTRA 0
#endif

SHC_STATIC_ASSERT(
    sizeof(shcasm_section_obj) == 0x30 &&
        SHC_OFFSETOF(shcasm_section_obj, loc) == 0x08 &&
        SHC_OFFSETOF(shcasm_section_obj, obj_off) == 0x18 &&
        SHC_OFFSETOF(shcasm_section_obj, shrink_pass0) == 0x28 &&
        SHC_OFFSETOF(shcasm_section_obj, shrink_pass1) == 0x2c &&
        sizeof(shcasm_label_bytes) == 0x02 &&
        sizeof(shcasm_label_ref) == 0x08 && sizeof(shcasm_ea_operand) == 0x0c &&
        SHC_OFFSETOF(shcasm_ea_operand, offset) == 0x04 &&
        SHC_OFFSETOF(shcasm_ea_operand, labels) == 0x08 &&
        sizeof(shcasm_inst_record) == SHCASM_INST_RECORD_SIZE &&
        SHC_OFFSETOF(shcasm_inst_record, file_no) == 0x0c + SHCASM_REC_EXTRA &&
        SHC_OFFSETOF(shcasm_inst_record, u1) == 0x10 + SHCASM_REC_EXTRA &&
        SHC_OFFSETOF(shcasm_inst_record, u2) == 0x14 + SHCASM_REC_EXTRA &&
        sizeof(shcasm_sp_adjustment) == 0x08 &&
        sizeof(shcasm_sym_entry) == SHCASM_SYM_ENTRY_SIZE &&
        SHC_OFFSETOF(shcasm_sym_entry, sym_id) == 0x06 &&
        SHC_OFFSETOF(shcasm_sym_entry, addr) == 0x08 + SHCASM_SYM_EXTRA &&
        SHC_OFFSETOF(shcasm_sym_entry, aux_index) == 0x10 + SHCASM_SYM_EXTRA &&
        SHC_OFFSETOF(shcasm_sym_entry, section) == 0x18 + SHCASM_SYM_EXTRA &&
        SHC_OFFSETOF(shcasm_sym_entry, u24) == 0x24 + SHCASM_SYM_EXTRA &&
        sizeof(shcasm_sym_chunk) == SHCASM_SYM_CHUNK_SIZE &&
        sizeof(shcasm_remap_range) == 0x10 &&
        sizeof(shcasm_aux_rec) == SHCASM_AUX_REC_SIZE &&
        SHC_OFFSETOF(shcasm_aux_rec, remap_list) == 0x18 &&
        SHC_OFFSETOF(shcasm_aux_rec, r0_var_reg) == 0x28 &&
        sizeof(shcasm_pool_literal) == SHCASM_POOL_LITERAL_SIZE &&
        sizeof(shcasm_literal_table) == 0x208 &&
        sizeof(shcasm_pool_chunk) == 0x14 &&
        sizeof(shcasm_pool_class_block) == 0x108 &&
        sizeof(shcasm_output_channel) == 0x1c &&
        SHC_OFFSETOF(shcasm_output_channel, fp) == 0x14 &&
        sizeof(shcasm_sort_ctx) == 0x0c,
    shcasm_core_layouts);
#endif

#endif // SHCASM_TYPES_H
