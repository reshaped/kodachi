// The body that relax_call_record and relax_jump_record share. BRA and BSR
// take 2 bytes, a load and a jump through the register 4, and the delay slot 2
// more.
shcasm_label_ref *literal_terms;
char code_length;
shcasm_sym_entry *entry;
int branch_distance;
short label_id;
char spooled_label[2];

code_length = 0;
SHCASM_LOWER_PC(rec, pass);
branch_distance = compute_branch_displacement(rec, pass);
#if defined(SHCASM_RELAX_CALL_SLACK)
if (branch_distance > 0 && branch_distance != UNKNOWN_DISPLACEMENT) {
    branch_distance -= shcasm_call_slack();
}
#endif
if (branch_distance >= BRA_MIN_BYTES && branch_distance <= BRA_MAX_BYTES) {
    if (pass == 1) {
        record_size_decision_byte(SHCASM_FORM_DIRECT);
    }
    code_length = (char)(code_length + 4);
} else if (g_request->pic == 0) {
    if (pass == 1) {
        record_size_decision_byte(SHCASM_FORM_ADDRESS);
    }
    code_length = (char)(code_length + 6);
    if (!is_word_symbol_literal(rec->value, rec->operand.labels)) {
        add_literal_to_pool_table(rec->value, rec->operand.labels, pass, 1);
    } else {
        add_literal_to_pool_table(rec->value, rec->operand.labels, pass, 0);
    }
} else {
    if (pass == 1) {
        record_size_decision_byte(SHCASM_FORM_DISTANCE);
        SHCASM_TAKE_LABEL_NUMBER(label_id);
        entry = create_symbol_entry(SHC_AS_LABEL, 0, label_id);
        entry->section.id = g_layout_section_pass1->kind;
        SHCASM_SPOOL_LABEL_NUMBER(label_id, spooled_label);
    } else {
        label_id = g_literal_label_serial++;
    }
    code_length = (char)(code_length + 2);
    // As in relax_mva_fc_record, entry is never null here, but the originals
    // test it. Without the test every release differs.
    if (pass == 1 && entry != 0) {
        entry->addr.value = rec->pc + code_length;
    }
    code_length = (char)(code_length + 4);
    literal_terms = (shcasm_label_ref *)pool_alloc(sizeof(shcasm_label_ref));
    literal_terms->sym1 = rec->operand.labels->sym1;
    literal_terms->sym2 = (short)-label_id;
    add_literal_to_pool_table(-SHCASM_PC_BIAS, literal_terms, pass, 1);
    pool_free(literal_terms, sizeof(shcasm_label_ref));
}
SHCASM_ADD_SHRINK(pass, rec->size - code_length);
rec->size = code_length;
