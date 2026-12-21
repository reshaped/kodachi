// literal_record.inc includes this split where rec would carry the segment
// out of reach. The split's pool takes the segment before rec, with room for
// SHCASM's alignment padding. The split's pool never merges the previous
// pool, and then becomes the previous pool. Its code counts
// POOL_BRANCH_AROUND_BYTES more, for the BRA around it. Under POOL_HAS_WORD
// the split's pool needs a word load's reach. With no literals it writes no
// .lit byte, and sets s_pool_flush_pending instead. rec starts the next
// segment. An ASM rec's bytes go uncounted, and no later pool merges the
// split's pool.
s_pool_carried_literal_bytes = s_pool_pending_literal_bytes;
pool_bytes = (short)s_pool_pending_literal_bytes;
#if SHC_RELEASE != 5010
if ((SHCGEN_ASM_FLAGS_HI(g_stage_request) & SHCGEN_ASM_ALIGN32) != 0 &&
    pool_bytes != 0) {
    pool_bytes = (short)(pool_bytes + POOL_ALIGN32_PAD);
} else
#endif
    if (g_stage_request->align16 != 0 && pool_bytes != 0) {
    pool_bytes = (short)(pool_bytes + POOL_ALIGN16_PAD);
}
s_pool_carried_code_bytes = s_pool_code_bytes + POOL_BRANCH_AROUND_BYTES;
flush_previous = 1;
#ifdef POOL_HAS_WORD
s_pool_carried_has_word = 1;
#else
s_pool_carried_has_word = 0;
#endif
if (pool_bytes != 0) {
    if (write_file_bytes(lit_out, &flush_previous, 1) == -1) {
        report_compiler_message(0, 0, SHCGEN_MSG_WRITE_FAILED, 0, 0);
    }
    s_pool_flush_pending = 0;
} else {
    s_pool_flush_pending = 1;
}
clear_pool_literal_table(&s_word_literal_table);
clear_pool_literal_table(&s_long_literal_table);
clear_pool_literal_table(&s_frame_offset_literal_table);
s_pool_code_bytes = 0;
s_pool_pending_literal_bytes = 0;
#ifdef POOL_HAS_WORD
s_pool_segment_has_word = 0;
#endif
// An ENTER rec starts the next segment with s_pool_after_enter 0.
s_pool_after_enter = 0;
s_pool_after_exit = 0;
if (rec->op == SHC_OP_ASM) {
    s_pool_carried_code_bytes = POOL_OUT_OF_REACH;
    code_bytes = 0;
}
