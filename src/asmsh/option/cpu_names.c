// The target CPU, and the CPU that a name spells.
#include "asmsh_memory.h"
#include "asmsh_option.h"
#include "asmsh_tables.h"

void SHC_CDECL select_cpu(int cpu)
{
    switch (cpu) {
    case CPU_SH1:
        g_cpu = CPU_SH1;
        break;
    case CPU_SH2:
        g_cpu = CPU_SH2;
        break;
    case CPU_SH3:
        g_cpu = CPU_SH3;
        break;
    case CPU_SHDSP:
        g_cpu = CPU_SHDSP;
        break;
    case CPU_SH3E:
        g_cpu = CPU_SH3E;
        break;
    case CPU_SH4:
        g_cpu = CPU_SH4;
        break;
    case CPU_SH2E:
        g_cpu = CPU_SH2E;
        break;
    case CPU_SH3DSP:
        g_cpu = CPU_SH3DSP;
        break;
    }
}

int SHC_CDECL lookup_cpu(int *cpu, char *name)
{
    char *p;
    int first_zero = 0, second_zero = 0;
    int length;
    int status;
#if !defined(_MSC_VER)
    char copy[7];
#endif

    // R10's original stores the two zeros, which nothing reads.
    (void)first_zero;
    (void)second_zero;
    // The length leaves out blanks, but each comparison reads the name
    // from its first byte.
    length = 0;
    p = name;
    while (*p) {
        if (*p != ' ' && *p != '\t') {
            length++;
        }
        p++;
    }
#if !defined(_MSC_VER)
    // The comparisons put up to 6 bytes in upper case, past a short name's
    // terminator. The native build compares a copy padded to 6 bytes.
    strncpy(copy, name, 6);
    copy[6] = 0;
    name = copy;
#endif
    *cpu = 0;
    status = 1;
    // A name of each length is compared with every name that long or
    // longer, and the last comparison is the result.
    switch (length) {
    case 3:
        status = compare_name(g_shcpu_sh1, name, 3, 1);
        if (!status) {
            *cpu = CPU_SH1;
            break;
        }
        status = compare_name(g_shcpu_sh2, name, 3, 1);
        if (!status) {
            *cpu = CPU_SH2;
            break;
        }
        status = compare_name(g_shcpu_sh3, name, 3, 1);
        if (!status) {
            *cpu = CPU_SH3;
            break;
        }
        status = compare_name(g_shcpu_sh4, name, 3, 1);
        if (!status) {
            *cpu = CPU_SH4;
            break;
        }
        // fall through
    case 4:
        status = compare_name(g_shcpu_7000, name, 4, 1);
        if (!status) {
            *cpu = CPU_SH1;
            break;
        }
        status = compare_name(g_shcpu_7600, name, 4, 1);
        if (!status) {
            *cpu = CPU_SH2;
            break;
        }
        status = compare_name(g_shcpu_sh3e, name, 4, 1);
        if (!status) {
            *cpu = CPU_SH3E;
            break;
        }
        status = compare_name(g_shcpu_sh2e, name, 4, 1);
        if (!status) {
            *cpu = CPU_SH2E;
            break;
        }
        // fall through
    case 5:
        status = compare_name(g_shcpu_shdsp, name, 5, 1);
        if (!status) {
            *cpu = CPU_SHDSP;
            break;
        }
        // fall through
    case 6:
        status = compare_name(g_shcpu_sh3dsp, name, 6, 1);
        if (!status) {
            *cpu = CPU_SH3DSP;
            break;
        }
        break;
    }
    return status;
}
