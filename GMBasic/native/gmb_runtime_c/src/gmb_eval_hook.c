/* gmb_eval_hook.c — registro del valutatore a runtime (compilatore C + VM).
 *
 * Due modalità:
 *  1. IN-PROCESS: un motore che ha già compilatore+VM registra le funzioni
 *     (`gmb_eval_register_env` / `gmb_eval_register_filter`).
 *  2. ON DEMAND: nessun motore nel processo (runtime condiviso, programmi
 *     C99Native) → si carica `libgmb_eval` (dylib) al primo uso e si chiama la
 *     sua `gmb_eval_run_env`. Il compilatore NON è linkato nel binario: viene
 *     usato solo quando un frammento va davvero valutato.
 * Se nessuna delle due è disponibile il chiamante riceve -1 (errore esplicito). */
#include "gmb_runtime.h"

#if !defined(__wasm32__)
#include <dlfcn.h>
#if defined(__APPLE__)
#include <mach-o/dyld.h>            /* _NSGetExecutablePath (sotto __APPLE__, più sotto) */
#endif
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*eval_run_fn)(const char* src, int as_stmt,
                           gmb_eval_env_get_fn get, gmb_eval_env_set_fn set,
                           void* env, gmb_eval_call_fn call,
                           gmb_eval_print_str_fn pstr, gmb_eval_print_num_fn pnum,
                           gmb_eval_print_nl_fn pnl, void* pctx, gmb_val_t* out);
typedef int (*eval_abi_fn)(void);
typedef const char* (*eval_err_fn)(void);

#if defined(__wasm32__)
/* ── WASM32-WASI: valutatore STATICO dentro il modulo ────────────────────────────────────
 * WASI preview1 non ha `dlopen` (wasi-libc lo dichiara e restituisce NULL): il ramo OS
 * sotto non può funzionare. Il valutatore però è lo STESSO codice delle altre gambe
 * (`gmb_eval_lib.c`: compilatore C + VM minima), quindi sul wasm si linka DENTRO il
 * `.wasm` e si chiama direttamente.
 *
 * La `g_run` ha un INIZIALIZZATORE FORTE: il riferimento a `gmb_eval_run_env` da questo
 * oggetto (che vive nell'archivio del runtime) è ciò che fa tirare all'archivio il membro
 * `gmb_eval_lib.o`. Senza, un archivio statico non includerebbe mai il valutatore (nessuno
 * lo nomina) e i predicati di testo tornerebbero al fallimento silenzioso di prima.
 *
 * I simboli sono quelli ESPORTATI da `gmb_eval_lib.c` (la "dylib" del caso nativo, qui
 * semplicemente un oggetto dello stesso archivio). */
extern int gmb_eval_run_env(const char* src, int as_stmt,
                            gmb_eval_env_get_fn get, gmb_eval_env_set_fn set,
                            void* env, gmb_eval_call_fn call,
                            gmb_eval_print_str_fn pstr, gmb_eval_print_num_fn pnum,
                            gmb_eval_print_nl_fn pnl, void* pctx, gmb_val_t* out);
extern int gmb_eval_abi(void);
extern const char* gmb_eval_run_error(void);
#endif

static gmb_eval_env_fn g_eval_env = NULL;
static gmb_eval_call_fn g_eval_call = NULL;

void gmb_eval_set_call(gmb_eval_call_fn fn) { g_eval_call = fn; }
gmb_eval_call_fn gmb_eval_get_call(void) { return g_eval_call; }
static gmb_eval_env_fn g_eval_filter = NULL;

#if defined(__wasm32__)
/* Nessun handle da caricare: il valutatore è già nel modulo. */
static eval_run_fn g_run = gmb_eval_run_env;
static eval_err_fn g_run_err = gmb_eval_run_error;
#else
/* handle della dylib (lazy, una volta) */
static void* g_lib = NULL;
static int g_lib_tried = 0;
static eval_run_fn g_run = NULL;
static eval_err_fn g_run_err = NULL;
#endif

void gmb_eval_register_env(gmb_eval_env_fn fn) { g_eval_env = fn; }

void gmb_eval_register_filter(gmb_eval_env_fn fn) { g_eval_filter = fn; }

const char* gmb_eval_last_error(void)
{
    static char err[384];
    /* Il MOTIVO vero sta nella libreria: se è caricata, si riporta il suo ultimo errore
     * (frammento non compilabile, builtin non implementato, eccezione del valutatore…).
     * Prima si diceva sempre "priva di gmb_eval_run_env" — falso appena la libreria era
     * caricata, e mascherava l'errore reale. */
    if (g_run_err) {
        const char* e = g_run_err();
        if (e && *e) return e;
    }
#if defined(__wasm32__)
    snprintf(err, sizeof err,
        "valutatore statico wasm privo di gmb_eval_run_error");
#else
    if (!g_lib) snprintf(err, sizeof err,
        "nessun valutatore a runtime: libro %s non caricabile", "libgmb_eval");
    else snprintf(err, sizeof err, "libgmb_eval priva di gmb_eval_run_env");
#endif
    return err;
}

#if defined(__wasm32__)
/* Il valutatore è linkato nel modulo: non c'è nulla da caricare. La funzione resta con la
 * stessa forma del caso nativo per non duplicare le due chiamate sotto. */
static void* load_eval_lib(void) { return g_run ? (void*)1 : NULL; }
#else
static void* load_eval_lib(void)
{
    if (g_lib_tried) return g_lib;
    g_lib_tried = 1;
#if defined(_WIN32)
    const char* file = "gmb_eval.dll";
#elif defined(__APPLE__)
    const char* file = "libgmb_eval.dylib";
#else
    const char* file = "libgmb_eval.so";
#endif
    char cand[10][2048];
    int n = 0;
    char exe[2048] = "";
#if defined(__APPLE__)
    { uint32_t sz = (uint32_t)sizeof exe; if (_NSGetExecutablePath(exe, &sz) != 0) exe[0] = 0; }
#endif
    if (exe[0]) {
        char dir[2048]; snprintf(dir, sizeof dir, "%s", exe);
        char* sl = strrchr(dir, '/');
        if (sl) {
            *sl = 0;
            snprintf(cand[n++], 2048, "%s/libs/%s/%s", dir, gmb_libs_rid(), file);
            snprintf(cand[n++], 2048, "%s/%s", dir, file);
            snprintf(cand[n++], 2048, "%s/../libs/%s/%s", dir, gmb_libs_rid(), file);
        }
    }
    {
        char root[2048];
        if (gmb_paths_repo_root(root, sizeof root) && root[0]) {
            /* gmb_paths_repo_root restituisce la radice del repo C (…/GMBasic). */
            snprintf(cand[n++], 2048, "%s/native/gmb_vm_c/build/%s", root, file);
            snprintf(cand[n++], 2048, "%s/build/libs/%s/%s", root, gmb_libs_rid(), file);
            snprintf(cand[n++], 2048, "%s/../build/libs/%s/%s", root, gmb_libs_rid(), file);
        }
    }
    {
        char cache[2048];
        gmb_paths_libs_cache_dir(cache, sizeof cache);
        if (cache[0]) snprintf(cand[n++], 2048, "%s/%s/%s", cache, gmb_libs_rid(), file);
    }
    snprintf(cand[n++], 2048, "%s", file);

    for (int i = 0; i < n; i++) {
        /* RTLD_GLOBAL: `libgmb_eval` DEFINISCE i simboli del compilatore
         * (`gmb_compile_bas_file`, …) e le sue dipendenze (`libgmb_runtime_core`, linkata
         * con `-undefined dynamic_lookup`) li CERCANO nell'immagine. Con RTLD_LOCAL i
         * simboli dell'eval non sono visibili alle sue dipendenze → la dlopen falliva con
         * "symbol not found in flat namespace" e ogni espressione valutata restava nil
         * (SPEED SELECT / SET FILTER restituivano nulli in silenzio su IL e C99Native). */
        void* h = dlopen(cand[i], RTLD_NOW | RTLD_GLOBAL);
        if (!h) continue;
        eval_abi_fn abi = (eval_abi_fn)dlsym(h, "gmb_eval_abi");
        eval_run_fn run = (eval_run_fn)dlsym(h, "gmb_eval_run_env");
        if (!abi || abi() != 1 || !run) { dlclose(h); continue; }
        g_lib = h; g_run = run;
        g_run_err = (eval_err_fn)dlsym(h, "gmb_eval_run_error");   /* opzionale */
        return g_lib;
    }
    return NULL;
}
#endif /* !__wasm32__: load_eval_lib via dlopen */

/* Nessun valutatore disponibile. Sul NATIVO non c'è motore nel processo e `libgmb_eval` non
 * è caricabile; sul wasm il valutatore statico c'è, quindi qui ci si arriva solo se anche
 * quello manca (build senza eval-lib: difetto di link, non "nessuna riga soddisfa"). NON è
 * "nessuna riga soddisfa la condizione": è un'espressione BASIC che non si può valutare.
 * Restituire -1 e lasciar decidere al chiamante produceva risultati SBAGLIATI IN SILENZIO
 * (misurato: `DBF JOIN … FOR AA.ID = BB.ID` su wasm restituiva `join= 0` con campi vuoti,
 * senza un errore; il motore tratta `erc != 0` come falso).
 * Qui l'errore è esplicito e il programma si ferma: un errore è meglio di una risposta falsa
 * (AGENTS §0sexies; stessa linea della clausola SPEED non valutata, commit `f044ba65`). */
static int eval_unavailable(const char* what)
{
    static int busy = 0;   /* rientranza: il raise non deve richiamare un eval e ricorrere */
    char msg[512];
    if (busy) return -1;
    busy = 1;
    snprintf(msg, sizeof msg,
             "%s: espressione BASIC non valutabile — %s; il programma si ferma (nessun "
             "risultato parziale)", what, gmb_eval_last_error());
    gmb_raise_error(5, msg, 0L);
    busy = 0;
    return -1;
}

int gmb_eval_env(const char* src, int as_stmt,
                 gmb_eval_env_get_fn get, gmb_eval_env_set_fn set,
                 void* env, gmb_eval_call_fn call,
                 gmb_eval_print_str_fn pstr, gmb_eval_print_num_fn pnum,
                 gmb_eval_print_nl_fn pnl, void* pctx, gmb_val_t* out)
{
    if (g_eval_env) return g_eval_env(src, as_stmt, get, set, env, call, pstr, pnum, pnl, pctx, out);
    if (load_eval_lib() && g_run) return g_run(src, as_stmt, get, set, env, call, pstr, pnum, pnl, pctx, out);
    return eval_unavailable("EVAL di un frammento BASIC");
}

int gmb_eval_filter_env(const char* src,
                        gmb_eval_env_get_fn get, gmb_eval_env_set_fn set,
                        void* env, gmb_eval_call_fn call,
                        gmb_eval_print_str_fn pstr, gmb_eval_print_num_fn pnum,
                        gmb_eval_print_nl_fn pnl, void* pctx, gmb_val_t* out)
{
    if (g_eval_filter) return g_eval_filter(src, 2, get, set, env, call, pstr, pnum, pnl, pctx, out);
    if (load_eval_lib() && g_run) return g_run(src, 2, get, set, env, call, pstr, pnum, pnl, pctx, out);
    return eval_unavailable("clausola FOR/FILTER/relazione da valutare");
}
