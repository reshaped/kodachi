// Parsers for #pragma gbr_base, gbr_base1, noregsave, noregalloc, regsave,
// global_register, aligndata8, and (from R01 on) aligndata32, plus SuperH
// global-register name resolution and mask reservation.
#include "shcfrt_io.h"
#include "shcfrt_pragma.h"

#define MSG_BAD_GBR_TARGET 2810
#define MSG_GBR_SYNTAX 2812
#define MSG_BAD_ATTR_TARGET 2814
#define MSG_ATTR_SYNTAX 2815
#define MSG_BAD_GREG_TARGET 2821
#define MSG_BAD_GREG_REGISTER 2822
#define MSG_GREG_SYNTAX 2823

#define GREG_ERR_BUF_SIZE 0xfbU

void SHC_CDECL parse_pragma_gbr_list(short mode)
{
    unsigned char closed_flag;
    short err_flag;
    shcfrt_token id_tok;
    shcfrt_token sep_tok;
    char err_name[SHCFRT_IDENT_MAX + 1];
    shcfrt_sym *sym;
    shcfrt_pragma_gbr *node;
    shcfrt_pragma_gbr *p;

    err_flag = 0;
    closed_flag = 0;
    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    while (sep_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    }
    if (sep_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        while (id_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        }
        while (id_tok.kind == SHCFRT_NAME || id_tok.kind == SHCFRT_MACRO_NAME) {
            if (err_flag != 0) {
                break;
            }
            sym = (shcfrt_sym *)lookup_sym(id_tok.hash, SHCFRT_FIND_GLOBAL,
                                           id_tok.text, id_tok.len, 1);
            if (find_pragma_gbr_sym(id_tok.text, id_tok.len) != 0 ||
                find_pragma_greg_sym(id_tok.text, id_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_DUPLICATE_PLACEMENT, 0);
                err_flag = 1;
            } else if ((sym != 0 &&
                        sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                        sym->vtnamec != SHCFRT_NAME_TAG &&
                        (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                         sym->vrmode != VRMODE_EXTERN)) ||
                       is_reserved_keyword(id_tok.text, id_tok.len) != 0) {
                stock_strncpy(err_name, id_tok.text, (unsigned int)id_tok.len);
                err_name[id_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_GBR_TARGET, err_name);
                err_flag = 1;
            }
            if (err_flag != 0) {
                continue;
            }
            node = (shcfrt_pragma_gbr *)stock_malloc(sizeof(shcfrt_pragma_gbr));
            if (node == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            zero_dwords(node, (int)(sizeof(shcfrt_pragma_gbr) / 4));
            node->name = (char *)stock_malloc((unsigned int)(id_tok.len + 1));
            if (node->name == 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHC_MSG_MEMORY_OVERFLOW, 0);
                abort_listing_line(SHC_STAGE_STATUS_FATAL);
            }
            node->name_len = (int)(short)id_tok.len;
            stock_strncpy(node->name, id_tok.text,
                          (unsigned int)node->name_len);
            node->name[node->name_len] = '\0';
            node->mode = mode;
            g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            while (sep_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            }
            if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                sep_tok.delim_kind != SHCFRT_COMMA) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_GBR_SYNTAX, 0);
                stock_free(node->name);
                stock_free(node);
                err_flag = 1;
            } else {
                g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                while (id_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                }
                if (g_pragma_gbr_list == 0) {
                    g_pragma_gbr_list = node;
                } else {
                    for (p = g_pragma_gbr_list; p->next != 0; p = p->next) {
                    }
                    p->next = node;
                }
                if (sep_tok.delim_kind == SHCFRT_RPAREN) {
                    closed_flag = 1;
                    break;
                }
            }
        }
        if (err_flag == 0 &&
            (closed_flag == 0 || id_tok.tok_class != SHCFRT_NEWLINE)) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_GBR_SYNTAX,
                                 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_GBR_SYNTAX, 0);
    }
}

void SHC_CDECL parse_pragma_attr_list(signed char attr_bit)
{
    unsigned char closed_flag;
    short err_flag;
    shcfrt_token id_tok;
    shcfrt_token sep_tok;
    char err_name[SHCFRT_IDENT_MAX + 1];
    shcfrt_sym *sym;
    shcfrt_pragma_attr *node;
    shcfrt_pragma_attr *p;

    err_flag = 0;
    closed_flag = 0;
    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    while (sep_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    }
    if (sep_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        while (id_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
        }
        while (id_tok.kind == SHCFRT_NAME || id_tok.kind == SHCFRT_MACRO_NAME) {
            if (err_flag != 0) {
                break;
            }
            sym = (shcfrt_sym *)lookup_sym(id_tok.hash, SHCFRT_FIND_GLOBAL,
                                           id_tok.text, id_tok.len, 1);
            if (find_pragma_inline_sym(id_tok.text, id_tok.len) != 0 &&
                (attr_bit & SHCFRT_ATTR_REGSAVE) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                err_flag = 1;
            }
            // Without an else here, a name already on both inline and
            // noregsave lists reports 2806 twice when regsave names it.
            if (find_pragma_inlasm_sym(id_tok.text, id_tok.len) != 0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                err_flag = 1;
            } else {
                node = find_pragma_attr_sym(id_tok.text, id_tok.len);
                if (node != 0 && ((node->attr & (unsigned char)attr_bit) != 0 ||
                                  (node->attr & SHCFRT_ATTR_NOREGSAVE) != 0 ||
                                  (attr_bit & SHCFRT_ATTR_NOREGSAVE) != 0)) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHCFRT_MSG_PRAGMA_ATTR_CONFLICT, 0);
                    err_flag = 1;
                }
            }
            if (err_flag != 0) {
                continue;
            }
            if ((sym != 0 && sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                 sym->vtnamec != SHCFRT_NAME_TAG &&
                 (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                  sym->vrmode != VRMODE_EXTERN)) ||
                is_reserved_keyword(id_tok.text, id_tok.len) != 0) {
                stock_strncpy(err_name, id_tok.text, (unsigned int)id_tok.len);
                err_name[id_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_ATTR_TARGET, err_name);
                err_flag = 1;
            }
            if (err_flag != 0) {
                continue;
            }
            g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            while (sep_tok.tok_class == SHCFRT_SPACE) {
                g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
            }
            if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                sep_tok.delim_kind != SHCFRT_COMMA) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_ATTR_SYNTAX, 0);
                node = 0;
                err_flag = 1;
            } else {
                if (node != 0) {
                    node->attr |= (unsigned char)attr_bit;
                } else {
                    node = (shcfrt_pragma_attr *)stock_malloc(
                        sizeof(shcfrt_pragma_attr));
                    if (node == 0) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHC_MSG_MEMORY_OVERFLOW, 0);
                        abort_listing_line(SHC_STAGE_STATUS_FATAL);
                    }
                    zero_dwords(node, (int)(sizeof(shcfrt_pragma_attr) / 4));
                    node->name =
                        (char *)stock_malloc((unsigned int)(id_tok.len + 1));
                    if (node->name == 0) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             SHC_MSG_MEMORY_OVERFLOW, 0);
                        abort_listing_line(SHC_STAGE_STATUS_FATAL);
                    }
                    node->name_len = (int)(short)id_tok.len;
                    stock_strncpy(node->name, id_tok.text,
                                  (unsigned int)node->name_len);
                    node->name[node->name_len] = '\0';
                    node->attr |= (unsigned char)attr_bit;
                    if (g_pragma_attr_list == 0) {
                        g_pragma_attr_list = node;
                    } else {
                        for (p = g_pragma_attr_list; p->next != 0;
                             p = p->next) {
                        }
                        p->next = node;
                    }
                }
#if !defined(_MSC_VER)
                release_directive_ident(&id_tok);
#endif
                g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                while (id_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &id_tok, 0, 0);
                }
                if (sep_tok.delim_kind == SHCFRT_RPAREN) {
                    closed_flag = 1;
                    break;
                }
            }
        }
#if !defined(_MSC_VER)
        release_directive_ident(&id_tok);
#endif
        if (err_flag == 0 &&
            (closed_flag == 0 || id_tok.tok_class != SHCFRT_NEWLINE)) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_ATTR_SYNTAX,
                                 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_ATTR_SYNTAX, 0);
    }
#if !defined(_MSC_VER)
    release_directive_ident(&sep_tok);
#endif
}

signed char SHC_CDECL parse_pragma_register_name(char *name, int len)
{
#if SHC_RELEASE == 5010
    signed char reg_id;

    for (reg_id = 0; reg_id < 32; reg_id++) {
        if (stock_strncmp(name, g_reg_name_table[reg_id], (unsigned int)len) ==
            0) {
            break;
        }
    }
    if (reg_id < SHCFRT_REG_R8 || reg_id == SHCFRT_REG_R15 ||
        reg_id > SHCFRT_REG_FR15) {
        reg_id = -1;
    } else if ((g_cmn_info->cpu == SHCFRT_CPU_SH3 &&
                        g_cmn_info->fpu_flags == SHCFRT_FPU_SH3E
                    ? 1
                : g_cmn_info->cpu == SHCFRT_CPU_SH4 ? 2
                                                    : 0) == 0) {
        if (reg_id >= SHCFRT_REG_FR0) {
            reg_id = -1;
        }
    } else if (reg_id >= SHCFRT_REG_FR0 &&
               reg_id <
                   (int)(signed char)g_cmn_info->extra_reg + SHCFRT_REG_FR4) {
        reg_id = -1;
    }
    if (reg_id != -1) {
        if ((g_cmn_info->global_reg_mask & (1U << reg_id)) != 0) {
            reg_id = -1;
        } else {
            g_cmn_info->global_reg_mask |= 1U << reg_id;
        }
    }
    return reg_id;
#else
    signed char row;
    signed char i;
    signed char code;
    signed char bit;
#if !SHC_VC6
    unsigned int mask;
    unsigned int used;
#endif

    code = -1;
    for (row = 0; g_reg_name_table[row].reg_code != -1; ++row) {
        if (len == g_reg_name_table[row].name_len) {
            for (i = 0; i < len; ++i) {
                if (name[i] != g_reg_name_table[row].name[i]) {
                    break;
                }
            }
            if (i == len) {
                code = g_reg_name_table[row].reg_code;
                break;
            }
        }
    }
    if (code == -1) {
        return code;
    }

    if (g_cmn_info->cpu == SHCFRT_CPU_SH4) {
        if (code > SHCFRT_REG_DR14) {
            return -1;
        }
        if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_SINGLE) {
            if (code >= SHCFRT_REG_DR0 && code <= SHCFRT_REG_DR14) {
                return -1;
            }
        } else if (g_cmn_info->fpu_precision == SHCFRT_PRECISION_DOUBLE) {
            if (code >= SHCFRT_REG_FR0 && code <= SHCFRT_REG_FR15) {
                return -1;
            }
        }
        // extra_reg counts floating-point argument registers starting at FR4;
        // reserving either half of an even/odd pair disqualifies the DR.
        if (code >= SHCFRT_REG_DR0 &&
            code < SHCFRT_REG_DR4 + (signed char)g_cmn_info->extra_reg) {
            return -1;
        }
        if (code >= SHCFRT_REG_FR0) {
            if (code < SHCFRT_REG_FR4 + (signed char)g_cmn_info->extra_reg) {
                return -1;
            }
        }
        if (code < SHCFRT_REG_R8 || code == SHCFRT_REG_R15) {
            return -1;
        }
#if SHC_RELEASE >= 5031
    } else if ((g_cmn_info->cpu == SHCFRT_CPU_SH2 &&
                (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0) ||
               (g_cmn_info->cpu == SHCFRT_CPU_SH3 &&
                (g_cmn_info->fpu_flags & SHC_FPU_PRESENT) != 0)) {
#else
    } else if (g_cmn_info->cpu == SHCFRT_CPU_SH3 &&
               g_cmn_info->fpu_flags == SHCFRT_FPU_SH3E) {
#endif
        if (code > SHCFRT_REG_FR15) {
            return -1;
        }
        if (code >= SHCFRT_REG_FR0 &&
            code < SHCFRT_REG_FR4 + (signed char)g_cmn_info->extra_reg) {
            return -1;
        }
        if (code < SHCFRT_REG_R8 || code == SHCFRT_REG_R15) {
            return -1;
        }
    } else if (code >= SHCFRT_REG_R15 || code < SHCFRT_REG_R8) {
        return -1;
    }

    if (code >= SHCFRT_REG_DR0 && code <= SHCFRT_REG_DR14) {
        bit = (signed char)(code - (SHCFRT_REG_DR0 - SHCFRT_REG_FR0));
        // Both arms claim the register's bits in global_reg_mask, or give -1
        // for one already taken. VC6 builds the originals of R04 and later
        // only with the mask read in place: from used and mask, it has 430
        // bytes for 428. VC4.1 builds its originals only from used and mask:
        // read in place, R26's and R32's test TEST ESI,EBX where they have
        // TEST EBX,ESI. No count of names tried settles that.
#if SHC_VC6
        if ((g_cmn_info->global_reg_mask & (1U << bit)) != 0 ||
            (g_cmn_info->global_reg_mask & (1U << (bit + 1))) != 0) {
            code = -1;
        } else {
            g_cmn_info->global_reg_mask |= 1U << bit;
            g_cmn_info->global_reg_mask |= 1U << (bit + 1);
        }
    } else {
        if ((g_cmn_info->global_reg_mask & (1U << code)) != 0) {
            code = -1;
        } else {
            g_cmn_info->global_reg_mask |= 1U << code;
        }
    }
#else
        used = g_cmn_info->global_reg_mask;
        if ((g_cmn_info->global_reg_mask & (1U << bit)) != 0 ||
            (used & (1U << (bit + 1))) != 0) {
            return -1;
        }
        g_cmn_info->global_reg_mask |= 1U << bit;
        g_cmn_info->global_reg_mask |= 1U << (bit + 1);
    } else {
        used = g_cmn_info->global_reg_mask;
        mask = 1U << code;
        if ((used & mask) != 0) {
            return -1;
        }
        g_cmn_info->global_reg_mask = used | mask;
    }
#endif
    return code;
#endif
}

void SHC_CDECL parse_pragma_global_register(void)
{
    unsigned char closed_flag;
    short err_flag;
    signed char reg_code;
    shcfrt_token var_tok;
    shcfrt_token reg_tok;
    shcfrt_token sep_tok;
    shcfrt_sym *sym;
    shcfrt_global_register *node;
    shcfrt_global_register *p;
    char *err_name;

    err_flag = 0;
    closed_flag = 0;
    g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    while (sep_tok.tok_class == SHCFRT_SPACE) {
        g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
    }
    if (sep_tok.delim_kind == SHCFRT_LPAREN) {
        g_line_ptr = scan_token(g_line_ptr, &var_tok, 0, 0);
        while (var_tok.tok_class == SHCFRT_SPACE) {
            g_line_ptr = scan_token(g_line_ptr, &var_tok, 0, 0);
        }
        while (var_tok.kind == SHCFRT_NAME ||
               var_tok.kind == SHCFRT_MACRO_NAME) {
            if (err_flag != 0) {
                break;
            }
            sym = (shcfrt_sym *)lookup_sym(var_tok.hash, SHCFRT_FIND_GLOBAL,
                                           var_tok.text, var_tok.len, 1);
            if (find_pragma_greg_sym(var_tok.text, var_tok.len) != 0 ||
                find_pragma_abs16_sym(var_tok.text, var_tok.len) != 0 ||
#if SHC_RELEASE == 5010
                find_pragma_gbr_sym(var_tok.text, var_tok.len) != 0) {
#else
                find_pragma_gbr_sym(var_tok.text, var_tok.len) != 0 ||
#if SHC_RELEASE >= 5101
                find_pragma_align32_sym(var_tok.text, var_tok.len) != 0 ||
#endif
                find_pragma_align8_sym(var_tok.text, var_tok.len) != 0) {
#endif
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_DUPLICATE_PLACEMENT, 0);
                err_flag = 1;
            } else if (sym != 0 &&
                       sym->vtnamec != SHCFRT_NAME_UNDEFINED_FUNCTION &&
                       sym->vtnamec != SHCFRT_NAME_TAG &&
                       (sym->vtnamec != SHCFRT_NAME_OBJECT ||
                        sym->vrmode != VRMODE_EXTERN)) {
                err_name = (char *)stock_malloc(GREG_ERR_BUF_SIZE);
                if (err_name == 0) {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         SHC_MSG_MEMORY_OVERFLOW, 0);
                    abort_listing_line(SHC_STAGE_STATUS_FATAL);
                }
                stock_strncpy(err_name, var_tok.text,
                              (unsigned int)var_tok.len);
                err_name[var_tok.len] = '\0';
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     MSG_BAD_GREG_TARGET, err_name);
                stock_free(err_name);
                err_flag = 1;
            } else if (sym != 0 && sym->vtnamec == SHCFRT_NAME_OBJECT &&
                       (sym->vrflag & (VR_ADDRESS_TAKEN | VR_INITIALIZED)) !=
                           0) {
                emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                     SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                err_flag = 1;
            }
            if (err_flag == 0) {
                g_line_ptr = scan_token(g_line_ptr, &reg_tok, 0, 0);
                while (reg_tok.tok_class == SHCFRT_SPACE) {
                    g_line_ptr = scan_token(g_line_ptr, &reg_tok, 0, 0);
                }
                if (reg_tok.assign_op == 1) {
                    g_line_ptr = scan_token(g_line_ptr, &reg_tok, 0, 0);
                    while (reg_tok.tok_class == SHCFRT_SPACE) {
                        g_line_ptr = scan_token(g_line_ptr, &reg_tok, 0, 0);
                    }
                    if (reg_tok.kind != SHCFRT_NAME &&
                        reg_tok.kind != SHCFRT_MACRO_NAME) {
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             MSG_GREG_SYNTAX, 0);
                        err_flag = 1;
                        continue;
                    }
                    reg_code =
                        parse_pragma_register_name(reg_tok.text, reg_tok.len);
                    if (reg_code == -1) {
                        err_name = (char *)stock_malloc(GREG_ERR_BUF_SIZE);
                        if (err_name == 0) {
                            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                                 SHC_MSG_MEMORY_OVERFLOW, 0);
                            abort_listing_line(SHC_STAGE_STATUS_FATAL);
                        }
                        stock_strncpy(err_name, reg_tok.text,
                                      (unsigned int)reg_tok.len);
                        err_name[reg_tok.len] = '\0';
                        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                             MSG_BAD_GREG_REGISTER, err_name);
                        stock_free(err_name);
                        err_flag = 1;
                    }
                    if (err_flag == 0) {
                        node = (shcfrt_global_register *)stock_malloc(
                            sizeof(shcfrt_global_register));
                        if (node == 0) {
                            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                                 SHC_MSG_MEMORY_OVERFLOW, 0);
                            abort_listing_line(SHC_STAGE_STATUS_FATAL);
                        }
                        zero_dwords(node,
                                    (int)(sizeof(shcfrt_global_register) / 4));
                        node->name = (char *)stock_malloc(
                            (unsigned int)(var_tok.len + 1));
                        if (node->name == 0) {
                            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                                 SHC_MSG_MEMORY_OVERFLOW, 0);
                            abort_listing_line(SHC_STAGE_STATUS_FATAL);
                        }
                        node->name_len = (int)(short)var_tok.len;
                        stock_strncpy(node->name, var_tok.text,
                                      (unsigned int)node->name_len);
                        node->name[node->name_len] = '\0';
                        node->reg_code = reg_code;
                        if (sym != 0 &&
                            validate_global_reg_var(sym, node) == 0) {
                            emit_diag_by_file_id(
                                g_tok_file_id, g_tok_line_no,
                                SHCFRT_MSG_BAD_GLOBAL_REGISTER_TYPE, 0);
                            stock_free(node->name);
                            stock_free(node);
                            err_flag = 1;
                        } else {
                            g_line_ptr = scan_token(g_line_ptr, &sep_tok, 0, 0);
                            while (sep_tok.tok_class == SHCFRT_SPACE) {
                                g_line_ptr =
                                    scan_token(g_line_ptr, &sep_tok, 0, 0);
                            }
                            if (sep_tok.delim_kind != SHCFRT_RPAREN &&
                                sep_tok.delim_kind != SHCFRT_COMMA) {
                                emit_diag_by_file_id(g_tok_file_id,
                                                     g_tok_line_no,
                                                     MSG_GREG_SYNTAX, 0);
                                stock_free(node->name);
                                stock_free(node);
                                err_flag = 1;
                                continue;
                            }
                            g_line_ptr = scan_token(g_line_ptr, &var_tok, 0, 0);
                            while (var_tok.tok_class == SHCFRT_SPACE) {
                                g_line_ptr =
                                    scan_token(g_line_ptr, &var_tok, 0, 0);
                            }
                            if (g_pragma_greg_list == 0) {
                                g_pragma_greg_list = node;
                            } else {
                                for (p = g_pragma_greg_list; p->next != 0;
                                     p = p->next) {
                                }
                                p->next = node;
                            }
                            if (sep_tok.delim_kind == SHCFRT_RPAREN) {
                                closed_flag = 1;
                                break;
                            }
                        }
                    }
                } else {
                    emit_diag_by_file_id(g_tok_file_id, g_tok_line_no,
                                         MSG_GREG_SYNTAX, 0);
                    err_flag = 1;
                }
            }
        }
        if (err_flag == 0 &&
            (closed_flag == 0 || var_tok.tok_class != SHCFRT_NEWLINE)) {
            emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_GREG_SYNTAX,
                                 0);
        }
    } else {
        emit_diag_by_file_id(g_tok_file_id, g_tok_line_no, MSG_GREG_SYNTAX, 0);
    }
}

#define ALIGN_PARSER parse_pragma_align8_list
#define ALIGN_SYMBOLS g_pragma_align8_list
#define ALIGN_FIND find_pragma_align8_sym
#define ALIGN_OTHER find_pragma_align32_sym
#include "pragma_align_list.inc"

#if SHC_RELEASE >= 5101
#define ALIGN_PARSER parse_pragma_align32_list
#define ALIGN_SYMBOLS g_pragma_align32_list
#define ALIGN_FIND find_pragma_align32_sym
#define ALIGN_OTHER find_pragma_align8_sym
#include "pragma_align_list.inc"
#endif
