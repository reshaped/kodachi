// Synthetic #include line formatting for command-line -preinclude files.
#include "shcfrt_crt.h"
#include "shcfrt_lexer.h"

int SHC_CDECL format_preinclude_line(void)
{
    int len;

    len = 0;
    if (g_preinc_first_flag == 0 && g_preinc_cur != 0) {
        g_preinc_cur = g_preinc_cur->next;
    }
    g_preinc_first_flag = 0;
    if (g_preinc_cur != 0) {
        strcpy(g_input_line_buf, "#include \"");
        strcat(g_input_line_buf, g_preinc_cur->str);
        // The following strcat overwrites this NUL with '\n'. The final store
        // repeats the trailing NUL that strcat already wrote. The originals
        // make both stores. Without them, VC4.1 emits 216 bytes instead of
        // 254, and VC6 emits 192 instead of 211.
        g_input_line_buf[g_preinc_cur->len + 11] = '\0';
        strcat(g_input_line_buf, "\"\n");
        len = (int)g_preinc_cur->len + 12;
        g_input_line_buf[len] = '\0';
    }
    return len;
}
