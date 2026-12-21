// The ROM command's action. It has a file of its own because VC4.1 builds
// R10's original here. Below commands.c's other commands, with the counts of
// names that build them, it keeps offset in EBP and n in EBX. The original
// keeps offset in EBX and n in EBP.
#include "lnk_command.h"
#include "lnk_io.h"
#include "lnk_tables.h"

// The source argument's value. R10's original keeps the argument's byte
// offset across resize_table. It loads the value with the reloaded
// g_arguments as the base and the offset as the index. VC4.1 builds that
// from this integer sum. From g_arguments[i], or from a char pointer's sum,
// it swaps the base and the index.
#if SHC_VC4
#define ROM_SOURCE_VALUE (*(int *)(offset + (unsigned long)&g_arguments->value))
#else
#define ROM_SOURCE_VALUE (g_arguments[i].value)
#endif

int SHC_CDECL command_rom(void)
{
    int saved, added, i, n;
#if SHC_VC4
    int offset;
#endif

    saved = g_rom_pair_count;
    added = 0;
    for (i = 0; g_arguments[i].tag != LNK_TAG_END; ++i) {
        if (g_rom_pair_count >= LNK_ROM_PAIR_LIMIT) {
            report_error(LNK_TOO_MANY_ROMS, 0, 0, 0);
            g_rom_pair_count = saved;
            resize_table(LNK_ROM_TABLE, -added);
            return LNK_REJECTED;
        }
#if SHC_VC4
        offset = i * sizeof(*g_arguments);
#endif
        if (!duplicate_rom(ROM_SOURCE, ROM_SOURCE_VALUE)) {
            n = resize_table(LNK_ROM_TABLE, 1);
            g_rom_pairs = g_rom_table;
            g_rom_pairs[n].source = ROM_SOURCE_VALUE;
            ++i;
            if (!duplicate_rom(ROM_DESTINATION, g_arguments[i].value)) {
                g_rom_pairs[n].destination = g_arguments[i].value;
                ++g_rom_pair_count;
                ++added;
            } else {
                g_names = g_string_table;
                report_error(LNK_DUPLICATE_SECTION_NAME,
                             g_names + g_arguments[i].value + 1, 0, 0);
                resize_table(LNK_ROM_TABLE, -1);
            }
        } else {
            g_names = g_string_table;
            report_error(LNK_DUPLICATE_SECTION_NAME,
                         g_names + g_arguments[i].value + 1, 0, 0);
            ++i;
        }
    }
    return 0;
}
