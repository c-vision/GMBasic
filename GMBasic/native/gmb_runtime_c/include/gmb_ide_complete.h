/* ============================================================================
 * gmb_ide_complete.h — IntelliSense minimale (parole, controlli, gestori).
 *
 * La logica è UNA (questo modulo) e gli host fanno solo la UI: la GUI Cocoa apre
 * la lista di completamento, la TUI una barra, l'LSP `textDocument/completion`.
 * Niente stato globale nascosto: il catalogo dei controlli del form lo fornisce
 * l'host (il modello del form vive lì), il resto viene dalle liste condivise
 * dell'evidenziazione (`gmb_ide_syntax.c`) e dal catalogo eventi (`gmb_ide_events.c`).
 *
 * Convenzioni:
 *   - i risultati sono una lista separata da ';' (come `gmb_ide_complete`);
 *   - `prefix` vuoto = tutte le parole (l'host può limitare la lista);
 *   - il confronto sul prefisso è case-insensitive, l'ordine è alfabetico;
 *   - `out` è sempre NUL-terminata, `cap` > 0.
 * ============================================================================ */
#ifndef GMB_IDE_COMPLETE_H
#define GMB_IDE_COMPLETE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Catalogo dei controlli del form: "Nome:Tipo;Nome:Tipo". Il tipo può avere il
 * prefisso "VB." (ignorato). `NULL`/"" svuota il catalogo. Ritorna il numero di
 * controlli registrati (-1 su argomenti non validi).
 *
 * L'host lo registra PRIMA di chiedere i candidati: due editor nello stesso processo
 * (finestra codice + editor sorgente) così usano sempre il proprio catalogo. */
int gmb_ide_complete_controls(const char* spec);

/* Controlli registrati (per i test/diagnostica). */
int gmb_ide_complete_control_count(void);
const char* gmb_ide_complete_control_at(int i);   /* NULL fuori range */

/* Candidati per il completamento di `prefix` ("" = tutti), in ordine alfabetico:
 * parole chiave, tipi, funzioni/builtin, costanti (liste condivise), identificatori
 * dichiarati in `text` (Dim/Private/Public/Sub/Function/Property/Const/Type/Enum),
 * nomi dei controlli e gestori "<Controllo>_<Evento>". Ritorna la lunghezza scritta. */
int gmb_ide_complete_candidates(const char* text, const char* prefix, char* out, int cap);

/* Contesto al cursore: se il cursore è dopo "Oggetto." (o dentro "Oggetto.pre"),
 * `qualifier` riceve l'oggetto e `prefix` la parola parziale; altrimenti `qualifier`
 * resta vuoto e `prefix` è la parola sotto il cursore. Ritorna 1 se c'è un qualifier. */
int gmb_ide_complete_context(const char* text, int caret,
                             char* qualifier, int qcap, char* prefix, int pcap);

/* Identificatore SOTTO il cursore: la parola INTERA (non solo il prefisso digitato),
 * cioe' il simbolo su cui sta il caret — e' quello che il rename rinomina. Un numero non
 * e' un identificatore. Ritorna la lunghezza scritta, 0 se il cursore non tocca parole. */
int gmb_ide_word_at(const char* text, int caret, char* out, int cap);

/* Membri VB6 del tipo di controllo ("TextBox", "VB.Form", ...), filtrati per `prefix`.
 * Tipo sconosciuto → membri comuni a tutti i controlli. Ritorna la lunghezza scritta. */
int gmb_ide_complete_members(const char* type, const char* prefix, char* out, int cap);

/* Come `gmb_ide_complete_members`, ma `object` è il NOME di un controllo del catalogo
 * (il tipo si risolve lì). Nome sconosciuto → membri comuni. */
int gmb_ide_complete_members_of(const char* object, const char* prefix, char* out, int cap);

#ifdef __cplusplus
}
#endif

#endif /* GMB_IDE_COMPLETE_H */
