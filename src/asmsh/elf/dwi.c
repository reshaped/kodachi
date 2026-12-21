// Write the date and the tree of scopes to the SYSROF .DWI debug file.
// prepare_dwi_directory in dwi_directory.c creates its directory.
#include "asmsh_diagnostic.h"
#include "asmsh_elf.h"
#include "asmsh_file.h"
#include "asmsh_sysrof.h"

// The .DWI file starts with a zero byte and "DISA", and ends with
// DWI_END. A scope tree starts with a byte of DWI_SCOPES.
#define DWI_MARK_BYTES 5
#define DWI_SCOPES 1
#define DWI_END 0x7f

#if defined(_MSC_VER)
#define DWI_FILENAME g_dwi_state.dwi_filename
#define DWI_DIRECTORY g_dwi_state.dwi_directory
#else
#define DWI_FILENAME g_dwi_filename
#define DWI_DIRECTORY g_dwi_directory
#endif

// R26's original loads the path and the stream again after the call that
// sets each, which VC4.0 at /O2 does only for a volatile object. R10's code
// is the same either way.
#if SHC_VC4
#define DWI_PATH (*(char *volatile *)&g_dwi_path)
#define DWI_FILE (*(FILE *volatile *)&g_dwi_file)
#else
#define DWI_PATH g_dwi_path
#define DWI_FILE g_dwi_file
#endif

void SHC_CDECL emit_dwi(void)
{
    int result;

    prepare_dwi_directory((const char *)g_object_path, DWI_DIRECTORY);
    g_dwi_path = DWI_FILENAME;
    build_dwi_path((const char *)g_object_path, g_dwi_path);
    g_dwi_file = fopen(DWI_PATH, "wb");
    if (!DWI_FILE) {
        report_error(ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR, NULL);
    }
    result = write_dwi(g_dwi_file);
    if (result == 1) {
        report_error(ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR, NULL);
    }
    result = fclose(g_dwi_file);
    if (result) {
        report_error(ASMSH_SUPPLEMENT_FILE_OUTPUT_ERROR, NULL);
    }
}

void SHC_CDECL build_dwi_path(const char *path, char *out)
{
    int i, base;

    for (i = strlen(path); i >= 0 && path[i] != ':' && path[i] != '\\'; i--) {
    }
    i++;
    base = i;
    strcpy(out, path);
    strcpy(out + i, "dwfinf");
    i += 6;
    strcpy(out + i++, "\\");
    strcpy(out + i, path + base);
    for (i = strlen(out); i >= 0 && out[i] != '.'; i--) {
    }
    strcpy(out + i, ".DWI");
}

int SHC_CDECL write_dwi(FILE *file)
{
    unsigned char buffer[20];
    int i, ret;

    buffer[0] = 0;
    buffer[1] = 'D';
    buffer[2] = 'I';
    buffer[3] = 'S';
    buffer[4] = 'A';
    for (i = 0; i < STAMP_BYTES; i++) {
        buffer[DWI_MARK_BYTES + i] = g_module_stamp[i];
    }
    ret = (int)fwrite(buffer, 1, DWI_MARK_BYTES + STAMP_BYTES, file);
    if (ret != DWI_MARK_BYTES + STAMP_BYTES) {
        return 1;
    }
    if ((short)g_source_count > 1) {
        ret = write_dwi_scopes(file);
        if (ret == 1) {
            return 1;
        }
    }
    buffer[0] = DWI_END;
    ret = (int)fwrite(buffer, 1, 1, file);
    if (ret != 1) {
        return 1;
    }
    return 0;
}

int SHC_CDECL write_dwi_scopes(FILE *file)
{
    unsigned char buffer[20];
    UNUSED_LOCAL(int idle);
    int ret;
    short count;
    asmsh_elf_scope *active_scope, *prev;

    buffer[0] = DWI_SCOPES;
    count = (short)g_source_count - 1;
    buffer[1] = (unsigned char)(count >> 8);
    buffer[2] = (unsigned char)count;
    ret = (int)fwrite(buffer, 1, 3, file);
    if (ret != 3) {
        return 1;
    }
    prev = g_elf_scope_head;
    active_scope = g_elf_scope_head;
    ret = 0;
    while (active_scope) {
        buffer[0] = active_scope->depth;
        buffer[1] = (unsigned char)((unsigned short)active_scope->file >> 8);
        buffer[2] = (unsigned char)((unsigned short)active_scope->file & 0xff);
        ret = (int)fwrite(buffer, 1, 3, file);
        if (ret != 3) {
            return 1;
        }
        prev = active_scope;
        active_scope = active_scope->child;
        if (!active_scope) {
            active_scope = prev->next;
            // R10's original tests active_scope before the loop that
            // tests it. Without the if, its code is 10 bytes shorter.
            if (!active_scope) {
                while (!active_scope) {
                    prev = prev->parent;
                    if (!prev) {
                        break;
                    }
                    active_scope = prev->next;
                }
            }
        }
    }
    return 0;
}
