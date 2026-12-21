// Unified 1024-bucket symbol hash computation, namespace-filtered binding
// lookup, macro and bucket unlinking, multibyte character copy, and bucket and
// macro pool allocators.
#include "shcfrt_io.h"
#include "shcfrt_macro.h"

#define SYM_HASH_MASK 0x3ff
#define BUCKET_POOL_SIZE 0x601
#define BUCKET_POOL_LAST 0x600
#define MACRO_POOL_SIZE 0x400
#define MACRO_POOL_LAST 0x3ff
#define MSG_BAD_LOOKUP_KIND 4351

void SHC_CDECL copy_mb_char(char *dst, const char *src)
{
    unsigned char n;

    n = (unsigned char)get_mb_char_bytes(*src);
    while (n != 0) {
        *dst = *src;
        dst++;
        src++;
        n--;
    }
}

void SHC_CDECL fatal_macro_error(int code)
{
    report_cmn_message(g_cur_file_ctx->file_rec->name, g_cur_file_ctx->line_no,
                       code, 0);
    fatal_exit(SHC_STAGE_STATUS_FATAL);
}

void SHC_CDECL unlink_macro_sym(shcfrt_macro *sym)
{
    shcfrt_symbol_bucket *bucket;

    if (sym->next == 0) {
        unlink_sym_bucket(sym->bucket);
    } else {
        bucket = sym->bucket;
        bucket->sym_list = sym->next;
        sym->next->bucket = bucket;
        sym->next->is_head = 1;
    }
    sym->next = g_macro_free;
    g_macro_free = sym;
}

void SHC_CDECL unlink_sym_bucket(shcfrt_symbol_bucket *bucket)
{
    *bucket->prev_or_slot = bucket->next;
    if (bucket->next != 0) {
        bucket->next->prev_or_slot = bucket->prev_or_slot;
        if (bucket->is_head == 1) {
            bucket->next->flag_08 = 1;
        }
    }
    bucket->next = g_bucket_free_list;
    g_bucket_free_list = bucket;
    stock_free(bucket->name_ptr);
}

shcfrt_binding *SHC_CDECL lookup_sym(int hash, int ns_mask, const char *name,
                                     int len, int mode)
{
    int found_bucket;
    int found_sym;
    int mask SHCFRT_NATIVE_INIT(0);
    int cmp;

    g_cur_bucket = g_sym_hash_tbl[hash];
    // The search tests for an empty bucket too. The originals skip the search
    // when the bucket is empty. Without this test, VC4.0 and VC4.1 emit 548
    // bytes instead of 552. Under VC6, 14 of 448 bytes differ.
    if (g_cur_bucket == 0) {
        goto not_found;
    }
    found_bucket = 0;
    while (g_cur_bucket != 0 && found_bucket == 0) {
        if (len == (int)g_cur_bucket->name_len) {
            cmp =
                stock_strncmp(name, g_cur_bucket->name_ptr, (unsigned int)len);
        } else {
            cmp = 1;
        }
        if (cmp == 0) {
            found_bucket = 1;
        } else {
            g_cur_bucket = g_cur_bucket->next;
        }
    }
    if (g_cur_bucket != 0) {
        // While scanning an identifier token, mark SHCFRT_TOK_HAS_BUCKET so the
        // parser knows the spelling belongs to g_sym_hash_tbl rather than a
        // private aligned copy.
        if (g_lex_mode == SHCFRT_LEX_IDENT) {
            g_scan_tok->flags_34 |= SHCFRT_TOK_HAS_BUCKET;
        }
        found_sym = 0;
        g_cur_sym = (shcfrt_binding *)g_cur_bucket->sym_list;
        while (g_cur_sym != 0 && found_sym == 0) {
            switch (g_cur_sym->link.kind) {
            case SHCFRT_BIND_MACRO:
                mask = SHCFRT_FIND_MACRO;
                break;
            case SHCFRT_BIND_KEYWORD:
                mask = SHCFRT_FIND_KEYWORD;
                break;
            case SHCFRT_BIND_LOCAL:
                mask = g_cur_sym->object.vtnamec == SHCFRT_NAME_TAG
                           ? SHCFRT_FIND_TAG
                           : SHCFRT_FIND_LOCAL;
                break;
            case SHCFRT_BIND_GLOBAL:
                mask = g_cur_sym->object.vtnamec == SHCFRT_NAME_TAG
                           ? SHCFRT_FIND_TAG
                           : SHCFRT_FIND_GLOBAL;
                break;
            case SHCFRT_BIND_LABEL:
                mask = SHCFRT_FIND_LABEL;
                break;
            default:
                report_cmn_message(g_cur_file_ctx->file_rec->name,
                                   g_cur_file_ctx->line_no, MSG_BAD_LOOKUP_KIND,
                                   0);
                fatal_exit(SHC_STAGE_STATUS_INTERNAL);
                break;
            }
            // VR2_HIDDEN marks a symbol promoted to file scope from a
            // closed block-scope extern declaration: mode 0 skips it, modes
            // 1 and 2 admit it, and mode 2 also skips unhidden tags,
            // enumerators, typedefs, and non-external storage modes.
            if ((mask & ns_mask) != 0) {
                if (g_cur_sym->link.kind == SHCFRT_BIND_LOCAL ||
                    g_cur_sym->link.kind == SHCFRT_BIND_GLOBAL) {
                    if ((g_cur_sym->object.vrmode < VRMODE_FILE_STATIC &&
                         (g_cur_sym->object.vtnamec == SHCFRT_NAME_OBJECT ||
                          g_cur_sym->object.vtnamec ==
                              SHCFRT_NAME_UNDEFINED_FUNCTION) &&
                         (mask & (SHCFRT_FIND_TAG | SHCFRT_FIND_LOCAL |
                                  SHCFRT_FIND_GLOBAL)) != 0 &&
                         (g_cur_sym->object.vrflag2 & VR2_HIDDEN) != 0) ||
                        (g_cur_sym->object.vtnamec == SHCFRT_NAME_TAG &&
                         (mask & SHCFRT_FIND_TAG) != 0 &&
                         (g_cur_sym->object.vrflag2 & VR2_HIDDEN) != 0)) {
                        if (mode == 1 || mode == 2) {
                            found_sym = 1;
                        } else {
                            g_cur_sym = g_cur_sym->link.next;
                        }
                    } else if (mode == 2 &&
                               (g_cur_sym->object.vtnamec == SHCFRT_NAME_TAG ||
                                g_cur_sym->object.vtnamec ==
                                    SHCFRT_NAME_ENUMERATOR ||
                                g_cur_sym->object.vtnamec ==
                                    SHCFRT_NAME_TYPEDEF ||
                                g_cur_sym->object.vrmode >=
                                    VRMODE_FILE_STATIC)) {
                        g_cur_sym = g_cur_sym->link.next;
                    } else {
                        found_sym = 1;
                    }
                } else {
                    found_sym = 1;
                }
            } else {
                g_cur_sym = g_cur_sym->link.next;
            }
        }
    } else {
    not_found:
        g_cur_sym = 0;
    }
    return g_cur_sym;
}

int SHC_CDECL hash_ident_name(const char *name, int len)
{
    int sum;
    int i;

    sum = 0;
    for (i = 1; i <= len; i++) {
        sum += (*name) * i;
        name++;
    }
    return sum & SYM_HASH_MASK;
}

void SHC_CDECL alloc_bucket_pool(void)
{
    shcfrt_symbol_bucket *p;
    shcfrt_symbol_bucket *prev;
    int i;

    g_bucket_free_list = (shcfrt_symbol_bucket *)stock_calloc(
        BUCKET_POOL_SIZE, sizeof(shcfrt_symbol_bucket));
    if (g_bucket_free_list != 0) {
        p = g_bucket_free_list;
        for (i = 0; i < BUCKET_POOL_LAST; i++) {
            prev = p;
            p++;
            prev->next = p;
        }
        p->next = 0;
    }
}

void SHC_CDECL alloc_macro_pool(void)
{
    shcfrt_macro *p;
    shcfrt_macro *prev;
    int i;

    // Unreferenced pool allocator retained alongside alloc_bucket_pool;
    // insert_sym refills g_macro_free via alloc_sym_link_pool instead.
    g_macro_free =
        (shcfrt_macro *)stock_calloc(MACRO_POOL_SIZE, sizeof(shcfrt_macro));
    if (g_macro_free != 0) {
        p = g_macro_free;
        for (i = 0; i < MACRO_POOL_LAST; i++) {
            prev = p;
            p++;
            prev->next = p;
        }
        p->next = 0;
    }
}
