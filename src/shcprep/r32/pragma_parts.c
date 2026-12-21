// Qualified names in #pragma lists.
#include "shcprep_crt.h"
#include "shcprep_directive.h"
#include "shcprep_driver.h"
#include "shcprep_lexer.h"
#include "shcprep_memory.h"
#include "shcprep_pragma.h"
#include "shcprep_scan.h"
#include "shcprep_source.h"

void SHC_CDECL parse_pragma_parts(shcprep_pragma_parts *parts,
                                  shcprep_token *tok)
{
    shcprep_token name;
    shcprep_pragma_part *part;
    shcprep_pragma_part *last;
    char *spelling;

    READ_VALUE(*tok);
    while (tok->op_code == SHCPREP_OP_SCOPE) {
        READ_VALUE(name);
        if (!IS_NAME(name)) {
            free_pragma_parts(parts->head);
#if !defined(_MSC_VER)
            // The list parser discards the entry on seeing '::' instead
            // of a delimiter. The original then frees these parts again.
            parts->head = 0;
#endif
            DISCARD_STRING(name);
            return;
        }

        part = stock_malloc(sizeof(*part));
        CHECK_SPACE(part);
        zero_dwords(part, sizeof(*part) / 4);
        spelling = alloc_aligned_copy(name.len, name.text);
        part->id = intern_pragma_sym_id(name.hash, spelling, name.len);

        if (parts->head) {
            last = parts->head;
            while (last->next) {
                last = last->next;
            }
            last->next = part;
        } else {
            parts->head = part;
        }
        ++parts->count;
        READ_VALUE(*tok);
    }
}

void SHC_CDECL free_pragma_parts(shcprep_pragma_part *node)
{
    shcprep_pragma_part *part;

    while (node) {
        part = node;
        node = part->next;
        stock_free(part);
    }
}
