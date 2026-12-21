// Open, close and write the input, the outputs and the report.
#include "cnvs_io.h"
#include <string.h>

int SHC_CDECL open_input(cnvs_input *input)
{
    if (stock_access(input->path, CNVS_ACCESS_EXISTS) == 0) {
        input->descriptor = stock_open(input->path, CNVS_READ_BINARY);
        if (input->descriptor > 0) {
            input->is_open = 1;
        } else {
            report_error(CNVS_OPEN_ERROR, input->path);
        }
    } else {
        report_error(CNVS_FILE_NOT_FOUND, input->path);
    }
    return 0;
}

int SHC_CDECL open_output(cnvs_output *output)
{
    output->stream = fopen(output->path, g_mode_wb);
    if (output->stream != NULL) {
        output->is_open = 1;
    } else {
        report_error(CNVS_OPEN_ERROR, output->path);
    }
    return 0;
}

int SHC_CDECL close_input(cnvs_input *input)
{
    if (stock_close(input->descriptor) == 0) {
        input->is_open = 0;
    } else {
        report_error(CNVS_CLOSE_ERROR, input->path);
    }
    return 0;
}

int SHC_CDECL close_output(cnvs_output *output)
{
    if (fclose(output->stream) == 0) {
        output->is_open = 0;
    } else {
        report_error(CNVS_CLOSE_ERROR, output->path);
    }
    return 0;
}

int SHC_CDECL write_srecord(void)
{
    if (fputs((const char *)g_output->record, g_output->stream) == EOF) {
        report_error(CNVS_WRITE_ERROR, g_output->path);
    }
    return 0;
}

void SHC_CDECL open_input_stream(cnvs_stream *input)
{
    input->stream = fopen(input->path, g_mode_rb);
    if (input->stream != NULL) {
        input->is_open = 1;
    } else {
        report_error(CNVS_OPEN_ERROR, input->path);
    }
}

void SHC_CDECL close_input_stream(cnvs_stream *input)
{
    if (fclose(input->stream) == 0) {
        input->is_open = 0;
    } else {
        report_error(CNVS_CLOSE_ERROR, input->path);
    }
}

void SHC_CDECL open_report_stream(cnvs_stream *report)
{
    report->stream = fopen(report->path, g_mode_wb);
    if (report->stream != NULL) {
        report->is_open = 1;
    } else {
        report_error(CNVS_OPEN_ERROR, report->path);
    }
}

void SHC_CDECL close_report_stream(cnvs_stream *report)
{
    if (fclose(report->stream) == 0) {
        report->is_open = 0;
    } else {
        report_error(CNVS_CLOSE_ERROR, report->path);
    }
}

const char *SHC_CDECL dos_filename(const char *path)
{
    int pos;

    for (pos = (int)strlen(path); pos > 0; pos--) {
        if (path[pos] == ':' || path[pos] == '\\') {
            pos++;
            break;
        }
    }
    // The loop ends at 0 or above. The original tests for a negative pos all
    // the same. Without the test, VC4.0 emits 3 fewer bytes.
    if (pos < 0) {
        pos = 0;
    }
    return path + pos;
}
