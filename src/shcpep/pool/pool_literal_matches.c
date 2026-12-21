// Whether a pool entry holds a value with the same labels.
#include "shcpep_crt.h"
#include "shcpep_literals.h"

#define LABEL_SLOTS 20

int SHC_CDECL pool_literal_matches(shcpep_pool_entry *entry, int value,
                                   shcpep_label_ref *labels)
{
    // VC4.1 in R28 keeps lab1 in DX when second precedes the counts. Moving it
    // below candidate puts lab1 in BX.
#if SHC_VC4 && SHC_RELEASE == 5028
    short second;
#endif
    int result;
    int matched;
    // With count first, VC4.1 in R10 compares the stack slot with ECX in the
    // final test of matches against count. The other order reverses the
    // operands.
#if SHC_VC4 && SHC_RELEASE == 5010
    int count;
    int matches;
#else
    int matches;
    int count;
#endif
    shcpep_label_ref *term;
    shcpep_label_ref *candidate;
#if SHC_VC4 && SHC_RELEASE == 5010
    short second;
#endif
    int slot;
    unsigned char used[LABEL_SLOTS];

    result = 0;
    if (value == entry->value) {
#if !defined(_MSC_VER)
        // The original checks both slots even when lab1 is absent.
        // At the eleventh node it reads past used and on a match
        // marks that slot past the array.
        slot = 0;
        for (candidate = labels; candidate != 0; candidate = candidate->next) {
            if (slot == (int)sizeof(used)) {
                return 0;
            }
            slot += 2;
        }
#endif
        matched = 1;
        memset(used, 0, sizeof(used));
        matches = 0;
        for (term = entry->labels; term != 0; term = term->next) {
            if (matched != 1) {
                break;
            }
            matched = 0;
            slot = 0;
            for (candidate = labels; candidate != 0;
                 candidate = candidate->next) {
                if ((used[slot++] == 0 && term->lab0 == candidate->lab0) ||
                    (used[slot++] == 0 && term->lab0 == candidate->lab1)) {
                    used[slot - 1] = 1;
                    matched = 1;
                    break;
                }
            }
            if (matched == 1) {
                ++matches;
#if SHC_VC4 && (SHC_RELEASE == 5010 || SHC_RELEASE == 5028)
                second = term->lab1;
#define SECOND_LABEL second
#else
#define SECOND_LABEL (term->lab1)
#endif
                if (SECOND_LABEL != 0) {
                    matched = 0;
                    slot = 0;
                    for (candidate = labels; candidate != 0;
                         candidate = candidate->next) {
                        if (used[slot++] == 0 &&
                            SECOND_LABEL == candidate->lab0) {
                            used[slot - 1] = 1;
                            matched = 1;
                            break;
                        }
                        if (used[slot++] == 0 &&
                            SECOND_LABEL == candidate->lab1) {
                            used[slot - 1] = 1;
                            matched = 1;
                            break;
                        }
                    }
#undef SECOND_LABEL
                    if (matched == 1) {
                        ++matches;
                    }
                }
            }
        }
        if (matched == 1) {
            // An unmatched suffix in labels also rules out a match.
            count = 0;
            for (candidate = labels; candidate != 0;
                 candidate = candidate->next) {
                ++count;
                if (candidate->lab1 != 0) {
                    ++count;
                }
            }
            if (matches == count) {
                result = 1;
            }
        }
    }
    return result;
}
