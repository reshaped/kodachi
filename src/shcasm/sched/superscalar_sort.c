// The SH-4 scheduler's sort and the orders it sorts by.
#include "shcasm_crt.h"
#include "shcasm_superscalar.h"

#if SHC_RELEASE >= 5026

int SHC_CDECL compare_bytes(const void *a, const void *b)
{
    const char *first;
    const char *second;

    first = (const char *)a;
    second = (const char *)b;
    if (*first == *second) {
        return 0;
    } else if (*first < *second) {
        return -1;
    } else {
        return 1;
    }
}

int SHC_CDECL compare_order_entries_by_height(const void *a, const void *b)
{
    const shcasm_ss_order *first;
    const shcasm_ss_order *second;

    first = (const shcasm_ss_order *)a;
    second = (const shcasm_ss_order *)b;
    if (first->height == second->height) {
        return 0;
    } else if (first->height > second->height) {
        return -1;
    } else {
        return 1;
    }
}

int SHC_CDECL compare_order_entries_by_index(const void *a, const void *b)
{
    const shcasm_ss_order *first;
    const shcasm_ss_order *second;

    first = (const shcasm_ss_order *)a;
    second = (const shcasm_ss_order *)b;
    if (first->idx == second->idx) {
        return 0;
    } else if (first->idx < second->idx) {
        return -1;
    } else {
        return 1;
    }
}

int SHC_CDECL compare_superscalar_entries_by_issue_order(const void *a,
                                                         const void *b)
{
    const shcasm_ss_entry *first;
    const shcasm_ss_entry *second;

    first = (const shcasm_ss_entry *)a;
    second = (const shcasm_ss_entry *)b;
    if (first->issue_order == second->issue_order) {
        return 0;
    } else if (first->issue_order < second->issue_order) {
        return -1;
    } else {
        return 1;
    }
}

void SHC_CDECL sort_array(void *base, int count, int elem_size,
                          int(SHC_CDECL *compare)(const void *, const void *))
{
    shcasm_sort_ctx ctx;

    ctx.base = (char *)base;
    ctx.elem_size = elem_size;
    ctx.compare = compare;
    quicksort_range(1, count, &ctx);
}

#define ELEMENT(n) (ctx->base + ctx->elem_size * ((n) - 1))

// In R32 to R03 the pivot and the middle's index stay in memory. VC4.1 gives
// the pivot EBP from the plain spelling below, at any order of the locals, and
// the function comes out 19 bytes shorter. A volatile pivot, or a member of a
// struct, stays in memory. The reads of ctx through volatile keep the byte swap
// from sharing them, and the repeated test of the two parts keeps both
// differences in registers. R03's left byte goes through two structs, or the
// function is 2 bytes longer. R32's and R01's last store is a memcpy of one
// byte, which VC4.1 compiles inline. With a plain store 25 bytes differ.
#if SHC_VC4 && SHC_RELEASE >= 5031
void SHC_CDECL quicksort_range(int lo, int hi, shcasm_sort_ctx *ctx)
{
#if SHC_RELEASE == 5103
    int low_index;
    int high_index;
    struct {
        char *pivot;
        char *byte;
        int middle;
    } cursor;
    char swapped_byte;
    int byte_index;
#define PIVOT cursor.pivot
#else
    char swapped_byte;
    struct {
        char *byte;
        int middle;
    } cursor;
    int low_index;
    int high_index;
    int byte_index;
    char *volatile pivot;
#define PIVOT pivot
#endif
#define FRESH_CTX ((volatile shcasm_sort_ctx *)ctx)

top:
    low_index = lo;
    high_index = hi;
    cursor.middle = lo + (hi - lo) / 2;
    PIVOT = ctx->base + ((cursor.middle - 1) * ctx->elem_size);
    while (low_index >= 1 && high_index >= low_index) {
        while (ctx->compare(ELEMENT(low_index), PIVOT) < 0) {
            low_index++;
        }
        while (ctx->compare(PIVOT, ELEMENT(high_index)) < 0) {
            high_index--;
        }
        if (high_index >= low_index) {
            for (byte_index = 0; byte_index < ctx->elem_size; byte_index++) {
#if SHC_RELEASE == 5103
                struct {
                    int start;
                    unsigned int offset;
                    char *base;
                    char *byte;
                } left, copy;

                left.start = FRESH_CTX->elem_size * (low_index - 1);
                left.offset = left.start + byte_index;
                left.base = FRESH_CTX->base;
                left.byte = left.base + left.offset;
                copy = left;
                cursor.byte = copy.byte;
                swapped_byte = *cursor.byte;
                ctx->base[copy.start + byte_index] =
                    ctx->base[ctx->elem_size * (high_index - 1) + byte_index];
                ctx->base[ctx->elem_size * (high_index - 1) + byte_index] =
                    swapped_byte;
#else
                int start;
                int offset;

                start = FRESH_CTX->elem_size * (low_index - 1);
                offset = start + byte_index;
                cursor.byte = FRESH_CTX->base;
                swapped_byte = cursor.byte[offset];
                ctx->base[start + byte_index] =
                    ctx->base[ctx->elem_size * (high_index - 1) + byte_index];
                memcpy(
                    &ctx->base[ctx->elem_size * (high_index - 1) + byte_index],
                    &swapped_byte, 1);
#endif
            }
            if (low_index == cursor.middle) {
                PIVOT = ELEMENT(high_index);
            } else if (high_index == cursor.middle) {
                PIVOT = ELEMENT(low_index);
            }
            low_index++;
            high_index--;
        }
    }
    if (high_index - lo < hi - low_index) {
        if (high_index - lo < hi - low_index && high_index > lo) {
            quicksort_range(lo, high_index, ctx);
        }
        if (hi > low_index) {
            lo = low_index;
            goto top;
        }
    } else {
        if (hi > low_index) {
            quicksort_range(low_index, hi, ctx);
        }
        if (lo < high_index) {
            hi = high_index;
            goto top;
        }
    }
}
#undef PIVOT
#undef FRESH_CTX
#else
void SHC_CDECL quicksort_range(int lo, int hi, shcasm_sort_ctx *ctx)
{
    char swapped_byte;
    int low_index;
    int high_index;
    int byte_index;
    char *pivot;

top:
    low_index = lo;
    high_index = hi;
    pivot = ctx->base + ((lo + (hi - lo) / 2 - 1) * ctx->elem_size);
    while (low_index >= 1 && low_index <= high_index) {
        while (ctx->compare(ELEMENT(low_index), pivot) < 0) {
            low_index++;
        }
        while (ctx->compare(pivot, ELEMENT(high_index)) < 0) {
            high_index--;
        }
        if (low_index <= high_index) {
            for (byte_index = 0; byte_index < ctx->elem_size; byte_index++) {
                swapped_byte = ELEMENT(low_index)[byte_index];
                ELEMENT(low_index)
                [byte_index] = ELEMENT(high_index)[byte_index];
                ELEMENT(high_index)[byte_index] = swapped_byte;
            }
            // The pivot moves with a swap that takes it.
            if (low_index == lo + (hi - lo) / 2) {
                pivot = ELEMENT(high_index);
            } else if (high_index == lo + (hi - lo) / 2) {
                pivot = ELEMENT(low_index);
            }
            low_index++;
            high_index--;
        }
    }
    if (high_index - lo < hi - low_index) {
        if (lo < high_index) {
            quicksort_range(lo, high_index, ctx);
        }
        if (low_index < hi) {
            lo = low_index;
            goto top;
        }
    } else {
        if (low_index < hi) {
            quicksort_range(low_index, hi, ctx);
        }
        if (lo < high_index) {
            hi = high_index;
            goto top;
        }
    }
}
#endif

#else
typedef int shcasm_superscalar_sort_unused;
#endif
