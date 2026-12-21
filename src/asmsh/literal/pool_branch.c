// The second pass's BRA over a literal pool and the NOP after it.
#include "asmsh/text.h"
#include "asmsh_code_row.h"
#include "asmsh_diagnostic.h"
#include "asmsh_driver.h"
#include "asmsh_listing.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_number.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

// The farthest a BRA reaches, in bytes.
#define BRANCH_LIMIT 4094

void SHC_CDECL emit_pool_branch(int distance, asmsh_section *section)
{
    UNUSED_LOCAL(int unused[2]);
    int fill, print_listing;
    short instruction;

    g_source_line++;
    if (distance > BRANCH_LIMIT) {
        report_error(ASMSH_INTERNAL_ERROR_451, NULL);
    }
    if (section) {
        report_error(ASMSH_ASSEMBLER_OUTPUTS_BRA_INSTRUCTION, NULL);
    }
    BEGIN_CODE();
    instruction =
        (((unsigned int)distance >> 1) & 0xfff) | (short)g_pool_branch_code;
    STORE_CODE(instruction);
    print_listing = listing_visible();
    if (print_listing) {
        LIST_CODE_ROW(TEXT_POOL_BRANCH, 16, fill);
    }
    FINISH_CODE();
#if SHC_VC4 && SHC_RELEASE != 5010
    // R26's original starts the NOP's line with its stores in an order of
    // its own, which VC4.0 at /O2 keeps only for these volatile reads.
    g_generated_length = 0;
    (*(volatile int *)&g_source_line)++;
    g_generated_index = 0;
    g_generated_flags = 0;
    RENDER(render_address).high = LOCATION.high;
    g_generated_position = 0;
    RENDER(render_address).low = LOCATION.low;
    g_generated_text[0] = 0;
    instruction = *(const short volatile *)&g_pool_nop_code;
    STORE_CODE(instruction);
    g_render_cursor = RENDER(render_bytes);
#else
    g_source_line++;
    BEGIN_CODE();
    STORE_CODE((short)g_pool_nop_code);
#endif
    print_listing = listing_visible();
    if (print_listing) {
        LIST_CODE_ROW("NOP", 4, fill);
    }
    FINISH_CODE();
    g_statement_size.high = 0;
    g_statement_size.low = 0;
}
