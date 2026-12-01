/* ============================================================================
 * gmb_input_field.h — motore dei CAMPI D'INGRESSO (`INPUT` a campi).
 *
 * Regole PURE e DETERMINISTICHE dei quattro campi del riferimento (text, mask,
 * currency, date): nessuna UI, nessuna SDL, nessun buffer di display. Le usano
 *   - il loop `@GET`/`READ` (`gmb_read.c`), che convalida il testo confermato;
 *   - le letture `FIELD.TEXT/MASK/MONEY/DATE` del linguaggio (quattro gambe).
 * Un solo motore, una sola copia (§0bis): il runtime condiviso.
 *
 * Contratto delle funzioni: ricevono il testo digitato e rendono il testo
 * NORMALIZZATO in un buffer statico del motore; se il campo non è accettabile
 * rendono "" (stringa vuota) e il MOTIVO resta in gmb_input_rules_error().
 * Un esito vuoto non è mai muto: il motivo è sempre dichiarato.
 *
 * Il linguaggio è single-thread (GPM): i due buffer statici sono per processo e
 * chi chiama COPIA subito il risultato (gmb_string_alloc / gmb_str_cstr), quindi
 * due letture nella stessa espressione non si sovrascrivono.
 * ========================================================================== */
#ifndef GMB_INPUT_FIELD_H
#define GMB_INPUT_FIELD_H

#ifdef __cplusplus
extern "C" {
#endif

/* TEXT: tiene solo i caratteri contenuti in `allowed` (NULL o "" = tutti) e
 * verifica la lunghezza in [minlen, maxlen] (maxlen <= 0 = nessun massimo).
 * Es.: gmb_input_rules_text("Ada!", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz", 2, 10)
 *      -> "Ada". */
const char* gmb_input_rules_text(const char* text, const char* allowed, int minlen, int maxlen);

/* MASK: maschera posizionale. Segnaposto:
 *   '9'/'#' cifra, 'A'/'!' lettera (maiuscola), 'a' lettera (minuscola),
 *   'X' alfanumerico (maiuscolo), '*' qualunque carattere.
 * Ogni altro carattere della maschera è un LETTERALE: se il testo digitato ha
 * quel carattere viene consumato, altrimenti il letterale è inserito d'ufficio.
 * Testo più lungo della maschera o carattere non ammesso in una posizione =
 * rifiuto con motivo. Maschera vuota = nessun vincolo (il testo passa com'e'). */
const char* gmb_input_rules_mask(const char* text, const char* mask);

/* MONEY: importo con `decimals` decimali. Virgola e punto valgono entrambi da
 * separatore; l'ULTIMO separatore è decimale se ha <= `decimals` cifre dopo,
 * altrimenti è di gruppo se ne ha esattamente 3, altrimenti è un errore. I
 * separatori di gruppo sono rimossi. Esito con punto decimale e parte intera
 * senza zeri iniziali ("1234.50"); decimals = 0 rende un intero ("1235"). */
const char* gmb_input_rules_money(const char* text, int decimals);

/* DATE: accetta gg/mm/aaaa, gg-mm-aa, gg.mm.aaaa (e la forma anno-prima
 * aaaa-mm-gg). `century` != 0 esige/rende l'anno a 4 cifre (un anno a 2 cifre
 * diventa 20xx per yy <= 30, altrimenti 19xx); `century` == 0 rende l'anno a
 * 2 cifre. Giorno/mese/anno sono validati sul calendario (anni bisestili). */
const char* gmb_input_rules_date(const char* text, int century);

/* Motivo dell'ultimo rifiuto ("" se l'ultima regola ha accettato). */
const char* gmb_input_rules_error(void);

#ifdef __cplusplus
}
#endif

#endif /* GMB_INPUT_FIELD_H */
