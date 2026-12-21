// SUA, the instruction records SHCGEN writes and SHCPEP reads: sua_writer.c,
// write_sua_pseudo.c for the pseudo-instructions and write_sua_operand.c. Every
// write goes through write_sua_bytes, so a failed one reports
// SHCGEN_MSG_WRITE_FAILED, which ends the run.
#ifndef SHCGEN_SUA_H
#define SHCGEN_SUA_H

#include "shcgen_state.h"

// SUA's messages. All are internal errors but SUA_UNALIGNED_DISPLACEMENT, a
// fatal one, so each ends the run. SUA_ERROR reports one at the position
// below.
#define SUA_UNALIGNED_DISPLACEMENT 3100
#define SUA_BAD_OPERAND_COUNT 4880
#define SUA_BAD_DISPLACEMENT 4881
#define SUA_BAD_BRANCH_TARGET 4883
#define SUA_MISSING_WORK_REGISTER 4884
#define SUA_INCOMPLETE_FRAME_TRANSFER 4885
#define SUA_BAD_FRAME_PAIR 4886
#define SUA_BAD_PSEUDO_OPERANDS 4887
#define SUA_BAD_OPCODE 4888
#define SUA_BAD_RECORD_KIND 4889

#define SUA_ERROR(code)                                                        \
    report_compiler_message(g_sua_err_filno, g_sua_err_linno, code, 0,         \
                            g_sua_err_extra)

// The source position SUA_ERROR reports. write_sua_record sets file 1,
// line 0 and extra 0 before each record. A LINE, ASM, machine instruction or
// pseudo-instruction record then sets its own file and line. No record sets
// extra.
extern short g_sua_err_filno;

#if SHC_RELEASE >= 5104
// From R04 on, line and extra share this struct, which keeps them adjacent.
// R13's data image has them so, just before g_sua_err_filno.
typedef struct shcgen_sua_context {
    unsigned short line;
    short extra;
} shcgen_sua_context;

extern shcgen_sua_context g_sua_err_context;
#define g_sua_err_linno g_sua_err_context.line
#define g_sua_err_extra g_sua_err_context.extra
#else
extern unsigned short g_sua_err_linno;
extern short g_sua_err_extra;
#endif

// Each opcode's kind of record, 0 for an opcode SUA doesn't have, and the
// operands a machine instruction has. write_sua_record reads no entry from
// SHCGEN_SUA_OPCODE_LIMIT up, though the table has two there.
#define SHCGEN_SUA_OPCODE_LIMIT 0xf2U

typedef struct shcgen_sua_op_info {
    signed char kind;
    unsigned char op_count;
} shcgen_sua_op_info;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT_SIZEOF(shcgen_sua_op_info, 0x02);
#endif

extern shcgen_sua_op_info g_sua_op_table[244];

// The SUA writer's operand for a MOV_LOC or MOVA_LC. It is an immediate
// whose disp the writer sets to the frame offset in bytes. Its labels stay
// null. SHCPEP reads the record's sptravel, its stack travel, right after
// the operand's label count. A label would push sptravel out of place.
// reserved holds the four zero bytes that follow the operand in R10's,
// R26's and R32's data. No code reads it.
struct shcgen_sua_static {
    shcgen_ea ea;
    unsigned int reserved;
};

extern struct shcgen_sua_static g_sua_static_ea;

// Write rec to out as a SUA record. Its opcode byte comes first, then the
// fields its kind in g_sua_op_table selects. An opcode at or past
// SHCGEN_SUA_OPCODE_LIMIT, or of kind 0, reports SUA_BAD_OPCODE before any byte
// goes out. A field the writer refuses reports its error after the bytes
// before it. Each ends the run.
void SHC_CDECL write_sua_record(shcgen_file *out,
                                const shcgen_psd *rec);

// Write a CASEJMP's serial, then filno and linno, the switch's .swi key and
// its default label. first.value follows, the smallest case. second.value
// ends the record: the count of values from that case to the largest, gaps
// included.
void SHC_CDECL write_sua_casejmp_record(shcgen_file *out,
                                        const shcgen_psd *rec);

// Write a CTBL's filno and linno. filno repeats the entry count, CASEJMP's
// second.value, in a short. linno is the break label. A CENT record follows
// for each entry, a gap's with the default label.
void SHC_CDECL write_sua_ctbl_record(shcgen_file *out,
                                     const shcgen_psd *rec);

// Write a label's first.label and its sptravel.
void SHC_CDECL write_sua_label_record(shcgen_file *out,
                                      const shcgen_psd *rec);

// Write a LINE record's filno, linno and first.state, and report later errors
// at its position.
void SHC_CDECL write_sua_line_record(shcgen_file *out,
                                     const shcgen_psd *rec);

// Write a machine instruction's position, serial, flg and misc, then its
// operand count and operands, and report its errors at that position. A count
// other than g_sua_op_table gives the opcode reports SUA_BAD_OPERAND_COUNT.
void SHC_CDECL write_sua_machine_op_record(shcgen_file *out,
                                           const shcgen_psd *rec);

// Return how many of refs' terms, lab0 and lab1 of every node, are
// SHC_LABEL_GBR_BASE. Unlike write_sua_label_list, this counts past a
// zero term.
short SHC_CDECL count_label_ref_markers(const shcgen_label_ref *refs);

// Write refs' terms to out: a four-byte count, then each term in two
// bytes. The terms go lab0 before lab1, node by node. The first zero term
// ends the list and stays out of the stream. An SHC_LABEL_GBR_BASE
// marker is a term like any other.
void SHC_CDECL write_sua_label_list(shcgen_file *out,
                                    const shcgen_label_ref *refs);

// Write an ASM's position, first.body_offset and second.asm_size, and report
// its errors at that position.
void SHC_CDECL write_sua_asm_record(shcgen_file *out,
                                    const shcgen_psd *rec);

// Write a CENT's first.label, its table entry's target.
void SHC_CDECL write_sua_cent_record(shcgen_file *out,
                                     const shcgen_psd *rec);

// Write a section record's filno, which holds the section's ID.
void SHC_CDECL write_sua_section_record(shcgen_file *out,
                                        const shcgen_psd *rec);

// Write size bytes from buf. A failed write reports SHCGEN_MSG_WRITE_FAILED
// at SUA_ERROR's position, which ends the run.
void SHC_CDECL write_sua_bytes(shcgen_file *out, const void *buf,
                               int size);

// Write the fields of pseudo-instruction rec that follow the opcode byte
// write_sua_record wrote, and report its errors at its position. filno and
// linno come first. Every op but ENTER and EXIT then has serial and fields of
// its own. rec->tmp is the work register, or -1 for none. Operands the op can't
// have, or a work register it lacks, report one of the SUA_ errors above, after
// the bytes before them.
void SHC_CDECL write_sua_pseudo_record(shcgen_file *out,
                                       const shcgen_psd *rec);

// Write ea to out as a SUA operand: its type byte, then the fields its
// mode takes. size_code, an SHC_SIZE_ code, sets an immediate's width and a
// displacement's unit. A displacement outside the instruction's reach, or one
// with labels that no relocation can fill, reports SUA_BAD_DISPLACEMENT, and a
// misaligned one SUA_UNALIGNED_DISPLACEMENT, after the bytes before it.
void SHC_CDECL write_sua_operand(shcgen_file *out, const shcgen_ea *ea,
                                 char size_code);

#endif // SHCGEN_SUA_H
