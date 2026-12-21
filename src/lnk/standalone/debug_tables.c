// The tables that select_debug_format reads: the debug mode, and the writer
// for each kind of link.
#include "lnk_driver.h"

// The debug mode, indexed by g_enable_sdebug and then by g_debug. Without
// SDEBUG it is 0 after DEBUG, and 1 after NODEBUG or neither. Under SDEBUG it
// is 2, whatever DEBUG says.
const int g_debug_modes[2][DEBUG_SETTINGS] = {
#include "lnk/debug_modes.inc"
};

// The writer for a link. The first index is 1 under FORM=R. The second is
// g_rof_formats less 1, the link's mask of object formats seen. A row holds a
// writer per output format and debug mode. Cell (g_format - 1) * DEBUG_MODES +
// mode holds that pair's, and the tenth is unused. A 0 is no writer, and any
// other cell a g_debug_format.
const int g_debug_tables[2][7][10] = {
#include "lnk/debug_tables.inc"
};
