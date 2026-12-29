// The placement of the literal pools with optimization off. SHCASM lays the
// pools out, and decide_literal_pool_placement reserves their room as
// emit_psd_record emits each record.
//
// A load reaches its literal by an 8-bit displacement, so a pool has to stay in
// reach of each load that uses it. A pool goes after a transfer or a CASEJMP. A
// pool also goes before an ASM of unknown size, and before a record that would
// carry the segment out of reach. emit_psd_record writes a BRA over these last
// two, and doesn't pass that BRA here.
//
// A .lit byte of 1 keeps the pool before where it is. A 0 merges it: its
// literals move into the new pool. SHCASM skips the first byte, since no pool
// comes before the first.
#include "shcgen_literals.h"
#include "shcgen_memory.h"
#include "shcgen_psd.h"
#include "shcgen_request.h"
#include "shcgen_sym_io.h"
#if defined(SHC_SF3)
#include "shcgen_v4_rules.h"
#endif

// MOV.W @(disp,PC) reaches 255 words, and MOV.L 255 longs. The code and
// literals a reach test counts stay POOL_MARGIN bytes short of that reach.
// POOL_OUT_OF_REACH exceeds every reach. Stored in s_pool_carried_code_bytes,
// it fails every merge test. CASEJMP reserves POOL_OUT_OF_REACH bytes too.
// Each reservation adds POOL_LONG_ALIGN_PAD, a halfword to align the long
// literals. At a split, a BRA and its delay slot jump over the pool: that is
// POOL_BRANCH_AROUND_BYTES of code.
#define POOL_WORD_REACH (255 * 2)
#define POOL_LONG_REACH (255 * 4)
#define POOL_MARGIN 48
#define POOL_WORD_LIMIT (POOL_WORD_REACH - POOL_MARGIN)
#define POOL_LONG_LIMIT (POOL_LONG_REACH - POOL_MARGIN)
#define POOL_OUT_OF_REACH 1024
#define POOL_LONG_ALIGN_PAD 2
#define POOL_BRANCH_AROUND_BYTES 4

#define MOV_LOC_IS_STORE(rec) (((rec)->misc & SHCGEN_MOV_LOC_STORE) != 0)

// Whether the segment needs a word load's reach. It does for a word or frame
// offset literal in its tables. A new word literal the first pass found needs
// it too. So does an ENTER while s_pool_after_enter marks it, and an EXIT or
// RETURN. SHCASM may load a frame offset, or a prologue's or epilogue's
// literal, as a word.
#define SEGMENT_NEEDS_WORD_REACH()                                             \
    (s_word_literal_table.head != 0 ||                                         \
     s_frame_offset_literal_table.head != 0 || s_pool_segment_has_word == 1 || \
     s_pool_after_enter == 1 || s_pool_after_exit == 1)

// Under SHCGEN_ASM_ALIGN32, SHCASM pads both ends of a pool to 32 bytes. Under
// align16 it aligns only the pool's end, to 16 bytes. Each padded end starts at
// an even address, so it costs at most 30 bytes or 14. POOL_ALIGN32_PAD covers
// two ends, and POOL_ALIGN16_PAD one.
#define POOL_ALIGN16_PAD 14
#define POOL_ALIGN32_PAD (30 + 30)

// FPRSET's literal, the FPSCR mask SHCASM's expansion loads. 0x00080000
// sets PR for SHCGEN_FPRSET_DOUBLE, and 0xffe7ffff clears PR and SZ for
// any other flags.
#define FPRSET_MASK(flags)                                                     \
    (((flags) & SHC_SIZE_MASK) == SHCGEN_FPRSET_DOUBLE ? 0x00080000            \
                                                       : (int)0xffe7ffffU)

// Under R10's SHCGEN_ASM_EXPAND_FLOAT_OPS, SHCASM expands FADD, FSUB, FMUL
// and FDIV into sequences. Those of FMUL and FDIV load 16.0f,
// FLOAT_SIXTEEN, from a long literal.
#define FLOAT_SIXTEEN 0x41800000

// s_pool_code_bytes and s_pool_pending_literal_bytes count the segment's code
// and literals. The three tables hold the literals a later record can share,
// each once. s_pool_carried_literal_bytes counts the previous pool's literals,
// and s_pool_carried_code_bytes the code of the segments they came from.
static shcgen_literal_table s_word_literal_table;
static shcgen_literal_table s_long_literal_table;
static shcgen_literal_table s_frame_offset_literal_table;
static int s_pool_pending_literal_bytes = 0;
static int s_pool_code_bytes = 0;
static int s_pool_carried_literal_bytes = 0;
static int s_pool_carried_code_bytes = 0;
// s_pool_flush_pending is 1 from an empty pool at a split or an ASM to the
// next .lit byte. If a transfer writes that byte, it writes 1.
// s_pool_carried_has_word is 1 when the previous pool needs a word load's
// reach. The first pass sets s_pool_segment_has_word when it finds a word
// literal new to the segment. The flag stays 1 until the segment ends. An
// ENTER sets s_pool_after_enter, and an EXIT or the segment's end clears it.
// s_pool_after_exit is 1 only during the call that places an EXIT or RETURN.
// s_literal_label_serial gives each PIC label literal its lab1,
// -s_literal_label_serial, and then advances.
static int s_pool_flush_pending = 0;
static signed char s_pool_carried_has_word = 0;
static signed char s_pool_segment_has_word = 0;
static signed char s_pool_after_enter = 0;
static signed char s_pool_after_exit = 0;
static short s_literal_label_serial = (short)0x8000;

#if SHC_RELEASE >= 5103
#define FIND_LITERAL(t, v, l) find_pool_literal(t, v, l, 0)
#define ADD_LITERAL(t, v, l) add_pool_literal(t, v, l, 0)
#else
#define FIND_LITERAL find_pool_literal
#define ADD_LITERAL add_pool_literal
#endif

#if SHC_RELEASE >= 5104
unsigned int SHC_CDECL decide_literal_pool_placement(shcgen_psd *rec,
                                                     shcgen_file *lit_out)
#else
short SHC_CDECL decide_literal_pool_placement(shcgen_psd *rec,
                                              shcgen_file *lit_out)
#endif
{
    short pool_bytes;
    shcgen_ea *pending_ea;
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5031 || SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
    // Nothing reads literal_slot. VC4.1 gives pending_ea a stack slot, as
    // R32's and R01's originals do, only where its address is taken.
    shcgen_ea **literal_slot = &pending_ea;
#endif
    unsigned char flush_previous;
    int literal_bytes;
    int code_bytes;
    shcgen_label_ref *probe_ref;
    shcgen_label_ref *insert_ref;
    short target_label;
    int limit;
#if SHC_RELEASE != 5010
    int lit_val;
#endif
    // VC4.1 builds R10's original only with both switches on a byte, and R28's
    // and R03's only with the first on a byte of its own, opcode. VC6 builds
    // R04 to R13's only without opcode, which makes it 3260 bytes, not 3256.
#if SHC_RELEASE == 5010
    unsigned char op;
#else
    int op;
#endif
#if SHC_VC4 && SHC_RELEASE >= 5028
    unsigned char opcode;
#endif

    pool_bytes = 0;
    pending_ea = 0;
    literal_bytes = 0;
    code_bytes = 0;
    // CASEJMP, CTBL, PROGRAM, CENT and an ASM of unknown size count no code.
    // CASEJMP and the ASM end the segment, and PROGRAM stops the next merge.
    // An ASM of known size counts its bytes as an instruction does. From R04
    // the if below asks the opposite, whether rec counts code, so
    // literal_record.inc is its first branch. VC6 orders the additions in the
    // reach tests by each counter's first use in the function.
#if SHC_RELEASE >= 5104
    if (rec->op != SHC_OP_CASEJMP && rec->op != SHC_OP_CTBL &&
        rec->op != SHC_OP_PROGRAM && rec->op != SHC_OP_CENT &&
        (rec->op != SHC_OP_ASM || rec->second.asm_size != 0)) {
#include "literal_record.inc"
    } else {
#else
    if (rec->op == SHC_OP_CASEJMP || rec->op == SHC_OP_CTBL ||
        rec->op == SHC_OP_PROGRAM || rec->op == SHC_OP_CENT ||
        (rec->op == SHC_OP_ASM && rec->second.asm_size == 0)) {
#endif
        if (rec->op == SHC_OP_CASEJMP || rec->op == SHC_OP_ASM) {
            // An ASM of unknown size ends the segment. A segment with code or
            // literals gets a pool here. That pool takes the previous pool's
            // literals too while all stay in reach. That reach is a word
            // load's only if the previous pool needs it. s_pool_flush_pending
            // goes untested here.
            if (rec->op == SHC_OP_ASM) {
                if (s_pool_code_bytes + s_pool_pending_literal_bytes != 0) {
                    limit = ((s_pool_carried_has_word == 1) ? POOL_WORD_REACH
                                                            : POOL_LONG_REACH) -
                            POOL_MARGIN;
                    if (s_pool_code_bytes + s_pool_pending_literal_bytes +
                            s_pool_carried_code_bytes +
                            s_pool_carried_literal_bytes >
                        limit) {
                        pool_bytes = (short)s_pool_pending_literal_bytes;
                        flush_previous = 1;
                    } else {
                        pool_bytes = (short)(s_pool_carried_literal_bytes +
                                             s_pool_pending_literal_bytes);
                        flush_previous = 0;
                    }
                    if (pool_bytes != 0) {
                        if (write_file_bytes(lit_out, &flush_previous, 1) ==
                            -1) {
                            report_compiler_message(
                                0, 0, SHCGEN_MSG_WRITE_FAILED, 0, 0);
                        }
                        s_pool_flush_pending = 0;
                    } else {
                        s_pool_flush_pending = 1;
                    }
                }
            }
            if (rec->op == SHC_OP_CASEJMP) {
                // CASEJMP reserves POOL_OUT_OF_REACH bytes, literals or
                // not, and writes no .lit byte. emit_psd_record advances the
                // section's location by the reservation, but the .ofa
                // CASEJMP record carries no pool size.
                pool_bytes = POOL_OUT_OF_REACH;
            }
            clear_pool_literal_table(&s_word_literal_table);
            clear_pool_literal_table(&s_long_literal_table);
            clear_pool_literal_table(&s_frame_offset_literal_table);
            // No later pool merges literals from before this record. With no
            // literals in the segment or the previous pool, the previous
            // pool's code count restarts at 0. A count already at
            // POOL_OUT_OF_REACH stays.
            if (s_pool_carried_literal_bytes + s_pool_pending_literal_bytes !=
                0) {
                s_pool_carried_code_bytes = POOL_OUT_OF_REACH;
            } else if (s_pool_carried_code_bytes < POOL_OUT_OF_REACH) {
                s_pool_carried_code_bytes = 0;
            }
            s_pool_carried_literal_bytes = 0;
            s_pool_code_bytes = 0;
            s_pool_pending_literal_bytes = 0;
            s_pool_segment_has_word = 0;
            s_pool_after_enter = 0;
            s_pool_after_exit = 0;
            s_pool_carried_has_word = 0;
        } else if (rec->op == SHC_OP_PROGRAM) {
            s_pool_carried_code_bytes = POOL_OUT_OF_REACH;
        }
#if SHC_RELEASE >= 5104
    }
#else
        goto finish;
    }
#include "literal_record.inc"
finish:
#endif
    s_pool_pending_literal_bytes += literal_bytes;
    s_pool_code_bytes += code_bytes;
    return pool_bytes ? pool_bytes + POOL_LONG_ALIGN_PAD : 0;
}

void SHC_CDECL write_final_literal_pool_flag(shcgen_file *fp)
{
    unsigned char flag;

    flag = 1;
    if (write_file_bytes(fp, &flag, 1) == -1) {
        report_compiler_message(0, 0, SHCGEN_MSG_WRITE_FAILED, 0, 0);
    }
}
