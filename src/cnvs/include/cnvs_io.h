// The files a conversion reads and writes, and the report of its errors
// (platform/files.c, and report_error in driver/main.c).
#ifndef CNVS_IO_H
#define CNVS_IO_H

#include "cnvs_crt.h"

// 0, or the code report_error left.
extern int g_error;
// The input, under both of its views.
extern cnvs_input_file g_input;
// The outputs in the command's order, and the one being named or written.
extern cnvs_output g_first_output;
extern cnvs_output *g_output;
// The -LOG report.
extern cnvs_stream g_report;
extern const char g_mode_rb[];
extern const char g_mode_wb[];

// Set g_error to code, and print the code's message to stdout and to an
// open report. A message that names a path or an option formats
// argument into its text. A warning then clears g_error, even of a
// CNVS_WRITE_ERROR from writing the warning. A failed report write
// reports CNVS_WRITE_ERROR, which writes to the same report again. So a
// report that keeps failing recurses without end. Return 0.
int SHC_CDECL report_error(int code, const char *argument);

// These open and close the SYSROF input and an output. Each reports a
// failure through report_error and returns 0. open_input opens the input
// read-only in binary mode. It counts a descriptor of 0 as a failure, as
// it does -1.
int SHC_CDECL open_input(cnvs_input *input);
int SHC_CDECL open_output(cnvs_output *output);
int SHC_CDECL close_input(cnvs_input *input);
int SHC_CDECL close_output(cnvs_output *output);
// Write g_output's record, which ends in its NUL, to its stream. A failure
// reports CNVS_WRITE_ERROR. Return 0.
int SHC_CDECL write_srecord(void);

// These open an input for reading or a report for writing, both in
// binary mode, and close them. Each reports a failure through
// report_error.
void SHC_CDECL open_input_stream(cnvs_stream *input);
void SHC_CDECL close_input_stream(cnvs_stream *input);
void SHC_CDECL open_report_stream(cnvs_stream *report);
void SHC_CDECL close_report_stream(cnvs_stream *report);

// Return the part of path after its last ':' or '\\'. The scan never
// examines path[0], so a separator there stays in the result. A '/' is
// no separator.
const char *SHC_CDECL dos_filename(const char *path);

#endif // CNVS_IO_H
