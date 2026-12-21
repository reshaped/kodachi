// The templates that load, store and push a value, and that load and push an
// address, by the operands' addressing modes.
#include "shcgen_addr.h"
#include "shcgen_emit.h"
#include "shcgen_instructions.h"
#include "shcgen_io.h"
#include "shcgen_select.h"

// Whether an operand of mode is @(0,Rn) without labels, which is @Rn.
#define IS_ZERO_DISP(mode, ea)                                                 \
    ((mode) == SHC_EA_DISP && (ea)->disp == 0 && (ea)->labels == 0)

// Choose big for a big-endian request, and little for a little-endian one.
#define CHOOSE_BY_ENDIAN(big, little)                                          \
    if (g_request->little_endian == 0) {                                       \
        chosen = &(big);                                                       \
    } else {                                                                   \
        chosen = &(little);                                                    \
    }

// Make ea, a symbol in one of GBR's sections, @(disp,GBR). Its new label list,
// merged, is old and the term for minus the start of $G0. ea's own list is
// freed. ea's disp and flags stay.
#define REBASE_GBR(ea, old, merged)                                            \
    do {                                                                       \
        (merged) = combine_label_ref_lists((old), &g_gbr_base_label_ref,       \
                                           SHCGEN_LABEL_ADD);                  \
        free_label_ref_list((ea)->labels);                                     \
        (ea)->labels = (merged);                                               \
        (ea)->type = SHCGEN_EA_WITH_MODE((ea)->type, SHC_EA_GBR_REL);          \
        (ea)->base = SHC_REG_GBR;                                              \
    } while (0)

#define LOAD_MODE SHCGEN_KEPT(mode, SHCGEN_EA_MODE(src))

shcgen_tmpl_header *SHC_CDECL select_load_template(shcgen_ea *src,
                                                   shcgen_ea *dst,
                                                   shcgen_ea *temp,
                                                   signed char type)
{
    shcgen_tmpl_header *chosen;
    shcgen_label_ref *labels;
    unsigned char mode;

    SHCGEN_HOST_INIT(chosen, 0);
    mode = (unsigned char)SHCGEN_EA_MODE(src);
    if (LOAD_MODE == SHCGEN_EA_DIRECT_MEMORY) {
        if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            chosen = &g_tmpl_ald021;
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            CHOOSE_BY_ENDIAN(g_tmpl_ald030, g_tmpl_ald037);
        } else if (SHCGEN_IN_GBR_SECTION(src)) {
            // A load through GBR writes only R0, which must be dst, or temp
            // for ald009 to move to dst. Any other load takes the symbol's
            // full address, and src stays as it was.
            if (SHCGEN_EA_MODE(dst) == SHC_EA_REG && dst->base == SHC_REG_R0) {
                chosen = &g_tmpl_ald000;
                REBASE_GBR(src, src->labels, labels);
            } else if (SHCGEN_EA_MODE(temp) == SHC_EA_REG &&
                       temp->base == SHC_REG_R0) {
                chosen = &g_tmpl_ald009;
                REBASE_GBR(src, src->labels, labels);
            } else {
                chosen = &g_tmpl_ald001;
            }
        } else {
            chosen = &g_tmpl_ald001;
        }
    } else if (SHCGEN_IS_FRAME_SLOT(LOAD_MODE, src)) {
        if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            // R26 and R28 load a float from the frame by the integer load.
#if SHC_RELEASE == 5026 || SHC_RELEASE == 5028
            chosen = &g_tmpl_ald003;
        }
        if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
#else
            chosen = &g_tmpl_ald022;
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
#endif
            CHOOSE_BY_ENDIAN(g_tmpl_ald031, g_tmpl_ald044);
        } else {
            chosen = &g_tmpl_ald003;
        }
    } else if (LOAD_MODE == SHC_EA_REG || LOAD_MODE == SHC_EA_POSTINC ||
               LOAD_MODE == SHC_EA_INDIRECT || IS_ZERO_DISP(LOAD_MODE, src) ||
               LOAD_MODE == SHC_EA_INDEXED) {
        if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            if (LOAD_MODE == SHC_EA_REG) {
                chosen = &g_tmpl_ald032;
            } else if (LOAD_MODE == SHC_EA_INDEXED) {
#if SHC_RELEASE >= 5031
                CHOOSE_BY_ENDIAN(g_tmpl_ald047, g_tmpl_ald048);
#else
                CHOOSE_BY_ENDIAN(g_tmpl_ald030, g_tmpl_ald037);
#endif
            } else if (LOAD_MODE == SHC_EA_INDIRECT ||
                       IS_ZERO_DISP(LOAD_MODE, src)) {
                CHOOSE_BY_ENDIAN(g_tmpl_ald038, g_tmpl_ald039);
            } else if (LOAD_MODE == SHC_EA_POSTINC) {
                CHOOSE_BY_ENDIAN(g_tmpl_ald045, g_tmpl_ald046);
            }
        } else if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            chosen = &g_tmpl_ald023;
        } else {
            chosen = &g_tmpl_ald000;
        }
#if SHC_RELEASE == 5010
    } else if (LOAD_MODE == SHC_EA_IMMEDIATE) {
#else
    } else if (LOAD_MODE == SHC_EA_IMMEDIATE ||
               LOAD_MODE == SHCGEN_EA_DOUBLE_IMMEDIATE) {
#endif
#if SHC_RELEASE >= 5031
        // FLDI0 and FLDI1 work only while FPSCR.PR is 0, which the SH-4's
        // default precision doesn't promise. From R31 on, its float constants
        // are then all literals.
        if (g_request->cpu == SHCGEN_CPU_SH4 &&
            (type & SHCGEN_TY_BASE_MASK) == SHCGEN_TY_FLOAT &&
            g_request->fpu_precision == SHCGEN_PRECISION_DEFAULT) {
            chosen = &g_tmpl_ald024;
        } else
#endif
            if (SHCGEN_LOAD_STORE_FLOAT(type)) {
#if SHC_RELEASE >= 5101
            // From R01 on, 1.0f makes 2.0f and -1.0f in the register too:
            // ald050 adds it to itself, and ald051 negates it.
            if (src->disp == g_float_two_bits) {
                chosen = &g_tmpl_ald050;
            } else
#endif
                if (src->disp == g_float_one_bits) {
                chosen = &g_tmpl_ald028;
            } else if (src->disp == g_float_zero_bits) {
                chosen = &g_tmpl_ald029;
#if SHC_RELEASE >= 5101
            } else if (src->disp == g_float_minus_one_bits) {
                chosen = &g_tmpl_ald051;
#endif
            } else {
                chosen = &g_tmpl_ald024;
            }
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
#if SHC_RELEASE >= 5103
            // From R03 on, where double precision is fixed, a whole double from
            // -128 to 127 is MOV #imm, LDS to FPUL and FLOAT.
            // double_fits_signed_byte takes -0.0 too, which FLOAT makes
            // +0.0.
            if (double_fits_signed_byte(src) &&
                g_request->fpu_precision == SHCGEN_PRECISION_DOUBLE) {
                chosen = &g_tmpl_ald049;
            } else {
                chosen = &g_tmpl_ald033;
            }
#elif SHC_RELEASE >= 5031
            chosen = &g_tmpl_ald033;
#else
            CHOOSE_BY_ENDIAN(g_tmpl_ald033, g_tmpl_ald043);
#endif
        } else {
            chosen = &g_tmpl_ald014;
        }
    } else if (LOAD_MODE == SHC_EA_INDIRECT || LOAD_MODE == SHC_EA_DISP) {
        if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            if (temp->base == SHC_REG_R0) {
                chosen = &g_tmpl_ald025;
            } else if (src->base == SHC_REG_R0) {
                chosen = &g_tmpl_ald027;
            } else {
                chosen = &g_tmpl_ald026;
            }
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            if (temp->base == SHC_REG_R0) {
                CHOOSE_BY_ENDIAN(g_tmpl_ald034, g_tmpl_ald040);
            } else if (src->base == SHC_REG_R0) {
                CHOOSE_BY_ENDIAN(g_tmpl_ald036, g_tmpl_ald042);
            } else {
                CHOOSE_BY_ENDIAN(g_tmpl_ald035, g_tmpl_ald041);
            }
        } else if (temp == 0 || temp->base == -1) {
            // Without a temp, one MOV @(disp,Rn) must reach src, as ald000. A
            // byte or a word loads so only from R0 into R0. Otherwise ald002
            // builds the address in dst.
            if (src->labels == 0 &&
                ((SHCGEN_ALIGN_IS_4(type) && src->disp > 0 &&
                  src->disp <= SHCGEN_MAX_DISP_LONG) ||
                 (SHCGEN_FITS_NARROW_DISP(type, src->disp) &&
                  src->base == SHC_REG_R0 && dst->base == SHC_REG_R0))) {
                chosen = &g_tmpl_ald000;
            } else {
                chosen = &g_tmpl_ald002;
            }
        } else if (temp->base == SHC_REG_R0) {
            if (src->labels == 0 && SHCGEN_FITS_NARROW_DISP(type, src->disp)) {
                chosen = &g_tmpl_ald009;
            } else {
                chosen = &g_tmpl_ald005;
            }
        } else if (src->base != SHC_REG_R0) {
            chosen = &g_tmpl_ald016;
        } else {
            chosen = &g_tmpl_ald020;
        }
    } else {
        report_stage_message(SHCGEN_MSG_BAD_LOAD_MODE, g_msg_filn,
                             (unsigned int)g_msg_line, (int)g_msg_listno, 0);
    }
    return chosen;
}

#undef LOAD_MODE

#define STORE_MODE SHCGEN_KEPT(mode, SHCGEN_EA_MODE(dst))

shcgen_tmpl_header *SHC_CDECL select_store_template(shcgen_ea *src,
                                                    shcgen_ea *dst,
                                                    shcgen_ea *temp,
                                                    signed char type)
{
    shcgen_tmpl_header *chosen;
    unsigned char mode;
    shcgen_label_ref *labels;
    int symbol;

    SHCGEN_HOST_INIT(chosen, 0);
    mode = (unsigned char)SHCGEN_EA_MODE(dst);
    if (STORE_MODE == SHCGEN_EA_DIRECT_MEMORY) {
        if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            chosen = &g_tmpl_ast010;
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            CHOOSE_BY_ENDIAN(g_tmpl_ast016, g_tmpl_ast022);
        } else {
            labels = dst->labels;
            symbol = (labels != 0) ? (int)labels->lab0 : 0;
            if ((g_symbol_table[SHCGEN_ABS_INDEX(
                                    SHCGEN_KEPT(symbol, SHCGEN_EA_LAB0(dst)))]
                     .attr &
                 SHCGEN_ATTR_GBR_MASK) != 0) {
                // A store through GBR writes only R0, which must be src, or
                // temp for ast005 to move src to. Any other store takes the
                // symbol's full address, and dst stays as it was.
                if (SHCGEN_EA_MODE(src) == SHC_EA_REG &&
                    src->base == SHC_REG_R0) {
                    chosen = &g_tmpl_ast000;
                    REBASE_GBR(dst, SHCGEN_KEPT(labels, dst->labels), labels);
                } else if (SHCGEN_EA_MODE(temp) == SHC_EA_REG &&
                           temp->base == SHC_REG_R0) {
                    chosen = &g_tmpl_ast005;
                    REBASE_GBR(dst, SHCGEN_KEPT(labels, dst->labels), labels);
                } else {
                    chosen = &g_tmpl_ast001;
                }
            } else {
                chosen = &g_tmpl_ast001;
            }
        }
    } else if (SHCGEN_IS_FRAME_SLOT(STORE_MODE, dst)) {
        if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            chosen = &g_tmpl_ast011;
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            CHOOSE_BY_ENDIAN(g_tmpl_ast017, g_tmpl_ast028);
        } else {
            chosen = &g_tmpl_ast002;
        }
    } else if (STORE_MODE == SHC_EA_REG || STORE_MODE == SHC_EA_PREDEC ||
               STORE_MODE == SHC_EA_INDIRECT || IS_ZERO_DISP(STORE_MODE, dst) ||
               STORE_MODE == SHC_EA_INDEXED) {
        if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            if (STORE_MODE == SHC_EA_REG) {
                chosen = &g_tmpl_ast018;
            } else if (STORE_MODE == SHC_EA_INDEXED) {
#if SHC_RELEASE >= 5031
                CHOOSE_BY_ENDIAN(g_tmpl_ast031, g_tmpl_ast032);
#else
                CHOOSE_BY_ENDIAN(g_tmpl_ast016, g_tmpl_ast022);
#endif
            } else if (STORE_MODE == SHC_EA_INDIRECT ||
                       IS_ZERO_DISP(STORE_MODE, dst)) {
                CHOOSE_BY_ENDIAN(g_tmpl_ast023, g_tmpl_ast024);
            } else if (STORE_MODE == SHC_EA_PREDEC) {
                // ast029 pushes the DR's first FR and then its second, which
                // lands at the lower address. ast030 pushes the second first.
                // Big-endian takes ast029 before R31,
                // and ast030 from R31 on.
#if SHC_RELEASE >= 5031
                CHOOSE_BY_ENDIAN(g_tmpl_ast030, g_tmpl_ast029);
#else
                CHOOSE_BY_ENDIAN(g_tmpl_ast029, g_tmpl_ast030);
#endif
            }
        } else if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            chosen = &g_tmpl_ast012;
        } else {
            chosen = &g_tmpl_ast000;
        }
    } else if (STORE_MODE == SHC_EA_INDIRECT || STORE_MODE == SHC_EA_DISP) {
        if (SHCGEN_LOAD_STORE_FLOAT(type)) {
            if (temp->base == SHC_REG_R0) {
                chosen = &g_tmpl_ast013;
            } else if (dst->base == SHC_REG_R0) {
                chosen = &g_tmpl_ast014;
            } else {
                chosen = &g_tmpl_ast015;
            }
        } else if (SHCGEN_LOAD_STORE_DOUBLE(type)) {
            if (temp->base == SHC_REG_R0) {
                CHOOSE_BY_ENDIAN(g_tmpl_ast019, g_tmpl_ast025);
            } else if (dst->base == SHC_REG_R0) {
                CHOOSE_BY_ENDIAN(g_tmpl_ast020, g_tmpl_ast026);
            } else {
                CHOOSE_BY_ENDIAN(g_tmpl_ast021, g_tmpl_ast027);
            }
        } else if (temp == 0 || temp->base == -1) {
            // choose_move_entry_register leaves temp empty only where one MOV
            // reaches dst.
            chosen = &g_tmpl_ast000;
        } else if (temp->base == SHC_REG_R0) {
            if (dst->labels == 0 && SHCGEN_FITS_NARROW_DISP(type, dst->disp)) {
                chosen = &g_tmpl_ast005;
            } else {
                chosen = &g_tmpl_ast003;
            }
        } else {
            chosen = &g_tmpl_ast009;
        }
    } else {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_STORE_MODE);
    }
    return chosen;
}

#undef STORE_MODE
#undef REBASE_GBR
#undef CHOOSE_BY_ENDIAN

// INDEXED_REGS_EQUAL(a, b): VC6 builds the originals of R04 and later only with
// its operands reversed. CHOOSE_TEMPLATE(name) makes name the template. VC6
// builds those originals only where that returns at once.
#if SHC_VC6
#define INDEXED_REGS_EQUAL(a, b) ((b) == (a))
#define CHOOSE_TEMPLATE(name) return &(name)
#else
#define INDEXED_REGS_EQUAL(a, b) ((a) == (b))
#define CHOOSE_TEMPLATE(name) tmpl = &(name)
#endif
#define ADDRESS_MODE SHCGEN_KEPT(mode, SHCGEN_EA_MODE(src))

shcgen_tmpl_header *SHC_CDECL select_push_address_template(shcgen_ea *src,
                                                           shcgen_ea *temp)
{
    shcgen_tmpl_header *tmpl;
    unsigned char mode;

    SHCGEN_HOST_INIT(tmpl, 0);
    mode = (unsigned char)SHCGEN_EA_MODE(src);
    if (ADDRESS_MODE == SHCGEN_EA_DIRECT_MEMORY) {
        tmpl = &g_tmpl_apusha001;
    } else if (SHCGEN_IS_FRAME_SLOT(ADDRESS_MODE, src)) {
        tmpl = &g_tmpl_apusha002;
    } else if (ADDRESS_MODE == SHC_EA_INDEXED) {
        if (INDEXED_REGS_EQUAL(src->index, temp->base)) {
            tmpl = &g_tmpl_apusha006;
        } else if (INDEXED_REGS_EQUAL(src->base, temp->base)) {
            tmpl = &g_tmpl_apusha007;
        } else {
            tmpl = &g_tmpl_apusha008;
        }
    } else if (ADDRESS_MODE == SHC_EA_INDIRECT || ADDRESS_MODE == SHC_EA_DISP) {
        if (src->labels == 0 && src->disp == 0) {
            tmpl = &g_tmpl_apusha003;
        } else {
            tmpl = &g_tmpl_apusha004;
        }
    } else {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_PUSH_ADDRESS);
    }
    return tmpl;
}

shcgen_tmpl_header *SHC_CDECL select_load_address_template(shcgen_ea *src,
                                                           shcgen_ea *dst)
{
    shcgen_tmpl_header *tmpl;
    unsigned char mode;

    SHCGEN_HOST_INIT(tmpl, 0);
    // A dst that isn't a register takes the address as a store. alda008
    // stores Rn itself, for @Rn or @(0,Rn) whose Rn isn't SHCGEN_FRAME_BASE.
    // Any other src needs a temporary, in alda007.
    if (SHCGEN_EA_MODE(dst) != SHC_EA_REG) {
        mode = (unsigned char)SHCGEN_EA_MODE(src);
        if ((ADDRESS_MODE == SHC_EA_INDIRECT ||
             IS_ZERO_DISP(ADDRESS_MODE, src)) &&
            src->base != SHCGEN_FRAME_BASE) {
            CHOOSE_TEMPLATE(g_tmpl_alda008);
        } else {
            CHOOSE_TEMPLATE(g_tmpl_alda007);
        }
        return tmpl;
    }
    mode = (unsigned char)SHCGEN_EA_MODE(src);
    if (ADDRESS_MODE == SHCGEN_EA_DIRECT_MEMORY) {
        CHOOSE_TEMPLATE(g_tmpl_alda001);
    } else if (SHCGEN_IS_FRAME_SLOT(ADDRESS_MODE, src)) {
        CHOOSE_TEMPLATE(g_tmpl_alda002);
    } else if (ADDRESS_MODE == SHC_EA_INDEXED) {
        if (INDEXED_REGS_EQUAL(dst->base, src->base)) {
            CHOOSE_TEMPLATE(g_tmpl_alda009);
        } else {
            CHOOSE_TEMPLATE(g_tmpl_alda010);
        }
    } else if (ADDRESS_MODE == SHC_EA_INDIRECT || ADDRESS_MODE == SHC_EA_DISP) {
        if (src->labels == 0 && src->disp == 0) {
            CHOOSE_TEMPLATE(g_tmpl_alda003);
        } else if (src->labels == 0 && src->disp >= SHCGEN_MIN_ADD_IMMEDIATE &&
                   src->disp <= SHCGEN_MAX_ADD_IMMEDIATE) {
            CHOOSE_TEMPLATE(g_tmpl_alda004);
        } else if (dst->base == src->base) {
            CHOOSE_TEMPLATE(g_tmpl_alda006);
        } else {
            CHOOSE_TEMPLATE(g_tmpl_alda005);
        }
    } else {
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_LOAD_ADDRESS);
    }
    return tmpl;
}

#undef INDEXED_REGS_EQUAL
#undef CHOOSE_TEMPLATE
#undef ADDRESS_MODE

shcgen_tmpl_header *SHC_CDECL select_transfer_template(
    int forced, unsigned int kind, shcgen_ea *src, shcgen_ea *dst,
    shcgen_ea *extra, signed char type, signed char usage, shcgen_node *node)
{
    shcgen_tmpl_header *selected;

    SHCGEN_HOST_INIT(selected, 0);
    if (forced != 0) {
        switch (kind) {
        case SHCGEN_TRANSFER_LOAD:
            return select_load_template(src, dst, extra, type);
        case SHCGEN_TRANSFER_STORE:
            return select_store_template(src, dst, extra, type);
        case SHCGEN_TRANSFER_LOAD_ADDRESS:
            return select_load_address_template(src, dst);
        case SHCGEN_TRANSFER_PUSH_ADDRESS:
            return select_push_address_template(src, extra);
        case SHCGEN_TRANSFER_MOVE:
            return select_move_template(type, src, dst, node);
        case SHCGEN_TRANSFER_PUSH:
            return select_push_template(type, src, usage, node);
        default:
            SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_FORCED_TRANSFER);
            return selected;
        }
    }
    if (operands_equal(src, dst) != 0) {
        return 0;
    }
    if ((src->type & SHCGEN_EA_ADDRESS) != 0) {
        if (kind == SHCGEN_TRANSFER_LOAD) {
            kind = SHCGEN_TRANSFER_LOAD_ADDRESS;
        } else if (kind == SHCGEN_TRANSFER_PUSH) {
            kind = SHCGEN_TRANSFER_PUSH_ADDRESS;
        }
    }
    switch (kind) {
    case SHCGEN_TRANSFER_LOAD:
        return select_load_template(src, dst, extra, type);
    case SHCGEN_TRANSFER_STORE:
        return select_store_template(src, dst, extra, type);
    case SHCGEN_TRANSFER_LOAD_ADDRESS:
        return select_load_address_template(src, dst);
    case SHCGEN_TRANSFER_PUSH_ADDRESS:
        return select_push_address_template(src, extra);
    case SHCGEN_TRANSFER_MOVE:
        return select_move_template(type, src, dst, node);
    case SHCGEN_TRANSFER_PUSH:
        return select_push_template(type, src, usage, node);
    case SHCGEN_TRANSFER_AUTO:
        if ((dst->type & SHC_EA_MODE_MASK) == SHC_EA_PREDEC &&
            dst->base == SHC_REG_SP) {
            if ((src->type & SHCGEN_EA_ADDRESS) != 0) {
                return select_push_address_template(src, extra);
            }
            return select_push_template(type, src, usage, node);
        }
        if ((dst->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
            if ((src->type & SHCGEN_EA_ADDRESS) != 0) {
                return select_load_address_template(src, dst);
            }
            return select_load_template(src, dst, extra, type);
        }
        if ((src->type & SHC_EA_MODE_MASK) == SHC_EA_REG) {
            return select_store_template(src, dst, extra, type);
        }
        if ((src->type & SHCGEN_EA_ADDRESS) != 0) {
            return select_load_address_template(src, dst);
        }
        return select_move_template(type, src, dst, node);
    default:
        SHCGEN_REPORT_HERE(SHCGEN_MSG_BAD_TRANSFER_KIND);
        return selected;
    }
    return selected;
}
