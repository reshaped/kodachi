// The run of one conversion, from the banner to the exit status
// (driver/main.c).
#ifndef CNVS_DRIVER_H
#define CNVS_DRIVER_H

#include "cnvs_command.h"
#include "cnvs_elf.h"
#include "cnvs_sysrof.h"

// The original sets these three at start-up and never reads them.
extern cnvs_output *g_initial_output;
extern unsigned char *g_payload_cursor;
extern cnvs_stream *g_log;
// The input's path. set_input_path stores at most CNVS_EXTENDED_PATH_BYTES
// here, its NUL included. The larger size is the original's.
extern char g_input_path[258];
// The report's path. option_log copies -LOG's path here, at most
// CNVS_PATH_LIMIT bytes and its NUL. The larger size is the original's.
extern char g_report_path[130];
// The banner's four lines and the format for printing them in the report.
extern const char *g_banner_title;
extern const char *g_banner_copyright;
extern const char *g_banner_license;
extern const char *g_banner_system;
extern const char g_banner_format[];
// The message a conversion ends with, and the report's last line, which
// formats the exit status.
extern const char *g_completed;
extern const char *g_aborted;
extern const char g_exit_message[];

// How report_error prints a message. A named message formats its one
// argument, a path or an option name, into the text. A warning is named
// too.
#define CNVS_PLAIN_ERROR 0
#define CNVS_NAMED_ERROR 1
#define CNVS_NAMED_WARNING 2

typedef struct cnvs_message {
    signed char kind;
    const char *format;
} cnvs_message;

// The message of each error code, at index -code - 1.
extern const cnvs_message g_messages[];

// Convert as the command says, and exit with status 1 after an error or
// 0 otherwise.
void SHC_CDECL cnvs_main(int argc, char **argv);

// initialize_converter's modes. CNVS_START_CONVERSION prints the banner
// and resets the converter's state. CNVS_WRITE_REPORT_BANNER writes the
// banner to the report, and reports CNVS_WRITE_ERROR if the write fails.
// With no report stream, neither build writes. The original then tests a
// result it never set, and may still report the error. Return 0.
#define CNVS_START_CONVERSION 1
#define CNVS_WRITE_REPORT_BANNER 2
int SHC_CDECL initialize_converter(int mode);

// Free the outputs and close a SYSROF input still open. Then print the
// completed or aborted message to stdout and the report. Return 0.
int SHC_CDECL finish_conversion(void);

// The formats detect_format tells apart.
#define CNVS_ELF 1
#define CNVS_SYSROF 2
// Open the input stream, read its first four bytes and close it again.
// Return the format they give, or -1 with g_error set. The probe needs all
// four even when the first byte alone identifies SYSROF.
int SHC_CDECL detect_format(void);

#endif // CNVS_DRIVER_H
