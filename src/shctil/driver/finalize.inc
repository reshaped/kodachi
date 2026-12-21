// The body of SHCTIL's finalizers, whose contract is in shctil_driver.h.
// Its includer defines five macros:
//   SHCTIL_FINALIZER      names the function.
//   SHCTIL_TEMP_PATH      names the temporary file.
//   SHCTIL_STEM_FILE      names the file whose name the final name takes.
//   SHCTIL_FILE_EXTENSION names the extension it gets.
//   SHCTIL_OUTPUT_KIND    is the file's SHC_SIDECAR_ kind.

// The bytes of an extension, as ".dtb", and its NUL.
#define SHCTIL_FINAL_EXT_SIZE 5

// Before R08, the final name is the temporary file's directory, the stem
// file's name and the extension. The .dtb finalizer joins the directory
// and the name, and cuts the result at its last dot. So do R32's and R01's
// other two. That dot can lie in the directory. Then a name without a dot
// is lost, as "C:\obj.d\foo" becomes "C:\obj.dtb". With
// SHCTIL_STEM_BASENAME, the name is cut at its own first dot instead. R03's
// and R04's .dwi and .iop finalizers do that.
#if SHC_RELEASE >= 5103 && SHCTIL_OUTPUT_KIND != SHC_SIDECAR_DTB
#define SHCTIL_STEM_BASENAME
#endif

void SHC_CDECL SHCTIL_FINALIZER(void)
{
#if SHC_RELEASE >= 5108
#if SHCTIL_OUTPUT_KIND != SHC_SIDECAR_DTB
    // shc_v51_sidecar_path builds the whole name, so this stays null. The
    // .dwi and .iop finalizers of R08, R11 and R13 still free it after
    // the rename.
    char *output_name = 0;
#endif
    const char *temp_path;
    char *final_path;
#else
#ifdef SHCTIL_STEM_BASENAME
    char *output_name;
#endif
    const char *temp_path;
    const char *stem_path;
    char *final_path;
#ifdef SHCTIL_STEM_BASENAME
    shc_size_t i;
#elif !SHC_VC6
    int i;
#endif
    int base_len;
    int temp_dir_len;
#ifndef SHCTIL_STEM_BASENAME
    int base_offset;
#endif
    int path_size;
#endif

    if ((g_til_info->driver_flags & SHC_CMN_KEEP_INTERMEDIATES) != 0) {
        return;
    }
    temp_path = SHCTIL_TEMP_PATH;
    if (SHCTIL_ACCESS(temp_path, SHC_ACCESS_EXISTS) != 0) {
        return;
    }
#if SHC_RELEASE >= 5108
    final_path = shc_v51_sidecar_path(g_til_info, SHCTIL_OUTPUT_KIND);
#else
    stem_path = SHCTIL_STEM_FILE;
    base_len = (int)strlen(file_name_of(stem_path));
#ifdef SHCTIL_STEM_BASENAME
    // file_name_of returns one buffer, which the call for temp_path below
    // fills again. So the name is copied first.
    output_name =
        (char *)alloc_zeroed_or_fatal(base_len + SHCTIL_FINAL_EXT_SIZE);
    strcat(output_name, file_name_of(stem_path));
    for (i = 0; i < strlen(output_name) && output_name[i] != '.'; i++) {
    }
    if (output_name[i] == '.') {
        output_name[i] = '\0';
    }
    strcat(output_name, SHCTIL_FILE_EXTENSION);
#endif
    temp_dir_len =
        (int)strlen(temp_path) - (int)strlen(file_name_of(temp_path));
#ifndef SHCTIL_STEM_BASENAME
    base_offset = (int)strlen(stem_path) - base_len;
#endif
    path_size = base_len + temp_dir_len + SHCTIL_FINAL_EXT_SIZE;
    final_path = (char *)alloc_zeroed_or_fatal(path_size);
    stock_strncpy(final_path, temp_path, (shc_size_t)temp_dir_len);
#ifdef SHCTIL_STEM_BASENAME
    strcat(final_path, output_name);
#else
    strcat(final_path, stem_path + base_offset);
    // VC6 builds R04's finalize_dtb_file only with base_len as the index. With
    // i, it addresses the byte as [ECX+EBX], not [EBX+ECX]. VC4.1 builds
    // finalize_dtb_file only with i, in R10 to R03. With base_len, it addresses
    // the byte as [ECX+EBP], not [EBP+ECX]. R32's and R01's other two
    // finalizers take either.
#if SHC_VC6
    for (base_len = (int)strlen(final_path);
         base_len > 0 && final_path[base_len] != '.'; base_len--) {
    }
    if (final_path[base_len] == '.') {
        final_path[base_len] = '\0';
    }
#else
    for (i = (int)strlen(final_path); i > 0 && final_path[i] != '.'; i--) {
    }
    if (final_path[i] == '.') {
        final_path[i] = '\0';
    }
#endif
    strcat(final_path, SHCTIL_FILE_EXTENSION);
#endif
#endif
    if (SHCTIL_ACCESS(final_path, SHC_ACCESS_EXISTS) == 0 &&
        SHCTIL_ACCESS(final_path, SHC_ACCESS_WRITE) != 0) {
        stock_remove(temp_path);
        g_fatal_file_path = final_path;
        report_error_and_exit(SHC_MSG_CREATE_FAILED);
    } else {
        g_fatal_file_path = 0;
    }
    stock_remove(final_path);
    if (stock_rename(temp_path, final_path) != 0 && g_fatal_reported == 0) {
        report_error_and_exit(SHC_MSG_OPEN_FAILED);
    }
    stock_remove(temp_path);
#ifdef SHCTIL_STEM_BASENAME
    stock_free(output_name);
#endif
    stock_free(final_path);
}

// The includer's macros end here, for the next finalizer to define.
#undef SHCTIL_STEM_BASENAME
#undef SHCTIL_STEM_FILE
#undef SHCTIL_FINALIZER
#undef SHCTIL_TEMP_PATH
#undef SHCTIL_FILE_EXTENSION
#undef SHCTIL_OUTPUT_KIND
