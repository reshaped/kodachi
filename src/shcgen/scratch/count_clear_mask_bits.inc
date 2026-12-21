int SHC_CDECL count_clear_mask_bits(short mask)
{
    int bit;
    int clear_bits;

    bit = 0;
    clear_bits = 0;
    do {
        if (((int)mask & (1 << bit)) == 0) {
            clear_bits++;
        }
        bit++;
    } while (bit < 16);
    return clear_bits;
}
