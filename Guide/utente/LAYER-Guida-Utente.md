# LAYER — Guida utente

`LAYER` dà accesso ai **cinque layer indicizzati** del riferimento (Engine1999,
§graphics-subsystem): background, tile, text, graphics, sprites. Ognuno è una bitmap di
**indici di palette** con una **palette propria**, una priorità scambiabile e un solo ponte
verso lo schermo, `LAYER BLIT`.

Il motore vive **una sola volta**, in `native/gmb_runtime_c/src/gmb_graphics_layers.c`
(`gmb_layers_*`): le quattro gambe lo chiamano, nessun backend ne tiene una copia.
Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), con gli stessi
parametri e gli stessi risultati.

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Creazione | `LAYER CREATE kind, w, h INTO id` | crea un layer `w`×`h` di indici, tipo `kind`, e mette l'handle in `id` (≥ 1) |
| Chiusura | `LAYER FREE id` | libera il layer (l'handle non è più valido) |
| Priorità | `LAYER PRIORITY id, p` | mette il layer alla priorità `p` (più alto = disegnato sopra) |
| Pulizia | `LAYER CLEAR id, indice` | riempie tutto il layer con `indice` |
| Scrittura | `LAYER SET id, x, y, indice` | scrive l'indice nel pixel (`x`, `y`) |
| Lettura | `LAYER GET id, x, y INTO indice` | legge l'**indice** del pixel (`x`, `y`); `-1` se fuori |
| Composizione | `LAYER BLIT` | compone tutti i layer nella **pagina attiva** (serve `SCREEN`) |
| Palette | `LAYER PALETTE id, indice, rgb` | imposta il colore `rgb` (0x00RRGGBB) dell'`indice` del layer |
| Sfondo | `LAYER BACKDROP rgb` | colore `rgb` sotto **tutti** i layer (0x00RRGGBB) |
| Azzeramento | `LAYER RESET` | libera **tutti** i layer e riporta il backdrop a nero |

`LAYER` è un **comando** con un `TokenKind` proprio: niente parentesi, niente `IMPORT` —
è una parola del linguaggio, non un membro di un dominio. Il sottocomando segue sulla stessa
riga.

| Parametro | Tipo | Significato |
|---|---|---|
| `kind` | 0..4 | `0` background, `1` tile, `2` text, `3` graphics, `4` sprites (è anche la priorità iniziale) |
| `w`, `h` | > 0 | dimensioni in pixel-indice |
| `id` | handle | valore restituito da `CREATE`; `0` non è mai un layer |
| `p` | numerico | priorità di composizione (default = `kind`) |
| `indice` | 0..255 | indice nella palette del layer |
| `rgb` | 0..0xFFFFFF | colore `0x00RRGGBB`; l'alpha si ignora (vedi §4) |

Al massimo **8 layer** vivi contemporaneamente; `CREATE` prende il primo slot libero.

### 1.1 Letture come funzioni

Le misure e le letture sono anche **funzioni qualificate** (parentesi, valore di ritorno),
perché leggono e non cambiano nulla:

| Funzione | Risultato |
|---|---|
| `LAYER.WIDTH(id)` | larghezza in pixel-indice; `-1` se l'handle è ignoto |
| `LAYER.HEIGHT(id)` | altezza; `-1` se l'handle è ignoto |
| `LAYER.PRIORITY(id)` | priorità corrente; `-1` se l'handle è ignoto |
| `LAYER.COUNT()` | quanti layer sono vivi (0..8) |
| `LAYER.GET(id, x, y)` | **indice** di palette del pixel; `-1` se handle ignoto o coordinate fuori dal layer |

```basic
LAYER CREATE 1, 8, 4 INTO a
PRINT LAYER.WIDTH(a); "x"; LAYER.HEIGHT(a)   ' 8x4
PRINT LAYER.COUNT()                          ' 1
```

**Canone unico: leggere rende `-1`, scrivere è un errore.** Le funzioni e il comando
`LAYER GET … INTO` non sollevano mai: per handle ignoto o coordinate fuori dal layer rendono
`-1`, esattamente come `CANVAS GET`/`CANVAS WIDTH` — la stessa operazione ha lo stesso esito
nelle due forme. I comandi che **scrivono** (`CREATE`, `FREE`, `PRIORITY`, `CLEAR`, `SET`,
`PALETTE`, `BLIT`, `BACKDROP`) sollevano un errore catturabile: un rifiuto su una scrittura
non deve passare inosservato. Scegliere fra comando e funzione è quindi solo stile: il motore
è lo stesso.

> [!NOTE]
> Le funzioni `LAYER.*` richiedono la qualifica sul **namespace** `LAYER` (come
> `GRAPHICS.POINT(...)`): nessuna parentesi sui comandi, parentesi sempre sulle funzioni.

---

## 2. Come si vede un layer

Un layer **non** compone lo schermo da solo. Le pagine sono l'unico proprietario della
composizione: primitive, sprite, `SCENE PRESENT`, `CANVAS BLIT` e `SCREENSHOT` convergono
tutti lì. Il layer è una superficie che **scrive in una pagina**:

```
SCREEN 12                 ' pagina attiva
LAYER CREATE 1, 8, 4 INTO a
LAYER PALETTE a, 2, 65280
LAYER CLEAR a, 0
LAYER SET a, 1, 1, 2
LAYER BLIT                ' compone i layer nella pagina attiva
```

`LAYER BLIT` senza una pagina attiva è un **errore** (non un comando muto): il layer si vede
solo passando da una pagina. La trasparenza non è un canale alpha: è **l'indice 0** di un
layer non opaco, che lascia vedere i layer sotto.

---

## 3. Layer e CANVAS: la differenza

| | `CANVAS` | `LAYER` |
|---|---|---|
| Contenuto di un pixel | colore ARGB a **colore diretto** | **indice** 0..255 |
| Colori | uno per pixel | una **palette per layer** (`LAYER PALETTE`) |
| Lettura | `CANVAS GET` → colore impaccato | `LAYER GET` → **indice** (entrambi `-1` fuori range) |
| Ordine | uno sopra l'altro, a mano (`CANVAS BLIT c`) | **priorità** (`LAYER PRIORITY`) e `LAYER BLIT` compone tutti |
| Scopo | buffer di disegno generico | gli strati del riferimento (sfondo, tile, testo, grafica, sprite) |

In breve: un canvas è una superficie a colore diretto, un layer è una superficie indicizzata
con palette propria. Cambiare la palette di un layer cambia i colori di tutti i suoi pixel
senza riscriverli.

---

## 4. Errori e limiti

Ogni rifiuto di una **scrittura** è un **errore BASIC catturabile** (`TRY`/`CATCH`), mai un
comando muto; le **letture** non sollevano mai e rendono `-1`:

| Situazione | Esito |
|---|---|
| `CREATE` con `kind` fuori 0..4, `w`/`h` ≤ 0, o 8 layer già vivi | errore; `id` non viene assegnato |
| `FREE`/`PRIORITY`/`CLEAR`/`SET`/`PALETTE` con handle ignoto | errore |
| `SET` con coordinate fuori dal layer | errore |
| `GET … INTO` con handle ignoto o coordinate fuori | **scrive `-1`** nel target (non solleva) |
| `CLEAR`/`SET`/`PALETTE` con `indice` fuori 0..255 | errore |
| `BLIT` senza pagina attiva | errore |
| `BACKDROP` con `rgb` fuori 0..0xFFFFFF | errore |
| `rgb` con bit alti (alpha) | accettato: i bit oltre `0xFFFFFF` sono **ignorati** |
| letture `LAYER.WIDTH/HEIGHT/PRIORITY/GET` con handle ignoto o coordinate fuori | **rendono `-1`** (non sollevano) |

`LAYER RESET` non è un errore nemmeno con zero layer: azzera il motore (handle tutti
invalidi, backdrop nero, contatore degli id riparte da 1).

L'`INTO` è obbligatorio su `CREATE` e `GET` (sono le due forme che producono un valore) e
**vietato** sulle altre: una clausola accettata e poi ignorata sarebbe un comando muto.

---

## 5. Esempio completo

`shared/samples/graphics/LayerSurface.bas`: due layer (un 8×4 "tile" e un 4×2 "sprite" con
priorità 9), palette per indice, una riga di pixel, la rilettura con `LAYER GET`, la
composizione con `LAYER BLIT`, le letture come funzioni (`LAYER.WIDTH/HEIGHT/PRIORITY/GET`,
`LAYER.COUNT`), le operazioni globali `LAYER BACKDROP` e `LAYER RESET`, e la chiusura con
`FREE` (incluso il doppio `FREE`, che è un errore atteso e catturato). Il MiniTest corrispondente è
`shared/minitests/graphics/layer_surface.bas`.
