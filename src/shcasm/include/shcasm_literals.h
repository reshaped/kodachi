// Literal pools: the tables that collect a pool's words and longwords, the
// space layout gives a pool, and the pool's output. Also the sum of an
// operand's labels and the check of its registers (relax/operands.c).
#ifndef SHCASM_LITERALS_H
#define SHCASM_LITERALS_H

#include "shcasm_types.h"

// From R03 on, a lookup or an insertion takes a mode, which says what the
// literal is for: a value, the target of a call or jump, or with
// SHCASM_LITERAL_FRAME and more flags a frame slot's displacement. Only the
// last changes anything: with the request's iop_enabled set, R04 and later keep
// it in the literal's iop_flags.
#if SHC_RELEASE >= 5103
#define SHCASM_LITERAL_MODE(mode) , mode
#define SHCASM_LITERAL_MODE_PARAM , int mode
#else
#define SHCASM_LITERAL_MODE(mode)
#define SHCASM_LITERAL_MODE_PARAM
#endif
#define SHCASM_LITERAL_VALUE 0
#define SHCASM_LITERAL_TARGET 1
#define SHCASM_LITERAL_FRAME 0x80

// A pool's longwords start after its words, and 2 bytes later where they would
// be off a multiple of 4. Each reservation has room for that.
#define SHCASM_LONG_ALIGN_PAD 2

// The bytes reserved for a CASEJMP's pool, besides SHCASM_LONG_ALIGN_PAD.
#define SHCASM_SWITCH_POOL_BYTES 1024

// Code is at even addresses. Aligning both ends of a pool to 32 bytes, under
// SHCASM_CODE_ALIGN32, takes up to 30 bytes at each. Under align16 only the
// end is aligned, to 16 bytes, and takes up to 14.
#define SHCASM_POOL_ALIGN32_PAD 60
#define SHCASM_POOL_ALIGN16_PAD 14

// The index in g_aux_record_table of the function whose records are being
// sized or placed.
extern int g_current_aux_index;
#define SHCASM_SIZED_FUNCTION g_aux_record_table[g_current_aux_index]

// g_disp_literal_table holds the frame offsets whose displacements
// decide_literal_pool_placement counts. The other two belong to pass one. Pass
// zero fills the final pass's tables.
extern shcasm_literal_table g_disp_literal_table;
extern shcasm_literal_table g_word_literal_table_pass1;
extern shcasm_literal_table g_long_literal_table_pass1;

// The number that stands in for a label not made yet, from -32768 up. Its
// negation goes in a pic literal, which then equals no other.
extern short g_literal_label_serial;

// decide_literal_pool_placement's counts of literal and code bytes, for the
// span since the last pool and for the span of the pool before it. A has_word
// flag holds the span's loads to MOV.W's reach. g_lit_force_split keeps the
// next pool from merging with the previous one.
extern int g_lit_pool_bytes;
extern int g_lit_code_bytes;
extern int g_lit_prev_pool_bytes;
extern int g_lit_prev_code_bytes;
extern char g_lit_prev_has_word;
extern char g_lit_curr_has_word;
extern int g_lit_force_split;

// The bytes each pass has saved so far in its section, pass one's section
// being g_layout_section_pass1. A saving is negative where records grew.
extern shc_cmn_section *g_layout_section_pass1;
#if SHC_VC4 && (SHC_RELEASE == 5031 || SHC_RELEASE == 5032)
// R32's VC4.1 adds the two in the original's order only when they are declared
// in this one. No count of names above them does the same.
extern int g_layout_shrink_pass1;
extern int g_layout_shrink_pass0;
#else
extern int g_layout_shrink_pass0;
extern int g_layout_shrink_pass1;
#endif

extern const char g_str_pool_sp[];
extern char g_str_dot_res[];
extern const char g_str_dot_data_obj[];
extern const char g_str_dot_data_src[];
extern const char g_str_hex_prefix_1[];
extern const char g_str_hex_prefix_2[];
extern const char g_str_hex_prefix_3[];
extern const char g_str_hex_prefix_4[];

// Return 1 if tbl holds the literal val plus labels' terms, as
// pool_literal_matches compares them, and 0 if not. labels may be null. From
// R04 on a hit adds 1 to the literal's reference_count, sets its iop_flags to
// mode or to 0, and sets g_iop_literal_no to its literal_no.
int SHC_CDECL find_pool_literal(shcasm_literal_table *tbl, int val,
                                shcasm_label_ref *labels
                                    SHCASM_LITERAL_MODE_PARAM);

// Return 1 if entry is the literal val plus labels' terms, and 0 if not. Each
// term must occur as often in both, in any order and any pairing into nodes.
// labels may have at most 10 nodes. Nothing checks that: for a node after them
// the function reads past the end of its flags, and writes there if the node
// holds the term it seeks.
int SHC_CDECL pool_literal_matches(shcasm_pool_literal *entry,
                                   int val,
                                   shcasm_label_ref *labels);

// Add the literal val plus labels' terms to the end of tbl, whether it holds
// an equal one or not. tbl keeps its own copy of the terms, so the caller can
// free its own. From R04 on the literal's literal_no, g_iop_last_literal_no and
// g_iop_literal_no take the next number.
void SHC_CDECL add_pool_literal(shcasm_literal_table *tbl, int val,
                                shcasm_label_ref *labels
                                    SHCASM_LITERAL_MODE_PARAM);

// Free tbl's literals with their terms, and leave it empty. A count that
// disagrees with the list reports SHCASM_MSG_LITERAL_COUNT and exits.
void SHC_CDECL clear_pool_literal_table(shcasm_literal_table *tbl);

// Write the .lit byte 1, which keeps a pool, to fp. A failed write reports
// SHC_MSG_WRITE_FAILED and exits. Nothing in SHCASM calls this: SHCGEN and
// SHCPEP write .lit.
void SHC_CDECL write_pool_keep_flag(shc_file *fp);

// Return 1 if the first node of labels holds sym1 alone and
// symbol_address_is_abs16 accepts it, and 0 otherwise. The literal is then a
// word. val and the nodes after the first play no part.
int SHC_CDECL is_word_symbol_literal(int val,
                                     shcasm_label_ref *labels);

// Return get_symbol_attribute_bits of sym1 where labels is the one node of
// sym1 and SHC_LABEL_GBR_BASE, a symbol's offset from GBR. Return 0 for any
// other labels.
int SHC_CDECL get_gbr_symbol_attribute_bits(shcasm_label_ref *labels);

// Return val plus the addresses of the symbols in labels. No caller passes a
// negative term, which would stand for minus a symbol. The lookup takes that
// ID as it is, not its magnitude, and finds no symbol. It reports
// SHCASM_MSG_G0_START_LOOKUP and exits for SHC_LABEL_GBR_BASE.
int SHC_CDECL evaluate_label_expression(int val,
                                        shcasm_label_ref *labels);

// Check that op's registers are ones its mode takes, and report
// SHCASM_MSG_BAD_OPERAND and exit if not, or if no mode is op's. An @(disp,Rn)
// with neither displacement nor labels becomes @Rn. In R10 a register of the
// XF or XD bank changes SHC_EA_REG to SHC_EA_XD_REG.
void SHC_CDECL check_operand_registers(shcasm_ea_operand *op);

// Add rec's code, and each literal it needs that its table lacks, to the
// current span. Return the bytes to reserve for a pool at rec, with
// SHCASM_LONG_ALIGN_PAD, or 0 for none. Only R26's and R28's SHCASM have this,
// and nothing there calls it. SHCGEN's and SHCPEP's copies place the pools.
//
// RTS, RTE, BRA, JMP, JUMP, EXIT and RETURN close the span with a pool after
// them. It takes in the previous pool's literals while every load stays in
// reach and g_lit_force_split is 0. The .lit byte for a close is 0 for such a
// merge, and 1 where the previous pool stays. Any other record whose loads
// would fall out of reach splits the span, with the pool before it. A CASEJMP
// or an ASM of unknown size ends the span as well. A split or an ASM writes a
// .lit byte to lit_fp only where it reserves bytes, and a CASEJMP writes none.
// A failed write reports SHC_MSG_WRITE_FAILED and exits.
short SHC_CDECL decide_literal_pool_placement(shcasm_inst_record *rec,
                                              shc_file *lit_fp);

// Add the literal val plus labels' terms to pass's longwords if is_long is
// nonzero, else to its words, unless it is there already. In pass one a pool's
// first literal makes a new label, g_literal_pool_label, and writes its number
// to the spool.
void SHC_CDECL add_literal_to_pool_table(int val,
                                         shcasm_label_ref *labels,
                                         int pass, int is_long);

// Return the position, from 1, of val plus labels' terms among tbl's literals.
// A word lies (position - 1) * 2 bytes past the pool's label. A longword lies
// (position - 1) * 4 past the label's long_pool_addr. If tbl lacks it, report
// SHCASM_MSG_NO_POOL_LITERAL and exit. Unlike find_pool_literal this leaves
// reference_count and g_iop_literal_no as they are.
int SHC_CDECL find_literal_pool_index(shcasm_literal_table *tbl,
                                      int val,
                                      shcasm_label_ref *labels);

// Size the pool after rec, for which rec->switch_or_pool_size bytes are
// reserved, and add what it shrinks to the pass's saving. A pool that takes
// the pass's literals empties the pass's tables. Any other leaves them to a
// later pool.
//
// Pass zero reads the pool's .lit byte, unless rec has
// SHCASM_RELAX_NO_LIT_BYTE. A 1 gives the pool the literals. Its reservation
// becomes their bytes plus the most that aligning them can take. Any other
// byte leaves nothing, or SHCASM_POOL_ALIGN16_PAD under align16.
//
// Pass one sizes the pool exactly, with the padding that its pc asks for. The
// symbol of g_literal_pool_label gets the address of the words, and its
// long_pool_addr that of the longwords. Under align16 a reservation of
// SHCASM_POOL_ALIGN16_PAD, and under SHCASM_CODE_ALIGN32 one with no room for
// a literal, marks a pool that takes none.
void SHC_CDECL layout_literal_pool(struct shcasm_relax_record *rec,
                                   int pass);

// Write the pool at g_literal_pool_label, its words and then its longwords, and
// empty the final pass's tables. Longwords that would start off a multiple of 4
// get 2 bytes of padding before them. From R26 on, the code is first filled up
// to the address that layout gave the label.
void SHC_CDECL emit_literal_pool(void);

// Write the literal val plus labels' terms, a word for SHC_SIZE_WORD or a
// longword for SHC_SIZE_LONG, and advance g_location_counter past it. Object
// output takes it as data, with a relocation where labels isn't null, and
// lists it under SHCASM_LIST_OBJECT. Assembly output takes a .DATA line. Any
// other size_kind reports SHCASM_MSG_BAD_POOL_SIZE_KIND and exits.
void SHC_CDECL emit_literal_pool_entry(int val,
                                       shcasm_label_ref *labels,
                                       int size_kind);

#endif // SHCASM_LITERALS_H
