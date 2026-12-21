// The body of cse_find_expression and cse_find_arith_match, but for VC4.1's.
// R04 to R13 have one function for the two, so they must compile alike.
il_node *current;
il_node *rhs;
int lhs_number;
int hash;
node_list *entry;
// VC6 builds R04 to R13 only with rhs_number and match apart. In one
// structure, as VC4.1's bodies hold them, 13 of 277 bytes differ.
int rhs_number;
il_node *match;
int candidate_lhs;
unsigned char candidate_type;
int candidate_rhs;

current = node->child;
match = 0;
rhs = current->next;
if (current != current->cse_head && (rhs == 0 || rhs != rhs->cse_head)) {
    hash = ((rhs != 0 ? (short)rhs->pp : 0) + (short)current->pp + node->op) %
           EXPR_HASH_BUCKETS;
    lhs_number = (short)current->pp;
    rhs_number = rhs != 0 ? (short)rhs->pp : 0;
    for (entry = g_expr_hash[hash]; entry != 0; entry = entry->next) {
        current = entry->node;
        candidate_lhs = (short)current->child->pp;
        candidate_rhs =
            current->child->next != 0 ? (short)current->child->next->pp : 0;
        if (node->op == current->op) {
            candidate_type = current->type;
            if (SAME_VALUE_TYPE(node->type, candidate_type)) {
                if ((lhs_number == candidate_lhs &&
                     rhs_number == candidate_rhs) ||
                    (lhs_number == candidate_rhs &&
                     rhs_number == candidate_lhs &&
                     (g_op_class[(int)node->op] & OP_COMMUTATIVE) != 0)) {
                    match = current;
                    break;
                }
            }
        }
    }
}
return match;
