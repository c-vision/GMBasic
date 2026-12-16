/* ============================================================================
 * gmb_ide_cmd.h — Registro dei comandi dell'IDE ("tutto è un comando").
 *
 * Un solo catalogo, tre host: GUI (GMBasicIDE, Cocoa), TUI (GMBasicTuiIDE, BASIC
 * via FFI `gmb_idef_cmd*`) e LSP (VS Code). Un comando ha:
 *
 *   id     "area.verbo_oggetto" — stabile: è la chiave che l'utente lega a un tasto
 *   title  "Categoria: Nome" (la palette mostra `Nome`, i menu raggruppano per categoria)
 *   keys   scorciatoia predefinita, solo TESTO di visualizzazione ("cmd+shift+p");
 *          la risoluzione dei tasti sta nell'host (vedi nota in fondo)
 *   when   clausole di contesto richieste: token separati da spazio, "!" = negato
 *          (es. "editor_focus !read_only"). Stringa vuota = sempre disponibile.
 *   kind   GMB_IDE_CMD_APP (nessun contesto) / WINDOW (serve una finestra) /
 *          TEXT (serve un editor di testo)
 *   doc    una riga di descrizione (dettaglio della palette)
 *
 * L'AZIONE non è nel catalogo: l'host registra un handler per id
 * (`gmb_ide_cmd_set_handler`). I comandi di TESTO puro (commenta, indent,
 * ordina righe, ...) sono invece implementati qui (`gmb_ide_cmd_text_apply`) e
 * non richiedono handler: qualunque host li applica al proprio buffer, in un
 * solo passo di undo.
 *
 * Argomenti: stringa piatta "chiave=valore;chiave=valore" (sottoinsieme
 * serializzabile di JSON, senza escape). Chiavi note:
 *   from, to  righe 0-based INCLUSE (default: tutto il documento)
 *   tab       spazi per livello di indent (default 2)
 *   kind      tipo di snippet per `edit.snippet` (SUB/FUNCTION/FOR/...)
 *   name      simbolo per i comandi che ne hanno bisogno (rename, goto)
 * ============================================================================ */
#ifndef GMB_IDE_CMD_H
#define GMB_IDE_CMD_H

#include <stdbool.h>
#include "gmb_ide.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GMB_IDE_CMD_MAX_HANDLERS 64

/* kind */
enum { GMB_IDE_CMD_APP = 0, GMB_IDE_CMD_WINDOW, GMB_IDE_CMD_TEXT };

typedef struct gmb_ide_cmd {
    const char* id;
    const char* title;      /* "Categoria: Nome" */
    const char* keys;       /* testo di visualizzazione, "" se nessuna */
    const char* when;       /* "editor_focus !read_only", "" = sempre */
    int         kind;       /* GMB_IDE_CMD_* */
    const char* doc;        /* una riga */
} gmb_ide_cmd_t;

/* Handler dell'host: riceve gli args e scrive il risultato (testo) in `out`.
 * Ritorna la lunghezza scritta (>=0) oppure <0 su errore. */
typedef int (*gmb_ide_cmd_fn)(void* ctx, const char* args, char* out, int cap);

/* ---- catalogo (statico, in sola lettura) ---- */
int gmb_ide_cmd_count(void);
const gmb_ide_cmd_t* gmb_ide_cmd_at(int i);
const gmb_ide_cmd_t* gmb_ide_cmd_find(const char* id);

/* ---- contesto e filtro ---- */
/* true se tutte le clausole di `when` sono soddisfatte da `when_keys`
 * (chiavi vere, separate da spazio). */
bool gmb_ide_cmd_when_ok(const char* when, const char* when_keys);
/* Punteggio fuzzy: 0 = nessun match; più alto = match migliore. */
int  gmb_ide_cmd_fuzzy_score(const char* pattern, const char* text);
/* Filtra il catalogo per `query` (sottosequenza su id+titolo) e per contesto.
 * Scrive righe "id\ttitle\tkeys\t0|1\n" ordinate per punteggio.
 * Ritorna il numero di comandi scritti. */
int  gmb_ide_cmd_filter(const char* query, const char* when_keys, char* out, int cap);

/* ---- keymap (derivata dal catalogo: `keys` è l'UNICA sorgente) ----
 * Nessun host tiene una tabella di tasti propria: la chiave è `keys` nel
 * catalogo, quindi una scorciatoia si cambia in un punto solo e GUI/TUI/LSP
 * restano d'accordo. */
/* Forma canonica "ctrl+alt+shift+cmd+<tasto>": minuscole, sinonimi risolti
 * (command/meta -> cmd, option -> alt, control -> ctrl, escape -> esc, ...),
 * ordine dei modificatori fisso. Ritorna la lunghezza scritta, -1 se il buffer
 * è troppo piccolo, 0 se non c'è alcun tasto. */
int gmb_ide_key_normalize(const char* key, char* out, int cap);
/* Id del comando legato a `key` nel contesto `when_keys`, NULL se libero.
 * Se più comandi condividono il tasto vince quello con il `when` più
 * specifico (più clausole); a parità, l'ordine del catalogo. */
const char* gmb_ide_key_lookup(const char* key, const char* when_keys);
/* Tasto (testo di visualizzazione) di un comando; "" se non ne ha. */
const char* gmb_ide_key_for(const char* id);
/* Ambiguità reali: stesso tasto su più comandi con lo STESSO `when`.
 * Scrive righe "tasto\tid1\tid2\n"; ritorna il numero di tasti ambigui. */
int gmb_ide_key_conflicts(char* out, int cap);

/* ---- dispatch ---- */
int  gmb_ide_cmd_set_handler(const char* id, gmb_ide_cmd_fn fn, void* ctx);
/* Invoca un comando. Se non c'è handler ma è un comando di testo, applica la
 * trasformazione al documento attivo di gmb_ide_static() e ne scrive il testo.
 * Ritorna la lunghezza scritta; -1 id sconosciuto, -2 nessun handler. */
int  gmb_ide_cmd_invoke(const char* id, const char* args, char* out, int cap);

/* ---- comandi di testo puri (nessuno stato: solo input -> output) ---- */
bool gmb_ide_cmd_is_text(const char* id);
int  gmb_ide_cmd_text_apply(const char* id, const char* text, const char* args,
                            char* out, int cap);

/* ---- wrapper FFI-friendly (DECLARE ... LIB "gmb_gfx" da BASIC) ----
 * Operano su un buffer statico condiviso, valido fino alla chiamata successiva. */
const char* gmb_idef_cmdlist(void);
const char* gmb_idef_cmdfilter(const char* query, const char* when_keys);
const char* gmb_idef_cmdfind(const char* id);
const char* gmb_idef_cmdinvoke(const char* id, const char* args);
int         gmb_idef_cmdrc(void);   /* codice dell'ultima gmb_idef_cmdinvoke */

/* keymap e fuzzy per gli host che non possono chiamare il C direttamente
 * (TUI in BASIC): stessi buffer statici, validi fino alla chiamata successiva. */
int         gmb_idef_fuzzy(const char* pattern, const char* text);
const char* gmb_idef_keynormalize(const char* key);
const char* gmb_idef_keylookup(const char* key, const char* when_keys);
const char* gmb_idef_keyfor(const char* id);
const char* gmb_idef_keyconflicts(void);

#ifdef __cplusplus
}
#endif
#endif /* GMB_IDE_CMD_H */
