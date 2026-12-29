// Pre-5.0 SHC profiles and environment rule helpers for Saturn and CPS3 builds.
#ifndef SHC_V4_PROFILE_H
#define SHC_V4_PROFILE_H

#if defined(SHC_SATURN) || defined(SHC_SF3)

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum shc_v4_profile_id {
    SHC_PROFILE_R26 = 0,
#if defined(SHC_SATURN)
    SHC_PROFILE_SATURN,
    SHC_PROFILE_SBL601,
    SHC_PROFILE_BUP,
    SHC_PROFILE_CPK,
    SHC_PROFILE_ADX,
    SHC_PROFILE_FFS
#elif defined(SHC_SF3)
    SHC_PROFILE_CPS3,
    SHC_PROFILE_3S,
    SHC_PROFILE_2I,
    SHC_PROFILE_NG,
    SHC_PROFILE_NG_SOUND
#endif
} shc_v4_profile_id;

static inline int shc_v4_streq_ci(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static inline int shc_v4_parse_profile(const char *name)
{
    if (name == 0 || *name == '\0') {
#if defined(SHC_SATURN)
        return SHC_PROFILE_SATURN;
#else
        return SHC_PROFILE_CPS3;
#endif
    }
    if (shc_v4_streq_ci(name, "r26") || shc_v4_streq_ci(name, "stock")) {
        return SHC_PROFILE_R26;
    }
#if defined(SHC_SATURN)
    if (shc_v4_streq_ci(name, "saturn") ||
        shc_v4_streq_ci(name, "burning-rangers") ||
        shc_v4_streq_ci(name, "game")) {
        return SHC_PROFILE_SATURN;
    }
    if (shc_v4_streq_ci(name, "sbl601") || shc_v4_streq_ci(name, "sbl")) {
        return SHC_PROFILE_SBL601;
    }
    if (shc_v4_streq_ci(name, "bup")) {
        return SHC_PROFILE_BUP;
    }
    if (shc_v4_streq_ci(name, "cpk")) {
        return SHC_PROFILE_CPK;
    }
    if (shc_v4_streq_ci(name, "adx")) {
        return SHC_PROFILE_ADX;
    }
    if (shc_v4_streq_ci(name, "ffs")) {
        return SHC_PROFILE_FFS;
    }
#elif defined(SHC_SF3)
    if (shc_v4_streq_ci(name, "cps3") || shc_v4_streq_ci(name, "sf3")) {
        return SHC_PROFILE_CPS3;
    }
    if (shc_v4_streq_ci(name, "3s") || shc_v4_streq_ci(name, "sfiii3")) {
        return SHC_PROFILE_3S;
    }
    if (shc_v4_streq_ci(name, "2i") || shc_v4_streq_ci(name, "sfiii2")) {
        return SHC_PROFILE_2I;
    }
    if (shc_v4_streq_ci(name, "ng") || shc_v4_streq_ci(name, "sfiii")) {
        return SHC_PROFILE_NG;
    }
    if (shc_v4_streq_ci(name, "ng-sound")) {
        return SHC_PROFILE_NG_SOUND;
    }
#endif
    return -1;
}

static inline shc_v4_profile_id shc_v4_profile(void)
{
    static int cached = -2;

    if (cached == -2) {
        const char *env = getenv("SHC_PROFILE");
        cached = shc_v4_parse_profile(env);
        if (cached < 0) {
            fprintf(stderr, "shc: unknown profile '%s'\n", env ? env : "");
            exit(3);
        }
    }
    return (shc_v4_profile_id)cached;
}

static inline int shc_v4_env_int(const char *name, int dflt)
{
    const char *v;

    if (shc_v4_profile() == SHC_PROFILE_R26) {
        dflt = 0;
    }
    v = getenv(name);
    if (v == 0 || *v == '\0') {
        return dflt;
    }
    return (int)strtol(v, 0, 0);
}

static inline int shc_v4_env_hex_or_int(const char *name, int dflt)
{
    const char *v;
    unsigned char c;

    if (shc_v4_profile() == SHC_PROFILE_R26) {
        dflt = 0;
    }
    v = getenv(name);
    if (v == 0 || *v == '\0') {
        return dflt;
    }
    c = (unsigned char)v[0];
    if (v[1] == '\0') {
        if (c >= 'a' && c <= 'f') {
            return 10 + (int)(c - 'a');
        }
        if (c >= 'A' && c <= 'F') {
            return 10 + (int)(c - 'A');
        }
    }
    return (int)strtol(v, 0, 0);
}

#endif // defined(SHC_SATURN) || defined(SHC_SF3)

#endif // SHC_V4_PROFILE_H
