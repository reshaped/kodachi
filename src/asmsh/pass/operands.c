// An instruction's packets: its header and template, each field's record
// with the terms of its expression, and a delayed branch's target.
#include "asmsh_diagnostic.h"
#include "asmsh_listing.h"
#include "asmsh_operand.h"
#include "asmsh_pass.h"

// The bytes of an OPERAND_BLOCK record's data.
#define BLOCK_BYTES 12

// Whether the instruction at the location is the section's last delayed
// branch, with its target saved.
#define BRANCH_AT_LOCATION                                                     \
    ((short)g_section->branch && g_section->branch_target &&                   \
     g_section->branch_address == g_location.low)

void SHC_CDECL queue_operand_records(void)
{
    asmsh_operand_node *node;
    int pos;
    asmsh_expression *list;
    asmsh_term *e;

    ensure_packet_queue();
    queue_operand_header();
    if (g_operand_nodes) {
        node = g_operand_nodes;
        for (;;) {
            g_operand_record.type = node->record.type;
            g_operand_record.position = node->record.position;
            g_operand_record.width = node->record.width;
            g_operand_record.flags = node->record.flags;
            g_operand_record.high = node->record.high;
            g_operand_record.data.block = node->record.data.block;
            write_packet(TAG_OPERAND, &g_operand_record,
                         sizeof(g_operand_record));
            if (!(node->record.flags & (OPERAND_KNOWN | OPERAND_BLOCK))) {
                list = node->record.data.expression;
                g_operand_size.count = list->count;
                g_operand_size.width = list->width;
                write_packet(TAG_OPERAND_SIZE, &g_operand_size,
                             sizeof(g_operand_size));
                if (list->first) {
                    e = list->first;
                    for (pos = 0; pos < list->count; pos++) {
                        g_term_record.flags = e->flags;
                        g_term_record.kind = e->kind;
                        g_term_record.mode = e->mode;
                        g_term_record.value.high = e->value.high;
                        g_term_record.value.low = e->value.low;
                        write_packet(TAG_OPERAND_TERM, &g_term_record,
                                     sizeof(g_term_record));
                        e = e->next;
                    }
                }
            } else if ((node->record.flags & (OPERAND_KNOWN | OPERAND_BLOCK)) ==
                       OPERAND_BLOCK) {
                write_packet(TAG_OPERAND_BLOCK, node->record.data.block,
                             BLOCK_BYTES);
            }
            // R10's original jumps over the break to the loop's next
            // pass, which VC4.0 builds only from an else.
            if (!(node->record.flags & OPERAND_LAST)) {
                node = node->next;
            } else {
                break;
            }
        }
    }
    queue_branch_target();
    g_statement_size.high = 0;
    g_statement_size.low = g_template_length;
    g_row_flags = ROW_DATA;
}

void SHC_CDECL queue_operand_header(void)
{
    asmsh_term *record;
    int i, size;

    g_operand_header.size = g_template_length;
    if (!g_operand_nodes) {
        g_operand_header.has_records = 0;
    } else {
        g_operand_header.has_records = 1;
    }
    g_operand_header.branch_terms = 0;
    if (BRANCH_AT_LOCATION) {
        // R10's original sets record twice, and VC4.0 at /Od builds this
        // store only while it is written.
        record = g_section->branch_target;
        for (record = g_section->branch_target; record->type; record++) {
            g_operand_header.branch_terms++;
        }
    }
    g_operand_header.precision = (char)g_precision;
    g_operand_header.length = g_operand_text[0];
    for (i = 0; i < g_operand_text[0]; i++) {
        g_operand_header.text[i] = TEMPLATE_BYTE(i);
    }
#if SHC_VC4 && SHC_RELEASE == 5010
    // R10's original measures the header from its start to the template's
    // last byte, the address of length plus i, and adds 1. VC4.0 at /Od
    // builds those adds only from the addresses.
    size = (int)(&g_operand_header.length + i - (char *)&g_operand_header) + 1;
#else
    size = (int)SHC_OFFSETOF(asmsh_operand_header, text) + i;
#endif
    write_packet(TAG_OPERANDS, &g_operand_header, size);
}

void SHC_CDECL read_operand_records(void)
{
    asmsh_operand_node *node;
    asmsh_expression *list;
    asmsh_term *e;
    int index;
    short status;

    status =
        read_record_bytes((unsigned char *)&g_operand_header,
                          (signed char)g_packet.length & 0xff, &g_packet_queue);
    if (status == -1) {
        report_error(ASMSH_MEMORY_OVERFLOW_902, NULL);
    }
    g_template_length = g_operand_header.size;
    if (!(signed char)g_operand_header.has_records) {
        g_operand_nodes = NULL;
    } else {
        g_operand_nodes = g_node_pool;
    }
    g_operand_text = g_operand_buffer;
    g_precision = g_operand_header.precision;
    g_operand_text[0] = g_operand_header.length;
    for (index = 0; index < g_operand_text[0]; index++) {
        TEMPLATE_BYTE(index) = g_operand_header.text[index];
    }
    g_statement_size.high = 0;
    g_statement_size.low = g_operand_header.size;
    if (g_operand_nodes) {
        node = g_operand_nodes;
        list = g_expressions;
        e = g_term_head;
        for (;;) {
            read_packet(TAG_OPERAND, &g_operand_record);
            node->record.type = g_operand_record.type;
            node->record.position = g_operand_record.position;
            node->record.width = g_operand_record.width;
            node->record.flags = g_operand_record.flags;
            node->record.high = g_operand_record.high;
            node->record.data.block = g_operand_record.data.block;
            if (!(node->record.flags & (OPERAND_KNOWN | OPERAND_BLOCK))) {
                node->record.high = 0;
                node->record.data.expression = list;
                read_packet(TAG_OPERAND_SIZE, &g_operand_size);
                list->first = e;
                list->count = g_operand_size.count;
                list->width = g_operand_size.width;
                g_expression_count = 1;
                g_operand_number = 1;
                g_current_term = NULL;
                g_current_expression = list;
                if (list->first) {
                    for (index = 0; index < list->count; index++) {
                        read_packet(TAG_OPERAND_TERM, &g_term_record);
                        if (!(signed char)g_term_record.kind) {
                            e->type = TERM_OPERATOR;
                        } else {
                            e->type = TERM_VALUE;
                        }
                        e->subtype = EXPRESSION_PLAIN;
                        e->flags = g_term_record.flags;
                        e->kind = g_term_record.kind;
                        e->mode = g_term_record.mode;
                        e->width = 4;
                        e->value.high = g_term_record.value.high;
                        e->value.low = g_term_record.value.low;
                        e->tail.status = 0;
                        g_previous_term = g_current_term;
                        g_current_term = e;
                        e = e->next;
                    }
                }
                g_term_count = list->count;
                list = list->next;
            } else if ((node->record.flags & (OPERAND_KNOWN | OPERAND_BLOCK)) ==
                       OPERAND_BLOCK) {
                read_packet(TAG_OPERAND_BLOCK, node->record.data.block);
            }
            if (!(node->record.flags & OPERAND_LAST)) {
                node = node->next;
            } else {
                break;
            }
        }
    }
    read_branch_target(g_operand_header.branch_terms);
}

void SHC_CDECL queue_branch_target(void)
{
    asmsh_term *entry;

    if (BRANCH_AT_LOCATION) {
        // R10's original sets entry twice, as queue_operand_header sets
        // record.
        entry = g_section->branch_target;
        for (entry = g_section->branch_target; entry->type; entry++) {
            g_term_record.flags = entry->flags;
            g_term_record.kind = entry->kind;
            g_term_record.mode = entry->mode;
            g_term_record.value.high = entry->value.high;
            g_term_record.value.low = entry->value.low;
            write_packet(TAG_BRANCH_TERM, &g_term_record,
                         sizeof(g_term_record));
        }
    }
}

void SHC_CDECL read_branch_target(int count)
{
    UNUSED_LOCAL(int unused);
    asmsh_term *head;
    asmsh_term *entry;
    int n;

    if (count) {
        if (g_section->branch_target) {
            free(g_section->branch_target);
        }
        head = malloc((count + 1) * sizeof(asmsh_term));
        if (!head) {
            report_error(ASMSH_MEMORY_OVERFLOW_906, NULL);
        }
        entry = head;
        for (n = 0; n < count; n++) {
            read_packet(TAG_BRANCH_TERM, &g_term_record);
            if (!(signed char)g_term_record.kind) {
                entry->type = TERM_OPERATOR;
            } else {
                entry->type = TERM_VALUE;
            }
            entry->subtype = EXPRESSION_PLAIN;
            entry->flags = g_term_record.flags;
            entry->kind = g_term_record.kind;
            entry->mode = g_term_record.mode;
            entry->width = 4;
            entry->value.high = g_term_record.value.high;
            entry->value.low = g_term_record.value.low;
            entry->tail.status = 0;
            entry->next = entry + 1;
            entry++;
        }
        entry->type = TERM_DROPPED;
        g_section->branch = 1;
        g_section->branch_address = g_location.low;
        g_section->branch_target = head;
    }
}
