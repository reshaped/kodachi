// SHCGEN's entry, and how a run ends.
#include "shcgen_asa_writer.h"
#include "shcgen_crt.h"
#include "shcgen_data.h"
#include "shcgen_driver.h"
#include "shcgen_ilb.h"
#include "shcgen_io.h"
#include "shcgen_literals.h"
#include "shcgen_request.h"
#include "shcgen_sym_io.h"

#include "shc_cmn_phase.h"

void SHC_CDECL shcgen_main(int argc, char **argv)
{
    (void)argc;
#if SHC_RELEASE < 5101
    print_banner(SHC_CMN_GEN);
#endif
    g_message_severity = 0;
    install_signal_handlers(0);
    load_request_and_open_stage_files(argv[1]);
    set_node_exhausted_handler(report_node_pool_exhausted);
    read_symbol_table();
    allocate_static_variables_and_write_sud();
    generate_ilb_stream();
    finish_stage_and_exit(argv[1]);
}

void SHC_CDECL report_node_pool_exhausted(void)
{
    report_stage_message(SHCGEN_MSG_NO_MEMORY, 1, 0, 0, 0);
}

void SHC_CDECL finish_stage_and_exit(char *request_path)
{
    // With optimization SHCPEP places the literal pools, and SHCGEN writes no
    // .lit.
    if (g_request->optimize == 0) {
        write_final_literal_pool_flag(g_lit_file);
    }
    store_request_record_file(SHC_CMN_GEN, request_path);
    write_asa_record(SHC_AS_LABEL_COUNT, 0);
    close_stage_files();
    stock_exit(g_message_severity * 2 + 1);
}
