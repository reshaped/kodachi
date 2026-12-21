// The names that .DEFINE and -DEFINE give strings.
#include "asmsh_diagnostic.h"
#include "asmsh_source.h"

void SHC_CDECL insert_define(int mode, const char *name, const char *value)
{
    int replacement_size, name_len, diff, first_letter;
    int did_add = 0;
    asmsh_defined_name *new_entry, *old, *before;
    char *data;

#if !defined(_MSC_VER)
    before = NULL;
#endif
    name_len = strlen(name);
    replacement_size = strlen(value);
    data = malloc(name_len + replacement_size + 2);
    if (!data) {
        report_error(ASMSH_MEMORY_OVERFLOW_957, NULL);
    }
    strcpy(data, name);
    strcpy(data + name_len + 1, value);
    new_entry = malloc(sizeof(*new_entry));
    if (!new_entry) {
        report_error(ASMSH_MEMORY_OVERFLOW_957, NULL);
    }
    new_entry->name = data;
    new_entry->value = data + name_len + 1;
    new_entry->length = (short)replacement_size;
    new_entry->flags = 0;
    if (mode == DEFINE_FROM_OPTION) {
        new_entry->flags =
            (signed char)new_entry->flags | DEFINE_OPTION | DEFINE_REACHED;
    }
    new_entry->pass_next = NULL;
    new_entry->next = NULL;
    first_letter = name[0] & 127;
    g_defined_initial[first_letter] = 1;
    if (!g_defined_buckets[name_len].first) {
        g_defined_buckets[name_len].first = new_entry;
        did_add = 1;
    } else {
        old = g_defined_buckets[name_len].first;
        for (;;) {
            diff = strcmp(new_entry->name, old->name);
            if (!diff) {
                if (mode == DEFINE_FROM_OPTION) {
                    if (old == g_defined_buckets[name_len].first) {
                        g_defined_buckets[name_len].first = new_entry;
                    } else {
                        before->next = new_entry;
                    }
                    new_entry->next = old->next;
                    // The name and the value of old stay allocated.
                    free(old);
                } else if (!((signed char)old->flags & DEFINE_OPTION)) {
                    if (old == g_defined_buckets[name_len].first) {
                        new_entry->next = g_defined_buckets[name_len].first;
                        g_defined_buckets[name_len].first = new_entry;
                    } else {
                        new_entry->next = before->next;
                        before->next = new_entry;
                    }
                    new_entry->next->flags =
                        (signed char)new_entry->next->flags | DEFINE_SUPERSEDED;
                    did_add = 1;
                }
                break;
            } else if (diff <= -1) {
                if (old == g_defined_buckets[name_len].first) {
                    new_entry->next = g_defined_buckets[name_len].first;
                    g_defined_buckets[name_len].first = new_entry;
                } else {
                    new_entry->next = before->next;
                    before->next = new_entry;
                }
                did_add = 1;
                break;
            }
            if (!old->next) {
                old->next = new_entry;
                did_add = 1;
                break;
            }
            before = old;
            old = old->next;
        }
    }
    if (did_add == 1) {
        g_defined_buckets[name_len].count++;
        // Both originals test the mode again for the list of directives'
        // names. With one test, R10's code is 10 bytes shorter and R26's
        // 1.
        if (mode == DEFINE_FROM_DIRECTIVE) {
            g_define_reached = 1;
        } else {
            g_define_active = 1;
        }
        if (mode == DEFINE_FROM_DIRECTIVE) {
            if (!g_define_next) {
                g_define_first = new_entry;
                g_define_next = new_entry;
            } else {
                g_define_next->pass_next = new_entry;
                g_define_next = new_entry;
            }
        }
    }
}

void SHC_CDECL mark_define_reached(void)
{
    if (!(signed char)g_define_pending) {
        return;
    }
    if (g_define_next) {
#if SHC_VC4 && SHC_RELEASE == 5010
        // R10's original ORs the bit into the byte in memory, which VC4.0 at
        // /Od builds only through this cast.
        *(signed char *)&g_define_next->flags |= DEFINE_REACHED;
#else
        g_define_next->flags |= DEFINE_REACHED;
#endif
        g_define_next = g_define_next->pass_next;
    }
    g_define_pending = 0;
    g_define_reached = 1;
}
