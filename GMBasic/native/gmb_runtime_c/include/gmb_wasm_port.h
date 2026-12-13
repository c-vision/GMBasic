/* gmb_wasm_port.h — dichiarazioni delle primitive POSIX che wasi-libc (preview1) NON
 * dichiara ma che il runtime usa, con la definizione di fallimento esplicito in
 * `GMBasic/native/gmb_runtime_c/src/gmb_wasm_posix.c` (runtime condiviso, AGENTS §0bis:
 * prima stava in `gmb_vm_c/gmb_eval_port_wasm.c`, ma serve anche ai consumatori del solo
 * runtime, non solo al valutatore).
 *
 * CONTESTO. WASI *preview1* non ha socket: `wasi-libc` espone `send`/`recv`/`accept`/
 * `shutdown`/`getsockopt` (linkano) ma **cancella le dichiarazioni** di `socket`,
 * `connect`, `bind`, `listen`, `setsockopt`, `getsockname`, `getpeername`, `sendto`,
 * `recvfrom`, `socketpair` (sono sotto `__wasilibc_unmodified_upstream ||
 * __wasilibc_use_wasip2`), non dichiara `inet_addr`/`pipe`, e non fornisce `<netdb.h>`.
 * Senza queste dichiarazioni clang ≥16 promuove l'uso a ERRORE (`call to undeclared
 * function`), quindi i moduli che le usano (`gmb_network.c`, `gmb_msg.c`,
 * `gmb_observe_sources.c`, `gmb_shell.c`, `gmb_torch.c`, `gmb_builtin.c`) non si compilano
 * per wasm e vengono esclusi dal profilo — il che renderebbe impossibile linkare il
 * valutatore (dispatcher della VM → rete).
 *
 * COSA GARANTISCE. Le dichiarazioni qui sotto sono quelle POSIX standard (le stesse della
 * libc musl): compilano, e le definizioni (nel port) falliscono SEMPRE in modo esplicito
 * con `errno = ENOSYS` (o `EAI_FAIL` per il resolver). Non c'è nessun percorso che finga
 * una connessione riuscita: un programma che usa NET su wasm riceve un errore.
 *
 * Fuori da wasm (o su wasip2, dove le socket esistono) il file non dichiara nulla.
 */
#ifndef GMB_WASM_PORT_H
#define GMB_WASM_PORT_H

#if defined(__wasm32__) && !defined(__wasilibc_use_wasip2)

#include <stdio.h>
#include <sys/types.h>
#include <sys/socket.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── processi ─────────────────────────────────────────────────────────────────────────────
 * WASI non ha fork/exec: `popen` restituisce NULL con errno=ENOSYS, `pclose` -1. */
FILE* popen(const char* command, const char* type);
int pclose(FILE* stream);

/* ── socket: dichiarazioni (definizioni nel port, sempre ENOSYS) ────────────────────────── */
int socket(int domain, int type, int protocol);
int socketpair(int domain, int type, int protocol, int sv[2]);
int connect(int fd, const struct sockaddr* addr, socklen_t addrlen);
int bind(int fd, const struct sockaddr* addr, socklen_t addrlen);
int listen(int fd, int backlog);
int getsockname(int fd, struct sockaddr* addr, socklen_t* addrlen);
int getpeername(int fd, struct sockaddr* addr, socklen_t* addrlen);
int setsockopt(int fd, int level, int optname, const void* optval, socklen_t optlen);
ssize_t sendto(int fd, const void* buf, size_t len, int flags,
               const struct sockaddr* addr, socklen_t addrlen);
ssize_t recvfrom(int fd, void* buf, size_t len, int flags,
                 struct sockaddr* addr, socklen_t* addrlen);

/* ── indirizzi / pipe ───────────────────────────────────────────────────────────────────── */
unsigned int inet_addr(const char* cp);   /* ritorna INADDR_NONE */
int pipe(int fd[2]);                      /* -1 + ENOSYS */

/* ── opzioni socket: su wasip1 i macro NON esistono affatto ────────────────────────────────
 * `<sys/socket.h>` di wasi-libc definisce `SO_*` solo sotto `__wasilibc_use_wasip2`; i valori
 * qui sotto sono quelli dello standard Linux (gli stessi che wasip2 adotta), quindi il codice
 * e l'ABI restano identici. Non servono a nessun sistema reale: `setsockopt` in questo profilo
 * fallisce sempre con ENOSYS (non esiste un socket da configurare). */
#define SO_REUSEADDR 2
#define SO_ERROR     4
#define SO_KEEPALIVE 9

#ifdef __cplusplus
}
#endif
#endif /* __wasm32__ && !__wasilibc_use_wasip2 */

#endif /* GMB_WASM_PORT_H */
