// Finds a section of the request by its ID.
#include "shcgen_request.h"
#include "shcgen_sym_io.h"

shcgen_cmn_section *SHC_CDECL find_section_record(shcgen_cmn_info *req,
                                                  short section_no)
{
    shcgen_cmn_section *section;

    section = req->section_list;
    while (section != 0) {
        if (section->id == section_no) {
            break;
        }
        section = section->next;
    }
    if (section == 0) {
        report_compiler_message(0, 0, SHCGEN_MSG_NO_SECTION, 0, 0);
    }
    return section;
}
