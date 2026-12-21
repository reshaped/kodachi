// Keep the demangler's string pools, buffers and token stacks, and read a
// member pointer's class.
#include "shcasm_demangle.h"

short SHC_CDECL scan_member_ptr_raw(const unsigned char *src, char *dst,
                                    int *consumed_out)
{
    char class_raw[SHCASM_DM_NAME_SIZE];
    int class_len;
    short rc;

    if (src[1] == 'Q') {
        rc = scan_qualified_name_raw(src + 1, class_raw, &class_len);
    } else {
        rc = scan_length_prefixed_ident(src + 1, class_raw, &class_len);
    }
    if (rc == 0) {
        strcpy(dst + 1, class_raw);
        dst[0] = (char)src[0];
        *consumed_out = class_len + 1;
        return 0;
    }
    return -1;
}

int SHC_CDECL append_tag_str_buf(const char *src)
{
    int i;
    int start;

    for (i = 0; src[i] != '\0'; i++) {
        g_tag_str_buf[g_tag_str_pos + i] = src[i];
    }
    g_tag_str_buf[g_tag_str_pos + i] = '\0';
    start = g_tag_str_pos;
    g_tag_str_pos += i + 1;
    return start;
}

int SHC_CDECL append_parse_str_buf(const char *src)
{
    int start;
    int i;

    for (i = 0; src[i] != '\0'; i++) {
        g_parse_str_buf[g_parse_str_pos + i] = src[i];
    }
    g_parse_str_buf[g_parse_str_pos + i] = '\0';
    start = g_parse_str_pos;
    g_parse_str_pos += i + 1;
    return start;
}

char *SHC_CDECL intern_pool1_string(const char *src)
{
    int len;
    char *dst;
    shcasm_demangle_pool_block *cur;
    shcasm_demangle_pool_block *block;

    len = (int)strlen(src) + 1;
    cur = g_pool1_cur;
    if (cur->used + len > SHCASM_DM_POOL_BLOCK_SIZE) {
        block = (shcasm_demangle_pool_block *)stock_malloc(
            (int)sizeof(shcasm_demangle_pool_block));
#if SHCASM_DM_CHECK_ALLOC
        if (block == 0) {
            free_demangle_pools();
            return 0;
        }
#endif
        block->next = 0;
        block->used = 0;
        cur->next = block;
        g_pool1_cur = block;
    }
    cur = g_pool1_cur;
    // VC4.1 builds R28's original only with the address summed as an integer,
    // and each other VC4.1 release's only with it indexed. With cur in EBP and
    // cur->used in EAX, R28 computes it as [EBP+EAX+8], and the others as
    // [EAX+EBP+8].
#if SHC_VC4 && SHC_RELEASE == 5028
    dst = (char *)((unsigned int)cur->data + cur->used);
#else
    dst = &cur->data[cur->used];
#endif
    strcpy(dst, src);
    cur->used += len;
    return dst;
}

char *SHC_CDECL intern_pool3_string(const char *src)
{
    int len;
    // VC4.1, R26 to R03, builds the original only with the copy's offset in
    // pos. With the address taken from strcpy, it reads g_pool3_used and
    // g_pool3_cur again after the copy, where the original keeps the offset in
    // EDX. Declared unsigned, pos makes R26 and R28 compute the result as
    // [EDX+EAX+4], not [EAX+EDX+4]. R32, R01 and R03 build either. VC6, R04 to
    // R13, builds the original only with the address taken from strcpy. With
    // pos, it reads both globals again after the copy, where the original
    // reuses the address it copied to.
#if SHC_VC4
    int pos;
#else
    char *dst;
#endif
    shcasm_demangle_pool3_block *block;

    len = (int)strlen(src) + 1;
    if (g_pool3_used + len > SHCASM_DM_POOL_BLOCK_SIZE) {
        block = (shcasm_demangle_pool3_block *)stock_malloc(
            (int)sizeof(shcasm_demangle_pool3_block));
#if SHCASM_DM_CHECK_ALLOC
        if (block == 0) {
            while (g_pool3_head != 0) {
                g_pool3_cur = g_pool3_head->next;
                stock_free(g_pool3_head);
                g_pool3_head = g_pool3_cur;
            }
            return 0;
        }
#endif
        g_pool3_cur->next = block;
        block->next = 0;
        g_pool3_cur = block;
        g_pool3_used = 0;
    }
#if SHC_VC4
    pos = g_pool3_used;
    strcpy(&g_pool3_cur->data[pos], src);
    g_pool3_used += len;
    return &g_pool3_cur->data[pos];
#else
    dst = strcpy(&g_pool3_cur->data[g_pool3_used], src);
    g_pool3_used += len;
    return dst;
#endif
}

char *SHC_CDECL intern_pool2_string(const char *src)
{
    int len;
    char *dst;
    shcasm_demangle_pool_block *cur;
    shcasm_demangle_pool_block *block;

    len = (int)strlen(src) + 1;
    cur = g_pool2_cur;
    if (cur->used + len > SHCASM_DM_POOL_BLOCK_SIZE) {
        block = (shcasm_demangle_pool_block *)stock_malloc(
            (int)sizeof(shcasm_demangle_pool_block));
#if SHCASM_DM_CHECK_ALLOC
        if (block == 0) {
            free_demangle_pools();
            return 0;
        }
#endif
        block->next = 0;
        block->used = 0;
        cur->next = block;
        g_pool2_cur = block;
    }
    cur = g_pool2_cur;
    // VC4.1 builds R26's original only with the address indexed, and each later
    // VC4.1 release's only with it summed as an integer. With cur in EBP and
    // cur->used in EAX, R26 computes it as [EAX+EBP+8], and the others as
    // [EBP+EAX+8].
#if SHC_VC4 && SHC_RELEASE >= 5028
    dst = (char *)((unsigned int)cur->data + cur->used);
#else
    dst = &cur->data[cur->used];
#endif
    strcpy(dst, src);
    cur->used += len;
    return dst;
}

void SHC_CDECL push_fmt_token(const char *src, short *top_ptr)
{
    g_fmt_stack[*top_ptr].text = intern_pool1_string(src);
    (*top_ptr)++;
}

void SHC_CDECL flush_fmt_stack(short *top_ptr, char *out_buf)
{
    short i;
#if SHC_RELEASE >= 5031
    short top;
    short space_at;

    space_at = -1;
    top = *top_ptr;
    if (top - 2 >= 0 && g_fmt_stack[top - 1].kind == SHCASM_DM_FMT_BASE_TYPE) {
        for (i = top - 1; i > 0; i--) {
            if (g_fmt_stack[i - 1].kind == SHCASM_DM_FMT_MEMBER_SCOPE) {
                space_at = i;
                break;
            }
        }
        if (space_at != -1) {
            i = *top_ptr;
            while (space_at != i) {
                g_fmt_stack[i].text = g_fmt_stack[i - 1].text;
                i--;
            }
            g_fmt_stack[i].text = g_str_space_dm;
            (*top_ptr)++;
        }
    }
#else

    if (*top_ptr - 2 >= 0 &&
        g_fmt_stack[*top_ptr - 1].kind == SHCASM_DM_FMT_BASE_TYPE &&
        g_fmt_stack[*top_ptr - 2].kind == SHCASM_DM_FMT_MEMBER_SCOPE) {
        g_fmt_stack[*top_ptr].text = g_fmt_stack[*top_ptr - 1].text;
        g_fmt_stack[*top_ptr - 1].text = g_str_space_dm;
        (*top_ptr)++;
    }
#endif
    for (i = *top_ptr; i > 0; i--) {
        strcat(out_buf, g_fmt_stack[i - 1].text);
        g_fmt_stack[i].kind = 0;
    }
    *top_ptr = 0;
}

void SHC_CDECL init_demangler(void)
{
    g_dm_name_buf.data = 0;
    g_dm_name_buf.cap = SHCASM_DM_BUF_FIRST_CAP;
    g_dm_name_buf.len = 0;
    g_dm_types_buf.data = 0;
    g_dm_types_buf.cap = SHCASM_DM_BUF_FIRST_CAP;
    g_dm_types_buf.len = 0;
    g_dm_func_part_buf.data = 0;
    g_dm_func_part_buf.cap = SHCASM_DM_BUF_FIRST_CAP;
    g_dm_func_part_buf.len = 0;
}

void SHC_CDECL cleanup_demangler(void)
{
    // VC4.1 builds R26's and R28's original only through data, and each later
    // VC4.1 release's only without it. Through data, it loads each pointer into
    // EAX and tests the register. Without data, it compares each pointer with 0
    // in memory before it loads it. VC6 takes either.
#if SHC_VC4 && SHC_RELEASE < 5031
    char *data;

    data = g_dm_name_buf.data;
    if (data != 0) {
        stock_free(data);
    }
    data = g_dm_types_buf.data;
    if (data != 0) {
        stock_free(data);
    }
    data = g_dm_func_part_buf.data;
    if (data != 0) {
        stock_free(data);
    }
#else
    if (g_dm_name_buf.data != 0) {
        stock_free(g_dm_name_buf.data);
    }
    if (g_dm_types_buf.data != 0) {
        stock_free(g_dm_types_buf.data);
    }
    if (g_dm_func_part_buf.data != 0) {
        stock_free(g_dm_func_part_buf.data);
    }
#endif
}

SHCASM_DM_ALLOC_RESULT SHC_CDECL append_demangle_buf(const char *src,
                                                     int buf_id)
{
    shcasm_demangle_buf *buf;
    int add_len;
    int grown;
    char *new_data;

    if (buf_id == SHCASM_DM_BUF_NAME) {
        buf = &g_dm_name_buf;
    } else if (buf_id == SHCASM_DM_BUF_TYPES) {
        buf = &g_dm_types_buf;
    } else {
        buf = &g_dm_func_part_buf;
    }
    add_len = (int)strlen(src);
    grown = 0;
    while (buf->len + add_len + 1 > buf->cap) {
        buf->cap += buf->cap;
        grown++;
    }
    if (grown != 0) {
        // VC6, R04 to R13, builds the original only with the capacity in a
        // local of its own. Without it, VC6 doubles stock_malloc's argument
        // with SHL, where the original has ADD. VC4.1 takes either.
        int capacity = buf->cap;

#if SHC_RELEASE >= 5031
        new_data = (char *)stock_malloc(capacity * 2);
#else
        new_data = (char *)stock_malloc(capacity);
#endif
#if SHCASM_DM_CHECK_ALLOC
        if (new_data == 0) {
            return -1;
        }
#endif
        strcpy(new_data, buf->data);
        stock_free(buf->data);
        buf->data = new_data;
    }
    strcat(buf->data, src);
    buf->len += add_len;
#if SHCASM_DM_CHECK_ALLOC
    return 1;
#endif
}

SHCASM_DM_ALLOC_RESULT SHC_CDECL ensure_demangle_buf(int buf_id)
{
    shcasm_demangle_buf *buf;

    if (buf_id == SHCASM_DM_BUF_NAME) {
        buf = &g_dm_name_buf;
    } else if (buf_id == SHCASM_DM_BUF_TYPES) {
        buf = &g_dm_types_buf;
    } else {
        buf = &g_dm_func_part_buf;
    }
    if (buf->data == 0) {
        buf->data = (char *)stock_malloc(buf->cap);
#if SHCASM_DM_CHECK_ALLOC
        if (buf->data == 0) {
            return -1;
        }
#endif
    }
    buf->data[0] = '\0';
    buf->len = 0;
#if SHCASM_DM_CHECK_ALLOC
    return 1;
#endif
}

void SHC_CDECL reset_demangle_buf(int buf_id)
{
    shcasm_demangle_buf *buf;

    if (buf_id == SHCASM_DM_BUF_NAME) {
        buf = &g_dm_name_buf;
    } else if (buf_id == SHCASM_DM_BUF_TYPES) {
        buf = &g_dm_types_buf;
    } else {
        buf = &g_dm_func_part_buf;
    }
    buf->data[0] = '\0';
    buf->len = 0;
}

void SHC_CDECL init_demangle_pools(void)
{
    shcasm_demangle_pool_block *block;

    if (g_pool1_head == 0) {
        block = (shcasm_demangle_pool_block *)stock_malloc(
            (int)sizeof(shcasm_demangle_pool_block));
#if SHCASM_DM_CHECK_ALLOC
        if (block == 0) {
            free_demangle_pools();
            return;
        }
#endif
        block->next = 0;
        block->used = 0;
        g_pool1_head = block;
        g_pool1_cur = block;
    }
    if (g_pool2_head == 0) {
        block = (shcasm_demangle_pool_block *)stock_malloc(
            (int)sizeof(shcasm_demangle_pool_block));
#if SHCASM_DM_CHECK_ALLOC
        if (block == 0) {
            free_demangle_pools();
            return;
        }
#endif
        block->next = 0;
        block->used = 0;
        g_pool2_head = block;
        g_pool2_cur = block;
    }
}

void SHC_CDECL free_demangle_pools(void)
{
    shcasm_demangle_pool_block *cur;
    shcasm_demangle_pool_block *next;

    next = g_pool1_head;
    while (next != 0) {
        cur = next;
        next = next->next;
        stock_free(cur);
    }
    next = g_pool2_head;
    while (next != 0) {
        cur = next;
        next = next->next;
        stock_free(cur);
    }
}
