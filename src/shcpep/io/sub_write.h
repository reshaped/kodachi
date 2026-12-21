// All .sub diagnostics share the position of the current record.
#ifndef SHCPEP_SUB_WRITE_H
#define SHCPEP_SUB_WRITE_H

#include "shcpep_io.h"
#include "shcpep_output.h"

#define MSG_NO_SUB_FORMAT 4888

#define SUB_ERROR(code)                                                        \
    report_compiler_message(g_sub_err_filno, g_sub_err_linno, code, 0,         \
                            g_sub_err_extra)

#define WRITE_POSITION(out, rec)                                               \
    do {                                                                       \
        g_sub_err_filno = (rec)->filno;                                        \
        g_sub_err_linno = (rec)->linno;                                        \
        write_sub_bytes(out, &(rec)->filno, 2);                                \
        write_sub_bytes(out, &(rec)->linno, 2);                                \
    } while (0)

#endif // SHCPEP_SUB_WRITE_H
