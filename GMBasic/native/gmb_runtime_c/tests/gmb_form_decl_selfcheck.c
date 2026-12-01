/* ============================================================================
 * gmb_form_decl_selfcheck.c — P7 blocco 7: UI dichiarativa.
 *
 * Verifica il contratto di include/gmb_form_decl.h: una descrizione YAML diventa
 * i controlli del form esistente (nessun secondo modello), i valori restano legati
 * al descrittore, e una descrizione sbagliata è RIFIUTATA per intero con messaggio
 * (tipo sconosciuto, nome mancante o duplicato, items/columns assenti) senza
 * registrare controlli a metà.
 *
 * Eseguito da: ctest -R gmb_form_decl_selfcheck
 * ============================================================================ */
#include "gmb_form.h"
#include "gmb_form_decl.h"

#include <stdio.h>
#include <string.h>

static int g_fails = 0;
static int g_checks = 0;
static void check(int cond, const char* what, int line)
{
    g_checks++;
    if (!cond) { printf("FAIL riga %d: %s\n", line, what); g_fails++; }
}
#define CHECK(c, w) check((c) != 0, (w), __LINE__)

static const char* k_doc =
    "title: Anagrafica\n"
    "window:\n"
    "  width: 320\n"
    "  height: 200\n"
    "  border: double\n"
    "  shadow: true\n"
    "fields:\n"
    "  - type: text\n"
    "    name: nome\n"
    "    label: Nome\n"
    "    x: 10\n"
    "    y: 10\n"
    "    width: 200\n"
    "    max_len: 40\n"
    "  - type: int\n"
    "    name: eta\n"
    "    label: Eta\n"
    "    x: 10\n"
    "    y: 40\n"
    "    min: 0\n"
    "    max: 120\n"
    "  - type: checkbox\n"
    "    name: attivo\n"
    "    label: Attivo\n"
    "    x: 10\n"
    "    y: 70\n"
    "  - type: dropdown\n"
    "    name: colore\n"
    "    x: 10\n"
    "    y: 100\n"
    "    items:\n"
    "      - rosso\n"
    "      - verde\n"
    "      - blu\n"
    "  - type: grid\n"
    "    name: righe\n"
    "    x: 10\n"
    "    y: 130\n"
    "    width: 260\n"
    "    height: 60\n"
    "    columns:\n"
    "      - header: Codice\n"
    "        width: 80\n"
    "      - header: Nome\n"
    "        width: 120\n";

/* Un documento dentro un unico nodo radice (`form:`), come nei file di config. */
static const char* k_doc_nested =
    "form:\n"
    "  title: Annidata\n"
    "  fields:\n"
    "    - type: toggle\n"
    "      name: on\n"
    "      label: On\n"
    "      x: 4\n"
    "      y: 4\n";

static const char* k_doc_bad_type =
    "title: Rotta\n"
    "fields:\n"
    "  - type: text\n"
    "    name: ok\n"
    "    x: 1\n"
    "    y: 1\n"
    "  - type: hologram\n"
    "    name: male\n"
    "    x: 1\n"
    "    y: 30\n";

static const char* k_doc_no_items =
    "title: Rotta\n"
    "fields:\n"
    "  - type: dropdown\n"
    "    name: scelta\n"
    "    x: 1\n"
    "    y: 1\n";

static const char* k_doc_dup =
    "title: Rotta\n"
    "fields:\n"
    "  - type: text\n"
    "    name: doppio\n"
    "    x: 1\n"
    "    y: 1\n"
    "  - type: text\n"
    "    name: doppio\n"
    "    x: 1\n"
    "    y: 30\n";

/* Il parser YAML del repo è semplificato: le liste sono sequenze a blocchi, non
 * flussi `[a, b]`. Un flusso vale zero voci, quindi combo/list/radio lo rifiutano
 * con il messaggio su `items` mancanti (differenza dichiarata, non silenziosa). */
static const char* k_doc_flow_items =
    "fields:\n"
    "  - type: dropdown\n"
    "    name: scelta\n"
    "    items: [rosso, verde]\n";

static const char* k_doc_noname =
    "title: Rotta\n"
    "fields:\n"
    "  - type: text\n"
    "    x: 1\n"
    "    y: 1\n";

int main(void)
{
    gmb_form_decl_t d;

    /* ---- 1. descrizione completa -> controlli del form esistente ---- */
    gmb_form_reset();
    int n = gmb_form_decl_load(k_doc, &d);
    CHECK(n == 5, "cinque campi registrati");
    CHECK(gmb_form_decl_count(&d) == 5, "il descrittore conta cinque campi");
    CHECK(strcmp(gmb_form_decl_title(&d), "Anagrafica") == 0, "titolo dalla descrizione");
    CHECK(d.cfg.window.width == 320 && d.cfg.window.height == 200, "finestra descritta e leggibile");
    CHECK(d.cfg.window.border == GMB_BORDER_DOUBLE, "bordo dichiarato");
    CHECK(d.cfg.window.shadow, "ombra dichiarata");

    CHECK(strcmp(gmb_form_decl_type(&d, 0), "text") == 0, "tipo normalizzato del primo campo");
    CHECK(strcmp(gmb_form_decl_type(&d, 1), "int") == 0, "tipo normalizzato del numero");
    CHECK(strcmp(gmb_form_decl_type(&d, 3), "combo") == 0, "dropdown -> combo");
    CHECK(strcmp(gmb_form_decl_type(&d, 4), "grid") == 0, "grid normalizzata");

    int bad = 0;
    for (int i = 0; i < 5; i++)
        if (gmb_form_decl_handle(&d, i) < 0) bad++;
    CHECK(bad == 0, "ogni campo ha un handle valido");

    /* gli handle sono quelli del registry form: l'ultimo è quello appena creato */
    CHECK(gmb_form_decl_handle(&d, 4) == gmb_control_last_handle(),
          "l'ultimo campo è l'ultimo controllo creato");

    /* ---- 2. ricerca e binding dei valori ---- */
    CHECK(gmb_form_decl_find(&d, "nome") == 0, "ricerca per nome: nome");
    CHECK(gmb_form_decl_find(&d, "colore") == 3, "ricerca per nome: colore");
    CHECK(gmb_form_decl_find(&d, "inesistente") == -1, "nome assente = -1");
    CHECK(gmb_form_decl_handle_by_name(&d, "eta") == gmb_form_decl_handle(&d, 1),
          "handle per nome coerente");
    CHECK(gmb_form_decl_handle_by_name(&d, "inesistente") == -1, "handle di nome assente = -1");

    CHECK(gmb_form_decl_value(&d, "eta") == 0.0, "valore iniziale a zero");
    CHECK(gmb_form_decl_set_value(&d, "eta", 42.0) == 1, "set_value ritorna l'indice");
    CHECK(gmb_form_decl_value(&d, "eta") == 42.0, "valore letto indietro");
    CHECK(d.values[1] == 42.0, "il double è quello legato al widget (stessa sede)");
    CHECK(gmb_form_decl_set_value(&d, "inesistente", 1.0) == -1, "set_value su nome assente = -1");

    CHECK(gmb_form_decl_text(&d, "nome")[0] == 0, "campo testo inizialmente vuoto");
    CHECK(gmb_form_decl_set_text(&d, "nome", "Ada") == 0, "set_text ritorna l'indice");
    CHECK(strcmp(gmb_form_decl_text(&d, "nome"), "Ada") == 0, "testo letto indietro");
    CHECK(gmb_form_decl_set_text(&d, "inesistente", "x") == -1, "set_text su nome assente = -1");

    /* ---- 3. descrizione annidata in un unico nodo radice ---- */
    gmb_form_reset();
    gmb_form_decl_t nested;
    CHECK(gmb_form_decl_load(k_doc_nested, &nested) == 1, "form annidata: un campo");
    CHECK(strcmp(gmb_form_decl_title(&nested), "Annidata") == 0, "titolo annidato");
    CHECK(strcmp(gmb_form_decl_type(&nested, 0), "toggle") == 0, "toggle annidato");

    /* ---- 4. descrizioni sbagliate: rifiutate per intero, con messaggio ---- */
    gmb_form_reset();
    gmb_form_decl_t bad_d;
    CHECK(gmb_form_decl_load(k_doc_bad_type, &bad_d) == -1, "tipo sconosciuto rifiutato");
    CHECK(strstr(gmb_form_decl_error(), "non riconosciuto") != NULL, "messaggio del tipo sconosciuto");
    CHECK(gmb_form_decl_count(&bad_d) == 0, "nessun controllo registrato (niente form a metà)");

    gmb_form_reset();
    CHECK(gmb_form_decl_load(k_doc_no_items, &bad_d) == -1, "dropdown senza items rifiutata");
    CHECK(strstr(gmb_form_decl_error(), "items") != NULL, "messaggio su items mancanti");
    CHECK(gmb_form_decl_count(&bad_d) == 0, "anche qui nessun controllo");

    gmb_form_reset();
    CHECK(gmb_form_decl_load(k_doc_flow_items, &bad_d) == -1, "lista a flusso rifiutata (items vuoto)");
    CHECK(strstr(gmb_form_decl_error(), "items") != NULL, "messaggio su items nel flusso");

    gmb_form_reset();
    CHECK(gmb_form_decl_load(k_doc_dup, &bad_d) == -1, "nome duplicato rifiutato");
    CHECK(strstr(gmb_form_decl_error(), "duplicato") != NULL, "messaggio sul duplicato");

    gmb_form_reset();
    CHECK(gmb_form_decl_load(k_doc_noname, &bad_d) == -1, "campo senza nome rifiutato");
    CHECK(strstr(gmb_form_decl_error(), "nome") != NULL, "messaggio sul nome mancante");

    gmb_form_reset();
    CHECK(gmb_form_decl_load("", &bad_d) == -1, "descrizione vuota rifiutata");
    CHECK(gmb_form_decl_apply(NULL, &bad_d) == -1, "descrizione nulla rifiutata");
    CHECK(gmb_form_decl_apply(&d.cfg, NULL) == -1, "descrittore nullo rifiutato");

    /* ---- 5. una seconda costruzione identica, nello stesso form ---- */
    gmb_form_reset();
    gmb_form_decl_t d2;
    CHECK(gmb_form_decl_load(k_doc, &d2) == 5, "ricostruzione identica");
    /* Il builder non azzera il form di sua iniziativa: gli handle sono quelli del
     * registry che li ha creati (form o TUI a seconda del modo), e l'ultimo campo
     * resta l'ultimo controllo creato. */
    CHECK(gmb_form_decl_handle(&d2, 4) == gmb_control_last_handle(),
          "dopo la ricostruzione l'ultimo campo è l'ultimo controllo creato");
    {
        int ok = 1;
        for (int i = 0; i < 5; i++) if (gmb_form_decl_handle(&d2, i) < 0) ok = 0;
        CHECK(ok, "ogni handle della ricostruzione è valido");
    }

    /* ---- 6. istanza "live" del linguaggio (comando FORMDECL) ---- */
    gmb_form_decl_live_clear();
    CHECK(gmb_form_decl_live_count() == 0, "live: nessuna descrizione -> count 0");
    CHECK(strcmp(gmb_form_decl_live_name(0), "") == 0, "live: nome senza descrizione = \"\"");
    CHECK(gmb_form_decl_live_handle("eta") == -1, "live: handle senza descrizione = -1");
    CHECK(gmb_form_decl_live_value("eta") == -1.0, "live: valore senza descrizione = -1");
    CHECK(gmb_form_decl_live_set_value("eta", 1.0) == -1, "live: SET senza descrizione = -1");

    gmb_form_reset();
    CHECK(gmb_form_decl_live_load(k_doc) == 5, "live: LOAD registra cinque campi");
    CHECK(gmb_form_decl_live_count() == 5, "live: count 5");
    CHECK(strcmp(gmb_form_decl_live_name(1), "eta") == 0, "live: nome per indice");
    CHECK(strcmp(gmb_form_decl_live_type(1), "int") == 0, "live: tipo per indice");
    CHECK(gmb_form_decl_live_find("colore") == 3, "live: find per nome");
    CHECK(gmb_form_decl_live_handle("colore") == gmb_form_decl_live_handle("colore"),
          "live: handle stabile per nome");
    CHECK(gmb_form_decl_live_set_value("eta", 42.0) == 1, "live: SET scrive il double");
    CHECK(gmb_form_decl_live_value("eta") == 42.0, "live: VALUE rilegge il double");
    CHECK(gmb_form_decl_live_set_text("nome", "Ada") == 0, "live: PUT scrive il testo");
    CHECK(strcmp(gmb_form_decl_live_text("nome"), "Ada") == 0, "live: TEXT rilegge il testo");
    CHECK(gmb_form_decl_live_set_text("ignoto", "x") == -1, "live: PUT su nome assente = -1");
    CHECK(strcmp(gmb_form_decl_live_text("ignoto"), "") == 0, "live: TEXT su nome assente = \"\"");

    /* una seconda LOAD mentre la prima è viva è un errore dichiarato: i widget puntano
     * ai buffer della descrizione, riscriverli sotto sarebbe un cambio silenzioso. */
    CHECK(gmb_form_decl_live_load(k_doc) == -1, "live: seconda LOAD rifiutata");
    CHECK(strstr(gmb_form_decl_error(), "gia'") != NULL, "live: messaggio della seconda LOAD");

    gmb_form_decl_live_clear();
    CHECK(gmb_form_decl_live_count() == 0, "live: CLEAR azzera");
    CHECK(gmb_form_decl_live_value("eta") == -1.0, "live: dopo CLEAR il valore torna -1");

    printf("P7-FORM-DECL ok=%d fail=%d\n", g_checks - g_fails, g_fails);
    return g_fails == 0 ? 0 : 1;
}
