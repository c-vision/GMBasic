# PEEK — Guida utente

`PEEK` **legge un byte dalla memoria virtuale del programma**: è la metà che legge della
coppia `POKE`/`PEEK` del riferimento (GW-BASIC/Engine1999). L'area è un blocco di **64 KB**
(65.536 indirizzi, da 0 a 65535) di proprietà del programma BASIC, azzerato all'avvio e
scritto da `POKE`: le due funzioni parlano della **stessa** memoria.

Perché una memoria **virtuale**: nel riferimento `PEEK` leggeva indirizzi assoluti; in un
runtime portabile a quattro gambe (processi diversi, stessa semantica) un indirizzo assoluto
non esiste e sarebbe un crash in attesa. Qui i confini sono dichiarati: indirizzi 16 bit, un
byte per cella, **nessun accesso fuori dai limiti**.

La regola vive **una sola volta**, in `native/gmb_runtime_c/src/gmb_peek.c` (`gmb_peek`): le
quattro gambe la chiamano, nessuna ne tiene una copia.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), senza differenze
di risultati.

---

## 1. Sintassi

`PEEK` è una **funzione**: **sempre con parentesi**, restituisce un valore, si usa dentro
un'espressione (§1 del linguaggio). Non richiede `IMPORT`: è una parola del linguaggio.

| Forma | Sintassi | Restituisce |
|---|---|---|
| Memoria del programma | `PEEK(indirizzo)` | un byte `0..255`, oppure `-1` se l'indirizzo è fuori area |
| Socket (dominio `NET`) | `NET.PEEK(handle, n)` | i prossimi `n` byte dal socket **senza consumarli**, come stringa |

| Parametro | Tipo | Significato |
|---|---|---|
| `indirizzo` | espressione numerica | cella da leggere, da `0` a `65535` |
| `handle` | espressione numerica | handle del socket aperto con il dominio `NET` |
| `n` | espressione numerica | quanti byte sbirciare (massimo quello che è arrivato finora) |

La scrittura corrispondente è il comando `POKE indirizzo, valore` — vedi
`Guide/utente/POKE-Guida-Utente.md`.

---

## 2. Semantica della forma memoria

- **Il risultato è un byte**: `0..255`. È il valore scritto da `POKE` (che maschera a 8 bit).
- **Fuori area vale `-1`**: `PEEK(65536)` è `-1`, e un indirizzo negativo è `-1`. Non è un
  errore: è la risposta dichiarata del riferimento per "cella inesistente" — nessuna
  eccezione da gestire per una lettura di confine.
- **Cella mai scritta = 0**: l'area è azzerata all'avvio del programma.
- **La memoria è del programma**: `POKE 10, 7` e `PEEK(10)` danno `7`; due esecuzioni diverse
  non si vedono.
- **Deterministico**: nessuna dipendenza dall'ambiente, dalla finestra o dal sistema.

---

## 3. Esempi

Leggere un record di stato scritto prima con `POKE`:

```basic
POKE 0, 3          ' x eroe
POKE 1, 4          ' y eroe
PRINT "posizione: "; PEEK(0); ","; PEEK(1)
```

Un contatore in memoria, letto e riscritto:

```basic
DIM i AS LONG
FOR i = 1 TO 5
  POKE 200, PEEK(200) + 1
NEXT
PRINT "passi: "; PEEK(200)      ' 5
```

Il confine dichiarato (nessuna eccezione, `-1`):

```basic
PRINT "ultimo byte: "; PEEK(65535)
PRINT "oltre l'area: "; PEEK(65536)      ' -1
```

Un byte mascherato alla scrittura, letto intero alla lettura:

```basic
POKE 300, 300
PRINT "byte: "; PEEK(300)      ' 44
```

Sbirciare da un socket senza consumare i dati (dominio `NET`, handle non valido = stringa
vuota, come nell'oracolo del MiniTest):

```basic
IMPORT NET
PRINT "peek=["; NET.PEEK(0, 10); "]"
```

---

## 4. Polimorfismo

`PEEK` è **polimorfico sul numero di argomenti e sul tipo del primo argomento**; la forma è
decisa dal **tipo**, mai dal nome:

| Argomenti | Tipo del primo argomento | Forma |
|---|---|---|
| 1 | numero (o tipo non ancora noto) | **memoria virtuale del programma**: byte `0..255`, `-1` fuori area |
| 1 | **collezione** | **errore di compilazione** (vedi sotto) |
| 2 | handle socket (dominio `NET`) | **socket**: `NET.PEEK(handle, n)`, sbircia senza consumare |

> [!IMPORTANT] **`PEEK` su una collezione è un errore di compilazione.** La forma a un argomento
> è la forma di **memoria** e vuole un **indirizzo numerico** (`0..65535`): una collezione non
> ha un indirizzo, e il risultato di `PEEK` è un byte. Il compilatore rifiuta `PEEK(lista)`,
> `PEEK(dizionario)`, `PEEK(set)`, … con:
>
> `PEEK: atteso un indirizzo numerico (0..65535); per una collezione usa <collezione>.Peek`
>
> Lo stesso testo vale su **tutte e quattro le gambe** (il rifiuto è nel Linker per IL/PCode/VM/C
> e in `bf_peek` per il C99Native); prima ognuna faceva una cosa diversa: IL stampava il primo
> elemento, PCode un puntatore, VM/C il vuoto e il C99 non compilava. Per l'elemento si usa il
> metodo della collezione: `lista.Peek`, `dizionario.Peek`, …

Il **target** non cambia la forma: `PEEK(indirizzo)` dà lo stesso byte in console, in una
finestra grafica e in un programma senza schermo. La forma è **headless-safe**: non richiede
`SCREEN`, non disegna, non attende.

---

## 5. Errori

| Situazione | Esito |
|---|---|
| indirizzo `≥ 65536` | `-1` (nessuna eccezione: confine dichiarato) |
| indirizzo negativo | `-1` |
| `PEEK` senza argomenti o con più di due | errore di compilazione |
| `PEEK` a un argomento di tipo **collezione** (`LIST`, `DICT`, `SET`, …) | errore di compilazione: `PEEK: atteso un indirizzo numerico (0..65535); per una collezione usa <collezione>.Peek` |
| `NET.PEEK` con handle non valido | stringa vuota (`""`), nessuna eccezione |
| `POKE` fuori area | **errore** catturabile — la lettura è indulgente, la scrittura no |

---

## 6. MiniTest e riferimenti

- `shared/minitests/memory/peek_poke.bas` — `PEEK` di un byte mascherato (`300` → `44`), del
  confine (`65535` → `7`) e fuori area (`65536` → `-1`), con l'errore catturabile di `POKE`;
  oracolo `' EXPECT: [ 44 ]|[ 7 ]|[-1 ]|[ 3 ]|caught|done`.
- `shared/minitests/net/peek.bas` — `NET.PEEK(0, 10)` su handle non valido: `peek=`.
- `shared/samples/graphics/DesignMemoryDemo.bas` — programma completo: due sprite con
  `DESIGN`, stato della partita in memoria (`POKE`/`PEEK`), sedici passi di pattuglia,
  checksum dei sette byte di stato.
- Parità sulle quattro gambe:
  `tools/sh/parity4 shared/minitests/memory/peek_poke.bas --legs il,pcode,vmc,c99n`,
  `tools/sh/parity4 shared/minitests/net/peek.bas --legs il,pcode,vmc,c99n` e
  `tools/sh/parity4 shared/samples/graphics/DesignMemoryDemo.bas --legs il,pcode,vmc,c99n`.
- Contratto del motore: `native/gmb_runtime_c/include/gmb_peek.h` e il self-check
  `native/gmb_runtime_c/tests/gmb_peek_selfcheck.c`.
- Il dispatch nel linguaggio: `PEEK` a un argomento numerico viene riscritto dal linker nella
  funzione `SYSTEM.Peek` e il tipo del risultato è deciso dall'arità (`IlProgramCompiler`), così
  `PEEK(1)` non finisce più nel percorso delle collezioni. Con un argomento di tipo collezione il
  linker **rifiuta** la scrittura (vedi §4) prima di arrivare a qualsiasi backend.
- Il contratto "solo indirizzo numerico":
  `GMBasicSharp/tests/GMBASIC.IlBackend.Tests/PeekCollectionTests.cs` — `PEEK(l)`,
  `PEEK(d)`, `PEEK(s)` rifiutati in compilazione, `PEEK(10)` compila ancora.
