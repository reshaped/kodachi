// The names of the files the assembler writes, and the opening of a file in
// binary mode.
#include "asmsh_file.h"
#include "asmsh_listing.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_sysrof.h"
#include "asmsh_tables.h"

#if defined(_MSC_VER)
// The originals take the process ID from Win32, and reach each path and
// name buffer here through the block that holds it.
unsigned long __stdcall GetCurrentProcessId(void);
#define stock_process_id GetCurrentProcessId

#define g_output_stem g_file_state.output_stem
#define g_output_length g_file_state.prefix_length
#define g_object_path g_file_state.object_path
#define g_listing_path g_file_state.listing_path
#define g_elf_temp_path g_file_state.elf_temp_path
#define g_line_temp_path g_file_state.line_temp_path
#define g_object_name g_file_state.object_name
#define g_listing_buffer g_file_state.listing_buffer
#define g_elf_temp_buffer g_file_state.input_filename
#define g_line_temp_buffer g_file_state.line_temp_buffer
#endif

// A temporary name is its letter, the process ID's last PID_DIGITS digits,
// then its suffix.
#define PID_DIGITS 5

void SHC_CDECL select_output_path(int kind)
{
    int i;
    unsigned char *extension;
    unsigned int pid;

    switch (kind) {
    case PATH_OBJECT:
        copy_bytes(g_output_stem, (unsigned char *)g_object_name,
                   g_output_length);
        extension = (unsigned char *)&g_object_name[g_output_length];
        copy_bytes(g_object_suffix, extension, SUFFIX_BYTES);
        g_object_path = (const unsigned char *)g_object_name;
        break;
    case PATH_LISTING:
        copy_bytes(g_output_stem, (unsigned char *)g_listing_buffer,
                   g_output_length);
        extension = (unsigned char *)&g_listing_buffer[g_output_length];
        copy_bytes(g_listing_suffix, extension, SUFFIX_BYTES);
        g_listing_path = g_listing_buffer;
        break;
    case PATH_PACKETS:
        pid = stock_process_id();
        g_elf_temp_buffer[0] = 'A';
        decimal_field(pid, PID_DIGITS, g_elf_temp_buffer + 1);
        for (i = 1; i < PID_DIGITS; i++) {
            if (g_elf_temp_buffer[i] == ' ') {
                g_elf_temp_buffer[i] = '0';
            }
        }
        copy_bytes(g_temp_suffix,
                   (unsigned char *)g_elf_temp_buffer + 1 + PID_DIGITS,
                   SUFFIX_BYTES);
        g_elf_temp_path = g_elf_temp_buffer;
        break;
    case PATH_LINES:
        pid = stock_process_id();
        g_line_temp_buffer[0] = 'B';
        decimal_field(pid, PID_DIGITS, g_line_temp_buffer + 1);
        for (i = 1; i < PID_DIGITS; i++) {
            if (g_line_temp_buffer[i] == ' ') {
                g_line_temp_buffer[i] = '0';
            }
        }
        copy_bytes(g_line_temp_suffix,
                   (unsigned char *)g_line_temp_buffer + 1 + PID_DIGITS,
                   SUFFIX_BYTES);
        g_line_temp_path = g_line_temp_buffer;
        break;
    case PATH_SPILLS:
    case PATH_SPILLS + 1:
    case PATH_SPILLS + 2:
    case PATH_SPILLS + 3:
        pid = stock_process_id();
        g_elf_temp_buffer[0] = (char)('C' + kind - PATH_SPILLS);
        decimal_field(pid, PID_DIGITS, g_elf_temp_buffer + 1);
        for (i = 1; i < PID_DIGITS; i++) {
            if (g_elf_temp_buffer[i] == ' ') {
                g_elf_temp_buffer[i] = '0';
            }
        }
        copy_bytes(g_spill_temp_suffix,
                   (unsigned char *)g_elf_temp_buffer + 1 + PID_DIGITS,
                   SUFFIX_BYTES);
        g_elf_temp_path = g_elf_temp_buffer;
        break;
    }
}

FILE *SHC_CDECL open_binary(const char *path, const char *mode)
{
    char full_mode[12];
    FILE *file;

    strcpy(full_mode, mode);
    strcat(full_mode, g_binary_suffix);
    // R10's original stores fopen's result before it returns it, which
    // VC4.0 at /Od does only for a local.
    file = fopen(path, full_mode);
    return file;
}
