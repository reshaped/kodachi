// The .iop file, which R03 and later write for a request with iop_enabled set:
// what the inter-module optimizer may need to know of the code and data of a
// module. The assembler collects it as it encodes (r03/iop_collect.c), and
// writes it at the end (r03/iop.c and r03/iop_symbol_record.c).
//
// The file is a run of records, each a tag byte and its fields, then the end
// tag. A long has its most significant byte first. So has a short from R04 on,
// but R03 writes a short's low byte first. A name is a byte of its length, '_'
// and its characters. The byte counts the '_' and keeps the sum's low 8 bits,
// so a name of 255 characters has 0 there. The characters that follow are as
// many as its length modulo 256.
// A symbol without a name has the byte 0 alone.
#ifndef SHCASM_IOP_H
#define SHCASM_IOP_H

#include "shcasm_types.h"

#if SHC_RELEASE >= 5103

// The records' tags.
// The time of the compilation and the CPU.
#define SHCASM_IOP_TAG_HEADER 0x00
// A section of the object file that holds something.
#define SHCASM_IOP_TAG_SECTION 0x02
// A global, data or external symbol, with a function's registers and sites.
#define SHCASM_IOP_TAG_SYMBOL 0x04
// The calls a function makes.
#define SHCASM_IOP_TAG_CALLS 0x06
// An entry of a literal pool, or the two bytes that align its longwords.
#define SHCASM_IOP_TAG_POOL_ENTRY 0x0a
// A label, or a branch, return or trap without a register operand.
#define SHCASM_IOP_TAG_FLOW 0x0c
// A JMP, JSR, BSRF or BRAF.
#define SHCASM_IOP_TAG_INDIRECT 0x0e
// A MOV or MOVA that reads a literal pool.
#define SHCASM_IOP_TAG_POOL_REF 0x10
#define SHCASM_IOP_TAG_END 0x7f

// The bytes an output stream holds before it writes them out.
#define SHCASM_IOP_BUFFER_BYTES 1024

// A buffered output file.
typedef struct shcasm_output_stream {
    // The bytes of buf that aren't written out.
    short pos;
    short pad_02;
    char *buf;
    shc_file *fp;
} shcasm_output_stream;

// The kinds of indirect call and branch.
#define SHCASM_IOP_KIND_JSR 0
#define SHCASM_IOP_KIND_JMP 1
#define SHCASM_IOP_KIND_BSRF 2
#define SHCASM_IOP_KIND_BRAF 3

// What is collected of each kind of site, for the record whose tag has its
// name. Each has the output section's number and the offset in it first.
typedef struct iop_pool_entry {
    short section;
    int offset;
    // Both are 0 for the two bytes that align the longwords.
    unsigned char is_literal;
    unsigned char is_long;
    // Nothing sets it or reads it.
    int reserved;
    // From R04 on, 0 for those two bytes. R03 gives them the count of the
    // longword after them.
    short reference_count;
    struct iop_pool_entry *next;
} iop_pool_entry;

typedef struct iop_flow_site {
    short section;
    int offset;
#if SHC_RELEASE >= 5104
    short opcode;
    // 1 for a label that the expansion of a switch or a MOVA_FC added.
    char table_label;
#else
    unsigned char opcode;
#endif
    struct iop_flow_site *next;
} iop_flow_site;

typedef struct iop_indirect_branch {
    short section;
    int offset;
    unsigned char kind; // An SHCASM_IOP_KIND_ number.
    // The address of the literal that gives the target, once its pool is
    // written, or -1 for none.
    int literal_addr;
    // The address of the MOV that loads the target, or -1.
    int load_addr;
    // The literal's number, by which resolve_iop_literal finds its records.
    int literal_no;
    struct iop_indirect_branch *next;
} iop_indirect_branch;

typedef struct iop_pool_ref {
    short section;
    int offset;
    // Nonzero for a frame slot's displacement.
    unsigned char reads_frame;
    struct iop_pool_ref *next;
} iop_pool_ref;

// The sites, in the order they were collected.
typedef struct iop_pool_entry_list {
    iop_pool_entry *head;
    iop_pool_entry *tail;
    int count;
} iop_pool_entry_list;

typedef struct iop_flow_site_list {
    iop_flow_site *head;
    iop_flow_site *tail;
    int count;
} iop_flow_site_list;

typedef struct iop_indirect_branch_list {
    iop_indirect_branch *head;
    iop_indirect_branch *tail;
    int count;
} iop_indirect_branch_list;

typedef struct iop_pool_ref_list {
    iop_pool_ref *head;
    iop_pool_ref *tail;
    int count;
} iop_pool_ref_list;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(sizeof(shcasm_output_stream) == 0x0c &&
                      SHC_OFFSETOF(shcasm_output_stream, pos) == 0x00 &&
                      SHC_OFFSETOF(shcasm_output_stream, buf) == 0x04 &&
                      SHC_OFFSETOF(shcasm_output_stream, fp) == 0x08,
                  shcasm_iop_stream_layout);
#endif

// The bits of the special registers in the second long of a register mask. The
// first has R0 to R15 in its low half and FR0 to FR15 in its high half, and the
// second XF0 to XF15 in its low half.
#define SHCASM_IOP_MASK_MACL 0x01000000
#define SHCASM_IOP_MASK_MACH 0x02000000
#define SHCASM_IOP_MASK_PR 0x04000000
#define SHCASM_IOP_MASK_FPUL 0x08000000
#define SHCASM_IOP_MASK_FPSCR 0x10000000

// A request's fpu_precision, which is 0 where FPSCR decides.
#define SHCASM_PRECISION_SINGLE 1
#define SHCASM_PRECISION_DOUBLE 2

// The .iop file. g_iop_out points at
// g_iop_stream once open_iop_file opens it.
extern shcasm_output_stream g_iop_stream;
extern shcasm_output_stream *g_iop_out;
extern iop_pool_entry_list g_iop_pool_entries;
extern iop_flow_site_list g_iop_flow_sites;
extern iop_indirect_branch_list g_iop_indirect_branches;
extern iop_pool_ref_list g_iop_pool_refs;
#if SHC_RELEASE >= 5104
// The last branch that collect_iop_instruction gave an offset, or null.
extern iop_indirect_branch *g_iop_current_branch;
#endif
// A byte on its way to append_iop_bytes.
extern signed char g_iop_byte;
// The label ID of the function whose instructions are being encoded, and of the
// one whose pseudo-ops are being expanded, which runs ahead of it.
extern short g_iop_function_id;
extern short g_iop_function_label;
// The literal_no that the next indirect branch takes, or -1 for no literal.
extern int g_iop_literal_no;
// From R04 on, the newest literal's number.
extern int g_iop_last_literal_no;
// The literal_addr and the load_addr that the next indirect branch takes. The
// second is the address of the last MOV marked SHCASM_IOP_INDIRECT_BRANCH.
extern int g_iop_literal_addr;
extern int g_iop_load_addr;
// compute_iop_register_mask's result.
extern unsigned int g_iop_gp_mask;
extern unsigned int g_iop_fp_mask;

// The symbol whose record is being written: its index in g_symbol_base, its
// kind, its ID and its entry.
extern short g_iop_symbol_index;
extern short g_iop_symbol_kind;
extern short g_iop_symbol_id;
extern shcasm_sym_entry *g_iop_symbol;

// Collect rec, which is about to be encoded, by its opcode and its iop_flags.
// Its registers and its sites go to the function of g_iop_function_id. Before
// R04 it also adds an indirect branch to its list. From R04 on, the branch's
// expansion has added it, and here the next one listed gets its offset.
void SHC_CDECL collect_iop_instruction(shcasm_inst_record *rec);

// Add rec to g_iop_flow_sites if it is a label, or a branch, return or trap
// that names no register.
void SHC_CDECL collect_iop_opcode(shcasm_inst_record *rec);

// Add a pool entry at offset to list.
void SHC_CDECL append_iop_pool_entry(iop_pool_entry_list *list, short section,
                                     int offset, char is_literal, char is_long,
                                     short reference_count);
#if SHC_RELEASE >= 5104
// Add a site at offset to list.
void SHC_CDECL append_iop_flow_site(iop_flow_site_list *list, short section,
                                    int offset, int opcode, int table_label);

// Add an indirect branch of this kind to list, with g_iop_literal_no. From R04
// on, its offset is -1 until collect_iop_instruction reaches the branch.
void SHC_CDECL append_iop_indirect_branch(iop_indirect_branch_list *list,
                                          short section, int kind,
                                          int literal_addr, int load_addr);
#else
void SHC_CDECL append_iop_flow_site(iop_flow_site_list *list, short section,
                                    int offset, int opcode);
void SHC_CDECL append_iop_indirect_branch(iop_indirect_branch_list *list,
                                          short section, int offset, int kind,
                                          int literal_addr, int load_addr);
#endif

// Set literal_addr to address in every indirect branch that takes its target
// from the literal numbered literal_no.
void SHC_CDECL resolve_iop_literal(int literal_no, int address);

// Add a pool reference at offset to list.
void SHC_CDECL append_iop_pool_ref(iop_pool_ref_list *list, short section,
                                   int offset, int reads_frame);

// In the functions below, function_id is the label ID of the function that
// takes the registers or the site. An ID that names no symbol ends the run.

// Add the registers of an instruction to the function's masks: r2 and the index
// register i2, or r1 and i2 where there is no r2. An r1 of -1 adds nothing,
// whatever r2 is, and i1 goes unread.
void SHC_CDECL collect_iop_registers(int function_id, int r1,
                                     int i1, int r2, int i2);

// Set g_iop_gp_mask and g_iop_fp_mask to reg's bit alone, or to 0 where reg is
// a DR, FV, XD, XMTRX, SR, GBR or VBR, or -1.
void SHC_CDECL compute_iop_register_mask(signed char reg);

// Add the site of a register's save, or of its restore. special is 1 for PR.
void SHC_CDECL append_iop_register_push(int function_id, int offset,
                                        int special);
void SHC_CDECL append_iop_register_pop(int function_id, int offset,
                                       int special);

// Add the address of a frame slot's displacement, in a literal or in an
// instruction. flag is nonzero for a displacement of 0 or more. A flag of 0
// adds nothing, and neither does an offset the function already has.
void SHC_CDECL append_iop_literal_use(int function_id, int offset,
                                      int flag);

// Add the site of an instruction marked SHCASM_IOP_BANK_MOVE: one of the FMOVs
// that EXTLD and EXTST expand to, or the ADD that EXTST starts with.
void SHC_CDECL append_iop_bank_move(int function_id, int offset);

// Add the site of an instruction whose precision FPSCR decides.
void SHC_CDECL append_iop_fp_instruction(int function_id,
                                         int offset);

// Empty the four lists, and start the numbers at 0.
void SHC_CDECL init_iop_tables(void);

// Write the whole file to the request's iop_path. A failed open or close
// reports its message against the source file and exits with
// SHCASM_EXIT_FATAL. A failed write passes unseen, as flush_iop_bytes says.
void SHC_CDECL emit_iop_file(void);

// Open the request's iop_path for writing.
void SHC_CDECL open_iop_file(void);

// Write the header: the request's timestamp as YYMMDDhhmmss, 1 if the request
// optimizes or 0, and the CPU.
void SHC_CDECL emit_iop_header(void);

// The .iop writer's own copy of month_name_to_digits, whose contract is in
// shcasm_sysrof.h.
void SHC_CDECL iop_month_name_to_digits(char *dst,
                                        const char *src);

// Write a record for each part of each section that isn't empty: the output
// section's number and the bit of its kind. A section with no aux has none.
void SHC_CDECL emit_iop_sections(void);

// Write the record of every symbol from SHC_AS_CONST_LABEL to
// SHC_AS_FUNCTION.
void SHC_CDECL emit_iop_symbol_records(void);

// Write g_iop_symbol's record, and return 0. It has the symbol's section and
// address, which are -1 and 0 for an external one, its name, flags and type. A
// data symbol's has its size, or the register that #pragma global_register
// gives it. A function's goes on with the registers it saves, those it uses,
// and the sites the collectors gave it.
short SHC_CDECL emit_iop_symbol_record(void);

// Write the calls of every function in the symbol table.
void SHC_CDECL emit_iop_call_records(void);

// Write g_iop_symbol's calls, last in the symbol stream first: the function's
// name, their count, then each call's flags byte, reg_mask, flags and callee's
// name.
void SHC_CDECL emit_iop_call_record(void);

// Write a record for each item of one list. From R04 on, an indirect branch
// whose literal_addr or load_addr is -1 writes -1 for both.
void SHC_CDECL emit_iop_pool_entries(void);
void SHC_CDECL emit_iop_flow_sites(void);
void SHC_CDECL emit_iop_indirect_branches(void);
void SHC_CDECL emit_iop_pool_refs(void);

// Write the record that ends the file.
void SHC_CDECL emit_iop_end(void);

// Write out what is left in the buffer, and close the file.
void SHC_CDECL close_iop_file(void);

// Write the low 16 bits of value, in the order the file's head gives, or all of
// it, most significant byte first.
void SHC_CDECL write_iop_short(int value);
void SHC_CDECL write_iop_long(int value);

// Write the low byte of value.
#define SHCASM_IOP_BYTE(value)                                                 \
    {                                                                          \
        g_iop_byte = (unsigned char)(value);                                   \
        append_iop_bytes(g_iop_out, &g_iop_byte, 1);                           \
    }

// Append size bytes at src to out,
// writing its buffer out each time it fills.
void SHC_CDECL append_iop_bytes(shcasm_output_stream *out,
                                const void *src, int size);

// Write out what out's buffer holds, and empty it. Only a write that returns 0
// reports SHCASM_MSG_IOP_WRITE_FAILED. write_file_bytes returns -1 for a failed
// one, so a failure passes unseen here.
void SHC_CDECL flush_iop_bytes(shcasm_output_stream *out);

#endif // SHC_RELEASE >= 5103

#endif // SHCASM_IOP_H
