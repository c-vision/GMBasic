/* FILE: native/gmb_runtime_c/src/gmb_graph_export.c
 * Motore del GRAFO dei cervelli (BRAINS), lato operazioni single-brain: BYTAG, BYFOLDER,
 * NEIGHBORS, PATH (BFS), ADJACENCY, STATS, DOT, ISVALID (parità GraphMultiQuery/GraphExporter
 * C#). Qui vivono anche `gmb_graph_active_name`, `gmb_graph_rdd_set` e la porta
 * `gmb_graph_brain_query` usata dagli adattatori FFI.
 *
 * PERCHÉ UN FILE A SÉ (F8b del piano wasm). Vedi `gmb_graph_engine.c`: il motore grafo è
 * stato separato da `gmb_secondbrain.c` (SQLite) per portarlo su wasm32-wasi; la dimensione
 * ha poi richiesto due TU (regola §0quater, 1200 righe). Nessuna dipendenza dal database:
 * solo file JSON e il registry `gmb_graph_*`.
 */
#include "gmb_runtime.h"
#include "gmb_graph.h"
#include "gmb_secondbrain_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>

static char* sb_dup_valstr(gmb_val_t v) {
    if (v.kind == GMB_TYPE_STRING && v.v_string.data) {
        char* s = (char*)malloc((size_t)v.v_string.length + 1);
        if (s) { memcpy(s, v.v_string.data, (size_t)v.v_string.length); s[v.v_string.length] = 0; }
        return s;
    }
    return strdup("");
}
static void sb_ident_sanitize(const char* in, char* out, size_t cap) {
    size_t o = 0;
    for (const char* p = in; p && *p && o + 1 < cap; p++) {
        char ch = *p;
        out[o++] = ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9')) ? ch : '_';
    }
    out[o] = 0;
}
void sb_esc(const char* in, char* out, size_t cap) {
    size_t o = 0;
    for (const char* p = in; p && *p && o + 2 < cap; p++) {
        char ch = *p;
        if (ch == '"' || ch == '\\') { out[o++] = '\\'; out[o++] = ch; }
        else if (ch == '\n') { out[o++] = '\\'; out[o++] = 'n'; }
        else if (ch == '\t') { out[o++] = '\\'; out[o++] = 't'; }
        else out[o++] = ch;
    }
    out[o] = 0;
}

/* Carica nodi (id/title/folder/tags) ed edge (from/to/alias) dal JSON del brain.
 * Ritorna 1 se ok (anche vuoto), 0 se JSON non valido. Il chiamante libera con
 * sb_meta_free. */
int sb_load_meta(const char* js, sb_gnode_t** out_n, int* out_nc,
                        char*** out_f, char*** out_t, char*** out_a, int* out_ec) {
    *out_n = NULL; *out_nc = 0; *out_f = NULL; *out_t = NULL; *out_a = NULL; *out_ec = 0;
    gmb_val_t root = gmb_json_parse(js);
    if (root.kind != GMB_TYPE_OBJECT || !root.v_ptr) return 0;
    gmb_dict_t* rd = (gmb_dict_t*)((gmb_obj_t*)root.v_ptr)->data;
    if (!rd) return 0;
    gmb_val_t nodesV = gmb_dict_get(*rd, "nodes");
    if (nodesV.kind == GMB_TYPE_OBJECT && nodesV.v_ptr) {
        gmb_list_t* nodes = (gmb_list_t*)((gmb_obj_t*)nodesV.v_ptr)->data;
        if (nodes && nodes->count > 0) {
            sb_gnode_t* arr = (sb_gnode_t*)calloc(nodes->count, sizeof(sb_gnode_t));
            int cnt = 0;
            for (size_t i = 0; arr && i < nodes->count; i++) {
                gmb_val_t node = nodes->items[i];
                if (node.kind != GMB_TYPE_OBJECT || !node.v_ptr) continue;
                gmb_dict_t* nd = (gmb_dict_t*)((gmb_obj_t*)node.v_ptr)->data;
                if (!nd) continue;
                arr[cnt].id = sb_dup_valstr(gmb_dict_get(*nd, "id"));
                arr[cnt].title = sb_dup_valstr(gmb_dict_get(*nd, "title"));
                char* slash = strrchr(arr[cnt].id, '/');
                if (slash) { size_t dl = (size_t)(slash - arr[cnt].id); arr[cnt].folder = (char*)malloc(dl + 1); if (arr[cnt].folder) { memcpy(arr[cnt].folder, arr[cnt].id, dl); arr[cnt].folder[dl] = 0; } }
                else arr[cnt].folder = strdup("");
                gmb_val_t fm = gmb_dict_get(*nd, "frontmatter");
                if (fm.kind == GMB_TYPE_OBJECT && fm.v_ptr) {
                    gmb_dict_t* fd = (gmb_dict_t*)((gmb_obj_t*)fm.v_ptr)->data;
                    gmb_val_t tg = fd ? gmb_dict_get(*fd, "tags") : gmb_val_nil();
                    if (tg.kind == GMB_TYPE_OBJECT && tg.v_ptr) {
                        gmb_list_t* tl = (gmb_list_t*)((gmb_obj_t*)tg.v_ptr)->data;
                        if (tl && tl->count > 0) {
                            arr[cnt].tags = (char**)calloc(tl->count, sizeof(char*));
                            for (size_t k = 0; arr[cnt].tags && k < tl->count; k++)
                                arr[cnt].tags[arr[cnt].ntags++] = sb_dup_valstr(tl->items[k]);
                        }
                    }
                }
                cnt++;
            }
            *out_n = arr; *out_nc = cnt;
        }
    }
    gmb_val_t edgesV = gmb_dict_get(*rd, "edges");
    if (edgesV.kind == GMB_TYPE_OBJECT && edgesV.v_ptr) {
        gmb_list_t* edges = (gmb_list_t*)((gmb_obj_t*)edgesV.v_ptr)->data;
        if (edges && edges->count > 0) {
            char** ef = (char**)calloc(edges->count, sizeof(char*));
            char** et = (char**)calloc(edges->count, sizeof(char*));
            char** ea = (char**)calloc(edges->count, sizeof(char*));
            int cnt = 0;
            for (size_t i = 0; ef && et && ea && i < edges->count; i++) {
                gmb_val_t e = edges->items[i];
                if (e.kind != GMB_TYPE_OBJECT || !e.v_ptr) continue;
                gmb_dict_t* ed = (gmb_dict_t*)((gmb_obj_t*)e.v_ptr)->data;
                if (!ed) continue;
                ef[cnt] = sb_dup_valstr(gmb_dict_get(*ed, "from"));
                et[cnt] = sb_dup_valstr(gmb_dict_get(*ed, "to"));
                ea[cnt] = sb_dup_valstr(gmb_dict_get(*ed, "alias"));
                cnt++;
            }
            *out_f = ef; *out_t = et; *out_a = ea; *out_ec = cnt;
        }
    }
    return 1;
}
void sb_meta_free(sb_gnode_t* n, int nc, char** ef, char** et, char** ea, int ec) {
    for (int i = 0; i < nc; i++) {
        free(n[i].id); free(n[i].title); free(n[i].folder);
        for (int j = 0; j < n[i].ntags; j++) free(n[i].tags[j]);
        free(n[i].tags);
    }
    free(n);
    for (int i = 0; i < ec; i++) { free(ef[i]); free(et[i]); free(ea[i]); }
    free(ef); free(et); free(ea);
}

/* Append con realloc. */
static void sb_app(char** o, size_t* l, size_t* c, const char* s) {
    size_t n = strlen(s);
    if (*l + n + 1 > *c) { *c = (*l + n + 1) * 2; *o = (char*)realloc(*o, *c); }
    memcpy(*o + *l, s, n); *l += n; (*o)[*l] = 0;
}
static int sb_node_idx(sb_gnode_t* n, int nc, const char* id) {
    for (int i = 0; i < nc; i++) if (strcmp(n[i].id, id) == 0) return i;
    return -1;
}
static int sb_has_tag(sb_gnode_t* n, const char* tag) {
    for (int i = 0; i < n->ntags; i++) if (strcasecmp(n->tags[i], tag) == 0) return 1;
    return 0;
}

/* DOT / SUBGRAPH (mermaid) / BYTAG / BYFOLDER / MST — parità GraphExporter.cs. */
static char* sb_graph_export_op(const char* js, const char* brain, const char* op, const char* arg1, const char* arg2) {
    sb_gnode_t* nodes = NULL; int nn = 0;
    char** ef = NULL; char** et = NULL; char** ea = NULL; int ne = 0;
    if (!sb_load_meta(js, &nodes, &nn, &ef, &et, &ea, &ne))
        return strdup("{\"status\":\"Error\",\"error\":\"graph JSON non valido\"}");
    char* out = NULL;
    size_t cap = 4096, len = 0;
    out = (char*)malloc(cap); if (out) out[0] = '\0';
    if (strcasecmp(op, "DOT") == 0) {
        char idb[512], tb[2048];
        sb_ident_sanitize(brain ? brain : "", idb, sizeof(idb));
        char* hdr = (char*)malloc(64); hdr[0] = 0;
        if (out) {
            char tmp[8192]; snprintf(tmp, sizeof(tmp), "digraph %s {\n    rankdir=LR;\n", idb); sb_app(&out, &len, &cap, tmp);
            for (int i = 0; i < nn; i++) {
                char a[4096], b[4096];
                sb_esc(nodes[i].id, a, sizeof(a)); sb_esc(nodes[i].title, b, sizeof(b));
                snprintf(tmp, sizeof(tmp), "    \"%s\" [label=\"%s\"];\n", a, b); sb_app(&out, &len, &cap, tmp);
            }
            int use_active = (g_active_ne > 0 && strcasecmp(brain ? brain : "", g_active_graph_name) == 0);
            if (use_active) {
                for (int i = 0; i < g_active_ne; i++) {
                    char a[4096], b[4096];
                    sb_esc(g_active_edges[i].from, a, sizeof(a)); sb_esc(g_active_edges[i].to, b, sizeof(b));
                    snprintf(tmp, sizeof(tmp), "    \"%s\" -> \"%s\" [label=\"\"];\n", a, b); sb_app(&out, &len, &cap, tmp);
                }
            } else {
                for (int i = 0; i < ne; i++) {
                    char a[2048], b[2048], c[2048];
                    sb_esc(ef[i], a, sizeof(a)); sb_esc(et[i], b, sizeof(b)); sb_esc(ea[i], c, sizeof(c));
                    snprintf(tmp, sizeof(tmp), "    \"%s\" -> \"%s\" [label=\"%s\"];\n", a, b, c); sb_app(&out, &len, &cap, tmp);
                }
            }
            sb_app(&out, &len, &cap, "}\n");
        }
        free(hdr);
    } else if (strcasecmp(op, "SUBGRAPH") == 0) {
        const char* root = arg1 ? arg1 : "";
        int depth = arg2 ? atoi(arg2) : 1;
        int use_active = (g_active_ne > 0 && strcasecmp(brain ? brain : "", g_active_graph_name) == 0);
        int neff = use_active ? g_active_ne : ne;
        if (out) {
            sb_app(&out, &len, &cap, "graph TD\n");
            int ri = sb_node_idx(nodes, nn, root);
            if (ri >= 0) {
                char sb1[2048], tb[2048], tmp[4096];
                sb_ident_sanitize(root, sb1, sizeof(sb1)); sb_esc(nodes[ri].title, tb, sizeof(tb));
                snprintf(tmp, sizeof(tmp), "    N%s[\"%s\"]\n", sb1, tb); sb_app(&out, &len, &cap, tmp);
                /* BFS sui vicini (grafo orientato: from->to). */
                char** frontier = (char**)calloc(neff + 1, sizeof(char*)); int fn = 0;
                char** visited = (char**)calloc(nn + 1, sizeof(char*)); int vn = 0;
                if (frontier && visited) {
                    frontier[fn++] = strdup(root); visited[vn++] = strdup(root);
                    for (int d = 0; d < depth && fn > 0; d++) {
                        char** next = (char**)calloc(neff + 1, sizeof(char*)); int xn = 0;
                        for (int k = 0; k < fn; k++) {
                            for (int e = 0; e < neff; e++) {
                                const char* efx = use_active ? g_active_edges[e].from : ef[e];
                                const char* etx = use_active ? g_active_edges[e].to : et[e];
                                if (strcmp(efx, frontier[k]) != 0) continue;
                                int seen = 0; for (int v = 0; v < vn; v++) if (strcmp(visited[v], etx) == 0) { seen = 1; break; }
                                if (seen) continue;
                                int ni = sb_node_idx(nodes, nn, etx);
                                char cs[2048], ns[2048], nt[2048];
                                sb_ident_sanitize(frontier[k], cs, sizeof(cs));
                                sb_ident_sanitize(etx, ns, sizeof(ns));
                                sb_esc(ni >= 0 ? nodes[ni].title : etx, nt, sizeof(nt));
                                snprintf(tmp, sizeof(tmp), "    N%s[\"%s\"]\n    N%s --> N%s\n", ns, nt, cs, ns); sb_app(&out, &len, &cap, tmp);
                                visited[vn++] = strdup(etx); next[xn++] = strdup(etx);
                            }
                        }
                        for (int k = 0; k < fn; k++) free(frontier[k]);
                        free(frontier); frontier = next; fn = xn;
                    }
                    for (int k = 0; k < fn; k++) free(frontier[k]); free(frontier);
                    for (int k = 0; k < vn; k++) free(visited[k]); free(visited);
                } else { free(frontier); free(visited); }
            }
        }
    } else if (strcasecmp(op, "BYTAG") == 0 || strcasecmp(op, "BYFOLDER") == 0) {
        int is_tag = strcasecmp(op, "BYTAG") == 0;
        const char* q = arg1 ? arg1 : "";   /* BYTAG: tag; BYFOLDER: folder (2° arg) */
        char qq[2048]; sb_esc(q, qq, sizeof(qq));
        int* match = (int*)calloc(nn + 1, sizeof(int)); int mc = 0;
        char* fl = NULL;
        if (!is_tag) {
            size_t ql = strlen(q);
            fl = (char*)malloc(ql + 1); memcpy(fl, q, ql + 1);
            while (ql > 0 && fl[ql-1] == '/') fl[--ql] = 0;
        }
        for (int i = 0; i < nn; i++) {
            if (is_tag) { if (sb_has_tag(&nodes[i], q)) { match[i] = 1; mc++; } }
            else {
                const char* f = fl ? fl : "";
                if (f[0] == 0 || strcmp(nodes[i].id, f) == 0 || (strncasecmp(nodes[i].id, f, strlen(f)) == 0 && nodes[i].id[strlen(f)] == '/')) { match[i] = 1; mc++; }
            }
        }
        if (out) {
            char tmp[4096];
            /* JSON INDENTATO a 2 spazi (parità `JsonSerializer.Serialize(..., WriteIndented=true)`
             * del C#: GraphExporter.ToJsonByTag/ByFolder). Prima emetteva i newline ma SENZA
             * indentazione → 88 righe di diff su `GraphFunctions.bas` (falso "gap C99Native"). */
            snprintf(tmp, sizeof(tmp), "{\n  \"%s\": \"%s\",\n  \"nodes\": [", is_tag ? "tag" : "folder", qq); sb_app(&out, &len, &cap, tmp);
            int first = 1;
            for (int i = 0; i < nn; i++) if (match[i]) {
                char a[2048], b[2048]; sb_esc(nodes[i].id, a, sizeof(a)); sb_esc(nodes[i].title, b, sizeof(b));
                snprintf(tmp, sizeof(tmp), "%s\n    {\n      \"id\": \"%s\",\n      \"title\": \"%s\"\n    }", first ? "" : ",", a, b); sb_app(&out, &len, &cap, tmp); first = 0;
            }
            sb_app(&out, &len, &cap, "\n  ],\n  \"edges\": [");
            first = 1;
            int use_active = (g_active_ne > 0 && strcasecmp(brain ? brain : "", g_active_graph_name) == 0);
            int neff = use_active ? g_active_ne : ne;
            for (int e = 0; e < neff; e++) {
                const char* efx = use_active ? g_active_edges[e].from : ef[e];
                const char* etx = use_active ? g_active_edges[e].to : et[e];
                int fi = sb_node_idx(nodes, nn, efx); int ti = sb_node_idx(nodes, nn, etx);
                if (fi < 0 || ti < 0 || !match[fi] || !match[ti]) continue;
                char a[2048], b[2048]; sb_esc(efx, a, sizeof(a)); sb_esc(etx, b, sizeof(b));
                snprintf(tmp, sizeof(tmp), "%s\n    {\n      \"from\": \"%s\",\n      \"to\": \"%s\"\n    }", first ? "" : ",", a, b); sb_app(&out, &len, &cap, tmp); first = 0;
            }
            snprintf(tmp, sizeof(tmp), "\n  ],\n  \"count\": %d\n}", mc); sb_app(&out, &len, &cap, tmp);
        }
        free(match); free(fl);
    } else if (strcasecmp(op, "MST") == 0) {
        /* Kruskal: pesi 1.0 (dal JSON) → spanning forest. Usa l'ActiveGraph (g.Edges) se attivo. */
        int* parent = (int*)malloc((nn + 1) * sizeof(int));
        for (int i = 0; i < nn; i++) parent[i] = i;
        int* mf = (int*)calloc(ne + g_active_ne + 1, sizeof(int)); int* mt = (int*)calloc(ne + g_active_ne + 1, sizeof(int)); int mcnt = 0;
        int use_active = (g_active_ne > 0 && strcasecmp(brain ? brain : "", g_active_graph_name) == 0);
        int neff = use_active ? g_active_ne : ne;
        /* AllEdges() del C#: per ogni nodo (ordine) i suoi edge uscenti (ordine), dedup per (from,to). */
        for (int i = 0; i < nn; i++) {
            for (int e = 0; e < neff; e++) {
                const char* f = use_active ? g_active_edges[e].from : ef[e];
                const char* t = use_active ? g_active_edges[e].to : et[e];
                if (strcmp(f, nodes[i].id) != 0) continue;
                int b = sb_node_idx(nodes, nn, t);
                if (b < 0) continue;
                int ra = i, rb = b; while (parent[ra] != ra) ra = parent[ra]; while (parent[rb] != rb) rb = parent[rb];
                if (ra == rb) continue;
                parent[ra] = rb; mf[mcnt] = i; mt[mcnt] = b; mcnt++;
            }
        }
        if (out) {
            char tmp[4096];
            snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"weight\":%d,\"edges\":[", brain ? brain : "", mcnt); sb_app(&out, &len, &cap, tmp);
            int first = 1;
            for (int i = 0; i < mcnt; i++) {
                char a[2048], b[2048]; sb_esc(nodes[mf[i]].id, a, sizeof(a)); sb_esc(nodes[mt[i]].id, b, sizeof(b));
                snprintf(tmp, sizeof(tmp), "%s{\"from\":\"%s\",\"to\":\"%s\",\"weight\":1}", first ? "" : ",", a, b); sb_app(&out, &len, &cap, tmp); first = 0;
            }
            sb_app(&out, &len, &cap, "]}");
        }
        free(parent); free(mf); free(mt);
    } else {
        free(out); out = strdup("{\"status\":\"Error\",\"error\":\"op non supportata\"}");
    }
    sb_meta_free(nodes, nn, ef, et, ea, ne);
    return out;
}

/* ── GRAPH.* op single-brain: formati parità IL GraphMultiQuery.cs ── */
static int sb_cmp_str(const void* a, const void* b) { return strcmp(*(const char* const*)a, *(const char* const*)b); }
static int sb_cmp_pr_desc(const void* a, const void* b) {
    double ra = ((const gmb_graph_pagerank_t*)a)->rank, rb = ((const gmb_graph_pagerank_t*)b)->rank;
    return ra < rb ? 1 : (ra > rb ? -1 : 0);
}
static int sb_cmp_ct_desc(const void* a, const void* b) {
    double ra = ((const gmb_graph_centrality_t*)a)->value, rb = ((const gmb_graph_centrality_t*)b)->value;
    return ra < rb ? 1 : (ra > rb ? -1 : 0);
}
/* Numero come C# Math.Round(x,6) + JsonSerializer (niente zeri finali). */
static void sb_num6(double d, char* out, size_t cap) {
    double r = (double)((long long)(d * 1e6 + (d < 0 ? -0.5 : 0.5))) / 1e6;
    snprintf(out, cap, "%.6f", r);
    char* dot = strchr(out, '.');
    if (dot) { char* e = out + strlen(out) - 1; while (e > dot && *e == '0') *e-- = 0; if (e == dot) *e = 0; }
}
static void sb_app_strarr(char** o, size_t* l, size_t* c, char** arr, int n) {
    sb_app(o, l, c, "[");
    for (int i = 0; i < n; i++) { char x[8192]; sb_esc(arr[i] ? arr[i] : "", x, sizeof(x)); if (i) sb_app(o, l, c, ","); sb_app(o, l, c, "\""); sb_app(o, l, c, x); sb_app(o, l, c, "\""); }
    sb_app(o, l, c, "]");
}
/* Neighbors WikiGraph (parità GraphStore.Neighbors): OUT (ordine inserzione) poi IN, distinct. */
static void sb_wiki_nb(const char* node, char** out, int* n) {
    *n = 0;
    for (int i = 0; i < g_active_ne; i++) if (strcmp(g_active_edges[i].from, node) == 0) { int f = 0; for (int k = 0; k < *n; k++) if (strcmp(out[k], g_active_edges[i].to) == 0) { f = 1; break; } if (!f && *n < 4096) out[(*n)++] = g_active_edges[i].to; }
    for (int i = 0; i < g_active_ne; i++) if (strcmp(g_active_edges[i].to, node) == 0) { int f = 0; for (int k = 0; k < *n; k++) if (strcmp(out[k], g_active_edges[i].from) == 0) { f = 1; break; } if (!f && *n < 4096) out[(*n)++] = g_active_edges[i].from; }
}

/* Tarjan (parità CommonLib.Graph.StronglyConnectedComponents): out-adjacency in ordine
 * di edge (dedup), nodi di partenza in ordine. */
static void sb_scc_dfs(int v, int** adj, int* adjn, int* index, int* low, int* onstack,
                       int* stk, int* sp, int* counter, char** names,
                       char**** result, int* resn, int* rescap) {
    index[v] = low[v] = (*counter)++;
    stk[(*sp)++] = v; onstack[v] = 1;
    for (int k = 0; k < adjn[v]; k++) {
        int w = adj[v][k];
        if (index[w] == -1) { sb_scc_dfs(w, adj, adjn, index, low, onstack, stk, sp, counter, names, result, resn, rescap); if (low[w] < low[v]) low[v] = low[w]; }
        else if (onstack[w]) { if (index[w] < low[v]) low[v] = index[w]; }
    }
    if (low[v] == index[v]) {
        char** scc = (char**)calloc((size_t)(*counter + 1), sizeof(char*)); int cn = 0;
        int w;
        do { w = stk[--(*sp)]; onstack[w] = 0; scc[cn++] = strdup(names[w]); } while (w != v);
        if (*resn >= *rescap) { *rescap = *rescap ? *rescap * 2 : 8; *result = (char***)realloc(*result, (size_t)*rescap * sizeof(char**)); }
        (*result)[(*resn)++] = scc;
    }
}

const char* gmb_graph_active_name(void) { return g_active_graph_name; }
int gmb_graph_rdd_set(const char* backend) {
    if (!backend) return -1;
    if (strcasecmp(backend, "MEMORY") == 0 || strcasecmp(backend, "JSON") == 0 || strcasecmp(backend, "SQLITE") == 0) return 0;
    return -1;
}

char* gmb_graph_brain_query(const char* brain, const char* op, const char* arg1, const char* arg2, int arg3) {
    if (!brain || !op) return NULL;
    /* Se QUESTA immagine non ha già in RAM il grafo attivo, ricostruiscilo dal `wikiDir`
     * registrato da BRAINS BUILD. Perché serve: i COMANDI girano nell'immagine
     * dell'eseguibile, le FUNZIONI BRAINS.* sono FFI nella dylib `libgmb_bsp` → due copie
     * degli statici. Il `<outDir>/<nome>.json` è l'export LINK-only (6 archi sul fixture
     * graph-vault), mentre le EXPECT vogliono il grafo arricchito (11 archi tipizzati):
     * ricostruirlo qui riempie `g_active_graph_h` in questa immagine (cache per il resto
     * della sessione). Stesso registro per-PID del lato managed. */
    if (!(g_active_graph_h && strcasecmp(brain, g_active_graph_name) == 0)) {
        char wiki[4096], outdir[2048];
        if (sb_build_state_lookup(brain, wiki, sizeof wiki, outdir, sizeof outdir) && wiki[0])
            (void)gmb_graph_build(wiki, outdir);
    }
    char path[2048];
    sb_graph_path(brain, path, sizeof(path));
    /* `path[0]` NON è ridondante: su wasm32-wasi `access("")` ritorna 0 (li' la syscall non
     * rifiuta il percorso vuoto come fa POSIX), quindi la sola `access` lascerebbe passare il
     * caso "cervello non risolto" e `fopen("")` produrrebbe "graph JSON non valido" al posto
     * di "brain '...' non disponibile come graph" (divergenza wasm vs IL/PCode/VM-C/C99). */
    if (path[0] == '\0' || access(path, F_OK) != 0) {
        if (strcasecmp(op, "ISVALID") == 0 || strcasecmp(op, "HASCYCLE") == 0) return strdup("0");
        /* Parità IL/PCode (GraphMultiQuery.cs): messaggio identico, con le virgolette
         * singole escapate come \u0027 (stile System.Text.Json) → EXPECT dei gen_GRAPH_*.
         * Prima: "graph brain non trovato" (divergenza di messaggio). */
        char msg[512];
        snprintf(msg, sizeof(msg),
                 "{\"status\":\"Error\",\"error\":\"brain \\u0027%s\\u0027 non disponibile come graph\"}",
                 brain);
        return strdup(msg);
    }
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;
    char* js = (char*)malloc(1 << 20);
    if (!js) { fclose(f); return NULL; }
    size_t n = fread(js, 1, (1 << 20) - 1, f);
    js[n] = '\0';
    fclose(f);
    int use_active = (g_active_graph_h && strcasecmp(brain, g_active_graph_name) == 0);
    int64_t h = use_active ? g_active_graph_h : gmb_graph_load_wikijson(js);
    if (!h) { free(js); return strdup("{\"status\":\"Error\",\"error\":\"graph JSON non valido\"}"); }

    char* out = NULL;
    char bb[4096]; sb_esc(brain ? brain : "", bb, sizeof(bb));
    if (strcasecmp(op, "ISVALID") == 0) {
        out = strdup(gmb_graph_node_count(h) > 0 ? "1" : "0");
    } else if (strcasecmp(op, "STATS") == 0) {
        int ncnt = 0; char** ns = gmb_graph_nodes(h, &ncnt);
        long ec = 0; for (int i = 0; i < ncnt; i++) ec += gmb_graph_get_outdegree(h, ns[i]);
        int pl = 0; gmb_graph_pagerank_t* pr = gmb_graph_pagerank(h, 0.85, 100, &pl);
        if (pr && pl > 1) qsort(pr, (size_t)pl, sizeof(gmb_graph_pagerank_t), sb_cmp_pr_desc);
        size_t cap = 1024, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"nodes\":%d,\"edges\":%ld,\"dangling\":0,\"pageRankTop\":[", bb, ncnt, ec); sb_app(&out, &len, &cap, tmp);
        int k5 = pl < 5 ? pl : 5;
        for (int i = 0; i < k5; i++) { char rn[64]; sb_num6(pr[i].rank, rn, sizeof(rn)); char nnb[4096]; sb_esc(pr[i].node ? pr[i].node : "", nnb, sizeof(nnb)); snprintf(tmp, sizeof(tmp), "%s{\"node\":\"%s\",\"rank\":%s}", i ? "," : "", nnb, rn); sb_app(&out, &len, &cap, tmp); }
        sb_app(&out, &len, &cap, "]}");
        free(ns); free(pr);
    } else if (strcasecmp(op, "ADJACENCY") == 0) {
        /* Ponte BRAINS -> GRAPH/FLOW: nodi (ordine ordinale = indice di matrice) + archi.
         * Ordine canonico IDENTICO al mondo C# (GraphMultiQuery.Adjacency): nodi in ordine strcmp,
         * una voce per coppia (i,j) — topologia, peso uniforme —, coppie ordinate per (i,j).
         * Niente pesi nel payload: C# legge il grafo attivo in memoria e il C il JSON esportato,
         * quindi le confidenze degli archi inferiti divergono; il ponte resta sulla topologia. */
        int ncnt = 0; char** ns = gmb_graph_nodes(h, &ncnt);
        for (int i = 1; i < ncnt; i++) {
            char* k = ns[i]; int j = i - 1;
            while (j >= 0 && strcmp(ns[j], k) > 0) { ns[j + 1] = ns[j]; j--; }
            ns[j + 1] = k;
        }
        int el = 0; gmb_graph_edge_full_t* es = gmb_graph_edge_list(h, &el);
        typedef struct { int i, j; } sb_adj_e_t;
        sb_adj_e_t* ag = el > 0 ? (sb_adj_e_t*)calloc((size_t)el, sizeof(sb_adj_e_t)) : NULL;
        int an = 0;
        for (int e = 0; e < el; e++) {
            int a = -1, b = -1;
            for (int i = 0; i < ncnt; i++) {
                if (a < 0 && strcmp(ns[i], es[e].from) == 0) a = i;
                if (b < 0 && strcmp(ns[i], es[e].to) == 0) b = i;
                if (a >= 0 && b >= 0) break;
            }
            if (a < 0 || b < 0 || !ag) continue;
            int found = 0;
            for (int k = 0; k < an; k++) if (ag[k].i == a && ag[k].j == b) { found = 1; break; }
            if (!found) { ag[an].i = a; ag[an].j = b; an++; }
        }
        for (int i = 1; i < an; i++) {
            sb_adj_e_t k = ag[i]; int j = i - 1;
            while (j >= 0 && (ag[j].i > k.i || (ag[j].i == k.i && ag[j].j > k.j))) { ag[j + 1] = ag[j]; j--; }
            ag[j + 1] = k;
        }
        size_t cap = 1024 + (size_t)ncnt * 96 + (size_t)an * 48, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192];
        snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"n\":%d,\"nodes\":[", bb, ncnt);
        sb_app(&out, &len, &cap, tmp);
        for (int i = 0; i < ncnt; i++) {
            char nb[4096]; sb_esc(ns[i] ? ns[i] : "", nb, sizeof(nb));
            snprintf(tmp, sizeof(tmp), "%s\"%s\"", i ? "," : "", nb); sb_app(&out, &len, &cap, tmp);
        }
        sb_app(&out, &len, &cap, "],\"edges\":[");
        for (int k = 0; k < an; k++) {
            snprintf(tmp, sizeof(tmp), "%s[%d,%d]", k ? "," : "", ag[k].i, ag[k].j);
            sb_app(&out, &len, &cap, tmp);
        }
        sb_app(&out, &len, &cap, "]}");
        free(ns); free(es); free(ag);
    } else if (strcasecmp(op, "NEIGHBORS") == 0 && arg1) {
        int l = 0; gmb_graph_edge_t* ns = gmb_graph_neighbors(h, arg1, &l);
        char** arr = (char**)malloc((size_t)(l ? l : 1) * sizeof(char*)); for (int i = 0; i < l; i++) arr[i] = ns[i].node;
        qsort(arr, (size_t)l, sizeof(char*), sb_cmp_str);
        char nb[4096]; sb_esc(arg1, nb, sizeof(nb));
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"node\":\"%s\",\"neighbors\":", bb, nb); sb_app(&out, &len, &cap, tmp);
        sb_app_strarr(&out, &len, &cap, arr, l);
        sb_app(&out, &len, &cap, "}");
        free(arr); free(ns);
    } else if (strcasecmp(op, "PATH") == 0 && arg1 && arg2) {
        int l = 0; char** p = gmb_graph_shortest_path(h, arg1, arg2, &l);
        char fb[4096], tb[4096]; sb_esc(arg1, fb, sizeof(fb)); sb_esc(arg2, tb, sizeof(tb));
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"%s\",\"brain\":\"%s\",\"from\":\"%s\",\"to\":\"%s\",\"path\":", l > 0 ? "Success" : "InsufficientEvidence", bb, fb, tb); sb_app(&out, &len, &cap, tmp);
        sb_app_strarr(&out, &len, &cap, p, l);
        sb_app(&out, &len, &cap, "}");
        free(p);
    } else if (strcasecmp(op, "PAGERANK") == 0) {
        int l = 0; gmb_graph_pagerank_t* pr = gmb_graph_pagerank(h, 0.85, 100, &l);
        if (pr && l > 1) qsort(pr, (size_t)l, sizeof(gmb_graph_pagerank_t), sb_cmp_pr_desc);
        int kk = arg3 > 0 ? arg3 : ((arg1 && *arg1) ? atoi(arg1) : 10);
        if (kk <= 0) kk = 10;
        int k = kk < l ? kk : l;
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"top\":[", bb); sb_app(&out, &len, &cap, tmp);
        for (int i = 0; i < k; i++) { char rn[64]; sb_num6(pr[i].rank, rn, sizeof(rn)); char nnb[4096]; sb_esc(pr[i].node ? pr[i].node : "", nnb, sizeof(nnb)); snprintf(tmp, sizeof(tmp), "%s{\"node\":\"%s\",\"rank\":%s}", i ? "," : "", nnb, rn); sb_app(&out, &len, &cap, tmp); }
        sb_app(&out, &len, &cap, "]}");
        free(pr);
    } else if (strcasecmp(op, "CONNECTED") == 0) {
        /* C# GraphMultiQuery.Connected: nodi ordinati; BFS su Neighbors (out+in, distinct,
         * ordine inserzione); componenti ordinate per taglia desc. */
        int use_active = (g_active_ne > 0 && strcasecmp(brain ? brain : "", g_active_graph_name) == 0);
        int ncnt = 0; char** ns = gmb_graph_nodes(h, &ncnt);
        char** sorted = (char**)malloc((size_t)(ncnt ? ncnt : 1) * sizeof(char*));
        for (int i = 0; i < ncnt; i++) sorted[i] = strdup(ns[i] ? ns[i] : "");
        qsort(sorted, (size_t)ncnt, sizeof(char*), sb_cmp_str);
        char** visited = (char**)calloc((size_t)(ncnt + 1), sizeof(char*)); int vn = 0;
        char*** comps = (char***)calloc((size_t)(ncnt + 1), sizeof(char**)); int* clens = (int*)calloc((size_t)(ncnt + 1), sizeof(int)); int ncomp = 0;
        for (int i = 0; i < ncnt; i++) {
            int seen = 0; for (int k = 0; k < vn; k++) if (strcmp(visited[k], sorted[i]) == 0) { seen = 1; break; }
            if (seen) continue;
            char** comp = (char**)calloc((size_t)(ncnt + 1), sizeof(char*)); int cn = 0;
            char** q = (char**)calloc((size_t)(ncnt + 1), sizeof(char*)); int qh = 0, qt = 0;
            q[qt++] = sorted[i]; visited[vn++] = strdup(sorted[i]);
            while (qh < qt) {
                char* cur = q[qh++]; comp[cn++] = cur;
                if (use_active) {
                    char* nb[4096]; int nbn = 0; sb_wiki_nb(cur, nb, &nbn);
                    for (int k = 0; k < nbn; k++) { int s2 = 0; for (int v = 0; v < vn; v++) if (strcmp(visited[v], nb[k]) == 0) { s2 = 1; break; } if (!s2) { visited[vn++] = strdup(nb[k]); q[qt++] = nb[k]; } }
                } else {
                    int nl = 0; gmb_graph_edge_t* ne2 = gmb_graph_neighbors(h, cur, &nl);
                    for (int k = 0; k < nl; k++) { const char* to = ne2[k].node; int s2 = 0; for (int v = 0; v < vn; v++) if (strcmp(visited[v], to) == 0) { s2 = 1; break; } if (!s2) { visited[vn++] = strdup(to); q[qt++] = (char*)to; } }
                    free(ne2);
                }
            }
            free(q);
            comps[ncomp] = comp; clens[ncomp] = cn; ncomp++;
        }
        /* ordina le componenti per taglia desc (stable: a parità mantiene l'ordine). */
        for (int i = 0; i < ncomp; i++) for (int j = i + 1; j < ncomp; j++) if (clens[j] > clens[i]) { char** tc = comps[i]; comps[i] = comps[j]; comps[j] = tc; int tl = clens[i]; clens[i] = clens[j]; clens[j] = tl; }
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"componentCount\":%d,\"components\":[", bb, ncomp); sb_app(&out, &len, &cap, tmp);
        for (int i = 0; i < ncomp; i++) { if (i) sb_app(&out, &len, &cap, ","); sb_app_strarr(&out, &len, &cap, comps[i], clens[i]); }
        sb_app(&out, &len, &cap, "]}");
        for (int i = 0; i < ncomp; i++) free(comps[i]);
        free(comps); free(clens);
        for (int i = 0; i < ncnt; i++) free(sorted[i]);
        free(sorted);
        for (int i = 0; i < vn; i++) free(visited[i]);
        free(visited);
        free(ns);
    } else if (strcasecmp(op, "TOPOSORT") == 0) {
        int l = 0; char** p = gmb_graph_toposort(h, &l);
        if (p == NULL) {
            char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Error\",\"brain\":\"%s\",\"error\":\"il grafo contiene un ciclo\"}", bb);
            out = strdup(tmp);
        } else {
            size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
            char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"order\":", bb); sb_app(&out, &len, &cap, tmp);
            sb_app_strarr(&out, &len, &cap, p, l);
            sb_app(&out, &len, &cap, "}");
            free(p);
        }
    } else if (strcasecmp(op, "HUBS") == 0) {
        /* HUBS: nodi più centrali per GRADO (out+in) — parità del tool `graph.hubs` del
         * managed. Prima non esisteva: il tool graph.* sul motore C rispondeva "non
         * disponibile". k = arg3 (default 10). */
        int ncnt = 0; char** ns = gmb_graph_nodes(h, &ncnt);
        typedef struct { const char* node; int deg; } sb_hub_t;
        sb_hub_t* v = ns ? (sb_hub_t*)calloc((size_t)(ncnt ? ncnt : 1), sizeof(sb_hub_t)) : NULL;
        if (v) {
            for (int i = 0; i < ncnt; i++) {
                v[i].node = ns[i];
                v[i].deg = gmb_graph_get_outdegree(h, ns[i]) + gmb_graph_get_indegree(h, ns[i]);
            }
            for (int i = 0; i < ncnt; i++)
                for (int j = i + 1; j < ncnt; j++)
                    if (v[j].deg > v[i].deg || (v[j].deg == v[i].deg && strcmp(v[j].node, v[i].node) < 0)) {
                        sb_hub_t t = v[i]; v[i] = v[j]; v[j] = t;
                    }
            int kk = arg3 > 0 ? arg3 : ((arg1 && *arg1) ? atoi(arg1) : 10);
            if (kk <= 0) kk = 10;
            int k = kk < ncnt ? kk : ncnt;
            size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
            char tmp[8192];
            snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"hubs\":[", bb);
            sb_app(&out, &len, &cap, tmp);
            for (int i = 0; i < k; i++) {
                char nnb[4096]; sb_esc(v[i].node ? v[i].node : "", nnb, sizeof(nnb));
                snprintf(tmp, sizeof(tmp), "%s{\"node\":\"%s\",\"degree\":%d}", i ? "," : "", nnb, v[i].deg);
                sb_app(&out, &len, &cap, tmp);
            }
            sb_app(&out, &len, &cap, "]}");
            free(v);
        }
        free(ns);
    } else if ((strcasecmp(op, "BFS") == 0 || strcasecmp(op, "DFS") == 0) && arg1) {
        int l = 0; char** p = strcasecmp(op, "BFS") == 0 ? gmb_graph_bfs(h, arg1, &l) : gmb_graph_dfs(h, arg1, &l);
        char rb[4096]; sb_esc(arg1, rb, sizeof(rb));
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"root\":\"%s\",\"order\":", bb, rb); sb_app(&out, &len, &cap, tmp);
        sb_app_strarr(&out, &len, &cap, p, l);
        sb_app(&out, &len, &cap, "}");
        free(p);
    } else if (strcasecmp(op, "DIJKSTRA") == 0 && arg1 && arg2) {
        int l = 0; char** p = gmb_graph_dijkstra_path(h, arg1, arg2, &l);
        char fb[4096], tb[4096]; sb_esc(arg1, fb, sizeof(fb)); sb_esc(arg2, tb, sizeof(tb));
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"from\":\"%s\",\"to\":\"%s\",\"path\":", bb, fb, tb); sb_app(&out, &len, &cap, tmp);
        sb_app_strarr(&out, &len, &cap, p, l);
        sb_app(&out, &len, &cap, "}");
        free(p);
    } else if (strcasecmp(op, "HASCYCLE") == 0) {
        out = strdup(gmb_graph_has_cycle(h) ? "1" : "0");
    } else if (strcasecmp(op, "ECCENTRICITY") == 0 && arg1) {
        char rn[64]; sb_num6(gmb_graph_eccentricity(h, arg1), rn, sizeof(rn));
        char nb[4096]; sb_esc(arg1, nb, sizeof(nb));
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"node\":\"%s\",\"eccentricity\":%s}", bb, nb, rn);
        out = strdup(tmp);
    } else if (strcasecmp(op, "BIPARTITE") == 0) {
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"bipartite\":%s}", bb, gmb_graph_is_bipartite(h) ? "true" : "false");
        out = strdup(tmp);
    } else if (strcasecmp(op, "BETWEENNESS") == 0) {
        int l = 0; gmb_graph_centrality_t* bt = gmb_graph_betweenness(h, &l);
        if (bt && l > 1) { for (int i = 1; i < l; i++) { gmb_graph_centrality_t key = bt[i]; int j = i - 1; while (j >= 0 && bt[j].value < key.value) { bt[j + 1] = bt[j]; j--; } bt[j + 1] = key; } }
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"values\":[", bb); sb_app(&out, &len, &cap, tmp);
        for (int i = 0; i < l; i++) { char vn[64]; sb_num6(bt[i].value, vn, sizeof(vn)); char nnb[4096]; sb_esc(bt[i].node ? bt[i].node : "", nnb, sizeof(nnb)); snprintf(tmp, sizeof(tmp), "%s{\"node\":\"%s\",\"value\":%s}", i ? "," : "", nnb, vn); sb_app(&out, &len, &cap, tmp); }
        sb_app(&out, &len, &cap, "]}");
        free(bt);
    } else if (strcasecmp(op, "CLUSTERING") == 0 && arg1) {
        char rn[64]; sb_num6(gmb_graph_clustering_coefficient(h, arg1), rn, sizeof(rn));
        char nb[4096]; sb_esc(arg1, nb, sizeof(nb));
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"node\":\"%s\",\"clustering\":%s}", bb, nb, rn);
        out = strdup(tmp);
    } else if (strcasecmp(op, "DIAMETER") == 0) {
        char rn[64]; sb_num6(gmb_graph_diameter(h), rn, sizeof(rn));
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"diameter\":%s}", bb, rn);
        out = strdup(tmp);
    } else if (strcasecmp(op, "SCC") == 0) {
        int use_active = (g_active_ne > 0 && strcasecmp(brain ? brain : "", g_active_graph_name) == 0);
        int ncnt = 0; char** ns = gmb_graph_nodes(h, &ncnt);
        int** adj = (int**)calloc((size_t)(ncnt ? ncnt : 1), sizeof(int*)); int* adjn = (int*)calloc((size_t)(ncnt ? ncnt : 1), sizeof(int));
        if (use_active) {
            for (int e = 0; e < g_active_ne; e++) {
                const char* f = g_active_edges[e].from; const char* t = g_active_edges[e].to;
                int a = -1, b = -1; for (int i = 0; i < ncnt; i++) { if (strcmp(ns[i], f) == 0) a = i; if (strcmp(ns[i], t) == 0) b = i; }
                if (a < 0 || b < 0) continue;
                int dup = 0; for (int k = 0; k < adjn[a]; k++) if (adj[a][k] == b) { dup = 1; break; }
                if (dup) continue;
                adj[a] = (int*)realloc(adj[a], (size_t)(adjn[a] + 1) * sizeof(int)); adj[a][adjn[a]++] = b;
            }
        } else {
            for (int i = 0; i < ncnt; i++) {
                int nl = 0; gmb_graph_edge_t* ne3 = gmb_graph_neighbors(h, ns[i], &nl);
                for (int k = nl - 1; k >= 0; k--) {
                    int b = -1; for (int j = 0; j < ncnt; j++) if (strcmp(ns[j], ne3[k].node) == 0) { b = j; break; }
                    if (b < 0) continue;
                    int dup = 0; for (int k2 = 0; k2 < adjn[i]; k2++) if (adj[i][k2] == b) { dup = 1; break; }
                    if (!dup) { adj[i] = (int*)realloc(adj[i], (size_t)(adjn[i] + 1) * sizeof(int)); adj[i][adjn[i]++] = b; }
                }
                free(ne3);
            }
        }
        int* idx = (int*)malloc((size_t)(ncnt + 1) * sizeof(int)); int* low = (int*)malloc((size_t)(ncnt + 1) * sizeof(int));
        int* onstk = (int*)calloc((size_t)(ncnt + 1), sizeof(int)); int* stk = (int*)malloc((size_t)(ncnt + 1) * sizeof(int));
        for (int i = 0; i < ncnt; i++) idx[i] = -1;
        char*** result = NULL; int resn = 0, rescap = 0, counter = 0, sp = 0;
        for (int i = 0; i < ncnt; i++) if (idx[i] == -1) sb_scc_dfs(i, adj, adjn, idx, low, onstk, stk, &sp, &counter, ns, &result, &resn, &rescap);
        size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
        char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"count\":%d,\"components\":[", bb, resn); sb_app(&out, &len, &cap, tmp);
        for (int i = 0; i < resn; i++) { int ci = 0; while (result[i][ci]) ci++; if (i) sb_app(&out, &len, &cap, ","); sb_app_strarr(&out, &len, &cap, result[i], ci); }
        sb_app(&out, &len, &cap, "]}");
        for (int i = 0; i < resn; i++) { for (int k = 0; result[i][k]; k++) free(result[i][k]); free(result[i]); }
        free(result);
        for (int i = 0; i < ncnt; i++) free(adj[i]);
        free(adj); free(adjn); free(idx); free(low); free(onstk); free(stk);
    } else if (strcasecmp(op, "LOUVAIN") == 0) {
        /* Community detection (Louvain). Grafo = archi del brain ATTIVO/JSON (come le altre op)
         * ma con peso 1 per arco (parità ToCommonGraph del C#: AddEdge(...,1)). */
        int64_t gh = sb_unit_graph(h);
        if (!gh) out = strdup("{\"status\":\"Error\",\"error\":\"graph JSON non valido\"}");
        else {
            int cn = 0; gmb_graph_comp_t* cm = gmb_graph_louvain(gh, 1.0, &cn);
            int maxc = 0; for (int i = 0; i < cn; i++) if (cm[i].component + 1 > maxc) maxc = cm[i].component + 1;
            size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
            char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"count\":%d,\"communities\":[", bb, maxc); sb_app(&out, &len, &cap, tmp);
            for (int i = 0; i < cn; i++) { char nnb[4096]; sb_esc(cm[i].node ? cm[i].node : "", nnb, sizeof(nnb)); snprintf(tmp, sizeof(tmp), "%s{\"node\":\"%s\",\"community\":%d}", i ? "," : "", nnb, cm[i].component); sb_app(&out, &len, &cap, tmp); }
            sb_app(&out, &len, &cap, "]}");
            free(cm); gmb_graph_free(gh);
        }
    } else if (strcasecmp(op, "MAXFLOW") == 0 && arg1 && arg2) {
        /* Flusso massimo (Edmonds-Karp). Ar capacità 1 (peso 1 per arco, parità ToCommonGraph). */
        int64_t gh = sb_unit_graph(h);
        if (!gh) out = strdup("{\"status\":\"Error\",\"error\":\"graph JSON non valido\"}");
        else {
            double fl = gmb_graph_maxflow(gh, arg1, arg2);
            char fb[4096], tb[4096]; sb_esc(arg1, fb, sizeof(fb)); sb_esc(arg2, tb, sizeof(tb));
            char fn[64]; sb_num6(fl, fn, sizeof(fn));
            size_t cap = 512, len = 0; out = (char*)malloc(cap); out[0] = 0;
            char tmp[8192]; snprintf(tmp, sizeof(tmp), "{\"status\":\"Success\",\"brain\":\"%s\",\"from\":\"%s\",\"to\":\"%s\",\"flow\":%s}", bb, fb, tb, fn);
            sb_app(&out, &len, &cap, tmp);
            gmb_graph_free(gh);
        }
    } else if (strcasecmp(op, "DOT") == 0 || strcasecmp(op, "SUBGRAPH") == 0
               || strcasecmp(op, "BYTAG") == 0 || strcasecmp(op, "BYFOLDER") == 0
               || strcasecmp(op, "MST") == 0) {
        out = sb_graph_export_op(js, brain, op, arg1, arg2);
    } else {
        out = strdup("{\"status\":\"Error\",\"error\":\"op non supportata\"}");
    }
    if (!use_active) gmb_graph_free(h);
    free(js);
    return out;
}

/* ── LINK / FOLDER (Second Brain L3): LinksOut/Backlinks/Dangling/LinkJson/FolderPath.
   Operano su note_links nel vaults.db (da_path/to_path/alias). JSON generato a mano. ── */

void sb_json_escape_append(char** o, size_t* l, size_t* c, const char* s)
{
    if (!s) { sb_append_plain(o, l, c, "null"); return; }
    char buf[16]; (void)buf;
    size_t n = strlen(s);
    if (*l + n * 2 + 3 > *c) { *c = (*l + n * 2 + 3) * 2; *o = (char*)realloc(*o, *c); }
    (*o)[(*l)++] = '"';
    for (size_t i = 0; i < n; i++)
    {
        char ch = s[i];
        if (ch == '"' || ch == '\\') { (*o)[(*l)++] = '\\'; (*o)[(*l)++] = ch; }
        else if (ch == '\n') { (*o)[(*l)++] = '\\'; (*o)[(*l)++] = 'n'; }
        else (*o)[(*l)++] = ch;
    }
    (*o)[(*l)++] = '"';
    (*o)[*l] = '\0';
}
void sb_append_plain(char** o, size_t* l, size_t* c, const char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (*l + n + 1 > *c) { size_t nc = (*l + n + 1) * 2; if (nc < 64) nc = 64; *o = (char*)realloc(*o, nc); *c = nc; }
    if (s) { memcpy(*o + *l, s, n); *l += n; }
    (*o)[*l] = '\0';
}

