/* ============================================================================
 * gmb_ide_tasks.h — task list dai commenti (TODO/FIXME/HACK).
 *
 * La scansione e' UNA (questo modulo) e gli host mostrano solo la lista: la GUI
 * la disegna in una finestra, la TUI in una barra, l'LSP potrebbe esporla come
 * diagnostica. Si guardano SOLO i commenti (`' ...` oppure una riga che comincia
 * con `Rem `): un identificatore `TODO` nel codice non e' un task.
 * ============================================================================ */
#ifndef GMB_IDE_TASKS_H
#define GMB_IDE_TASKS_H

#ifdef __cplusplus
extern "C" {
#endif

#define GMB_IDE_TASK_TEXT_MAX 120   /* testo del task (senza il marker) */
#define GMB_IDE_TASK_MARK_MAX 12    /* "TODO" / "FIXME" / "HACK" + NUL */

typedef struct {
    int line;                        /* 1-based */
    int column;                      /* 1-based, posizione del marker nella riga */
    char marker[GMB_IDE_TASK_MARK_MAX];
    char text[GMB_IDE_TASK_TEXT_MAX];
} gmb_ide_task_t;

/* Scansiona `text` e scrive fino a `cap` task in `out` (in ordine di riga).
 * Ritorna il numero scritto; 0 per testo vuoto; -1 se `out`/`cap` non validi. */
int gmb_ide_tasks_scan(const char* text, gmb_ide_task_t* out, int cap);

/* Formattazione per la UI e i test: una riga per task, "riga: MARKER testo",
 * separate da '\n'. Ritorna la lunghezza scritta (0 se nessun task). */
int gmb_ide_tasks_format(const gmb_ide_task_t* tasks, int count, char* out, int cap);

#ifdef __cplusplus
}
#endif

#endif /* GMB_IDE_TASKS_H */
