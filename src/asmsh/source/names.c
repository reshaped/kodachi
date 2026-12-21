// The names of the files read, for a literal pool's reports.
#include "asmsh_diagnostic.h"
#include "asmsh_memory.h"
#include "asmsh_source.h"

void SHC_CDECL track_source_name(int kind, const char *name)
{
    asmsh_source_name *current;
    const char *src;
    int i;

    if (kind == NAME_PRIMARY || kind == NAME_INCLUDE || kind == NAME_MAPPED) {
        src = name;
        current = (asmsh_source_name *)pool_alloc(sizeof(*current));
        if (!current) {
            report_error(ASMSH_MEMORY_OVERFLOW_950, NULL);
        }
        current->kind = (char)kind;
        current->path[PATH_LIMIT] = 0;
        current->next = NULL;
        for (i = 0; i < PATH_LIMIT; i++) {
            current->path[i] = *src;
            if (!*src) {
                break;
            }
            src++;
        }
        if (!g_source_names) {
            current->parent = NULL;
            g_source_names = current;
            g_source_name = current;
            g_source_name_tail = current;
        } else {
            if (kind == NAME_PRIMARY) {
                current->parent = NULL;
            } else {
                current->parent = g_source_name;
            }
            g_source_name_tail->next = current;
            g_source_name = current;
            g_source_name_tail = current;
        }
    } else {
        current = g_source_name;
        for (;;) {
            current = current->parent;
            if (!current) {
                break;
            }
            if (current->kind != NAME_MAPPED) {
                break;
            }
        }
        if (current) {
            g_source_name = current;
        }
    }
}
