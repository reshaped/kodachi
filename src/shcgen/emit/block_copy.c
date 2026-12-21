// Copies made inline: a struct or an array moved as a block, and strcpy's copy
// of a string literal.
#include "shcgen_addr.h"
#include "shcgen_crt.h"
#include "shcgen_emit.h"
#include "shcgen_io.h"
#include "shcgen_psd.h"

#define EA_IS_DIRECT_OR_IMMEDIATE(ea)                                          \
    (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY ||                          \
     SHCGEN_EA_MODE(ea) == SHC_EA_IMMEDIATE)
// Whether ea, as strcpy's destination, is known to be four-byte aligned.
#define COPY_DEST_ALIGNED4(ea)                                                 \
    ((SHCGEN_EA_IS_FRAME(ea) && ((ea)->disp % 4) == 0) ||                      \
     (EA_IS_DIRECT_OR_IMMEDIATE(ea) && (ea)->labels == 0 &&                    \
      ((ea)->disp % 4) == 0) ||                                                \
     (EA_IS_DIRECT_OR_IMMEDIATE(ea) && (ea)->labels != 0 &&                    \
      SHCGEN_EA_LAB1(ea) == 0 &&                                               \
      SHCGEN_COPY_HAS_SECTION_OFFSET(SHCGEN_EA_LAB0(ea)) &&                    \
      (SHCGEN_COPY_SYMBOL_OFFSET(SHCGEN_EA_LAB0(ea), (ea)->disp) & 3U) == 0))

// A PSD record takes its operands, so each use of these passes copies.
#define EMIT_MOVE(size, from, to)                                              \
    emit_psd_for_node(SHC_OP_MOV, -1, 0, size, from, to, 0)
#define ADD_BYTES(bytes, reg)                                                  \
    emit_psd_for_node(SHC_OP_ADD, -1, 0, SHC_SIZE_LONG,                        \
                      new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, bytes, 0, 0),   \
                      reg, 0)

// A paired copy loads two registers before storing either.
#define COPIES_LONG_PAIRS (SHC_RELEASE == 5010 || SHC_RELEASE >= 5103)

// Set lead to the bytes from align_ea's address to its next long boundary. The
// remainder is never negative, so the first arm never runs. The originals have
// it all the same. Without it, emit_block_copy_macro is 24 bytes shorter in
// VC4's releases, and 31 in VC6's.
#define SET_LEAD(lead, align_ea)                                               \
    (lead) = (int)(SHCGEN_COPY_ALIGN_OFFSET(align_ea) & 3U);                   \
    if ((lead) < 0) {                                                          \
        (lead) = -(lead);                                                      \
    } else if ((lead) > 0) {                                                   \
        (lead) = 4 - (lead);                                                   \
    }

// The variables that hold emit_block_copy_macro's counts: the units a loop has
// moved or has left to move, the bytes up to the long boundary, and the bytes
// of whole longs and after them. VC4 builds the originals of R28 to R03 only
// with the counts in variables that the other operations use. VC6 builds those
// of R04 and later only with the last two in a struct, beside their sum, and
// with the bytes of whole longs taken from that sum again at their second
// use.
#if SHC_VC4 && SHC_RELEASE >= 5028
#define UNITS lead
#define PREFIX move_size
#define BULK lead
#define BULK_AGAIN lead
#define TAIL step
#elif SHC_VC6
#define UNITS units
#define PREFIX lead
#define BULK span.bulk
#define BULK_AGAIN (span.count - span.tail)
#define TAIL span.tail
#else
#define UNITS units
#define PREFIX lead
#define BULK rem
#define BULK_AGAIN rem
#define TAIL tail
#endif

void SHC_CDECL emit_block_copy_macro(unsigned short op, shcgen_ea *src,
                                     shcgen_ea *dst, shcgen_ea **temps,
                                     shcgen_ea *align_ea, shcgen_node *node)
{
#if SHC_VC4 && (SHC_RELEASE == 5028 || SHC_RELEASE == 5031 ||                  \
                SHC_RELEASE == 5032)
    signed char type;
    shcgen_ea *opnd_a;
    int step;
    int rem;
    int move_size;
    int lead;
#elif SHC_VC4 && SHC_RELEASE >= 5101
    int step;
    shcgen_ea *opnd_a;
    int move_size;
    int rem;
    signed char type;
    int lead;
#elif SHC_VC4 && SHC_RELEASE == 5010
    int move_size;
    int rem;
    int lead;
    int tail;
    int step;
    shcgen_ea *opnd_a;
    int units;
#else
    shcgen_ea *opnd_a;
    int lead;
    int step;
    int move_size;
    int units;
    int rem;
    signed char type;
#if SHC_VC6
    struct {
        int count;
        int tail;
        int bulk;
    } span;
#else
    int tail;
#endif
#endif

    if (op == SHCGEN_MACRO_COPY_BLOCK ||
        op == SHCGEN_MACRO_COPY_ALIGNED_WORDS) {
        lead = 0;
        if (op == SHCGEN_MACRO_COPY_ALIGNED_WORDS) {
#if SHC_VC4 && SHC_RELEASE == 5010
            // VC4.1 builds R10's original only with a type in each block. With
            // one type for both, it keeps the second in AL, where the original
            // loads it again.
            signed char type;

#endif
            type = (signed char)node->type;
            if (!SHCGEN_ALIGN_IS_4_FROM(type, node->type) &&
                SHCGEN_COPY_KNOWN_ALIGN(align_ea) &&
                SHCGEN_COPY_ALIGN_OFFSET(align_ea) != 0) {
                SET_LEAD(lead, align_ea)
            }
            step = 4;
            move_size = SHC_SIZE_LONG;
        } else {
#if SHC_VC4 && SHC_RELEASE == 5010
            signed char type;

#endif
            type = (signed char)node->type;
            if (SHCGEN_ALIGN_IS_1(type)) {
                step = 1;
                move_size = SHC_SIZE_BYTE;
            } else {
                step = 2;
                move_size = SHC_SIZE_WORD;
            }
        }
        rem = node->val - lead;
        if (op == SHCGEN_MACRO_COPY_ALIGNED_WORDS) {
            rem &= ~3;
        }
#if COPIES_LONG_PAIRS
        if (op == SHCGEN_MACRO_COPY_BLOCK) {
#endif
            for (UNITS = 0; UNITS < rem; UNITS += step) {
                EMIT_MOVE(move_size, copy_ea(src), copy_ea(*temps));
                src->disp += step;
                EMIT_MOVE(move_size, copy_ea(*temps), copy_ea(dst));
                dst->disp += step;
            }
#if COPIES_LONG_PAIRS
        } else {
            // A last unpaired long leaves src->disp and dst->disp unstepped.
            for (UNITS = rem / (2 * step); UNITS != 0; UNITS--) {
                EMIT_MOVE(move_size, copy_ea(src), copy_ea(*temps));
                src->disp += step;
                EMIT_MOVE(move_size, copy_ea(src), copy_ea(temps[1]));
                src->disp += step;
                EMIT_MOVE(move_size, copy_ea(*temps), copy_ea(dst));
                dst->disp += step;
                EMIT_MOVE(move_size, copy_ea(temps[1]), copy_ea(dst));
                dst->disp += step;
            }
            if ((rem & 4) != 0) {
                EMIT_MOVE(move_size, copy_ea(src), copy_ea(*temps));
                EMIT_MOVE(move_size, copy_ea(*temps), copy_ea(dst));
            }
        }
#endif
    } else if (op == SHCGEN_MACRO_COPY_PREFIX) {
        SET_LEAD(PREFIX, align_ea)
        if ((PREFIX & 1) != 0) {
            opnd_a = copy_ea(src);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_BYTE, opnd_a, copy_ea(*temps));
            EMIT_MOVE(SHC_SIZE_BYTE, copy_ea(*temps), copy_ea(dst));
            opnd_a = copy_ea(dst);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_REG);
            ADD_BYTES(1, opnd_a);
        }
        if ((PREFIX & 2) != 0) {
            opnd_a = copy_ea(src);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_WORD, opnd_a, copy_ea(*temps));
            EMIT_MOVE(SHC_SIZE_WORD, copy_ea(*temps), copy_ea(dst));
            opnd_a = copy_ea(dst);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_REG);
            ADD_BYTES(2, opnd_a);
        }
    } else if (op == SHCGEN_MACRO_COPY_REMAINDER) {
        SET_LEAD(lead, align_ea)
#if SHC_VC6
        span.count = span.tail = node->val - lead;
        span.tail %= 4;
        span.bulk = span.count - span.tail;
#else
        BULK = node->val - lead;
        TAIL = BULK % 4;
        BULK -= TAIL;
#endif
        opnd_a = copy_ea(src);
        opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_REG);
        ADD_BYTES(BULK, opnd_a);
        if (TAIL != 0) {
            opnd_a = copy_ea(dst);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_REG);
            ADD_BYTES(BULK_AGAIN, opnd_a);
        }
        if ((TAIL & 2) != 0) {
            opnd_a = copy_ea(src);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_WORD, opnd_a, copy_ea(*temps));
            EMIT_MOVE(SHC_SIZE_WORD, copy_ea(*temps), copy_ea(dst));
            if ((TAIL & 1) == 0) {
                goto rewind_source;
            }
            opnd_a = copy_ea(dst);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_REG);
            ADD_BYTES(2, opnd_a);
        }
        if ((TAIL & 1) != 0) {
            opnd_a = copy_ea(src);
            opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_BYTE, opnd_a, copy_ea(*temps));
            EMIT_MOVE(SHC_SIZE_BYTE, copy_ea(*temps), copy_ea(dst));
        }
    rewind_source:
        opnd_a = copy_ea(src);
        opnd_a->type = SHCGEN_EA_WITH_MODE(opnd_a->type, SHC_EA_REG);
        ADD_BYTES(-node->val, opnd_a);
    }
}

void SHC_CDECL emit_string_literal_copy(shcgen_node *node, shcgen_ea *src,
                                        shcgen_ea *dst, shcgen_ea **temps)
{
    int move_size;
    shcgen_ea *ea;
    shcgen_ea *right_ea;
    int chunks;
    int block_size;
    int step_bytes;
    shcgen_node *child;
    shcgen_sym_entry *symbol;
#if COPIES_LONG_PAIRS
    int offset = 0;
    signed char dst_advanced = 0;
#endif

    child = node->child;
    right_ea = SHCGEN_RESULT_EA(SHCGEN_SECOND_CHILD(node)->desc);
    symbol = &g_symbol_table[SHCGEN_ABS_INDEX((int)child->symx +
                                              SHCGEN_SYMBOL_BIAS)];
    block_size = symbol->detail.string_length;
    if (block_size <= SHCGEN_STRCPY_ALIGNED_LIMIT &&
        ((right_ea->type & SHCGEN_EA_ADDRESS) != 0 ||
         SHCGEN_EA_MODE(right_ea) == SHC_EA_IMMEDIATE) &&
        COPY_DEST_ALIGNED4(right_ea)) {
        move_size = SHC_SIZE_LONG;
        step_bytes = 4;
    } else {
        move_size = SHC_SIZE_BYTE;
        step_bytes = 1;
    }

#if COPIES_LONG_PAIRS
    // VC4.1 builds R10's and R03's originals only with step_bytes as the
    // divisor where it is 1. With a literal 1, both functions are 3 bytes
    // longer. VC6 builds the later ones from either.
    for (chunks = block_size / (step_bytes == 1 ? step_bytes : 2 * step_bytes);
         chunks != 0; chunks--) {
        ea = copy_ea(src);
        ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
        EMIT_MOVE(move_size, ea, copy_ea(temps[0]));
        if (step_bytes == 4) {
            ea = copy_ea(src);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
            EMIT_MOVE(move_size, ea, copy_ea(temps[1]));
        }
        // @(disp,Rn) reaches a long at most 60 bytes on, so the first eight
        // pairs store by displacement. At offset 64, dst's register first
        // advances by 64.
        if (step_bytes == 4 && offset < SHCGEN_MAX_DISP_LONG) {
            ea = copy_ea(dst);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_DISP);
            ea->disp = offset;
            EMIT_MOVE(move_size, copy_ea(temps[0]), ea);
            offset += 4;
            ea = copy_ea(dst);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_DISP);
            ea->disp = offset;
            EMIT_MOVE(move_size, copy_ea(temps[1]), ea);
            offset += 4;
        } else {
            if (step_bytes == 4 && offset == SHCGEN_MAX_DISP_LONG + 4) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                ADD_BYTES(offset, ea);
                dst_advanced = 1;
            }
            EMIT_MOVE(move_size, copy_ea(temps[0]), copy_ea(dst));
            if (step_bytes == 4) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                ADD_BYTES(4, ea);
                dst_advanced = 1;
                offset += 4;
                EMIT_MOVE(SHC_SIZE_LONG, copy_ea(temps[1]), copy_ea(dst));
            }
            if (chunks - 1 != 0 || (step_bytes == 4 && (block_size & 7) != 0)) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                ADD_BYTES(step_bytes, ea);
                dst_advanced = 1;
                offset += 4;
            }
        }
    }
    if (step_bytes == 4) {
        if ((block_size & 4) != 0) {
            ea = copy_ea(src);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_LONG, ea, copy_ea(temps[0]));
            if (offset < SHCGEN_MAX_DISP_LONG) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_DISP);
                ea->disp = offset;
                EMIT_MOVE(SHC_SIZE_LONG, copy_ea(temps[0]), ea);
            } else {
                if (offset == SHCGEN_MAX_DISP_LONG + 4) {
                    ea = copy_ea(dst);
                    ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                    ADD_BYTES(offset, ea);
                    dst_advanced = 1;
                }
                EMIT_MOVE(SHC_SIZE_LONG, copy_ea(temps[0]), copy_ea(dst));
                if ((block_size & 3) != 0) {
                    ea = copy_ea(dst);
                    ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                    ADD_BYTES(4, ea);
                    dst_advanced = 1;
                }
            }
            offset += 4;
        }
        if ((block_size & 2) != 0) {
            ea = copy_ea(src);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_WORD, ea, copy_ea(temps[0]));
            if (!dst_advanced) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                ADD_BYTES(offset, ea);
                dst_advanced = 1;
            }
            EMIT_MOVE(SHC_SIZE_WORD, copy_ea(temps[0]), copy_ea(dst));
            if ((block_size & 1) != 0) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                ADD_BYTES(2, ea);
                dst_advanced = 1;
            }
            offset += 2;
        }
        if ((block_size & 1) != 0) {
            if (!dst_advanced) {
                ea = copy_ea(dst);
                ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
                ADD_BYTES(offset, ea);
            }
            // An odd last byte is the string's NUL, which MOV #0 makes without
            // a load.
            emit_psd_for_node(SHC_OP_MOVI, -1, 0, SHC_SIZE_LONG,
                              new_ea_operand(SHC_EA_IMMEDIATE, -1, -1, 0, 0, 0),
                              copy_ea(temps[0]), 0);
            EMIT_MOVE(SHC_SIZE_BYTE, copy_ea(temps[0]), copy_ea(dst));
        }
    }
#else
    for (chunks = block_size / step_bytes; chunks != 0; chunks--) {
        ea = copy_ea(src);
        ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
        EMIT_MOVE(move_size, ea, copy_ea(temps[0]));
        EMIT_MOVE(move_size, copy_ea(temps[0]), copy_ea(dst));
        if (chunks != 1 || (step_bytes == 4 && (block_size & 3) != 0)) {
            ea = copy_ea(dst);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
            ADD_BYTES(step_bytes, ea);
        }
    }

    if (step_bytes == 4) {
        if ((block_size & 2) != 0) {
            ea = copy_ea(src);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_WORD, ea, copy_ea(temps[0]));
            EMIT_MOVE(SHC_SIZE_WORD, copy_ea(temps[0]), copy_ea(dst));
            if ((block_size & 1) == 0) {
                return;
            }
            ea = copy_ea(dst);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_REG);
            ADD_BYTES(2, ea);
        }
        if ((block_size & 1) != 0) {
            ea = copy_ea(src);
            ea->type = SHCGEN_EA_WITH_MODE(ea->type, SHC_EA_POSTINC);
            EMIT_MOVE(SHC_SIZE_BYTE, ea, copy_ea(temps[0]));
            EMIT_MOVE(SHC_SIZE_BYTE, copy_ea(temps[0]), copy_ea(dst));
        }
    }
#endif
}
