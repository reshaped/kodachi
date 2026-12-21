// The stage's entry point. It reads the request, assembles it, and writes it
// back.
#include "shcasm_crt.h"
#include "shcasm_demangle.h"
#include "shcasm_driver.h"
#include "shcasm_input.h"
#include "shcasm_listing.h"
#include "shcasm_platform.h"
#include "shcasm_relax.h"
#include "shcasm_request.h"
#include "shcasm_state.h"

void SHC_CDECL shcasm_main(int argc, char **argv)
{
    int no_handlers;
    char *stream_path;

    (void)argc;
    no_handlers = 0;
    g_max_error_severity = 0;
#if SHC_RELEASE < 5101
    emit_progress_banner(SHC_CMN_ASM);
#endif
    // Reading and writing a request exit on any failure, so this report and
    // store_request_record_updates's are never made.
    g_request = load_request_record_file(SHC_CMN_ASM, argv[1]);
    if (g_request == 0) {
        report_message_at_source_line(0, 0, SHCASM_MSG_LOAD_REQUEST_FAILED, 0,
                                      0);
    }
    g_request_copy = g_request;
    if (g_request->extra_back & SHCASM_NO_SIGNAL_HANDLERS) {
        no_handlers = 1;
    }
    configure_signal_handlers(no_handlers);
    switch (g_request->extra_back & (SHCASM_FORCE_ASA | SHCASM_FORCE_ASB)) {
    case SHCASM_FORCE_ASB:
        stream_path = g_request->asb_path;
        break;
    case SHCASM_FORCE_ASA:
        stream_path = g_request->asa_path;
        break;
    default:
        if (g_request->optimize == 0) {
            stream_path = g_request->asa_path;
        } else {
            stream_path = g_request->asb_path;
        }
        break;
    }
#if SHC_RELEASE >= 5026
    init_demangler();
#endif
    load_symbol_stream(stream_path, g_request);
    run_layout_passes();
    run_assembler_passes();
#if SHC_RELEASE >= 5026
    cleanup_demangler();
#endif
    // The request's last bytes wait in a temporary file, so the request is
    // written before the temporary files go.
    store_request_record_updates(argv[1]);
    close_and_delete_temp_files();
    stock_exit(SHC_STAGE_EXIT_CODE(g_max_error_severity));
}

void SHC_CDECL store_request_record_updates(const char *path)
{
    shc_cmn_section *each_section;
    shc_cmn_section *next_section;

    g_request->label_count = g_new_symbol_count;
    each_section = g_request->section_list;
    while (each_section != 0) {
        next_section = each_section->next;
        pool_free(each_section->aux, (int)sizeof(shcasm_section_obj));
        each_section->aux = 0;
        each_section = next_section;
    }
    g_request->extref_count = g_import_symbol_count;
    g_request->extdef_count = g_export_symbol_count;
    if (store_request_record_file(SHC_CMN_ASM, path) == -1) {
        report_message_at_source_line(0, 0, SHCASM_MSG_STORE_REQUEST_FAILED, 0,
                                      0);
    }
}
