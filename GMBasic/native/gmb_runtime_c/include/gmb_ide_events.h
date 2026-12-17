/* ============================================================================
 * gmb_ide_events.h — eventi VB6 dei controlli e stub dei gestori (logica UNA).
 *
 * La conoscenza "quali eventi ha un VB.TextBox e qual è quello di default" sta qui,
 * non negli host: la finestra di codice della GUI popola la combo delle procedure e
 * crea lo stub del gestore chiamando queste funzioni; un altro host (TUI, LSP) può
 * fare lo stesso senza duplicare il catalogo.
 *
 * Convenzioni:
 *   - `type` = tipo del controllo come nel modello ("VB.TextBox", "TextBox", "Form");
 *     il confronto è case-insensitive, il prefisso "VB." è opzionale;
 *   - tipo sconosciuto (o NULL) → eventi comuni a tutti i controlli;
 *   - i nomi restituiti sono statici (non vanno liberati).
 * ============================================================================ */
#ifndef GMB_IDE_EVENTS_H
#define GMB_IDE_EVENTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Numero di eventi del tipo (>= 1: il catalogo comune non è mai vuoto). */
int gmb_ide_event_count(const char* type);

/* Nome VB6 dell'i-esimo evento, nell'ordine del designer (il default è il primo).
 * NULL se `i` è fuori range. */
const char* gmb_ide_event_at(const char* type, int i);

/* Evento di default del tipo (Click, Change, Timer, Load). */
const char* gmb_ide_event_default(const char* type);

/* Nome del gestore "<control>_<Event>". Con `control` vuoto resta solo l'evento.
 * Ritorna la lunghezza scritta in `out`, -1 su argomenti non validi. */
int gmb_ide_handler_name(const char* control, const char* event, char* out, int cap);

/* Offset nel testo del gestore "Sub <control>_<event>", -1 se non c'è (o argomenti non
 * validi). Confronto case-insensitive; accetta "Private "/"Public " e gli spazi prima
 * della parentesi, come il codice scritto a mano. */
int gmb_ide_handler_find(const char* text, const char* control, const char* event);

/* Testo aggiornato con lo stub del gestore. Se il gestore manca lo aggiunge in fondo
 * ("Private Sub X_Y()" + riga vuota + "End Sub" + newline); se c'è non tocca il testo.
 * `*cursor` = offset nel testo risultante dove va il cursore (subito dopo la firma),
 * `*added` = 1 se lo stub è stato aggiunto. Ritorna la lunghezza scritta in `out`,
 * -1 su argomenti non validi. */
int gmb_ide_handler_insert(char* out, int cap, const char* text,
                           const char* control, const char* event,
                           int* cursor, int* added);

#ifdef __cplusplus
}
#endif

#endif /* GMB_IDE_EVENTS_H */
