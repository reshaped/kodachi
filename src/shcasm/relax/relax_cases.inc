// The cases of a switch on a layout record's opcode, which both passes share.
// RELAX calls a handler with the record and the pass.
case SHC_OP_ENTER:
RELAX(relax_enter_record);
break;
case SHC_OP_CASEJMP:
RELAX(relax_switch_jump_record);
break;
case SHC_OP_EXIT:
RELAX(relax_exit_record);
break;
case SHC_OP_RETURN:
RELAX(relax_return_record);
break;
case SHC_OP_JUMP:
RELAX(relax_jump_record);
break;
case SHC_OP_CALL:
RELAX(relax_call_record);
break;
case SHC_OP_JUMPT:
case SHC_OP_JUMPF:
RELAX(relax_conditional_jump_record);
break;
case SHC_OP_MOV_LOC:
RELAX(relax_mv_loc_record);
break;
case SHC_OP_MOVA_LC:
RELAX(relax_mva_lc_record);
break;
case SHC_OP_MOVA_PC:
RELAX(relax_mva_pc_record);
break;
case SHC_OP_MOVI:
RELAX(relax_movi_record);
break;
case SHC_OP_FMOV_IMM:
RELAX(relax_movif_record);
break;
case SHC_OP_MOVA_FC:
RELAX(relax_mva_fc_record);
break;
case SHC_OP_ASM:
RELAX(relax_inline_asm_record);
break;
#if SHC_RELEASE == 5010
case SHC_OP_FADD:
case SHC_OP_FSUB:
RELAX(relax_fadd_fsub_record);
break;
case SHC_OP_FMUL:
case SHC_OP_FDIV:
RELAX(relax_fmul_fdiv_record);
break;
#else
case SHC_OP_FPRSET:
RELAX(relax_fprset_record);
break;
#endif
case SHC_OP_RTE:
case SHC_OP_BRA:
case SHC_OP_JMP:
case SHC_OP_RTS:
RELAX(relax_unconditional_branch_record);
break;
default:
break;
