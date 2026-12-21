// Layout sizes the records of .ofb, or of .ofa with optimize 0, in two passes,
// and gives each label its address. Pass zero reads a record, sizes it and
// queues it on its label. Pass one sizes it again, writes its decisions to
// channel 0's spool for the expansion, and frees it. The expansion and the
// debug writers also ask here for a function's saved registers and for a frame
// slot's distance from R15.
#ifndef SHCASM_RELAX_H
#define SHCASM_RELAX_H

#include "shcasm_types.h"

// A layout record. Each pass lowers pc by what it has saved in the section so
// far, and leaves its choice in size. sub_size_0 to sub_size_3 keep the sizes
// of the MOVIs and jumps that a record expands to:
//
//   ENTER         0 the MOVI of a new stack, 1 the MOVI of a frame over 128
//   EXIT          0 the MOVI of a frame of 128 bytes or more
//   RETURN        0 the JUMP or EXIT it becomes, 1 that EXIT's MOVI
//   JUMPT, JUMPF  0 the JUMP to a target out of reach
//   CASEJMP       0 the lowest case's MOVI, 2 the case count's MOVI,
//                 3 the JUMPT to the default case, whose own 0 is in flags2
//   FPRSET        0 the mask's MOVI
typedef struct shcasm_relax_record {
    struct shcasm_relax_record *next;
    char opcode;
    // Bytes of code: the stream's estimate at first, then each pass's size.
    char size;
    // SHCASM_HAS_DELAY_SLOT on a JUMPT or JUMPF. A MOV_LOC has
    // SHCASM_MOV_LOC_STORE and the SHCASM_RELAX_ bits.
    char flags;
    // The access width and SHCASM_IN_DELAY_SLOT. A MOVA_LC adds
    // SHCASM_RELAX_R0_OPERAND, and an FMOV_IMM SHCASM_RELAX_SCRATCH_REG.
    char flags2;
    // The record's offset in its section.
    int pc;
    char sub_size_0;
    char sub_size_1;
    char sub_size_2;
    char sub_size_3;
    // The operand's value or frame offset, a CASEJMP's lowest case, a CTBL's
    // bytes, or an ASM's declared bytes, where 0 is unknown.
    int value;
    union {
        shcasm_label_ref *labels;
        int stack_adj;    // A MOV_LOC's or MOVA_LC's pushed bytes.
        int case_count;   // A CASEJMP's.
        int word_entries; // 1 where a CTBL's entries are words, 0 if longs.
    } operand;
    // A CASEJMP's switch number. On any other record that a literal pool can
    // follow, the bytes reserved for the pool.
    short switch_or_pool_size;
    short default_label;
    // The bytes of a CASEJMP's pool.
    int switch_pool_size;
} shcasm_relax_record;

#if defined(_M_IX86) || defined(__i386__)
SHC_STATIC_ASSERT(
    sizeof(shcasm_relax_record) == 0x20 &&
        SHC_OFFSETOF(shcasm_relax_record, opcode) == 0x04 &&
        SHC_OFFSETOF(shcasm_relax_record, size) == 0x05 &&
        SHC_OFFSETOF(shcasm_relax_record, flags) == 0x06 &&
        SHC_OFFSETOF(shcasm_relax_record, flags2) == 0x07 &&
        SHC_OFFSETOF(shcasm_relax_record, pc) == 0x08 &&
        SHC_OFFSETOF(shcasm_relax_record, sub_size_0) == 0x0c &&
        SHC_OFFSETOF(shcasm_relax_record, value) == 0x10 &&
        SHC_OFFSETOF(shcasm_relax_record, operand) == 0x14 &&
        SHC_OFFSETOF(shcasm_relax_record, switch_or_pool_size) == 0x18 &&
        SHC_OFFSETOF(shcasm_relax_record, default_label) == 0x1a &&
        SHC_OFFSETOF(shcasm_relax_record, switch_pool_size) == 0x1c,
    shcasm_relax_record_layout);
#endif

// The register bits SHCPEP and SHCGEN put in a layout record. FR_OPERAND and
// R0_OPERAND tell of the register that a MOV_LOC moves or a MOVA_LC sets.
// SCRATCH_REG marks a scratch register other than R0.
#define SHCASM_RELAX_FR_OPERAND 0x08
#define SHCASM_RELAX_R0_OPERAND 0x10
#define SHCASM_RELAX_SCRATCH_REG 0x20

// In the flags of a JUMP or EXIT that relaxation builds inside another
// record. Its pool has no .lit byte of its own.
#define SHCASM_RELAX_NO_LIT_BYTE 0x02

// ADD #imm,R15 takes -128 to 127. An entry can subtract this many bytes of
// frame with it, and an exit can add fewer.
#define SHCASM_ADD_IMMEDIATE_LIMIT 128

// A function that saves at least this many registers returns through one shared
// EXIT.
#define SHCASM_SHARED_EXIT_REGISTERS 2

// The expansion, as the pass after layout's two.
#define SHCASM_FINAL_PASS 2

// Lower the pc of rec by what pass has saved in the section so far.
#define SHCASM_LOWER_PC(rec, pass)                                             \
    do {                                                                       \
        if ((pass) == 0) {                                                     \
            (rec)->pc -= g_layout_shrink_pass0;                                \
        } else {                                                               \
            (rec)->pc -= g_layout_shrink_pass1;                                \
        }                                                                      \
    } while (0)

// Add bytes to what pass has saved in the section.
#define SHCASM_ADD_SHRINK(pass, bytes)                                         \
    do {                                                                       \
        if ((pass) == 0) {                                                     \
            g_layout_shrink_pass0 += (bytes);                                  \
        } else {                                                               \
            g_layout_shrink_pass1 += (bytes);                                  \
        }                                                                      \
    } while (0)

// Give number the next unused label number. None left reports
// SHCASM_MSG_NO_LABEL_NUMBER and exits.
#define SHCASM_TAKE_LABEL_NUMBER(number)                                       \
    do {                                                                       \
        if (g_last_label_number == SHCASM_LAST_LABEL_NO) {                     \
            report_message_at_source_line(0, 0, SHCASM_MSG_NO_LABEL_NUMBER, 0, \
                                          0);                                  \
        }                                                                      \
        g_last_label_number++;                                                 \
        (number) = g_last_label_number;                                        \
    } while (0)

// Write the label number to the spool, high byte first, through the two bytes
// of buf.
#define SHCASM_SPOOL_LABEL_NUMBER(number, buf)                                 \
    do {                                                                       \
        store_u16_big_endian(&(number), (buf));                                \
        record_size_decision_byte((buf)[0]);                                   \
        record_size_decision_byte((buf)[1]);                                   \
    } while (0)

// The layout stream, whether it has ended, and the number its last label
// record gave.
extern shc_file *g_ofb_input;
extern int g_ofb_eof;
extern short g_ofb_current_label;

// Each pass walks the symbols in g_symbol_base's order, and pass one never
// gets ahead of pass zero. A pass's function is the last FLABEL it reached.
extern short g_function_label_pass0;
extern short g_function_label_pass1;
extern short g_layout_symbol_labno_pass1;
extern shc_cmn_section *g_layout_section_pass0;
extern shcasm_sym_entry *g_layout_symbol_pass0;
extern shcasm_sym_entry *g_layout_symbol_pass1;

// Pass one's next record, the last record pass zero queued on its label, and
// the inline assembly that comes before any label.
extern shcasm_relax_record *g_layout_record_pass1;
extern shcasm_relax_record *g_layout_record_tail;
extern shcasm_relax_record *g_leading_inline_asm_head;

// Each opcode's bytes of code before layout. A MOV_LOC's come from the 8 by 8
// tables instead. Their row is an SHCASM_R0_ or SHCASM_SCRATCH_ value, and
// their column an SHCASM_LOAD_ or SHCASM_STORE_ one.
extern short g_op_code_size_table[];
extern char g_mv_loc_size_table[8][8];
extern char g_relax_mv_loc_size_table[8][8];

extern char g_str_mode_rb_ofb[];
extern char g_str_mode_rb_lit[];
extern char g_str_code_offset_fmt[];

// Return the bytes of code that rec takes before layout. The current function,
// g_aux_record_table[g_current_aux_index], and the options of g_request_copy
// decide them along with rec. A record in a delay slot takes 2 fewer, since
// the branch counts the slot. An ASM of unknown size takes SHCASM_ASM_RESERVE
// bytes. A declared size is rounded up to a halfword and takes 2 more for the
// block's .ALIGN 4, which relax_inline_asm_record gives back where it can. The
// original reads its size table with an unset column for a MOV_LOC of width
// SHCASM_SIZE_QUAD. The native build keeps the opcode's size.
short SHC_CDECL compute_record_code_size(shcasm_inst_record *rec);

// Return how many registers the function of g_aux_record_table[aux_idx] saves
// at its entry, not counting PR. An interrupt function that switches stacks
// saves R0 and R15 as it does so, and they don't count either.
short SHC_CDECL count_saved_registers(short aux_idx);

// Return the displacement in bytes from R15 of frame offset frame_off in the
// function of g_current_aux_index. stack_adj is the bytes pushed since its
// entry. An offset of 0 or more lies past the frame and the saved registers,
// PR included where it is saved. A negative one counts back from 4 bytes above
// the top of the frame.
int SHC_CDECL frame_offset_to_sp_displacement(int frame_off,
                                              int stack_adj);

// Return frame_offset_to_sp_displacement's result for the function that pass
// is in: layout's pass 0 or 1, or SHCASM_FINAL_PASS.
int SHC_CDECL frame_offset_to_sp_displacement_for_pass(int frame_off,
                                                       int stack_adj,
                                                       int pass);

// Lay out the module: give each section a new shcasm_section_obj, run both
// passes over the layout stream, and settle the section sizes as
// finish_layout_passes says.
void SHC_CDECL run_layout_passes(void);

// Start both passes at the first label, in section SHC_SECTION_DEFAULT. Open
// the layout stream and .lit, and allocate the spool. Queue the inline
// assembly ahead of the first label on g_leading_inline_asm_head, then read
// that label. A failed open reports SHC_MSG_OPEN_FAILED and a failed read
// SHC_MSG_READ_FAILED, and either exits.
void SHC_CDECL init_layout_passes(void);

// Rewind the spool, close the layout stream and .lit, and take both passes'
// savings off each section's code size. For object output the sizes stay byte
// counts, and g_program_size is their sum. A sum past 32 bits then reports
// SHCASM_MSG_SECTION_OVERFLOW and exits. Assembly output needs only to know
// which sizes are 0, so each size and g_program_size becomes 0 or 1, and every
// one 1 where the sum overflows.
void SHC_CDECL finish_layout_passes(void);

// Read the layout stream's next item and return its tag. A label's number goes
// to g_ofb_current_label, and an FLABEL makes its function current. Any other
// item is a record, which is read, sized for pass zero and queued. At the
// stream's end set g_ofb_eof and return 0. A failed read reports
// SHC_MSG_READ_FAILED and exits.
unsigned char SHC_CDECL process_ofb_layout_record_pass0(void);

// Read the rest of a record whose tag has been read, queue it on pass zero's
// label and return it. A MOVI's flags go to flags2, which leaves flags 0 even
// for one that zero-extends. A tag that names no record reports
// SHCASM_MSG_UNKNOWN_LAYOUT_TAG and exits.
shcasm_relax_record *SHC_CDECL read_ofb_layout_record(char tag);

// Return a new zeroed record. While stock_calloc fails, run pass one on a
// queued record to free its memory. With none left, report
// SHC_MSG_MEMORY_OVERFLOW and exit. Pass one can free g_layout_record_tail
// this way, which read_ofb_layout_record then links the new record to.
shcasm_relax_record *SHC_CDECL alloc_layout_record(void);

// Run pass one on its next record and return 1, or return 0 if none is queued.
// The leading inline assembly comes first. The other records follow their
// labels up to pass zero's, and each label that pass one passes is lowered to
// its final address.
int SHC_CDECL advance_layout_pass1(void);

// Size rec for pass one, free it with its label terms, and return the record
// after it. SHCASM_TRACE_LAYOUT prints its opcode and its pc, unless that
// is 0.
shcasm_relax_record *SHC_CDECL
process_layout_record_pass1(shcasm_relax_record *rec);

// Free op and its label terms. op may be null. From R31 on, an operand of mode
// 0x0e keeps its terms, though nothing here makes one.
void SHC_CDECL free_ea_operand(shcasm_ea_operand *op);

// Return the bytes from rec->pc + 4 to rec's target, with rec->pc already
// lowered for pass. The target is the label rec names, plus rec->value.
// Without a label, rec->value is the target's distance from rec->pc.
//
// In pass zero, a label ahead loses pass zero's saving so far, and a label
// behind that pass one has reached gets pass one's back. In pass one, a label
// ahead loses pass one's saving, and pass zero's too where pass zero hasn't
// reached it.
//
// Return 0x7fffffff, past every branch's reach, for two or more terms, a
// subtracted one, a runtime helper, or a symbol that isn't a label in the
// pass's section.
int SHC_CDECL compute_branch_displacement(shcasm_relax_record *rec,
                                          int pass);

// Each function below sizes the record rec in pass 0 or 1. It sets rec->size,
// adds what the record shrank to the pass's saving, and adds the literals the
// code needs to the pass's tables. Where the size depends on a choice, pass
// one writes the choice to the spool. A pool's first literal in pass one
// writes the pool's label there as well. Except in ENTER, MOV_LOC, MOVA_LC,
// MOVI, FMOV_IMM and FPRSET, which hold no pc, the function first lowers
// rec->pc by what the pass has saved.

// Size an ENTER, its function's entry code. An interrupt function that
// switches stacks takes the new one from a constant, from a variable or from a
// variable's address. A variable in $G0 or $G1 is read through GBR, and the
// address of one in $G0 is GBR plus an offset. Anything else takes a MOVI of
// the constant or the address.
void SHC_CDECL relax_enter_record(shcasm_relax_record *rec,
                                  int pass);

// Size a CASEJMP, the code that bounds a switch's value and jumps through its
// table, with the pool after it and the CTBL that follows. Pass zero reads
// that CTBL. The table's entries are words where the switch's last label lies
// at most 0x7fff bytes past the label they count from, and longwords
// otherwise. Before R08 the test for SH-2 and later takes rec->pc off twice,
// so it can give words to a table that needs longwords.
//
// Pass one writes a 1 for words or a 0 for longwords, then BRAF's label,
// except for SH-1, and then the table's label. The request names the last
// label. A switch that it lacks reports SHCASM_MSG_MISSING_SWITCH_ENTRY and
// exits.
void SHC_CDECL relax_switch_jump_record(shcasm_relax_record *rec,
                                        int pass);

// Size a CTBL of rec->value bytes, with entries of 2 bytes where is_word is 1
// and of 4 where it is 0. Any change halves rec->value. Entries are longwords
// as read, so pass zero's change to words is right. Were pass one to change
// back to longwords, the size would halve again instead of doubling.
void SHC_CDECL resize_case_table_record(shcasm_relax_record *rec,
                                        int pass, int is_word);

// Size an EXIT, its function's exit code, and then the pool after it. Freeing
// 128 bytes or more takes a MOVI. With optimize on, the instruction before RTS
// fills its slot, unless it restores PR. An interrupt function returns by RTE
// or TRAPA, and nothing moves into RTE's slot.
void SHC_CDECL relax_exit_record(shcasm_relax_record *rec,
                                 int pass);

// Size a RETURN, then the pool after it. With two or more registers to
// restore, it is a JUMP to an EXIT that the function shares, whose label rec
// names. With fewer it is an EXIT of its own.
void SHC_CDECL relax_return_record(shcasm_relax_record *rec,
                                   int pass);

// Size a CALL and its delay slot, and in pass one write its form. A target in
// BSR's reach takes 4 bytes and any other 6. Without pic the target's address
// is a literal. Under pic the literal is the target's distance, less 4, from a
// new label at the BSRF, whose number follows SHCASM_FORM_DISTANCE. In pass
// zero a number from g_literal_label_serial stands in for that label, so that
// no two such literals are equal.
void SHC_CDECL relax_call_record(shcasm_relax_record *rec,
                                 int pass);

// Size a JUMP as relax_call_record sizes a CALL, with BRA, JMP and BRAF, then
// the pool after it.
void SHC_CDECL relax_jump_record(shcasm_relax_record *rec,
                                 int pass);

// Size a JUMPT or JUMPF, with its delay slot where it has one, and in pass one
// write its form. A far form is followed by the number of the label after the
// JUMP, and then by what the JUMP writes. Its size includes the JUMP. From R04
// on, SHCASM_DELAYED_CONDITIONALS delays every branch for SH-2. R10's
// SHCASM_R10_DELAYED_CONDS counts a slot for every branch and leaves the form
// as it is, since the expansion delays them all.
void SHC_CDECL relax_conditional_jump_record(shcasm_relax_record *rec,
                                             int pass);

// Size a MOV_LOC by its slot's displacement from R15. One outside -128 to 127
// takes a literal, or from R01 on, under SHCASM_SYNTHESIZE_IMMEDIATE, the
// code that builds it if it fits 16 bits. Width SHCASM_SIZE_QUAD reads the
// size table with an unset column in the original. The native build leaves rec
// as it is.
void SHC_CDECL relax_mv_loc_record(shcasm_relax_record *rec,
                                   int pass);

// Size a MOVA_LC, which forms the address R15 plus a displacement in its
// register. At 0 it is a lone MOV, which can need a NOP after it under
// SHCASM_NOP_AFTER_R0_MOVE. A displacement from -128 to 127 adds an ADD. Any
// other is loaded first, as in a MOV_LOC, and then R15 is added.
void SHC_CDECL relax_mva_lc_record(shcasm_relax_record *rec,
                                   int pass);

// Size a MOVA_PC, which takes its target's address, and in pass one write its
// form. A target up to 0x3fe bytes past rec->pc + 4 takes the MOVA form. One up
// to 0x47d bytes past gets SHCASM_FORM_UNQUEUED and keeps 4 bytes if rec->size
// is 4 or more. Any other target takes a longword literal.
void SHC_CDECL relax_mva_pc_record(shcasm_relax_record *rec,
                                   int pass);

// Size a MOVI, a load of rec->value plus its label terms. A value from -128 to
// 127 without terms is a lone MOV. Any other value without terms takes a
// literal, a word where it fits 16 bits. From R01 on
// SHCASM_SYNTHESIZE_IMMEDIATE builds a 16-bit value in code instead. With
// terms, a GBR-relative symbol of $G0 needs no literal and one of $G1 a word.
// Any other sum takes a word where is_word_symbol_literal accepts it, and a
// longword otherwise.
void SHC_CDECL relax_movi_record(shcasm_relax_record *rec,
                                 int pass);

// Size an FMOV_IMM, which loads the longword literal rec->value into an FR. It
// is a MOVA to R0 and an FMOV.S, or with another scratch register a MOV.L, an
// LDS to FPUL and an FSTS.
void SHC_CDECL relax_movif_record(shcasm_relax_record *rec,
                                  int pass);

// Size a MOVA_FC, which forms the address of rec's label under pic. A MOV.L
// loads the label's distance from a new local label, a MOVA takes the local
// label's address, and an ADD joins the two. MOVA can address only a multiple
// of 4, so the local label goes before or after the ADD, wherever one falls.
// Pass one writes the local label's number, then a 0 for before or a 1 for
// after. In pass zero a number from g_literal_label_serial stands in for it.
void SHC_CDECL relax_mva_fc_record(shcasm_relax_record *rec,
                                   int pass);

// Give back what an ASM doesn't need of the 2 bytes its estimate holds for
// .ALIGN 4, once pass one knows its pc. A block of declared size keeps them
// only where it ends 2 bytes past a multiple of 4. One of unknown size gives
// them back where it starts off a multiple of 4. rec->size stays as it is.
void SHC_CDECL relax_inline_asm_record(shcasm_relax_record *rec,
                                       int pass);

// Size an FPRSET, which changes FPSCR through a register with a mask: STS, the
// mask's MOVI, AND or OR, and LDS. For width SHCASM_SIZE_QUAD the mask is
// SHCASM_FPSCR_PR, which OR sets. Any other ANDs SHCASM_FPSCR_CLEAR_PR_SZ.
void SHC_CDECL relax_fprset_record(shcasm_relax_record *rec,
                                   int pass);

// Lay out an RTE, BRA, JMP or RTS, which keeps its size, and the pool after
// it.
void SHC_CDECL relax_unconditional_branch_record(
    shcasm_relax_record *rec, int pass);

#if SHC_RELEASE == 5010
// Lay out an FADD or FSUB, which expands to a sequence of fixed size under
// SHCASM_R10_EXPAND_FLOAT_OPS. Pass one makes the sequence's two labels and
// writes each number to the spool. Without the option do nothing.
void SHC_CDECL relax_fadd_fsub_record(shcasm_relax_record *rec,
                                      int pass);

// Lay out an FMUL or FDIV, which expands to a sequence of fixed size under
// SHCASM_R10_EXPAND_FLOAT_OPS. The sequence loads 16.0 from the pool. Pass one
// makes its label and writes the number to the spool. Without the option do
// nothing.
void SHC_CDECL relax_fmul_fdiv_record(shcasm_relax_record *rec,
                                      int pass);
#endif

#endif // SHCASM_RELAX_H
