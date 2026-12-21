// shc_v51_sidecar_path, which names a .dtb, .dwi or .iop file for SHCPRM and
// SHCTIL in R08 and later. Before it includes this header, a program defines
// four macros. SHC_V51_SIDECAR_INFO is its request's type.
// SHC_V51_SOURCE_MEMBER and SHC_V51_OBJECT_MEMBER are the request's members
// that hold the source and object paths. SHC_V51_SIDECAR_FATAL is its fatal
// report. The program's headers declare alloc_zeroed_or_fatal and
// stock_sprintf.
#ifndef SHC_V51_SIDECAR_H
#define SHC_V51_SIDECAR_H

#include "shc_abi.h"
#include <string.h>

#if !defined(_MSC_VER)
// Return the basename within path. The caller can copy the prefix verbatim
// to keep the drive and directory separators.
static const char *shc_v51_basename(const char *path)
{
    const char *base;

    base = path;
    while (*path != '\0') {
        if (*path == '\\' || *path == '/' || *path == ':') {
            base = path + 1;
        }
        ++path;
    }
    return base;
}
#endif

#if defined(_MSC_VER)
extern void SHC_CDECL _splitpath(const char *, char *, char *, char *, char *);

// The two stages have separate declarations of the same request fields.
SHC_STATIC_ASSERT(SHC_OFFSETOF(SHC_V51_SIDECAR_INFO, SHC_V51_SOURCE_MEMBER) ==
                          0x00 &&
                      SHC_OFFSETOF(SHC_V51_SIDECAR_INFO,
                                   SHC_V51_OBJECT_MEMBER) == 0x3c,
                  sidecar_paths);
#endif

// SHCPRM checks the final path for writability and records the temporary
// path in the request. SHCTIL builds the final path again for the rename.
// When the user keeps intermediates, SHCPRM checks the saved path directly
// and SHCTIL leaves the file there.
//
// The object supplies the drive and directory. The .dtb takes its stem
// from the source, the .dwi and .iop from the object. Only the last dot
// in the basename starts the extension. The caller frees the returned
// path with stock_free. An unknown kind is fatal.
char *SHC_CDECL shc_v51_sidecar_path(SHC_V51_SIDECAR_INFO *info, int kind)
{
    const char *stem_path;
    const char *object_path;
    char *path;
#if !defined(_MSC_VER)
    int stem_len;
    const char *base;
    const char *dot;
    int prefix_len;
#else
    int path_size;
    char drive[4];
    char directory[256];
    char stem[256];
    char extension[256];
    char discarded[256];
#endif
    char folder[12];
    char suffix[12];

    switch (kind) {
    case SHC_SIDECAR_DTB:
        strcpy(suffix, ".dtb");
        strcpy(folder, "cppdtb\\");
        stem_path = info->SHC_V51_SOURCE_MEMBER;
        object_path = info->SHC_V51_OBJECT_MEMBER;
        break;
    case SHC_SIDECAR_DWI:
        strcpy(suffix, ".dwi");
        strcpy(folder, "dwfinf\\");
        stem_path = info->SHC_V51_OBJECT_MEMBER;
        object_path = info->SHC_V51_OBJECT_MEMBER;
        break;
    case SHC_SIDECAR_IOP:
        strcpy(suffix, ".iop");
        strcpy(folder, "shciop\\");
        stem_path = info->SHC_V51_OBJECT_MEMBER;
        object_path = info->SHC_V51_OBJECT_MEMBER;
        break;
    default:
        SHC_V51_SIDECAR_FATAL(SHC_MSG_BAD_SIDECAR_KIND);
#if !defined(_MSC_VER)
        return 0;
#endif
    }
#if !defined(_MSC_VER)
    prefix_len = (int)(shc_v51_basename(object_path) - object_path);
    base = shc_v51_basename(stem_path);
    dot = strrchr(base, '.');
    stem_len = dot ? (int)(dot - base) : (int)strlen(base);
    path = (char *)alloc_zeroed_or_fatal(prefix_len + (int)strlen(folder) +
                                         stem_len + (int)strlen(suffix) + 1);
    memcpy(path, object_path, prefix_len);
    strcat(path, folder);
    strncat(path, base, stem_len);
    strcat(path, suffix);
#else
    _splitpath(stem_path, drive, directory, stem, extension);
    _splitpath(object_path, drive, directory, discarded, extension);
    path_size = (int)(strlen(drive) + strlen(directory) + strlen(stem) +
                      strlen(folder) + strlen(suffix) + 1);
    path = (char *)alloc_zeroed_or_fatal(path_size);
    stock_sprintf(path, "%s%s%s%s%s", drive, directory, folder, stem, suffix);
#endif
    return path;
}

#undef SHC_V51_SIDECAR_INFO
#undef SHC_V51_SOURCE_MEMBER
#undef SHC_V51_OBJECT_MEMBER
#undef SHC_V51_SIDECAR_FATAL

#endif // SHC_V51_SIDECAR_H
