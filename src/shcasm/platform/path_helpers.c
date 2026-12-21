// Take paths and strings apart, and find a switch's label in the request.
#include "shcasm_crt.h"
#include "shcasm_platform.h"

short SHC_CDECL copy_path_file_name(char *dst, const char *src)
{
    short offset;
    short is_bare;

    is_bare = 0;
    if (src == 0 || dst == 0) {
        return -1;
    }
    offset = (short)find_path_file_name_offset(src);
    if (offset == 0) {
        is_bare = 1;
    }
    copy_string(dst, src + offset);
    return is_bare;
}

int SHC_CDECL find_path_file_name_offset(const char *path)
{
    int i;

    for (i = 0; path[i] != '\0'; i++) {
    }
    while (i >= 0) {
        if (path[i] == '\\' || path[i] == ':' || path[i] == '/') {
            break;
        }
        i--;
    }
    return i + 1;
}

int SHC_CDECL copy_string(char *dst, const char *src)
{
    short i;

    i = 0;
    while ((dst[i] = src[i]) != '\0') {
        i++;
    }
    // The loop has copied the NUL already. Every original stores it again,
    // and without the store every release differs.
    dst[i] = '\0';
    return 0;
}

const char *SHC_CDECL find_substring(const char *haystack, const char *needle)
{
    int haystack_len;
    int needle_len;
    int limit;
    int i;

    needle_len = (int)strlen(needle);
    haystack_len = (int)strlen(haystack);
    limit = haystack_len - needle_len + 1;
    // VC6 builds the originals of R04 to R13 only from the unsigned test, which
    // gives JBE. From needle_len != 0 it gives JE. VC4.1 builds the earlier
    // releases' from either.
    if (limit > 0 && (unsigned int)needle_len > 0U) {
        for (i = 0; i < limit; i++) {
            if (memcmp(haystack + i, needle, (unsigned int)needle_len) == 0) {
                return haystack + i;
            }
        }
    }
    return 0;
}

int SHC_CDECL find_switch_label(shc_cmn_info *req, int switch_id,
                                int *label_out)
{
    shc_cmn_switch *entry;
    int label;

    if (req == 0) {
        return 0;
    }
    entry = req->switch_positions;
    // Every original clears label first. Without the store, VC4's code is 16
    // bytes longer. VC6 takes either.
    label = 0;
    while (entry != 0) {
        if (entry->switch_id == switch_id) {
            label = entry->label_id;
            break;
        }
        entry = entry->next;
    }
    if (entry != 0) {
        *label_out = label;
        return 1;
    }
    return 0;
}
