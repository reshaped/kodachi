// parse_command_arguments starts at row zero of a command's syntax list.
// Each row gives a field tag, the states for a match and a miss, and
// whether to ignore the field. A single LNK_TAG_NOTHING row accepts
// commands with no arguments.
#include "lnk_command.h"

#include "lnk/syntax.inc"

// The commands, in the order of their numbers. An option can name only those
// up to LNK_LAST_OPTION. lookup_command takes the first match in this
// order.
const lnk_command g_commands[] = {
#include "lnk/commands.inc"
};

// The commands under -WS=, by the same indexes and functions. Their syntax
// also takes paths and module names in quotes.
const lnk_command g_ws_commands[] = {
#include "lnk/ws_commands.inc"
};

// The -WS= option, whose one field is the rest of the line. SUBCOMMAND's
// function opens it as the file of commands.
const lnk_command g_ws_command = {
#include "lnk/ws_command.inc"
};
const char g_ws_switches[2][5] = {
#include "lnk/ws_switches.inc"
};
