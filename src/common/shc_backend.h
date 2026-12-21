// SHCGEN writes the instructions to .sua and their symbols to .asa.
// SHCPEP reads both and writes .sub and .asb for SHCASM. The numbers
// below travel between stages. Each stage owns its in-memory records.
#ifndef SHC_BACKEND_H
#define SHC_BACKEND_H

// The first byte of a symbol record holds the kind in its low five bits.
// A function has two records. FUNCTION_LABEL places its entry in the code.
// FUNCTION gives the frame and saved registers for that label.
#define SHC_AS_TAG_MASK 0x1f
#define SHC_AS_EXTERN_LINKAGE 0x80
#define SHC_AS_UNREFERENCED 0x40
#define SHC_AS_FLAGS (SHC_AS_EXTERN_LINKAGE | SHC_AS_UNREFERENCED)

#define SHC_AS_FUNCTION_LABEL 1
#define SHC_AS_LABEL 2
#define SHC_AS_CASE_LABEL 3
#define SHC_AS_DEFAULT_LABEL 4
#define SHC_AS_NAMED_LABEL 5
#define SHC_AS_END_CODE 6
#define SHC_AS_CONST_LABEL 7
#define SHC_AS_DATA_LABEL 8
#define SHC_AS_BSS_LABEL 9
#define SHC_AS_EXTERN_OBJECT 10
#define SHC_AS_EXTERN_FUNCTION 11
#define SHC_AS_FUNCTION 12
#define SHC_AS_LABEL_COUNT 13
#define SHC_AS_TRAILER 14

// A stack switch carries a four-byte value. The low two bits of its
// tag distinguish an integer from a symbol's value or address.
#define SHC_AS_SP_INTEGER 0x80
#define SHC_AS_SP_SYMBOL 0x81
#define SHC_AS_SP_ADDRESS 0x83

// Both a register remap and a call occupy ten bytes. The former holds
// two registers and two expression numbers, the latter two words and
// a label. The per-function bitmap is shorter than the file's.
#define SHC_AS_REMAP_BYTES 10
#define SHC_AS_CALL_BYTES 10
#define SHC_AS_ROUTINE_BYTES 23
#define SHC_AS_TRAILER_BYTES 32

// The flags word of a FUNCTION record describes its entry and exit,
// including an interrupt handler's optional stack switch or TRAPA exit.
// The MAC and system masks name the special registers saved around the
// body. R03 also marks functions containing a switch for the IOP file.
#define SHC_AUX_NO_PR_SAVE 0x8000
#define SHC_AUX_INTERRUPT 0x4000
#define SHC_AUX_TRAPA_EXIT 0x2000
#define SHC_AUX_SP_MASK 0x1800
#define SHC_AUX_SP_INTEGER 0x0800
#define SHC_AUX_SP_SYMBOL 0x1000
#define SHC_AUX_SP_ADDRESS 0x1800
#define SHC_AUX_HAS_SWITCH 0x0040

#define SHC_SAVE_MACL 0x01
#define SHC_SAVE_MACH 0x02
#define SHC_SAVE_FPUL 0x01
#define SHC_SAVE_FPSCR 0x02

// The register banks R, FR, DR, FV, XF and XD have sixteen numbers each.
// DR and XD take even numbers, FV every fourth. The frame base names
// a frame slot. SHCPEP lowers it to SP and a byte displacement.
#define SHC_REG_R0 0x00
#define SHC_REG_R1 0x01
#define SHC_REG_R2 0x02
#define SHC_REG_R3 0x03
#define SHC_REG_R4 0x04
#define SHC_REG_R5 0x05
#define SHC_REG_R6 0x06
#define SHC_REG_R7 0x07
#define SHC_REG_R8 0x08
#define SHC_REG_R14 0x0e
#define SHC_REG_SP 0x0f

#define SHC_REG_FR0 0x10
#define SHC_REG_FR1 0x11
#define SHC_REG_FR2 0x12
#define SHC_REG_FR3 0x13
#define SHC_REG_FR4 0x14
#define SHC_REG_FR12 0x1c
#define SHC_REG_FR15 0x1f
#define SHC_REG_DR0 0x20
#define SHC_REG_DR2 0x22
#define SHC_REG_DR4 0x24
#define SHC_REG_DR14 0x2e
#define SHC_REG_FV0 0x30
#define SHC_REG_FV4 0x34
#define SHC_REG_FV8 0x38
#define SHC_REG_FV12 0x3c
#define SHC_REG_XF0 0x40
#define SHC_REG_XD0 0x50

#define SHC_REG_XMTRX 0x60
#define SHC_REG_SR 0x61
#define SHC_REG_GBR 0x62
#define SHC_REG_VBR 0x63
#define SHC_REG_MACH 0x64
#define SHC_REG_MACL 0x65
#define SHC_REG_PR 0x66
#define SHC_REG_FPUL 0x67
#define SHC_REG_FPSCR 0x68
#define SHC_REG_PC 0x6b
#define SHC_REG_FRAME 0x6c

// A GBR operand names a symbol in lab0 and subtracts the start of $G0
// with this marker in lab1. Even a symbol in $G1 uses the $G0 base.
#define SHC_LABEL_GBR_BASE ((short)0x8000)

// The low two flag bits give the access width. The displacement in
// mode 8 counts bytes in both .sua and .sub. Only the machine
// instruction counts units of the access width.
#define SHC_SIZE_MASK 0x03
#define SHC_SIZE_BYTE 0
#define SHC_SIZE_WORD 1
#define SHC_SIZE_LONG 2

// A volatile access keeps its addressing mode and sets bit 7.
#define SHC_EA_MODE(ea) ((ea)->mode & SHC_EA_MODE_MASK)
#define SHC_EA_MODE_MASK 0x1f
#define SHC_EA_VOLATILE 0x80
#define SHC_EA_NONE 0x00
#define SHC_EA_REG 0x01
#define SHC_EA_INDIRECT 0x02
#define SHC_EA_PREDEC 0x03
#define SHC_EA_POSTINC 0x04
#define SHC_EA_CONTROL 0x05
#define SHC_EA_SYSTEM 0x06
#define SHC_EA_IMMEDIATE 0x07
#define SHC_EA_DISP 0x08
#define SHC_EA_INDEXED 0x09
#define SHC_EA_PC_REL 0x0a
#define SHC_EA_GBR_REL 0x0b
#define SHC_EA_GBR_INDEXED 0x0c
#define SHC_EA_FPUL 0x0f
#define SHC_EA_FPSCR 0x10
#define SHC_EA_XD_REG 0x11

// The first byte of a code record selects its layout. A stage can
// recognize a code without accepting it on input. In particular, DUMMY
// marks a deleted instruction in a node and has no stream body.
#define SHC_OP_DUMMY 0x00
#define SHC_OP_EXPORT 0x06
#define SHC_OP_IMPORT 0x07
#define SHC_OP_DC 0x08
#define SHC_OP_DZ 0x09
#define SHC_OP_DS 0x0a
#define SHC_OP_DSTR 0x0b
#define SHC_OP_PROGRAM 0x0c
#define SHC_OP_CONST 0x0d
#define SHC_OP_DATA 0x0e
#define SHC_OP_BSS 0x0f
#define SHC_OP_ASM 0x10
#define SHC_OP_CASEJMP 0x11
#define SHC_OP_CTBL 0x14
#define SHC_OP_CENT 0x15
#define SHC_OP_BBGN 0x16
#define SHC_OP_BEND 0x17
#define SHC_OP_LABEL 0x18
#define SHC_OP_CLABEL 0x19
#define SHC_OP_DLABEL 0x1a
#define SHC_OP_FLABEL 0x1b
#define SHC_OP_LINE 0x1d
#define SHC_OP_SWBGN 0x1e
#define SHC_OP_SWEND 0x1f

#define SHC_OP_ENTER 0x20
#define SHC_OP_EXIT 0x21
#define SHC_OP_RETURN 0x22
#define SHC_OP_CALL 0x23
#define SHC_OP_JUMP 0x24
#define SHC_OP_JUMPT 0x25
#define SHC_OP_JUMPF 0x26
#define SHC_OP_MOV_LOC 0x27
#define SHC_OP_MOVA_LC 0x28
#define SHC_OP_MOVA_PC 0x29
#define SHC_OP_MOVI 0x2a
#define SHC_OP_MOVA_FC 0x2b
#define SHC_OP_FMOV_IMM 0x2c
#define SHC_OP_FPRSET 0x2e
#define SHC_OP_EXTLD 0x30
#define SHC_OP_EXTST 0x31

// Machine instruction records start at MOV. The values are record
// codes, independent of the final SH instruction encoding.
#define SHC_OP_MOV 0x40
#define SHC_OP_MOVT 0x42
#define SHC_OP_MOVA 0x44
#define SHC_OP_SWAP 0x46
#define SHC_OP_XTRCT 0x47
#define SHC_OP_SHAD 0x48
#define SHC_OP_SHAL 0x49
#define SHC_OP_SHLL 0x4a
#define SHC_OP_SHLL2 0x4b
#define SHC_OP_SHLL8 0x4c
#define SHC_OP_SHLL16 0x4d
#define SHC_OP_ROTL 0x4e
#define SHC_OP_ROTCL 0x4f
#define SHC_OP_CMP_EQ 0x50
#define SHC_OP_CMP_HS 0x51
#define SHC_OP_CMP_GE 0x52
#define SHC_OP_CMP_HI 0x53
#define SHC_OP_CMP_GT 0x54
#define SHC_OP_CMP_PZ 0x55
#define SHC_OP_CMP_PL 0x56
#define SHC_OP_CMP_STR 0x57
#define SHC_OP_SHLD 0x58
#define SHC_OP_SHAR 0x59
#define SHC_OP_SHLR 0x5a
#define SHC_OP_SHLR2 0x5b
#define SHC_OP_SHLR8 0x5c
#define SHC_OP_SHLR16 0x5d
#define SHC_OP_ROTR 0x5e
#define SHC_OP_ROTCR 0x5f

#define SHC_OP_ADD 0x60
#define SHC_OP_ADDC 0x61
#define SHC_OP_ADDV 0x62
#define SHC_OP_SUB 0x63
#define SHC_OP_SUBC 0x64
#define SHC_OP_SUBV 0x65
#define SHC_OP_MUL 0x6f
#define SHC_OP_MULS 0x70
#define SHC_OP_MULU 0x71
#define SHC_OP_MAC 0x72
#define SHC_OP_DIV1 0x74
#define SHC_OP_NEG 0x78
#define SHC_OP_NEGC 0x79
#define SHC_OP_EXTS 0x7b
#define SHC_OP_EXTU 0x7c
#define SHC_OP_AND 0x80
#define SHC_OP_OR 0x81
#define SHC_OP_XOR 0x82
#define SHC_OP_NOT 0x83
#define SHC_OP_TST 0x85
#define SHC_OP_TAS 0x86
#define SHC_OP_NOP 0x88
#define SHC_OP_DT 0x8a
#define SHC_OP_CLRT 0x8b
#define SHC_OP_LDC 0x8c
#define SHC_OP_LDS 0x8d
#define SHC_OP_RTE 0x8e
#define SHC_OP_SETT 0x8f

#define SHC_OP_BF 0x90
#define SHC_OP_BT 0x91
#define SHC_OP_BRA 0x92
#define SHC_OP_BSR 0x93
#define SHC_OP_JMP 0x94
#define SHC_OP_JSR 0x95
#define SHC_OP_RTS 0x96
#define SHC_OP_BT_S 0x97
#define SHC_OP_BF_S 0x98
#define SHC_OP_BSRF 0x99
#define SHC_OP_BRAF 0x9a
#define SHC_OP_CLRMAC 0x9b
#define SHC_OP_STC 0x9c
#define SHC_OP_STS 0x9d
#define SHC_OP_TRAPA 0x9e
#define SHC_OP_SLEEP 0x9f
#define SHC_OP_PREF 0xa0

#define SHC_OP_FMOV 0xb0
#define SHC_OP_FLDI0 0xb3
#define SHC_OP_FLDI1 0xb4
#define SHC_OP_FCNVDS 0xb5
#define SHC_OP_FCNVSD 0xb6
#define SHC_OP_FADD 0xb8
#define SHC_OP_FSUB 0xba
#define SHC_OP_FMUL 0xbc
#define SHC_OP_FDIV 0xbe
#define SHC_OP_FCMP_EQ 0xc0
#define SHC_OP_FCMP_GT 0xc1
#define SHC_OP_FTST_NAN 0xc7
#define SHC_OP_FMAC 0xcc
#define SHC_OP_FNEG 0xd0
#define SHC_OP_FABS 0xd2
#define SHC_OP_FSQRT 0xd4
#define SHC_OP_FIPR 0xd6
#define SHC_OP_FTRV 0xd8
#define SHC_OP_FLOAT 0xdc
#define SHC_OP_FTRC 0xdd
#define SHC_OP_FSTS 0xde
#define SHC_OP_FLDS 0xdf
#define SHC_OP_FRCHG 0xee
#define SHC_OP_FSCHG 0xef
#define SHC_OP_FSCA 0xf0
#define SHC_OP_FSRRA 0xf1

#endif // SHC_BACKEND_H
