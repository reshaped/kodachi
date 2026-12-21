// The shift cases of is_immediate_operand's switch, which each compiler needs
// at a place of its own.
case IL_SL:
case IL_A_SL:
if (op_pos == 2 && val >= 0 && val <= 31) {
    immediate = 1;
}
break;

case IL_SR:
case IL_A_SR:
if (op_pos == 2) {
    if ((parent->type & TY_UNSIGNED) != 0) {
        if (val >= 0 && val <= 31) {
            immediate = 1;
        }
    } else if (g_cmn_info->speed != 0) {
        if (val >= 0 && val <= 31) {
            immediate = 1;
        }
    } else {
        // Without -speed, a signed right shift keeps only these counts
        // inline. Other counts under 32 take a register or a helper call.
        if ((val >= 0 && val <= 6) || (val >= 16 && val <= 20) ||
            (val >= 24 && val <= 27) || val == 31) {
            immediate = 1;
        }
    }
}
break;
