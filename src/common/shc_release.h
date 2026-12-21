// Release numbers and the compiler features used by each Windows build.
#ifndef SHC_RELEASE_H
#define SHC_RELEASE_H

// SHC_RELEASE encodes major/minor version in the first two digits and
// revision in the last two (5010 = 5.0 R10, 5113 = 5.1 R13). Windows builds
// may compile individual functions with an earlier recipe and see that
// recipe's number. R04 recipes define both SHC_R04 and SHC_R08 and resolve
// to 5104. R01 recipes define SHC_R01 on top of R03 or R32 and resolve to
// 5101.
#if defined(SHC_R13)
#define SHC_RELEASE 5113
#elif defined(SHC_R11)
#define SHC_RELEASE 5111
#elif defined(SHC_R04)
#define SHC_RELEASE 5104
#elif defined(SHC_R08)
#define SHC_RELEASE 5108
#elif defined(SHC_R01)
#define SHC_RELEASE 5101
#elif defined(SHC_R03)
#define SHC_RELEASE 5103
#elif defined(SHC_R32)
#define SHC_RELEASE 5032
#elif defined(SHC_R31)
#define SHC_RELEASE 5031
#elif defined(SHC_R28)
#define SHC_RELEASE 5028
#elif defined(SHC_R10)
#define SHC_RELEASE 5010
#else
#define SHC_RELEASE 5026
#endif

// Compiler-family guards for codegen-only differences. The #else branch
// computes the same result and is what native builds compile.
#if defined(_MSC_VER) && _MSC_VER < 1100
#define SHC_VC4 1
#else
#define SHC_VC4 0
#endif

#if defined(_MSC_VER) && _MSC_VER == 1100
#define SHC_VC5 1
#else
#define SHC_VC5 0
#endif

#if defined(_MSC_VER) && _MSC_VER >= 1200
#define SHC_VC6 1
#else
#define SHC_VC6 0
#endif

#ifdef _MSC_VER
#define SHC_INLINE __inline
#else
#define SHC_INLINE inline
#endif

// VC6 omits dead epilogues after a noreturn call. VC4 has no such attribute.
#if SHC_VC6
#define SHC_NORETURN __declspec(noreturn)
#else
#define SHC_NORETURN
#endif

#endif // SHC_RELEASE_H
