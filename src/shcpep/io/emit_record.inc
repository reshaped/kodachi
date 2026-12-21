// Both output loops emit rec in place. The caller chooses the node
// where a stack adjustment may look for its preceding instruction.
delete_unreachable_record(rec);
if (rec->op != SHC_OP_DUMMY) {
    sp_before = g_sp_travel;
    track_stack_pointer_travel(block, rec);
    pool_bytes = (short)decide_literal_pool_placement(rec, g_lit_fp);
    if (pool_bytes != 0) {
        op = rec->op;
        if (POOL_CAN_FOLLOW(op)) {
            pool_follows = 1;
        } else {
            emit_branch_around_literal_pool(rec, pool_bytes, sp_before);
        }
    }

    write_ofb_record(g_ofb_fp, rec, g_location_counter, pool_bytes);
    if (rec->op == SHC_OP_FLABEL) {
        // VC4.1 in R10 to R03 fills the LINE record through a pointer.
        // Writing line directly changes 10 bytes of flush_block_to_output and
        // 15 of emit_backend_record_streams. VC6 builds either.
        shcpep_psd *line_rec = &line;
        *line_rec = g_zero_psd;
        line_rec->op = SHC_OP_LINE;
        line_rec->filno = rec->filno;
        line_rec->linno = rec->linno;
        write_sub_record(g_sub_fp, line_rec);
    }
    write_sub_record(g_sub_fp, rec);
    op = rec->op;
    if (op == SHC_OP_LABEL || op == SHC_OP_CLABEL || op == SHC_OP_DLABEL ||
        op == SHC_OP_FLABEL) {
        define_label_at_location_counter(rec);
    }
    if (pool_follows == 1) {
        pool_follows = 0;
        g_location_counter += pool_bytes;
    }
    g_location_counter += compute_record_code_size(rec);
}
