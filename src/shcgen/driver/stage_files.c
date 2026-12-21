// Opens and closes the files SHCGEN reads and writes, by the paths the request
// gives.
#include "shcgen_crt.h"
#include "shcgen_driver.h"
#include "shcgen_io.h"
#include "shcgen_request.h"

#include "shc_cmn_phase.h"

// The first open that fails ends the run, so the files open in the original's
// order.
#define OPEN_STAGE_FILE(stream, path, mode)                                    \
    do {                                                                       \
        (stream) = stock_fopen(g_request->path, mode);                         \
        if ((stream) == 0) {                                                   \
            report_stage_message(SHCGEN_MSG_OPEN_FAILED, 1, 0, 0, 0);          \
        }                                                                      \
    } while (0)

void SHC_CDECL load_request_and_open_stage_files(const char *request_path)
{
    int i;

    g_stage_request = g_request =
        load_request_record_file(SHC_CMN_GEN, request_path);
    if (g_request->symbol_count > SHCGEN_LABEL_MAX - SHCGEN_SYMBOL_BIAS) {
        report_stage_message(SHCGEN_MSG_TOO_MANY_SYMBOLS, 1, 0, 0, 0);
    }
    g_request->label_count += g_request->symbol_count + SHCGEN_SYMBOL_BIAS;
    for (i = 0; i < SHCGEN_USED_ROUTINE_WORDS; i++) {
        g_used_routine_bits[i] = 0;
    }
    OPEN_STAGE_FILE(g_sym_file, sym_path, g_open_mode_rb);
    OPEN_STAGE_FILE(g_int_file, int_path, g_open_mode_rb);
    OPEN_STAGE_FILE(g_sua_file, sua_path, g_open_mode_wb);
    OPEN_STAGE_FILE(g_sud_file, sud_path, g_open_mode_wb);
    if (g_request->optimize == 0) {
        OPEN_STAGE_FILE(g_ofa_file, ofa_path, g_open_mode_wb);
        OPEN_STAGE_FILE(g_lit_file, lit_path, g_open_mode_wb);
    } else {
        OPEN_STAGE_FILE(g_reg_file, reg_path, g_open_mode_rb);
    }
    OPEN_STAGE_FILE(g_asa_file, asa_path, g_open_mode_wb);
    OPEN_STAGE_FILE(g_swi_file, swi_path, g_open_mode_rb);
    OPEN_STAGE_FILE(g_ilb_file, ilb_path, g_open_mode_rb);
    if (g_request->debug_enabled == 1) {
        OPEN_STAGE_FILE(g_db2_file, db2_path, g_open_mode_wb);
    }
}

// The original keeps SUA's and SUD's results as an int and the others' as a
// signed char, which status_type gives.
#define CLOSE_STAGE_FILE(stream, status_type)                                  \
    do {                                                                       \
        if ((stream) != 0) {                                                   \
            g_close_status = (status_type)stock_fclose(stream);                \
            if (g_close_status == -1) {                                        \
                report_stage_message(SHCGEN_MSG_CLOSE_FAILED, 1, 0, 0, 0);     \
            } else {                                                           \
                (stream) = 0;                                                  \
            }                                                                  \
        }                                                                      \
    } while (0)

void SHC_CDECL close_stage_files(void)
{
    CLOSE_STAGE_FILE(g_sua_file, int);
    CLOSE_STAGE_FILE(g_sud_file, int);
    CLOSE_STAGE_FILE(g_ofa_file, signed char);
    CLOSE_STAGE_FILE(g_asa_file, signed char);
    CLOSE_STAGE_FILE(g_db2_file, signed char);
    CLOSE_STAGE_FILE(g_sym_file, signed char);
    CLOSE_STAGE_FILE(g_ilb_file, signed char);
    CLOSE_STAGE_FILE(g_int_file, signed char);
    CLOSE_STAGE_FILE(g_swi_file, signed char);
    CLOSE_STAGE_FILE(g_reg_file, signed char);
    CLOSE_STAGE_FILE(g_lit_file, signed char);
}
