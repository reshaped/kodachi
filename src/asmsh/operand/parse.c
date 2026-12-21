// An instruction's operands: each one parsed and matched to a form and a
// rule, the end of the operands, and the records that the rule's fields
// build.
#include "asmsh_diagnostic.h"
#include "asmsh_literal.h"
#include "asmsh_memory.h"
#include "asmsh_source.h"
#include "asmsh_sysrof.h"

// The statuses of parse_expression that refuse an operand.
#define REFUSING_STATUS                                                        \
    (STATUS_FAILED | STATUS_NO_MEMORY | STATUS_FLOAT_OPERAND)

// Read the operand's words into text and total, joined across the blanks
// between them: a blank ends a word, and the next one goes on the
// operand.
#define READ_WORDS()                                                           \
    text = NULL;                                                               \
    delim = 0;                                                                 \
    total = 0;                                                                 \
    read_status = 0;                                                           \
    do {                                                                       \
        read_status =                                                          \
            read_statement_token(token_mode, &word_start, &size, &delim);      \
        if (!text) {                                                           \
            text = word_start;                                                 \
        }                                                                      \
        total += size + 1;                                                     \
    } while (token_mode == READ_OPERAND && !read_status && delim == ' ')

int SHC_CDECL parse_operands(void)
{
    asmsh_expression *parsed;
    int extra, size;
    asmsh_operand_context *operand_context;
    char *word_start;
    char delim;
    int token_mode, read_status, total, rc;
    char *text;
    int i;

    read_status = 0;
    extra = 0;
    begin_operand_parse();
    token_mode = READ_OPERAND;
    g_first_operand = g_operand_pool;
    if (!g_operation) {
        g_operand_error = OPERAND_REFUSED;
        goto build;
    }
    if (!g_opcode_form) {
        g_operand_error = OPERAND_REFUSED;
        goto build;
    }
    if (!g_opcode_table) {
        g_operand_error = OPERAND_REFUSED;
        goto build;
    }
    while (read_status != READ_END) {
        if ((signed char)g_parse_flags & PARSE_DONE) {
            switch (g_operand_delimiter) {
            case ';':
                token_mode = READ_SKIP;
                break;
            case ',':
                report_error(ASMSH_TOO_MANY_OPERANDS, g_expression_text + 1);
                g_grammar_state = 0;
                extra |= OPERAND_EXTRA;
                token_mode = READ_SKIP;
                break;
            default:
                // Both originals test PARSE_DONE again, which the test
                // above has settled. Without it, R10's code is 15 bytes
                // shorter and R26's 6.
                if ((signed char)g_parse_flags & PARSE_DONE) {
                    token_mode = READ_REST;
                }
                break;
            }
        }
        if (((signed char)g_parse_flags & PARSE_RESET) &&
            !((signed char)g_parse_flags & PARSE_DONE)) {
            g_operand_number++;
            if (g_operand_number == 1) {
                g_operand_context = g_operand_base;
            } else {
                g_operand_context++;
            }
            operand_context = g_operand_context;
            operand_context->next = operand_context + 1;
            operand_context->expression = NULL;
            operand_context->mask = 0;
            for (i = 0; i <= SIGNATURE_CLASSES - 1; i++) {
                operand_context->signature[i] = -1;
            }
            operand_context->form = NULL;
            operand_context->rule = NULL;
            operand_context->count = 0;
            operand_context->status = 0;
            operand_context->detail = NULL;
            operand_context->field_40 = 0;
        }
        READ_WORDS();
        if (token_mode > READ_OPERAND) {
            token_mode = READ_OPERAND;
            READ_WORDS();
        }
        g_operand_end = read_status;
        if (read_status == READ_END && !g_expression_count) {
            break;
        }
        if (!((signed char)g_parse_flags & PARSE_DONE)) {
            g_operand_marker = g_operand_delimiter;
            g_operand_delimiter = delim;
            g_atom_flags = 1;
            if ((short)parse_expression(PARSE_OPERAND, text, total, &parsed,
                                        SIZE_LONG) &
                REFUSING_STATUS) {
                g_operand_error = OPERAND_REFUSED;
                goto build;
            }
            read_status = g_operand_end;
            if ((signed char)g_parse_flags & PARSE_OPEN) {
                operand_context = g_operand_context;
                if (++operand_context->count == 1) {
                    operand_context->expression = parsed;
                }
            }
            if ((signed char)g_parse_flags & PARSE_RESET) {
                rc = match_operand_rule();
                if (rc) {
                    g_operand_error = rc;
                    goto build;
                }
            }
            switch (g_operand_delimiter) {
            case ',':
                token_mode = READ_OPERAND;
                break;
            case ';':
                token_mode = READ_SKIP;
                break;
            }
        } else {
            token_mode = READ_OPERAND;
        }
    }
    if (check_operand_end()) {
        g_operand_error = OPERAND_REFUSED;
        goto build;
    }
build:
    rc = build_operand_records();
    if (rc >= OPERAND_REFUSED) {
        if (rc == OPERAND_REFUSED) {
            report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, NULL);
        }
        g_operand_error = OPERAND_REFUSED;
        build_operand_records();
        g_parse_flags = (signed char)g_parse_flags | PARSE_FINISHED;
        return OPERAND_REFUSED;
    }
    g_parse_flags = (signed char)g_parse_flags | PARSE_FINISHED;
    return extra;
}

int SHC_CDECL begin_operand_parse(void)
{
    g_at_depth = 0;
    g_paren_depth = 0;
    g_parse_flags = PARSE_START;
    g_operand_lead = 0;
    g_term_count = 0;
    g_expression_count = 0;
    g_node_count = 0;
    g_expression_end = NULL;
    g_operand_marker = 0;
    g_operand_delimiter = 0;
    g_expression_mode = EXPRESSION_PLAIN;
    g_outer_depth = 0;
    g_parse_width = 4;
    g_pending_token = TOKEN_NONE;
    g_saved_token = TOKEN_NONE;
    g_has_atom = 0;
    g_atom_length = 0;
    g_atom_flags = 0;
    g_operand_flags = 0;
    g_operand_state = 0;
    // The grammar is cleared twice. R10's original makes both runs of
    // stores, and VC4.0 at /O2 keeps the second, as R26's does.
    g_prefix_position = 0;
    g_grammar_state = 0;
    g_grammar_path = NULL;
    g_unary_minus = 0;
    g_restricted_atom = 0;
    g_dispatched_token = 0;
    g_prefix_position = 0;
    g_grammar_state = 0;
    g_grammar_path = NULL;
    g_unary_minus = 0;
    g_operand_number = 0;
    g_operand_error = 0;
    g_template_length = 0;
    reset_expressions();
    return 0;
}

int SHC_CDECL match_operand_rule(void)
{
    signed char *signature;
    signed char *classes_read;
    int i;
    asmsh_operand_context *before;
    asmsh_expression *part;
    int sized_statement;
    const signed char *expected;
    const asmsh_suffix *statement_size;
    int length;
    int j;
    int depth;
    int nesting;
    const asmsh_operand_rule *operand_rules;
    asmsh_operand_context *operand_context;

    sized_statement = 0;
    statement_size = g_suffix;
    if (statement_size &&
        (signed char)statement_size->code == SIZED_RULE_CODE) {
        sized_statement = 1;
    }
    if (g_operand_end == READ_END) {
        g_expression_text = NULL;
    }
    operand_context = g_operand_context;
    part = operand_context->expression;
    signature = operand_context->signature;
    length = 0;
    // nesting counts the '@' that the operand's signature holds so far,
    // across its expressions.
    nesting = 0;
    for (i = 1; operand_context->count >= i; i++) {
#if !defined(_MSC_VER)
        // An expression adds two '@' and two classes at most, and the
        // signature keeps a -1 at its end.
        if (length + 4 >= SIGNATURE_CLASSES) {
            report_error(ASMSH_SYNTAX_ERROR_IN_OPERAND_308, NULL);
            operand_context->status = OPERAND_REFUSED;
            return OPERAND_REFUSED;
        }
#endif
        classes_read = part->signature;
        for (; (signed char)part->indirection > (signed char)nesting;
             nesting++) {
            signature[length++] = CLASS_INDIRECT;
        }
        for (j = 0; classes_read[j] != -1; j++) {
            signature[length++] = classes_read[j];
        }
        part = part->next;
    }
    if (g_paren_depth) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, NULL);
        operand_context->status = OPERAND_REFUSED;
        return operand_context->status;
    }
    for (i = 0; g_operand_forms[i].mask != -1; i++) {
        signature = operand_context->signature;
        expected = g_operand_forms[i].signature;
        for (j = 0; j < SIGNATURE_CLASSES; j++) {
            if (expected[j] == signature[j]) {
                if (signature[j] == -1 || j == SIGNATURE_CLASSES - 1) {
                    operand_context->form = g_operand_forms + i;
                    operand_context->mask = g_operand_forms[i].mask;
                    if (g_operand_number == 1) {
                        operand_rules = g_opcode_table->rules;
                    } else {
                        before = g_first_operand;
                        for (depth = 2; g_operand_number > depth; depth++) {
                            before = before->next;
                        }
                        // R10's original stores the rule in operand_rules
                        // and then loads its result. In one step, its code
                        // is 6 bytes shorter.
                        operand_rules = before->rule;
                        operand_rules = operand_rules->result;
                    }
                    for (depth = 0; operand_rules[depth].mask != -1; depth++) {
                        if (((operand_rules[depth].mask & SIZED_RULE) &&
                             sized_statement == 1 &&
                             (operand_rules[depth].mask &
                              g_operand_forms[i].mask & ~SIZED_RULE) ==
                                 g_operand_forms[i].mask) ||
                            (!(operand_rules[depth].mask & SIZED_RULE) &&
                             (operand_rules[depth].mask &
                              g_operand_forms[i].mask) ==
                                 g_operand_forms[i].mask)) {
                            operand_context->rule = operand_rules + depth;
                            if (operand_rules[depth].fields) {
                                g_parse_flags =
                                    (signed char)g_parse_flags | PARSE_DONE;
                                g_parse_flags =
                                    (signed char)g_parse_flags | PARSE_RECYCLE;
                            }
                            return 0;
                        }
                    }
                    if (depth == 1 && !operand_rules->mask) {
                        report_error(ASMSH_TOO_MANY_OPERANDS, NULL);
                        operand_context->status = OPERAND_EXTRA;
                        g_expression_count = 0;
                    } else {
                        report_error(ASMSH_ILLEGAL_ADDRESSING_MODE_307, NULL);
                        operand_context->status = OPERAND_REFUSED;
                    }
                    return operand_context->status;
                }
            } else {
                break;
            }
        }
    }
    report_error(ASMSH_SYNTAX_ERROR_IN_OPERAND_308, NULL);
    operand_context->status = OPERAND_REFUSED;
    return OPERAND_REFUSED;
}

// Set PARSE_DONE and PARSE_RECYCLE if rules hold one that takes no
// operand, which lets the operands end.
#define END_AT_EMPTY_RULE(rules)                                               \
    do {                                                                       \
        entry = (rules);                                                       \
        while (entry->mask != -1) {                                            \
            if (!entry->mask) {                                                \
                g_parse_flags =                                                \
                    (signed char)g_parse_flags | (PARSE_DONE | PARSE_RECYCLE); \
                break;                                                         \
            }                                                                  \
            entry++;                                                           \
        }                                                                      \
    } while (0)

int SHC_CDECL check_operand_end(void)
{
    const asmsh_operand_rule *entry;
    int status;

    status = 0;
    if (advance_grammar(GRAMMAR_TOKEN, TOKEN_END, &PARSE_STATE(grammar_state),
                        &PARSE_STATE(grammar_path),
                        &PARSE_STATE(prefix_position)) == 1) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101, NULL);
        status = OPERAND_REFUSED;
        return status;
    }
    if (!g_expression_count) {
        END_AT_EMPTY_RULE(g_opcode_table->rules);
        if (!((signed char)g_parse_flags & PARSE_DONE)) {
            report_error(ASMSH_LACKING_OPERANDS, g_expression_text);
            status = OPERAND_REFUSED;
            return status;
        }
        return status;
    } else if (!((signed char)g_parse_flags & PARSE_DONE) &&
               g_operand_number > 0) {
        END_AT_EMPTY_RULE(g_operand_context->rule->result);
        if (!((signed char)g_parse_flags & PARSE_DONE)) {
            report_error(ASMSH_LACKING_OPERANDS, g_expression_text);
            status = OPERAND_REFUSED;
            return status;
        }
    } else if (g_paren_depth) {
        report_error(ASMSH_SYNTAX_ERROR_IN_SOURCE_STATEMENT_101,
                     g_first_operand->detail);
        status = OPERAND_REFUSED;
    }
    return status;
}

// Take the first rule of rules that takes no operand, or the end of the
// rules, whose mask is -1.
#define FIND_EMPTY_RULE(rules)                                                 \
    do {                                                                       \
        rule = (rules);                                                        \
        while (rule->mask != -1) {                                             \
            if (!rule->mask) {                                                 \
                break;                                                         \
            }                                                                  \
            rule++;                                                            \
        }                                                                      \
    } while (0)

int SHC_CDECL build_operand_records(void)
{
    const asmsh_operand_field *element;
    char length;
    const asmsh_operand_rule *rule;
    int dead_zero;
    int status;
    signed char field_type;
    int bits;

    g_node_count = 0;
    g_operand_text = NULL;
    g_template_length = 0;
    g_operand_nodes = NULL;
    // Nothing reads dead_zero. R10's original stores it, and VC4.0 at /Od
    // builds the store only while it is written.
    dead_zero = 0;
    (void)dead_zero;
    status = 0;
    if (g_operand_error == OPERAND_REFUSED) {
        g_operand_buffer[0] = g_invalid_instruction[0];
        copy_bytes((const unsigned char *)g_invalid_instruction + 1,
                   (unsigned char *)g_operand_buffer + 1, g_operand_buffer[0]);
        g_operand_nodes = NULL;
        g_operand_text = g_operand_buffer;
        g_template_length = g_operand_buffer[0];
    } else {
        if (!g_expression_count) {
            FIND_EMPTY_RULE(g_opcode_table->rules);
            if (rule->mask) {
                return OPERAND_REFUSED;
            }
        } else if (!g_operand_context->rule->fields) {
            FIND_EMPTY_RULE(g_operand_context->rule->result);
            if (rule->mask) {
                return OPERAND_REFUSED;
            }
        } else {
            rule = g_operand_context->rule;
        }
        length = *(const char *)rule->result;
        bits = length * 8;
        g_operand_buffer[0] = length;
        copy_bytes((const unsigned char *)rule->result + 1,
                   (unsigned char *)g_operand_buffer + 1, g_operand_buffer[0]);
        g_operand_text = g_operand_buffer;
        g_template_length = length;
        element = rule->fields;
        if (element) {
            while (element->type != -1) {
                // Nothing reads field_type. R10's original stores it, and
                // VC4.0 at /Od builds the store only while it is
                // written.
                field_type = element->type;
                (void)field_type;
                status = build_operand_field(element);
                if (status) {
                    return status;
                }
                element++;
            }
            if (g_node_count > 0) {
                g_last_node->record.flags |= OPERAND_LAST;
                g_operand_nodes = g_node_pool;
            }
        }
        g_template_length = (bits + 7) / 8;
        g_operand_text = g_operand_buffer;
    }
    return status;
}

// Call a handler that can fail, and return its status if it does. The calls
// without this are of the handlers that always return 0.
#define RETURN_FAILURE(call)                                                   \
    do {                                                                       \
        rc = (call);                                                           \
        if (rc) {                                                              \
            return rc;                                                         \
        }                                                                      \
    } while (0)

int SHC_CDECL build_operand_field(const asmsh_operand_field *field)
{
    asmsh_operand_node *node;
    asmsh_operand_context *entry;
    int i;
    asmsh_expression *expression;
    int rc, expressions;

    rc = 0;
    entry = g_first_operand;
    for (i = 1; field->operand > i; i++) {
        entry = entry->next;
    }
    if (field->type != FILL_DELAYED_BRANCH &&
        field->type != FILL_NO_DELAY_SLOT && field->type != FILL_SELECT_SIZE &&
        field->type != FILL_LONG_SIZE && field->type != FILL_SELECT_PRECISION &&
        field->type != FILL_REQUIRE_PRECISION) {
        rc = allocate_operand_node(&node);
        if (rc) {
            return rc;
        }
        node->record.type = field->insert;
        node->record.position = field->position;
        node->record.width = field->width;
    }
    expression = entry->expression;
    expressions = entry->count;
    switch (field->type) {
    case FILL_REGISTER:
        RETURN_FAILURE(fill_register(field, expression, node, expressions));
        break;
    case FILL_SECOND_REGISTER:
        RETURN_FAILURE(
            fill_second_register(field, expression, node, expressions));
        break;
    case FILL_CONTROL_REGISTER:
        RETURN_FAILURE(
            fill_control_register(field, expression, node, expressions));
        break;
    case FILL_SYSTEM_REGISTER:
        RETURN_FAILURE(
            fill_system_register(field, expression, node, expressions));
        break;
    case FILL_FPUL:
        RETURN_FAILURE(fill_fpul(field, expression, node, expressions));
        break;
    case FILL_FLOAT_REGISTER:
        RETURN_FAILURE(
            fill_float_register(field, expression, node, expressions));
        break;
    case FILL_DOUBLE_REGISTER:
        RETURN_FAILURE(
            fill_double_register(field, expression, node, expressions));
        break;
    case FILL_PAIR_REGISTER:
        RETURN_FAILURE(
            fill_pair_register(field, expression, node, expressions));
        break;
    case FILL_VECTOR_REGISTER:
        RETURN_FAILURE(
            fill_vector_register(field, expression, node, expressions));
        break;
    case FILL_MATRIX:
        RETURN_FAILURE(fill_matrix(field, expression, node, expressions));
        break;
    case FILL_DISPLACEMENT:
        RETURN_FAILURE(fill_displacement(field, expression, node, expressions));
        break;
    case FILL_PC_DISPLACEMENT:
        RETURN_FAILURE(
            fill_pc_displacement(field, expression, node, expressions));
        break;
    case FILL_REPEAT_DISPLACEMENT:
        RETURN_FAILURE(
            fill_repeat_displacement(field, expression, node, expressions));
        break;
    case FILL_BRANCH:
        rc = fill_branch(field, expression, node, expressions);
        break;
    case FILL_PC_LABEL:
        RETURN_FAILURE(fill_pc_label(field, expression, node, expressions));
        break;
    case FILL_REPEAT_LABEL:
        RETURN_FAILURE(fill_repeat_label(field, expression, node, expressions));
        break;
    case FILL_IMMEDIATE:
        rc = fill_immediate(field, expression, node, expressions);
        break;
    case FILL_UNSIGNED_IMMEDIATE:
        rc = fill_unsigned_immediate(field, expression, node, expressions);
        break;
    case FILL_POSITIVE_IMMEDIATE:
        rc = fill_positive_immediate(field, expression, node, expressions);
        break;
    case FILL_DELAYED_BRANCH:
        RETURN_FAILURE(record_delayed_branch(field, expression, expressions));
        break;
    case FILL_NO_DELAY_SLOT:
        RETURN_FAILURE(reject_delay_slot(field, expression, expressions));
        break;
    case FILL_SIZE:
        rc = fill_size(field, expression, node, expressions);
        break;
    case FILL_SELECT_SIZE:
        rc = select_size(field, expression, expressions);
        break;
    case FILL_WORD_SIZE:
        rc = fill_word_size(field, expression, node, expressions);
        break;
    case FILL_LITERAL_SIZE:
        rc = fill_literal_size(field, expression, node, expressions);
        break;
    case FILL_LONG_SIZE:
        rc = select_long_size(field, expression, expressions);
        break;
    case FILL_SELECT_PRECISION:
        rc = select_precision(field, expression, expressions);
        break;
    case FILL_REQUIRE_PRECISION:
        RETURN_FAILURE(require_precision(field, expression, expressions));
        break;
    case FILL_QUALIFIER_LOW:
        rc = fill_qualifier_low(field, expression, node, expressions);
        break;
    case FILL_QUALIFIER:
        rc = fill_qualifier(field, expression, node, expressions);
        break;
    case FILL_LITERAL:
        RETURN_FAILURE(fill_literal(field, expression, node, expressions));
        break;
    case FILL_LONG_LITERAL:
        RETURN_FAILURE(fill_long_literal(field, expression, node, expressions));
        break;
    default:
        return OPERAND_REFUSED;
    }
    g_line_flags = g_operation->instruction.flags;
    return 0;
}

// The nodes the pool takes at first, and each time it grows after.
#define FIRST_NODES 100
#define MORE_NODES 10

int SHC_CDECL allocate_operand_node(asmsh_operand_node **out)
{
    asmsh_operand_node *node;
    int size, i;

    if (g_node_capacity <= g_node_count) {
        size = g_node_capacity == 0 ? FIRST_NODES : MORE_NODES;
        node = malloc(size * sizeof(*node));
        if (!node) {
            report_error(ASMSH_MEMORY_OVERFLOW_407, NULL);
            return OPERAND_REPORTED;
        }
        if (!g_node_capacity) {
            g_node_pool = node;
        } else {
            g_node_tail->next = node;
        }
        g_node_tail = node + size - 1;
        for (i = 1; i < size; i++) {
            node->next = node + 1;
            node++;
        }
        node->next = NULL;
        g_node_capacity += size;
    }
    g_node_count++;
    if (g_node_count == 1) {
        g_last_node = g_node_pool;
    } else {
        g_last_node = g_last_node->next;
    }
    *out = g_last_node;
    return 0;
}
