// SHCPEP reserves space as it walks the records. SHCASM decides
// the final addresses after branch relaxation.
#include "shcpep_io.h"
#include "shcpep_records.h"
#include "shcpep_state.h"

#define MSG_SHARED_PIC_LITERAL 4851

#if SHC_RELEASE >= 5104
// From R04 on this file defines g_pool_reloc_seq. Before R04,
// shcpep_data.c does. Seeing the definition, VC6 in R04 to R13 loads 32 bits
// from the aligned short before negating it.
short g_pool_reloc_seq = -32768;
#endif

#if SHC_RELEASE >= 5103
static int s_pool_lit_bytes = 0;
static int s_pool_code_bytes = 0;
#define LIT_BYTES s_pool_lit_bytes
#define CODE_BYTES s_pool_code_bytes
#define FIND(table, value, labels) find_pool_literal(table, value, labels, 0)
#define ADD(table, value, labels) add_pool_literal(table, value, labels, 0)
#else
static struct {
    int literals;
    int code;
} s_current_pool = {0, 0};
#define LIT_BYTES s_current_pool.literals
#define CODE_BYTES s_current_pool.code
#define FIND find_pool_literal
#define ADD add_pool_literal
#endif

#include "shcpep_literals.h"

#include "shcpep_alloc.h"

// MOV.W and MOV.L reach 255 words and 255 longs, respectively.
// SHCPEP leaves 48 bytes of each reach unused.
#define WORD_REACH (255 * 2)
#define LONG_REACH (255 * 4)
#define MARGIN 48
#define REACH(word) (((word) ? WORD_REACH : LONG_REACH) - MARGIN)
#define OUT_OF_REACH 1024
#define SWITCH_SPACE 1024
#define BRANCH_AND_SLOT 4

// Each end is already even. SHCASM can therefore spend at most
// 30 bytes per end on 32-byte alignment. Its 16-byte option only
// aligns the end of the pool, at a cost of up to 14 bytes.
#define ALIGN32 0x0800
#define PAD32 (2 * 30)
#define PAD16 14

// R10's expansions of FMUL and FDIV load 16.0f. Later releases
// have a separate FPRSET record for changing FPSCR.
#define FLOAT_SIXTEEN 0x41800000
#define FPSCR_SET_PR 0x80000
#define FPSCR_CLEAR_PR_SZ (~0x180000)

// None of these records contributes to the span's code count.
// PROGRAM prevents the next merge without emptying the tables.
#define SPAN_BOUNDARY_OR_TABLE(rec)                                            \
    ((rec)->op == SHC_OP_CASEJMP || (rec)->op == SHC_OP_CTBL ||                \
     (rec)->op == SHC_OP_PROGRAM || (rec)->op == SHC_OP_CENT ||                \
     ((rec)->op == SHC_OP_ASM && (rec)->u2.asm_size == 0))

#define CURRENT_FRAME g_func_aux_table[g_cur_func_idx]
#if SHC_VC6
#define FRAME_BITS(mask) ((short)(CURRENT_FRAME.flags & (mask)))
#else
#define FRAME_BITS(mask) (CURRENT_FRAME.flags & (mask))
#endif
#define LOCAL_MEMBER(field)                                                    \
    ((rec->misc & SHCPEP_MOV_LOC_STORE) ? rec->u2.ea2->field                   \
                                        : rec->u1.ea1->field)

// From R01 on SHCASM can synthesize a signed word from immediates,
// leaving no literal for the pool.
#if SHC_RELEASE >= 5101
#define BUILD_WORD                                                             \
    (g_driver_info_dup->extra_assembler & SHCPEP_SYNTHESIZE_IMMEDIATE)
#else
#define BUILD_WORD 0
#endif

#define HAS_WORD(value, labels) FIND(&g_word_pool_table, value, labels)
#define HAS_LONG(value, labels) FIND(&g_long_pool_table, value, labels)
#define ADD_WORD(value, labels) ADD(&g_word_pool_table, value, labels)
#define ADD_LONG(value, labels) ADD(&g_long_pool_table, value, labels)
#define COUNT_WORD()                                                           \
    do {                                                                       \
        new_bytes = 2;                                                         \
        g_pool_cur_has_word = 1;                                               \
    } while (0)

// Even displacements 32768 and 32769 select the shorter reach,
// though they need a long literal.
#define COUNT_DISPLACEMENT()                                                   \
    do {                                                                       \
        if (value <= 32767 && value >= -32768) {                               \
            new_bytes = 2;                                                     \
        } else {                                                               \
            new_bytes = 4;                                                     \
        }                                                                      \
        if (value <= 32769 && value >= -32768) {                               \
            g_pool_cur_has_word = 1;                                           \
        }                                                                      \
    } while (0)

#define COUNT_EXIT_ADJUSTMENT()                                                \
    do {                                                                       \
        value = CURRENT_FRAME.exit_sp_adjust + CURRENT_FRAME.frame_size;       \
        if (value > 127 || value < -128) {                                     \
            if (value >= -32768 && value <= 32767) {                           \
                if (!BUILD_WORD && !HAS_WORD(value, 0)) {                      \
                    COUNT_WORD();                                              \
                }                                                              \
            } else if (!HAS_LONG(value, 0)) {                                  \
                new_bytes = 4;                                                 \
            }                                                                  \
        }                                                                      \
    } while (0)

// The second label distinguishes PC-relative references to the same
// symbol at different addresses. A PIC literal is never entered.
#define COUNT_PIC_LITERAL(addend)                                              \
    do {                                                                       \
        label->lab1 = (short)-g_pool_reloc_seq;                                \
        ++g_pool_reloc_seq;                                                    \
        if (!HAS_LONG(addend, label)) {                                        \
            new_bytes = 4;                                                     \
        } else {                                                               \
            report_compiler_message(0, 0, MSG_SHARED_PIC_LITERAL, 0, 0);       \
        }                                                                      \
    } while (0)

#define WRITE_FLAG()                                                           \
    do {                                                                       \
        if (write_file_bytes(fp, &keep, sizeof(keep)) == -1) {                 \
            report_compiler_message(0, 0, SHC_MSG_WRITE_FAILED, 0, 0);         \
        }                                                                      \
    } while (0)

#define WRITE_IF_RESERVED()                                                    \
    do {                                                                       \
        if (reservation != 0) {                                                \
            WRITE_FLAG();                                                      \
            g_pool_skip_merge = 0;                                             \
        } else {                                                               \
            g_pool_skip_merge = 1;                                             \
        }                                                                      \
    } while (0)

#define CLEAR_TABLES()                                                         \
    do {                                                                       \
        clear_pool_literal_table(&g_word_pool_table);                          \
        clear_pool_literal_table(&g_long_pool_table);                          \
        clear_pool_literal_table(&g_disp_pool_table);                          \
    } while (0)

#if SHC_RELEASE == 5010
#define ALIGN_BOTH_ENDS 0
#else
#define ALIGN_BOTH_ENDS (g_driver_info_dup->extra_assembler & ALIGN32)
#endif

// The BRA and delay slot before a split pool move it four bytes
// farther from the first load. ASM of known size normally contributes
// code. When it forces a split its bytes go uncounted and the next
// pool cannot merge back across it.
#define SPLIT_BEFORE_RECORD(has_word)                                          \
    do {                                                                       \
        g_pool_prev_lit_bytes = LIT_BYTES;                                     \
        reservation = (short)LIT_BYTES;                                        \
        if (ALIGN_BOTH_ENDS && reservation != 0) {                             \
            reservation += PAD32;                                              \
        } else if (g_driver_info_dup->align16 && reservation != 0) {           \
            reservation += PAD16;                                              \
        }                                                                      \
        g_pool_prev_code_bytes = CODE_BYTES + BRANCH_AND_SLOT;                 \
        keep = 1;                                                              \
        g_pool_prev_has_word = (has_word);                                     \
        WRITE_IF_RESERVED();                                                   \
        CLEAR_TABLES();                                                        \
        CODE_BYTES = 0;                                                        \
        LIT_BYTES = 0;                                                         \
        if (has_word) {                                                        \
            g_pool_cur_has_word = 0;                                           \
        }                                                                      \
        if (rec->op == SHC_OP_ASM) {                                           \
            g_pool_prev_code_bytes = OUT_OF_REACH;                             \
            code = 0;                                                          \
        }                                                                      \
    } while (0)

#if SHC_RELEASE >= 5104
int SHC_CDECL decide_literal_pool_placement(shcpep_psd *rec, shc_file *fp)
#else
short SHC_CDECL decide_literal_pool_placement(shcpep_psd *rec, shc_file *fp)
#endif
{
    // VC4.1's R10, R32 and R01 switch on a copy of the opcode. Switching on
    // rec->op, R32 adds new_bytes first in the three reach tests instead of
    // last. R10 and R01 change in 1024 and 145 bytes.
#if SHC_VC4 &&                                                                 \
    (SHC_RELEASE == 5010 || SHC_RELEASE == 5031 ||                             \
     SHC_RELEASE == 5032 || SHC_RELEASE == 5101)
    unsigned char op;
#endif

    // Declaring new_bytes first makes R28's VC4.1 add it before the
    // span counts in all three reach tests.
#if SHC_VC4 && SHC_RELEASE == 5028
    int new_bytes;
#endif
    short reservation;
    shcpep_ea *pending;
#if !SHC_VC4 || SHC_RELEASE != 5028
    int new_bytes;
#endif
    int code;
    shcpep_label_ref *label;
    int value;
    int reach;
    unsigned char keep;
#if SHC_VC6
    int prev_literals;
#else
    int prev_code;
#endif

    reservation = 0;
    pending = 0;
    new_bytes = 0;
    code = 0;

#if SHC_VC6
    if (!SPAN_BOUNDARY_OR_TABLE(rec)) {
#else
#if SHC_VC4
    // In R10 to R03 the first JE skips the second CASEJMP test. Without this
    // entry VC4.1 lands on the test itself.
    if (rec->op == SHC_OP_CASEJMP) {
        goto close_span;
    }
#endif
    if (SPAN_BOUNDARY_OR_TABLE(rec)) {
#include "literal_boundary.inc"
    } else {
#endif
        // A record can cause a split on code size alone.
        code = compute_record_code_size(rec);
#include "literal_requirements.inc"

        if (rec->op == SHC_OP_RTS || rec->op == SHC_OP_RTE ||
            rec->op == SHC_OP_BRA || rec->op == SHC_OP_JUMP ||
            rec->op == SHC_OP_JMP || rec->op == SHC_OP_EXIT ||
            rec->op == SHC_OP_RETURN) {
            if (ALIGN_BOTH_ENDS) {
                new_bytes += PAD32;
            } else if (g_driver_info_dup->align16) {
                new_bytes += PAD16;
            }
            reach =
                REACH(g_pool_prev_has_word == 1 || g_pool_cur_has_word == 1);
            // VC6 in R04 to R13 needs the previous pool's literal bytes read
            // first. In VC4.1's order the function is four bytes longer.
#if SHC_VC6
            prev_literals = g_pool_prev_lit_bytes;
            if (prev_literals + g_pool_prev_code_bytes + LIT_BYTES +
                        CODE_BYTES + code + new_bytes <=
                    reach &&
                g_pool_skip_merge != 1) {
#else
            prev_code = g_pool_prev_code_bytes;
            if (CODE_BYTES + LIT_BYTES + code + new_bytes + prev_code +
                        g_pool_prev_lit_bytes <=
                    reach &&
                g_pool_skip_merge != 1) {
#endif
                g_pool_prev_lit_bytes += LIT_BYTES + new_bytes;
                reservation = (short)g_pool_prev_lit_bytes;
                g_pool_prev_code_bytes += CODE_BYTES + code;
                keep = 0;
                if (g_word_pool_table.head != 0 || g_pool_cur_has_word == 1) {
                    g_pool_prev_has_word = 1;
                }
            } else {
                g_pool_prev_lit_bytes = LIT_BYTES + new_bytes;
                reservation = (short)g_pool_prev_lit_bytes;
                g_pool_prev_code_bytes = CODE_BYTES + code;
                keep = 1;
                if (g_word_pool_table.head != 0 || g_pool_cur_has_word == 1) {
                    g_pool_prev_has_word = 1;
                } else {
                    g_pool_prev_has_word = 0;
                }
                g_pool_skip_merge = 0;
            }
            WRITE_FLAG();
            CLEAR_TABLES();
            new_bytes = 0;
            code = 0;
            CODE_BYTES = 0;
            LIT_BYTES = 0;
            g_pool_cur_has_word = 0;
            // BRAF can split the span here. A nonempty split writes a 1
            // to .lit even though no .ofb record carries the reservation.
        } else if (g_word_pool_table.head == 0 && g_pool_cur_has_word != 1) {
            if (CODE_BYTES + LIT_BYTES + code + new_bytes >
                LONG_REACH - MARGIN) {
                SPLIT_BEFORE_RECORD(0);
            }
        } else if (CODE_BYTES + LIT_BYTES + code + new_bytes >
                   WORD_REACH - MARGIN) {
            SPLIT_BEFORE_RECORD(1);
        }

        // A split may have removed literals found in the first pass.
        // JUMP, EXIT and RETURN have already closed their pool.
#define COMMIT_LITERALS
#include "literal_requirements.inc"
#undef COMMIT_LITERALS
        if (pending != 0) {
            if (rec->op == SHC_OP_MOV_LOC || rec->op == SHC_OP_MOVA_LC) {
                ADD(&g_disp_pool_table, pending->disp, pending->labels);
            } else if (new_bytes == 2) {
                ADD_WORD(pending->disp, pending->labels);
            } else {
                ADD_LONG(pending->disp, pending->labels);
            }
        }
#if SHC_VC6
    } else {
#include "literal_boundary.inc"
#endif
    }
    LIT_BYTES += new_bytes;
    CODE_BYTES += code;
    if (reservation != 0) {
#if SHC_RELEASE >= 5104
        return reservation + SHCPEP_POOL_PADDING;
#else
        return (short)(reservation + SHCPEP_POOL_PADDING);
#endif
    }
    return 0;
}
