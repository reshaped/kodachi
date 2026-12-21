// Lookups in the request's lists: the .swi offset and the record of a switch,
// and the body of a #pragma inline_asm function.
#include "shcgen_request.h"

// This lookup and the two inline_asm ones keep what they find in a local. Each
// tests entry again after the loop, as the originals do. With the store and a
// return in the loop, VC4.1's find_switch_offset has 54 bytes, not 62. In
// VC6's, 18 of its 55 differ.
int SHC_CDECL find_switch_offset(const shcgen_cmn_info *request, int key,
                                 int *offset)
{
    const shc_cmn_switch *entry;
    int position;

    if (request == 0) {
        return 0;
    }
    entry = request->switch_positions;
    position = 0;
    while (entry != 0) {
        if (entry->switch_id == key) {
            position = entry->file_offset;
            break;
        }
        entry = entry->next;
    }
    if (entry != 0) {
        *offset = position;
        return 1;
    }
    return 0;
}

shc_cmn_switch *SHC_CDECL find_switch_position(const shcgen_cmn_info *request,
                                               int key)
{
    shc_cmn_switch *entry;

    if (request == 0) {
        return 0;
    }
    entry = request->switch_positions;
    while (entry != 0) {
        if (entry->switch_id == key) {
            break;
        }
        entry = entry->next;
    }
    // The original tests entry again. With a plain return, VC4.1's function is
    // 37 bytes, not 50, and 33 of VC6's 41 bytes differ.
    if (entry != 0) {
        return entry;
    }
    return 0;
}

int SHC_CDECL find_inline_asm_offset(shcgen_cmn_info *info, short symx,
                                     int *body_offset)
{
    shc_cmn_inline *entry;
    int offset;

    if (info == 0) {
        return 0;
    }
    entry = info->inlasm_list;
    offset = 0;
    while (entry != 0) {
        if (entry->sym_id == symx) {
            offset = entry->body_offset;
            break;
        }
        entry = entry->next;
    }
    if (entry != 0) {
        *body_offset = offset;
        return 1;
    }
    return 0;
}

int SHC_CDECL find_inline_asm_size(shcgen_cmn_info *info, short symx,
                                   int *asm_size)
{
    shc_cmn_inline *entry;
    int size;

    if (info == 0) {
        return 0;
    }
    entry = info->inlasm_list;
    size = 0;
    while (entry != 0) {
        if (entry->sym_id == symx) {
            size = entry->asm_size;
            break;
        }
        entry = entry->next;
    }
    if (entry != 0) {
        *asm_size = size;
        return 1;
    }
    return 0;
}
