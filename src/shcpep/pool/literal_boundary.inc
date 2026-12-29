// No pool survives CASEJMP or ASM of unknown size. If either span had
// literals, put the previous pool out of reach. With none, keep that
// barrier if it was already in force.
if (rec->op == SHC_OP_CASEJMP || rec->op == SHC_OP_ASM) {
#if SHC_VC4
close_span:
#endif
    // Only VC4.1's R26 keeps the span's count in value for the reach test.
    // Summing all four counts there makes R26 four bytes longer. Reusing value
    // shortens VC4.1's R10 by 16 bytes, its R28 to R03 by 12 and VC6's R04 to
    // R13 by 88.
#if SHC_VC4 && SHC_RELEASE == 5026
    if (rec->op == SHC_OP_ASM && (value = CODE_BYTES + LIT_BYTES) != 0) {
#else
    if (rec->op == SHC_OP_ASM && CODE_BYTES + LIT_BYTES != 0) {
#endif
        reach = REACH(g_pool_prev_has_word == 1);
#if SHC_VC4 && SHC_RELEASE == 5026
        if (value + g_pool_prev_code_bytes + g_pool_prev_lit_bytes > reach) {
#else
        if (g_pool_prev_code_bytes + g_pool_prev_lit_bytes + CODE_BYTES +
                LIT_BYTES >
            reach) {
#endif
            reservation = (short)LIT_BYTES;
            keep = 1;
        } else {
            keep = 0;
            reservation = (short)(g_pool_prev_lit_bytes + LIT_BYTES);
        }
        WRITE_IF_RESERVED();
    }
    if (rec->op == SHC_OP_CASEJMP) {
        reservation = SWITCH_SPACE;
    }
    CLEAR_TABLES();
    if (LIT_BYTES + g_pool_prev_lit_bytes != 0) {
        g_pool_prev_code_bytes = OUT_OF_REACH;
    } else if (g_pool_prev_code_bytes < OUT_OF_REACH) {
        g_pool_prev_code_bytes = 0;
    }
    g_pool_prev_lit_bytes = 0;
    CODE_BYTES = 0;
    LIT_BYTES = 0;
#if defined(SHC_SF3)
    if (!shcpep_case_word()) {
        g_pool_cur_has_word = 0;
    }
#else
    g_pool_cur_has_word = 0;
#endif
    g_pool_prev_has_word = 0;
} else if (rec->op == SHC_OP_PROGRAM) {
    g_pool_prev_code_bytes = OUT_OF_REACH;
}
