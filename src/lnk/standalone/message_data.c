// report_error uses its code as a direct index, including empty slots.
#include "lnk_io.h"
const char *g_messages[LNK_MESSAGE_COUNT] = {
#include "lnk/messages.inc"
};
