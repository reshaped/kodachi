// The .dwi file the debugger reads, from R31 on: its DISP header, a record
// for each edge of the include tree, and the closing zero.
#include "shcprep_driver.h"
#include "shcprep_memory.h"
#include "shcprep_source.h"
#include "shcprep_xref.h"

#include "../output/output_time.inc"

#define DISP_HEADER 0
#define DISP_INCLUDE 1
#define DISP_END 0

void SHC_CDECL write_disp_header(void)
{
    g_disp_hdr.tag = DISP_HEADER;
    g_disp_hdr.magic[0] = 'D';
    g_disp_hdr.magic[1] = 'I';
    g_disp_hdr.magic[2] = 'S';
    g_disp_hdr.magic[3] = 'P';
    SET_OUTPUT_TIME(g_disp_hdr);
    g_disp_hdr.trailer[0] = 2;
    g_disp_hdr.trailer[1] = 0;
    g_disp_hdr.trailer[2] = 0x21;

    buf_write(g_disp_stream, &g_disp_hdr.tag, 1);
    buf_write(g_disp_stream, g_disp_hdr.magic, 2);
    buf_write(g_disp_stream, g_disp_hdr.magic + 2, 1);
    buf_write(g_disp_stream, g_disp_hdr.magic + 3, 1);
    WRITE_OUTPUT_TIME(g_disp_stream, g_disp_hdr);
    buf_write(g_disp_stream, g_disp_hdr.trailer, 1);
    buf_write(g_disp_stream, g_disp_hdr.trailer + 1, 1);
    buf_write(g_disp_stream, g_disp_hdr.trailer + 2, 1);
    buf_flush(g_disp_stream);
}

void SHC_CDECL finish_disp(void)
{
    char end;

    end = DISP_END;
    if (g_cmn_info->dwi_enabled) {
        buf_write(g_disp_stream, &end, 1);
        buf_flush(g_disp_stream);
    }
}

void SHC_CDECL write_disp_include(void)
{
    char kind;
    short big_endian;
    short file;

    kind = DISP_INCLUDE;
    buf_write(g_disp_stream, &kind, 1);
    // push_file_ctx leaves the includer one frame below its child.
    file = (short)(g_cur_file_ctx[-1].file_node->tag - 1);
    bswap16_to_ptr(&file, &big_endian);
    buf_write(g_disp_stream, &big_endian, 2);
    file = (short)(g_cur_file_ctx->file_node->tag - 1);
    bswap16_to_ptr(&file, &big_endian);
    buf_write(g_disp_stream, &big_endian, 2);
    buf_flush(g_disp_stream);
}
