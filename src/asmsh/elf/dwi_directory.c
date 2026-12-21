// The directory the .DWI file is written in.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"

#if defined(_MSC_VER)
// The originals call the C runtime's _access and _mkdir, which a native
// build stands in for.
#include <direct.h>
#include <io.h>
#define stock_access _access
#define stock_mkdir _mkdir
#endif

void SHC_CDECL prepare_dwi_directory(const char *path, char *out)
{
    int i;

    for (i = strlen(path); i >= 0 && path[i] != ':' && path[i] != '\\'; i--) {
    }
    i++;
    strcpy(out, path);
    strcpy(out + i, "dwfinf");
    if (stock_access(out, FILE_EXISTS) && stock_mkdir(out)) {
        report_error(ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR, NULL);
    }
}
