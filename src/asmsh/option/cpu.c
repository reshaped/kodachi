// The CPU that -CPU names, and the one that SHCPU does.
#include "asmsh_diagnostic.h"
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_tables.h"

int SHC_CDECL parse_cpu_option(void)
{
    char value[OPTION_ROOM(256)];
    int result, cpu;

    if (*g_option_cursor != '=') {
        return MALFORMED_OPTION;
    }
    g_option_cursor++;
    result = scan_option_arg(SCAN_WORD, g_option_cursor, 256, value, 1);
    if (!result) {
        return MALFORMED_OPTION;
    }
    g_option_cursor += result;
    cpu = CPU_SH1;
    switch (result) {
    case 3:
        result = compare_name(g_cpu_sh1, value, 3, 1);
        cpu = CPU_SH1;
        if (!result) {
            break;
        }
        result = compare_name(g_cpu_sh2, value, 3, 1);
        cpu = CPU_SH2;
        if (!result) {
            break;
        }
        result = compare_name(g_cpu_sh3, value, 3, 1);
        cpu = CPU_SH3;
        if (!result) {
            break;
        }
        result = compare_name(g_cpu_sh4, value, 3, 1);
        cpu = CPU_SH4;
        break;
    case 4:
        result = compare_name(g_cpu_7000, value, 4, 1);
        cpu = CPU_SH1;
        if (!result) {
            break;
        }
        result = compare_name(g_cpu_7600, value, 4, 1);
        cpu = CPU_SH2;
        if (!result) {
            break;
        }
        result = compare_name(g_cpu_sh3e, value, 4, 1);
        cpu = CPU_SH3E;
        if (!result) {
            break;
        }
        result = compare_name(g_cpu_sh2e, value, 4, 1);
        cpu = CPU_SH2E;
        break;
    case 5:
        result = compare_name(g_cpu_shdsp, value, 5, 1);
        cpu = CPU_SHDSP;
        break;
    case 6:
        result = compare_name(g_cpu_sh3dsp, value, 6, 1);
        cpu = CPU_SH3DSP;
        break;
    }
    if (!result) {
        g_cpu_option = (unsigned char)cpu;
        select_cpu(cpu);
        return 0;
    } else {
        return MALFORMED_OPTION;
    }
}

void SHC_CDECL apply_shcpu(void)
{
    int cpu, result;
    char *cpu_name;

    if (!(signed char)g_cpu_settled && !(signed char)g_cpu_option) {
        cpu_name = getenv(g_cpu_environment);
        if (cpu_name) {
            result = lookup_cpu(&cpu, cpu_name);
            if (!result) {
                select_cpu(cpu);
            } else {
                report_error(ASMSH_ILLEGAL_ENVIRONMENT_VARIABLE, NULL);
            }
        }
    }
}
