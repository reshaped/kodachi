// A path made absolute: expand_path, for the names that options and messages
// give, and absolute_path, for the source files' records.
#if defined(_MSC_VER)
// The originals call the C runtime's own names.
#define stock_getcwd _getcwd
#define stock_getdcwd _getdcwd
#endif
#include "asmsh_option.h"
#include "asmsh_sysrof.h"
#include <ctype.h>

#define ABSOLUTE_FUNCTION expand_path
#define ABSOLUTE_DONE 0
#define ABSOLUTE_FAILED 1
#include "absolute_path.inc"

#define ABSOLUTE_FUNCTION absolute_path
#define ABSOLUTE_DONE 1
#define ABSOLUTE_FAILED 0
#include "absolute_path.inc"
