# PRINT USING — Guida utente

`PRINT USING` **stampa una riga formattata a campi**: il primo argomento è la **riga di
formato** (`###.##`, `$$###.##`, `\    \`, `!`, `&`, …) e i valori che seguono riempiono i campi
in ordine, ripartendo dal formato quando i campi finiscono. È la forma del riferimento
(GW-BASIC/Engine1999); non va confusa con `FORMAT$`/`FORMAT`, che costruisce una stringa con la
formattazione di .NET.

La regola vive **una sola volta**, in `native/gmb_runtime_c/src/gmb_print_using.c`
(`gmb_print_using_format`, contratto `include/gmb_print_using.h`): le quattro gambe la chiamano
e nessuna ne tiene una copia. Sulle gambe managed la libreria `gmb_print_using` è la build
"pura" dello stesso sorgente, raggiunta via P/Invoke.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), senza differenze di
risultati.

---

## 1. Sintassi

```
PRINT USING <formato>; v1 [; v2 …] [; | ,]
```

| Pezzo | Significato |
|---|---|
| `<formato>` | espressione **stringa**: la riga di formato, con i campi (vedi §2) |
| `v1, v2 …` | i valori, uno per campo, separati da `;` o `,` come in `PRINT` |
| `;` finale | **non chiude la riga**: il testo formattato resta in attesa (`print_hold`) |
| `,` finale | come `;`: la riga resta aperta |

`PRINT USING` è un `PRINT`: newline, staging e routing (console, finestra, `DEVICE=PRINTER`)
sono **gli stessi** di `PRINT`. Vale anche `?` al posto di `PRINT`.

---

## 2. Campi del formato

| Campo | Cosa fa | Esempio |
|---|---|---|
| `#` | una cifra intera | `"###"` con `5` → `"  5"` |
| `.##` | cifre decimali (arrotondamento all'ultima) | `"[###.##]"` con `3.14159` → `"[  3.14]"` |
| `,` | separatore delle migliaia dentro il campo | `"[##,###.##]"` con `12345.6` → `"[12,345.60]"` |
| `+` / `-` iniziale | segno **sempre** (prima del numero) | `"[+###]"` con `5` → `"[  +5]"` |
| `-` finale | segno **dopo** le cifre | `"[###-]"` con `-5` → `"[  5-]"` |
| `$$` | dollaro **flottante** (aderente al numero) | `"[$$###.##]"` con `12.34` → `"[  $12.34]"` |
| `**` | riempimento con asterischi | `"[**$###]"` con `5` → `"[****$5]"` |
| `&` | una **stringa intera**, larga quanto serve | `"[&]"` con `"ciao"` → `"[ciao]"` |
| `!` | il **primo** carattere della stringa | `"[!]"` con `"ciao"` → `"[c]"` |
| `\…\` | stringa a **larghezza fissa** (le colonne fra le due barre) | `"\    \"` → 6 colonne |
| `_` | escape: il carattere seguente è **testo** | `"[_#]"` → `"[#]"` |

Il testo fra i campi è copiato com'è. Quando i campi del formato finiscono il formato **riparte
dall'inizio, su una nuova riga** (ripetizione per riga, come il riferimento): `PRINT USING "###"; 1; 2; 3`
stampa `  1`, `  2`, `  3` su tre righe. Esauriti i valori, la coda letterale del formato viene
copiata e ci si ferma al primo campo senza valore.

**Stringa o numero lo decide il valore**, non una tabella di tipi per gamba: un campo numerico
con una stringa (o viceversa) è un errore (§5).

---

## 3. Esempi

Un conto con campi di stringa e numerici:

```basic
DIM totale AS DOUBLE
PRINT USING "|      | ! |  ###,###.## |"; "Articolo"; "Q"; "Prezzo"
PRINT USING "| & | ! |  ###,###.## |"; "Penna 1"; 2; 3.00
totale = 3.00 * 3
PRINT USING "Totale: $$#,###.##"; totale - totale * 10 / 100      ' Totale:  $8.10
```

Segni, dollaro flottante e riempimento:

```basic
PRINT USING "[+###]"; 5           ' [  +5]
PRINT USING "[###-]"; -5          ' [  5-]
PRINT USING "[$$###.##]"; 12.34   ' [  $12.34]
PRINT USING "[**$###]"; 5         ' [****$5]
```

Escape, stringhe a larghezza fissa e primo carattere:

```basic
PRINT USING "[_#]";               ' [#]  (nessun campo: '_' protegge il cancelletto)
PRINT USING "[&]"; "ciao"         ' [ciao]
PRINT USING "[!]"; "ciao"         ' [c]
PRINT USING "& e &_!"; "PEEK"; "POKE"   ' PEEK e POKE!
```

Il formato in una **variabile** e la riga composta a pezzi (`;` finale = riga aperta):

```basic
DIM f AS STRING = "[##.##]"
PRINT USING f; 3.14159            ' [ 3.14]
PRINT "[";
PRINT USING "###"; 5;
PRINT "]"
' → [  5]
```

Un formato impossibile è un **errore catturabile**, mai una stampa sbagliata:

```basic
ON ERROR GOTO H
PRINT USING "^^^^"; 1        ' '^^^^' (esponenziale) non è un campo di PRINT USING
PRINT "[no-errore]"
GOTO D
H:
PRINT "[errore-formato]"
D:
```

---

## 4. Semantica

- **Un solo formattatore**: `gmb_print_using_format` (C condiviso). IL e PCodeVM passano i
  valori a `IlRuntime.PrintUsing`, che chiama la libreria `gmb_print_using` (P/Invoke); C99Native
  e VM/C chiamano `gmb_print_using_stmt` dello stesso file. Le regole dei campi non sono
  duplicate in C#.
- **Staging e newline sono quelli di `PRINT`**: sulle gambe a bytecode la syscall
  (`PRINT_USING = 551`) lascia la **stringa formattata** sullo stack e la stampa la fanno gli
  opcode di `PRINT` (`OP_PRINT_LINE`, oppure `OP_PRINT_VALUE` + `OP_PRINT_FLUSH` con `;` finale).
- **Overflow dichiarato**: le cifre che non entrano nel campo producono un `%` davanti al numero
  completo (`"[##]"` con `1234` → `"[%1234]"`), non un troncamento silenzioso.
- **Deterministico e headless-safe**: non richiede `SCREEN`, non disegna, non attende; lo stesso
  programma dà lo stesso testo in console e in una finestra grafica.

---

## 5. Errori

| Situazione | Esito |
|---|---|
| campo numerico con una stringa, o campo `&`/`!`/`\ \` con un numero | **errore** catturabile (`ERR 5`), con il motivo del motore |
| `^^^^` (esponenziale) nel formato | **errore**: l'esponenziale si fa con `FORMAT$` |
| formato non valido (campo incompleto, barre `\` spaiate, …) | **errore**, nessuna riga a metà |
| valori esauriti a metà formato | la coda letterale viene copiata, ci si ferma al primo campo senza valore |
| cifre più lunghe del campo | `%` davanti al numero completo (overflow dichiarato), nessun troncamento |

---

## 6. MiniTest, sample e riferimenti

- `shared/minitests/strings/print_using.bas` — 17 righe fra campi numerici e di stringa,
  dollaro/asterischi, segni iniziali e finali, overflow `%`, escape `_`, ripetizione del formato
  e convivenza con `PRINT "…";` (`print_hold`); oracolo:
  `[  3.14]|[12,345.60]|[  $12.34]|[ -$12.34]|[****$5]|[  +5]|[  5-]|[%1234]|[ciao]|[c]|Nome: Ana (  7)|solo testo|[#]|[ 3.14]|[  1]|[  2]|[  5]`.
- `shared/samples/graphics/PrintUsingDemo.bas` — programma completo che unisce i tre pezzi del
  blocco 5: sprite da `DESIGN`, stato del conto in memoria (`POKE`/`PEEK`) e conto stampato con
  `PRINT USING`.
- Parità sulle quattro gambe:
  `tools/sh/parity4 shared/minitests/strings/print_using.bas --gfx` (`il == pcode == vmc == c99n`)
  e `tools/sh/parity4 shared/samples/graphics/PrintUsingDemo.bas --gfx`.
- Gate A/B della gamba C: `GMB_MINI_ONLY="strings/print_using.bas" bash
  tools/sh/test_minitests_c99native --cc cc` e `--cc tools/sh/zcc`, entrambi `PASS=1 FAIL=0`.
- Contratto del motore: `native/gmb_runtime_c/include/gmb_print_using.h`; regole e difetti
  coperti da `native/gmb_runtime_c/tests/gmb_print_using_selfcheck.c` (`P7-PRINT-USING ok=39`).
- Confronto con `FORMAT$`: quella è la formattazione di .NET (numeri, date, valuta, maschere);
  `PRINT USING` è la formattazione **a campi** del riferimento, con la ripetizione per riga che
  `FORMAT$` non ha.
