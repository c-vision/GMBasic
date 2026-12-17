/* gmb_ide_syntax.h — evidenziazione sintattica BASIC: logica UNA, host vari.
 *
 * Il tokenizzatore vive qui (runtime C condiviso): la GUI applica i colori con
 * NSTextStorage, la TUI con le celle del CodeArea. Gli host NON duplicano le liste
 * (parole chiave, tipi, funzioni, costanti) ne' la scansione di commenti/stringhe/
 * numeri: chiedono le classi a questo modulo.
 *
 * Le classi sono un valore STABILE: un host puo' mapparle sui propri colori senza
 * dipendere dall'ordine interno delle liste.
 */
#ifndef GMB_IDE_SYNTAX_H
#define GMB_IDE_SYNTAX_H

#include <stddef.h>

typedef enum {
    GMB_IDE_SYN_DEFAULT = 0,   /* identificatore/testo normale */
    GMB_IDE_SYN_COMMENT,       /* ' ... oppure Rem ... a inizio riga */
    GMB_IDE_SYN_STRING,        /* "..." con escape "" */
    GMB_IDE_SYN_KEYWORD,       /* Sub, If, For, End, ... */
    GMB_IDE_SYN_TYPE,          /* Integer, Long, String, ... */
    GMB_IDE_SYN_NUMBER,        /* 123, 1.5, 1e-3, &HFF */
    GMB_IDE_SYN_FUNCTION,      /* funzione/builtin o identificatore seguito da '(' */
    GMB_IDE_SYN_OPERATOR,      /* = < > + - * / \ ^ & */
    GMB_IDE_SYN_CONSTANT       /* vb*, ad* */
} gmb_ide_syn_class_t;

typedef struct {
    size_t start;   /* offset in byte nel testo passato */
    size_t len;     /* lunghezza in byte */
    int cls;        /* gmb_ide_syn_class_t */
} gmb_ide_syn_span_t;

typedef struct {
    gmb_ide_syn_span_t *items;
    size_t count;
    size_t cap;
} gmb_ide_syn_spans_t;

/* Inizializza/libera la lista. `gmb_ide_syntax_spans` riusa la capacita' gia'
 * allocata (count azzerato a ogni chiamata): l'host puo' tenere una lista di
 * lavoro e ripassarla a ogni riga/frame senza riallocare. */
void gmb_ide_syn_init(gmb_ide_syn_spans_t *spans);
void gmb_ide_syn_free(gmb_ide_syn_spans_t *spans);

/* Classifica `text[0..len)` e riempie `out` con gli span NON di default.
 * Ritorna 1 su successo, 0 su memoria esaurita (in quel caso `out` resta
 * coerente: count azzerato). */
int gmb_ide_syntax_spans(const char *text, size_t len, gmb_ide_syn_spans_t *out);

/* Classi per CARATTERE di una singola riga: out_cls[i] = classe di line[i]
 * (0 = default), per i primi `cap` caratteri. In BASIC commenti e stringhe non
 * attraversano il fine riga, quindi la riga e' l'unita' giusta per la TUI.
 * Ritorna il numero di caratteri classificati. Usa un buffer di lavoro statico
 * interno (chiamare dal thread che disegna; il runtime TUI e' single-thread). */
int gmb_ide_syntax_line(const char *line, int len, unsigned char *out_cls, int cap);

/* Classe di una singola parola (per chi vuole colorare un identificatore gia'
 * isolato, es. una lista di parole chiave aggiunte dall'app). */
int gmb_ide_syntax_word_class(const char *word, size_t len);

/* Catalogo delle parole per classe (KEYWORD/TYPE/FUNCTION/CONSTANT): la stessa lista
 * dell'evidenziazione, così il completamento non duplica le parole negli host.
 * `gmb_ide_syntax_word_at` ritorna NULL fuori range (o per DEFAULT). */
int gmb_ide_syntax_word_count(int cls);
const char *gmb_ide_syntax_word_at(int cls, int i);

#endif /* GMB_IDE_SYNTAX_H */
