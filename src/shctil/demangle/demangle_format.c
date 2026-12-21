// Write a list of mangled types in C++.
#include "shctil_demangle.h"

// The length of g_str_enum_sp, "enum ".
#define SHCTIL_DM_ENUM_SP_LEN 5

short SHC_CDECL demangle_type_list(const char *src, int buf_id)
{
    int tok_len;
    short rc;
    short top;
    int pos;
    int i;
    short kind;
    short next_kind;
    short idx;

    top = 0;
    g_arg_type_count = 0;
    g_dm_fmt_tok[0] = '\0';
    g_dm_fmt_out[0] = '\0';
    g_pool1_head = 0;
    g_pool1_cur = 0;
    g_pool2_head = 0;
    g_pool2_cur = 0;
    reset_demangle_buf(buf_id);
    for (i = 0; i < SHCTIL_DM_SLOT_COUNT; i++) {
        g_fmt_stack[i].kind = 0;
    }
    for (i = 0; i < SHCTIL_DM_SLOT_COUNT; i++) {
        g_arg_types[i].kind = 0;
    }
    pos = 0;
    init_demangle_pools();
    while (src[pos] != '\0') {
        kind = lookup_type_code_kind(&src[pos]);
        // VC6, R04 to R13, lays out the cases' code in the order they are
        // written. The original has BACKREF's before ARRAY's, so the cases
        // keep that order, not their codes'. VC4.1 takes either.
        switch (kind) {
        case SHCTIL_DM_CODE_QUALIFIER:
            // The original tests this lookup and the four like it. The failure
            // paths return rc, which may be unset. Each table holds every code
            // of its kind, so none of the five lookups can fail.
            idx = lookup_qualifier_index(&src[pos]);
            if (idx == -1) {
                return rc;
            }
            strcat(g_dm_fmt_tok, g_dm_qual_table[idx].text);
            next_kind = lookup_type_code_kind(&src[pos + 1]);
            // The original has NAME's code before POINTER's, and QUALIFIER's
            // last. VC6, R04 to R13, builds it only with the cases in that
            // order. VC4.1 takes either.
            switch (next_kind) {
            case SHCTIL_DM_CODE_BUILTIN:
                strcat(g_dm_fmt_tok, g_str_space_dm);
                if (src[pos + 1] == 'm') {
                    rc = extract_length_prefixed_ident(
                        (const unsigned char *)&src[pos + 2], g_dm_fmt_out,
                        &tok_len);
                    if (rc != 0) {
                        return rc;
                    }
                    strcat(g_dm_fmt_tok, g_str_enum_sp);
                    strcat(g_dm_fmt_tok, g_dm_fmt_out);
                } else {
                    idx = lookup_builtin_type_index(&src[pos + 1]);
                    if (idx == -1) {
                        return rc;
                    }
                    strcat(g_dm_fmt_tok, g_dm_builtin_table[idx].text);
                }
                g_fmt_stack[top].kind = SHCTIL_DM_FMT_BASE_TYPE;
                push_fmt_token(g_dm_fmt_tok, &top);
                g_dm_fmt_tok[0] = '\0';
                g_dm_fmt_out[0] = '\0';
                if (src[pos + 1] == 'm') {
                    pos += tok_len + 2;
                } else {
                    pos += 2;
                }
                g_dm_fmt_out[0] = '\0';
                flush_fmt_stack(&top, g_dm_fmt_out);
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
                record_arg_type(g_dm_fmt_out);
                g_dm_fmt_out[0] = '\0';
                if (src[pos] != '\0') {
                    SHCTIL_DM_TRY(append_demangle_buf(g_str_comma, buf_id));
                }
                break;
            case SHCTIL_DM_CODE_NAME:
            case SHCTIL_DM_CODE_QUALIFIED_NAME:
                strcat(g_dm_fmt_tok, g_str_space_dm);
                if (next_kind == SHCTIL_DM_CODE_NAME) {
                    rc = extract_length_prefixed_ident(
                        (const unsigned char *)&src[pos + 1], g_dm_fmt_out,
                        &tok_len);
                } else {
                    rc = format_qualified_name(
                        (const unsigned char *)&src[pos + 1], g_dm_fmt_out,
                        &tok_len);
                }
                if (rc != 0) {
                    return rc;
                }
                strcat(g_dm_fmt_tok, g_dm_fmt_out);
                g_fmt_stack[top].kind = SHCTIL_DM_FMT_BASE_TYPE;
                push_fmt_token(g_dm_fmt_tok, &top);
                g_dm_fmt_tok[0] = '\0';
                pos += tok_len + 1;
                g_dm_fmt_out[0] = '\0';
                flush_fmt_stack(&top, g_dm_fmt_out);
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
                record_arg_type(g_dm_fmt_out);
                g_dm_fmt_out[0] = '\0';
                if (src[pos] != '\0') {
                    SHCTIL_DM_TRY(append_demangle_buf(g_str_comma, buf_id));
                }
                break;
            case SHCTIL_DM_CODE_POINTER:
            case SHCTIL_DM_CODE_MEMBER_POINTER:
                push_fmt_token(g_dm_fmt_tok, &top);
                g_dm_fmt_tok[0] = '\0';
                pos++;
                break;
            case SHCTIL_DM_CODE_QUALIFIER:
                strcat(g_dm_fmt_tok, g_str_space_dm);
                pos++;
                break;
            default:
                return -1;
            }
            break;
        case SHCTIL_DM_CODE_BUILTIN:
            if (src[pos] == 'm') {
                strcat(g_dm_fmt_tok, g_str_enum_sp);
                rc = extract_length_prefixed_ident(
                    (const unsigned char *)&src[pos + 1],
                    &g_dm_fmt_tok[SHCTIL_DM_ENUM_SP_LEN], &tok_len);
                if (rc != 0) {
                    return rc;
                }
            } else {
                idx = lookup_builtin_type_index(&src[pos]);
                if (idx == -1) {
                    return rc;
                }
                strcat(g_dm_fmt_tok, g_dm_builtin_table[idx].text);
            }
            g_fmt_stack[top].kind = SHCTIL_DM_FMT_BASE_TYPE;
            push_fmt_token(g_dm_fmt_tok, &top);
            g_dm_fmt_tok[0] = '\0';
            if (src[pos] == 'm') {
                pos += tok_len + 1;
            } else {
                pos++;
            }
            g_dm_fmt_out[0] = '\0';
            flush_fmt_stack(&top, g_dm_fmt_out);
            SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
            record_arg_type(g_dm_fmt_out);
            g_dm_fmt_out[0] = '\0';
            if (src[pos] != '\0') {
                SHCTIL_DM_TRY(append_demangle_buf(g_str_comma, buf_id));
            }
            break;
        case SHCTIL_DM_CODE_POINTER:
            idx = lookup_declarator_index(&src[pos]);
            if (idx == -1) {
                return rc;
            }
            strcat(g_dm_fmt_tok, g_dm_decl_table[idx].text);
            push_fmt_token(g_dm_fmt_tok, &top);
            g_dm_fmt_tok[0] = '\0';
            pos++;
            break;
        case SHCTIL_DM_CODE_FUNCTION:
            SHCTIL_DM_TRY(append_demangle_buf(g_str_lparen, buf_id));
            idx = lookup_declarator_index(&src[pos]);
            if (idx == -1) {
                return rc;
            }
            strcat(g_dm_fmt_tok, g_dm_decl_table[idx].text);
            if (top != 0) {
                g_dm_fmt_out[0] = '\0';
                flush_fmt_stack(&top, g_dm_fmt_out);
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
                g_dm_fmt_out[0] = '\0';
                SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_tok, buf_id));
                g_dm_fmt_tok[0] = '\0';
                pos++;
            } else {
                return -1;
            }
            break;
        case SHCTIL_DM_CODE_NAME:
        case SHCTIL_DM_CODE_QUALIFIED_NAME:
            if (kind == SHCTIL_DM_CODE_NAME) {
                rc = extract_length_prefixed_ident(
                    (const unsigned char *)&src[pos], g_dm_fmt_tok, &tok_len);
            } else {
                rc = format_qualified_name((const unsigned char *)&src[pos],
                                           g_dm_fmt_tok, &tok_len);
            }
            if (rc != 0) {
                return rc;
            }
            g_fmt_stack[top].kind = SHCTIL_DM_FMT_BASE_TYPE;
            push_fmt_token(g_dm_fmt_tok, &top);
            g_dm_fmt_tok[0] = '\0';
            pos += tok_len;
            g_dm_fmt_out[0] = '\0';
            flush_fmt_stack(&top, g_dm_fmt_out);
            SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
            record_arg_type(g_dm_fmt_out);
            g_dm_fmt_out[0] = '\0';
            if (src[pos] != '\0') {
                SHCTIL_DM_TRY(append_demangle_buf(g_str_comma, buf_id));
            }
            break;
        case SHCTIL_DM_CODE_BACKREF:
            rc = resolve_arg_backref((const unsigned char *)&src[pos],
                                     g_dm_fmt_tok, &tok_len);
            if (rc != 0) {
                return rc;
            }
            push_fmt_token(g_dm_fmt_tok, &top);
            g_dm_fmt_tok[0] = '\0';
            pos += tok_len;
            g_dm_fmt_out[0] = '\0';
            flush_fmt_stack(&top, g_dm_fmt_out);
            SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
            // From R31 on, a back-reference is an argument too, which a later
            // back-reference can name.
#if SHC_RELEASE >= 5031
            record_arg_type(g_dm_fmt_out);
#endif
            g_dm_fmt_out[0] = '\0';
            if (src[pos] != '\0') {
                SHCTIL_DM_TRY(append_demangle_buf(g_str_comma, buf_id));
            }
            break;
        case SHCTIL_DM_CODE_ARRAY:
            rc = format_array_dims(&src[pos], g_dm_fmt_tok, &tok_len);
            if (rc != 0) {
                return rc;
            }
            if (top != 0) {
                strcpy(g_dm_arr_buf, g_str_lparen);
                flush_fmt_stack(&top, g_dm_arr_buf);
                strcat(g_dm_arr_buf, g_str_rparen);
                push_fmt_token(g_dm_fmt_tok, &top);
                push_fmt_token(g_dm_arr_buf, &top);
            } else {
                push_fmt_token(g_dm_fmt_tok, &top);
            }
            g_dm_fmt_tok[0] = '\0';
            g_dm_arr_buf[0] = '\0';
            pos += tok_len;
            break;
        case SHCTIL_DM_CODE_MEMBER_POINTER:
            rc = format_member_ptr_scope((const unsigned char *)&src[pos],
                                         g_dm_fmt_tok, &tok_len);
            if (rc != 0) {
                return rc;
            }
            g_fmt_stack[top].kind = SHCTIL_DM_FMT_MEMBER_SCOPE;
            push_fmt_token(g_dm_fmt_tok, &top);
            g_dm_fmt_tok[0] = '\0';
            pos += tok_len;
            break;
        case SHCTIL_DM_CODE_SAVED:
            rc = resolve_saved_type(&src[pos], g_dm_fmt_tok, &tok_len);
            if (rc != 0) {
                return rc;
            }
            push_fmt_token(g_dm_fmt_tok, &top);
            g_dm_fmt_tok[0] = '\0';
            pos += tok_len;
            g_dm_fmt_out[0] = '\0';
            flush_fmt_stack(&top, g_dm_fmt_out);
            SHCTIL_DM_TRY(append_demangle_buf(g_dm_fmt_out, buf_id));
            record_arg_type(g_dm_fmt_out);
            g_dm_fmt_out[0] = '\0';
            if (src[pos] != '\0') {
                SHCTIL_DM_TRY(append_demangle_buf(g_str_comma, buf_id));
            }
            break;
        default:
            return -1;
        }
    }
    free_demangle_pools();
    return 0;
}
