# TEXTSCREEN — Guida utente

`TEXTSCREEN` dà accesso allo **schermo di testo 80×25 a celle** del riferimento: una griglia
di **2000 celle** da **8×12 pixel** (640×300), ognuna con un carattere, una **penna** e una
**carta** propri, un cursore con a capo automatico, TAB a zone di 8 e scroll.

Il motore vive **una sola volta**, in `native/gmb_runtime_c/src/gmb_graphics_textscreen.c`
(`gmb_gfx_textscreen_*`): le quattro gambe lo chiamano, nessun backend ne tiene una copia.
Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), con gli stessi
parametri e gli stessi risultati.

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Accensione | `TEXTSCREEN ON` | accende la modalità, **azzera** la griglia con penna/carta correnti e riporta il cursore a `0,0`; con uno `SCREEN` aperto porta la pagina a 640×300 pixel **nativi** |
| Spegnimento | `TEXTSCREEN OFF` | spegne la modalità **conservando** la griglia (si può riaccendere senza perdere il testo) |
| Pulizia | `TEXTSCREEN CLEAR` | riempie le 2000 celle di spazi con penna/carta correnti e riporta il cursore a `0,0` |
| Penna e carta | `TEXTSCREEN PEN fg, bg` | colori delle scritture successive; `-1` lascia il colore invariato |
| Cursore | `TEXTSCREEN LOCATE col, row` | porta il cursore alla cella (`col`, `row`), **0-based**, fuori range **clampato** |
| Scrittura | `TEXTSCREEN WRITE testo$` | scrive al cursore: `\n` a capo in colonna 0, `\r` ignorato, TAB alla zona di 8 successiva riempita di spazi, a capo automatico a fine riga e **scroll** in fondo |
| Scroll | `TEXTSCREEN SCROLL righe` | fa scorrere la griglia verso l'alto di `righe` (≥ 1); le righe liberate prendono carta e penna correnti |
| Disegno | `TEXTSCREEN RENDER` | disegna le 2000 celle sulla **pagina attiva** (canvas se c'è), dall'angolo in alto a sinistra |

`TEXTSCREEN` è un **comando** con un `TokenKind` proprio: niente parentesi, niente `IMPORT` —
è una parola del linguaggio, non un membro di un dominio. Il sottocomando segue sulla stessa
riga.

| Parametro | Tipo | Significato |
|---|---|---|
| `fg`, `bg` | colore | indice di palette o RGB diretto col flag `0x40000000`; `-1` = invariato |
| `col` | 0..79 | colonna della cella (clampata) |
| `row` | 0..24 | riga della cella (clampata) |
| `righe` | ≥ 1 | righe da scorrere (oltre 25 vale 25) |
| `testo$` | stringa | testo da scrivere; può contenere `CHR(9)`, `CHR(10)`, `CHR(13)` |

Il cursore è **0-based** come le letture: dopo `LOCATE 0, 24` e `WRITE "Z"` il cursore è a
`1, 24`; lo scroll scatta solo quando la scrittura supera la colonna 79.

### 1.1 Letture come funzioni

Le misure e le letture di cella sono **funzioni** (parentesi, valore di ritorno), perché
leggono e non cambiano nulla:

| Funzione | Risultato |
|---|---|
| `TEXTSCREENON()` | `1` se la modalità è accesa, `0` se spenta |
| `TEXTSCREENCOLS()` | colonne della griglia: `80` |
| `TEXTSCREENROWS()` | righe della griglia: `25` |
| `TEXTSCREENX()` | colonna del cursore (0..79) |
| `TEXTSCREENY()` | riga del cursore (0..24) |
| `TEXTSCREENCHAR(col, row)` | codice del carattere nella cella; `-1` fuori griglia |
| `TEXTSCREENFG(col, row)` | penna della cella, RGB `0x00RRGGBB`; `-1` fuori griglia |
| `TEXTSCREENBG(col, row)` | carta della cella, RGB `0x00RRGGBB`; `-1` fuori griglia |

```basic
DIM ch AS INTEGER
DIM fg AS INTEGER
DIM oob AS INTEGER

SCREEN 12
TEXTSCREEN ON
TEXTSCREEN PEN 1090519039, 1073742079   ' bianco su blu (RGB diretto)
TEXTSCREEN LOCATE 0, 0
TEXTSCREEN WRITE "CIAO"
ch = TEXTSCREENCHAR(0, 0)
fg = TEXTSCREENFG(0, 0)
oob = TEXTSCREENCHAR(80, 0)
SCREEN 0                                ' con SCREEN attivo PRINT non va su stdout
PRINT ch                                ' 67
PRINT fg                                ' 16777215
PRINT oob                               ' -1, fuori griglia
```

**Canone unico: leggere rende `-1`, scrivere è un errore.** Le otto funzioni non sollevano
mai: coordinate fuori dalla griglia rendono `-1`, senza clamp silenzioso. I comandi che
**scrivono** sollevano un errore BASIC catturabile (`ERR 5`): un rifiuto su una scrittura non
deve passare inosservato.

> [!NOTE]
> Le letture sono funzioni globali (`TEXTSCREENCHAR(...)`), non metodi qualificati: è la
> stessa forma delle letture degli sprite (`SPRITEX(id)`), e non richiedono `GRAPHICS.`.

---

## 2. Come si vede il text screen

Il modello **non** disegna da solo. `TEXTSCREEN RENDER` è **esplicito**: chi compone decide
l'ordine con sprite e layer, e il disegno avviene sulla pagina attiva.

```basic
SCREEN 12                 ' pagina attiva
TEXTSCREEN ON             ' griglia 80×25, pagina a 640×300 nativi
TEXTSCREEN PEN 16777215, 0
TEXTSCREEN LOCATE 2, 1
TEXTSCREEN WRITE "TEXTSCREEN 80x25"
TEXTSCREEN RENDER         ' disegna le 2000 celle sulla pagina
```

`RENDER` senza una pagina attiva è un **errore** (non un comando muto): il modello si vede
solo passando da una pagina. La pagina è 640×300 **pixel nativi**: il render-scale la divide,
quindi il target resta 640×300 come per `render_cells` del TUI.

Le celle già scritte **non** cambiano colore quando si cambia penna: ogni cella conserva la
penna e la carta con cui è stata scritta.

---

## 3. Text screen e TUI: la differenza

| | TUI (`PRINT`/`LOCATE` della console) | `TEXTSCREEN` |
|---|---|---|
| Dove vive | console di testo del programma | griglia nel motore grafico, con colori per cella |
| Disegno | il terminale/console la mostra | **esplicito** con `TEXTSCREEN RENDER` sulla pagina |
| Lettura | non c'è una lettura di cella | `TEXTSCREENCHAR/FG/BG(col,row)` |
| Uso | output di testo del programma | schermata di gioco a celle, sopra sprite e layer |

In breve: la TUI è la console; il text screen è una **superficie di gioco** che si compone
con il resto della grafica.

---

## 4. Errori e limiti

Ogni rifiuto di una **scrittura** è un **errore BASIC catturabile** (`TRY`/`CATCH`), mai un
comando muto; le **letture** non sollevano mai e rendono `-1`:

| Situazione | Esito |
|---|---|
| `WRITE` a modalità **spenta** | errore (`ERR 5`) |
| `SCROLL` a modalità spenta o con `righe` < 1 | errore (`ERR 5`) |
| `CLEAR` a modalità spenta | errore (`ERR 5`) |
| `RENDER` a modalità spenta o senza pagina attiva | errore (`ERR 5`) |
| `LOCATE` con coordinate fuori griglia | **clamp** a `0..79` / `0..24` (non è un errore) |
| `SCROLL` con `righe` > 25 | scorre 25 righe (non è un errore) |
| `PEN` con un colore `-1` | quel colore resta invariato |
| letture `TEXTSCREENCHAR/FG/BG` fuori griglia | **rendono `-1`** (non sollevano) |

`TEXTSCREEN ON` **azzera** la griglia: il testo precedente non torna. `TEXTSCREEN OFF` invece
la **conserva** (e le letture restano possibili); per ripartire da una griglia pulita si usa
`TEXTSCREEN CLEAR` a schermo acceso, oppure `ON` di nuovo.

---

## 5. Esempio completo

`shared/samples/graphics/TextScreen.bas`: accensione con `SCREEN 12`, intestazione su due
righe con penna gialla su carta blu, una riga tabulata, `TEXTSCREEN RENDER`, poi le letture
(`TEXTSCREENX/Y`, `TEXTSCREENCHAR/FG/BG`) stampate dopo `SCREEN 0` per restare confrontabili
sulle quattro gambe. Il MiniTest corrispondente è
`shared/minitests/graphics/textscreen_parity.bas`: modalità spenta/accaesa, penna e carta per
cella, letture fuori griglia, `\n`, TAB, a capo automatico con scroll, `OFF` che conserva,
`WRITE` a modo spento come `ERR 5` catturato, `ON` che azzera, `SCROLL` esplicito e `CLEAR`.
