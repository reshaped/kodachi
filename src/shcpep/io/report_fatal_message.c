// report_compiler_message for callers with no extra text.
#include "shcpep_io.h"

void SHC_CDECL report_fatal_message(short filno, short linno, short msgno)
{
    report_compiler_message(filno, linno, msgno, 0, 0);
}
