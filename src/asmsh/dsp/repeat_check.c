// The second pass's checks of a REPEAT loop.
#include "asmsh_diagnostic.h"
#include "asmsh_dsp.h"

int SHC_CDECL check_repeat_range(asmsh_repeat_loop *loop)
{
    int failed = 0;

    if (loop->state >= LOOP_OPEN && loop->state <= LOOP_INSIDE) {
        report_error(ASMSH_ILLEGAL_SYMBOL, NULL);
        failed = 1;
    }
    if (!loop->state && loop->range == RANGE_REVERSED) {
        report_error(ASMSH_ILLEGAL_SYMBOL, NULL);
        failed = 1;
    }
    if (!loop->state && loop->range == RANGE_ON_DIRECTIVE) {
        report_error(ASMSH_ILLEGAL_SYMBOL, NULL);
        failed = 1;
    }
    if (!loop->state && loop->range == RANGE_UNPRECEDED) {
        failed = 1;
    }
    // The originals compare the count unsigned.
    if ((unsigned int)loop->statements <= SHORT_LOOP) {
        if (!loop->state && !loop->range &&
            (loop->kinds[0] == TRACK_DATA || loop->kinds[0] == TRACK_ORIGIN)) {
            report_error(ASMSH_ILLEGAL_DATA_BEFORE_REPEAT_LOOP, NULL);
            failed = 1;
        } else if (!loop->state && !loop->range &&
                   loop->kinds[0] == TRACK_ALIGNMENT && loop->gap == 1) {
            report_error(ASMSH_ILLEGAL_DATA_BEFORE_REPEAT_LOOP, NULL);
            failed = 1;
        }
    }
    if (loop->range == RANGE_EMPTY) {
        report_error(ASMSH_NO_INSTRUCTION_IN_REPEAT_LOOP, NULL);
        failed = 1;
    }
    if (loop->range != RANGE_EMPTY && loop->state == LOOP_AT_END) {
        report_error(ASMSH_NO_INSTRUCTION_IN_REPEAT_LOOP, NULL);
        failed = 1;
    }
    return failed;
}
