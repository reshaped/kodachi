// The directives, by name, and what each does in each pass.
#include "asmsh_directive.h"
#include "asmsh_macro.h"
#include "asmsh_source.h"

// Both passes use the same name and size list with separate handlers.
asmsh_directive g_directives[] = {
#include "asmsh/directives.inc"
};

int g_directive_count = sizeof(g_directives) / sizeof(g_directives[0]);
