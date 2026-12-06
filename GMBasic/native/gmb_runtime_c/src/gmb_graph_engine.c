/* FILE: native/gmb_runtime_c/src/gmb_graph_engine.c
 * Motore del GRAFO dei cervelli (BRAINS), lato costruzione/interrogazione: scansione di un
 * vault .md/.markdown, export JSON (parità GraphStore.Build/GraphExporter), caricamento di un
 * grafo esportato e QueryMulti multi-brain. Le operazioni single-brain (BYTAG/BYFOLDER/
 * NEIGHBORS/PATH/ADJACENCY/STATS/DOT/ISVALID) stanno in `gmb_graph_export.c`.
 *
 * PERCHÉ UN FILE A SÉ (F8b del piano wasm). Questo codice viveva dentro `gmb_secondbrain.c`,
 * che dipende da SQLite per note/link/vault. Il motore del grafo NON tocca il database: legge
 * e scrive JSON su file. Separarlo è ciò che permette a wasm32-wasi di avere GRAPH/BRAINS
 * (la gamba era esclusa solo per via del file contenitore) e tiene una sola implementazione
 * condivisa da VM/C e C99Native (§0bis). Le funzioni SQLite restano in `gmb_secondbrain.c`;
 * i simboli scambiati fra i TU sono in `gmb_secondbrain_internal.h`.
 */
#include "gmb_runtime.h"
#include "gmb_graph.h"
#include "gmb_brains.h"   /* gmb_brain_lookup: risoluzione unica dei cervelli */
#include "gmb_secondbrain_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <dirent.h>

/* Export JSON del grafo di un cervello (parità BrainRegistry.GraphJsonPath C#). Stesso ordine
 * del RAG: risoluzione (vendor → exe → brainsDir → cache <nome>/<versione>), poi la cartella di
 * BUILD configurata (`paths.graphsDir`, default ~/.gmbasic/graphs). 1 se esiste.
 *
 * PERCHÉ ESISTE: prima `sb_graph_path` cercava solo `<brainsDir piatto>/<nome>/graphs/` e
 * `<graphsDir>/<nome>.json` → un cervello INSTALLATO nella cache versionata non era
 * interrogabile come grafo dalle gambe C (stesso buco già corretto per il RAG).
 * VIVE QUI e non in gmb_brain.c: è l'unico ingresso del motore grafo e `gmb_brain.c` include
 * <sqlite3.h>, che sul profilo wasm non esiste. */
int gmb_brain_graph_json(const char* name, char* out, size_t cap)
{
    if (out && cap) out[0] = 0;
    if (!name || !*name || !out || !cap) return 0;
    char dir[4096];
    if (gmb_brain_lookup(name, NULL, dir, sizeof dir)) {
        snprintf(out, cap, "%s/graphs/%s.json", dir, name);
        if (access(out, F_OK) == 0) return 1;
        /* cervello con un solo .json dentro graphs/ (nome interno diverso dal nome logico) */
        char gd[4200];
        snprintf(gd, sizeof gd, "%s/graphs", dir);
        DIR* d = opendir(gd);
        if (d) {
            struct dirent* e;
            while ((e = readdir(d)) != NULL) {
                size_t l = strlen(e->d_name);
                if (l > 5 && strcmp(e->d_name + l - 5, ".json") == 0 &&
                    strstr(e->d_name, ".stats.") == NULL && strstr(e->d_name, ".state.") == NULL) {
                    snprintf(out, cap, "%s/%s", gd, e->d_name);
                    closedir(d);
                    return 1;
                }
            }
            closedir(d);
        }
    }
    char gdir[2048];
    gmb_paths_graphs_dir(gdir, sizeof gdir);
    if (gdir[0]) {
        snprintf(out, cap, "%s/%s.json", gdir, name);
        if (access(out, F_OK) == 0) return 1;
    }
    out[0] = 0;
    return 0;
}

/* `strcasestr` è una extension GNU/BSD: wasi-libc non la fornisce (su Windows arriva dal
 * compat). Il motore grafo ne ha un solo uso (ricerca case-insensitive di una query):
 * una versione portabile qui evita di dipendere da una extension della libc. */
static char* sb_strcasestr(const char* hay, const char* needle)
{
    if (!hay || !needle) return NULL;
    if (!*needle) return (char*)hay;
    for (; *hay; hay++) {
        const char* h = hay;
        const char* n = needle;
        while (*h && *n && tolower((unsigned char)*h) == tolower((unsigned char)*n)) { h++; n++; }
        if (!*n) return (char*)hay;
    }
    return NULL;
}

/* ── WikiGraph loader (GRAPH query sui brain): JSON GraphExporter → gmb_graph handle ──
 * Il JSON ha {nodes:[{id,title,frontmatter}], edges:[{from,to,alias}], dangling, folderCounts}.
 * Ritorna l'handle del grafo (nodi=id, edge) o 0. Chi lo usa deve gmb_graph_free. */
/* ── GRAPH BUILD: scansiona un vault (.md/.markdown), estrae titolo + wikilink + tags e
 * scrive <outputDir>/<basename>.json (parità GraphStore.Build + GraphExporter.ToJson). ── */
/* Directory dell'ultimo GRAPH BUILD (parità GraphManager.ActiveDir): le funzioni GRAPH.*
 * vi cercano <name>.json PRIMA delle dir di default. */
static char g_graph_active_dir[2048] = "";
/* ActiveGraph (parità GraphManager.ActiveGraph): il RichGraph costruito dall'ultimo
 * GRAPH BUILD, usato dalle op single-brain (Neighbors/Stats/...).
 * `g_active_graph_*` e `g_active_edges/ne` sono dichiarati in `gmb_secondbrain_internal.h`:
 * le op single-brain vivono in `gmb_graph_export.c` e leggono questo stesso stato. */
int64_t g_active_graph_h = 0;
char g_active_graph_name[256] = "";
/* Edge del RichGraph attivo in ORDINE DI INSERZIONE (parità GraphManager.Build / g.Edges):
 * servono a DOT/MST export (che iterano g.Edges, non il registry gmb_graph_*). */
sb_gedge_t* g_active_edges = NULL;
int g_active_ne = 0;
static void sb_active_edge_add(const char* from, const char* to) {
    g_active_edges = (sb_gedge_t*)realloc(g_active_edges, (size_t)(g_active_ne + 1) * sizeof(sb_gedge_t));
    g_active_edges[g_active_ne].from = strdup(from ? from : "");
    g_active_edges[g_active_ne].to = strdup(to ? to : "");
    g_active_ne++;
}
static void sb_active_edges_clear(void) {
    for (int i = 0; i < g_active_ne; i++) { free(g_active_edges[i].from); free(g_active_edges[i].to); }
    free(g_active_edges); g_active_edges = NULL; g_active_ne = 0;
}
static double sb_date_days(const char* a, const char* b) {
    int ya = 0, ma = 0, da = 0, yb = 0, mb = 0, db = 0;
    if (sscanf(a, "%d-%d-%d", &ya, &ma, &da) != 3) return -1;
    if (sscanf(b, "%d-%d-%d", &yb, &mb, &db) != 3) return -1;
    struct tm ta; memset(&ta, 0, sizeof(ta)); ta.tm_year = ya - 1900; ta.tm_mon = ma - 1; ta.tm_mday = da;
    struct tm tb; memset(&tb, 0, sizeof(tb)); tb.tm_year = yb - 1900; tb.tm_mon = mb - 1; tb.tm_mday = db;
    double d = difftime(mktime(&ta), mktime(&tb)) / 86400.0;
    return d < 0 ? -d : d;
}
typedef struct { char* rel; char* title; char* folder; char** tags; int ntags; char* date; } sb_vnode_t;

static int sb_is_md_file(const char* name) {
    size_t l = strlen(name);
    if (l > 3 && strcasecmp(name + l - 3, ".md") == 0) return 1;
    if (l > 9 && strcasecmp(name + l - 9, ".markdown") == 0) return 1;
    return 0;
}
static char* sb_title_of(const char* rel) {
    const char* base = strrchr(rel, '/'); base = base ? base + 1 : rel;
    size_t bl = strlen(base);
    if (bl > 3 && strcasecmp(base + bl - 3, ".md") == 0) bl -= 3;
    else if (bl > 9 && strcasecmp(base + bl - 9, ".markdown") == 0) bl -= 9;
    char* t = (char*)malloc(bl + 1); memcpy(t, base, bl); t[bl] = 0;
    return t;
}
static void sb_collect_md(const char* root, const char* rel, sb_vnode_t** out, int* n, int* cap) {
    char full[4096];
    if (rel[0]) snprintf(full, sizeof(full), "%s/%s", root, rel);
    else snprintf(full, sizeof(full), "%s", root);
    DIR* d = opendir(full);
    if (!d) return;
    struct dirent* e;
    /* .NET Directory.GetFiles(AllDirectories): PRIMA i file della dir corrente, POI
     * ricorre nelle sottodirectory (ordine readdir) — l'ordine dei nodi/edge deve
     * combaciare col C# per la parità di GRAPH.QUERYMULTI (neighbor order). */
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (!sb_is_md_file(e->d_name)) continue;
        char childRel[4096], childFull[4096];
        if (rel[0]) snprintf(childRel, sizeof(childRel), "%s/%s", rel, e->d_name);
        else snprintf(childRel, sizeof(childRel), "%s", e->d_name);
        snprintf(childFull, sizeof(childFull), "%s/%s", full, e->d_name);
        struct stat st;
        if (stat(childFull, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        if (*n >= *cap) { *cap = (*cap ? *cap * 2 : 64); *out = (sb_vnode_t*)realloc(*out, (size_t)*cap * sizeof(sb_vnode_t)); }
        (*out)[*n].rel = strdup(childRel);
        (*out)[*n].title = sb_title_of(childRel);
        (*out)[*n].tags = NULL; (*out)[*n].ntags = 0; (*out)[*n].date = NULL;
        { const char* sl = strrchr(childRel, '/'); if (sl) { size_t dl = (size_t)(sl - childRel); (*out)[*n].folder = (char*)malloc(dl + 1); memcpy((*out)[*n].folder, childRel, dl); (*out)[*n].folder[dl] = 0; } else (*out)[*n].folder = strdup(""); }
        (*n)++;
    }
    rewinddir(d);
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char childRel[4096], childFull[4096];
        if (rel[0]) snprintf(childRel, sizeof(childRel), "%s/%s", rel, e->d_name);
        else snprintf(childRel, sizeof(childRel), "%s", e->d_name);
        snprintf(childFull, sizeof(childFull), "%s/%s", full, e->d_name);
        struct stat st;
        if (stat(childFull, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        sb_collect_md(root, childRel, out, n, cap);
    }
    closedir(d);
}
static int sb_cmp_vnode(const void* a, const void* b) {
    return strcmp(((const sb_vnode_t*)a)->rel, ((const sb_vnode_t*)b)->rel);
}
static void sb_tags_add(char*** out, int* nout, const char* s, size_t len) {
    while (len > 0 && (s[len-1] == ' ' || s[len-1] == '\t' || s[len-1] == '"' || s[len-1] == '\'')) len--;
    if (len == 0) return;
    char* tag = (char*)malloc(len + 1); memcpy(tag, s, len); tag[len] = 0;
    *out = (char**)realloc(*out, (size_t)(*nout + 1) * sizeof(char*));
    (*out)[(*nout)++] = tag;
}
static void sb_parse_tags(const char* text, char*** out, int* nout) {
    *out = NULL; *nout = 0;
    if (strncmp(text, "---", 3) != 0) return;
    const char* p = strchr(text, '\n'); if (!p) return;
    const char* fmStart = p + 1;
    const char* fmEnd = strstr(fmStart, "\n---");
    if (!fmEnd) return;
    const char* t = fmStart;
    while (t < fmEnd) {
        const char* lineEnd = (const char*)memchr(t, '\n', (size_t)(fmEnd - t)); if (!lineEnd) lineEnd = fmEnd;
        if (strncmp(t, "tags:", 5) == 0) {
            const char* v = t + 5;
            while (v < lineEnd && (*v == ' ' || *v == '\t')) v++;
            if (v < lineEnd && *v == '[') {
                v++;
                while (v < lineEnd && *v != ']') {
                    while (v < lineEnd && (*v == ' ' || *v == ',' || *v == '"' || *v == '\'')) v++;
                    const char* s = v;
                    while (v < lineEnd && *v != ',' && *v != ']' && *v != '"' && *v != '\'') v++;
                    sb_tags_add(out, nout, s, (size_t)(v - s));
                }
            } else {
                const char* l = lineEnd + 1;
                while (l < fmEnd) {
                    const char* le = (const char*)memchr(l, '\n', (size_t)(fmEnd - l)); if (!le) le = fmEnd;
                    const char* q = l; while (q < le && (*q == ' ' || *q == '\t')) q++;
                    if (q < le && *q == '-') { q++; while (q < le && *q == ' ') q++; sb_tags_add(out, nout, q, (size_t)(le - q)); }
                    else break;
                    l = le + 1;
                }
            }
            return;
        }
        t = lineEnd + 1;
    }
}
static char* sb_parse_date(const char* text) {
    if (strncmp(text, "---", 3) != 0) return NULL;
    const char* p = strchr(text, '\n'); if (!p) return NULL;
    const char* fmStart = p + 1;
    const char* fmEnd = strstr(fmStart, "\n---"); if (!fmEnd) return NULL;
    const char* t = fmStart;
    while (t < fmEnd) {
        const char* lineEnd = (const char*)memchr(t, '\n', (size_t)(fmEnd - t)); if (!lineEnd) lineEnd = fmEnd;
        if (strncmp(t, "date:", 5) == 0) {
            const char* v = t + 5; while (v < lineEnd && (*v == ' ' || *v == '\t')) v++;
            size_t l = (size_t)(lineEnd - v); while (l > 0 && (v[l-1] == ' ' || v[l-1] == '\t' || v[l-1] == '\r')) l--;
            char* d = (char*)malloc(l + 1); memcpy(d, v, l); d[l] = 0; return d;
        }
        t = lineEnd + 1;
    }
    return NULL;
}
static int sb_resolve_link(const char* target, sb_vnode_t* nodes, int nn) {
    char norm[4096]; size_t o = 0;
    for (const char* p = target; *p && o + 1 < sizeof(norm); p++) norm[o++] = (*p == '\\') ? '/' : *p;
    norm[o] = 0;
    for (int i = 0; i < nn; i++) if (strcmp(nodes[i].rel, norm) == 0) return i;
    size_t nl = strlen(norm);
    if (!(nl > 3 && strcasecmp(norm + nl - 3, ".md") == 0)) {
        char wm[4096]; snprintf(wm, sizeof(wm), "%s.md", norm);
        for (int i = 0; i < nn; i++) if (strcmp(nodes[i].rel, wm) == 0) return i;
    }
    const char* b = strrchr(norm, '/'); b = b ? b + 1 : norm;
    char bb[512]; snprintf(bb, sizeof(bb), "%s", b);
    size_t bl = strlen(bb);
    if (bl > 3 && strcasecmp(bb + bl - 3, ".md") == 0) bb[bl - 3] = 0;
    for (int i = 0; i < nn; i++) {
        const char* cb = strrchr(nodes[i].rel, '/'); cb = cb ? cb + 1 : nodes[i].rel;
        char cbb[512]; snprintf(cbb, sizeof(cbb), "%s", cb);
        size_t cl = strlen(cbb);
        if (cl > 3 && strcasecmp(cbb + cl - 3, ".md") == 0) cbb[cl - 3] = 0;
        if (strcasecmp(cbb, bb) == 0) return i;
    }
    return -1;
}

/* ── Registro di SESSIONE del build (nome → wikiDir, outDir) ─────────────────────────────────
 * PERCHÉ ESISTE: i comandi (`BRAINS BUILD`) girano nell'immagine dell'ESEGUIBILE, le funzioni
 * `BRAINS.*` sono FFI e girano nella dylib `libgmb_bsp`: DUE immagini, quindi due copie degli
 * statici e `g_graph_active_dir` (in RAM) NON è visibile alla dylib. Il grafo costruito in
 * `<work>/<nome>.json` non era raggiungibile dalle funzioni (caso reale: minitest
 * graph/functions.bas e sample graph/GraphQueryMulti.bas → "brain non disponibile come graph").
 * Il registro è un file PER-PID nella tmp del sistema: stesso processo = stesso file (le due
 * immagini lo condividono), processi diversi = file diversi (nessuna collisione fra MiniTest
 * paralleli). È l'unico ponte fra le immagini; il resto dello stato resta in RAM.
 * Formato: una riga `nome<TAB>wikiDir<TAB>outDir\n` per build; in lettura vince l'ULTIMA. Il
 * `wikiDir` serve alle funzioni per RICOSTRUIRE il grafo arricchito nell'immagine della dylib
 * (il solo `<outDir>/<nome>.json` è l'export LINK-only, che NON è il grafo arricchito che le
 * EXPECT dei MiniTest richiedono). La scrittura gemella dal lato managed sta in
 * `GraphManager.RecordBuiltGraphDir` (stesso file, stesso PID). */
static int sb_build_state_path(char* out, size_t cap)
{
    char tmp[1024];
    gmb_paths_temp_dir(tmp, sizeof tmp);
    if (!tmp[0]) return 0;
    size_t l = strlen(tmp);
    while (l > 1 && (tmp[l - 1] == '/' || tmp[l - 1] == '\\')) tmp[--l] = 0;
    snprintf(out, cap, "%s/gmbasic-graph-%ld.map", tmp, (long)getpid());
    return 1;
}

static void sb_build_state_record(const char* name, const char* wiki, const char* outdir)
{
    if (!name || !*name || !outdir || !*outdir) return;
    if (strchr(name, '\t') || strchr(name, '\n') || strchr(name, '\r')) return;
    if (strchr(outdir, '\t') || strchr(outdir, '\n') || strchr(outdir, '\r')) return;
    if (wiki && (strchr(wiki, '\t') || strchr(wiki, '\n') || strchr(wiki, '\r'))) return;
    char path[1200];
    if (!sb_build_state_path(path, sizeof path)) return;
    /* riscrive il file senza la voce precedente, poi accoda la nuova (l'ultima vince). */
    char* keep = NULL;
    FILE* r = fopen(path, "rb");
    if (r) {
        fseek(r, 0, SEEK_END); long sz = ftell(r); fseek(r, 0, SEEK_SET);
        if (sz > 0 && sz < (1 << 18)) {
            keep = (char*)malloc((size_t)sz + 1);
            if (keep) { size_t rd = fread(keep, 1, (size_t)sz, r); keep[rd] = 0; }
        }
        fclose(r);
    }
    FILE* w = fopen(path, "wb");
    if (!w) { free(keep); return; }
    size_t nl = strlen(name);
    if (keep) {
        char* p = keep;
        while (p && *p) {
            char* eol = strchr(p, '\n');
            size_t len = eol ? (size_t)(eol - p) : strlen(p);
            if (!(len > nl && strncmp(p, name, nl) == 0 && p[nl] == '\t')) {
                fwrite(p, 1, len, w);
                fputc('\n', w);
            }
            p = eol ? eol + 1 : NULL;
        }
        free(keep);
    }
    fprintf(w, "%s\t%s\t%s\n", name, wiki ? wiki : "", outdir);
    fclose(w);
}

/* Ritorna 1 se trovata. `wiki`/`out` sono OPZIONALI (NULL = non serve quel campo). */
int sb_build_state_lookup(const char* name, char* wiki, size_t wikicap, char* out, size_t cap)
{
    if (!name || !*name) return 0;
    if (wiki && wikicap) wiki[0] = 0;
    if (out && cap) out[0] = 0;
    char path[1200];
    if (!sb_build_state_path(path, sizeof path)) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    char line[2300];
    size_t nl = strlen(name);
    int found = 0;
    while (fgets(line, sizeof line, f)) {
        size_t ll = strlen(line);
        while (ll > 0 && (line[ll - 1] == '\n' || line[ll - 1] == '\r')) line[--ll] = 0;
        if (ll > nl && strncmp(line, name, nl) == 0 && line[nl] == '\t') {
            char* w = line + nl + 1;
            char* t = strchr(w, '\t');
            if (wiki && wikicap) snprintf(wiki, wikicap, "%.*s", (int)(t ? (size_t)(t - w) : strlen(w)), w);
            if (out && cap) snprintf(out, cap, "%s", t ? t + 1 : "");
            found = 1;
        }
    }
    fclose(f);
    if (!found) { if (wiki && wikicap) wiki[0] = 0; if (out && cap) out[0] = 0; }
    return found;
}

int64_t gmb_graph_build(const char* wikiDir, const char* outputDir) {
    if (!wikiDir || !*wikiDir) return -1;
    struct stat st;
    if (stat(wikiDir, &st) != 0 || !S_ISDIR(st.st_mode)) return -1;
    sb_vnode_t* nodes = NULL; int nn = 0, cap = 0;
    sb_collect_md(wikiDir, "", &nodes, &nn, &cap);
    /* NIENTE qsort: GraphStore.Build usa Directory.GetFiles (ordine di readdir, non
     * ordinato) — l'ordine dei nodi/edge deve combaciare col C# (neighbor order QUERYMULTI). */
    typedef struct { int from, to; char* alias; } sb_vedge_t;
    sb_vedge_t* edges = NULL; int ne = 0, ecap = 0;
    char** blower = (char**)calloc((size_t)(nn ? nn : 1), sizeof(char*));
    for (int i = 0; i < nn; i++) {
        char full[4096];
        snprintf(full, sizeof(full), "%s/%s", wikiDir, nodes[i].rel);
        FILE* f = fopen(full, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
        if (sz < 0) sz = 0; if (sz > (1 << 20) - 1) sz = (1 << 20) - 1;
        char* body = (char*)malloc((size_t)sz + 1);
        size_t rd = fread(body, 1, (size_t)sz, f); body[rd] = 0; fclose(f);
        sb_parse_tags(body, &nodes[i].tags, &nodes[i].ntags);
        nodes[i].date = sb_parse_date(body);
        { size_t bl = strlen(body); char* lw = (char*)malloc(bl + 1); for (size_t k = 0; k < bl; k++) lw[k] = (char)tolower((unsigned char)body[k]); lw[bl] = 0; blower[i] = lw; }
        const char* p = body;
        while ((p = strstr(p, "[[")) != NULL) {
            const char* close = strstr(p + 2, "]]");
            if (!close) break;
            char target[1024]; size_t tl = 0; const char* q = p + 2;
            char alias[512]; size_t al = 0;
            while (q < close && *q != '|' && *q != '#' && tl + 1 < sizeof(target)) target[tl++] = *q++;
            target[tl] = 0;
            if (q < close && *q == '|') { q++; while (q < close && al + 1 < sizeof(alias)) alias[al++] = *q++; alias[al] = 0; }
            int to = sb_resolve_link(target, nodes, nn);
            if (to >= 0 && to != i) {
                if (ne >= ecap) { ecap = ecap ? ecap * 2 : 64; edges = (sb_vedge_t*)realloc(edges, (size_t)ecap * sizeof(sb_vedge_t)); }
                edges[ne].from = i; edges[ne].to = to; edges[ne].alias = al ? strdup(alias) : strdup("");
                ne++;
            }
            p = close + 2;
        }
        free(body);
    }
    /* RichGraph (parità GraphManager.Build): LINK + TAG_SHARE + FOLDER_CHILD +
     * CONTENT_MENTION + TEMPORAL_NEAR → handle attivo per le op single-brain. */
    {
        int64_t gh = gmb_graph_create();
        for (int i = 0; i < nn; i++) gmb_graph_add_node(gh, nodes[i].rel);
        sb_active_edges_clear();
        for (int i = 0; i < ne; i++) { gmb_graph_add_edge(gh, nodes[edges[i].from].rel, nodes[edges[i].to].rel, 1.0); sb_active_edge_add(nodes[edges[i].from].rel, nodes[edges[i].to].rel); }
        for (int i = 0; i < nn; i++) for (int j = i + 1; j < nn; j++) {
            int inter = 0;
            for (int a = 0; a < nodes[i].ntags; a++) { int f = 0; for (int b = 0; b < nodes[j].ntags; b++) if (strcasecmp(nodes[i].tags[a], nodes[j].tags[b]) == 0) { f = 1; break; } if (f) inter++; }
            int uni = nodes[i].ntags + nodes[j].ntags - inter;
            if (uni == 0) continue;
            double jac = (double)inter / uni;
            if (jac >= 0.5) { gmb_graph_add_edge_multi(gh, nodes[i].rel, nodes[j].rel, (double)((long long)(jac * 1000 + 0.5)) / 1000); sb_active_edge_add(nodes[i].rel, nodes[j].rel); }
        }
        for (int i = 0; i < nn; i++) for (int j = i + 1; j < nn; j++) {
            if (!nodes[i].folder[0] || strcmp(nodes[i].folder, nodes[j].folder) != 0) continue;
            int hasLink = 0;
            for (int e = 0; e < ne; e++) if ((edges[e].from == i && edges[e].to == j) || (edges[e].from == j && edges[e].to == i)) { hasLink = 1; break; }
            if (!hasLink) { gmb_graph_add_edge_multi(gh, nodes[i].rel, nodes[j].rel, 0.8); sb_active_edge_add(nodes[i].rel, nodes[j].rel); }
        }
        /* CONTENT_MENTION + TEMPORAL_NEAR: il C# li interleave per nodo a (foreach a in nodes). */
        for (int i = 0; i < nn; i++) {
            for (int j = 0; j < nn; j++) {
                if (i == j || !blower[i]) continue;
                char tl[1024]; size_t x = 0; for (const char* p = nodes[j].title; *p && x < sizeof(tl) - 1; p++) tl[x++] = (char)tolower((unsigned char)*p); tl[x] = 0;
                if (!tl[0] || !strstr(blower[i], tl)) continue;
                int hasLink = 0;
                for (int e = 0; e < ne; e++) if (edges[e].from == i && edges[e].to == j) { hasLink = 1; break; }
                if (!hasLink) { gmb_graph_add_edge_multi(gh, nodes[i].rel, nodes[j].rel, 0.6); sb_active_edge_add(nodes[i].rel, nodes[j].rel); }
            }
            for (int j = 0; j < nn; j++) {
                if (i == j || !nodes[i].date || !nodes[j].date) continue;
                double days = sb_date_days(nodes[i].date, nodes[j].date);
                if (days < 0 || days > 7) continue;
                if (!gmb_graph_has_edge(gh, nodes[i].rel, nodes[j].rel) && !gmb_graph_has_edge(gh, nodes[j].rel, nodes[i].rel)) {
                    double w = (double)((long long)(exp(-days / 7.0) * 1000 + 0.5)) / 1000;
                    gmb_graph_add_edge_multi(gh, nodes[i].rel, nodes[j].rel, w); sb_active_edge_add(nodes[i].rel, nodes[j].rel);
                }
            }
        }
        g_active_graph_h = gh;
        { char nm[1024]; snprintf(nm, sizeof(nm), "%s", wikiDir); size_t l2 = strlen(nm); while (l2 > 0 && nm[l2-1] == '/') nm[--l2] = 0; char* b2 = strrchr(nm, '/'); snprintf(g_active_graph_name, sizeof(g_active_graph_name), "%s", b2 ? b2 + 1 : nm); }
    }
    char name[1024]; snprintf(name, sizeof(name), "%s", wikiDir);
    size_t nl = strlen(name); while (nl > 0 && name[nl-1] == '/') name[--nl] = 0;
    char* base = strrchr(name, '/'); base = base ? base + 1 : name;
    const char* outDir = (outputDir && *outputDir) ? outputDir : ".";
    snprintf(g_graph_active_dir, sizeof(g_graph_active_dir), "%s", outDir);
    char outPath[4096]; snprintf(outPath, sizeof(outPath), "%s/%s.json", outDir, base);
    FILE* wf = fopen(outPath, "wb");
    if (!wf) {
        for (int i = 0; i < nn; i++) { free(nodes[i].rel); free(nodes[i].title); free(nodes[i].folder); free(nodes[i].date); for (int k = 0; k < nodes[i].ntags; k++) free(nodes[i].tags[k]); free(nodes[i].tags); free(blower[i]); }
        free(blower);
        free(nodes); for (int i = 0; i < ne; i++) free(edges[i].alias); free(edges);
        return -1;
    }
    fputs("{\"nodes\":[", wf);
    for (int i = 0; i < nn; i++) {
        char idb[8192], tb[8192]; sb_esc(nodes[i].rel, idb, sizeof(idb)); sb_esc(nodes[i].title, tb, sizeof(tb));
        fprintf(wf, "%s{\"id\":\"%s\",\"title\":\"%s\",\"frontmatter\":{", i ? "," : "", idb, tb);
        if (nodes[i].ntags > 0) {
            fputs("\"tags\":[", wf);
            for (int k = 0; k < nodes[i].ntags; k++) { char tg[1024]; sb_esc(nodes[i].tags[k], tg, sizeof(tg)); fprintf(wf, "%s\"%s\"", k ? "," : "", tg); }
            fputs("]", wf);
        }
        fputs("},\"community\":0,\"degree\":0}", wf);
    }
    fputs("],\"edges\":[", wf);
    for (int i = 0; i < ne; i++) {
        char fb[8192], tb[8192], ab[2048];
        sb_esc(nodes[edges[i].from].rel, fb, sizeof(fb)); sb_esc(nodes[edges[i].to].rel, tb, sizeof(tb)); sb_esc(edges[i].alias, ab, sizeof(ab));
        fprintf(wf, "%s{\"from\":\"%s\",\"to\":\"%s\",\"alias\":\"%s\",\"type\":\"LINK\",\"provenance\":null,\"confidence\":1}", i ? "," : "", fb, tb, ab);
    }
    fputs("],\"dangling\":[],\"folderCounts\":{}}", wf);
    fclose(wf);
    /* il build è avvenuto: registra la voce per le funzioni FFI (altra immagine, stesso PID) */
    sb_build_state_record(base, wikiDir, outDir);
    for (int i = 0; i < nn; i++) { free(nodes[i].rel); free(nodes[i].title); free(nodes[i].folder); free(nodes[i].date); for (int k = 0; k < nodes[i].ntags; k++) free(nodes[i].tags[k]); free(nodes[i].tags); free(blower[i]); }
    free(blower);
    free(nodes);
    for (int i = 0; i < ne; i++) free(edges[i].alias);
    free(edges);
    return nn;
}

int64_t gmb_graph_load_wikijson(const char* js) {
    if (!js || !*js) return 0;
    gmb_val_t root = gmb_json_parse(js);
    if (root.kind != GMB_TYPE_OBJECT || !root.v_ptr) return 0;
    gmb_obj_t* robj = (gmb_obj_t*)root.v_ptr;
    if (!robj->data) return 0;
    gmb_dict_t* rd = (gmb_dict_t*)robj->data;
    int64_t h = gmb_graph_create();
    if (!h) return 0;
    /* nodes: [{id,title,...}] */
    gmb_val_t nodesV = gmb_dict_get(*rd, "nodes");
    if (nodesV.kind == GMB_TYPE_OBJECT && nodesV.v_ptr) {
        gmb_list_t* nodes = (gmb_list_t*)((gmb_obj_t*)nodesV.v_ptr)->data;
        if (nodes) for (size_t i = 0; i < nodes->count; i++) {
            gmb_val_t node = nodes->items[i];
            if (node.kind != GMB_TYPE_OBJECT || !node.v_ptr) continue;
            gmb_dict_t* nd = (gmb_dict_t*)((gmb_obj_t*)node.v_ptr)->data;
            gmb_val_t id = nd ? gmb_dict_get(*nd, "id") : gmb_val_nil();
            if (id.kind == GMB_TYPE_STRING && id.v_string.data) {
                char buf[1024];
                snprintf(buf, sizeof(buf), "%.*s", (int)id.v_string.length, id.v_string.data);
                gmb_graph_add_node(h, buf);
            }
        }
    }
    /* edges: [{from,to,alias}] */
    gmb_val_t edgesV = gmb_dict_get(*rd, "edges");
    if (edgesV.kind == GMB_TYPE_OBJECT && edgesV.v_ptr) {
        gmb_list_t* edges = (gmb_list_t*)((gmb_obj_t*)edgesV.v_ptr)->data;
        if (edges) for (size_t i = 0; i < edges->count; i++) {
            gmb_val_t e = edges->items[i];
            if (e.kind != GMB_TYPE_OBJECT || !e.v_ptr) continue;
            gmb_dict_t* ed = (gmb_dict_t*)((gmb_obj_t*)e.v_ptr)->data;
            gmb_val_t f = ed ? gmb_dict_get(*ed, "from") : gmb_val_nil();
            gmb_val_t t = ed ? gmb_dict_get(*ed, "to") : gmb_val_nil();
            if (f.kind == GMB_TYPE_STRING && t.kind == GMB_TYPE_STRING && f.v_string.data && t.v_string.data) {
                char fb[1024], tb[1024];
                snprintf(fb, sizeof(fb), "%.*s", (int)f.v_string.length, f.v_string.data);
                snprintf(tb, sizeof(tb), "%.*s", (int)t.v_string.length, t.v_string.data);
                gmb_graph_add_edge(h, fb, tb, 1.0);
            }
        }
    }
    return h;
}

/* ── Graph brain query (GRAPH.NEIGHBORS/PATH/PAGERANK/...): carica il WikiGraph JSON del
 * brain, esegue l'algoritmo gmb_graph_*, ritorna JSON. Il path è come BrainRegistry:
 * <brains>/<name>/graphs/<name>.json oppure <graphs>/<name>.json. ── */

/* Costruisce un grafo equivalente a `src` (stessi nodi/archi) ma con PESO 1 per arco —
 * parità con ToCommonGraph del C# (AddEdge(...,1)); la semantica max-flow/Louvain dipende
 * solo dagli archi, non dai pesi del builder. */
int64_t sb_unit_graph(int64_t src) {
    int n = 0; char** ns = gmb_graph_nodes(src, &n);
    int64_t gh = gmb_graph_create();
    if (!gh) { free(ns); return 0; }
    for (int i = 0; i < n; i++) gmb_graph_add_node_consistent(gh, ns[i] ? ns[i] : "");
    int m = 0; gmb_graph_edge_full_t* el = gmb_graph_edge_list(src, &m);
    for (int k = 0; k < m; k++) gmb_graph_add_edge(gh, el[k].from, el[k].to, 1.0);
    free(ns); free(el);
    return gh;
}

void sb_graph_path(const char* name, char* out, size_t cap) {
    /* Una cartella "attiva" scelta da un comando GRAPH ha la precedenza. */
    if (g_graph_active_dir[0]) {
        snprintf(out, cap, "%s/%s.json", g_graph_active_dir, name);
        if (access(out, F_OK) == 0) return;
    }
    /* Stessa informazione vista da un'ALTRA immagine dello stesso processo (dylib FFI): il
     * registro di sessione scritto da BRAINS BUILD (vedi sb_build_state_record). */
    {
        char sdir[2048];
        if (sb_build_state_lookup(name, NULL, 0, sdir, sizeof sdir)) {
            snprintf(out, cap, "%s/%s.json", sdir, name);
            if (access(out, F_OK) == 0) return;
        }
    }
    /* Poi la RISOLUZIONE dei cervelli (vendor → exe → brainsDir → cache <nome>/<versione>) e la
     * cartella di BUILD (paths.graphsDir, default ~/.gmbasic/graphs): una sola implementazione,
     * `gmb_brain_graph_json`, condivisa con il resto del runtime. Prima qui si cercava solo il
     * `<brainsDir>` piatto e un cervello INSTALLATO non era interrogabile come grafo. */
    if (gmb_brain_graph_json(name, out, cap)) return;
    out[0] = '\0';
}

static char* sb_json_str_array(char** arr, int n) {
    size_t cap = 64, len = 0;
    char* out = (char*)malloc(cap);
    if (!out) return NULL;
    out[0] = '\0';
    for (int i = 0; i < n; i++) {
        int need = snprintf(NULL, 0, "%s\"%s\"", len ? "," : "", arr[i] ? arr[i] : "");
        if (len + (size_t)need + 1 > cap) { cap = (len + need + 1) * 2; char* r = realloc(out, cap); if (!r) { free(out); return NULL; } out = r; }
        len += snprintf(out + len, cap - len, "%s\"%s\"", len ? "," : "", arr[i] ? arr[i] : "");
    }
    size_t olen = len + 8;
    char* res = (char*)malloc(olen);
    if (!res) { free(out); return NULL; }
    snprintf(res, olen, "[%s]", out);
    free(out);
    return res;
}


/* GRAPH.QUERYMULTI(query, brains_csv): merge multi-brain (parità IL
 * GraphMultiQuery.QueryMulti — path/title/brains/neighborCount/neighbors). */
char* gmb_graph_query_multi(const char* query, const char* brains_csv)
{
    char* out = (char*)malloc(1 << 20);
    if (!out) return NULL;
    char* csv = strdup(brains_csv ? brains_csv : "");
    char* names[256]; int nbrains = 0;
    if (csv) {
        char* tok = strtok(csv, ",");
        while (tok && nbrains < 256) {
            while (*tok == ' ' || *tok == '\t') tok++;
            char* end = tok + strlen(tok);
            while (end > tok && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
            if (*tok) names[nbrains++] = tok;
            tok = strtok(NULL, ",");
        }
    }
    if (nbrains <= 0) {
        free(csv);
        strcpy(out, "{\"status\":\"InsufficientEvidence\",\"error\":\"nessun brain collegato (AI BRAIN USE)\",\"matches\":[]}");
        return out;
    }
    /* merge nodi/edge da tutti i brain disponibili. */
    sb_gnode_t* mnode = NULL; int mnn = 0;
    char*** mbrains = NULL; int* mnbrains = NULL;
    typedef struct { int from, to; char* alias; char* brain; } sb_medge_t;
    sb_medge_t* medges = NULL; int mne = 0;
    int any = 0;
    for (int i = 0; i < nbrains; i++) {
        char path[2048]; sb_graph_path(names[i], path, sizeof(path));
        /* Stessa guardia del punto unico (`gmb_graph_brain_query`): percorso vuoto = cervello
         * non risolto; su wasm `access("")` ritorna 0 e senza `path[0]` si aprirebbe "". */
        if (path[0] == '\0' || access(path, F_OK) != 0) continue;
        FILE* f = fopen(path, "rb"); if (!f) continue;
        char* js = (char*)malloc(1 << 20); if (!js) { fclose(f); continue; }
        size_t n = fread(js, 1, (1 << 20) - 1, f); js[n] = '\0'; fclose(f);
        sb_gnode_t* nn = NULL; int nnc = 0; char** ef = NULL; char** et = NULL; char** ea = NULL; int ec = 0;
        if (sb_load_meta(js, &nn, &nnc, &ef, &et, &ea, &ec)) {
            any = 1;
            for (int k = 0; k < nnc; k++) {
                int idx = -1;
                for (int m = 0; m < mnn; m++) if (strcmp(mnode[m].id, nn[k].id) == 0) { idx = m; break; }
                if (idx < 0) {
                    mnode = (sb_gnode_t*)realloc(mnode, (size_t)(mnn + 1) * sizeof(sb_gnode_t));
                    mnode[mnn].id = strdup(nn[k].id); mnode[mnn].title = strdup(nn[k].title);
                    mnode[mnn].folder = NULL; mnode[mnn].tags = NULL; mnode[mnn].ntags = 0;
                    mbrains = (char***)realloc(mbrains, (size_t)(mnn + 1) * sizeof(char**)); mbrains[mnn] = NULL;
                    mnbrains = (int*)realloc(mnbrains, (size_t)(mnn + 1) * sizeof(int)); mnbrains[mnn] = 0;
                    idx = mnn++;
                }
                int found = 0; for (int b = 0; b < mnbrains[idx]; b++) if (strcmp(mbrains[idx][b], names[i]) == 0) { found = 1; break; }
                if (!found) { mbrains[idx] = (char**)realloc(mbrains[idx], (size_t)(mnbrains[idx] + 1) * sizeof(char*)); mbrains[idx][mnbrains[idx]++] = strdup(names[i]); }
            }
            for (int e = 0; e < ec; e++) {
                int fi = -1, ti = -1;
                for (int m = 0; m < mnn; m++) { if (strcmp(mnode[m].id, ef[e]) == 0) fi = m; if (strcmp(mnode[m].id, et[e]) == 0) ti = m; }
                if (fi < 0 || ti < 0) continue;
                medges = (sb_medge_t*)realloc(medges, (size_t)(mne + 1) * sizeof(sb_medge_t));
                medges[mne].from = fi; medges[mne].to = ti; medges[mne].alias = strdup(ea[e]); medges[mne].brain = strdup(names[i]);
                mne++;
            }
        }
        sb_meta_free(nn, nnc, ef, et, ea, ec);
        free(js);
    }
    if (!any || mnn == 0) {
        for (int m = 0; m < mnn; m++) { free(mnode[m].id); free(mnode[m].title); for (int b = 0; b < mnbrains[m]; b++) free(mbrains[m][b]); free(mbrains[m]); }
        free(mnode); free(mbrains); free(mnbrains);
        for (int e = 0; e < mne; e++) { free(medges[e].alias); free(medges[e].brain); }
        free(medges); free(csv);
        strcpy(out, "{\"status\":\"InsufficientEvidence\",\"error\":\"nessun brain graph interrogabile\",\"matches\":[]}");
        return out;
    }
    const char* q = query ? query : "";
    int exact = -1;
    for (int m = 0; m < mnn; m++) if (strcasecmp(mnode[m].id, q) == 0) { exact = m; break; }
    char qe[2048]; sb_esc(q, qe, sizeof(qe));
    size_t o = (size_t)snprintf(out, 1 << 20,
        "{\"status\":\"%s\",\"query\":\"%s\",\"brainCount\":%d,\"totalNodes\":%d,\"matches\":[",
        "Success", qe, nbrains, mnn);
    int nmatch = 0;
    for (int m = 0; m < mnn && nmatch < 50; m++) {
        int match = (exact >= 0) ? (m == exact)
                  : (sb_strcasestr(mnode[m].id, q) != NULL || sb_strcasestr(mnode[m].title, q) != NULL);
        if (!match) continue;
        char idb[2048], tb[2048]; sb_esc(mnode[m].id, idb, sizeof(idb)); sb_esc(mnode[m].title, tb, sizeof(tb));
        o += (size_t)snprintf(out + o, (1 << 20) - o, "%s{\"path\":\"%s\",\"title\":\"%s\",\"brains\":[", nmatch ? "," : "", idb, tb);
        for (int b = 0; b < mnbrains[m]; b++) { char bb[512]; sb_esc(mbrains[m][b], bb, sizeof(bb)); o += (size_t)snprintf(out + o, (1 << 20) - o, "%s\"%s\"", b ? "," : "", bb); }
        /* neighbors: edge out/in su questo nodo */
        int nbc = 0;
        size_t nboff = o;
        o += (size_t)snprintf(out + o, (1 << 20) - o, "],\"neighborCount\":");
        size_t cntPos = o;
        o += (size_t)snprintf(out + o, (1 << 20) - o, "0,\"neighbors\":[");
        int firstNb = 1;
        for (int e = 0; e < mne; e++) {
            if (medges[e].from != m && medges[e].to != m) continue;
            char ab[2048], ob[2048], brb[512], aj[2100];
            sb_esc(medges[e].alias, ab, sizeof(ab)); sb_esc(medges[e].brain, brb, sizeof(brb));
            if (medges[e].alias[0]) snprintf(aj, sizeof(aj), "\"%s\"", ab); else snprintf(aj, sizeof(aj), "null");
            if (medges[e].from == m) {
                sb_esc(mnode[medges[e].to].id, ob, sizeof(ob));
                o += (size_t)snprintf(out + o, (1 << 20) - o, "%s{\"to\":\"%s\",\"alias\":%s,\"direction\":\"out\",\"brain\":\"%s\"}", firstNb ? "" : ",", ob, aj, brb);
            } else {
                sb_esc(mnode[medges[e].from].id, ob, sizeof(ob));
                o += (size_t)snprintf(out + o, (1 << 20) - o, "%s{\"from\":\"%s\",\"alias\":%s,\"direction\":\"in\",\"brain\":\"%s\"}", firstNb ? "" : ",", ob, aj, brb);
            }
            firstNb = 0; nbc++;
            if (nbc >= 20) break;
        }
        o += (size_t)snprintf(out + o, (1 << 20) - o, "]}");
        /* patch neighborCount (cifre) */
        char cntb[16]; int cl = snprintf(cntb, sizeof(cntb), "%d", nbc);
        if (cl > 1) {
            memmove(out + cntPos + cl, out + cntPos + 1, o - (cntPos + 1));
            memcpy(out + cntPos, cntb, (size_t)cl);
            o += (size_t)(cl - 1);
        } else out[cntPos] = cntb[0];
        (void)nboff;
        nmatch++;
        if (exact >= 0) break;
    }
    snprintf(out + o, (1 << 20) - o, "]}");
    for (int m = 0; m < mnn; m++) { free(mnode[m].id); free(mnode[m].title); for (int b = 0; b < mnbrains[m]; b++) free(mbrains[m][b]); free(mbrains[m]); }
    free(mnode); free(mbrains); free(mnbrains);
    for (int e = 0; e < mne; e++) { free(medges[e].alias); free(medges[e].brain); }
    free(medges); free(csv);
    return out;
}

/* ── Export estesi GRAPH.* (DOT/SUBGRAPH/BYTAG/BYFOLDER/MST): i metadati dei nodi
 * (title/tags/folder) NON sono nel registry gmb_graph_* → si ri-legge il JSON del brain
 * (gmb_json_parse), parità GraphExporter.cs / GraphMultiQuery.MinimumSpanningTree. ── */

