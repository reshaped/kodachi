// PSD records, their operands and the symbols their labels name.
#ifndef SHCPEP_RECORDS_H
#define SHCPEP_RECORDS_H

#include "shcpep_types.h"

SHC_STATIC_ASSERT(sizeof(((shcpep_psd *)0)->filno) == 2 &&
                      sizeof(((shcpep_psd *)0)->linno) == 2 &&
                      sizeof(((shcpep_psd *)0)->expno) == 4 &&
                      sizeof(((shcpep_psd *)0)->u1.lin) == 4 &&
                      sizeof(((shcpep_psd *)0)->u1.lbl) == 4 &&
                      sizeof(((shcpep_psd *)0)->u1.casmin) == 4 &&
                      sizeof(((shcpep_psd *)0)->u2.val) == 4,
                  shcpep_psd_field_widths);

// A packed field can start at an odd address. Copy its bytes in host
// order. FROM takes a field and a byte pointer. TO reverses those
// arguments. Each argument is evaluated once per byte, so pass
// both without side effects.
#define SHCPEP_COPY_BYTE(dst, src, i)                                          \
    (((unsigned char *)(dst))[i] = ((const unsigned char *)(src))[i])
#define SHCPEP_COPY_TWO(dst, src)                                              \
    (SHCPEP_COPY_BYTE(dst, src, 0), SHCPEP_COPY_BYTE(dst, src, 1))
#define SHCPEP_COPY_FOUR(dst, src)                                             \
    (SHCPEP_COPY_TWO(dst, src), SHCPEP_COPY_BYTE(dst, src, 2),                 \
     SHCPEP_COPY_BYTE(dst, src, 3))
#define SHCPEP_COPY_B2_FROM(dst, src) SHCPEP_COPY_TWO(&(dst), src)
#define SHCPEP_COPY_B4_FROM(dst, src) SHCPEP_COPY_FOUR(&(dst), src)
#define SHCPEP_COPY_B2_TO(dst, src) SHCPEP_COPY_TWO(dst, &(src))
#define SHCPEP_COPY_B4_TO(dst, src) SHCPEP_COPY_FOUR(dst, &(src))

// An inline record carries four bytes in each operand slot even when
// the union is wide enough for an eight-byte pointer. The originals copy
// the position byte by byte as well. With plain assignments,
// copy_psd_record is 48 bytes shorter under VC4.1 and 50 longer under VC6.
#define SHCPEP_COPY_POSITION(dst, src)                                         \
    (SHCPEP_COPY_B2_FROM((dst)->filno, &(src)->filno),                         \
     SHCPEP_COPY_B2_FROM((dst)->linno, &(src)->linno))
#define SHCPEP_COPY_INLINE(dst, src)                                           \
    (SHCPEP_COPY_POSITION(dst, src),                                           \
     SHCPEP_COPY_B4_FROM((dst)->u1, &(src)->u1),                               \
     SHCPEP_COPY_B4_FROM((dst)->u2, &(src)->u2))

// The first block counts the symbols created across the whole list.
extern shcpep_sym_block *g_sym_block_head;

// Return the first symbol for labno or null. The low 16 bits of labno,
// taken as a signed short, must be nonnegative. This search includes
// runtime helper numbers.
shcpep_symbol *SHC_CDECL find_symbol_record(short labno);

// Append a zeroed symbol to the last block, allocating a new block of
// 32 symbols if necessary. Store kind, flags and labno in kind,
// flags and labno, each narrowed to its field. As in find_symbol_record
// the narrowed label must be nonnegative. Append the symbol to its hash
// chain even if that label already occurs. Return the new symbol.
// Allocation failure ends the run with message 3021.
shcpep_symbol *SHC_CDECL create_symbol_record(char kind, unsigned char flags,
                                              short labno);

// Return the first symbol for labno, or null. After narrowing to a
// signed short, every number through SHCPEP_LAST_HELPER returns null,
// including negative numbers.
shcpep_symbol *SHC_CDECL find_label_symbol(short labno);

// The two GBR bits place the symbol in $G0 or $G1. Both sections
// use the start of $G0 as their base.
#define SHCPEP_ATTR_GBR_BASE 0x01
#define SHCPEP_ATTR_GBR_BASE1 0x02
#define SHCPEP_ATTR_GBR_MASK (SHCPEP_ATTR_GBR_BASE | SHCPEP_ATTR_GBR_BASE1)
#define SHCPEP_ATTR_ABS16 0x20

// Leave find_label_symbol's result in g_current_symbol. Return the
// GBR bits of its attributes, or 0 if there is no symbol.
int SHC_CDECL get_symbol_gbr_bits(int labno);

// Return 1 if abs16 is 3 or if abs16 is odd and the signed 16-bit labno
// is at most SHCPEP_LAST_HELPER. Both cases preserve g_current_symbol.
// Otherwise leave find_label_symbol's result there. Return 1 for a
// symbol marked SHCPEP_ATTR_ABS16 and 0 otherwise.
int SHC_CDECL label_uses_abs16(short labno);

// Return the first label of operand one, or 0 if absent. Null and empty
// records return 0, as do labels, CASEJMP, CTBL, CENT, LINE, SWBGN,
// SWEND and inline assembly.
short SHC_CDECL get_record_source_labno(shcpep_psd *rec);

// Count the label in EXPORT, IMPORT or a label definition. Otherwise
// rec's first slot must be an operand or null. Count each of that
// operand's labels through count_label_reference.
void SHC_CDECL count_record_label_references(shcpep_psd *rec);

// Count a signed label word read from .sua. Either sign names the same
// symbol. Ignore zero, runtime helpers and SHC_LABEL_GBR_BASE. Increment
// ref_count and set SHCPEP_SYM_REF_COUNTED regardless of symbol kind.
// A missing symbol in a nonempty chain ends the run with message
// 4711. An empty bucket causes a null dereference before that check.
void SHC_CDECL count_label_reference(int labno);

// Leave the symbol in g_current_symbol. For ordinary, case, default
// and named labels, increment ref_count and set SHCPEP_SYM_REF_COUNTED.
// The signed 16-bit labno must be positive and have a symbol.
void SHC_CDECL increment_label_ref_count(short labno);

// Decrement ref_count for ordinary and named labels. Case and default
// labels count only with SHCPEP_SYM_REF_COUNTED. Take either sign of
// the signed 16-bit labno. Ignore zero, helpers and SHC_LABEL_GBR_BASE.
// Every other label must have a symbol. With SHCPEP_TRACE_LABELS,
// the trace takes the kind and count from g_current_symbol, which
// can name another label and must also be nonnull.
void SHC_CDECL decrement_label_ref_count(short labno);

// Which opcodes can lose references to their first operand's labels.
#define SHCPEP_RELEASE_ANY 0
#define SHCPEP_RELEASE_JUMP 1
#define SHCPEP_RELEASE_BRANCHES 2

// Apply decrement_label_ref_count to the first operand's labels.
// SHCPEP_RELEASE_ANY requires an operand slot, SHCPEP_RELEASE_JUMP
// accepts only JUMP and SHCPEP_RELEASE_BRANCHES also accepts JUMPT and
// JUMPF. A null or empty record does nothing. The list stays attached.
// A zero first lab0 skips the entire list, even though
// count_record_label_references counts lab1 and later references.
// Deleting the record then leaves their counts too high.
void SHC_CDECL release_label_refs_of_record(shcpep_psd *rec,
                                            int mode);

// Clear the block pointer on every edge of blk's target that names blk.
// Leave the edges linked. Ignore a null block or a zero target. Any
// other target must have a symbol.
void SHC_CDECL unlink_block_from_target_label_refs(shcpep_node *blk);

// Return ea and its label list to the pool. A null ea does nothing.
// From R31 on, mode 0x0e leaves the list allocated.
void SHC_CDECL free_ea(shcpep_ea *ea);

// Clear a live record in place, releasing its operands with free_ea.
// Its opcode becomes DUMMY and tmp becomes 0xff. Keep extra_04 from
// R03 on and zero the other fields. On a 64-bit host, inline data
// clears only the first four bytes of each union. In PROGRAM only u2
// has that limit. Leave empty records and label counts unchanged.
void SHC_CDECL clear_psd_record(shcpep_psd *rec);

// Delete an instruction, label, CTBL or CENT in place, leaving its
// label counts intact. Free instruction operands and reset the fields
// as in clear_psd_record. Skip LINE, BBGN, BEND, SWBGN, SWEND, CASEJMP
// and inline assembly. Unlike clear_psd_record, reset empty slots too.
void SHC_CDECL delete_psd_record(shcpep_psd *rec);

// Return the operand width in bytes. The low two bits of flg select
// 1, 2 or 4 bytes for codes 0, 1 or 2. Code 3 is fatal.
int SHC_CDECL psd_operand_size_bytes(shcpep_psd *rec);

// Return 1 for bit 0x80 of flg, or in R10 for a record matching
// SHCPEP_R10_BARRIER. Return 0 otherwise.
int SHC_CDECL is_record_volatile(shcpep_psd *rec);

// Return 1 for FMOV_IMM or a memory mode in operand one (indirect
// through postincrement, or displacement through GBR indexed).
// Return 0 for MOVA, MOVA_LC and all other sources.
char SHC_CDECL record_has_memory_source(shcpep_psd *rec);

// Return 1 if rec is a MOVI without labels and the next instruction
// found by find_next_psd_record adds its destination register to SP or
// subtracts it from SP. Return 0 otherwise.
int SHC_CDECL is_movi_feeding_stack_add(shcpep_node *node,
                                        shcpep_psd *rec);

// Return the last record before target in the list starting at node.
// Skip DUMMY, LINE, BBGN and BEND. A missing target takes the search to
// the end of the list. Return null if no record qualifies.
shcpep_psd *SHC_CDECL find_previous_psd_record(shcpep_node *node,
                                               shcpep_psd *target);

// Return the first block after block with a label, a target or a record
// other than DUMMY, LINE, BBGN or BEND. Return null at the end.
shcpep_node *SHC_CDECL find_next_nonempty_block(shcpep_node *block);

// Return the node whose slots include rec, searching from node along
// next. Return null if rec is absent.
shcpep_node *SHC_CDECL find_node_containing_record(shcpep_node *node,
                                                   shcpep_psd *rec);

// Formats for tracing record searches, deletions and label counts.
extern char g_fmt_cnode_start[];
extern char g_fmt_prefind_start[];
extern char g_fmt_prefind_hit_psd[];
extern char g_fmt_prefind_hit_node[];
extern char g_fmt_prefind_end_node[];
extern char g_fmt_prefind_end_psd[];
extern char g_fmt_delcode_start[];
extern char g_fmt_delcode_end[];
extern char g_fmt_opvolchk_start[];
extern char g_fmt_opvolchk_end[];
extern char g_fmt_inclad_start[];
extern char g_fmt_labno[];
extern char g_fmt_labtype[];
extern char g_fmt_label_refcnt[];
extern char g_fmt_dec_labno[];
extern char g_fmt_refcnt[];
extern char g_fmt_inc_labno[];
extern char g_fmt_rel_labref_start[];

#endif // SHCPEP_RECORDS_H
