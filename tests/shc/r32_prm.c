// Test the request reader. read_cmn_header must take the 32-bit
// Windows header SHCPRM writes, on any host. read_cmn_file must read a
// whole request with the native header, and check its banner.
#include "shc_cmn_phase.h"
#include "shc_types.h"
#include <assert.h>

void read_cmn_header(shc_cmn_info *info, shc_file *fp);
void read_cmn_section_list(shc_cmn_section **head, shc_file *fp);
shc_cmn_info *read_cmn_file(short phase_mode, const char *path);
shc_cmn_info *g_cmn_info, *g_pending_cmn_info;
char g_mode_rb[] = "rb", g_shc_version_str[] = "version",
     g_shc_copyright_str[] = "copyright";
char *g_cmn_path;
short g_cmn_version_mismatch, g_cpp_info_size, g_cmn_info_size;
shc_file *g_cmn_trailing_fp;

// The sizes of the .cmn header and section record SHCPRM writes on
// Windows. They are written out, not taken from SHC_CMN_HEADER_SIZE and
// SHC_CMN_SECTION_SIZE, so that a change to either layout fails here.
#if SHC_RELEASE >= 5101
#define WINDOWS_HEADER_SIZE 0x17c
#define WINDOWS_SECTION_SIZE 0x24
#elif SHC_RELEASE == 5032
#define WINDOWS_HEADER_SIZE 0x178
#define WINDOWS_SECTION_SIZE 0x20
#else
#define WINDOWS_HEADER_SIZE 0x174
#define WINDOWS_SECTION_SIZE 0x20
#endif

static shc_file source;
static unsigned char stream[2048];
static size_t used, cursor;
static int closed, reported, exited;
static void *allocated[64];
static size_t allocations;

static void put(const void *data, size_t n)
{
    assert(used + n <= sizeof(stream));
    memcpy(stream + used, data, n);
    used += n;
}

static void put_short(short n)
{
    put(&n, sizeof(n));
}

static void put_string(const char *s)
{
    short size = (short)(strlen(s) + 1);
    put_short(size);
    put(s, (size_t)size);
}

void *stock_malloc(int size)
{
    assert(allocations < sizeof(allocated) / sizeof(allocated[0]));
    return allocated[allocations++] = malloc((size_t)size);
}

shc_file *stock_fopen(const char *path, const char *mode)
{
    assert(!strcmp(path, "stage.cmn") && !strcmp(mode, "rb"));
    return &source;
}

int stock_fclose(shc_file *fp)
{
    assert(fp == &source && !g_cmn_info && g_pending_cmn_info);
#if SHC_RELEASE >= 5032
    assert(!strcmp(g_pending_cmn_info->temp_id, "id"));
#endif
    closed++;
    return 0;
}

int read_cmn_bytes(shc_file *fp, void *buf, unsigned int n)
{
    assert(fp == &source);
    if (cursor == used) {
        return 0;
    }
    assert(cursor + n <= used);
    memcpy(buf, stream + cursor, n);
    cursor += n;
    return (int)n;
}

int write_cmn_bytes(shc_file *fp, const void *buf, int n)
{
    (void)fp;
    (void)buf;
    (void)n;
    abort();
}

shc_file *open_temp_file(void)
{
    abort();
}

short report_cmn_message(const char *file, int line, int code,
                         const char *extra)
{
    assert(closed == 1 && g_cmn_info == g_pending_cmn_info);
    assert(!strcmp(file, "unit.c") && !line && !extra && code == 3307);
    reported++;
    return 0;
}

// Count the exit and return, so that read_cmn_file finishes after it.
void stock_exit(int status)
{
    assert(reported == 1 && status == 9);
    exited++;
}

// Feed read_cmn_header a 32-bit Windows header. Its bytes must reach
// the fields they stand for.
static void check_wire_header(void)
{
    shc_cmn_info info;
    short optimize = 1;
    short debug = 0x1234;
    int driver_flags = 0x104;
    unsigned int nodes = 0x89abcdefU;
    unsigned char wire[WINDOWS_HEADER_SIZE];

    used = cursor = 0;
    memset(wire, 0, sizeof(wire));
    memcpy(wire + 0x004, &optimize, sizeof(optimize));
    memcpy(wire + 0x016, &debug, sizeof(debug));
    memcpy(wire + 0x124, &driver_flags, sizeof(driver_flags));
    wire[0x006] = 3;
    wire[0x008] = 132;
    wire[0x018] = 2;
    wire[0x02a] = 1;
    wire[0x037] = 6;
    wire[0x044] = 53;
    wire[0x0ac] = 27;
    wire[0x0b4] = 45;
    wire[0x0d0] = 16;
    wire[0x0e8] = 13;
    memcpy(wire + 0x0f0, "12 Mar", 7);
    wire[0x110] = 7;
    wire[0x128] = 32;
    wire[0x13c] = 8;
    wire[0x148] = 1;
    wire[0x14a] = 1;
    wire[0x14c] = 3;
    wire[0x150] = 4;
    wire[0x15a] = 1;
    wire[0x15b] = 2;
    memcpy(wire + 0x164, &nodes, sizeof(nodes));
    wire[0x168] = 0x68;
    wire[0x169] = 0x69;
    wire[0x16a] = 0x6a;
    wire[0x16b] = 0x6b;
#if SHC_RELEASE >= 5101
    wire[0x178] = 3;
    wire[0x179] = 4;
#endif
    put(wire, sizeof(wire));
    g_cmn_info_size = (short)sizeof(wire);
    read_cmn_header(&info, &source);
    assert(cursor == used && info.message_all == 1);
    assert(info.optimize == optimize && info.driver_flags == driver_flags);
    assert(info.cpp_mode == 1 && info.language == 2);
    assert(info.list_flags == 3 && info.list_width == 132 && info.cpu == 2);
    assert(info.little_endian == 1 && info.fpu_flags == 6);
    assert(info.max_symbols == 53 && info.label_count == 27);
    assert(info.initial_symbol_count == 45 && info.source_lines == 16 &&
           info.extdef_count == 13);
    assert(!strcmp(info.timestamp, "12 Mar") && info.aux_count == 7);
    assert(info.extra_frt == 32 && info.extra_assembler == 8);
    assert(info.double_as_float == 1 && info.nestinline == 3 &&
           info.global_reg_mask == 4);
    assert(info.debug_enabled == debug && info.total_inline_nodes == nodes);
    assert(info.search_src_dir == 0x68 && info.errorpath == 0x69);
    assert(info.iop_enabled == 0x6a && info.dwi_enabled == 0x6b);
#if SHC_RELEASE >= 5101
    assert(info.structreg == 3 && info.case_mode == 4);
#endif
}

// SHCPRM writes the fixed Windows record even with native pointers.
// Only a nonempty suffix adds bytes after it.
static void put_section(short id, const char *suffix)
{
    int i;
    size_t len = strlen(suffix);

    put_short(id);
    put_short((short)len);
    for (i = 4; i < WINDOWS_SECTION_SIZE; i += 2) {
        put_short(0);
    }
    if (len) {
        put(suffix, len + 1);
    }
}

// The 32-bit suffix pointer precedes the sizes. The two pointers
// after them must never enter the size or alignment arrays.
static void check_wire_section(void)
{
    shc_cmn_section *section;
    unsigned char *wire;
    static const int sizes[] = {101, 102, 103, 104};

    used = cursor = 0;
    put_short(1);
    wire = stream + used;
    put_section(7, "abc");
    memcpy(wire + 8, sizes, sizeof(sizes));
    memset(wire + WINDOWS_SECTION_SIZE - 8, 0x55, 8);
#if SHC_RELEASE >= 5101
    memcpy(wire + 24, "\x04\x02\x01\x08", 4);
#endif
    g_cmn_info_size = WINDOWS_HEADER_SIZE;
    read_cmn_section_list(&section, &source);
    assert(cursor == used && !section->next && !section->aux);
    assert(!strcmp(section->name, "abc"));
    assert(!memcmp(section->sizes, sizes, sizeof(sizes)));
#if SHC_RELEASE >= 5101
    assert(!memcmp(section->alignment, wire + 24, 4));
#endif
    while (allocations) {
        free(allocated[--allocations]);
    }
}

// Read a complete request in control mode. mismatch says whether its
// banner must raise a diagnostic. The reader consumes only the first
// of the optional trailer's two bytes.
static void check_request(int preprocess_only, int browser, const char *title,
                          const char *copyright, int mismatch, int trailer)
{
    static const unsigned char inline_c[] = {1, 2, 3, 4, 1, 6, 7, 0, 0, 0, 0};
    static const unsigned char inlasm[] = {2, 3, 4, 5, 0, 7, 8, 9, 10, 11, 12};
    static const unsigned char switch_record[] = {3, 4,  5,  6,  7,  8,
                                                  9, 10, 11, 12, 13, 14};
    shc_cmn_info header, *info;
    shc_cmn_section *section;
    struct shc_cmn_cpp_info cpp;
    int i;

    used = cursor = 0;
    closed = reported = exited = 0;
    g_pending_cmn_info = g_cmn_info = 0;
    memset(&header, 0, sizeof(header));
    memset(&cpp, 0, sizeof(cpp));
    cpp.preprocessor = (unsigned char)preprocess_only;
    cpp.browser = (unsigned char)browser;
    put_short((short)sizeof(header));
    put(&header, sizeof(header));
    // SHCPRM writes these 30 strings before any lists. Keep the working
    // listing distinct from its destination and binary diagnostics
    // distinct from the file of formatted messages.
    put_short(30);
    put_string("unit.c");
    put_string("working.lst");
    put_string("unit.obj");
    put_string("P");
    put_string("C");
    put_string("D");
    put_string("B");
    put_string("unit.msg");
    put_string("unit.ila");
    for (i = 9; i < 23; ++i) {
        put_short(0);
    }
    put_string("unit.asl");
    put_string("unit.lit");
    put_string("unit.log");
    put_string("final.lst");
    put_string("errors.txt");
    put_string(title);
    put_string(copyright);
    put_short(2);
    put_section(7, "ab");
    put_section(8, "");
    put_short(1);
    put_string("Z=23");
    put_short(1);
    put_string("inc/");
    put_short(1);
    put_string("hdr.h");
    put_short(1);
    put_short(9);
    put_string("unit.c");
    put_short(1);
    put(inline_c, sizeof(inline_c));
    put_short(1);
    put(inlasm, sizeof(inlasm));
    put_short(1);
    put(switch_record, sizeof(switch_record));
    // The stored pointers are zero. The five strings supply their values.
    put_short((short)sizeof(cpp));
    put(&cpp, sizeof(cpp));
    put_short(5);
    put_string("unit.tkn");
    put_string("unit.id");
    put_string("unit.pp");
    put_string("unit.dtb");
    put_short(0);
    put_string("tail");
    put_string("unit.iop");
    put_string("unit.dwi");
#if SHC_RELEASE >= 5032
    put_string("id");
#endif

    if (trailer) {
        put("ab", 2);
    }
    g_cmn_trailing_fp = &source;
    info = read_cmn_file(SHC_CMN_CONTROL, "stage.cmn");
    assert(info == g_cmn_info && info == g_pending_cmn_info && closed == 1);
    assert(cursor == used - (trailer ? 1 : 0));
    assert(!g_cmn_trailing_fp && info->phase_mode == 5 &&
           !strcmp(g_cmn_path, "stage.cmn"));
    assert(!strcmp(info->list_path, "working.lst"));
    assert(!strcmp(info->list_output_path, "final.lst"));
    assert(!strcmp(info->output_path, "unit.obj"));
    assert(!strcmp(info->sec_program, "P") && !strcmp(info->sec_const, "C"));
    assert(!strcmp(info->sec_data, "D") && !strcmp(info->sec_bss, "B"));
    assert(!strcmp(info->msg_path, "unit.msg") &&
           !strcmp(info->err_file, "errors.txt"));
    assert(!strcmp(info->ila_path, "unit.ila") && !info->ilb_path &&
           !info->asb_path);
    assert(!strcmp(info->asl_path, "unit.asl") &&
           !strcmp(info->lit_path, "unit.lit"));
    assert(!strcmp(info->log_path, "unit.log"));
    assert(info->cpp_info && info->cpp_info->preprocessor == preprocess_only);
    assert(info->cpp_info->browser == browser);
    assert(!strcmp(info->cpp_info->tkn_path, "unit.tkn"));
    assert(!strcmp(info->cpp_info->id_path, "unit.id"));
    assert(!strcmp(info->cpp_info->preprocessor_path, "unit.pp"));
    assert(!strcmp(info->cpp_info->dtb_path, "unit.dtb") &&
           !info->cpp_info->path_14);
    assert(!strcmp(info->list_bin_path, "tail"));
#if SHC_RELEASE >= 5032
    assert(!strcmp(info->temp_id, "id"));
#endif
    assert(!strcmp(info->iop_path, "unit.iop") &&
           !strcmp(info->dwi_path, "unit.dwi"));
    section = info->section_list;
    assert(section && section->kind == 7 && !section->aux);
    assert(section->name_len == 2 && !strcmp(section->name, "ab"));
    section = section->next;
    assert(section && section->kind == 8 && !section->aux);
    assert(!section->name_len && !section->name && !section->next);
    assert(!strcmp(info->macro_options->str, "Z=23"));
    assert(!strcmp(info->include_dirs->str, "inc/"));
    assert(!strcmp(info->preincludes->str, "hdr.h") &&
           info->preincludes->len == 5);
    assert(info->file_tags->tag == 9 && info->file_tags->len == 7);
    assert(!strcmp(info->file_tags->name, "unit.c"));
    assert(info->inline_list->automatic == 1 &&
           info->inline_list->sym_id == 0x0706);
    assert(info->inlasm_list->body_offset == 0x05040302);
    assert(info->inlasm_list->asm_size == 0x0c0b0a09);
    assert(info->switch_positions->file_offset == 0x06050403);
    assert(info->switch_positions->switch_id == 0x0a090807);
    assert(info->switch_positions->label_id == 0x0e0d0c0b);
    assert(g_cmn_version_mismatch == mismatch && reported == mismatch &&
           exited == mismatch);
    while (allocations) {
        free(allocated[--allocations]);
    }
}

int main(void)
{
    check_wire_header();
    check_wire_section();
    check_request(0, 0, "version", "copyright", 0, 0);
    check_request(0, 0, "version", "copyright", 0, 1);
    check_request(0, 0, "old", "copyright", 1, 0);
    check_request(0, 1, "version", "old", 1, 0);
    check_request(1, 0, "old", "old", 0, 0);
    return 0;
}
