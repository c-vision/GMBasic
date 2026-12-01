# FORMDECL — UI dichiarativa

`FORMDECL` costruisce i controlli di una finestra da una **descrizione YAML** invece che da una
sequenza di comandi imperativi. Non è un secondo modello di widget: i controlli sono quelli del
form esistente (`TEXTBOX`, `SPINNER`, `CHECKBOX`, `COMBOBOX`, `LISTBOX`, `RADIO`, `GRID`,
`PROGRESS`), quindi stile, tema, layout, eventi e handle restano quelli di sempre. La descrizione
decide solo **quali** controlli esistono; i valori restano legati ai widget e si leggono/scrivono per
nome.

Motore unico: `gmb_form_decl_*` nel runtime C condiviso (`GMBasic/native/gmb_runtime_c/src/gmb_form_decl.c`).
Tutte e quattro le gambe chiamano lo stesso codice (C99Native, VM/C, IL, PCodeVM).

---

## 1. Sintassi

Comandi (senza parentesi):

```basic
FORMDECL LOAD yaml$             ' valida TUTTA la descrizione, poi registra i controlli
FORMDECL SET nome$, valore      ' scrive il valore numerico legato al widget
FORMDECL PUT nome$, testo$      ' scrive il testo del campo
FORMDECL CLEAR                  ' azzera il form e dimentica la descrizione
```

Letture (funzioni del namespace `FORMDECL`, sempre con parentesi):

```basic
n  = FORMDECL.COUNT()           ' campi registrati
nm = FORMDECL.NAME(i)           ' nome del campo i (stringa, "" fuori intervallo)
ty = FORMDECL.TYPE(i)           ' tipo normalizzato del campo i (stringa)
h  = FORMDECL.HANDLE(nome$)     ' handle del controllo (-1 se il nome non c'è)
k  = FORMDECL.FIND(nome$)       ' indice del campo (-1 se il nome non c'è)
v  = FORMDECL.VALUE(nome$)      ' valore numerico (-1 se il nome non c'è)
s  = FORMDECL.TEXT(nome$)       ' testo del campo ("" se il nome non c'è)
```

`FORMDECL` è un **TokenKind** con la sua keyword: il dispatch è per chiave, non per grafia.

---

## 2. Parametri

### `FORMDECL LOAD yaml$`

`yaml$` è la descrizione completa (vedi §4). Il motore fa due passi, mai uno solo:

1. **valida** tipo, nome, `items` e `columns` di **ogni** campo;
2. **registra** i controlli con le factory del form.

Se il passo 1 fallisce non viene registrato **niente**: nessun form a metà. Una descrizione vuota,
un YAML non valido, un tipo sconosciuto, un nome mancante o duplicato sono errori espliciti.

Una sola descrizione è viva per processo: i widget sono legati ai buffer del descrittore, quindi una
**seconda `LOAD` senza `CLEAR` è un errore**, non una riscrittura silenziosa sotto i controlli.

### `FORMDECL SET nome$, valore`

Scrive il `double` a cui il widget è legato: è la stessa sede che il controllo legge e scrive, quindi
il valore si vede nel widget senza passaggi. Un nome assente dalla descrizione è un **errore
catturabile**, mai un comando muto.

### `FORMDECL PUT nome$, testo$`

Scrive il testo del campo. Il buffer del descrittore è di **128 byte** (127 caratteri + terminatore):
un testo più lungo viene **troncato**, non rifiutato. Nome assente = errore catturabile.

### `FORMDECL CLEAR`

Azzera il form (`gmb_form_reset`) e dimentica la descrizione: è l'unico modo per tornare allo stato
iniziale e poter caricare una nuova descrizione. **Attenzione**: `gmb_form_reset` azzera *tutto* il
form corrente, anche i controlli creati in modo imperativo (`TEXTBOX`, `BUTTON`, …). Se servono
entrambi, si costruisce prima la parte imperativa e poi si carica la descrizione.

### Letture

| Funzione | Argomento | Ritorna |
|---|---|---|
| `FORMDECL.COUNT()` | — | numero di campi registrati (0 se nessuna descrizione) |
| `FORMDECL.NAME(i)` | indice 0-based | nome del campo, `""` fuori intervallo |
| `FORMDECL.TYPE(i)` | indice 0-based | tipo normalizzato (`text`, `int`, `checkbox`, `toggle`, `combo`, `list`, `radio`, `grid`, `progress`) |
| `FORMDECL.HANDLE(nome$)` | nome | handle del controllo, `-1` se assente |
| `FORMDECL.FIND(nome$)` | nome | indice del campo, `-1` se assente |
| `FORMDECL.VALUE(nome$)` | nome | valore numerico, `-1` se assente |
| `FORMDECL.TEXT(nome$)` | nome | testo, `""` se assente |

**Canone unico** (lo stesso di `LAYER`/`CANVAS`): **leggere rende −1** (o `""`), **scrivere è un
errore**. Le letture non sollevano mai: `IF FORMDECL.FIND(nome$) < 0` è il guardiano naturale.
`VALUE` può valere legittimamente `-1`: per distinguere «assente» da «−1» si usa `FIND`.

---

## 3. Errori

Tutti gli errori sono BASIC catturabili (`ERR 5`, `ON ERROR`/`TRY`), con il messaggio del motore:

| Caso | Messaggio (esempio) |
|---|---|
| YAML non valido | `FORMDECL LOAD: YAML non valido` |
| tipo sconosciuto | `FORMDECL LOAD: campo 1: tipo "hologram" non riconosciuto` |
| nome mancante | `FORMDECL LOAD: campo 0: manca il nome (serve per legare il valore)` |
| nome duplicato | `FORMDECL LOAD: campo 1: nome "doppio" duplicato` |
| `items` assente | `FORMDECL LOAD: campo 0 (scelta): il tipo combo richiede items` |
| `columns` assente | `FORMDECL LOAD: campo 0 (righe): il tipo grid richiede columns` |
| `max` < `min` | `FORMDECL LOAD: campo 0 (eta): max 10.00 minore di min 20.00` |
| seconda `LOAD` | `FORMDECL LOAD: descrizione gia' caricata: FORMDECL CLEAR prima di ricaricare` |
| nome assente in `SET`/`PUT` | `FORMDECL SET: nome assente nella descrizione` |

---

## 4. La descrizione YAML

Chiavi di primo livello: `title`, `window:` (`x`, `y`, `width`, `height`, `border`, `shadow`) e
`fields:` (elenco dei campi). La descrizione può stare in radice oppure dentro un unico nodo
(`form:`).

Ogni campo ha `type`, `name` (obbligatorio: lega il valore), `label`, `x`, `y`, `width`, `height` e,
per i tipi numerici, `min`, `max`, `decimals` (il passo dello spinner è `1/10^decimals`).

| `type` | Controllo | Note |
|---|---|---|
| `text` / `string` | campo di testo | larghezza default 200 |
| `int` / `integer` / `number` / `float` / `numeric` / `decimal` | spinner | default `0..100`, passo 1 |
| `checkbox` / `check` | casella | |
| `toggle` / `switch` | interruttore | |
| `combo` / `combobox` / `dropdown` / `select` | menu a discesa | richiede `items` |
| `list` / `listbox` | lista | richiede `items`; altezza default 100 |
| `radio` | gruppo radio | richiede `items` |
| `grid` / `table` | griglia | richiede `columns` (`header`, `width`, `align`, `format`); altezza default 120 |
| `progress` | barra 0..100 | |

Un `type` vuoto vale `text`.

```basic
y = "title: Anagrafica" + CHR$(10)
y = y + "fields:" + CHR$(10)
y = y + "  - type: text" + CHR$(10)
y = y + "    name: nome" + CHR$(10)
y = y + "  - type: int" + CHR$(10)
y = y + "    name: eta" + CHR$(10)
y = y + "    min: 0" + CHR$(10)
y = y + "    max: 120" + CHR$(10)
y = y + "  - type: dropdown" + CHR$(10)
y = y + "    name: colore" + CHR$(10)
y = y + "    items:" + CHR$(10)
y = y + "      - rosso" + CHR$(10)
y = y + "      - verde" + CHR$(10)

FORMDECL LOAD y
FORMDECL PUT "nome", "Ada"
FORMDECL SET "eta", 36
PRINT FORMDECL.COUNT(); FORMDECL.TYPE(1); FORMDECL.VALUE("eta")
FORMDECL CLEAR
```

### Due regole dichiarate

1. **Liste a blocchi, non a flusso.** Il parser YAML del repo non legge i flussi `[rosso, verde]`:
   un flusso vale zero voci, quindi `combo`/`list`/`radio` lo **rifiutano** con il messaggio su
   `items`. Si scrivono come sequenze a blocchi, una voce per riga con `-`.
2. **La finestra è descritta, non applicata.** `window.width/height/border/shadow` restano leggibili
   nella descrizione, ma il builder **non** ridimensiona la pagina: la dimensione ha un'unica sede
   (`gmb_window_resize`) e chi chiama decide. Un builder che ridimensionasse il foglio come effetto
   collaterale sarebbe un secondo proprietario del layout.

Le clausole di validazione del campo (`max_len`, `min_len`, `case`, `allowed`, `mask`, `format`,
`decimals`, `century`, `frozen`, `multi_select`, `searchable`) **restano nella descrizione**: questo
comando costruisce controlli, non un secondo validatore d'ingresso accanto a quello dei widget.

---

## 5. Esempio completo

`shared/samples/Controls/FormDeclare.bas` descrive una schermata di ricerca (testo, intero con
intervallo, elenco, casella), scrive i valori iniziali con `SET`/`PUT`, li rilegge, prova gli errori
(nome assente, campo senza nome, doppia `LOAD`) e chiude con `CLEAR`. Non apre una finestra: gira
identico **headless** sulle quattro gambe.

---

## 6. Disponibilità sulle quattro gambe

| Gamba | Stato | Come |
|---|---|---|
| C99Native | ✔ | emitter `st_gfx` 84..87 + `gf_formdecl_*` |
| VM/C | ✔ | syscall `FORMDECL_LOAD..CLEAR = 552..555`, builtin 3963..3969 |
| IL | ✔ | `IlRuntime.FormDeclOp` / `FormDecl*` → P/Invoke `libgmb_gfx` |
| PCodeVM | ✔ | syscall + builtin `BuiltInFunction.FORMDECL*` |

---

## 7. Verifica

* MiniTest: `shared/minitests/tui/form_decl_parity.bas` — `parity4 --gfx` **PASS**
  (`il == pcode == vmc == c99n`), runner nativo `PASS=1 FAIL=0` con **`cc`** e **`tools/sh/zcc`**.
* Sample: `shared/samples/Controls/FormDeclare.bas` — **PASS** sulle quattro gambe.
* Selfcheck del motore: `ctest -R gmb_form_decl_selfcheck` → `P7-FORM-DECL ok=68 fail=0` (include le
  funzioni live: `LOAD`/`SET`/`PUT`/`CLEAR`, letture, doppia `LOAD` rifiutata).

---

## 8. Cosa non c'è (e perché)

* **Nessun ridimensionamento della finestra** dalla descrizione: la pagina ha un solo proprietario
  (`gmb_window_resize`).
* **Nessuna seconda validazione d'ingresso**: le clausole restano nella descrizione e si applicano con
  i meccanismi dei widget (`CONTROL SET`, validazione del form).
* **Nessun `FREE` per singola descrizione**: una descrizione per processo; `CLEAR` riporta allo stato
  iniziale (e azzera il form).
* **Nessun flusso YAML `[a, b]`**: rifiutato con messaggio, mai una lista vuota in silenzio.
