/* gmb_wasm_posix.c — strato di PORTABILITÀ wasm32-wasi del runtime C.
 *
 * PERCHÉ ESISTE. Il runtime (`gmb_runtime_c`) e la VM/C (`gmb_vm_c`, il valutatore di
 * espressioni a runtime) referenziano primitive che WASI *preview1* non fornisce:
 *   - nessun socket: `wasi-libc` non dichiara `socket`/`connect`/`bind`/`listen`/
 *     `setsockopt`/`getsockname`/`getpeername`/`sendto`/`recvfrom`/`socketpair`, non
 *     dichiara `inet_addr`/`pipe` e non fornisce `<netdb.h>`;
 *   - nessun processo figlio (`popen`/`pclose`, `system`);
 *   - nessun nome host (`gethostname`), nessun file temporaneo anonimo (`tmpfile`);
 *   - nessun terminale con termios (`tcgetattr`/`tcsetattr`);
 *   - libffi non ha una port wasm32-wasi (quella vendorizzata è EMSCRIPTEN-only) e non c'è
 *     OpenSSL, quindi `gmb_network.c` non compila il blocco TLS (`GMB_HAS_SSL`).
 *
 * COSA FA. Fornisce le DEFINIZIONI mancanti con un FALLIMENTO ESPLICITO: `errno = ENOSYS`
 * (o `EAI_FAIL` per il resolver) e, dove non esiste un codice d'errore naturale (TLS, FFI
 * oltre gli 8 argomenti), un messaggio su stderr + `abort()`. Non è uno stub che finge un
 * risultato (AGENTS §0bis: mai un `return 0` silenzioso): è la dichiarazione del profilo
 * "primitiva assente", e un programma che la usa FALLISCE invece di produrre un risultato
 * sbagliato.
 *
 * Le firme sono copiate dai prototipi pubblici (`gmb_wasm_port.h`, `gmb_network.h`,
 * `gmb_call.h`): su wasm il linker NON controlla i tipi dei simboli, quindi una firma
 * sbagliata sarebbe un errore silenzioso. Se un prototipo cambia, va aggiornato qui.
 *
 * Fuori da wasm (o su wasip2, dove le socket esistono) il file è VUOTO: la compilazione
 * nativa non vede nessuno di questi simboli.
 */
#if defined(__wasm32__) && !defined(__wasilibc_use_wasip2)

#include "gmb_wasm_port.h"   /* dichiarazioni: popen/pclose, socket, inet_addr, pipe, SO_* */
#include "gmb_network.h"     /* prototipi gmb_ssl_* (blocco TLS escluso: niente OpenSSL) */
#include "gmb_call.h"        /* prototipi FFI NATIVE (nessuna libffi wasm32-wasi) */

#include <errno.h>
#include <netdb.h>           /* struct addrinfo: la stessa di gmb_network.c (generic-musl) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* Fallimento esplicito e non mascherabile per le operazioni senza codice d'errore. */
_Noreturn static void gmb_wasm_unavail(const char* fn)
{
    fprintf(stderr,
            "GMBASIC wasm32-wasi: %s non disponibile in questo profilo "
            "(WASI preview1: nessun socket/processo/libffi/TLS)\n",
            fn);
    fflush(stderr);
    abort();
}

/* ── Processi (nessuna fork/exec in WASI) ──────────────────────────────────────────────── */
FILE* popen(const char* command, const char* type)
{
    (void)command; (void)type;
    fprintf(stderr, "GMBASIC wasm32-wasi: popen() non disponibile (WASI non ha processi figli)\n");
    fflush(stderr);
    errno = ENOSYS;
    return NULL;
}

int pclose(FILE* stream)
{
    (void)stream;
    errno = ENOSYS;
    return -1;
}

/* `system()` non ha una shell da lanciare: -1 + ENOSYS (il chiamante vede il fallimento). */
int system(const char* command)
{
    (void)command;
    fprintf(stderr, "GMBASIC wasm32-wasi: system() non disponibile (WASI non ha processi figli)\n");
    fflush(stderr);
    errno = ENOSYS;
    return -1;
}

/* NOTA — `flock` NON si definisce qui: la fornisce `gmb_db_c/src/common/gmb_db_port_wasm.c`
 * (no-op, `return 0`: WASI preview1 non ha lock advisory e l'istanza wasm è unica). Una
 * seconda definizione in questo file farebbe `duplicate symbol: flock` nel link dei programmi
 * che tirano dentro il motore DB — misurato il 2026-12-10. Il motivo per cui serve una
 * definizione è `gmb_fetch.c` (serializza il download di un modello con `flock`), che sul
 * wasm finisce nel closure di AI/replay: senza, il programma non linka affatto. */

/* ── Socket (WASI preview1: nessuna rete) ────────────────────────────────────────────────
 * `send`/`recv`/`accept`/`shutdown`/`getsockopt` li fornisce wasi-libc (ma senza un socket
 * creato non servono). Tutte le primitive di CREAZIONE/connessione falliscono con ENOSYS. */
int socket(int domain, int type, int protocol)
{
    (void)domain; (void)type; (void)protocol;
    errno = ENOSYS;
    return -1;
}

int socketpair(int domain, int type, int protocol, int sv[2])
{
    (void)domain; (void)type; (void)protocol; (void)sv;
    errno = ENOSYS;
    return -1;
}

int connect(int fd, const struct sockaddr* addr, socklen_t addrlen)
{
    (void)fd; (void)addr; (void)addrlen;
    errno = ENOSYS;
    return -1;
}

int bind(int fd, const struct sockaddr* addr, socklen_t addrlen)
{
    (void)fd; (void)addr; (void)addrlen;
    errno = ENOSYS;
    return -1;
}

int listen(int fd, int backlog)
{
    (void)fd; (void)backlog;
    errno = ENOSYS;
    return -1;
}

int getsockname(int fd, struct sockaddr* addr, socklen_t* addrlen)
{
    (void)fd; (void)addr; (void)addrlen;
    errno = ENOSYS;
    return -1;
}

int getpeername(int fd, struct sockaddr* addr, socklen_t* addrlen)
{
    (void)fd; (void)addr; (void)addrlen;
    errno = ENOSYS;
    return -1;
}

int setsockopt(int fd, int level, int optname, const void* optval, socklen_t optlen)
{
    (void)fd; (void)level; (void)optname; (void)optval; (void)optlen;
    errno = ENOSYS;
    return -1;
}

ssize_t sendto(int fd, const void* buf, size_t len, int flags,
               const struct sockaddr* addr, socklen_t addrlen)
{
    (void)fd; (void)buf; (void)len; (void)flags; (void)addr; (void)addrlen;
    errno = ENOSYS;
    return -1;
}

ssize_t recvfrom(int fd, void* buf, size_t len, int flags,
                 struct sockaddr* addr, socklen_t* addrlen)
{
    (void)fd; (void)buf; (void)len; (void)flags; (void)addr; (void)addrlen;
    errno = ENOSYS;
    return -1;
}

unsigned int inet_addr(const char* cp)
{
    (void)cp;
    return 0xFFFFFFFFu;   /* INADDR_NONE: nessun indirizzo valido */
}

int pipe(int fd[2])
{
    (void)fd;
    errno = ENOSYS;
    return -1;
}

/* ── Risoluzione nomi (`<netdb.h>` di wasi-libc non esiste; la struct viene da generic-musl,
 *    la stessa inclusa da `gmb_network.c`) ──────────────────────────────────────────────── */
int getaddrinfo(const char* node, const char* service,
                const struct addrinfo* hints, struct addrinfo** res)
{
    (void)node; (void)service; (void)hints;
    if (res) *res = NULL;
    return EAI_FAIL;
}

void freeaddrinfo(struct addrinfo* res)
{
    /* Mai nulla da liberare: `getaddrinfo` fallisce sempre. */
    (void)res;
}

/* ── Nome host (WASI non ne espone uno) ────────────────────────────────────────────────── */
int gethostname(char* name, size_t len)
{
    /* Nessun nome host nel profilo: -1 + ENOSYS. I chiamanti (`gmb_sysinfo.c`: SYS$MACHINE,
     * `gmb_network.c`) trattano il fallimento e restituiscono una stringa VUOTA — che è la
     * verità, non un nome inventato. */
    (void)len;
    if (name && len) name[0] = '\0';
    errno = ENOSYS;
    return -1;
}

/* ── File temporaneo anonimo: il filesystem WASI è virtuale e non ha `tmpfile()` ────────── */
FILE* tmpfile(void)
{
    errno = ENOSYS;
    return NULL;
}

/* ── Terminale (WASI non ha termios: solo flussi stdio) ─────────────────────────────────── */
int tcgetattr(int fd, struct termios* t)
{
    (void)fd; (void)t;
    errno = ENOSYS;
    return -1;
}

int tcsetattr(int fd, int action, const struct termios* t)
{
    (void)fd; (void)action; (void)t;
    errno = ENOSYS;
    return -1;
}

/* ── TLS (gmb_network.c non compila il blocco `GMB_HAS_SSL` senza OpenSSL) ─────────────── */
void gmb_ssl_init(void) { }

int64_t gmb_ssl_connect(const char* host, int port, int64_t timeout_ms)
{
    (void)host; (void)port; (void)timeout_ms;
    gmb_wasm_unavail("gmb_ssl_connect (TLS)");
}

int64_t gmb_ssl_listen(int port, const char* cert_path, const char* cert_password)
{
    (void)port; (void)cert_path; (void)cert_password;
    gmb_wasm_unavail("gmb_ssl_listen (TLS)");
}

int64_t gmb_ssl_accept(int64_t listener)
{
    (void)listener;
    gmb_wasm_unavail("gmb_ssl_accept (TLS)");
}

int64_t gmb_ssl_server_handshake(int64_t listener, int64_t client_socket)
{
    (void)listener; (void)client_socket;
    gmb_wasm_unavail("gmb_ssl_server_handshake (TLS)");
}

int gmb_ssl_send(int64_t handle, const uint8_t* data, size_t len)
{
    (void)handle; (void)data; (void)len;
    gmb_wasm_unavail("gmb_ssl_send (TLS)");
}

int gmb_ssl_recv(int64_t handle, uint8_t* buf, size_t len)
{
    (void)handle; (void)buf; (void)len;
    gmb_wasm_unavail("gmb_ssl_recv (TLS)");
}

int gmb_ssl_recv_block(int64_t handle, uint8_t* buf, size_t len, int64_t timeout_ms)
{
    (void)handle; (void)buf; (void)len; (void)timeout_ms;
    gmb_wasm_unavail("gmb_ssl_recv_block (TLS)");
}

int gmb_ssl_last_want(int64_t handle)
{
    (void)handle;
    return 0;
}

void gmb_ssl_close(int64_t handle)
{
    (void)handle;
}

int gmb_ssl_is_active(int64_t handle)
{
    (void)handle;
    return 0;
}

/* ── FFI NATIVE (libffi) ─────────────────────────────────────────────────────────────────
 * `gmb_call_enabled()` risponde 0 — è la verità: libffi non esiste per wasm32-wasi. I
 * chiamanti in `gmb_vm_core.c` ricadono sul dispatch storico per ≤8 argomenti, quindi
 * l'FFI semplice continua a funzionare; oltre, con struct/UDT o con callback, si fallisce
 * esplicitamente invece di restituire un valore inventato. */
int gmb_call_enabled(void)
{
    return 0;
}

int gmb_call_invoke(void* fn, int n, const unsigned char* is_int,
                    void* const* vals, int ret_is_int, void* ret)
{
    (void)fn; (void)n; (void)is_int; (void)vals; (void)ret_is_int; (void)ret;
    gmb_wasm_unavail("gmb_call_invoke (FFI NATIVE >8 argomenti)");
}

int gmb_call_invoke_slots(void* fn, int n, const gmb_call_slot* slots,
                          void* const* vals, int ret_kind,
                          int ret_nfields, const unsigned char* ret_field_type,
                          const int* ret_field_off, int ret_struct_size,
                          void* ret)
{
    (void)fn; (void)n; (void)slots; (void)vals; (void)ret_kind; (void)ret_nfields;
    (void)ret_field_type; (void)ret_field_off; (void)ret_struct_size; (void)ret;
    gmb_wasm_unavail("gmb_call_invoke_slots (FFI NATIVE con struct/UDT)");
}

void* gmb_closure_create(int n, const unsigned char* param_is_int, int ret_kind,
                         void (*handler)(void* user, void* ret, void** args),
                         void* user, void** out_handle)
{
    (void)n; (void)param_is_int; (void)ret_kind; (void)handler; (void)user; (void)out_handle;
    gmb_wasm_unavail("gmb_closure_create (callback NATIVA → BASIC)");
}

void gmb_closure_free(void* handle)
{
    (void)handle;
    gmb_wasm_unavail("gmb_closure_free");
}

#endif /* __wasm32__ && !__wasilibc_use_wasip2 */
