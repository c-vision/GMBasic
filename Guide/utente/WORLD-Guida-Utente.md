# WORLD — guida utente (mondi a settori)

`WORLD` è il dominio del motore 3D che descrive un **mondo a settori**: stanze (settori) con
pavimento, soffitto e texture, delimitate da **pareti**; una parete che ha un settore dietro è un
**portale** (una porta, una finestra, un passaggio). È il modello dei giochi in prima persona
stile Doom/Duke, dove si cammina dentro le stanze invece di guardarle da fuori.

Il dominio è di **simulazione**: si carica un mondo, gli si fa scorrere il tempo, si muovono
pavimenti e soffitti (porte, ascensori), si animano e si fanno scorrere le texture, si accendono
lampade. Il **disegno** del mondo (un raggio per colonna di schermo, pavimenti prospettici, sky)
vive nel runtime C (`gmb_3d_world_render`) e non è ancora un comando BASIC: da BASIC si legge e si
simula lo stato, e le immagini del motore sono coperte dalle golden dell'oracolo
(`tools/sh/check_3d_oracle.sh`). Per una scena **a mesh** c'è `SCENE` (vedi
[SCENE-Guida-Utente.md](SCENE-Guida-Utente.md)).

Due regole valgono prima di tutto il resto:

* **`IMPORT WORLD` è obbligatoria.** Il dominio non è implicito: senza l'import il programma non
  compila (`namespace non importato: WORLD`), sia per i comandi sia per le letture `WORLD.…()`.
* **Il BASIC non maneggia handle.** C'è **un solo mondo corrente per processo**, come per
  `DBF`/`ISAM`: `WORLD LOAD` lo apre (sostituendo il precedente), `WORLD CLOSE` lo chiude. Dopo il
  close le letture tornano ai valori "senza mondo" (§5), e questo è l'unico modo di osservare che
  il close è avvenuto.

---

## 1. Comandi e letture

Come in tutto il linguaggio (AGENTS §1): un'**azione** è un comando a spazio **senza parentesi**,
una **lettura** è una funzione qualificata **con parentesi**.

| comando | argomenti | che cosa fa |
|---|---|---|
| `WORLD LOAD` | `path$` | carica il mondo corrente, in modo **atomico** (§3.6) |
| `WORLD CLOSE` | — | libera il mondo corrente |
| `WORLD TICK` | `secondi` | fa avanzare la simulazione a **passi fissi** (§6) |
| `WORLD SECMOVE` | `settore, velocità, pavimento[, soffitto]` | porta il pavimento (e il soffitto) a una quota, a velocità data |
| `WORLD HEIGHT` | `settore` | **ferma** il mover del settore alla quota in cui si trova |
| `WORLD ANIM` | `settore, prima, quante, fps` | cicla le picture del settore |
| `WORLD SCROLL` | `settore, what, u/s, v/s` | fa scorrere piani (`what` = 0) o pareti (`what` = 1) |
| `WORLD LIGHTFX` | `settore, modo, quantità, rate` | effetto di luce dinamica sul settore |
| `WORLD LAMP` | `x, y, z, raggio, livello` | aggiunge una lampada puntiforme al mondo |
| `WORLD PORTALHOLE` | `settore, x0, y0, x1, y1, to` | apre un buco rettangolare tra due settori sovrapposti (§3) |

| lettura | torna |
|---|---|
| `WORLD.MOVING(settore)` | `−1` se il settore si sta muovendo, `0` se è fermo |
| `WORLD.LIGHTNOW(settore)` | fattore di luce attuale del settore (`1` = piena) |
| `WORLD.TIME()` | tempo **simulato** in secondi |
| `WORLD.FLOORZ(settore)` | quota attuale del pavimento |
| `WORLD.CEILZ(settore)` | quota attuale del soffitto |
| `WORLD.HOLES(settore)` | numero di buchi fra piani che toccano il settore (`0` se nessuno) |

Il percorso di `WORLD LOAD` è **relativo alla cartella del programma**, come `TEXTURE` e
`SCENE LOAD`; il gate `tools/sh/check_3d_assets.sh` verifica che ogni riferimento
`WORLD LOAD "…"` dei programmi 3D risolva davvero.

---

## 2. Il documento `.gmbscene` (`kind:"sectors"`)

Un mondo è un **documento JSON** in formato `gmb-3d` versione 1, con `kind` **obbligatorio**:
`"sectors"` per `WORLD`, `"mesh"` per `SCENE LOAD`. Le chiavi che il loader dei settori legge sono
esattamente quelle di questa tabella (le altre sono ignorate):

| chiave | dove | significato |
|---|---|---|
| `format` | radice | deve essere `"gmb-3d"` |
| `version` | radice | deve essere `1` (una versione maggiore è un **rifiuto esplicito**, non un'interpretazione) |
| `kind` | radice | `"sectors"`; un documento `"mesh"` è rifiutato con il nome trovato |
| `environment.fog` | radice | distanza di oscuramento (0 = nessuno) |
| `environment.fogColor` | radice | colore `"#RRGGBB"` dell'oscuramento |
| `textures[]` | radice | texture **generate**: `{ w, h, a, b, checker }` — due colori `"#RRGGBB"` a scacchiera di lato `checker` |
| `lamps[]` | radice | `{ x, y, z, radius, level }`, massimo **8** per mondo |
| `sectors[]` | radice | i settori, in ordine: l'indice è la loro identità (che `SECMOVE`/`HEIGHT`/`ANIM`/`SCROLL`/`LIGHTFX` nominano) |
| `sectors[].floor` / `.ceil` | settore | quote di pavimento e soffitto |
| `sectors[].floorTex` / `.ceilTex` | settore | **indici** nella lista `textures` |
| `sectors[].flags` | settore | bit di settore (0 = normale) |
| `sectors[].light` | settore | fattore di luce `0…1` (default `1` = piena); `LIGHTFX` lo modula a runtime |
| `sectors[].walls[]` | settore | `{ x0, y0, x1, y1, to, tex, flags, bottom, top }` |

**Assi.** Nel dominio `WORLD` il **piano è `(x, y)`** e la **quota è `z`** — la convenzione dei
mondi a settori, coerente con `WORLD.FLOORZ`/`CEILZ` e con le pareti del documento. (Nel dominio
`SCENE`, che disegna mesh, l'altezza è invece `y`: sono due convenzioni diverse, dichiarate nella
specifica `C-DIVERGE-AXES`.)

**Pareti.** `to` = `−1` è una **parete solida**; `to` = N è un **portale** verso il settore N, e in
quel caso `bottom`/`top` sono l'apertura (il varco) e servono `top > bottom`. I `flags` sono bit
**del lato**: `1` masked (l'immagine si disegna sopra l'apertura), `2` il movimento non passa
(finestra, ringhiera), `4` non passano colpi e linea di vista (vetro smerigliato), `8` la parete
mostra il cielo, `16` traslucida. Su una finestra i flag vanno messi su **entrambe** le pareti.

**Esempio minimo completo** (due stanze con una porta alta 48, soffitto 64):

```json
{ "format": "gmb-3d", "version": 1, "kind": "sectors",
  "environment": { "fog": 0, "fogColor": "#101418" },
  "textures": [
    { "w": 32, "h": 32, "a": "#6a6a72", "b": "#82828c", "checker": 16 },
    { "w": 32, "h": 32, "a": "#3a4a3a", "b": "#4a5e4a", "checker": 8 }
  ],
  "lamps": [ { "x": 32, "y": 32, "z": 56, "radius": 56, "level": 0.5 } ],
  "sectors": [
    { "floor": 0, "ceil": 64, "floorTex": 0, "ceilTex": 0, "light": 1, "walls": [
      { "x0": 0,  "y0": 0,  "x1": 64, "y1": 0,  "to": -1, "tex": 0 },
      { "x0": 64, "y0": 0,  "x1": 64, "y1": 16, "to": -1, "tex": 0 },
      { "x0": 64, "y0": 16, "x1": 64, "y1": 48, "to": 1,  "tex": 1, "bottom": 0, "top": 48 },
      { "x0": 64, "y0": 48, "x1": 64, "y1": 64, "to": -1, "tex": 0 },
      { "x0": 64, "y0": 64, "x1": 0,  "y1": 64, "to": -1, "tex": 0 },
      { "x0": 0,  "y0": 64, "x1": 0,  "y1": 0,  "to": -1, "tex": 0 } ] },

    { "floor": 0, "ceil": 64, "floorTex": 1, "ceilTex": 1, "light": 1, "walls": [
      { "x0": 64,  "y0": 0,  "x1": 128, "y1": 0,  "to": -1, "tex": 0 },
      { "x0": 128, "y0": 0,  "x1": 128, "y1": 64, "to": -1, "tex": 0 },
      { "x0": 128, "y0": 64, "x1": 64,  "y1": 64, "to": -1, "tex": 0 },
      { "x0": 64,  "y0": 64, "x1": 64,  "y1": 48, "to": -1, "tex": 0 },
      { "x0": 64,  "y0": 48, "x1": 64,  "y1": 16, "to": 0,  "tex": 1, "bottom": 0, "top": 48 },
      { "x0": 64,  "y0": 16, "x1": 64,  "y1": 0,  "to": -1, "tex": 0 } ] }
  ]
}
```

### 2.1 Regole di authoring (tutte **fatali** nel load)

Il loader valida il documento **prima** di installarlo; ogni violazione è un errore che **nomina
l'elemento** (`sectors[0]: …`, `sectors[0].walls[2]: …`) e il `LOAD` fallisce. Non esistono
avvisi: un mondo che si carica ma si disegna male non è mai preferibile a un errore che dice dove.

| regola | esempio di messaggio |
|---|---|
| `sectors` esiste e non è vuoto | `sectors: manca o è vuoto (kind:"sectors")` |
| ogni settore ha **≥ 3 pareti** (è chiuso) | `sectors[0]: 2 pareti (minimo 3, settore non chiuso)` |
| `ceil > floor` | `sectors[0]: soffitto (32.0) <= pavimento (64.0)` |
| nessuna parete di lunghezza zero | `sectors[0].walls[1]: parete di lunghezza zero` |
| `to` punta a un settore **esistente** | `sectors[0].walls[2]: to=7 non è un altro settore` |
| `tex` esiste nella lista `textures` | `sectors[0].walls[0]: tex=3 non esiste` |
| un portale ha un'apertura (`top > bottom`) | `sectors[0].walls[2]: portale senza apertura (top<=bottom)` |
| un portale è elencato **da entrambi** i lati, con gli **stessi estremi** invertiti | rifiuto del load |
| lampade entro il limite e valide | `lamps: più di 8 lampade`, `lamps[0]: radius o level non validi` |

**Ordine delle pareti.** Si elencano in senso **antiorario** attorno al settore visto dall'alto (il
piano `x, y`): così la texture scorre da sinistra a destra. I **buchi** (pilastri) si elencano in
senso orario. Un ordine sbagliato non è un errore di caricamento: specchia l'immagine.

### 2.2 Limiti

| limite | valore | dove |
|---|---|---|
| settori per mondo | 4096 (`0…4095`) | loader |
| pareti per settore | 512 | loader |
| lampade per mondo | 8 | loader e `WORLD LAMP` |
| picture (texture) | indice in `textures`, fino a 1024×1024 | loader |
| portali attraversati da un raggio | 64 | renderer |
| pareti traslucide per colonna | 4 | renderer |
| buchi fra piani per mondo | 64 | `WORLD PORTALHOLE` |

---

## 3. Comandi in dettaglio

### `WORLD LOAD path$`

Apre il mondo **corrente**. Il documento deve essere `kind:"sectors"` (§2).

* **Atomico**: il file si legge, si parsa e si valida **prima**; se qualcosa non torna il mondo
  precedente resta valido e intatto (nessun mezzo mondo in memoria).
* **Path** relativo alla cartella del programma.
* **Dentro un task GPM** la lettura del file avviene **fuori dal worker** e il task **parca**
  (R11): il resto del gioco continua e nessun thread resta bloccato. Fuori da un task (tool,
  oracolo) la lettura è sincrona.
* **Errori**: quale elemento ha rotto e perché, come errore BASIC catturabile con `TRY`/`CATCH` o
  `ON ERROR` (§7). Un documento `kind:"mesh"` è rifiutato con il nome del kind trovato: è il caso
  "file sbagliato", e il messaggio lo dice subito.

```basic
IMPORT WORLD
WORLD LOAD "worlds/demo.gmbscene"
PRINT "pavimento atrio: "; WORLD.FLOORZ(0)
```

### `WORLD CLOSE`

Libera il mondo corrente. È un **no-op senza mondo** (nessun errore). Dopo il close:

* `WORLD.TIME()` torna `0`, `WORLD.MOVING()` torna `−1`, `WORLD.LIGHTNOW()` torna `0`,
  `WORLD.FLOORZ()`/`CEILZ()` tornano `0`;
* i comandi che richiedono un mondo danno l'errore
  `WORLD: nessun mondo caricato (usa WORLD LOAD)`.

```basic
WORLD TICK 1
WORLD CLOSE
PRINT INT(WORLD.TIME() * 60)      ' 0: il close è avvenuto davvero
```

### `WORLD TICK secondi`

Fa avanzare la simulazione. **Non** è "avanza della durata chiesta": i secondi si **accodano** e
il mondo procede a **passi fissi** di 1/60 s (§6).

* `secondi ≤ 0` è un no-op senza errore.
* Un solo `TICK` non accoda più di **10 secondi**: l'eccesso si scarta (un hitch non fa spirale).
* `WORLD.TIME()` è il tempo **simulato** (passi × 1/60), non l'orologio di sistema.

```basic
WORLD TICK 0.005
WORLD TICK 0.005
WORLD TICK 0.005
PRINT INT(WORLD.TIME() * 60 + 0.5)   ' 0: 15 ms non bastano a un passo da 16,6
WORLD TICK 0.002
PRINT INT(WORLD.TIME() * 60 + 0.5)   ' 1
```

### `WORLD SECMOVE settore, velocità, pavimento[, soffitto]`

Avvia un **mover**: il pavimento del settore si sposta verso la quota data a `velocità` unità al
secondo, un passo alla volta (non salta alla destinazione). Con il quarto argomento si muove
**anche il soffitto**, alla stessa velocità: il mover resta in moto finché **entrambe** le quote
non sono arrivate.

| argomento | significato |
|---|---|
| `settore` | indice del settore (0…n−1) |
| `velocità` | unità al secondo, **> 0** |
| `pavimento` | quota di destinazione del pavimento |
| `soffitto` | facoltativo: quota di destinazione del soffitto, **> pavimento** |

Errori (senza muovere niente): settore inesistente, velocità non positiva, soffitto non sopra il
pavimento. Lo stato si osserva con `WORLD.MOVING`/`WORLD.FLOORZ`/`WORLD.CEILZ`.

```basic
WORLD SECMOVE 1, 56, 28        ' pavimento da 0 a 28 a 56 u/s: mezzo secondo
WORLD TICK 0.25
PRINT WORLD.FLOORZ(1); WORLD.MOVING(1)   ' 14   -1
WORLD SECMOVE 2, 128, 16, 48   ' porta: pavimento 0→16, soffitto 64→48
```

### `WORLD HEIGHT settore`

Ferma il mover del settore **alla quota in cui si trova** e non restituisce niente: le quote si
leggono con `WORLD.FLOORZ`/`CEILZ`. È la separazione voluta: **leggere** una quota non deve fermare
un ascensore (un HUD che mostra l'altezza lo bloccherebbe), **fermarlo** è un comando.

```basic
WORLD SECMOVE 3, 60, 100
WORLD TICK 0.5
WORLD HEIGHT 3                 ' fermo a 30, per sempre
WORLD TICK 1
PRINT WORLD.MOVING(3); WORLD.FLOORZ(3)   ' 0   30
```

### `WORLD ANIM settore, prima, quante, fps`

Cicla le **picture** del settore: dalla picture `prima` per `quante` picture a `fps`, in loop. Tocca
le picture di pavimento e soffitto del settore e **nient'altro** (quote, mover, orologio restano
quelli).

Errori: settore inesistente, `prima < 0`, `quante ≤ 0`, `fps ≤ 0`, oppure `prima + quante` oltre il
numero di picture del mondo.

```basic
WORLD ANIM 0, 0, 4, 4          ' picture 0..3 a 4 fps
```

### `WORLD SCROLL settore, what, u/s, v/s`

Fa scorrere le texture del settore, integrate dal passo fisso.

| `what` | che cosa scorre |
|---|---|
| `0` | **piani**: pavimento e soffitto |
| `1` | **pareti** del settore |

`u/s` e `v/s` sono unità di texture al secondo; entrambi a `0` **spengono** lo scorrimento di quel
bersaglio. Un `what` diverso da `0`/`1` è un errore esplicito (`scroll: what 0 = piani, 1 = pareti`).

```basic
WORLD SCROLL 0, 0, 8, 0        ' piani che scorrono in orizzontale
WORLD SCROLL 0, 1, 0, 4        ' pareti che scorrono in verticale
```

### `WORLD LIGHTFX settore, modo, quantità, rate`

Effetto di luce dinamica sul settore; il valore attuale si legge con `WORLD.LIGHTNOW`.

| `modo` | effetto | formula |
|---|---|---|
| `0` | **spegne** l'effetto e riporta la luce a `1` | — |
| `1` | **flicker** casuale fra `luce − quantità` e `luce` | nuovo valore a ogni periodo |
| `2` | **pulse** sinusoidale | `1 + quantità × sin(2π × fase)` |
| `3` | **strobe** a mezzo periodo | prima metà piena, seconda metà `1 − quantità` |

`quantità` si clampa `0…1`; `rate` è in Hz ed è obbligatoria **> 0** per i modi 1–3. Errori: settore
inesistente, modo fuori `0…3`, rate non positiva.

```basic
WORLD LIGHTFX 4, 2, 0.5, 1     ' pulse ±50% a 1 Hz
WORLD TICK 0.25
PRINT WORLD.LIGHTNOW(4)        ' 1.5
WORLD LIGHTFX 4, 0, 0, 1       ' torna a 1
```

### `WORLD LAMP x, y, z, raggio, livello`

Aggiunge una **lampada puntiforme**: schiarisce con falloff **lineare** fino a `raggio` e **non è
colorata** (schiarisce e basta, niente ombre). Le lampade si **sommano** a quelle del documento,
fino a un massimo di **8 per mondo**: la nona è un errore (`lamp: massimo 8 lampade per mondo`).

`raggio > 0`, `livello ≥ 0`. Una lampada non cambia la luce del settore: `WORLD.LIGHTNOW` resta
quella del documento (modulata da `LIGHTFX`).

```basic
WORLD LAMP 40, 40, 50, 90, 0.6
```

### `WORLD PORTALHOLE settore, x0, y0, x1, y1, to`

Apre un **buco rettangolare** tra due settori **sovrapposti**: `settore` e `to` sono i due settori
(anche in ordine inverso: il comando normalizza in basso `a` e alto `b`), `x0, y0, x1, y1` il
rettangolo nel piano `x, y` (`x0 < x1`, `y0 < y1`). I due settori devono esistere, essere distinti,
avere lo **stesso piano di contatto** (`b.floor_z == a.ceil_z`, tolleranza `1e-4`) e contenere
tutti e quattro gli angoli del rettangolo. Un settore può avere più buchi (fino a **64 per mondo**),
ma due buchi non possono sovrapporsi sullo stesso piano.

Il buco si **vede**: il raggio che attraversa il rettangolo prosegue nel settore sotto (o sopra) e
disegna ciò che c'è oltre, invece di fermarsi sul piano. Senza buchi il disegno è identico a prima.

```basic
WORLD PORTALHOLE 0, 16, 16, 48, 48, 1   ' buco tra il settore 0 (sopra) e il settore 1 (sotto)
PRINT WORLD.HOLES(0); " "; WORLD.HOLES(1) ' 1 1
```

Errori: settore inesistente o uguale, coordinate non finite, rettangolo vuoto o rovesciato, piani
non a contatto, angoli fuori da uno dei due settori, limite di 64 buchi, buco sovrapposto a un
altro sullo stesso piano. Un comando rifiutato non modifica il mondo.

---

## 4. Letture

Tutte sono **funzioni** (parentesi obbligatorie) e **non toccano lo stato**: leggono e basta.

| lettura | torna | senza mondo |
|---|---|---|
| `WORLD.MOVING(settore)` | `−1` in moto, `0` fermo | `−1` |
| `WORLD.LIGHTNOW(settore)` | fattore di luce (`1` = piena) | `0` |
| `WORLD.TIME()` | secondi simulati | `0` |
| `WORLD.FLOORZ(settore)` | quota del pavimento | `0` |
| `WORLD.CEILZ(settore)` | quota del soffitto | `0` |
| `WORLD.HOLES(settore)` | numero di buchi fra piani che toccano il settore | `0` |

`MOVING` è **per settore**: ascensori indipendenti sono esattamente questo, e avviarne uno non
muove gli altri. Le letture delle quote **non** fermano un mover: quello lo fa `WORLD HEIGHT`.

```basic
PRINT "ascensore in moto? "; WORLD.MOVING(3)
PRINT "pavimento="; WORLD.FLOORZ(3); " soffitto="; WORLD.CEILZ(3)
```

---

## 5. Tempo: passo fisso, non "tempo reale"

Il mondo avanza a **passi fissi** di **1/60 s** (`T-FIXED`), non della durata chiesta a `TICK`:

1. i secondi di ogni `TICK` si **accodano**;
2. finché la coda basta per un passo, si esegue **un passo intero** e si sottrae 1/60;
3. il residuo resta in coda per il `TICK` successivo;
4. un solo `TICK` non accoda più di **10 s**; raggiunto il tetto, la coda si azzera
   (`catch-up` limitato: un hitch non produce una raffica di frame).

Conseguenza pratica: **stessi `TICK` = stessi numeri**, su tutte e quattro le gambe e in ogni
esecuzione. Il tempo simulato è `passi × 1/60` e non dipende dall'orologio di sistema né dal frame
rate: è la ragione per cui i MiniTest possono confrontare valori esatti.

---

## 6. Errori e diagnosi

Tutti gli errori del dominio sono **errori BASIC** (mai no-op silenziosi), catturabili:

```basic
TRY
  WORLD LOAD "worlds/rotto.gmbscene"
CATCH e AS ERR
  PRINT "mappa rifiutata: "; e
END TRY
```

I messaggi del **load** nominano sempre l'elemento (`sectors[0]`, `sectors[1].walls[3]`,
`textures[2]`, `lamps[0]`), così l'autore sa dove guardare; i messaggi dei **comandi a mondo
caricato** nominano il verbo (`secmove: settore inesistente`, `lightfx: modo 0..3`,
`lamp: massimo 8 lampade per mondo`). Un comando rifiutato **non** modifica il mondo.

Per validare in blocco una cartella di mappe (CI, authoring) c'è il gate `tools/sh/check_3d_assets.sh`:
ogni `.gmbscene` con `kind:"sectors"` passa dal **loader vero** (`gmb_3d_oracle --world`) e i
documenti rotti devono essere rifiutati con il messaggio che nomina l'elemento. `WORLD CHECK`
**non esiste** come comando: la validazione sta nel load (specifica §12.2).

---

## 7. Disponibilità e dove vive il codice

Il dominio `WORLD` è disponibile su **tutte e quattro le gambe** — C99Native, IL, PCodeVM, VM/C —
con gli stessi valori: la simulazione è **una sola**, nel runtime C condiviso (§0bis).

| pezzo | file |
|---|---|
| comandi e letture BASIC (facciata senza logica) | `native/gmb_runtime_c/src/gmb_3d_world_cmd.c` (`gmb_world_*`) |
| loader del documento, validazione, R11 | `native/gmb_runtime_c/src/gmb_3d_io.c` |
| orologio, mover, animazioni, scroll, luce, lampade, buchi fra piani | `native/gmb_runtime_c/src/gmb_3d_time.c` |
| renderer a settori e buchi fra piani | `shared/libs/graphics/src/gm_gfx_sector.c` |
| contratto pubblico | `native/gmb_runtime_c/include/gmb_3d.h` |
| aggancio al linguaggio | TokenKind `World` + verbi, emitter C99, PCode/IL (`World3DNative`), VM/C (`gmb_vm_core.c`) |

---

## 8. Un programma completo

```basic
IMPORT WORLD

SUB Main()
  WORLD LOAD "worlds/demo.gmbscene"

  ' orologio simulato
  WORLD TICK 0.5
  PRINT "tick="; INT(WORLD.TIME() * 60 + 0.5)

  ' ascensore: pavimento 0 -> 32 a 64 u/s
  WORLD SECMOVE 1, 64, 32
  PRINT "in moto? "; WORLD.MOVING(1)
  WORLD TICK 0.5
  PRINT "arrivato: "; WORLD.MOVING(1); " pavimento="; WORLD.FLOORZ(1)

  ' porta: pavimento e soffitto insieme
  WORLD SECMOVE 2, 128, 16, 48
  WORLD TICK 0.5
  PRINT "porta: "; WORLD.FLOORZ(2); " / "; WORLD.CEILZ(2)

  ' trituratore fermato a metà corsa
  WORLD SECMOVE 3, 60, 100
  WORLD TICK 0.5
  WORLD HEIGHT 3
  PRINT "fermo a "; WORLD.FLOORZ(3)

  ' texture animate e in scorrimento
  WORLD ANIM 0, 0, 4, 4
  WORLD SCROLL 0, 0, 8, 0
  WORLD SCROLL 0, 1, 0, 4

  ' luce pulsante e una lampada in più
  WORLD LIGHTFX 4, 2, 0.5, 1
  WORLD TICK 0.25
  PRINT "luce="; WORLD.LIGHTNOW(4)
  WORLD LAMP 200, 64, 58, 56, 0.35

  WORLD CLOSE
  PRINT "dopo CLOSE: tick="; INT(WORLD.TIME() * 60)
END SUB
```

Il programma d'accettazione è **`shared/samples/3d/world_demo.bas`**: usa i **nove** comandi e le
**cinque** letture storiche, con valori stampati arrotondati al centesimo (la simulazione è a passi
fissi, ma i valori intermedi possono avere rumore di `float` nell'ultima cifra). Il sample
**`shared/samples/3d/PortalHole.bas`** copre `WORLD PORTALHOLE` e `WORLD.HOLES`.

---

## 9. MiniTest

Tutti in `shared/minitests/3d/`, con il valore atteso scritto in testa (`' EXPECT:`) e lo stesso
esito su C99Native, IL, PCode e VM/C:

| MiniTest | che cosa blocca |
|---|---|
| `world_load_close.bas` | load, tick e close: dopo `CLOSE` il tempo torna 0 |
| `world_reload.bas` | un secondo `LOAD` sostituisce il mondo; il fallito lo lascia intatto |
| `world_tick_accum.bas` | passo fisso con accumulo (5+5+5 ms ≠ un passo, +2 ms sì) |
| `world_tick_cap.bas` | il tetto di 10 s per `TICK`: l'eccesso non produce una raffica di passi |
| `world_tick_zero.bas` | `TICK` con secondi ≤ 0 è un no-op senza errore |
| `secmove_floor.bas`, `secmove_ceil.bas` | quota a velocità data, anche con il soffitto |
| `secmove_progress.bas` | la quota **avanza**, non salta alla destinazione |
| `secmove_slow.bas` | velocità basse: un passo alla volta |
| `secmove_invalid.bas` | argomenti invalidi: nessun mover parte, niente si muove |
| `height_stops.bas` | `HEIGHT` ferma il mover alla quota corrente |
| `height_bad_sector.bas` | `HEIGHT` su un settore inesistente: errore, nessun mover toccato |
| `floor_ceil_read.bas` | leggere le quote **non** ferma il mover (la differenza da `HEIGHT`) |
| `moving_idle.bas`, `moving_per_sector.bas` | `MOVING` per settore, `−1`/`0` |
| `anim_world.bas` | `ANIM` non tocca quote, mover né orologio |
| `scroll_world.bas` | `SCROLL` su piani e pareti, senza fermare l'orologio |
| `lightfx_pulse.bas`, `lightfx_strobe_off.bas` | modi 2 e 3, e modo 0 che spegne l'effetto |
| `lamp_world.bas` | la lampada si somma e **non** cambia la luce del settore |
| `world_portalhole.bas` | buco tra due settori sovrapposti: `HOLES` prima/dopo, validazione (settori, piani, angoli, sovrapposizione), reload |

Le invarianti di authoring (§2.1) sono provate dai **5 documenti volutamente rotti** del gate asset
(versione, `kind`, soffitto ≤ pavimento, `to` fuori range, indice texture fuori range), ognuno dei
quali **deve** essere rifiutato — se il loader ne accettasse uno, il gate fallisce — e dal MiniTest
`shared/minitests/3d/scene_load.bas` per `SCENE LOAD` (atomicità e `TRY`).

---

## 10. Che cosa non c'è ancora

* **Nessun handle**: un solo mondo per processo; per due mondi contemporanei servono due processi (o
  un futuro handle, che oggi non c'è).
* **Il disegno del mondo non è un comando BASIC**: il kernel c'è (`gmb_3d_world_render`, coperto
  dalle golden dell'oracolo) ma la superficie espone solo simulazione e letture. Per disegnare dal
  BASIC c'è il dominio `SCENE` (mesh) e, per l'HUD, la superficie 2D (layer, sprite, testo).
* **`WORLD CHECK`/`WORLD SAVE` non esistono**: la validazione sta nel load; il controllo in blocco è
  il gate `tools/sh/check_3d_assets.sh`.
* **Comandi del riferimento non ancora in superficie**: `SLOPE` (piani inclinati), `GHOST` (settori
  sfondo), `THINGTRANS` (thing con trasparenza), `SECTORAT`/`SECTORZ` come letture BASIC. Le
  invarianti e i limiti che li riguardano restano nella specifica
  ([3D-Specifica-Comportamenti.md](../../docs/3D-Specifica-Comportamenti.md), righe `W-*`).
