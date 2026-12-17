/* ============================================================================
 * gmb_ide_search.h — ricerca/sostituzione nel testo, condivisa fra gli host.
 *
 * La logica è UNA (questo modulo) e gli host fanno solo la UI: la GUI Cocoa mostra
 * il pannello, la TUI BASIC una barra di ricerca, l'LSP la usa per `textDocument`.
 * Niente stato globale: tutte le funzioni prendono il testo e restituiscono
 * posizioni in BYTE (gli host convertono in indici della loro rappresentazione).
 *
 * Convenzioni:
 *   - offset = indice del byte nel testo (0 = primo carattere);
 *   - line/col = 1-based, per l'utente e per i controlli (CodeArea è 0-based: l'host
 *     sottrae 1);
 *   - flags = combinazione di GMB_IDE_FIND_*.
 * ============================================================================ */
#ifndef GMB_IDE_SEARCH_H
#define GMB_IDE_SEARCH_H

#ifdef __cplusplus
extern "C" {
#endif

/* Sensibilità al caso (default: case-insensitive, come la ricerca "smart" degli IDE). */
#define GMB_IDE_FIND_CASE 1
/* Solo parole intere: i bordi non devono essere [A-Za-z0-9_]. */
#define GMB_IDE_FIND_WORD 2
/* Riparti dall'inizio (o dalla fine, per la ricerca all'indietro) se non trovi. */
#define GMB_IDE_FIND_WRAP 4

typedef struct {
    int start;   /* offset del primo byte del match */
    int len;     /* lunghezza del match in byte */
    int line;    /* riga 1-based */
    int col;     /* colonna 1-based (in byte dalla riga) */
} gmb_ide_hit_t;

/* Numero di righe (un testo vuoto è 1 riga; "\n" è 2). */
int  gmb_ide_text_line_count(const char* text);

/* Offset del primo byte della riga `line` (1-based, limitata a [1, line_count]). */
int  gmb_ide_text_line_offset(const char* text, int line);

/* Riga/colonna 1-based di un offset (offset fuori range → clamp sull'ultima posizione). */
void gmb_ide_text_linecol(const char* text, int off, int* line, int* col);

/* Prima occorrenza di `term` da `from` in avanti. 1 = trovata (hit compilata), 0 = no.
 * `from` fuori range viene limitato; con GMB_IDE_FIND_WRAP si riparte da 0. */
int  gmb_ide_text_find(const char* text, const char* term, int from, int flags,
                       gmb_ide_hit_t* hit);

/* Prima occorrenza che TERMINA entro `from` (ricerca all'indietro). Stessa convenzione. */
int  gmb_ide_text_find_back(const char* text, const char* term, int from, int flags,
                            gmb_ide_hit_t* hit);

/* Tutte le occorrenze di `term` nel testo, dalla prima all'ultima, senza
 * sovrapposizioni. Riempie `out` fino a `cap` hit e ritorna il TOTALE trovato
 * (anche se maggiore di `cap`): l'host disegna le prime `cap`, il conteggio resta
 * giusto. `out` può essere NULL (solo conteggio). GMB_IDE_FIND_WRAP è ignorato
 * (qui si enumera, non si cerca in ciclo); term vuoto → 0. */
int  gmb_ide_text_find_all(const char* text, const char* term, int flags,
                           gmb_ide_hit_t* out, int cap);

/* Sostituisce `term` con `repl`: la prima occorrenza (`all` = 0) o tutte (`all` != 0).
 * Scrive il testo risultante in `out` (troncato se non ci sta) e conta i rimpiazzi.
 * Ritorna la lunghezza scritta, -1 su argomenti non validi. */
int  gmb_ide_text_replace(char* out, int cap, const char* text,
                          const char* term, const char* repl,
                          int flags, int all, int* count);

#ifdef __cplusplus
}
#endif

#endif /* GMB_IDE_SEARCH_H */
