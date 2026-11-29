# POKE — Guida utente

`POKE` scrive **un byte nella memoria virtuale del programma**. È la metà che scrive di un
blocco di **64 KB** (65.536 indirizzi, da 0 a 65535) di proprietà del programma BASIC, la
stessa area che `PEEK` legge: la coppia `POKE`/`PEEK` del riferimento (GW-BASIC/Engine1999),
riportata nel runtime condiviso.

Perché una memoria **virtuale** e non quella del processo: nel riferimento `POKE` scriveva
indirizzi assoluti; in un runtime portabile a quattro gambe (processi diversi, stessa
semantica) un indirizzo assoluto non esiste e sarebbe un crash in attesa. Qui c'è un blocco
di 64 KB azzerato all'avvio del programma, con i confini dichiarati: indirizzi 16 bit, un byte
per cella, **nessun accesso fuori dai limiti e nessun clamp silenzioso**.

La regola vive **una sola volta**, in `native/gmb_runtime_c/src/gmb_peek.c`
(`gmb_poke`): le quattro gambe la chiamano, nessuna ne tiene una copia.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), senza differenze
di parametri né di risultati.

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `POKE indirizzo, valore` | scrive un byte nell'indirizzo della memoria virtuale |

`POKE` è un **comando**: niente parentesi (§1 del linguaggio), **nessuna `IMPORT`** richiesta.
La lettura corrispondente è `PEEK(indirizzo)`, che è una **funzione** perché restituisce un
valore — vedi `Guide/utente/PEEK-Guida-Utente.md`.

`POKE = …` resta invece un'**assegnazione** (una variabile chiamata `POKE`), non un comando:
il parser valuta l'assegnazione prima della parola del linguaggio.

| Parametro | Tipo | Significato |
|---|---|---|
| `indirizzo` | espressione numerica | cella da scrivere, da `0` a `65535` |
| `valore` | espressione numerica | byte da scrivere: si prende la **parte intera** e la si **maschera a 0..255** |

Manca la virgola fra i due argomenti → errore di compilazione:
`POKE: atteso ',' fra l'indirizzo e il valore.`

---

## 2. Semantica

- **Il valore è un byte**: `POKE 100, 300` scrive `44` (`300 AND 255`); `POKE 5, 3.9` scrive
  `3` (parte intera, poi maschera). Niente errori di range: la maschera è dichiarata, non
  silenziosa.
- **L'area è azzerata all'avvio** del programma: una cella mai scritta vale `0`. Non serve
  inizializzare.
- **È la stessa area di `PEEK`**: `POKE 10, 7` e poi `PEEK(10)` danno `7`.
- **È del programma**: due esecuzioni diverse non si vedono; nessun'altra parte del sistema
  scrive lì.
- **Confini**: l'indirizzo valido è `0..65535`. Un indirizzo **fuori area** è un **errore
  runtime catturabile** con `ON ERROR` — mai una scrittura fuori dai limiti e mai un
  `no-op` silenzioso.
- `POKE` è **idempotente**: riscrivere lo stesso valore nella stessa cella non cambia nulla.

---

## 3. Esempi

Un record di stato (la memoria *è* il salvataggio: niente variabili da passare in giro):

```basic
POKE 0, 0          ' x eroe
POKE 1, 1          ' y eroe
POKE 2, 1          ' direzione: destra
POKE 3, 0          ' passi percorsi
PRINT PEEK(0); PEEK(1); PEEK(2)
```

Un contatore che vive in memoria e cresce a ogni passo:

```basic
DIM i AS LONG
FOR i = 1 TO 10
  POKE 200, PEEK(200) + 1
NEXT
PRINT "passi: "; PEEK(200)
```

Una mappa di tile: un bit per cella, in un solo byte per riga (indice di riga × 32 + colonna):

```basic
'  riga 0 della mappa: muri alle colonne 0, 5, 9
POKE 0, 1 + 32 + 512
PRINT "muri in riga 0: "; PEEK(0)
```

La maschera del byte, dichiarata dall'esempio (300 → 44):

```basic
POKE 300, 300
PRINT "byte scritto: "; PEEK(300)      ' 44
```

L'errore catturabile, per mostrare che i confini sono reali:

```basic
ON ERROR GOTO FuoriArea
POKE 65536, 1
PRINT "no-errore"
GOTO Fine
FuoriArea:
PRINT "indirizzo fuori area: nessuna scrittura"
Fine:
```

---

## 4. Errori

| Situazione | Esito |
|---|---|
| indirizzo `≥ 65536` (fuori area) | **errore runtime catturabile** (`ON ERROR`) — nessuna scrittura |
| indirizzo negativo | **errore runtime catturabile** (`ON ERROR`) — nessuna scrittura |
| virgola mancante fra indirizzo e valore | errore di compilazione: `POKE: atteso ',' fra l'indirizzo e il valore.` |
| valore negativo o maggiore di 255 | nessun errore: si applica la maschera `AND 255` |
| valore frazionario | nessun errore: si prende la parte intera, poi la maschera |
| indirizzo frazionario | nessun errore: la cella è quella della parte intera (`POKE 5.7, 1` scrive in `PEEK(5)`) |

---

## 5. Polimorfismo e ambiente

`POKE` **non è polimorfico**: scrive un byte e basta, uguale in console, in una finestra
grafica e in un programma senza schermo. È **deterministico e headless-safe**: non richiede
`SCREEN`, non disegna, non attende.

---

## 6. MiniTest e riferimenti

- `shared/minitests/memory/peek_poke.bas` — `POKE` con valore mascherato (`300` → `44`),
  scrittura sul confine (`65535`), errore catturabile su `65536`; oracolo
  `' EXPECT: [ 44 ]|[ 7 ]|[-1 ]|[ 3 ]|caught|done`.
- `shared/samples/graphics/DesignMemoryDemo.bas` — programma completo: due sprite creati con
  `DESIGN`, stato della partita interamente in memoria (`POKE`/`PEEK`), sedici passi di
  pattuglia, checksum finale.
- Parità sulle quattro gambe:
  `tools/sh/parity4 shared/minitests/memory/peek_poke.bas --legs il,pcode,vmc,c99n` e
  `tools/sh/parity4 shared/samples/graphics/DesignMemoryDemo.bas --legs il,pcode,vmc,c99n`.
- Contratto del motore: `native/gmb_runtime_c/include/gmb_peek.h` (commento di testa con la
  scelta della memoria virtuale e i confini) e il self-check
  `native/gmb_runtime_c/tests/gmb_peek_selfcheck.c`.
