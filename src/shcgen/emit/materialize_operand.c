// Template operands, made from their codes. shcgen_node.h lays out the fields
// of a code's word: role, source, register slot and selector.
#include "shcgen_addr.h"
#include "shcgen_cache.h"
#include "shcgen_emit.h"
#include "shcgen_expr.h"
#include "shcgen_io.h"
#include "shcgen_memory.h"
#include "shcgen_reg_choice.h"
#include "shcgen_tree.h"

// The first label of list l, or 0 for no list.
#define LAB0(l) (((l) != 0) ? (int)(l)->lab0 : 0)

// The low width bits set. A width of 32 gives 0, since x86 takes a shift count
// modulo 32, and SHCGEN_UNSIGNED_REG_BIT masks it alike in the native build.
#define LOW_MASK(width) (SHCGEN_UNSIGNED_REG_BIT(width) - 1U)

// The top offset bits of 32.
#define BITS_ABOVE(offset)                                                     \
    ((offset) != 0 ? ((int)(-0x7fffffff - 1) >> ((offset) - 1)) : 0)

// The code's word: R10's code itself, and from R26 on its entry in
// g_operand_desc_table. TYPE_MOD(n) is the selector's change of addressing n,
// within TYPE_MOD_MASK, and DISP_MOD_MASK takes its change of disp.
#if SHC_RELEASE >= 5026
#define OPERAND_WORD desc_word
#define TYPE_MOD(n) ((unsigned int)(n) << 8)
#define TYPE_MOD_MASK 0x3f00U
#define DISP_MOD_MASK 0xffU
#else
#define OPERAND_WORD opnd_code
#define TYPE_MOD(n) ((n) << 4)
#define TYPE_MOD_MASK 0x70
#define DISP_MOD_MASK 0x0f
#endif
#define OPERAND_ROLE (OPERAND_WORD & SHCGEN_ROLE_MASK)

// The source of a NODE, LEFT or RIGHT operand is SOURCE_CONSTANT or a member of
// the node's descriptor. SOURCE(n) of an EXTRA operand is an entry of
// extra_operands.
#define SOURCE(n) ((n) << SHCGEN_SOURCE_SHIFT)
#define SOURCE_CONSTANT SOURCE(0)
#define SOURCE_VALUE SOURCE(1)
#define SOURCE_DESTINATION SOURCE(2)
#define SOURCE_SAVED SOURCE(3)
#define SOURCE_TEMPLATE_REG SOURCE(4)
#define SOURCE_MOVE_REG SOURCE(5)
#define SOURCE_CONDITION_REG SOURCE(6)
#define SOURCE_PIC_FUNCTION SOURCE(7)

// The selector of a SOURCE_CONSTANT operand, which says how to compute disp
// from the node that the role names. The field selectors count a bit offset
// from the most significant bit of the field's storage unit.
#define VALUE_NODE_VAL2 1
#define VALUE_SIZE 2
#define VALUE_NEGATED_SIZE 3
#define VALUE_FIELD_OFFSET_WIDTH 4
#define VALUE_FIELD_MASK 5
#define VALUE_BYTE_BIT 6
#define VALUE_CLEAR_FIELD_8 7
#define VALUE_CLEAR_FIELD_16 8
#define VALUE_CLEAR_FIELD_32 9
#define VALUE_CONTROL_REGISTER 10
#define VALUE_NEGATED_PADDING 11
#define VALUE_NODE_VAL 12
#define VALUE_NEGATED_VAL 13
#define VALUE_ALIGNED_SIZE 17
#define VALUE_CLEAR_BIT_8 18
#define VALUE_SET_BIT_16 19
#define VALUE_SET_BIT_32 20
#define VALUE_FIELD_MASK_16 21
#define VALUE_FIELD_SHIFT_16 22
#define VALUE_FIELD_MASK_32 23
#define VALUE_FIELD_SHIFT_32 24
#define VALUE_FIELD_BIT_16 25
#define VALUE_FIELD_BIT_32 26
// The bits below a field in a unit of the given bits.
#define FIELD_SHIFT(desc, bits)                                                \
    ((bits) - (desc)->bit_offset - (desc)->bit_width)

// A copy's change of addressing. AS_FIRST_FR and AS_SECOND_FR replace a DR base
// with its first or second FR. R10 has only the first eight, and its 7 is
// R10_UPDATE_MODE. There the selector's low bits pick @Rn+ with 0 or @-Rn with
// 1, and change no disp.
#define AS_IS TYPE_MOD(0)
#define AS_REGISTER TYPE_MOD(1)
#define AS_ZERO_DISPLACEMENT TYPE_MOD(2)
#define AS_IMMEDIATE TYPE_MOD(3)
#define AS_DISPLACEMENT TYPE_MOD(4)
#define AS_R0_INDEXED TYPE_MOD(5)
#define AS_GBR_RELATIVE TYPE_MOD(6)
#define AS_POSTINC TYPE_MOD(7)
#define AS_FIRST_FR TYPE_MOD(8)
#define AS_SECOND_FR TYPE_MOD(9)
#define AS_PREDEC TYPE_MOD(10)
#define R10_UPDATE_MODE TYPE_MOD(7)

// A copy's change of disp.
#define DISP_KEEP 0
#define DISP_NEGATE 1
#define DISP_ADD_FOUR 2
#define DISP_SET_FOUR 3
#define DISP_ADD_MEMBER 4
#define DISP_ADD_MEMBER_BYTE 5
#define DISP_ADD_MEMBER_WORD_INDEX 6
#define DISP_IMASK 7
#define DISP_ADD_FIELD_BYTE 8
#define DISP_ADD_FIELD_WORD 9
#define DISP_POSITION_FIELD_8 10
#define DISP_POSITION_FIELD_16 11
#define DISP_POSITION_FIELD_32 12
#define DISP_MULTIPLIER_SHIFT 13
#define DISP_SECOND_SET_BIT 14
#define DISP_DOUBLE_LOW_WORD 15
#define DISP_FLOAT_AS_SIGNED_BYTE 16

// VC4.1 builds these releases' originals only with some operands read through
// locals: those of R10, R28 and R32 through source, which holds a candidate for
// the result first, and R01's through desc alone. It builds R26's and R03's
// from the plain calls, as VC6 does those of R04 and later.
#define READS_THROUGH_SOURCE                                                   \
    (SHC_VC4 &&                                                                \
     (SHC_RELEASE == 5010 || SHC_RELEASE == 5028 || SHC_RELEASE == 5031 ||     \
      SHC_RELEASE == 5032))
#define READS_THROUGH_DESC (SHC_VC4 && SHC_RELEASE == 5101)

shcgen_ea *SHC_CDECL make_template_operand(shcgen_node *node,
                                           unsigned short opnd_code,
                                           shcgen_ea **extra_operands)
{
#if SHC_RELEASE >= 5026
    unsigned int desc_word;
#endif
    shcgen_ea *result;
    shcgen_ea *source;
    unsigned int ea_disp;
    int aligned_size;
    shcgen_node_desc *desc;
    shcgen_label_ref *labels;
    signed char ea_type;
    signed char ea_base;
    short synthesize_operand;
    shcgen_label_ref *ea_labels;
    int upper_mask;
    // VC6 builds the originals of R04 and later only with field_offset an int:
    // as a signed char, R04's has 3520 bytes for 3516. VC4 builds its originals
    // only with a signed char, which it divides in 8 bits.
#if SHC_VC6
    int field_offset;
#else
    signed char field_offset;
#endif
    int saved_hit;
    short reg;

    SHCGEN_HOST_INIT(result, 0);
    ea_type = SHC_EA_IMMEDIATE;
    ea_base = -1;
    synthesize_operand = 0;
    ea_labels = 0;
    ea_disp = 0;
#if SHC_RELEASE >= 5026
    desc_word = SHCGEN_OPERAND_DESC(opnd_code);
#endif
    if (OPERAND_WORD == 0) {
        result = 0;
    } else {
        switch (OPERAND_ROLE) {
            // The default reports the same. VC6 builds the originals of R04 and
            // later only with this case, which changes the order it compares
            // the roles in, and VC4 its originals only without it.
#if SHC_VC6
        case SHCGEN_ROLE_ROUTINE:
            report_stage_message(SHCGEN_MSG_BAD_OPERAND_ROLE, g_msg_filn,
                                 g_msg_line, g_msg_listno, 0);
            break;
#endif
        case SHCGEN_ROLE_FIXED:
            result = copy_ea(
                &g_fixed_operands[OPERAND_WORD & SHCGEN_OPERAND_INDEX_MASK]);
            break;
        case SHCGEN_ROLE_NODE:
        case SHCGEN_ROLE_LEFT:
        case SHCGEN_ROLE_RIGHT:
        case SHCGEN_ROLE_EXTRA:
            if (OPERAND_ROLE == SHCGEN_ROLE_LEFT) {
                node = node->child;
            } else if (OPERAND_ROLE == SHCGEN_ROLE_RIGHT) {
                node = SHCGEN_SECOND_CHILD(node);
            }

            if (OPERAND_ROLE != SHCGEN_ROLE_EXTRA) {
                switch (OPERAND_WORD & SHCGEN_SOURCE_MASK) {
                case SOURCE_CONSTANT:
                    result = alloc_zeroed(sizeof(shcgen_ea));
                    if (result != 0) {
                        synthesize_operand = 1;
                    } else {
                        report_stage_message(SHCGEN_MSG_NO_MEMORY, g_msg_filn,
                                             g_msg_line, g_msg_listno, 0);
                    }
                    break;
                case SOURCE_VALUE:
#if READS_THROUGH_SOURCE
                    source = node->desc->mem_ea;
                    result = copy_ea(SHCGEN_RESULT_FROM(node->desc, source));
#elif READS_THROUGH_DESC
                    desc = node->desc;
                    result = copy_ea(SHCGEN_RESULT_EA(desc));
#else
                    result = copy_ea(SHCGEN_RESULT_EA(node->desc));
#endif
                    break;
                case SOURCE_DESTINATION:
                    result = copy_ea(&node->desc->dest);
                    break;
                case SOURCE_SAVED:
#if READS_THROUGH_SOURCE
                    desc = node->desc;
                    source = desc->saved_reg_ea;
                    result = copy_ea(SHCGEN_SAVED_FROM(desc, source));
#else
                    result = copy_ea(SHCGEN_SAVED_EA(node->desc));
#endif
                    break;
                case SOURCE_TEMPLATE_REG:
                    result = alloc_zeroed(sizeof(shcgen_ea));
                    if (result != 0) {
                        fill_ea(
                            result, SHC_EA_REG,
                            node->desc
                                ->template_regs[SHCGEN_REG_SLOT(OPERAND_WORD)],
                            -1, 0, 0, 0);
                    } else {
                        report_stage_message(SHCGEN_MSG_NO_MEMORY, g_msg_filn,
                                             g_msg_line, g_msg_listno, 0);
                    }
                    break;
                case SOURCE_MOVE_REG:
                    result = alloc_zeroed(sizeof(shcgen_ea));
                    if (result != 0) {
                        fill_ea(result, SHC_EA_REG,
                                node->desc->template_move_regs[SHCGEN_REG_SLOT(
                                    OPERAND_WORD)],
                                -1, 0, 0, 0);
                    } else {
                        report_stage_message(SHCGEN_MSG_NO_MEMORY, g_msg_filn,
                                             g_msg_line, g_msg_listno, 0);
                    }
                    break;
                case SOURCE_CONDITION_REG:
                    result = alloc_zeroed(sizeof(shcgen_ea));
                    if (result != 0) {
                        fill_ea(result, SHC_EA_REG,
                                node->desc
                                    ->cond_regs[SHCGEN_REG_SLOT(OPERAND_WORD)],
                                -1, 0, 0, 0);
                    } else {
                        report_stage_message(SHCGEN_MSG_NO_MEMORY, g_msg_filn,
                                             g_msg_line, g_msg_listno, 0);
                    }
                    break;
                case SOURCE_PIC_FUNCTION:
                    result = copy_ea(node->desc->pic_function_ea);
                    break;
                default:
                    report_stage_message(SHCGEN_MSG_BAD_NODE_SOURCE, g_msg_filn,
                                         g_msg_line, g_msg_listno, 0);
                    break;
                }
            } else {
                // Source n is extra_operands[n], up to the registers that
                // load_slot_register_operands puts there from [2]. Sources 5
                // and 6 are the two move registers of SHCGEN_REGS_TRANSFER,
                // which come after its transfer registers. Source 7 is the
                // fourth transfer register of a release that has one.
                switch (OPERAND_WORD & SHCGEN_SOURCE_MASK) {
                case SOURCE(0):
                    result = copy_ea(extra_operands[0]);
                    break;
                case SOURCE(1):
                    result = copy_ea(extra_operands[1]);
                    break;
                case SOURCE(2):
                    if (extra_operands[2] != 0) {
                        result = copy_ea(extra_operands[2]);
                    } else {
                        result = 0;
                    }
                    break;
                case SOURCE(3):
                    if (extra_operands[3] != 0) {
                        result = copy_ea(extra_operands[3]);
                    } else {
                        result = 0;
                    }
                    break;
                case SOURCE(4):
                    if (extra_operands[4] != 0) {
                        result = copy_ea(extra_operands[4]);
                    } else {
                        result = 0;
                    }
                    break;
                case SOURCE(5):
                    if (extra_operands[2 + SHCGEN_TRANSFER_REG_COUNT] != 0) {
                        result = copy_ea(
                            extra_operands[2 + SHCGEN_TRANSFER_REG_COUNT]);
                    } else {
                        result = 0;
                    }
                    break;
                case SOURCE(6):
                    if (extra_operands[3 + SHCGEN_TRANSFER_REG_COUNT] != 0) {
                        result = copy_ea(
                            extra_operands[3 + SHCGEN_TRANSFER_REG_COUNT]);
                    } else {
                        result = 0;
                    }
                    break;
#if SHCGEN_TRANSFER_REG_COUNT == 4
                case SOURCE(7):
                    if (extra_operands[5] != 0) {
                        result = copy_ea(extra_operands[5]);
                    } else {
                        result = 0;
                    }
                    break;
#endif
                default:
                    report_stage_message(SHCGEN_MSG_BAD_EXTRA_SOURCE,
                                         g_msg_filn, g_msg_line, g_msg_listno,
                                         0);
                    break;
                }
            }

            if (synthesize_operand == 1) {
                switch (OPERAND_WORD & SHCGEN_SELECTOR_MASK) {
                case VALUE_NODE_VAL2:
                    ea_disp = node->val2;
                    break;
                case VALUE_SIZE:
                    ea_disp = node_value_size(node);
                    break;
                case VALUE_NEGATED_SIZE:
                    ea_disp = 0U - (unsigned int)node_value_size(node);
                    break;
                case VALUE_FIELD_OFFSET_WIDTH:
                    ea_disp = ((int)node->desc->bit_offset << 8) |
                              (int)node->desc->bit_width;
                    break;
                case VALUE_FIELD_MASK:
                    ea_disp = LOW_MASK(node->desc->bit_width);
                    break;
                case VALUE_BYTE_BIT:
                    ea_disp =
                        (unsigned int)(1 << (7 - (node->desc->bit_offset % 8)));
                    break;
                case VALUE_CLEAR_BIT_8:
                    ea_disp = (unsigned int)(~(
                        1 << (7 - (node->desc->bit_offset % 8))));
                    break;
                case VALUE_SET_BIT_16:
                    ea_disp =
                        (unsigned int)(1
                                       << (15 - (node->desc->bit_offset % 16)));
                    break;
                case VALUE_SET_BIT_32:
                    ea_disp = 1U << (31 - (node->desc->bit_offset % 32));
                    break;
#if SHC_RELEASE >= 5103
                // These take bit_offset whole, not modulo the unit's width. The
                // FIELD_BIT selectors give the field's top bit.
                case VALUE_FIELD_MASK_16:
                    ea_disp = LOW_MASK(node->desc->bit_width)
                              << FIELD_SHIFT(node->desc, 16);
                    break;
                case VALUE_FIELD_SHIFT_16:
                    ea_disp = FIELD_SHIFT(node->desc, 16);
                    break;
                case VALUE_FIELD_MASK_32:
                    ea_disp = LOW_MASK(node->desc->bit_width)
                              << FIELD_SHIFT(node->desc, 32);
                    break;
                case VALUE_FIELD_SHIFT_32:
                    ea_disp = FIELD_SHIFT(node->desc, 32);
                    break;
                case VALUE_FIELD_BIT_16:
                    ea_disp = 1U << (15 - node->desc->bit_offset);
                    break;
                case VALUE_FIELD_BIT_32:
                    ea_disp = 1U << (31 - node->desc->bit_offset);
                    break;
#endif
                // Every bit but the field's, for an AND to clear it in a unit
                // of 8, 16 or 32 bits.
                case VALUE_CLEAR_FIELD_8:
                    field_offset = node->desc->bit_offset % 8;
                    ea_disp =
                        ((1 << ((8 - node->desc->bit_width) - field_offset)) -
                         1) |
                        (-0x100 >> field_offset);
                    break;
                case VALUE_CLEAR_FIELD_16:
                    field_offset = node->desc->bit_offset % 16;
                    ea_disp =
                        ((1 << ((16 - node->desc->bit_width) - field_offset)) -
                         1) |
                        (-0x10000 >> field_offset);
                    break;
                case VALUE_CLEAR_FIELD_32:
#if READS_THROUGH_SOURCE || READS_THROUGH_DESC
                    field_offset = node->desc->bit_offset;
                    upper_mask = BITS_ABOVE(field_offset);
                    ea_disp =
                        LOW_MASK(32 - node->desc->bit_width - field_offset) |
                        (unsigned int)upper_mask;
#else
                    upper_mask = BITS_ABOVE(node->desc->bit_offset);
                    ea_disp = LOW_MASK(32 - node->desc->bit_width -
                                       node->desc->bit_offset) |
                              (unsigned int)upper_mask;
#endif
                    break;
                case VALUE_CONTROL_REGISTER:
                    ea_type = SHC_EA_CONTROL;
                    switch (node->desc->builtin) {
                    case SHCGEN_BUILTIN_SET_CR:
                    case SHCGEN_BUILTIN_GET_CR:
                        ea_base = SHC_REG_SR;
                        break;
                    case SHCGEN_BUILTIN_SET_GBR:
                    case SHCGEN_BUILTIN_GET_GBR:
                        ea_base = SHC_REG_GBR;
                        break;
                    case SHCGEN_BUILTIN_SET_VBR:
                    case SHCGEN_BUILTIN_GET_VBR:
                        ea_base = SHC_REG_VBR;
                        break;
                    default:
                        report_stage_message(SHCGEN_MSG_BAD_CONTROL_BUILTIN,
                                             g_msg_filn, g_msg_line,
                                             g_msg_listno, 0);
                        break;
                    }
                    break;
                // The size less itself rounded up to 4, so that 5 gives -3. The
                // rounding is unsigned, so that a size near INT_MAX doesn't
                // overflow.
                case VALUE_NEGATED_PADDING:
                    ea_disp = node_value_size(node);
                    aligned_size = (int)ea_disp;
                    if ((ea_disp & 3) != 0) {
                        aligned_size =
                            (int)(((unsigned int)aligned_size & ~3U) + 4U);
                    }
                    ea_disp -= (unsigned int)aligned_size;
                    break;
                case VALUE_ALIGNED_SIZE:
                    ea_disp = node_value_size(node);
                    if ((ea_disp & 3) != 0) {
                        ea_disp = (ea_disp & ~3) + 4;
                    }
                    break;
                case VALUE_NODE_VAL:
                    ea_disp = node->val;
                    break;
                case VALUE_NEGATED_VAL:
                    ea_disp = 0U - (unsigned int)node->val;
                    break;
                // The result of the child that far from the end, labels
                // included. The child's index register stays behind, as fill_ea
                // below sets -1.
                case SHCGEN_OPERAND_PENULTIMATE:
                    node = nth_operand(node, count_operands(node) - 1);
#if READS_THROUGH_SOURCE
                    desc = node->desc;
                    source = desc->mem_ea;
                    source = SHCGEN_RESULT_FROM(desc, source);
#elif READS_THROUGH_DESC
                    desc = node->desc;
                    source = SHCGEN_RESULT_EA(desc);
#else
                    source = SHCGEN_RESULT_EA(node->desc);
#endif
                    ea_type = source->type;
                    ea_base = source->base;
                    ea_disp = source->disp;
                    ea_labels = copy_label_ref_list(source->labels);
                    break;
                case SHCGEN_OPERAND_THIRD_FROM_LAST:
                    node = nth_operand(node, count_operands(node) - 2);
#if READS_THROUGH_SOURCE && SHC_RELEASE != 5028
                    desc = node->desc;
                    source = desc->mem_ea;
                    source = SHCGEN_RESULT_FROM(desc, source);
#else
                    source = SHCGEN_RESULT_EA(node->desc);
#endif
                    ea_type = source->type;
                    ea_base = source->base;
                    ea_disp = source->disp;
                    ea_labels = copy_label_ref_list(source->labels);
                    break;
                default:
                    report_stage_message(SHCGEN_MSG_BAD_CONSTANT_SELECTOR,
                                         g_msg_filn, g_msg_line, g_msg_listno,
                                         0);
                    break;
                }
                fill_ea(result, ea_type, ea_base, -1, 0, (int)ea_disp,
                        ea_labels);
            } else if (result != 0) {
                switch (OPERAND_WORD & TYPE_MOD_MASK) {
                case AS_IS:
                    break;
                case AS_REGISTER:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_REG);
                    result->disp = 0;
                    result->type =
                        (unsigned char)(result->type & ~SHCGEN_EA_ADDRESS);
                    break;
                case AS_ZERO_DISPLACEMENT:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_DISP);
                    result->disp = 0;
                    break;
                case AS_IMMEDIATE:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_IMMEDIATE);
                    result->index = -1;
                    result->base = -1;
                    result->type =
                        (unsigned char)(result->type & ~SHCGEN_EA_ADDRESS);
                    break;
                case AS_DISPLACEMENT:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_DISP);
                    break;
                case AS_R0_INDEXED:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_INDEXED);
                    result->index = SHC_REG_R0;
                    break;
                case AS_GBR_RELATIVE:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_GBR_REL);
                    result->base = SHC_REG_GBR;
                    break;
#if SHC_RELEASE < 5026
                case R10_UPDATE_MODE:
                    switch (OPERAND_WORD & DISP_MOD_MASK) {
                    case 0:
                        result->type =
                            SHCGEN_EA_WITH_MODE(result->type, SHC_EA_POSTINC);
                        break;
                    case 1:
                        result->type =
                            SHCGEN_EA_WITH_MODE(result->type, SHC_EA_PREDEC);
                        break;
                    default:
                        report_stage_message(SHCGEN_MSG_BAD_R10_UPDATE,
                                             g_msg_filn, g_msg_line,
                                             g_msg_listno, 0);
                        break;
                    }
                    break;
#else
                case AS_POSTINC:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_POSTINC);
                    break;
                case AS_FIRST_FR:
                    result->base = SHCGEN_FR_IN_PAIR(result->base, 0);
                    break;
                case AS_SECOND_FR:
                    result->base = SHCGEN_FR_IN_PAIR(result->base, 1);
                    break;
                case AS_PREDEC:
                    result->type =
                        SHCGEN_EA_WITH_MODE(result->type, SHC_EA_PREDEC);
                    break;
#endif
                default:
                    report_stage_message(SHCGEN_MSG_BAD_MODE_SELECTOR,
                                         g_msg_filn, g_msg_line, g_msg_listno,
                                         0);
                    break;
                }
#if SHC_RELEASE < 5026
                if ((OPERAND_WORD & TYPE_MOD_MASK) == R10_UPDATE_MODE) {
                    break;
                }
#endif
                switch (OPERAND_WORD & DISP_MOD_MASK) {
                case DISP_KEEP:
                    break;
                case DISP_NEGATE:
                    result->disp = (int)(0U - (unsigned int)result->disp);
                    break;
                case DISP_ADD_FOUR:
                    result->disp = (int)((unsigned int)result->disp + 4U);
                    break;
                case DISP_SET_FOUR:
                    result->disp = 4;
                    break;
                case DISP_ADD_MEMBER:
                    result->disp =
                        (int)((unsigned int)result->disp + node->parent->val2);
                    break;
                case DISP_ADD_MEMBER_BYTE:
                    result->disp =
                        (int)((unsigned int)result->disp + node->parent->val2 +
                              bit_field_byte_offset(node->parent));
                    break;
                case DISP_ADD_MEMBER_WORD_INDEX:
                    // bit_offset / 16 counts 16-bit words from the unit's most
                    // significant end, whatever the byte order.
                    // bit_field_word_offset counts bytes, by byte order.
                    result->disp =
                        (int)((unsigned int)result->disp + node->parent->val2 +
                              (node->parent->desc->bit_offset / 16));
                    break;
                case DISP_IMASK:
                    // An interrupt level, 0 to 15, moved to SR's IMASK
                    // field, bits 7 to 4.
                    result->disp =
                        (int)(((unsigned int)result->disp & 0x0fU) << 4);
                    break;
                case DISP_ADD_FIELD_BYTE:
                    result->disp = (int)((unsigned int)result->disp +
                                         bit_field_byte_offset(node));
                    break;
                case DISP_ADD_FIELD_WORD:
                    result->disp = (int)((unsigned int)result->disp +
                                         bit_field_word_offset(node));
                    break;
                case DISP_POSITION_FIELD_8:
                    desc = node->parent->desc;
                    result->disp = (int)((LOW_MASK(desc->bit_width) &
                                          (unsigned int)result->disp)
                                         << ((8 - (desc->bit_offset % 8)) -
                                             desc->bit_width));
                    break;
                case DISP_POSITION_FIELD_16:
                    desc = node->parent->desc;
                    result->disp = (int)((LOW_MASK(desc->bit_width) &
                                          (unsigned int)result->disp)
                                         << ((16 - (desc->bit_offset % 16)) -
                                             desc->bit_width));
                    break;
                case DISP_POSITION_FIELD_32:
                    desc = node->parent->desc;
                    result->disp =
                        (int)((LOW_MASK(desc->bit_width) &
                               (unsigned int)result->disp)
                              << ((32 - desc->bit_offset) - desc->bit_width));
                    break;
                // amul017 multiplies by a constant with two bits set: it shifts
                // its operand by each bit and adds the two.
                // DISP_MULTIPLIER_SHIFT gives the lower bit, and
                // DISP_SECOND_SET_BIT the higher. For 2^n, 2^n + 1 and 2^n - 1
                // DISP_MULTIPLIER_SHIFT gives n.
                case DISP_MULTIPLIER_SHIFT:
                    result->disp =
                        (int)multiplier_shift_count((unsigned int)result->disp);
                    break;
                case DISP_SECOND_SET_BIT:
                    result->disp =
                        (int)two_bit_mask_bit_position(result->disp, 0);
                    break;
                case DISP_DOUBLE_LOW_WORD:
                    // A double immediate's labels holds its second word, the
                    // low one, in place of a list.
                    result->disp = (int)(long)result->labels;
                    break;
#if SHC_RELEASE >= 5103
                case DISP_FLOAT_AS_SIGNED_BYTE:
                    result->disp = signed_byte_of_double(result);
                    break;
#endif
                default:
                    report_stage_message(SHCGEN_MSG_BAD_DISP_SELECTOR,
                                         g_msg_filn, g_msg_line, g_msg_listno,
                                         0);
                    break;
                }
            }
            break;
        case SHCGEN_ROLE_CHILD:
            node = nth_operand(node, SHCGEN_CHILD_NUMBER(OPERAND_WORD));
#if READS_THROUGH_SOURCE || READS_THROUGH_DESC
            desc = node->desc;
            result = copy_ea(SHCGEN_RESULT_EA(desc));
#else
            result = copy_ea(SHCGEN_RESULT_EA(node->desc));
#endif
            break;
        default:
            report_stage_message(SHCGEN_MSG_BAD_OPERAND_ROLE, g_msg_filn,
                                 g_msg_line, g_msg_listno, 0);
            break;
        }
    }

    if (result != 0) {
        // A double immediate becomes an immediate of its first word, and its
        // second word goes, since labels held no list. From R31 on, four codes
        // keep it whole.
#if READS_THROUGH_SOURCE
        ea_type = result->type;
#define RESULT_TYPE ea_type
#else
#define RESULT_TYPE result->type
#endif
        if ((RESULT_TYPE & SHC_EA_MODE_MASK) == SHCGEN_EA_DOUBLE_IMMEDIATE
#if SHC_RELEASE >= 5031
            && opnd_code != SHCGEN_DOUBLE_LEFT_VALUE &&
            opnd_code != SHCGEN_DOUBLE_RIGHT_VALUE &&
            opnd_code != SHCGEN_DOUBLE_EXTRA_0 &&
            opnd_code != SHCGEN_DOUBLE_NODE_VALUE
#endif
        ) {
            result->type = SHCGEN_EA_WITH_MODE(RESULT_TYPE, SHC_EA_IMMEDIATE);
            result->labels = 0;
        }
        // Only memory is volatile.
        if ((result->type & SHC_EA_VOLATILE) != 0 &&
            ((result->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE ||
             (result->type & SHC_EA_MODE_MASK) == SHC_EA_REG)) {
            result->type = (unsigned char)(result->type ^ SHC_EA_VOLATILE);
        }
        if ((result->type & SHC_EA_MODE_MASK) == SHC_EA_IMMEDIATE &&
            result->labels != 0 &&
            (opnd_code == SHCGEN_OPERAND_GBR_LEFT ||
             opnd_code == SHCGEN_OPERAND_GBR_RIGHT ||
             opnd_code == SHCGEN_OPERAND_GBR_LEFT_MEMBER_BYTE ||
             opnd_code == SHCGEN_OPERAND_GBR_LEFT_FIELD_BYTE)) {
            if ((g_symbol_table[SHCGEN_ABS_INDEX(LAB0(result->labels))].attr &
                 SHCGEN_ATTR_GBR_MASK) != 0) {
                labels = combine_label_ref_lists(
                    result->labels, &g_gbr_base_label_ref, SHCGEN_LABEL_ADD);
                free_label_ref_list(result->labels);
                result->labels = labels;
                // node is now the child that the code's role names. Its first
                // such operand looks for the offset in a cached register, and
                // its selection_flags keep the answer for the later ones. Only
                // a hit in R0 is taken. It marks R0 reused, and keeps the
                // lookup's change to g_content_hit.
                if ((node->desc->selection_flags & SHCGEN_GBR_R0_CHECKED) ==
                    0) {
                    saved_hit = g_content_hit;
                    reg = reuse_register_holding_constant(result,
                                                          SHCGEN_TY_POINTER);
                    if (reg == SHC_REG_R0) {
                        saved_hit = g_content_hit;
                        g_gpr_contents[reg].flags |= SHCGEN_CACHE_IN_USE;
                        node->desc->reused_regs |= (unsigned short)(1 << reg);
                        node->desc->selection_flags |= SHCGEN_GBR_OFFSET_IN_R0;
                    }
                    node->desc->selection_flags |= SHCGEN_GBR_R0_CHECKED;
                    g_content_hit = saved_hit;
                }
                if ((node->desc->selection_flags & SHCGEN_GBR_OFFSET_IN_R0) !=
                    0) {
                    free_label_ref_list(result->labels);
                    fill_ea(result, SHC_EA_REG, SHC_REG_R0, -1, 0, 0, 0);
                }
            }
        }
        // copy_ea shares a GBR-relative operand's label list, so the result
        // takes a copy of its own.
        if ((result->type & SHC_EA_MODE_MASK) == SHC_EA_GBR_REL &&
            result->labels != 0) {
            result->labels = copy_label_ref_list(result->labels);
        }
    }
    return result;
}
