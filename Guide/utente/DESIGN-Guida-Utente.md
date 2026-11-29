# DESIGN — Guida utente

`DESIGN` definisce uno **sprite a partire da righe ASCII**: si scrive l'immagine come testo,
una riga di caratteri per ogni riga di pixel, e il motore la converte in una texture normale.
È la forma del riferimento (Engine1999), riportata nel runtime condiviso: la conversione
righe → sprite vive **una sola volta** in `native/gmb_runtime_c/src/gmb_graphics_design.c`,
e tutte le gambe la chiamano — nessun backend ne tiene una copia.

Serve a tenere un'immagine **dentro il sorgente**: un carattere del font, una tile, un
nemico di 8×8 pixel, senza file PNG e senza un editor. Lo sprite che ne esce è uno sprite
come gli altri: si disegna, collide e appartiene ai gruppi esattamente come quello creato da
`SPRITE DEFINE`.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), senza differenze
di parametri né di risultati.

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `DESIGN id, righe$` | definisce (o ridefinisce) lo sprite `id` dalle righe ASCII |

`DESIGN` è un **comando**: niente parentesi (§1 del linguaggio) e **nessuna `IMPORT`**
richiesta — è una parola del linguaggio, non un membro di un dominio.

I due parametri:

| Parametro | Tipo | Significato |
|---|---|---|
| `id` | espressione numerica | identificatore dello sprite, **lo stesso spazio di `SPRITE DEFINE`**. Un `id` già definito viene **ridefinito**: la nuova immagine sostituisce la precedente |
| `righe$` | espressione stringa | le righe dell'immagine separate da `CHR(10)` (LF): la prima riga è la riga 0 di pixel |

---

## 2. Formato delle righe

- **Separatore**: `CHR(10)` (LF). Un `CHR(13)` (CR) **subito prima** dell'LF è ignorato, così
  una stringa letta da un file Windows funziona senza conversioni.
- **Nessuna riga in più**: un LF **finale** non aggiunge una riga vuota. `"01" + CHR(10) + "10"`
  sono due righe; `"01" + CHR(10) + "10" + CHR(10)` sono le stesse due righe.
- **Larghezza uniforme**: tutte le righe devono avere la **stessa larghezza**; righe di
  lunghezza diversa sono un errore (non viene definito uno sprite a metà).
- **Dimensioni**: da 1×1 fino a **256 colonne × 256 righe**, e comunque **massimo 4096 pixel**
  (`larghezza × altezza ≤ 4096`). Oltre si rifiuta con un errore esplicito.
- **Caratteri**: ognuno è un **indice di palette in base 36**:

| Carattere | Indice di palette |
|---|---|
| `0` … `9` | 0 … 9 |
| `A` … `Z` (e `a` … `z`) | 10 … 35 |
| `.` e spazio | **trasparente**: il pixel non c'è |
| qualunque altro (`?`, `-`, `#`, …) | **errore** |

**`"0"` non è trasparenza.** Il carattere `0` è l'**indice 0 della palette** (nella palette
VGA standard il nero): è un pixel **opaco**, disegnato come qualunque altro colore. La
trasparenza esiste solo per `.` e per lo spazio. Lo sprite conserva la differenza fra i due
casi (trasparenza = alpha 0, nero opaco = colore pieno), quindi un `0` sopra un altro sprite
lo copre, un `.` lo lascia vedere.

- **I colori sono fissati alla definizione**: il motore risolve l'indice con la palette
  **corrente** e memorizza i colori risultanti nello sprite. Cambiare la palette dopo la
  `DESIGN` **non** ricolora lo sprite: per un'altra palette serve una nuova `DESIGN`.

---

## 3. Esempi

Un carattere del font, 4×4, con la parte alta trasparente:

```basic
'  riga 0: ..11..
'  riga 1: .1331.
'  riga 2: 133331
'  riga 3: ..22..
DESIGN 1, "..11.." + CHR(10) + ".1331." + CHR(10) + "133331" + CHR(10) + "..22.."
```

Una tile "muro" piena, con i mattoni disegnati in trasparenza (indici 6 e 9):

```basic
DESIGN 2, "666666" + CHR(10) + "6....6" + CHR(10) + "6.66.6" + CHR(10) + "666666"
```

Un'immagine a più righe costruita in un ciclo (una fascia di 4 colonne per 3 righe, indici
crescenti per riga) — `CHR(10)` fra le righe, nessun LF finale:

```basic
DIM righe AS STRING
righe = "00001111" + CHR(10) + "11112222" + CHR(10) + "22223333"
DESIGN 10, righe
```

Una `DESIGN` dentro una procedura che riusa l'id a ogni chiamata (animazione a due frame):

```basic
SUB Frame(quale AS LONG)
  IF quale = 0 THEN
    DESIGN 20, "..11.." + CHR(10) + ".1111."
  ELSE
    DESIGN 20, ".1..1." + CHR(10) + "..11.."
  END IF
END SUB
```

---

## 4. Errori

Tutti gli errori sono **runtime e catturabili** con `ON ERROR`: nessuno sprite viene creato
a metà, e il comando non resta mai muto.

| Situazione | Esito |
|---|---|
| `righe$` nulla | errore: `righe nulle` |
| stringa vuota / nessuna riga | errore: `nessuna riga` |
| prima riga vuota | errore: `la prima riga è vuota` |
| righe di larghezza diversa | errore con le due lunghezze a confronto |
| carattere non valido (`?`, `-`, …) | errore: `carattere non valido: usa 0-9, A-Z o '.' per trasparente` |
| più di 256 righe o 256 colonne | errore: `immagine troppo grande (max 256×256)` |
| `larghezza × altezza > 4096` | errore: `troppi pixel (max 4096)` |
| `id` non utilizzabile dal motore | errore: `sprite non definibile (id o dimensioni non valide)` |
| manca la virgola fra `id` e `righe$` | errore di compilazione: `DESIGN: atteso ',' fra l'id e le righe ASCII.` |

```basic
ON ERROR GOTO Errore
DESIGN 5, "01" + CHR(10) + "1"
PRINT "no-errore"
GOTO Fine
Errore:
PRINT "righe di larghezza diversa: rifiutata"
Fine:
```

---

## 5. Polimorfismo e ambiente

`DESIGN` **non è polimorfico**: fa una cosa sola, definire uno sprite, e la fa uguale in
console, in una finestra grafica e in un programma senza schermo. È **headless-safe**:
definire uno sprite **non** richiede una finestra aperta, e le quattro gambe la eseguono
senza `SCREEN` (è ciò che fa il MiniTest). Il **disegno** dello sprite, invece, richiede il
target grafico come qualunque altro sprite.

---

## 6. MiniTest e riferimenti

- `shared/minitests/graphics/design.bas` — `DESIGN` valida, righe di larghezza diversa e
  carattere non valido; l'oracolo è `' EXPECT: [ok]|[caught-righe]|[caught-char]|[done]`.
- `shared/minitests/graphics/design_index_zero.bas` — l'indice `0` (`"0"`) è **opaco** e `.`
  resta trasparente, letto con `SPRITE GETPIXELS`; l'oracolo è
  `' EXPECT: [ok-size]|[ok-zero-opaco]|[ok-punto-trasparente]|[done]`. Va eseguito con
  `--gfx`, perché la lettura dei pixel passa dal servizio grafico: senza, IL e PCode usano il
  servizio Null e non restituiscono pixel. Comando:
  `tools/sh/parity4 shared/minitests/graphics/design_index_zero.bas --gfx`.
- `shared/samples/graphics/DesignMemoryDemo.bas` — programma completo: due sprite da righe
  ASCII, lo stato della partita in memoria (`POKE`/`PEEK`), sedici passi di pattuglia.
- Parità sulle quattro gambe:
  `tools/sh/parity4 shared/minitests/graphics/design.bas --legs il,pcode,vmc,c99n` e
  `tools/sh/parity4 shared/samples/graphics/DesignMemoryDemo.bas --legs il,pcode,vmc,c99n`.
- Contratto del motore: `native/gmb_runtime_c/src/gmb_graphics_design.c` (commento di testa con
  il contratto completo) e il self-check `native/gmb_runtime_c/tests/gmb_gfx_design_selfcheck.c`.
- Il comando nativo: `DESIGN` è registrato per nome (`RegisterCommandByName`) e il nodo
  `DesignStmt` porta solo `id` e `righe$`; lo sprite è poi lo stesso di `SPRITE DEFINE`
  (`gmb_gfx_sprite_def`), quindi si applicano le sue regole di disegno, collisione e gruppi.
