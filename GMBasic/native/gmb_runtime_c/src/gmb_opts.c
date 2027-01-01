/* Registro di opzioni GENERICO condiviso (§0bis — gmb_runtime_c).
 *
 * Superficie BASIC unica: `AI SET OPTION <nome>, <valore>` / `v = AI.Option("<nome>")`.
 *
 * Le voci del CORE vivono qui (una RIGA in gmb_opt_core[]): così TUTTI i backend C
 * (VM/C, C99, C99Native) le vedono senza dipendere da host esterni. Un dominio che
 * possiede il comportamento di una voce AGGANCIA il setter con `gmb_opt_attach`
 * (es. l'host MLX aggancia `moe_swap_dir` -> `gmb_mlx_set_moe_swap_dir`).
 */
#include "gmb_runtime.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char   name[64];
    char   desc[192];
    char   val[1024];
    int    set;
    void (*on_set)(const char* value);
} GmbOpt;

#define GMB_OPT_MAX 64
static GmbOpt g_opts[GMB_OPT_MAX];
static int     g_nopts = 0;
static int     g_init  = 0;

/* Voci disponibili in ogni backend C (host-agnostiche). */
static const struct { const char* name; const char* desc; } g_opt_core[] = {
    { "moe_swap_dir", "dir modello per lo streaming esperti MoE (vuoto = off)" },
    /* RADICE DEI MODELLI (2026-11-12). I MiniTest `TAG: heavy` e i sample scrivono
     * "~/ai/Models/<modello>": la gamba C non espandeva `~` e il path arrivava letterale al
     * loader. La voce e' il modo CANONICO (registro opzioni, non ambiente) per dire dove stanno
     * i pesi: `gmb_paths_model_path()` risolve `%MODELS%/x` e `~/ai/Models/x` su questo valore.
     * Vuoto = ~/ai/Models (il default storico), quindi nulla cambia per chi non la imposta. */
    { "path.models_root", "radice dei modelli per `%MODELS%` e `~/ai/Models` (vuoto = ~/ai/Models)" },
    /* Nomi di origine env, dichiarati qui perche' compaiano nell'elenco del registro
     * (`gmb_opt_at`) e siano impostabili con `AI SET OPTION`. La CHIAVE e' la stessa che
     * usa il ponte `gmb_opt_env` (registro se impostato, altrimenti la variabile d'ambiente),
     * quindi la dichiarazione non cambia il comportamento finche' la voce resta vuota. */
    { "GMB_TUI_SCRIPT", "typeahead scriptato per TUI/CI: tasti iniettati nell'input (vuoto = input reale)" },
    { "GMB_PKG_CACHE",  "dir cache dei pacchetti per REQUIRE (vuoto = <progetto>/packages)" },
    { "GMB_TORCH_PATH", "dir dei runtime ML (torch/mlx) quando i settings non la indicano" },
    /* ── GRAFICA e CONSOLE (2026-11-06): nomi che i moduli C leggono dal ponte
     * `gmb_opt_env` (gmb_console.c, gmb_iconsole.c, gmb_tui_*.c, gmb_gfx_present_sdl.c,
     * gmb_form.c, gmb_graphics.c). Dichiararli qui li rende visibili a `AI LIST OPTIONS`
     * e impostabili con `AI SET OPTION`; da vuoti non cambiano il comportamento. */
    { "GMB_CONSOLE",       "modo della console testuale (0/assente = auto; valore = modo forzato)" },
    { "GMB_CONSOLE_SIZE",  "griglia della console in colonne,righe (sovrascrive i settings)" },
    { "GMB_CONSOLE_FONT",  "font della console: nome[,dimensione] (sovrascrive i settings)" },
    { "GMB_SDLCONSOLE",    "console TUI su superficie SDL ('0' = disattivata)" },
    { "GMB_FONT_PATH",     "file del font usato da grafica e console" },
    { "GMB_UI_FONT_SIZE",  "dimensione in px del font UI (6..48, default 16)" },
    { "GMB_GFX_BACKEND",   "backend grafico: 'vulkan' o 'auto' (dove compilato)" },
    { "GMB_GFX_NULL",      "grafica headless senza finestra ('0' = disattivata)" },
    { "GMB_GFX_SCALE",     "scala di render forzata (rapporto drawable/logico)" },
    { "GMB_GFX_SHOT",      "file PNG della cattura della superficie grafica" },
    { "GMB_MOUSE_SCRIPT",  "sequenza di movimenti/click del mouse iniettati (test TUI)" },
    { "GMB_FORM_AUTOKEY",  "tasti automatici sui form (sequenza, test)" },
    { "GMB_FORM_AUTOCLICK","click automatici sui form (sequenza, test)" },
    { "GMB_FORM_SHOT",     "file PNG della cattura del form (test)" },
    { "GMB_FORM_SHOT_FRAME","frame in cui scattare GMB_FORM_SHOT (default 20)" },
    { "MAXXLIB_GRAPHICS",  "protocollo grafico del terminale: kitty o sixel (assente = dedotto da TERM)" },
    /* ── DIAGNOSTICA (2026-11-13): contabilità della memoria viva del runtime C, per tipo.
     * Attiva con `AI SET OPTION "debug.memory", "1"` o dalla sezione `engine` dei settings;
     * a fine esecuzione stampa su stderr una riga per tipo (blocchi/byte vivi e picco).
     * Spenta = costo nullo. Nessuna variabile d'ambiente. Vedi gmb_memstats.h. */
    { "debug.memory",      "contabilità memoria del runtime C per tipo, report su stderr a fine run (1 = attiva)" },
    /* ── CAP DEL PRESENT GRAFICO (2026-11-20): il ritmo della resa. Era un `33` fisso dentro
     * `gmb_gfx_present_sdl.c`: con il ciclo logico a 60 Hz un frame su due non arrivava allo
     * schermo (loop a 60 fps, resa visiva a 30). La voce rende il tetto configurabile e il
     * DEFAULT è il ritmo del clock: 0/vuota = segue `gmb_clock_frame_fps()`, che è il passo
     * con cui DOEVENTS parcheggia. Si imposta solo per forzare un tetto diverso (es. 30 su
     * una macchina lenta: si presenta la metà dei frame, ma il ciclo logico resta a 60 Hz). */
    { "engine.present.max_fps", "cap del present grafico in fps (0 = segue il clock)" },
    /* ── ACCESSIBILITA' (2026-11-28): flag GLOBALI di interfaccia, letti dal runtime a ogni
     * disegno (include/gmb_a11y.h). Valgono sia sul percorso TEXT/TUI sia su GRAPHICS/PIXEL;
     * si impostano con `AI SET OPTION` o dalla sezione `engine` dei settings. Non sono
     * variabili d'ambiente: passano dal registro come ogni altro parametro operativo. */
    { "ui.high_contrast", "contrasto massimo: testo AAA (7:1) e bordi 4.5:1 su ruoli e tema (1 = attiva)" },
    { "ui.text_scale", "scala del testo dell'interfaccia (0.75..3, default 1)" },
    { "ui.reduce_motion", "riduce il movimento: cursore senza blink e nessun ridisegno periodico (1 = attiva)" },
    { "ui.focus_always_visible", "il controllo a fuoco ha sempre un anello distinguibile dalla superficie (1 = attiva)" },
};
#define GMB_OPT_CORE_N ((int)(sizeof g_opt_core / sizeof g_opt_core[0]))

static GmbOpt* gmb_opt_find(const char* n) {
    if (!n) return NULL;
    for (int i = 0; i < g_nopts; i++) if (!strcmp(n, g_opts[i].name)) return &g_opts[i];
    return NULL;
}

/* Spinge la radice dei pesi nel risolutore dei path (`gmb_paths_set_models_root`). Il registro e'
 * l'unico proprietario del valore; `gmb_paths.c` lo riceve e non lo cerca (evita il ciclo
 * opts<->paths: gmb_opts.c usa gmb_paths_app_settings). Chiamata dopo la gerarchia dei settings
 * e a ogni `AI SET OPTION`. */
static void sync_models_root(void) {
    GmbOpt* o = gmb_opt_find("path.models_root");
    gmb_paths_set_models_root((o && o->set) ? o->val : "");
}

static void ensure_init(void) {
    if (g_init) return;
    g_init = 1;
    for (int i = 0; i < GMB_OPT_CORE_N; i++) {
        if (g_nopts >= GMB_OPT_MAX) break;
        GmbOpt* o = &g_opts[g_nopts++];
        snprintf(o->name, sizeof o->name, "%s", g_opt_core[i].name);
        snprintf(o->desc, sizeof o->desc, "%s", g_opt_core[i].desc);
        o->val[0] = '\0'; o->set = 0; o->on_set = NULL;
    }
    gmb_opts_load_hierarchy();   /* cache dai settings: globali (exe) → app (override) */
    sync_models_root();
}

int gmb_opt_register(const char* name, const char* desc, const char* def, void (*on_set)(const char*)) {
    ensure_init();
    if (!name || gmb_opt_find(name) || g_nopts >= GMB_OPT_MAX) return -1;
    GmbOpt* o = &g_opts[g_nopts++];
    snprintf(o->name, sizeof o->name, "%s", name);
    snprintf(o->desc, sizeof o->desc, "%s", desc ? desc : "");
    snprintf(o->val,  sizeof o->val,  "%s", def  ? def  : "");
    o->on_set = on_set;
    o->set    = (def && def[0]) ? 1 : 0;
    return 0;
}

int gmb_opt_attach(const char* name, void (*on_set)(const char*)) {
    ensure_init();
    GmbOpt* o = gmb_opt_find(name);
    if (!o) return -1;
    o->on_set = on_set;
    return 0;
}

int gmb_opt_set(const char* name, const char* value) {
    ensure_init();
    if (!name || !value) return -1;
    GmbOpt* o = gmb_opt_find(name);
    if (!o) {                                   /* registro avanzato: qualunque nome */
        if (g_nopts >= GMB_OPT_MAX) return -1;
        o = &g_opts[g_nopts++];
        snprintf(o->name, sizeof o->name, "%s", name);
        o->desc[0] = '\0'; o->val[0] = '\0'; o->set = 0; o->on_set = NULL;
    }
    snprintf(o->val, sizeof o->val, "%s", value);
    o->set = 1;
    if (o->on_set) o->on_set(o->val);
    if (!strcmp(o->name, "path.models_root")) gmb_paths_set_models_root(o->val);
    return 0;
}

int gmb_opt_get(const char* name, char* out, int cap) {
    ensure_init();
    GmbOpt* o = gmb_opt_find(name);
    if (!o || !out) return -1;
    snprintf(out, (size_t)cap, "%s", o->val);
    return 0;
}

/* Opzione `moe_swap_dir`: directory del modello per lo streaming degli esperti MoE.
 * Legge il REGISTRO (non l'ambiente): la usano il runtime — `gmb_moestream_stmt_load` quando
 * `AI MODEL LOAD` non riceve un percorso — e il motore dei modelli, che riceve cosi' il valore
 * impostato con `AI SET OPTION` o dalla sezione `engine` dei settings. Vuoto = streaming spento. */
int gmb_opt_moe_swap_dir(char* out, int cap) {
    if (!out || cap <= 0) return -1;
    ensure_init();
    GmbOpt* o = gmb_opt_find("moe_swap_dir");
    snprintf(out, (size_t)cap, "%s", (o && o->set) ? o->val : "");
    return 0;
}

/* Opzione `path.models_root`: radice dei pesi. Vuota = il default `~/ai/Models`, che il
 * risolutore dei path costruisce da HOME (non e' un parametro d'ambiente: e' la cartella utente). */
int gmb_opt_models_root(char* out, int cap) {
    if (!out || cap <= 0) return -1;
    ensure_init();
    GmbOpt* o = gmb_opt_find("path.models_root");
    snprintf(out, (size_t)cap, "%s", (o && o->set) ? o->val : "");
    return 0;
}

int gmb_opt_count(void) { ensure_init(); return g_nopts; }

/* Testo delle voci DICHIARATE del registro: una riga per voce, `nome | descrizione | = valore`.
 * Buffer statico interno e formattazione UNICA: la usano entrambe le gambe C (VM/C e
 * C99Native) per il comando BASIC `AI LIST OPTIONS`, cosi' il testo non puo' divergere.
 * Si elencano SOLO le voci del core (= quelle dichiarate in `g_opt_core[]`, con descrizione);
 * le voci registrate a runtime dagli host non hanno descrizione e renderebbero l'output
 * dipendente dall'engine caricato. */
const char* gmb_opt_list_text(void) {
    ensure_init();
    static char buf[8192];
    int o = 0;
    buf[0] = '\0';
    for (int i = 0; i < GMB_OPT_CORE_N && i < g_nopts; i++) {
        /* Righe separate da '\n' ma SENZA newline finale: chi stampa aggiunge il proprio
         * a-capo (gmb_print_newline / PRINT_LINE), altrimenti resterebbe una riga vuota. */
        if (i) { o += snprintf(buf + o, sizeof buf - (size_t)o, "\n"); }
        /* SOLO registro (niente ricaduta sull'ambiente): il comando elenca le OPZIONI, quindi
         * mostra cio' che e' stato impostato (`AI SET OPTION` o sezione `engine` dei settings),
         * non i valori che un harness esporta nel processo. Le gambe leggono lo stesso registro. */
        const char* cur = (g_opts[i].set && g_opts[i].val[0]) ? g_opts[i].val : "(vuoto)";
        o += snprintf(buf + o, sizeof buf - (size_t)o, "%s | %s | = %s",
                      g_opts[i].name, g_opts[i].desc, cur);
        if (o >= (int)sizeof buf) { buf[sizeof buf - 1] = '\0'; break; }
    }
    return buf;
}

int gmb_opt_at(int i, const char** name, const char** desc, char* val, int cap) {
    ensure_init();
    if (i < 0 || i >= g_nopts) return -1;
    if (name) *name = g_opts[i].name;
    if (desc) *desc = g_opts[i].desc;
    if (val)  snprintf(val, (size_t)cap, "%s", g_opts[i].val);
    return 0;
}

/* Variante comoda per l'emissione C: valore come stringa heap ("" se ignoto). */
char* gmb_opt_get_str(const char* name) {
    char buf[1024];
    if (gmb_opt_get(name, buf, sizeof buf) != 0) buf[0] = '\0';
    size_t n = strlen(buf);
    char* p = (char*)malloc(n + 1);
    if (p) memcpy(p, buf, n + 1);
    return p;
}

/* PONTE DI TRANSIZIONE (parità LLMEnv `llm_ai_mlx_opt_env`): i siti di lettura dei
 * parametri di funzionamento passano da qui. Ordine: registro (se impostato) →
 * `getenv` (fallback). Quando tutte le voci sono impostate via `AI SET OPTION`,
 * l'env non e' piu' il meccanismo. I debug/dump restano `getenv` diretto. */
const char* gmb_opt_env(const char* name) {
    ensure_init();
    if (!name) return NULL;
    GmbOpt* o = gmb_opt_find(name);
    if (o && o->set) return o->val;
    return getenv(name);
}

/* ── SETTINGS condivisi (§ consolidamento A, 2026-09-29) ─────────────────────────────────────
 * Le opzioni motore vivono nella sezione `"engine": { … }` degli STESSI file di settings
 * dell'app, con la stessa gerarchia di `SettingsManager.cs`:
 *   system.settings.json (dir ESeguibile) = default globali
 *   app.settings.json    (dir applicazione) = override, HA PRECEDENZA
 * Letti indipendentemente dai mondi C e C# (nessun push). `gmb_opt_set` è in-memory;
 * `gmb_opt_set_persist` scrive l'override nel livello APP. */

#include <ctype.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

static void exe_dir(char* out, size_t cap) {
    out[0] = '.'; out[1] = '\0';
#ifdef __APPLE__
    uint32_t sz = (uint32_t)cap;
    if (_NSGetExecutablePath(out, &sz) != 0) return;
    char* s = strrchr(out, '/');
    if (s) *s = '\0';                       /* dalla dir del binario */
    /* allinea a FileSystemUtils.CoreAppPath(): se il binario sta sotto .../bin/...,
     * risale di 3 livelli (es. Executor/bin/Debug/net10.0 → Executor). */
    if (strstr(out, "/bin/")) {
        for (int i = 0; i < 3; i++) {
            char* p = strrchr(out, '/');
            if (!p) break;
            *p = '\0';
        }
    }
#endif
}

/* Carica la sezione "engine" (flat) da un JSON; sovrascrive la cache. */
static int load_engine_section(const char* path) {
    FILE* f = fopen(path, "r");
    if (!f) return -1;
    static char buf[131072];
    size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = '\0';
    const char* p = strstr(buf, "\"engine\"");
    if (!p) return 0;
    p = strchr(p, '{');
    if (!p) return 0;
    p++;
    const char* end = strchr(p, '}');
    while (p && *p && (!end || p < end)) {
        const char* ks = strchr(p, '"');           if (!ks || (end && ks > end)) break;
        const char* ke = strchr(ks + 1, '"');      if (!ke) break;
        const char* c  = strchr(ke, ':');          if (!c)  break;
        char k[64], v[1024];
        size_t kl = (size_t)(ke - ks - 1);
        if (kl >= sizeof k) kl = sizeof k - 1;
        memcpy(k, ks + 1, kl); k[kl] = '\0';
        const char* vs = strchr(c, '"');
        if (vs && (!end || vs < end)) {
            const char* ve = strchr(vs + 1, '"');  if (!ve) break;
            size_t vl = (size_t)(ve - vs - 1);
            if (vl >= sizeof v) vl = sizeof v - 1;
            memcpy(v, vs + 1, vl); v[vl] = '\0';
            p = ve + 1;
        } else {
            const char* ve = c + 1;
            while (*ve && *ve != '}' && *ve != ',' && !isspace((unsigned char)*ve)) ve++;
            size_t vl = (size_t)(ve - (c + 1));
            if (vl >= sizeof v) vl = sizeof v - 1;
            memcpy(v, c + 1, vl); v[vl] = '\0';
            p = ve;
        }
        gmb_opt_set(k, v);
    }
    return 0;
}

/* Compat: carica la sezione engine da un singolo file. */
int gmb_opts_load(const char* path) { ensure_init(); int rc = load_engine_section(path); sync_models_root(); return rc; }

/* Gerarchia a DUE livelli di dir (nessun ~/.gmbasic):
 *   1. dir COMPILATORE: system.settings.json (default globali)
 *   2. dir APP:         system.settings.json (copia locale, se presente, sostituisce 1)
 *   3. dir APP:         app.settings.json    (override applicazione, in cima) */
void gmb_opts_load_hierarchy(void) {
    ensure_init();
    char exe[1024], p[1200];
    exe_dir(exe, sizeof exe);
    snprintf(p, sizeof p, "%s/system.settings.json", exe);
    load_engine_section(p);                          /* 1. globali (dir compilatore) */
    load_engine_section("system.settings.json");     /* 2. copia locale (dir app) */
    {
        /* 3. override app: nella CWD, altrimenti ACCANTO ALL'ESEGUIBILE (compilato distribuito) */
        char ap[2600];
        load_engine_section(gmb_paths_app_settings(ap, sizeof ap) ? ap : "app.settings.json");
    }
}

/* Salva la sezione engine in app.settings.json, preservando il resto (splice). */
int gmb_opts_save(const char* path) {
    ensure_init();
    const char* file = path ? path : "app.settings.json";
    static char buf[131072]; buf[0] = '\0';
    FILE* f = fopen(file, "r");
    if (f) { size_t n = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[n] = '\0'; }

    char eng[16384]; int e = 0; int written = 0;
    e += snprintf(eng + e, sizeof eng - e, "{");
    for (int i = 0; i < g_nopts; i++) {
        /* NON materializzare le voci non impostate o vuote: un "" esplicito nel file le
         * renderebbe "impostate" al ricaricamento, e per i nomi di origine env questo
         * cambia il comportamento (per GMB_TUI_SCRIPT "" != NULL = modo CI sempre attivo). */
        if (!g_opts[i].set || !g_opts[i].val[0]) continue;
        e += snprintf(eng + e, sizeof eng - e, "%s\"%s\": \"%s\"",
                      (written++ ? ", " : ""), g_opts[i].name, g_opts[i].val);
    }
    e += snprintf(eng + e, sizeof eng - e, "}");

    static char out[147456]; size_t o = 0;
    char* pe = strstr(buf, "\"engine\"");
    if (pe) {
        char* ob = strchr(pe, '{');
        char* oe = ob ? strchr(ob, '}') : NULL;
        if (!ob || !oe) { snprintf(out, sizeof out, "%s", buf); o = strlen(out); }
        else {
            size_t pre = (size_t)(ob - buf);
            memcpy(out, buf, pre); o = pre;
            memcpy(out + o, eng, strlen(eng)); o += strlen(eng);
            snprintf(out + o, sizeof out - o, "%s", oe + 1); o += strlen(oe + 1);
        }
    } else if (buf[0]) {
        char* cl = strrchr(buf, '}');
        if (!cl) { snprintf(out, sizeof out, "%s", buf); o = strlen(out); }
        else {
            size_t pre = (size_t)(cl - buf);
            memcpy(out, buf, pre); o = pre;
            int has = (pre > 0 && buf[pre - 1] != '{' && buf[pre - 1] != '{') ? 1 : 0;
            o += (size_t)snprintf(out + o, sizeof out - o, "%s\"engine\": %s\n", has ? ", " : "", eng);
            snprintf(out + o, sizeof out - o, "%s", cl); o = strlen(out);
        }
    } else {
        snprintf(out, sizeof out, "{\n  \"engine\": %s\n}\n", eng);
    }
    f = fopen(file, "w");
    if (!f) return -1;
    fwrite(out, 1, strlen(out), f);
    fclose(f);
    return 0;
}

int gmb_opt_set_persist(const char* name, const char* value) {
    int rc = gmb_opt_set(name, value);
    if (rc == 0) gmb_opts_save(NULL);
    return rc;
}

/* Ricerca indipendente dei settings `engine` con la gerarchia del lato managed
 * (CommonLib.GmbEnv.TrySettings): base/app.settings.json (vince), app.settings.json,
 * system.settings.json, base/system.settings.json. Il sentinella distingue "chiave
 * assente" da un valore vuoto, perché gmb_ini_read_value ritorna il default in entrambi
 * i casi di file mancante/valore vuoto JSON. */
#if !defined(GMB_OPTS_MINIMAL)
static void opt_join_base(char* out, size_t cap, const char* base, const char* file)
{
    if (!base || !*base) { snprintf(out, cap, "%s", file); return; }
    size_t n = strlen(base);
    if (base[n - 1] == '/' || base[n - 1] == '\\') snprintf(out, cap, "%s%s", base, file);
    else snprintf(out, cap, "%s/%s", base, file);
}

/* Il resolver dei settings richiede gmb_ini_read_value (gmb_file.c + gmb_dict.c).
 * I tool autonomi (gmbnative/gmbchunk) usano solo il registro+env e compilano con
 * GMB_OPTS_MINIMAL per restare senza dipendenze dal runtime completo. */
int gmb_opt_settings_lookup(const char* name, const char* base_dir, char* out, int cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!name || !*name || !out || cap <= 0) return 0;
    static const char kNoKey[] = "\x01__GMB_NO_KEY__\x01";
    char paths[4][4096];
    opt_join_base(paths[0], sizeof paths[0], base_dir, "app.settings.json");
    snprintf(paths[1], sizeof paths[1], "%s", "app.settings.json");
    snprintf(paths[2], sizeof paths[2], "%s", "system.settings.json");
    opt_join_base(paths[3], sizeof paths[3], base_dir, "system.settings.json");
    for (int i = 0; i < 4; i++)
    {
        char* v = gmb_ini_read_value(paths[i], "engine", name, kNoKey);
        if (!v) continue;
        int found = strcmp(v, kNoKey) != 0;
        if (found) snprintf(out, (size_t)cap, "%s", v);
        free(v);
        if (found) return 1;
    }
    return 0;
}

int gmb_opt_resolve(const char* name, const char* base_dir, char* out, int cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!name || !out || cap <= 0) return 0;
    const char* v = gmb_opt_env(name);
    if (v) { snprintf(out, (size_t)cap, "%s", v); return 1; }
    if (gmb_opt_settings_lookup(name, base_dir, out, cap)) return 1;
    const char* env = getenv(name);
    if (env) { snprintf(out, (size_t)cap, "%s", env); return 1; }
    return 0;
}

int gmb_opt_resolve_after_env(const char* name, const char* base_dir, char* out, int cap)
{
    if (out && cap > 0) out[0] = '\0';
    if (!name || !out || cap <= 0) return 0;
    if (gmb_opt_settings_lookup(name, base_dir, out, cap)) return 1;
    const char* env = getenv(name);
    if (env) { snprintf(out, (size_t)cap, "%s", env); return 1; }
    return 0;
}
#endif /* !GMB_OPTS_MINIMAL */
