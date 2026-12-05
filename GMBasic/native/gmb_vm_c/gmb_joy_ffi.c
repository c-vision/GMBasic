/* gmb_joy_ffi.c — adattatori FFI per il namespace JOY.
 *
 * PERCHÉ. Le 4 letture `JOY.PORTS/AVAILABLE/NAME/MASK` erano builtin; il motore è
 * UNO solo (`gmb_joy_*`, `gmb_joy.c` del runtime C condiviso, sopra SDL). Qui
 * diventano un modulo FFI (`shared/include/joy.inc`) con gli stessi valori delle
 * 4 gambe (§0bis). Lo stato è hardware (nessun oggetto managed).
 *
 * DOVE VIVE. `libgmb_bsp` (linka `gmb_runtime_core_shared`).
 */
#include "gmb_runtime.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_JOY_TLS __declspec(thread)
#else
#define GMB_JOY_TLS __thread
#endif

static GMB_JOY_TLS char* g_joy_buf;
static GMB_JOY_TLS size_t g_joy_cap;

static const char* joy_ret(const char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_joy_cap)
    {
        char* nb = (char*)realloc(g_joy_buf, n + 1);
        if (!nb) return "";
        g_joy_buf = nb;
        g_joy_cap = n + 1;
    }
    if (n) memcpy(g_joy_buf, s, n);
    g_joy_buf[n] = 0;
    return g_joy_buf;
}

int64_t ofx_joy_ports(void) { return (int64_t)gmb_joy_count(); }
int64_t ofx_joy_available(int64_t port) { return (int64_t)gmb_joy_is_present((int)port); }
int64_t ofx_joy_mask(int64_t port) { return (int64_t)gmb_joy_get_state((int)port); }
const char* ofx_joy_name(int64_t port) { return joy_ret(gmb_joy_get_name((int)port)); }
