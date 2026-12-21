// Look a code up in the demangler's tables, write a member pointer's scope,
// read a function's qualifiers and record an argument.
#include "shcasm_demangle.h"

short SHC_CDECL lookup_type_code_kind(const char *src)
{
    // VC4.1 builds R28's original only with i declared first, and each other
    // VC4.1 release's only with found first. R28 counts i in CX and keeps found
    // in SI, and the others the reverse. VC6 takes either.
#if SHC_VC4 && SHC_RELEASE == 5028
    short i;
    short found;
#else
    short found;
    short i;
#endif

    // VC4.1, R26 to R03, builds this lookup and the five below only with the
    // found flag. With a return from inside the loop, it neither saves ESI nor
    // tests a flag after the loop. VC6 takes either.
    found = 0;
    for (i = 0; i < SHCASM_DM_TYPE_COUNT; i++) {
        if (g_dm_code_table[i].code[0] == src[0]) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return g_dm_code_table[i].kind;
    }
    return -1;
}

short SHC_CDECL lookup_qualifier_index(const char *src)
{
    short i;
    short found;

    found = 0;
    for (i = 0; i < SHCASM_DM_QUAL_COUNT; i++) {
        if (g_dm_qual_table[i].code[0] == src[0]) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL lookup_builtin_type_index(const char *src)
{
    short i;
    short found;

    found = 0;
    for (i = 0; i < SHCASM_DM_BUILTIN_COUNT; i++) {
        if (g_dm_builtin_table[i].code[0] == src[0]) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL lookup_declarator_index(const char *src)
{
    short i;
    short found;

    found = 0;
    for (i = 0; i < SHCASM_DM_DECL_COUNT; i++) {
        if (g_dm_decl_table[i].code[0] == src[0]) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL lookup_operator_index(const char *src)
{
    short i;
    short found;

    found = 0;
    for (i = 0; i < SHCASM_DM_OP_COUNT; i++) {
        if (strcmp(g_dm_op_table[i].code, src) == 0) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL lookup_special_op_index(const char *src)
{
    short i;
    short found;

    found = 0;
    for (i = 0; i < SHCASM_DM_SPECIAL_OP_COUNT; i++) {
        if (strcmp(g_dm_special_op_table[i].code, src) == 0) {
            found = 1;
            break;
        }
    }
    if (found == 1) {
        return i;
    }
    return -1;
}

short SHC_CDECL format_member_ptr_scope(const unsigned char *src, char *dst,
                                        int *consumed_out)
{
    int class_len;
    short rc;

    if (src[1] == 'Q') {
        rc = format_qualified_name(src + 1, g_dm_memptr_buf, &class_len);
    } else {
        rc =
            extract_length_prefixed_ident(src + 1, g_dm_memptr_buf, &class_len);
    }
    if (rc == 0) {
        strcpy(dst, g_dm_memptr_buf);
        strcat(dst, g_str_memptr_sep);
        *consumed_out = class_len + 1;
    }
    return rc;
}

short SHC_CDECL scan_func_qualifiers(const char *src, char *dst,
                                     int *consumed_out)
{
    int i;
    short found;
    short rc;

    rc = 0;
    found = 0;
    for (i = 0; src[i] != '\0'; i++) {
        if (src[i] == 'C' || src[i] == 'V') {
            dst[i] = src[i];
        } else {
            if (src[i] == 'F') {
                found = 1;
            }
            break;
        }
    }
    if (found == 0) {
        rc = -1;
    }
    dst[i] = '\0';
    *consumed_out = i;
    return rc;
}

void SHC_CDECL record_arg_type(const char *src)
{
    g_arg_types[g_arg_type_count].text = intern_pool2_string(src);
    g_arg_types[g_arg_type_count].kind = SHCASM_DM_SLOT_FILLED;
    g_arg_type_count++;
}
