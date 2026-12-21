// Write a list of diagnostics, with the message catalogs open.
#include "shctil_driver.h"
#include "shctil_io.h"
#include "shctil_msg.h"

void SHC_CDECL emit_diagnostics(shctil_diag *head)
{
    char *c_path;
    char *cpp_path;
    shctil_diag *node;

    c_path = dup_string_n(g_str_shcerr_msg, 0);
    g_c_msg_fp = stock_fopen(c_path, g_str_mode_r);
    if (g_c_msg_fp == 0) {
        stock_free(c_path);
        // strcat returns the copy it appends to. VC4.1, R10 to R03, builds the
        // original only with c_path taken from that result. From the copy, it
        // keeps c_path in EBX and cpp_path in EBP, the reverse of the original.
        // VC6, R04 to R13, builds the original only with c_path taken from the
        // copy. From strcat's result, it keeps the appended name's length in
        // EBX, where the original has EDX.
#if SHC_VC4
        c_path =
            strcat(dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                                    SHCTIL_C_CATALOG_NAME_SIZE),
                   g_str_shcerr_msg);
#else
        c_path = dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                                  SHCTIL_C_CATALOG_NAME_SIZE);
        strcat(c_path, g_str_shcerr_msg);
#endif
        g_c_msg_fp = stock_fopen(c_path, g_str_mode_r);
        if (g_c_msg_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
    }
    if (SHC_CMN_IS_CPP(g_til_info)) {
        cpp_path = strcat(
            dup_string_n(g_lib_dir_path, (int)strlen(g_lib_dir_path) +
                                             SHCTIL_CPP_CATALOG_NAME_SIZE),
            g_str_shcpperr_msg);
        g_cpp_msg_fp = stock_fopen(cpp_path, g_str_mode_r);
        if (g_cpp_msg_fp == 0) {
            report_error_and_exit(SHC_MSG_OPEN_FAILED);
        }
    } else {
        cpp_path = 0;
        g_cpp_msg_fp = 0;
    }
    g_fatal_reported = 0;
    g_error_reported = 0;
    for (node = head; node != 0; node = node->next) {
        emit_diagnostic(node);
        if ((node->code >= SHCTIL_C_ERROR_FIRST &&
             node->code <= SHCTIL_C_LAST) ||
            (node->code >= SHCTIL_CPP_ERROR_FIRST &&
             node->code <= SHCTIL_CPP_LAST)) {
            g_error_reported = 1;
        }
        if ((node->code >= SHCTIL_C_FATAL_FIRST &&
             node->code <= SHCTIL_C_LAST) ||
            (node->code >= SHCTIL_CPP_FATAL_FIRST &&
             node->code <= SHCTIL_CPP_LAST)) {
            g_fatal_reported = 1;
        }
    }
    if (stock_fclose(g_c_msg_fp) != 0) {
        report_error_and_exit(SHC_MSG_CLOSE_FAILED);
    }
    stock_free(c_path);
    if (SHC_CMN_IS_CPP(g_til_info)) {
        if (stock_fclose(g_cpp_msg_fp) != 0) {
            report_error_and_exit(SHC_MSG_CLOSE_FAILED);
        }
        stock_free(cpp_path);
    }
    g_cpp_msg_fp = 0;
    g_c_msg_fp = 0;
}
