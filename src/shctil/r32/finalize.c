// The finalizers that R31 and later add for the .iop and .dwi files, both
// built from finalize.inc.
#include "shctil_driver.h"
#include "shctil_io.h"

char g_str_dot_iop[] = ".iop";
char g_str_dot_dwi[] = ".dwi";

#define SHCTIL_FINALIZER finalize_iop_file
#define SHCTIL_STEM_FILE g_til_info->output_path
#define SHCTIL_TEMP_PATH g_til_info->iop_path
#define SHCTIL_FILE_EXTENSION g_str_dot_iop
#define SHCTIL_OUTPUT_KIND SHC_SIDECAR_IOP
#include "../driver/finalize.inc"

#define SHCTIL_FINALIZER finalize_dwi_file
#define SHCTIL_STEM_FILE g_til_info->output_path
#define SHCTIL_TEMP_PATH g_til_info->dwi_path
#define SHCTIL_FILE_EXTENSION g_str_dot_dwi
#define SHCTIL_OUTPUT_KIND SHC_SIDECAR_DWI
#include "../driver/finalize.inc"
