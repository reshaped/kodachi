// signal as the Microsoft C runtime provides it: Microsoft signal numbers, and
// one-shot delivery that resets a handler to SIG_DFL before running it.
#ifndef SHC_DOS_SIGNAL_H
#define SHC_DOS_SIGNAL_H

#include "shc_abi.h"
#include "shc_cmn_wire.h"

#include <signal.h>
#include <string.h>

typedef void(SHC_CDECL *shc_dos_signal_fn)(int);

static shc_dos_signal_fn shc_dos_signal(int sig, shc_dos_signal_fn fn)
{
#if defined(_MSC_VER)
    return signal(sig, fn);
#else
    struct sigaction sa;
    struct sigaction old_sa;
    int posix_sig;

    // Windows SIGBREAK (21) and SIGABRT (22) are SIGTTIN and SIGTTOU on POSIX.
    switch (sig) {
    case SHC_SIGINT:
        posix_sig = SIGINT;
        break;
    case SHC_SIGILL:
        posix_sig = SIGILL;
        break;
    case SHC_SIGSEGV:
        posix_sig = SIGSEGV;
        break;
    case SHC_SIGABRT:
        posix_sig = SIGABRT;
        break;
    default:
        return SIG_DFL;
    }
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = fn;
    sigemptyset(&sa.sa_mask);
    if (fn != SIG_DFL && fn != SIG_IGN) {
        sa.sa_flags = SA_RESETHAND | SA_NODEFER;
    }
    if (sigaction(posix_sig, &sa, &old_sa) != 0) {
        return SIG_ERR;
    }
    return old_sa.sa_handler;
#endif
}

#endif // SHC_DOS_SIGNAL_H
