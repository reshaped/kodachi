// The registers that a resolved address names. Each native guard refuses what
// the original would run past.
#include "shcasm_crt.h"
#include "shcasm_superscalar.h"

#define MOST_REGISTERS 64
#define LAST_NAME_CHAR 10
#define LONGEST_EXPR 127

signed char SHC_CDECL scan_superscalar_registers(const char *expr,
                                                 char names[64][12])
{
    signed char i;
    signed char j;
    signed char count;

    for (count = 0; count < MOST_REGISTERS; count++) {
        names[count][0] = 0;
    }
#if !defined(_MSC_VER)
    if (expr == 0 || strlen(expr) > LONGEST_EXPR) {
        return 0;
    }
#endif
    // The originals clear the two together. With i cleared in the for instead,
    // every release differs.
    count = i = 0;
    for (; SHCASM_SS_HAS_CHAR(expr[i]); i++) {
        if (expr[i] == '<') {
#if !defined(_MSC_VER)
            if (count >= MOST_REGISTERS) {
                return 0;
            }
#endif
            j = 0;
            while (expr[i] != '>') {
#if !defined(_MSC_VER)
                if (expr[i] == 0 || j >= LAST_NAME_CHAR) {
                    return 0;
                }
#endif
                names[count][j] = expr[i];
                j++;
                i++;
            }
            names[count][j] = expr[i];
            j++;
            names[count][j] = 0;
            count++;
        } else if (expr[i] == '@' && i != 0) {
            return 0;
        }
    }
    return count;
}
