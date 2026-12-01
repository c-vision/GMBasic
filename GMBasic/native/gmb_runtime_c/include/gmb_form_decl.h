/* ============================================================================
 * gmb_form_decl.h — UI dichiarativa: una descrizione (YAML) diventa i controlli
 * del form, sopra il modello imperativo già esistente.
 *
 * P7 blocco 7 del piano 3D (§5, riga «UI dichiarativa»). Non è un secondo modello
 * di widget: `gmb_form_config_t` (gmb_tui_yaml.h) è la descrizione, i controlli
 * sono quelli di `gmb_form_add_*` (gmb_form.h). Un solo modello di controllo,
 * quindi stile, tema, layout, INTO e gli handle restano quelli di sempre.
 *
 * Contratto:
 *  - `gmb_form_decl_apply` valida TUTTA la descrizione prima di registrare un solo
 *    controllo: un tipo non riconosciuto, un nome mancante o duplicato, `items`
 *    assente su combo/list/radio, `columns` assente su grid danno -1 con messaggio
 *    in `gmb_form_decl_error()` e nessun controllo a metà (stessa regola di DESIGN).
 *  - Il tipo si sceglie dal campo `type` (case-insensitive):
 *      text|string        -> textbox (buffer di testo del descrittore, 128 byte)
 *      int|number|float    -> spinner con min/max/step (default 0..100 passo 1)
 *      checkbox|check      -> checkbox
 *      toggle|switch       -> toggle
 *      combo|combobox|dropdown|select -> dropdown con `items`
 *      list|listbox        -> listbox con `items` (serve anche l'altezza)
 *      radio               -> gruppo radio con `items`
 *      grid|table          -> grid con le intestazioni da `columns`, righe vuote
 *      progress            -> barra 0..100
 *    Un tipo vuoto vale `text` (una descrizione senza `type` è un campo di testo).
 *  - Le liste (`items`, `fields`, `columns`) sono scritte come SEQUENZE A BLOCCHI:
 *      items:
 *        - rosso
 *        - verde
 *    Il parser del repo (`gmb_yaml_parse`) non legge i flussi `[a, b]`: uno di essi
 *    vale zero voci, quindi combo/list/radio lo rifiutano con il messaggio su `items`
 *    mancanti. Differenza dichiarata, mai una lista silenziosamente vuota.
 *  - Le clausole di validazione del campo (`max_len`, `min_len`, `case`, `allowed`,
 *    `mask`, `format`, `decimals`, `century`, `frozen`, `multi_select`, `searchable`)
 *    restano NELLA descrizione e si leggono da `gmb_form_decl_config()`: questo
 *    blocco costruisce i controlli, non un validatore d'input. Applicarle qui
 *    vorrebbe dire una seconda semantica di validazione accanto a quella dei
 *    widget: non si fa (§0bis).
 *  - La finestra (`window.x/y/width/height/border/shadow`) è descritta e leggibile,
 *    ma NON ridimensiona la pagina: la dimensione della pagina ha un'unica sede
 *    (`gmb_window_resize`), e chi chiama decide se applicarla. Un builder che
 *    ridimensionasse il foglio come effetto collaterale sarebbe un secondo
 *    proprietario del layout.
 *  - I valori sono di proprietà del descrittore (`gmb_form_decl_t`): i widget sono
 *    legati a quei `double`/buffer, quindi `gmb_form_decl_t` deve vivere quanto il
 *    form. Il testo si legge/scrive con i getter/setter per nome.
 *
 * Eseguito dal selfcheck headless: tests/gmb_form_decl_selfcheck.c
 * ============================================================================ */
#ifndef GMB_FORM_DECL_H
#define GMB_FORM_DECL_H

#include "gmb_tui_yaml.h"

#ifdef __cplusplus
extern "C" {
#endif

#define GMB_FORM_DECL_MAX 16
#define GMB_FORM_DECL_TEXT 128
#define GMB_FORM_DECL_NAME 64

typedef struct gmb_form_decl {
    gmb_form_config_t cfg;                    /* descrizione completa (clausole incluse) */
    int count;                                /* campi registrati */
    int handles[GMB_FORM_DECL_MAX];           /* handle dei controlli, nell'ordine dei campi */
    double values[GMB_FORM_DECL_MAX];         /* valore numerico legato al widget */
    char texts[GMB_FORM_DECL_MAX][GMB_FORM_DECL_TEXT];  /* testo legato al textbox */
    char names[GMB_FORM_DECL_MAX][GMB_FORM_DECL_NAME];
    char types[GMB_FORM_DECL_MAX][16];        /* tipo normalizzato (minuscolo) */
} gmb_form_decl_t;

/* Costruisce i controlli della descrizione nella pagina corrente. Ritorna il numero
 * di controlli registrati, oppure -1 con il motivo in `gmb_form_decl_error()`.
 * Non azzera il form: chi vuole un form nuovo chiama prima `gmb_form_reset()`. */
int gmb_form_decl_apply(const gmb_form_config_t* cfg, gmb_form_decl_t* out);

/* Parse YAML + apply. Accetta sia un documento con le chiavi del form in radice sia
 * un documento con un solo nodo in radice che le contiene (es. `form:`). */
int gmb_form_decl_load(const char* yaml, gmb_form_decl_t* out);

/* Descrizione conservata (per le clausole non applicate ai widget) e titolo. */
const gmb_form_config_t* gmb_form_decl_config(const gmb_form_decl_t* d);
const char* gmb_form_decl_title(const gmb_form_decl_t* d);

int         gmb_form_decl_count(const gmb_form_decl_t* d);
const char* gmb_form_decl_name(const gmb_form_decl_t* d, int i);
const char* gmb_form_decl_type(const gmb_form_decl_t* d, int i);
int         gmb_form_decl_handle(const gmb_form_decl_t* d, int i);

/* Ricerca per nome: indice del campo, oppure -1. L'handle del controllo o -1. */
int gmb_form_decl_find(const gmb_form_decl_t* d, const char* name);
int gmb_form_decl_handle_by_name(const gmb_form_decl_t* d, const char* name);

double      gmb_form_decl_value(const gmb_form_decl_t* d, const char* name);
int         gmb_form_decl_set_value(gmb_form_decl_t* d, const char* name, double v);
const char* gmb_form_decl_text(const gmb_form_decl_t* d, const char* name);
int         gmb_form_decl_set_text(gmb_form_decl_t* d, const char* name, const char* s);

/* Ultimo errore (stringa vuota se l'ultima chiamata è andata a buon fine). */
const char* gmb_form_decl_error(void);

/* ----------------------------------------------------------------------------
 * Istanza "live" — la superficie BASIC (P7 blocco 7, comando FORMDECL).
 *
 * Il linguaggio non ha un tipo descrittore da passare in giro: una descrizione alla
 * volta vive nel runtime e i widget restano legati ai suoi buffer. Le funzioni qui
 * sotto sono il canale UNICO delle quattro gambe (§0bis): C99, VM/C, IL e PCode
 * chiamano queste, non una copia della semantica.
 *
 * Contratto:
 *  - `load` costruisce i controlli nella pagina corrente; se una descrizione è già
 *    viva ritorna -1 (i widget della precedente puntano ai suoi buffer: una seconda
 *    LOAD li riscriverebbe sotto). Per ricominciare si chiama `clear`.
 *  - `clear` azzera il form (`gmb_form_reset`) e dimentica la descrizione: è l'unico
 *    modo per tornare allo stato iniziale.
 *  - Le LETTURE non sollevano mai: descrizione assente, nome o indice ignoto rendono
 *    -1 (numeriche) o "" (testuali), come `LAYER`/`CANVAS` leggono -1.
 *  - Le SCRITTURE rendono -1 sul nome ignoto: la gamba lo traduce in errore BASIC
 *    catturabile (mai un comando muto).
 * ---------------------------------------------------------------------------- */
int         gmb_form_decl_live_load(const char* yaml);   /* campi registrati, -1 errore */
void        gmb_form_decl_live_clear(void);              /* form azzerato + descrizione dimenticata */
int         gmb_form_decl_live_count(void);              /* 0 se non c'è descrizione */
const char* gmb_form_decl_live_name(int i);              /* "" fuori intervallo */
const char* gmb_form_decl_live_type(int i);              /* "" fuori intervallo */
int         gmb_form_decl_live_handle(const char* name); /* -1 se assente */
int         gmb_form_decl_live_find(const char* name);   /* -1 se assente */
double      gmb_form_decl_live_value(const char* name);  /* -1 se assente */
const char* gmb_form_decl_live_text(const char* name);   /* "" se assente */
int         gmb_form_decl_live_set_value(const char* name, double v);
int         gmb_form_decl_live_set_text(const char* name, const char* s);

#ifdef __cplusplus
}
#endif

#endif /* GMB_FORM_DECL_H */
