# INPUT a campi — le regole dei campi e la loro validazione

`INPUT` a campi è la parte del riferimento che gestisce **un campo d'ingresso tipizzato**: un campo di
testo con i caratteri ammessi e le lunghezze, un campo con **maschera** posizionale, un campo
**importo** (decimale) e un campo **data** (con o senza secolo). In GMBASIC quelle regole sono **un
motore solo**, nel runtime C condiviso (`gmb_input_rules_*`), usato da due superfici:

1. il loop `@ r,c GET var …` + `READ`, che applica la regola al **campo confermato** (clausole
   `TYPE "masked"` e `TYPE "currency"`);
2. le letture deterministiche **`FIELD.TEXT/MASK/MONEY/DATE`**, che applicano la stessa regola a un
   testo qualsiasi senza aprire una finestra — così il controllo gira identico in headless e sulle
   quattro gambe.

Il canone è lo stesso di `LAYER`/`FORMDECL`: **il rifiuto non è mai muto** — le funzioni rendono la
stringa vuota e il **motivo** resta in `FIELD.ERROR()`.

---

## 1. Sintassi

Letture (funzioni del namespace `FIELD`, sempre con parentesi):

```basic
n$ = FIELD.TEXT(testo$, ammessi$, minlen, maxlen)   ' filtro dei caratteri + lunghezze
n$ = FIELD.MASK(testo$, maschera$)                  ' maschera posizionale
n$ = FIELD.MONEY(testo$, decimali)                  ' importo normalizzato
n$ = FIELD.DATE(testo$, secolo)                     ' data normalizzata gg/mm/aaaa
e$ = FIELD.ERROR()                                  ' motivo dell'ultimo rifiuto
```

Il comando che le usa sui campi veri è quello di sempre, con due `TYPE` in più:

```basic
@ 5, 10 GET saldo TYPE "currency" PICTURE "2" SIZE 12
@ 8, 10 GET codice TYPE "masked"  PICTURE "AA-9999/99" SIZE 14
READ
```

---

## 2. Parametri

### `FIELD.TEXT(testo$, ammessi$, minlen, maxlen)`

| Parametro | Significato |
|---|---|
| `testo$` | il testo digitato (può arrivare da un file, da un `INPUT`, da `FIELD.MASK`, …) |
| `ammessi$` | i caratteri ammessi; `""` = tutti. I caratteri **non** ammessi vengono **filtrati** |
| `minlen` | lunghezza minima del testo **filtrato** (`0` = nessun minimo) |
| `maxlen` | lunghezza massima (`0` = nessun massimo) |

Rende il testo filtrato. Se la lunghezza filtrata esce dall'intervallo, rende `""` e il motivo è
`"testo di N caratteri, minimo|massimo M"`.

### `FIELD.MASK(testo$, maschera$)`

La maschera è una **sequenza di posizioni**: i segnaposto si riempiono col testo digitato, gli altri
caratteri sono **letterali**.

| Segnaposto | Accetta |
|---|---|
| `9` o `#` | una cifra |
| `A` o `!` | una lettera (resa **maiuscola**) |
| `a` | una lettera (resa **minuscola**) |
| `X` | alfanumerico (reso maiuscolo) |
| `*` | qualunque carattere |

Regole dichiarate:

* un letterale **si consuma** se il testo digitato ha già quel carattere (si può incollare
  `"123.456"` in una maschera `"999.999"`), altrimenti è **inserito d'ufficio**;
* testo più corto della maschera = maschera **incompleta** (non è un errore): si rende quel che si è
  riempito, così il campo cresce mentre si scrive;
* testo più lungo della maschera o carattere non valido in una posizione = **rifiuto** con il motivo
  (`"carattere 'x' non valido per la posizione N della maschera …"`);
* maschera vuota = nessun vincolo (il testo passa com'è).

### `FIELD.MONEY(testo$, decimali)`

Accetta virgola e punto come separatori, spazi ai lati, segno `+`/`-` iniziale. Regola (una sola,
deterministica):

1. l'**ultimo** separatore è **decimale** se ha al più `decimali` cifre dopo;
2. altrimenti, se ne ha esattamente **tre**, è un separatore di **gruppo** (e viene rimosso);
3. altrimenti è un errore;
4. i separatori di gruppo devono essere gruppi veri: il **primo** 1..3 cifre, i successivi
   **esattamente 3** (così `"1.2.345"` viene rifiutato e non letto come `12345.00`).

Rende la forma canonica con **punto** decimale, senza separatori di gruppo e senza zeri iniziali:
`"1.234,5"` → `"1234.50"`, `",5"` → `"0.50"`, `"0012"` → `"12.00"`. Con `decimali = 0` la frazione si
**scarta** (`"1234,56"` → `"1234"`). `decimali` fuori da `0..6` è un rifiuto.

### `FIELD.DATE(testo$, secolo)`

Accetta `gg/mm/aaaa`, `gg-mm-aa`, `gg.mm.aaaa` e la forma con l'anno davanti (`aaaa-mm-gg`), con spazi
attorno ai separatori. Valida il **calendario**: mese 1..12, giorno rispetto ai giorni reali del mese
(anni bisestili compresi).

| `secolo` | Effetto |
|---|---|
| `≠ 0` | l'anno si rende a **4 cifre**; un anno a 2 cifre diventa `20xx` se `yy <= 30`, altrimenti `19xx` |
| `0` | l'anno si rende a **2 cifre** |

Rende `gg/mm/aaaa` (o `gg/mm/aa`): `"1/2/24"` → `"01/02/2024"`, `"2024-12-25"` → `"25/12/2024"`.
Data inesistente (`29/02/2023`, `31/04/2024`, mese 13) = rifiuto con il motivo.

### `FIELD.ERROR()`

Il motivo dell'**ultimo** rifiuto; `""` se l'ultima regola ha accettato. Va letta **subito** dopo la
chiamata che potrebbe rifiutare: la chiamata successiva la sovrascrive.

---

## 3. Sui campi veri: `@GET` + `READ`

`READ` conosceva i tipi `text`, `spinner`, `datepicker`, `checkbox`, `listbox`/`combobox`. Da questo
blocco ne conosce due che prima non aveva:

| Clausola | Effetto |
|---|---|
| `TYPE "masked"` | la maschera è la clausola **`PICTURE`** (`PICTURE "AA-9999/99"`); testo vuoto = nessun vincolo |
| `TYPE "currency"` | i decimali sono il **numero** in `PICTURE` (`PICTURE "2"`; vuoto o non numerico = 2) |

Semantica comune (una sola, nel runtime condiviso):

* la regola si applica **alla conferma** (ENTER o TAB), **prima** di `VALID`;
* un testo fuori regola **non conferma**: il campo resta attivo, `ERROR` del campo mostra il motivo
  (visibile con `MESSAGE`/`ERROR` del READ) e `VALID` non viene consultato;
* un testo accettato viene **normalizzato nel campo**: la variabile bersaglio riceve la forma
  canonica (`"1.234,5"` → `"1234.50"`), non quella digitata;
* un campo **lasciato vuoto conferma** senza applicare la regola: per la maschera «incompleta»
  non è un errore (contratto di `gmb_input_rules_mask`) e per l'importo il vuoto resta vuoto —
  senza questa uscita un campo `masked` vuoto non si poteva confermare affatto (ENTER → testo
  normalizzato `""` → rifiuto → ri-prompt, all'infinito: corretto il 2026-12-02);
* un campo saltato da `WHEN` non viene validato (la variabile resta invariata).

---

## 4. Esempio

`shared/samples/Controls/InputFields.bas` valida una scheda cliente che arriva già digitata: filtra il
nome, compone il codice con la maschera, normalizza l'importo e la data, poi mostra i due rifiuti
(saldo con un gruppo mal separato, 31 aprile) con il loro motivo. Non apre finestre: gira **headless** e identico
sulle quattro gambe.

```basic
IMPORT GRAPHICS
nome  = FIELD.TEXT("  Ada Lovelace!!", "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz ", 3, 40)
saldo = FIELD.MONEY(" 12.345,67 ", 2)
nato  = FIELD.DATE("10/12/15", 1)
PRINT nome; " "; saldo; " "; nato
```

---

## 5. Disponibilità sulle quattro gambe

| Gamba | Stato | Come |
|---|---|---|
| C99Native | ✔ | emitter `gf_field_*` → chiamate dirette a `gmb_input_rules_*` |
| VM/C | ✔ | builtin 3970..3974 (`gmb_bf_field_read`) |
| IL | ✔ | `IlRuntime.FieldText/Mask/Money/Date/Error` → P/Invoke `libgmb_gfx` |
| PCodeVM | ✔ | `BuiltInFunction.FIELDTEXT…FIELDERROR` → stesso `IlRuntime` |

`@GET TYPE "masked"/"currency"` è nel runtime condiviso (`gmb_read.c`): una modifica sola vale per
tutte e quattro le gambe. Il campo vero però **non è esercitabile headless** (misure e limite
dichiarato in §6bis): qui è verificato per compilazione e per lettura, non da un MiniTest.

---

## 6. Verifica

* Selfcheck del motore: `ctest -R gmb_input_field_selfcheck` → `P7-INPUT-FIELD ok=56 fail=0`.
* MiniTest `shared/minitests/tui/input_field_parity.bas` — `parity4 --gfx` **PASS**
  (`il == pcode == vmc == c99n`), suite cross-leg in-process **superata**, runner nativo
  `PASS=1 FAIL=0` con **`cc`** e **`tools/sh/zcc`**.
* Sample `shared/samples/Controls/InputFields.bas` — **PASS** sulle quattro gambe.

### 6bis. Il campo vero (`@GET` + `READ`) sotto test headless: cosa è stato misurato

Il `READ` con campi attivi **non è pilotabile headless**. Non è una supposizione: il 2026-12-02
sono stati provati i tre canali di input scriptato, con questi esiti misurati (stesso programma,
`parity4 --gfx`, `--timeout 45`):

| Canale | Esito misurato |
|---|---|
| `SENDKEY` nel programma, prima del `READ` | 3 gambe in timeout (exit 142), VM/C exit 2: i tasti non arrivano al `READ` |
| `gmb_tui_inject_keys(...)` (FFI da BASIC) | IL/PCode exit 0, C99Native timeout, VM/C exit 2: il `DECLARE ... LIB` non è un canale portabile fra le gambe |
| `GMB_TUI_SCRIPT` (canale documentato in `tools/KIT-README.md`) | le quattro gambe **finiscono** il `READ`, ma i campi restano **vuoti** (`masked=` / `currency=` stampati vuoti) |

Che i tasti arrivino davvero è stato misurato a parte: con `GMB_TUI_SCRIPT="Ada\r"` un `INKEY(300)`
riceve `A`, `d`, `a`, `CHR(13)` **una per chiamata** sulle quattro gambe. Quindi la typeahead
consegna i caratteri al `READ`, ma il **testo del campo resta vuoto**: headless il campo non ha
l'editing che accumula i caratteri (il `READ` consuma solo INVIO/TAB/ESC/frecce).

Conseguenza dichiarata: **la normalizzazione e il rifiuto del campo a schermo non sono coperti da un
MiniTest**. Sono coperti dal motore — `FIELD.*` chiama le stesse `gmb_input_rules_*` che il `READ`
usa alla conferma — e il cablaggio del `READ` è verificato per lettura del codice e per compilazione
sulle quattro gambe, **non** end-to-end. Per chiudere il buco servirebbe dare al `READ` headless un
buffer di editing (una modifica al loop condiviso, non un test): è una decisione da prendere, non una
cosa da aggiungere di sfuggita.

**Difetto trovato da questa misura e corretto**: un campo `masked` **vuoto** non si poteva confermare
(ENTER → regola sulla stringa vuota → rifiuto → ri-prompt). Ora il campo vuoto conferma (vedi §3) e
lo stesso programma di prova, che prima andava in timeout su 3 gambe e in errore sulla quarta,
**termina su tutte e quattro** con `masked=` e `currency=` vuoti.

---

## 7. Cosa non c'è (e perché)

* **Nessuna regola duplicata nei backend**: gli emitter chiamano il motore, non ricopiano le regole
  (§0bis). Il loop `READ` usa lo stesso motore, quindi campo e lettura non possono divergere.
* **Nessun arrotondamento**: un importo con troppi decimali si **rifiuta**, non si arrotonda in
  silenzio (arrotondare cambierebbe il valore di un documento).
* **Nessuna maschera «cursore» con auto-tab**: la maschera qui è una regola di **contenuto**; la
  navigazione fra campi resta quella di `READ` (TAB/ENTER/ESC).
* **Nessun locale**: il separatore decimale d'uscita è il punto, come nel resto del runtime; in
  ingresso si accettano sia la virgola sia il punto.
