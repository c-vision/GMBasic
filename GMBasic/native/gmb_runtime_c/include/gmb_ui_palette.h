/* ============================================================================
 * gmb_ui_palette.h — COMMAND PALETTE (overlay di comandi cercabili).
 *
 * Una palette stile editor: il programma registra delle AZIONI (id, titolo,
 * scorciatoia, categoria) e l'utente apre l'overlay, scrive qualche lettera e
 * sceglie. Non è un controllo BASIC: come l'inspector è un overlay del frame,
 * non entra nei registri, non prende il fuoco dei controlli e non genera eventi.
 *
 * L'ESECUZIONE di un'azione è l'unico punto che tocca il programma, e passa dal
 * GPM: `gmb_palette_pump()` (chiamata dal frame) accoda l'azione scelta e la
 * esegue con `gmb_task_spawn` — mai inline nel thread che ha letto il tasto.
 * Senza scheduler attivo (programma lineare) l'azione viene eseguita sul posto
 * subito dopo il frame: è comunque il programma, non un thread esterno.
 *
 *     gmb_palette_register("file.save", "Salva il documento", "Ctrl+S", "File");
 *     gmb_palette_open();                      ' Ctrl+K
 *     gmb_palette_set_runner(fn, ctx);         ' chi esegue le azioni
 *     gmb_palette_key(key);                    ' dentro il loop di input
 *     gmb_palette_pump();                      ' a ogni frame
 *
 * Il FILTRO è deterministico e verificabile headless: `gmb_palette_results()`
 * dà l'elenco filtrato in ordine di pertinenza (prefisso sul titolo, poi
 * parole del titolo, poi scorciatoia/categoria).
 * ============================================================================ */
#ifndef GMB_UI_PALETTE_H
#define GMB_UI_PALETTE_H

#include "gmb_tui.h"   /* gmb_screen_buffer_t */

#ifdef __cplusplus
extern "C" {
#endif

#define GMB_PALETTE_MAX       96   /* > catalogo IDE (65): nessun comando troncato */
#define GMB_PALETTE_ROW_MAX   96   /* caratteri di una riga dell'elenco */
#define GMB_PALETTE_QUERY_MAX 64
#define GMB_PALETTE_MAXROWS   12

/* Registro delle azioni (una per id; registrare di nuovo lo stesso id lo aggiorna). */
int  gmb_palette_register(const char* id, const char* title,
                          const char* shortcut, const char* category);
int  gmb_palette_count(void);
void gmb_palette_clear(void);

/* Varianti con argomenti opzionali (le usa l'emitter C per `PALETTE ADD` a 2/3 campi). */
int  gmb_palette_register3(const char* id, const char* title, const char* shortcut);
int  gmb_palette_register4(const char* id, const char* title, const char* shortcut, const char* category);

/* Overlay aperto/chiuso. `open` azzera la query e la selezione. */
void gmb_palette_open(void);
void gmb_palette_close(void);
int  gmb_palette_is_open(void);

/* Testo di ricerca: append (un carattere o una stringa), backspace, reset. */
void gmb_palette_type(const char* text);
void gmb_palette_backspace(void);
void gmb_palette_set_query(const char* text);
const char* gmb_palette_query(void);

/* Sposta la selezione nell'elenco filtrato (posizioni negative fanno il giro). */
void gmb_palette_move(int delta);
int  gmb_palette_selected(void);
void gmb_palette_set_selected(int idx);

/* Tasto: 1 se consumato dalla palette (ESC, frecce, Enter, Backspace, caratteri).
 * 0 se il tasto non è della palette (overlay chiuso). Enter esegue la selezione. */
int  gmb_palette_key(int key);

/* `KEY` in un programma lineare (nessun frame che pompi): esegue l'azione appena scelta
 * con il runner fissato da `PALETTE RUN CALL`, subito in coda all'istruzione stessa.
 * Ritorna 1 se un'azione è stata eseguita, 0 se non ce n'era. */
long gmb_palette_run_pending(void);

/* Elenco filtrato: indice dell'azione in `out` (fino a `cap`), ritorna quante.
 * Ordine: titolo che inizia con la query, poi contenga la query, poi categoria/
 * scorciatoia; a pari merito l'ordine di registrazione. Query vuota = tutte. */
int  gmb_palette_results(int* out, int cap);

/* Esecutore delle azioni: chiamato (dal GPM) con l'azione scelta. */
typedef void (*gmb_palette_runner_t)(const char* id, void* ctx);
void gmb_palette_set_runner(gmb_palette_runner_t fn, void* ctx);

/* Runner delle gambe MANAGED (IL, PCodeVM): il C# non può passare un function pointer,
 * passa un id stabile di SUB/funzione; l'esecuzione avviene SEMPRE nel GPM del C# (hook
 * registrato dal client, null-safe: senza hook la palette resta senza esecutore). Non è
 * il C che chiama nel C#: è il runtime CONDIVISO che il managed usa come sua libreria. */
int  gmb_palette_runner_bind(const char* sub_id);

/* Hook registrato dal CLIENT managed (null-safe, opzionale): riceve l'ID DELL'AZIONE
 * scelta quando la palette la esegue (nel pump del GPM o nell'istruzione del programma
 * lineare). Quale SUB eseguirla lo sa la gamba managed. La dipendenza resta
 * monodirezionale: il managed opta-in passando la funzione, il C procede anche senza. */
typedef void (*gmb_palette_managed_hook_t)(const char* action_id);
void gmb_palette_set_managed_hook(gmb_palette_managed_hook_t fn);

/* PALETTE <verbo> con argomenti generici: UNA implementazione per le 4 gambe.
 *   gmb_palette_command_n("ADD", args, n, is_str)      → gmb_palette_register*
 *   gmb_palette_command_n("CLEAR"|"OPEN"|"CLOSE", …)   → registro/overlay
 *   gmb_palette_command_n("TYPE", args, n, is_str)     → query
 *   gmb_palette_command_n("KEY", args, n, is_str)      → gmb_palette_key
 *   gmb_palette_command_n("RUN", [CALL, nome], …)      → gmb_palette_runner_bind
 * `is_str[i]` dice se args[i] è una stringa (altrimenti è un numero). Ritorna l'indice
 * del verbo riconosciuto (>=0) o -1. */
int  gmb_palette_command_n(const char* verb, const char* const* sargs, const double* dargs,
                           int n, const unsigned char* is_str);

/* Overlay abilitato dal programma (emesso dal driver per `PALETTE …`): il frame live
 * disegna la palette e pompa le azioni. 0 = disabilitato (default: headless/test). */
void gmb_ui_palette_wire(int on);
int  gmb_ui_palette_wired(void);

/* «Il programma ha un frame che pompa» (un controllo è entrato nel frame): le azioni
 * scelte da `PALETTE KEY` le esegue il pump del frame, non l'istruzione del tasto. */
void gmb_palette_note_frame(void);
int  gmb_palette_frame_pumps(void);

/* Esegue l'azione selezionata. Se lo scheduler GPM è attivo la esegue come TASK
 * (e ritorna subito); altrimenti la accoda in modo che `pump` la esegua subito. */
void gmb_palette_run_selected(void);

/* Chiamata dal frame: esegue un'azione accodata (fuori dal percorso del tasto). */
void gmb_palette_pump(void);

/* Azione scelta ma non ancora eseguita (id), 1 se c'era. Serve al programma lineare
 * delle gambe managed: senza frame che pompi, il programma preleva e esegue l'azione
 * (mai un thread esterno, e mai dentro il percorso del tasto `PALETTE KEY`). */
int  gmb_palette_take_action(char* out, int cap);

/* Testo dell'overlay (righe separate da '\n'), anche senza disegnare: è la parte
 * verificabile in modo deterministico da un selfcheck. */
int  gmb_palette_lines(char* out, int cap);

/* Disegno: TUI a celle o percorso grafico (pixel). */
void gmb_palette_draw_cells(gmb_screen_buffer_t* b);
void gmb_palette_draw_pixels(void);

#ifdef __cplusplus
}
#endif
#endif /* GMB_UI_PALETTE_H */