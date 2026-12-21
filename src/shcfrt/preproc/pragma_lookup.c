// #pragma abs16 identifier-list parser, #pragma global_register variable type
// and target-CPU validation, and symbol-name lookups across the interrupt,
// GBR-base, function-attribute, abs16, global-register, and data-alignment
// pragma lists.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#define MSG_BAD_ABS16_TARGET 2817
#define MSG_DUPLICATE_ABS16 2818
#define MSG_ABS16_SYNTAX 2819

#define TB_FLOAT_GROUP_MASK 0xe0
#define TB_FLOAT_GROUP 0x20

#if SHC_RELEASE >= 5031
#define VAR_TYPE(sym) type_code
#define FPU_PRECISION (g_cmn_info->fpu_precision)
#else
#define VAR_TYPE(sym) ((sym)->vttypep->tbtype)
#define FPU_PRECISION mode
#endif

void SHC_CDECL parse_pragma_abs16_list(void)
{
    unsigned char closed;
    short err;
    shcfrt_token id_tok;
    shcfrt_token sep_tok;
    char name_buf[SHCFRT_IDENT_MAX];
    shcfrt_sym *sym;
    shcfrt_pragma_name *ent;
    shcfrt_pragma_name *cur;

    err = 0;
    closed = 0;
    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    while (sep_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    }
    if (sep_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        while (id_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        }
        while (
            (id_tok.kind == SHCFRT_NAME || id_tok.kind == SHCFRT_MACRO_NAME) &&
            err == 0) {
            sym = (shcfrt_sym *)lookup_sym(id_tok.hash, SHCFRT_FIND_GLOBAL,
                                           id_tok.text, id_tok.len, 1);
            if (find_pragma_abs16_sym(id_tok.text, id_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_DUPLICATE_ABS16, 0);
                err = 1;
            } else if (find_pragma_greg_sym(id_tok.text, id_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_DUPLICATE_PLACEMENT, 0);
                err = 1;
            } else if ((sym != 0 &&
                        sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                        sym->vtnamec != SHCFRT_NAME_TAG &&
                        !(sym->vtnamec == SHCFRT_NAME_OBJECT &&
                          sym->vrmode == VRMODE_EXTERN)) ||
                       is_reserved_keyword(id_tok.text, id_tok.len) != 0) {
                // A 250-character identifier writes its NUL one byte past
                // 250-byte name_buf.
                stock_strncpy(name_buf, id_tok.text, (unsigned int)id_tok.len);
                name_buf[id_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_ABS16_TARGET, name_buf);
                err = 1;
            }
            if (err == 0) {
                ent = (shcfrt_pragma_name *)stock_malloc(
                    sizeof(shcfrt_pragma_name));
                if (ent == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                zero_dwords(ent, (int)(sizeof(shcfrt_pragma_name) / 4));
                ent->name =
                    (char *)stock_malloc((unsigned int)(id_tok.len + 1));
                if (ent->name == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                ent->name_len = (short)id_tok.len;
                stock_strncpy(ent->name, id_tok.text,
                              (unsigned int)ent->name_len);
                ent->name[ent->name_len] = '\0';
                g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
                while (sep_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
                }
                if (err == 0) {
                    if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                        sep_tok.delim_kind != SHCFRT_COMMA) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             MSG_ABS16_SYNTAX, 0);
                        stock_free(ent->name);
                        stock_free(ent);
                        err = 1;
                    } else {
                        g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                        while (id_tok.tok_class == SHCFRT_SPACE) {
                            g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                        }
                        if (g_pragma_abs16_list == 0) {
                            g_pragma_abs16_list = ent;
                        } else {
                            cur = g_pragma_abs16_list;
                            while (cur->next != 0) {
                                cur = cur->next;
                            }
                            cur->next = ent;
                        }
                        if (sep_tok.delim_kind == SHCFRT_RPAREN) {
                            closed = 1;
                            break;
                        }
                    }
                }
            }
        }
        if (err == 0 && (closed == 0 || id_tok.tok_class != SHCFRT_NEWLINE)) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_ABS16_SYNTAX,
                                 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_ABS16_SYNTAX, 0);
    }
}

int SHC_CDECL validate_global_reg_var(shcfrt_sym *sym,
                                      shcfrt_global_register *node)
{
    int ok;
#if SHC_RELEASE >= 5031
    signed char type_code;
#endif

    ok = 0;
    if ((sym->vrmode == VRMODE_GLOBAL || sym->vrmode == VRMODE_EXTERN ||
         sym->vrmode == VRMODE_FILE_STATIC) &&
#if SHC_RELEASE >= 5031
        ((type_code = (signed char)sym->vttypep->tbtype) & TB_QUAL_MASK) == 0 &&
#else
        (VAR_TYPE(sym) & TB_QUAL_MASK) == 0 &&
#endif
        (TB_IS_INTEGER(VAR_TYPE(sym)) || TB_BASE(VAR_TYPE(sym)) == TB_FLOAT ||
         ((g_cmn_info->double_as_float & 1) != 0 &&
          TB_BASE(VAR_TYPE(sym)) == TB_DOUBLE) ||
#if SHC_RELEASE >= 5031
         (g_cmn_info->cpu == SHCFRT_CPU_SH4 &&
          (VAR_TYPE(sym) & TB_FLOAT_GROUP_MASK) == TB_FLOAT_GROUP) ||
#elif SHC_RELEASE >= 5026
         // In R26 and R28 this test assigns SHCFRT_CPU_SH4 instead of
         // comparing, permanently mutating g_cmn_info->cpu to SH-4 whenever
         // a non-integer, non-float variable (such as a pointer) reaches it.
         ((g_cmn_info->cpu = SHCFRT_CPU_SH4) != 0 &&
          (VAR_TYPE(sym) & TB_FLOAT_GROUP_MASK) == TB_FLOAT_GROUP) ||
#endif
         TB_BASE(VAR_TYPE(sym)) == TB_POINTER)) {
#if SHC_RELEASE == 5010
        if ((g_cmn_info->cpu == SHCFRT_CPU_SH3 &&
                     g_cmn_info->fpu_flags == SHCFRT_FPU_SH3E
                 ? 1
             : g_cmn_info->cpu == SHCFRT_CPU_SH4 ? 2
                                                 : 0) != 0) {
            if (node->reg_code >= SHCFRT_REG_FR0) {
                if ((VAR_TYPE(sym) & TB_FLOAT_GROUP_MASK) == TB_FLOAT_GROUP) {
                    ok = 1;
                }
            } else if ((VAR_TYPE(sym) & TB_FLOAT_GROUP_MASK) !=
                       TB_FLOAT_GROUP) {
                ok = 1;
            }
#else
#if SHC_RELEASE >= 5031
        if ((g_cmn_info->cpu == SHCFRT_CPU_SH2 &&
             (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
            (g_cmn_info->cpu == SHCFRT_CPU_SH3 &&
             (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)) {
#else
        if (g_cmn_info->cpu == SHCFRT_CPU_SH3 &&
            g_cmn_info->fpu_flags == SHCFRT_FPU_SH3E) {
#endif
            if (node->reg_code >= SHCFRT_REG_FR0 &&
                node->reg_code <= SHCFRT_REG_FR15) {
                if ((VAR_TYPE(sym) & TB_FLOAT_GROUP_MASK) == TB_FLOAT_GROUP) {
                    ok = 1;
                }
            } else if (node->reg_code >= 0 &&
                       node->reg_code <= SHCFRT_REG_R15) {
                if ((VAR_TYPE(sym) & TB_FLOAT_GROUP_MASK) != TB_FLOAT_GROUP) {
                    ok = 1;
                }
            }
        } else if (g_cmn_info->cpu == SHCFRT_CPU_SH4) {
#if SHC_RELEASE < 5031
            // R26 and R28 read fpu_precision once into mode, through info.
            // With g_cmn_info->fpu_precision at each test, VC4.1 swaps CL and
            // DL, and 23 of 543 bytes differ. No count of names settles it.
            shc_cmn_info *info = g_cmn_info;
            unsigned char mode = info->fpu_precision;
#endif
            if ((FPU_PRECISION != SHCFRT_PRECISION_DOUBLE &&
                 TB_BASE(VAR_TYPE(sym)) == TB_FLOAT) ||
                ((g_cmn_info->double_as_float & 1) != 0 &&
                 TB_BASE(VAR_TYPE(sym)) == TB_DOUBLE) ||
                (FPU_PRECISION == SHCFRT_PRECISION_SINGLE &&
                 TB_BASE(VAR_TYPE(sym)) == TB_DOUBLE) ||
                (FPU_PRECISION == SHCFRT_PRECISION_SINGLE &&
                 TB_BASE(VAR_TYPE(sym)) == TB_LDOUBLE)) {
                if (node->reg_code >= SHCFRT_REG_FR0 &&
                    node->reg_code <= SHCFRT_REG_FR15) {
                    ok = 1;
                }
            } else if ((FPU_PRECISION != SHCFRT_PRECISION_SINGLE &&
                        (g_cmn_info->double_as_float & 1) == 0 &&
                        TB_BASE(VAR_TYPE(sym)) == TB_DOUBLE) ||
                       (FPU_PRECISION == SHCFRT_PRECISION_DOUBLE &&
                        TB_BASE(VAR_TYPE(sym)) == TB_FLOAT)) {
                if (node->reg_code >= SHCFRT_REG_DR0 &&
                    node->reg_code <= SHCFRT_REG_DR14) {
                    ok = 1;
                }
            } else if (FPU_PRECISION != SHCFRT_PRECISION_SINGLE &&
                       TB_BASE(VAR_TYPE(sym)) == TB_LDOUBLE) {
                if (node->reg_code >= SHCFRT_REG_DR0 &&
                    node->reg_code <= SHCFRT_REG_DR14) {
                    ok = 1;
                }
            } else if (node->reg_code >= 0 &&
                       node->reg_code <= SHCFRT_REG_R15) {
                ok = 1;
            }
#endif
        } else {
            ok = 1;
        }
    }
    return ok;
}

shcfrt_pragma_interrupt *SHC_CDECL find_pragma_intr_sym(const char *name,
                                                        int len)
{
    shcfrt_pragma_interrupt *cur;

    cur = g_pragma_intr_list;
    while (cur != 0) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
        cur = cur->next;
    }
    return cur;
}

shcfrt_pragma_gbr *SHC_CDECL find_pragma_gbr_sym(const char *name, int len)
{
    shcfrt_pragma_gbr *cur;

    cur = g_pragma_gbr_list;
    while (cur != 0) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
        cur = cur->next;
    }
    return cur;
}

shcfrt_pragma_attr *SHC_CDECL find_pragma_attr_sym(const char *name, int len)
{
    shcfrt_pragma_attr *cur;

    for (cur = g_pragma_attr_list; cur != 0; cur = cur->next) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
    }
    return cur;
}

shcfrt_pragma_name *SHC_CDECL find_pragma_abs16_sym(const char *name, int len)
{
    shcfrt_pragma_name *cur;

    for (cur = g_pragma_abs16_list; cur != 0; cur = cur->next) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
    }
    return cur;
}

shcfrt_global_register *SHC_CDECL find_pragma_greg_sym(const char *name,
                                                       int len)
{
    shcfrt_global_register *cur;

    for (cur = g_pragma_greg_list; cur != 0; cur = cur->next) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
    }
    return cur;
}

shcfrt_pragma_name *SHC_CDECL find_pragma_align8_sym(const char *name, int len)
{
    shcfrt_pragma_name *cur;

    for (cur = g_pragma_align8_list; cur != 0; cur = cur->next) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
    }
    return cur;
}

#if SHC_RELEASE >= 5101
shcfrt_pragma_name *SHC_CDECL find_pragma_align32_sym(const char *name, int len)
{
    shcfrt_pragma_name *cur;

    for (cur = g_pragma_align32_list; cur != 0; cur = cur->next) {
        if (len == cur->name_len &&
            stock_strncmp(name, cur->name, (unsigned int)len) == 0) {
            break;
        }
    }
    return cur;
}
#endif
