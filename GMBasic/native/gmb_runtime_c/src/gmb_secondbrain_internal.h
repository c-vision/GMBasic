/* FILE: native/gmb_runtime_c/src/gmb_secondbrain_internal.h
 * Superficie INTERNA condivisa fra il motore grafo (`gmb_graph_engine.c`, che costruisce e
 * interroga i grafi), le operazioni single-brain (`gmb_graph_export.c`) e `gmb_secondbrain.c`
 * (note/link/vault, l'unico dei tre che usa SQLite). Non è un header pubblico: non va
 * incluso da altri moduli del runtime.
 *
 * PERCHÉ ESISTE (F8b del piano wasm). Il motore grafo era un blocco di `gmb_secondbrain.c`,
 * file che include <sqlite3.h> e quindi restava fuori dal profilo wasm32-wasi. Separandolo in
 * TU senza SQLite, il grafo diventa disponibile anche là. I pochi simboli che i due TU si
 * scambiano sono dichiarati qui, con UNA sola definizione ciascuno (§0bis): niente copie.
 */
#ifndef GMB_SECONDBRAIN_INTERNAL_H
#define GMB_SECONDBRAIN_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

/* Nodo del JSON GraphExporter (`{nodes:[{id,title,folder,tags}]}`): il tipo viaggia fra
 * `gmb_graph_engine.c` (che lo riempie) e `gmb_graph_export.c` (che lo legge/libera). */
typedef struct { char* id; char* title; char* folder; char** tags; int ntags; } sb_gnode_t;

/* Arco del RichGraph attivo, in ordine di inserimento (parità GraphManager.Build/g.Edges):
 * `gmb_graph_engine.c` lo riempie durante GRAPH BUILD, `gmb_graph_export.c` lo legge per
 * DOT/MST. Una sola copia dello stato, condivisa fra i due TU. */
typedef struct { char* from; char* to; } sb_gedge_t;
extern sb_gedge_t* g_active_edges;
extern int        g_active_ne;
extern int64_t    g_active_graph_h;
extern char       g_active_graph_name[256];


/* Escape JSON in un buffer a capacità fissa (usato negli export compatti). */
void sb_esc(const char* in, char* out, size_t cap);

/* Parse del JSON GraphExporter: nodi + archi (from/to/alias). Ritorna il numero di archi,
 * oppure -1 su errore. `sb_meta_free` libera esattamente ciò che `sb_load_meta` ha allocato. */
int  sb_load_meta(const char* js, sb_gnode_t** out_n, int* out_nc,
                  char*** out_f, char*** out_t, char*** out_a, int* out_ec);
void sb_meta_free(sb_gnode_t* n, int nc, char** ef, char** et, char** ea, int ec);

/* Percorso del JSON del grafo di un cervello (cartella GRAPH attiva → risoluzione cervelli
 * → graphsDir). Stringa vuota se non esiste. */
void sb_graph_path(const char* name, char* out, size_t cap);

/* Registro di sessione del build (nome → wikiDir, outDir), scritto da `gmb_graph_build` e
 * letto dalle funzioni FFI che vivono in un'ALTRA immagine dello stesso processo (dylib
 * `libgmb_bsp`): è l'unico ponte fra le immagini (vedi il commento in gmb_graph_engine.c).
 * Ritorna 1 se la voce esiste; `wiki`/`out` sono opzionali (NULL = non richiesto). */
int  sb_build_state_lookup(const char* name, char* wiki, size_t wikicap,
                           char* out, size_t cap);

/* Copia di un grafo sotto forma di handle gmb_graph (0 su errore). */
int64_t sb_unit_graph(int64_t src);

/* Accumulatori JSON usati dagli export del grafo e dai serializer delle note:
 * appende `s` (NUL-terminata) crescendo con realloc / appende la stringa JSON escapata.
 * `s == NULL` in `sb_json_escape_append` produce il literal `null`. */
void sb_append_plain(char** o, size_t* l, size_t* c, const char* s);
void sb_json_escape_append(char** o, size_t* l, size_t* c, const char* s);

#endif /* GMB_SECONDBRAIN_INTERNAL_H */
