/* FILE: native/gmb_db_c/src/common/gmb_db_port_wasm.c
 * Shim di portabilità per wasm32-wasi del motore DB.
 *
 * wasi-libc (preview1) non fornisce:
 *   - mkstemp / mkdtemp  (usati dal motore DBF per gli indici temporanei);
 *   - flock               (lock advisory cross-process).
 *
 * I primi due si implementano con le sole primitive WASI (open O_CREAT|O_EXCL,
 * mkdir) e un ciclo di retry: stessa semantica POSIX, nessun file lasciato
 * aperto su collisione. `flock` NON ha un equivalente WASI: l'istanza wasm e'
 * unica e il preopen e' l'unico canale verso l'host, quindi il lock e' un
 * no-op DICHIARATO (il limite e' scritto nella guida wasm, non nascosto).
 *
 * Fuori da wasm il file e' vuoto: il target nativo CMake non lo compila
 * (`GMB_DB_PORT_SOURCES` esclude `src/common/`), il build wasm lo prende con
 * `find src -name '*.c'`.
 */
#if defined(__wasm32__)

#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <errno.h>
#include <time.h>
#include <stdint.h>

static unsigned long gmb_db_wasm_seed = 0;

static void gmb_db_wasm_fill(char *p, size_t n)
{
  static const char alphabet[] = "abcdefghijklmnopqrstuvwxyz0123456789";
  size_t i;
  if (gmb_db_wasm_seed == 0) {
    gmb_db_wasm_seed = (unsigned long)time(NULL) ^ (unsigned long)(uintptr_t)p ^ 0x9e3779b9u;
  }
  for (i = 0; i < n; i++) {
    gmb_db_wasm_seed = gmb_db_wasm_seed * 1103515245u + 12345u;
    p[i] = alphabet[(gmb_db_wasm_seed >> 16) % (sizeof(alphabet) - 1)];
  }
}

int mkstemp(char *tmpl)
{
  size_t n = strlen(tmpl);
  int i, fd;
  if (n < 6 || memcmp(tmpl + n - 6, "XXXXXX", 6) != 0) { errno = EINVAL; return -1; }
  for (i = 0; i < 100; i++) {
    gmb_db_wasm_fill(tmpl + n - 6, 6);
    fd = open(tmpl, O_RDWR | O_CREAT | O_EXCL, 0600);
    if (fd >= 0) return fd;
    if (errno != EEXIST) return -1;
  }
  errno = EEXIST;
  return -1;
}

char *mkdtemp(char *tmpl)
{
  size_t n = strlen(tmpl);
  int i;
  if (n < 6 || memcmp(tmpl + n - 6, "XXXXXX", 6) != 0) { errno = EINVAL; return NULL; }
  for (i = 0; i < 100; i++) {
    gmb_db_wasm_fill(tmpl + n - 6, 6);
    if (mkdir(tmpl, 0700) == 0) return tmpl;
    if (errno != EEXIST) return NULL;
  }
  errno = EEXIST;
  return NULL;
}

int flock(int fd, int op)
{
  (void)fd;
  (void)op;
  return 0;
}

#else

/* TU non vuota sui target nativi (il file non entra nel loro target). */
typedef int gmb_db_port_wasm_unused_t;

#endif /* __wasm32__ */
