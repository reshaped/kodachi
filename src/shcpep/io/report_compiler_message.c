// VC6 in R04 to R13 loads filno into CX and msgno into SI. Declaring ints here
// gives ECX and ESI. Declaring shorts at the call instead loses two MOVSX
// instructions in report_fatal_message. Each argument occupies one four-byte
// stack slot either way.
#define SHCPEP_DIAGNOSTIC_BODY
#include "shcpep_io.h"
#include "shcpep_request.h"

#if SHC_VC6
void SHC_CDECL report_compiler_message(short filno, int linno, short msgno,
                                       const char *extra, ...)
#else
void SHC_CDECL report_compiler_message(int filno, int linno, int msgno,
                                       const char *extra, ...)
#endif
{
    shc_cmn_file_tag *entry;
    short code;
    const char *file;

    file = 0;
    if (g_common_info != 0) {
        entry = g_common_info->file_tags;
        while (entry != 0 && (short)filno != entry->tag) {
            entry = entry->next;
        }
        if (entry != 0) {
            file = entry->name;
        }
    }
    code = (short)msgno;
    report_message_by_code(file, (unsigned short)linno, code, extra);
    if (code >= SHCPEP_FATAL_BASE) {
        close_and_delete_temp_files();
        if (code >= SHCPEP_INTERNAL_BASE) {
            stock_exit(SHCPEP_EXIT_INTERNAL);
        } else {
            stock_exit(SHCPEP_EXIT_FATAL);
        }
    }
}
