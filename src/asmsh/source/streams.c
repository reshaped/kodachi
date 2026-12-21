// The include files' streams: only the innermost is open, and the one that
// includes it is closed until it ends.
#include "asmsh_diagnostic.h"
#include "asmsh_source.h"
#include "asmsh_tables.h"

// How many include files are open, and for each level the stream, the path
// and the place to open its file again at.
#define LEVEL INCLUDES(include_level)
#define INPUT_STREAM(level) INCLUDES(input_streams)[level]
#define SAVED_PATH(level) INCLUDES(saved_paths)[level]
#define SAVED_POSITION(level) INCLUDES(saved_positions)[level]

FILE *SHC_CDECL open_source_stream(const char *path)
{
    FILE *stream;

    strcpy(SAVED_PATH(LEVEL), path);
    SAVED_POSITION(LEVEL) = 0;
    if (LEVEL > 0) {
        SAVED_POSITION(LEVEL) = ftell(INPUT_STREAM(LEVEL - 1));
        if (!SAVED_POSITION(LEVEL)) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        if (fclose(INPUT_STREAM(LEVEL - 1))) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
    }
    stream = fopen(path, g_source_open_mode);
    return stream;
}

int SHC_CDECL close_source_stream(FILE *stream)
{
    int status;

    if (LEVEL > 1) {
        INPUT_STREAM(LEVEL - 2) =
            fopen(SAVED_PATH(LEVEL - 2), g_source_resume_mode);
        if (!INPUT_STREAM(LEVEL - 2)) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
        if (fseek(INPUT_STREAM(LEVEL - 2), SAVED_POSITION(LEVEL - 1),
                  SEEK_SET)) {
            report_error(ASMSH_SOURCE_FILE_INPUT_ERROR, NULL);
        }
    }
    status = fclose(stream);
    return status;
}
