// message_text searches the rows in code order, skipping the sentinel.
// An unknown code uses the last searchable row, code 990.
#include "asmsh_diagnostic.h"

const asmsh_message g_messages[] = {
#include "asmsh/messages.inc"
};

short g_message_count = sizeof(g_messages) / sizeof(g_messages[0]) - 1;
