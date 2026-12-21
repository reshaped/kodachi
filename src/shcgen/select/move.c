// Template selection for pushes, moves and structure or array assignments.
#include "shcgen_instructions.h"
#include "shcgen_io.h"
#include "shcgen_reg_choice.h"
#include "shcgen_scratch_reg.h"
#include "shcgen_select.h"

// The largest blocks copied inline, by byte, word or longword moves. Each
// is 16 moves, as far as @(disp,Rn)'s 4-bit displacement reaches.
#define MAX_BYTE_COPY 16
#define MAX_WORD_COPY 32
#define MAX_LONG_COPY 64
#define SINGLE_TRANSFER(type, bytes)                                           \
    ((SHCGEN_ALIGN_IS_1(type) && (bytes) == 1) ||                              \
     (SHCGEN_ALIGN_IS_2(type) && (bytes) == 2) ||                              \
     (SHCGEN_ALIGN_IS_4(type) && (bytes) == 4))
#define SHORT_COPY_FITS(type, bytes)                                           \
    ((SHCGEN_ALIGN_IS_1(type) && (bytes) <= MAX_BYTE_COPY) ||                  \
     (SHCGEN_ALIGN_IS_2(type) && (bytes) <= MAX_WORD_COPY))
#define MAX_SHORT_DISP(type)                                                   \
    (SHCGEN_ALIGN_IS_1(type) ? SHCGEN_MAX_DISP_BYTE : SHCGEN_MAX_DISP_WORD)

// The displacement of a block copy's last width-byte move. disp is the
// block's displacement, and size its bytes. A block copy tests the result
// against the addressing mode's limit. The sum wraps at 32 bits and then
// compares as a signed int.
#define LAST_DISP(disp, size, width)                                           \
    ((int)((unsigned int)(disp) + (size) - (width)))

#define EA_IS_INDIRECT_OR_DISPLACED(ea)                                        \
    (SHCGEN_EA_MODE(ea) == SHC_EA_INDIRECT || SHCGEN_EA_MODE(ea) == SHC_EA_DISP)

// Whether a longword copy reaches ea's whole block from ea's own base. It
// does from @Rn or @(disp,Rn) without labels or the frame base, to a last
// disp of SHCGEN_MAX_DISP_LONG. A copy table's index for ea's side is 0
// where it does. No test refuses a negative disp.
#define DIRECT_LONG_COPY(ea, bytes)                                            \
    DIRECT_LONG_COPY_IF(EA_IS_INDIRECT_OR_DISPLACED(ea), ea, bytes)
#define DIRECT_LONG_COPY_IF(based, ea, bytes)                                  \
    ((ea) != 0 && (based) && (ea)->labels == 0 &&                              \
     (ea)->base != SHCGEN_FRAME_BASE &&                                        \
     LAST_DISP((ea)->disp, bytes, 4) <= SHCGEN_MAX_DISP_LONG)

// The same for a copy by bytes or words, as type's alignment has it. Its moves
// go through R0, which the base must then leave alone.
#define SHORT_WIDTH(type) (SHCGEN_ALIGN_IS_1(type) ? 1 : 2)
#define DIRECT_SHORT_COPY(type, ea, bytes)                                     \
    DIRECT_SHORT_COPY_IF(EA_IS_INDIRECT_OR_DISPLACED(ea), type, ea, bytes)
#define DIRECT_SHORT_COPY_IF(based, type, ea, bytes)                           \
    ((ea) != 0 && (based) && (ea)->base != SHC_REG_R0 && (ea)->labels == 0 &&  \
     (ea)->base != SHCGEN_FRAME_BASE &&                                        \
     LAST_DISP((ea)->disp, bytes, SHORT_WIDTH(type)) <= MAX_SHORT_DISP(type))

// Whether ea's address is known here to be a multiple of 4. index and second
// are ea's labels, lab0 and lab1. The SHCGEN_SCLASS_GLOBAL test reads lab0 as
// global_index.
#define EA_ALIGNED4(ea, index, second, global_index)                           \
    ((SHCGEN_EA_IS_FRAME(ea) && ((ea)->disp % 4) == 0) ||                      \
     (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels == 0 &&    \
      ((ea)->disp % 4) == 0) ||                                                \
     (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels != 0 &&    \
      (second) == 0 &&                                                         \
      SHCGEN_COPY_HAS_SECTION_OFFSET_FROM(index, global_index) &&              \
      (SHCGEN_COPY_SYMBOL_OFFSET(index, (ea)->disp) & 3U) == 0))
#define EA_IS_ALIGNED4(ea)                                                     \
    EA_ALIGNED4(ea, SHCGEN_EA_LAB0(ea), SHCGEN_EA_LAB1(ea), SHCGEN_EA_LAB0(ea))

// SHCGEN_COPY_KNOWN_ALIGN, from the same labels. single_label tells that ea
// has no lab1.
#define EA_KNOWN_ALIGN(ea, index, single_label, global_index)                  \
    (SHCGEN_EA_IS_FRAME(ea) ||                                                 \
     (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels == 0) ||   \
     (SHCGEN_EA_MODE(ea) == SHCGEN_EA_DIRECT_MEMORY && (ea)->labels != 0 &&    \
      (single_label) &&                                                        \
      SHCGEN_COPY_HAS_SECTION_OFFSET_FROM(index, global_index)))

// The kind of type, src's addressing mode, and whether src is @Rn or
// @(disp,Rn). VC4.1 and VC4.2 build the originals only with the first two kept
// in type_kind and mode, and with mode taking src's type for the last. VC4.0
// builds R01's only without those locals, which KEEP then leaves out.
#if SHC_VC4 && SHC_RELEASE != 5101
#define PUSH_FROM_BASE                                                         \
    (((mode = src->type) & SHC_EA_MODE_MASK) == SHC_EA_INDIRECT ||             \
     (mode & SHC_EA_MODE_MASK) == SHC_EA_DISP)
#else
#define PUSH_FROM_BASE EA_IS_INDIRECT_OR_DISPLACED(src)
#endif
#if SHC_VC4 && SHC_RELEASE == 5101
#define PUSH_TYPE (type & SHCGEN_TY_KIND_MASK)
#define PUSH_MODE SHCGEN_EA_MODE(src)
#define KEEP(code)
#else
#define PUSH_TYPE SHCGEN_KEPT(type_kind, (type & SHCGEN_TY_KIND_MASK))
#define PUSH_MODE SHCGEN_KEPT(mode, SHCGEN_EA_MODE(src))
#define KEEP(code) code
#endif

shcgen_tmpl_header *SHC_CDECL select_push_template(signed char type,
                                                   shcgen_ea *src,
                                                   signed char usage,
                                                   shcgen_node *node)
{
    KEEP(unsigned char type_kind;)
    KEEP(unsigned char mode;)
    signed char base_reg;
    int block_size;
    int need_address;
    shcgen_tmpl_header *tmpl;

    SHCGEN_HOST_INIT(tmpl, 0);
    KEEP(type_kind = (unsigned char)(type & SHCGEN_TY_KIND_MASK);)
    if (PUSH_TYPE == SHCGEN_TY_INTEGER || PUSH_TYPE == SHCGEN_TY_POINTER ||
        PUSH_TYPE == SHCGEN_TY_ARRAY ||
        (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
        if (SHCGEN_EA_MODE(src) == SHC_EA_REG) {
            if (SHCGEN_LOAD_STORE_FLOAT(type)) {
                tmpl = &g_tmpl_apush020;
            } else {
                tmpl = &g_tmpl_apush001;
            }
        } else {
            if (SHCGEN_LOAD_STORE_FLOAT(type)) {
                tmpl = &g_tmpl_apush021;
            } else {
                tmpl = &g_tmpl_apush002;
            }
        }
    } else if ((type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE ||
               (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG_DOUBLE) {
#if SHC_RELEASE != 5010
        if (SHCGEN_DOUBLE_IN_REGS(g_request)) {
            if (SHCGEN_EA_MODE(src) == SHC_EA_REG) {
                if (g_request->little_endian == 0) {
                    tmpl = &g_tmpl_apush022;
                } else {
                    tmpl = &g_tmpl_apush024;
                }
            } else {
                if (g_request->little_endian == 0) {
                    tmpl = &g_tmpl_apush023;
                } else {
                    tmpl = &g_tmpl_apush025;
                }
            }
        } else
#endif
        {
            KEEP(mode = (unsigned char)SHCGEN_EA_MODE(src);)
            if (PUSH_MODE == SHCGEN_EA_DIRECT_MEMORY) {
                if (SHCGEN_IN_GBR_SECTION(src)) {
                    tmpl = &g_tmpl_apush018;
                } else {
                    tmpl = &g_tmpl_apush003;
                }
            } else if (SHCGEN_IS_FRAME_SLOT(PUSH_MODE, src)) {
                tmpl = &g_tmpl_apush004;
            } else if (PUSH_MODE == SHCGEN_EA_DOUBLE_IMMEDIATE) {
                if (g_request->little_endian == 0) {
                    tmpl = &g_tmpl_apush005;
                } else {
                    tmpl = &g_tmpl_apush019;
                }
            } else if (PUSH_MODE == SHC_EA_INDIRECT ||
                       PUSH_MODE == SHC_EA_DISP) {
                if (src->labels == 0 && src->disp == 0) {
                    tmpl = &g_tmpl_apush006;
                } else if (src->labels == 0 && src->disp >= 1 &&
                           src->disp <= SHCGEN_MAX_DISP_LONG - 4 &&
                           (src->disp % 4) == 0) {
                    // The first push reads the word at disp + 4.
                    tmpl = &g_tmpl_apush007;
                } else if (src->labels != 0 ||
                           src->disp < SHCGEN_MIN_ADD_IMMEDIATE ||
                           src->disp > SHCGEN_MAX_ADD_IMMEDIATE) {
                    base_reg = src->base;
                    if (SHCGEN_IS_TEMP_REG(base_reg) &&
                        usage != SHCGEN_USE_LOCATION) {
                        tmpl = &g_tmpl_apush010;
                    } else {
                        tmpl = &g_tmpl_apush011;
                    }
                } else {
                    base_reg = src->base;
                    if (SHCGEN_TEMP_REG_FROM(src->base, base_reg) &&
                        usage != SHCGEN_USE_LOCATION) {
                        tmpl = &g_tmpl_apush008;
                    } else {
                        tmpl = &g_tmpl_apush009;
                    }
                }
            } else {
                SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_DOUBLE_PUSH);
            }
        }
    } else {
        tmpl = 0;
        block_size = node->val;
        if (SINGLE_TRANSFER(type, block_size)) {
            tmpl = &g_tmpl_apush017;
        } else if (g_request->speed != 0) {
            if ((SHCGEN_ALIGN_IS_4(type) && block_size <= MAX_LONG_COPY) ||
                ((SHCGEN_ALIGN_IS_1(type) || SHCGEN_ALIGN_IS_2(type)) &&
                 block_size <= MAX_LONG_COPY && (block_size % 4) == 0 &&
                 EA_IS_ALIGNED4(src))) {
                if (DIRECT_LONG_COPY_IF(PUSH_FROM_BASE, src, block_size)) {
                    need_address = 0;
                } else {
                    need_address = 1;
                }
                tmpl = g_push_long_copy_templates[need_address];
            } else if (SHORT_COPY_FITS(type, block_size)) {
                if (DIRECT_SHORT_COPY_IF(PUSH_FROM_BASE, type, src,
                                         block_size)) {
                    need_address = 0;
                } else {
                    need_address = 1;
                }
                tmpl = g_push_short_copy_templates[need_address];
            }
        }
        if (tmpl == 0) {
            tmpl = &g_tmpl_apush012;
        }
    }
    return tmpl;
}

#undef PUSH_MODE
#undef PUSH_TYPE

// EA_IS_ALIGNED4 and SHCGEN_COPY_KNOWN_ALIGN for select_move_template. VC4
// builds the originals' only where the labels are read through list, and where
// the destination's lab1 stays in second_label and its lab0 is read again.
#if SHC_VC4
#define MOVE_LABEL(ea, field) ((list = (ea)->labels) ? (int)list->field : 0)
#define MOVE_ALIGNED4(ea)                                                      \
    EA_ALIGNED4(ea, MOVE_LABEL(ea, lab0), MOVE_LABEL(ea, lab1),                \
                MOVE_LABEL(ea, lab0))
#define MOVE_SRC_KNOWN_ALIGN(ea)                                               \
    EA_KNOWN_ALIGN(ea, MOVE_LABEL(ea, lab0), MOVE_LABEL(ea, lab1) == 0,        \
                   MOVE_LABEL(ea, lab0))
#define MOVE_DST_KNOWN_ALIGN(ea)                                               \
    EA_KNOWN_ALIGN(ea, SHCGEN_EA_LAB0(ea),                                     \
                   (second_label = (unsigned int)(ea)->labels->lab1) <= 0U,    \
                   (((const volatile shcgen_ea *)(ea))->labels != 0            \
                        ? (int)(ea)->labels->lab0                              \
                        : 0))
#else
#define MOVE_ALIGNED4(ea) EA_IS_ALIGNED4(ea)
#define MOVE_SRC_KNOWN_ALIGN(ea) SHCGEN_COPY_KNOWN_ALIGN(ea)
#define MOVE_DST_KNOWN_ALIGN(ea) SHCGEN_COPY_KNOWN_ALIGN(ea)
#endif

// The smallest block, in bytes, for amv019 or aassgn033: the copy between
// two addresses that agree mod 4. Up to 3 bytes copied first align both
// addresses for the longword moves.
#define MIN_ALIGNING_COPY 8

// The registers in which the copy routine that select_copy_routine picks
// takes the destination's address and the source's.
#define COPY_DEST_REG 1
#define COPY_SOURCE_REG 2

shcgen_tmpl_header *SHC_CDECL select_move_template(signed char type,
                                                   shcgen_ea *src,
                                                   shcgen_ea *dst,
                                                   shcgen_node *node)
{
    int block_size;
    shcgen_tmpl_header *tmpl;
#if SHC_VC4
    unsigned int second_label;
    shcgen_label_ref *list;
#endif
    int dst_needs_address;
    int src_needs_address;
    SHCGEN_HOST_INIT(tmpl, 0);
    if (SHCGEN_LOAD_STORE_FLOAT(type)) {
        tmpl = &g_tmpl_amv025;
    } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
        tmpl = &g_tmpl_amv026;
    } else if ((type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_INTEGER ||
               (type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_POINTER ||
               (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT) {
        tmpl = &g_tmpl_amv003;
    } else if ((type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_DOUBLE ||
               (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_LONG_DOUBLE) {
        if (SHCGEN_EA_MODE(src) == SHCGEN_EA_DOUBLE_IMMEDIATE) {
            if (g_request->little_endian == 0) {
                tmpl = &g_tmpl_amv006;
            } else {
                tmpl = &g_tmpl_amv007;
            }
        } else {
            tmpl = &g_tmpl_amv005;
        }
    } else if ((type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_STRUCT ||
               (type & SHCGEN_TY_KIND_MASK) == SHCGEN_TY_ARRAY) {
        tmpl = 0;
        block_size = node->val;
        if (SINGLE_TRANSFER(type, block_size)) {
            tmpl = &g_tmpl_amv024;
        } else if (g_request->speed != 0) {
            if ((SHCGEN_ALIGN_IS_4(type) && block_size <= MAX_LONG_COPY) ||
                ((SHCGEN_ALIGN_IS_1(type) || SHCGEN_ALIGN_IS_2(type)) &&
                 block_size <= MAX_LONG_COPY && (block_size % 4) == 0 &&
                 MOVE_ALIGNED4(src) && MOVE_ALIGNED4(dst))) {
                if (DIRECT_LONG_COPY(dst, block_size)) {
                    dst_needs_address = 0;
                } else {
                    dst_needs_address = 1;
                }
                if (DIRECT_LONG_COPY(src, block_size)) {
                    src_needs_address = 0;
                } else {
                    src_needs_address = 1;
                }
                tmpl = g_move_long_copy_templates[dst_needs_address]
                                                 [src_needs_address];
            } else if ((SHCGEN_ALIGN_IS_1(type) || SHCGEN_ALIGN_IS_2(type)) &&
                       block_size >= MIN_ALIGNING_COPY &&
                       block_size <= MAX_LONG_COPY &&
                       MOVE_SRC_KNOWN_ALIGN(src) && MOVE_DST_KNOWN_ALIGN(dst) &&
                       ((SHCGEN_COPY_ALIGN_OFFSET(src) ^
                         SHCGEN_COPY_ALIGN_OFFSET(dst)) &
                        3U) == 0) {
                tmpl = &g_tmpl_amv019;
            } else if (SHORT_COPY_FITS(type, block_size)) {
                if (DIRECT_SHORT_COPY(type, dst, block_size)) {
                    dst_needs_address = 0;
                } else {
                    dst_needs_address = 1;
                }
                if (DIRECT_SHORT_COPY(type, src, block_size)) {
                    src_needs_address = 0;
                } else {
                    src_needs_address = 1;
                }
                tmpl = g_move_short_copy_templates[dst_needs_address]
                                                  [src_needs_address];
            }
        }
        // The fallback calls the copy routine. The source's address loads
        // first where its base is COPY_DEST_REG. That load goes through R0
        // where the destination's base is then COPY_SOURCE_REG.
        if (tmpl == 0) {
            if (EA_IS_INDIRECT_OR_DISPLACED(src) &&
                src->base == COPY_DEST_REG) {
                if (EA_IS_INDIRECT_OR_DISPLACED(dst) &&
                    dst->base == COPY_SOURCE_REG) {
                    tmpl = &g_tmpl_amv014;
                } else {
                    tmpl = &g_tmpl_amv012;
                }
            } else {
                tmpl = &g_tmpl_amv008;
            }
        }
    }
    return tmpl;
}

#if SHC_RELEASE == 5028
// VC4.1 gives R28's select_aggregate_assign_template its original
// registers only with two spellings of the source's tests. The aligned test
// reads the labels again, through a volatile pointer, for lab1. The
// known-alignment test keeps lab1 in second.
#define ASSIGN_SRC_ALIGNED4(ea)                                                \
    EA_ALIGNED4(ea, SHCGEN_EA_LAB0(ea),                                        \
                SHCGEN_EA_LAB1((const volatile shcgen_ea *)(ea)),              \
                SHCGEN_EA_LAB0(ea))
#define ASSIGN_SRC_KNOWN_ALIGN(ea, second)                                     \
    EA_KNOWN_ALIGN(ea, SHCGEN_EA_LAB0(ea),                                     \
                   ((second) = (unsigned int)(ea)->labels->lab1) <= 0U,        \
                   SHCGEN_EA_LAB0(ea))
#else
#define ASSIGN_SRC_ALIGNED4(ea) EA_IS_ALIGNED4(ea)
#define ASSIGN_SRC_KNOWN_ALIGN(ea, second) SHCGEN_COPY_KNOWN_ALIGN(ea)
#endif

shcgen_tmpl_header *SHC_CDECL
select_aggregate_assign_template(shcgen_node *node, int after_operands)
{
    shcgen_node *dst;
    shcgen_node *src;
    shcgen_node_desc *desc;
    shcgen_ea *dst_ea;
    shcgen_ea *src_ea;
    shcgen_tmpl_header *chosen;
    unsigned char type;
    int block_size;
    int dst_needs_address;
    int src_needs_address;
#if SHC_RELEASE == 5028
    unsigned int second_label;
#endif

    chosen = 0;
    dst = node->child;
    src = (dst != 0) ? dst->next : 0;
    desc = dst->desc;
    dst_ea = SHCGEN_RESULT_EA(desc);
    desc = src->desc;
    src_ea = SHCGEN_RESULT_EA(desc);
    type = (unsigned char)(src->type & SHCGEN_TY_BASE_MASK);
    block_size = src->val;

    if (SINGLE_TRANSFER(type, block_size)) {
        chosen = &g_tmpl_aassgn038;
    } else if (g_request->speed != 0) {
        if (after_operands != 0) {
            if ((SHCGEN_ALIGN_IS_4(type) && block_size <= MAX_LONG_COPY) ||
                ((SHCGEN_ALIGN_IS_1(type) || SHCGEN_ALIGN_IS_2(type)) &&
                 block_size <= MAX_LONG_COPY && (block_size % 4) == 0 &&
                 EA_IS_ALIGNED4(dst_ea) && ASSIGN_SRC_ALIGNED4(src_ea))) {
                dst_needs_address =
                    DIRECT_LONG_COPY(dst_ea, block_size) ? 0 : 1;
                src_needs_address =
                    DIRECT_LONG_COPY(src_ea, block_size) ? 0 : 1;
                chosen = g_assign_long_copy_templates[2 * dst_needs_address +
                                                      src_needs_address];
            } else if ((SHCGEN_ALIGN_IS_1(type) || SHCGEN_ALIGN_IS_2(type)) &&
                       block_size >= MIN_ALIGNING_COPY &&
                       block_size <= MAX_LONG_COPY &&
                       SHCGEN_COPY_KNOWN_ALIGN(dst_ea) &&
                       ASSIGN_SRC_KNOWN_ALIGN(src_ea, second_label) &&
                       ((SHCGEN_COPY_ALIGN_OFFSET(dst_ea) ^
                         SHCGEN_COPY_ALIGN_OFFSET(src_ea)) &
                        3U) == 0) {
                chosen = &g_tmpl_aassgn033;
            } else if (SHORT_COPY_FITS(type, block_size)) {
                // Only the source's test here refuses base R0.
                // select_move_template refuses it on both sides.
                dst_needs_address =
                    (dst_ea != 0 && EA_IS_INDIRECT_OR_DISPLACED(dst_ea) &&
                     dst_ea->labels == 0 && dst_ea->base != SHCGEN_FRAME_BASE &&
                     LAST_DISP(dst_ea->disp, block_size, SHORT_WIDTH(type)) <=
                         MAX_SHORT_DISP(type))
                        ? 0
                        : 1;
                src_needs_address =
                    DIRECT_SHORT_COPY(type, src_ea, block_size) ? 0 : 1;
                chosen = g_assign_short_copy_templates[2 * dst_needs_address +
                                                       src_needs_address];
            }
        } else {
            if (SHCGEN_ALIGN_IS_4(type) && block_size <= MAX_LONG_COPY) {
                chosen = &g_tmpl_aassgn032;
            } else if (SHORT_COPY_FITS(type, block_size)) {
                chosen = &g_tmpl_aassgn037;
            }
        }
    }

    if (chosen == 0) {
        // The fallback loads as select_move_template's does.
        // select_move_template tests an @Rn or @(disp,Rn) base. This
        // fallback tests every register ea_register_mask finds in an
        // address.
        if (src_ea != 0 && SHCGEN_EA_MODE(src_ea) != 0 &&
            (ea_register_mask(src_ea) & SHCGEN_REG_BIT(COPY_DEST_REG)) != 0) {
            if ((ea_register_mask(dst_ea) & SHCGEN_REG_BIT(COPY_SOURCE_REG)) !=
                0) {
                chosen = &g_tmpl_aassgn022;
            } else {
                chosen = &g_tmpl_aassgn021;
            }
        } else {
            chosen = &g_tmpl_aassgn020;
        }
    }
    return chosen;
}
