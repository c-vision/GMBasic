/* ============================================================================
 * gmb_ide_indent.h — rientro del codice BASIC, condiviso fra gli host.
 *
 * La regola è UNA (questo modulo): la GUI la applica al Return/Tab, la TUI dentro
 * il CodeArea quando `auto_indent` è acceso. Niente stato globale.
 *
 * Convenzioni:
 *   - il rientro si misura in SPAZI (un TAB iniziale vale GMB_IDE_INDENT_UNIT);
 *   - le righe sono 1-based nelle funzioni che prendono un intervallo;
 *   - un commento (`'` o `REM`) non apre e non chiude blocchi.
 * ============================================================================ */
#ifndef GMB_IDE_INDENT_H
#define GMB_IDE_INDENT_H

#ifdef __cplusplus
extern "C" {
#endif

/* Un livello di rientro: 4 spazi, come l'editor VB6. */
#define GMB_IDE_INDENT_UNIT 4

/* Rientro corrente della riga, in spazi (tab = GMB_IDE_INDENT_UNIT). */
int gmb_ide_indent_width(const char* line);

/* Effetto della riga sul blocco: +1 apre (`Sub`, `If ... Then`, `For`, `Do`,
 * `Select Case`, `With`, `Type`, `Enum`, `While`, `Property`, `Namespace`),
 * -1 chiude o riapre un ramo (`End ...`, `Next`, `Loop`, `Wend`, `Else`,
 * `ElseIf`, `Case`, `Catch`, `Finally`), 0 neutro. */
int gmb_ide_block_delta(const char* line);

/* Rientro che QUESTA riga dovrebbe avere: solo i chiudenti vengono riportati
 * indietro di un livello. Ritorna -1 quando la riga va lasciata com'è. */
int gmb_ide_indent_for_line(const char* line, int unit);

/* Rientro della riga SUCCESSIVA (quella che nasce dal Return): il corpo di un
 * blocco va un livello dentro, `Else`/`Case`/`Catch`/`Finally` rientrano il ramo,
 * un chiudente resta al livello della riga. Mai negativo. */
int gmb_ide_indent_after(const char* line, int unit);

/* Riscrive in `out` (cap) il testo con le righe [first, last] (1-based) spostate
 * di `delta` livelli (positivo = più dentro). Ritorna la lunghezza scritta, -1
 * su argomenti non validi. Le righe fuori dall'intervallo restano identiche. */
int gmb_ide_shift_indent(char* out, int cap, const char* text,
                         int first, int last, int delta, int unit);

#ifdef __cplusplus
}
#endif

#endif /* GMB_IDE_INDENT_H */
