// The template that stores into a bit field.
#include "shcgen_crt.h"
#include "shcgen_expr.h"
#include "shcgen_instructions.h"
#include "shcgen_select.h"

// A field within a word, by the byte it starts at. aassgn017 updates the word
// at the field's byte offset, which must then be even. Before R03 a field at an
// odd byte goes on to the longword templates. From R03 on it takes aassgn050,
// which updates the word at the destination's own address.
#if SHC_RELEASE >= 5103
#define WORD_BRANCH_TAKES(n) 1
#define STARTS_AT_EVEN_BYTE(n) ((bit_field_byte_offset(n) & 1) == 0)
#else
#define WORD_BRANCH_TAKES(n) ((bit_field_byte_offset(n) & 1) == 0)
#define STARTS_AT_EVEN_BYTE(n) 1
#endif

// n's width, which width holds. VC4.1 and VC4.2 build the originals before R03
// only where the last tests read it from n.
#if SHC_VC4 && SHC_RELEASE < 5103
#define LAST_WIDTH(n, width) ((n)->desc->bit_width)
#else
#define LAST_WIDTH(n, width) (width)
#endif

#define CHOOSE(name)                                                           \
    found = 1;                                                                 \
    chosen = &(name)

shcgen_tmpl_header *SHC_CDECL
select_bit_field_assign_template(shcgen_node *node, signed char before_operands)
{
    shcgen_tmpl_header *chosen;

    int word_mask;
    const shcgen_ea *dest_ea;
    shcgen_node *child;
    const shcgen_node_desc *child_desc;
    short found;
    shcgen_node *source;
    int assigned;
    int byte_disp;
    int word_disp;
    int long_mask;
    signed char width;
    // VC6 builds the originals of R04 and later only with offset_in_byte an
    // int.
#if SHC_VC6
    int offset_in_byte;
#else
    signed char offset_in_byte;
#endif
    unsigned char base_type;

    // dest_ea is never null, but the originals test it before each use of it
    // below. Without those tests, the function is 30 to 32 bytes shorter in
    // VC4's releases. It is 21 bytes longer in VC6's.
    SHCGEN_HOST_INIT(chosen, 0);
    found = 0;
    child = node->child;
    child_desc = child->desc;
    dest_ea = SHCGEN_RESULT_EA(child_desc);
    // The originals find the right operand again for each test, though source
    // holds it. Reusing source in the tests makes the function 48 to 55 bytes
    // shorter in VC4's releases. In VC6's, it is 46 bytes shorter.
    source = (child != 0) ? child->next : 0;
    if (source->op == SHCGEN_IL_CONST ||
        ((child != 0) ? child->next : 0)->desc->opnd_class ==
            SHCGEN_OPND_CONSTANT) {
        source = (child != 0) ? child->next : 0;
        if (source->desc->opnd_class == SHCGEN_OPND_CONSTANT) {
            assigned = ((child != 0) ? child->next : 0)->desc->value.disp;
        } else {
            assigned = ((child != 0) ? child->next : 0)->val;
        }
        if (dest_ea != 0 &&
            SHCGEN_EA_MODE(dest_ea) == SHCGEN_EA_DIRECT_MEMORY &&
            node->desc->bit_width == 1 &&
            SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_CHAR)) {
            if (SHCGEN_IN_GBR_SECTION(dest_ea)) {
                if ((assigned % 2) != 0) {
                    chosen = &g_tmpl_aassgn039;
                    found = 1;
                } else {
                    chosen = &g_tmpl_aassgn040;
                    found = 1;
                }
                goto done;
            }
        }
        width = node->desc->bit_width;
        if (SHCGEN_KEPT(width, node->desc->bit_width) == 1 &&
            before_operands == 1) {
            CHOOSE(g_tmpl_aassgn044);
            goto done;
        }
        if (width == 1 && before_operands == 0) {
            // byte_disp and word_disp address the byte and the word that hold
            // the bit, in the target's byte order. word_mask is the bit within
            // that word, and long_mask within the longword at dest_ea->disp.
            // Both count bit_offset from the most significant end.
            byte_disp = bit_field_byte_offset(child) + dest_ea->disp;
            word_disp = bit_field_word_offset(node->child) + dest_ea->disp;
            word_mask = 1 << (15 - (node->desc->bit_offset % 16));
            // At bit_offset 0 long_mask is bit 31, so negative, and the range
            // test below rejects it.
            long_mask = (int)(1U << (31 - (node->desc->bit_offset % 32)));
            if (dest_ea != 0 && dest_ea->labels == 0 &&
                byte_disp <= SHCGEN_MAX_DISP_BYTE &&
                SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_CHAR) &&
                SHCGEN_EA_IS_BASE_RELATIVE(dest_ea) &&
                dest_ea->base != SHCGEN_FRAME_BASE) {
                CHOOSE(g_tmpl_aassgn041);
                goto done;
            }
            // A nearer bit takes a narrower form. Where the bit fits OR
            // #imm,R0's mask, a store of 1 ORs it into the word or longword
            // loaded, by aassgn045 or aassgn046.
            if (dest_ea != 0 && dest_ea->labels == 0 &&
                word_disp >= SHCGEN_MAX_DISP_BYTE + 1 &&
                word_disp <= SHCGEN_MAX_DISP_WORD &&
                (SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_SHORT ||
                 SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_LONG ||
                 SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_INT) &&
                SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_SHORT) &&
                SHCGEN_EA_IS_BASE_RELATIVE(dest_ea) &&
                dest_ea->base != SHCGEN_FRAME_BASE) {
                if ((assigned & 1) != 0 && word_mask >= 0 &&
                    word_mask <= SHCGEN_MAX_LOGIC_IMMEDIATE) {
                    CHOOSE(g_tmpl_aassgn045);
                } else {
                    CHOOSE(g_tmpl_aassgn042);
                }
                goto done;
            }
            if (dest_ea != 0 && dest_ea->labels == 0 &&
                dest_ea->disp >= SHCGEN_MAX_DISP_WORD + 2 &&
                dest_ea->disp <= SHCGEN_MAX_DISP_LONG &&
                (SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_LONG ||
                 SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_INT) &&
                SHCGEN_EA_IS_BASE_RELATIVE(dest_ea) &&
                dest_ea->base != SHCGEN_FRAME_BASE) {
                if ((assigned & 1) != 0 && long_mask >= 0 &&
                    long_mask <= SHCGEN_MAX_LOGIC_IMMEDIATE &&
                    (node->desc->busy_regs & SHCGEN_R0_MASK) == 0 &&
                    node->child->desc->value.base != SHC_REG_R0) {
                    CHOOSE(g_tmpl_aassgn046);
                } else {
                    CHOOSE(g_tmpl_aassgn043);
                }
                goto done;
            }
            if (SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_CHAR)) {
                CHOOSE(g_tmpl_aassgn044);
#if SHC_RELEASE >= 5103
            } else if (SHCGEN_FIELD_TYPE(node) == SHCGEN_TY_SHORT) {
                if ((node->desc->bit_offset % 16) +
                            (int)node->desc->bit_width <=
                        16 &&
                    STARTS_AT_EVEN_BYTE(node)) {
                    CHOOSE(g_tmpl_aassgn017);
                } else {
                    CHOOSE(g_tmpl_aassgn050);
                }
            } else {
                CHOOSE(g_tmpl_aassgn018);
#endif
            }
            goto done;
        }
        offset_in_byte = node->desc->bit_offset % 8;
        if (offset_in_byte == 0 && width == 8 &&
            SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_CHAR)) {
            if (dest_ea != 0 &&
                dest_ea->disp + bit_field_byte_offset(child) <=
                    SHCGEN_MAX_DISP_BYTE &&
                SHCGEN_EA_IS_BASE_RELATIVE(dest_ea) && dest_ea->labels == 0 &&
                dest_ea->base != SHC_REG_R0 &&
                dest_ea->base != SHCGEN_FRAME_BASE) {
                CHOOSE(g_tmpl_aassgn026);
            } else {
                CHOOSE(g_tmpl_aassgn023);
            }
        } else if ((int)offset_in_byte + (int)width <= 8 &&
                   SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_CHAR)) {
            CHOOSE(g_tmpl_aassgn016);
        } else if ((node->desc->bit_offset % 16) == 0 && width == 16 &&
                   SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_SHORT)) {
            if (dest_ea != 0 &&
                dest_ea->disp + bit_field_byte_offset(child) <=
                    SHCGEN_MAX_DISP_WORD &&
                SHCGEN_EA_IS_BASE_RELATIVE(dest_ea) && dest_ea->labels == 0 &&
                dest_ea->base != SHC_REG_R0 &&
                dest_ea->base != SHCGEN_FRAME_BASE) {
                CHOOSE(g_tmpl_aassgn027);
            } else {
                CHOOSE(g_tmpl_aassgn024);
            }
        } else if (WORD_BRANCH_TAKES(node) &&
                   (int)(node->desc->bit_offset % 16) +
                           (int)LAST_WIDTH(node, width) <=
                       16 &&
                   SHCGEN_FIELD_CAN_USE(node, SHCGEN_TY_SHORT)) {
            if (STARTS_AT_EVEN_BYTE(node)) {
                chosen = &g_tmpl_aassgn017;
                found = 1;
            } else {
                CHOOSE(g_tmpl_aassgn050);
            }
        } else {
            base_type = (unsigned char)SHCGEN_FIELD_TYPE(node->child);
            if ((base_type == SHCGEN_TY_LONG || base_type == SHCGEN_TY_INT) &&
                LAST_WIDTH(node, width) == 32) {
                if (dest_ea != 0 &&
                    dest_ea->disp + bit_field_byte_offset(node->child) <=
                        SHCGEN_MAX_DISP_LONG &&
                    SHCGEN_EA_IS_BASE_RELATIVE(dest_ea) &&
                    dest_ea->labels == 0 &&
                    dest_ea->base != SHCGEN_FRAME_BASE) {
                    CHOOSE(g_tmpl_aassgn028);
                } else {
                    CHOOSE(g_tmpl_aassgn025);
                }
            } else if (base_type == SHCGEN_TY_LONG ||
                       base_type == SHCGEN_TY_INT) {
                CHOOSE(g_tmpl_aassgn018);
            }
        }
    }
done:
    if (!found) {
        chosen = &g_tmpl_aassgn019;
    }
    return chosen;
}
