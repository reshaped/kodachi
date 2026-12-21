// The members that INPUT names in a library, found by name in the library's
// module entries.
#include "lnk_crt.h"
#include "lnk_driver.h"
#include "lnk_elf.h"
#include "lnk_io.h"
#include "lnk_library.h"
#include "lnk_tables.h"
#include "lnk_types.h"

// A library's module entry as select_library_inputs keeps it: its block and
// its counted name.
typedef struct lnk_selected_member {
    unsigned short block;
    char name[254]; // The counted name, up to NAME_LIMIT bytes, then a 0.
} lnk_selected_member;

// VC4.1 builds R10's select_library_inputs only with copy_selected and the
// R10 locals below. R26's locals and inline loop make it keep path in EDI
// instead of a stack slot, and shrink the function from 855 bytes to 788.
// VC5.0 builds R26's code only from R26's locals and loop. R10's make it
// read the block number with MOVZX, where R26 clears EAX and EDX and loads
// AL and DL.
#if SHC_VC4
static SHC_INLINE void copy_selected(unsigned char **src,
                                     lnk_selected_member *entries, int i, int n)
{
    int j, k;
    for (j = 1, k = MODULE_ENTRY_NAME_OFFSET + 1; n >= j; ++j, ++k) {
        entries[i].name[j] = (char)(*src)[k];
    }
    entries[i].name[j] = 0;
}
#endif

int SHC_CDECL select_library_inputs(int first, int *indexed)
{
#if SHC_VC4
    const char *path, *name;
    unsigned char *p;
    unsigned short number;
    lnk_selected_member *item;
    int n, count, status, i, j, failed, low;
    lnk_selected_member *entries;
    int high, mid, result;
#else
    lnk_selected_member *entries;
    const char *path, *name;
    unsigned char *p;
    int number;
    int n, k;
    int status, count, i, j, failed, low, high, mid, result;
#endif

    i = first;
    g_inputs = g_input_table;
    path = g_string_table + g_inputs[i].name;
    g_record_file = stock_fopen(path, g_elf_read_mode);
    if (!g_record_file) {
        report_error(LNK_CANNOT_OPEN, path, 0, 0);
        fatal_exit();
    }
    g_library_pos = 0;
    g_library_end = 0;
    status = library_header(&p);
    if (status) {
        report_error(status, path, 0, 0);
        fatal_exit();
    }
    if (p[0] & LIBRARY_REFUSED) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
        fatal_exit();
    }
    *indexed = (p[0] >> LIBRARY_INDEXED_BIT) & 1;
    count = (p[LIBRARY_MODULES_OFFSET] << 8) + p[LIBRARY_MODULES_OFFSET + 1];
    if (!count) {
        report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
        fatal_exit();
    }
#if SHC_VC4
    // R10's original loads the module count again for the allocation.
    // VC4.1 does so only through the volatile read. A plain read makes it
    // load count once into EDI and copy it to EAX. VC5.0 builds R26's code
    // only from the plain read, which keeps count in ESI.
    entries = stock_malloc(sizeof(*entries) * *(volatile int *)&count);
#else
    entries = stock_malloc(sizeof(*entries) * count);
#endif
    if (!entries) {
        report_error(LNK_MEMORY_OVERFLOW, 0, 0, 0);
        fatal_exit();
    }
    stock_fseek(g_record_file, MODULE_ENTRIES_OFFSET, FILE_START);
    i = 0;
    while (i < count) {
        status = library_module(&p);
        if (status) {
#if !defined(_MSC_VER)
            // The originals exit here and below with entries still
            // allocated. The native build frees them first.
            stock_free(entries);
#endif
            report_error(status, path, 0, 0);
            fatal_exit();
        }
        number = p[MODULE_ENTRY_BLOCK_OFFSET] * 256 +
                 p[MODULE_ENTRY_BLOCK_OFFSET + 1];
#if SHC_VC4
        item = entries + i;
        item->block = (unsigned short)number;
        if (p[MODULE_ENTRY_NAME_OFFSET] > NAME_LIMIT) {
            n = NAME_LIMIT;
        } else {
            n = p[MODULE_ENTRY_NAME_OFFSET];
        }
        item->name[0] = (char)n;
        copy_selected(&p, entries, i, n);
#else
        entries[i].block = (unsigned short)number;
        n = p[MODULE_ENTRY_NAME_OFFSET] > NAME_LIMIT
                ? NAME_LIMIT
                : p[MODULE_ENTRY_NAME_OFFSET];
        entries[i].name[0] = (char)n;
        for (j = 1, k = MODULE_ENTRY_NAME_OFFSET + 1; j <= n; ++j, ++k) {
            entries[i].name[j] = (char)p[k];
        }
        entries[i].name[j] = 0;
#endif
        ++i;
    }
    if (g_library_pos != g_library_end) {
#if !defined(_MSC_VER)
        stock_free(entries);
#endif
        report_error(LNK_ILLEGAL_FILE_FORMAT, path, 0, 0);
        fatal_exit();
    }
    if (stock_fclose(g_record_file) == -1) {
#if !defined(_MSC_VER)
        stock_free(entries);
#endif
        report_error(LNK_CANNOT_CLOSE, path, 0, 0);
        fatal_exit();
    }
    failed = -1;
    i = first;
    while (i != -1) {
#if SHC_VC4
        // VC4.1 builds R10's code only with low cleared first. Cleared after
        // name, low makes it form name before the first low <= high test.
        // It then holds g_inputs in EDX and g_string_table in EBX, where R10
        // has EBX and ESI. VC5.0 builds R26's code only with low cleared
        // after name. Cleared first, low makes it drop a load of EAX from
        // [ESP+0x14] and load EDI from [ESP+0x28] elsewhere.
        low = 0;
#endif
        high = count - 1;
        name = g_string_table + g_inputs[i].member + 1;
#if !SHC_VC4
        low = 0;
#endif
        while (low <= high) {
            mid = (low + high) >> 1;
            result = strcmp(name, entries[mid].name + 1);
            if (result > 0) {
                low = mid + 1;
            } else if (result != 0) {
                high = mid - 1;
            } else {
                g_inputs[i].position = entries[mid].block << BLOCK_SHIFT;
                for (j = 0; j < DATE_SIZE; ++j) {
                    g_inputs[i].date[j] = g_library_date[j];
                }
                break;
            }
        }
        if (low > high) {
            failed = i;
            break;
        }
        i = g_inputs[i].index;
    }
    stock_free(entries);
    return failed;
}
