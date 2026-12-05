/* ── NON-WINDOWS: questo file NON deve ombreggiare l'header di SISTEMA ──────────
 * Gli shim POSIX→Win32 finiscono nel payload di compilazione dei RID `win-*`
 * (`tools/sh/libs_build_release.sh`), ma se una copia finisce nella cache di un RID
 * POSIX (`~/.gmbasic/libs/<rid>/include`, che il build mette in `-I` PRIMA del SDK)
 * ombreggia `<netdb.h>` e nasconde getpid/DIR/dlopen/struct passwd/…: ogni build
 * macOS/Linux pulita falliva con "call to undeclared function". Con `include_next`
 * la copia delega all'header vero: resta innocua ovunque venga installata.
 * Su Windows la condizione è falsa e vale l'implementazione qui sotto. */
#if !defined(_WIN32) && !defined(_WIN64)
#  if defined(__clang__) || defined(__GNUC__)
#    include_next <netdb.h>
#  endif
#endif

#pragma once
#include "gmb_win32.h"
