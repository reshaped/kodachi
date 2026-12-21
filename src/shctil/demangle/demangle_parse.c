// Format a function's argument types: fold each function type among them
// into a saved type, then give the list to demangle_type_list.
#include "shctil_demangle.h"

// The kinds of g_parse_stack's slots. Kind 0 marks any other token, as a
// qualifier or a declarator.
// 'F', which starts a function's arguments.
#define SHCTIL_DM_PARSE_FUNC 1
// '_', which ends them.
#define SHCTIL_DM_PARSE_ARGS_END 2
// The last token of a type, as "i", "3Foo" or "T1". It ends an argument,
// so a function type that follows it starts in the next slot.
#define SHCTIL_DM_PARSE_TYPE 3

// VC6, R04 to R13, builds the original demangle_function_args only with
// push_parse_token defined above it in the same file. The cases for a
// qualifier and a pointer then jump to another case's call. With the
// definition anywhere else, VC6 gives each of them a call of its own. That
// makes the function 48 bytes longer. So push_parse_token stands here, apart
// from its twin push_fmt_token.
void SHC_CDECL push_parse_token(const char *src, short *top_ptr)
{
    int off;

    off = append_parse_str_buf(src);
    g_parse_stack[*top_ptr].text = &g_parse_str_buf[off];
    (*top_ptr)++;
}

short SHC_CDECL demangle_function_args(SHCTIL_DM_MANGLED *src, int buf_id)
{
    // VC4.1 builds R28's original only with pos declared last, and each other
    // VC4.1 release's only with it first. R28 holds src in ECX for the loop's
    // first test, and tok_len in EAX where it adds it to pos. The others swap
    // the two. VC6 takes either.
#if !(SHC_VC4 && SHC_RELEASE == 5028)
    int pos;
#endif
    // sprintf writes "$$" and g_saved_type_count here. While the count is
    // below 1000, that is SHCTIL_DM_SAVED_TAG_LEN + 1 bytes, the NUL
    // included. A larger count, long past g_saved_types'
    // SHCTIL_DM_SLOT_COUNT slots, writes more. The larger size reproduces
    // the original's stack frame.
    char tag_buf[12];
    int tok_len;
    int i;
    short top;
    short saved_top;
    short fold_next;
    short j;
    short kind;
    short rc;
    int off;
    shctil_demangle_pool3_block *cur;
    shctil_demangle_pool3_block *next;
#if SHC_VC4 && SHC_RELEASE == 5028
    int pos;
#endif

    top = 0;
    fold_next = 0;
    g_parse_str_pos = 0;
    g_tag_str_pos = 0;
    g_saved_type_count = 0;
    g_pool3_head = 0;
    g_pool3_cur = 0;
    g_pool3_used = 0;
    SHCTIL_DM_TRY(ensure_demangle_buf(SHCTIL_DM_BUF_FUNC_PART));
    g_dm_tok_buf[0] = '\0';
    for (i = 0; i < SHCTIL_DM_SLOT_COUNT; i++) {
        g_parse_stack[i].kind = 0;
    }
    for (i = 0; i < SHCTIL_DM_SLOT_COUNT; i++) {
        g_saved_types[i].kind = 0;
    }
    pos = 0;
    while (src[pos] != '\0') {
        kind = lookup_type_code_kind(&src[pos]);
        // VC6, R04 to R13, lays out the cases' code in the order they are
        // written. The original has BACKREF's before ARRAY's, and SAVED's
        // last, where it falls into the loop's test. So the cases keep that
        // order, not their codes'. VC4.1 takes either.
        switch (kind) {
        case SHCTIL_DM_CODE_QUALIFIER:
            g_dm_tok_buf[0] = src[pos];
            g_dm_tok_buf[1] = '\0';
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos++;
            break;
        case SHCTIL_DM_CODE_BUILTIN:
            // 'm' and a length-prefixed name are an enum, as "m3Foo".
            if (src[pos] == 'm') {
                if (scan_length_prefixed_ident(
                        (const unsigned char *)&src[pos + 1], &g_dm_tok_buf[1],
                        &tok_len) != 0) {
                    return -1;
                }
                g_dm_tok_buf[0] = 'm';
                g_parse_stack[top].kind = SHCTIL_DM_PARSE_TYPE;
                push_parse_token(g_dm_tok_buf, &top);
                pos += tok_len + 1;
            } else {
                g_dm_tok_buf[0] = src[pos];
                g_dm_tok_buf[1] = '\0';
                g_parse_stack[top].kind = SHCTIL_DM_PARSE_TYPE;
                push_parse_token(g_dm_tok_buf, &top);
                pos++;
            }
            g_dm_tok_buf[0] = '\0';
            // A builtin or enum after a '_' ends a function type's return
            // type, and so the function type. The return type is formatted,
            // then the declarators, 'F' and arguments before the '_': "void"
            // and "(*)(int" for "PFi_v". Each is a call of demangle_type_list,
            // which starts g_arg_types again: a 'T' among a function type's
            // arguments counts from the first of them. The two texts and a
            // ")" are joined and saved in g_saved_types. The saved type's
            // "$$nnn" takes the function type's place on g_parse_stack.
            if (fold_next == 1) {
                if (g_pool3_head == 0) {
                    g_pool3_head = (shctil_demangle_pool3_block *)stock_malloc(
                        (int)sizeof(shctil_demangle_pool3_block));
#if SHCTIL_DM_CHECK_ALLOC
                    if (g_pool3_head == 0) {
                        // The original includes cleanup for pool 3 here,
                        // though g_pool3_head is null.
                        while (g_pool3_head != 0) {
                            g_pool3_cur = g_pool3_head->next;
                            stock_free(g_pool3_head);
                            g_pool3_head = g_pool3_cur;
                        }
                        return SHCTIL_DM_NO_MEMORY;
                    }
#endif
                    g_pool3_cur = g_pool3_head;
                    g_pool3_head->next = 0;
                }
                fold_next = 0;
                saved_top = top;
                while (top != 0) {
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_FUNC) {
                        top--;
                        break;
                    }
                    top--;
                }
                while (top != 0) {
                    // VC6, R04 to R13, builds the original only with these two
                    // tests apart. Joined by ||, they make VC6 store top once
                    // more on the way out of the loop. VC4.1 takes either.
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_TYPE) {
                        top++;
                        break;
                    }
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_FUNC) {
                        top++;
                        break;
                    }
                    top--;
                }
                if (top == 0) {
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_FUNC ||
                        g_parse_stack[top].kind == SHCTIL_DM_PARSE_TYPE) {
                        top++;
                    }
                }
                for (j = saved_top;
                     g_parse_stack[j].kind != SHCTIL_DM_PARSE_ARGS_END; j--) {
                }
                j++;
                g_dm_expr_buf[0] = '\0';
                for (; j < saved_top; j++) {
                    strcat(g_dm_expr_buf, g_parse_stack[j].text);
                    g_parse_stack[j].kind = 0;
                }
                if (demangle_type_list(g_dm_expr_buf,
                                       SHCTIL_DM_BUF_FUNC_PART) != 0) {
                    return -1;
                }
                if (g_dm_func_part_buf.len > SHCTIL_DM_FUNC_PART_MAX) {
                    return -1;
                }
                strcpy(g_dm_tok_buf, g_dm_func_part_buf.data);
                g_dm_expr_buf[0] = '\0';
                for (i = 0;
                     g_parse_stack[i + top].kind != SHCTIL_DM_PARSE_ARGS_END;
                     i++) {
                    strcat(g_dm_expr_buf, g_parse_stack[i + top].text);
                    g_parse_stack[i + top].kind = 0;
                }
                g_parse_stack[i + top].kind = 0;
                if (demangle_type_list(g_dm_expr_buf,
                                       SHCTIL_DM_BUF_FUNC_PART) != 0) {
                    return -1;
                }
                if (g_dm_func_part_buf.len > SHCTIL_DM_FUNC_PART_MAX) {
                    return -1;
                }
                strcat(g_dm_tok_buf, g_dm_func_part_buf.data);
                strcat(g_dm_tok_buf, g_str_rparen);
                g_saved_types[g_saved_type_count].text =
                    intern_pool3_string(g_dm_tok_buf);
#if SHCTIL_DM_CHECK_ALLOC
                if (g_saved_types[g_saved_type_count].text == 0) {
                    return SHCTIL_DM_NO_MEMORY;
                }
#endif
                g_saved_types[g_saved_type_count].kind = SHCTIL_DM_SLOT_FILLED;
                stock_sprintf(tag_buf, g_str_saved_fmt, g_saved_type_count);
                tag_buf[SHCTIL_DM_SAVED_TAG_LEN] = '\0';
                off = append_tag_str_buf(tag_buf);
                g_saved_type_count++;
                g_parse_stack[top].text = &g_tag_str_buf[off];
                g_parse_stack[top].kind = SHCTIL_DM_PARSE_TYPE;
                top++;
            }
            break;
        case SHCTIL_DM_CODE_POINTER:
            g_dm_tok_buf[0] = src[pos];
            g_dm_tok_buf[1] = '\0';
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos++;
            break;
        case SHCTIL_DM_CODE_FUNCTION:
            g_dm_tok_buf[0] = src[pos];
            g_dm_tok_buf[1] = '\0';
            g_parse_stack[top].kind = SHCTIL_DM_PARSE_FUNC;
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos++;
            break;
        case SHCTIL_DM_CODE_NAME:
        case SHCTIL_DM_CODE_QUALIFIED_NAME:
            if (kind == SHCTIL_DM_CODE_NAME) {
                rc = scan_length_prefixed_ident(
                    (const unsigned char *)&src[pos], g_dm_tok_buf, &tok_len);
            } else {
                rc = scan_qualified_name_raw((const unsigned char *)&src[pos],
                                             g_dm_tok_buf, &tok_len);
            }
            if (rc != 0) {
                return -1;
            }
            g_parse_stack[top].kind = SHCTIL_DM_PARSE_TYPE;
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos += tok_len;
            // A name after a '_' ends a function type, as a builtin does. The
            // original has the builtin case's block again. With a jump to that
            // block instead, VC4.1 makes the function 944 bytes shorter in R26
            // and R28. VC4.1 makes it 844 bytes shorter from R31 to R03. VC6
            // makes it 424 bytes shorter from R04 to R13.
            if (fold_next == 1) {
                if (g_pool3_head == 0) {
                    g_pool3_head = (shctil_demangle_pool3_block *)stock_malloc(
                        (int)sizeof(shctil_demangle_pool3_block));
#if SHCTIL_DM_CHECK_ALLOC
                    if (g_pool3_head == 0) {
                        // The original includes cleanup for pool 3 here,
                        // though g_pool3_head is null.
                        while (g_pool3_head != 0) {
                            g_pool3_cur = g_pool3_head->next;
                            stock_free(g_pool3_head);
                            g_pool3_head = g_pool3_cur;
                        }
                        return SHCTIL_DM_NO_MEMORY;
                    }
#endif
                    g_pool3_cur = g_pool3_head;
                    g_pool3_head->next = 0;
                }
                fold_next = 0;
                saved_top = top;
                while (top != 0) {
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_FUNC) {
                        top--;
                        break;
                    }
                    top--;
                }
                while (top != 0) {
                    // As in the builtin case, VC6 builds the original only
                    // with these two tests apart.
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_TYPE) {
                        top++;
                        break;
                    }
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_FUNC) {
                        top++;
                        break;
                    }
                    top--;
                }
                if (top == 0) {
                    if (g_parse_stack[top].kind == SHCTIL_DM_PARSE_FUNC ||
                        g_parse_stack[top].kind == SHCTIL_DM_PARSE_TYPE) {
                        top++;
                    }
                }
                for (j = saved_top;
                     g_parse_stack[j].kind != SHCTIL_DM_PARSE_ARGS_END; j--) {
                }
                j++;
                g_dm_expr_buf[0] = '\0';
                for (; j < saved_top; j++) {
                    strcat(g_dm_expr_buf, g_parse_stack[j].text);
                    g_parse_stack[j].kind = 0;
                }
                if (demangle_type_list(g_dm_expr_buf,
                                       SHCTIL_DM_BUF_FUNC_PART) != 0) {
                    return -1;
                }
                if (g_dm_func_part_buf.len > SHCTIL_DM_FUNC_PART_MAX) {
                    return -1;
                }
                strcpy(g_dm_tok_buf, g_dm_func_part_buf.data);
                g_dm_expr_buf[0] = '\0';
                for (i = 0;
                     g_parse_stack[i + top].kind != SHCTIL_DM_PARSE_ARGS_END;
                     i++) {
                    strcat(g_dm_expr_buf, g_parse_stack[i + top].text);
                    g_parse_stack[i + top].kind = 0;
                }
                g_parse_stack[i + top].kind = 0;
                if (demangle_type_list(g_dm_expr_buf,
                                       SHCTIL_DM_BUF_FUNC_PART) != 0) {
                    return -1;
                }
                if (g_dm_func_part_buf.len > SHCTIL_DM_FUNC_PART_MAX) {
                    return -1;
                }
                strcat(g_dm_tok_buf, g_dm_func_part_buf.data);
                strcat(g_dm_tok_buf, g_str_rparen);
                g_saved_types[g_saved_type_count].text =
                    intern_pool3_string(g_dm_tok_buf);
#if SHCTIL_DM_CHECK_ALLOC
                if (g_saved_types[g_saved_type_count].text == 0) {
                    return SHCTIL_DM_NO_MEMORY;
                }
#endif
                g_saved_types[g_saved_type_count].kind = SHCTIL_DM_SLOT_FILLED;
                stock_sprintf(tag_buf, g_str_saved_fmt, g_saved_type_count);
                tag_buf[SHCTIL_DM_SAVED_TAG_LEN] = '\0';
                off = append_tag_str_buf(tag_buf);
                g_saved_type_count++;
                g_parse_stack[top].text = &g_tag_str_buf[off];
                g_parse_stack[top].kind = SHCTIL_DM_PARSE_TYPE;
                top++;
            }
            break;
        case SHCTIL_DM_CODE_BACKREF:
            if (scan_backref_token((const unsigned char *)&src[pos],
                                   g_dm_tok_buf, &tok_len) != 0) {
                return -1;
            }
            g_parse_stack[top].kind = SHCTIL_DM_PARSE_TYPE;
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos += tok_len;
            break;
        case SHCTIL_DM_CODE_ARRAY:
            if (scan_array_dim_raw(&src[pos], g_dm_tok_buf, &tok_len) != 0) {
                return -1;
            }
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos += tok_len;
            break;
        case SHCTIL_DM_CODE_MEMBER_POINTER:
            if (scan_member_ptr_raw((const unsigned char *)&src[pos],
                                    g_dm_tok_buf, &tok_len) != 0) {
                return -1;
            }
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos += tok_len;
            break;
        case SHCTIL_DM_CODE_ARGS_END:
#if SHC_RELEASE >= 5031
            // From R31 on, a '_' followed by one or more digits and nothing
            // else ends the list. src is cut there, so "i_42" reads as "i".
            if (demangle_is_decimal((const unsigned char *)&src[pos + 1])) {
                src[pos] = '\0';
                break;
            }
#endif
            g_dm_tok_buf[0] = src[pos];
            g_dm_tok_buf[1] = '\0';
            g_parse_stack[top].kind = SHCTIL_DM_PARSE_ARGS_END;
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos++;
            fold_next = 1;
            break;
        case SHCTIL_DM_CODE_SAVED:
            // This copies src's first bytes, not those at pos, and adds no
            // NUL. No mangled name holds a '$'.
            for (i = 0; i < SHCTIL_DM_SAVED_TAG_LEN; i++) {
                g_dm_tok_buf[i] = src[i];
            }
            push_parse_token(g_dm_tok_buf, &top);
            g_dm_tok_buf[0] = '\0';
            pos += i;
            break;
        default:
            return -1;
        }
    }
    g_dm_expr_buf[0] = '\0';
    for (i = 0; i < top; i++) {
        strcat(g_dm_expr_buf, g_parse_stack[i].text);
    }
    rc = demangle_type_list(g_dm_expr_buf, buf_id);
    next = g_pool3_head;
    while (next != 0) {
        cur = next;
        next = next->next;
        stock_free(cur);
    }
    return rc;
}
