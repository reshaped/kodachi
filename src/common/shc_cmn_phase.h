// The phase_mode numbers, by which each stage marks its copy of the
// request.
#ifndef SHC_CMN_PHASE_H
#define SHC_CMN_PHASE_H

// Each reader sets phase_mode in its own copy after loading the request.
// A writer saves the field already in that copy. SHCPRM passes CONTROL
// to the writer, but that argument leaves the initial phase untouched.
// The driver and SHCTIL read in CONTROL mode and discard trailing bytes.
// These numbers differ from the driver's stage numbers. Before R01, SHCPRM
// and SHCTIL print a line for each, and SHC_CMN_TIL only numbers SHCTIL's
// line.
#define SHC_CMN_FRT 0
#define SHC_CMN_MDL 1
#define SHC_CMN_GEN 2
#define SHC_CMN_PEP 3
#define SHC_CMN_ASM 4
#define SHC_CMN_CONTROL 5
#define SHC_CMN_PRM 6
#define SHC_CMN_TIL 7
#define SHC_CMN_PREP 8

#endif
