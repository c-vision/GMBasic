# SCENE — Guida utente

Il dominio `SCENE` espone al linguaggio BASIC il **renderer mesh** del motore 3D: si dichiara una
scena con oggetti e vertici, si imposta la camera e si rasterizza in un target ARGB con
depth buffer, taglio del frustum, back-face e UV prospettici. È pensato per il ciclo di un gioco
(`SCENE RENDER` una volta per frame), non per disegnare un'immagine statica una volta sola.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C), senza differenze di
parametri né di risultati: lo stato della scena vive **solo** nel runtime C e le gambe gestite
chiamano la stessa facciata.

---

## 1. Sintassi

Il dominio segue la regola del linguaggio: **il comando scrive, la funzione legge** (§1).

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `SCENE RESET` | azzera geometria, oggetti e camera |
| Comando | `SCENE CLEAR` | azzera geometria, oggetti, raggi, piste e skin (camera e impostazioni restano) |
| Comando | `SCENE VIEW w, h, fov` / `SCENE VIEW x, y, w, h, fov` | crea il target `w×h`, imposta il campo visivo **verticale** e, nella forma a cinque argomenti, la **destinazione** nella pagina 2D |
| Comando | `SCENE TEXTURE celle` | texture a scacchi procedurale (1…64 celle) |
| Comando | `SCENE TEXTURE "file.png"` | texture da un PNG su disco (stesso verbo, argomento stringa) |
| Comando | `SCENE TEXTURE n, <sorgente>` | carica lo **slot** `n` (`1…8`) e lo rende corrente |
| Comando | `SCENE OBJECT r, g, b [, flags [, luce]]` | apre un oggetto: tinta, flag di materiale e luce base |
| Comando | `SCENE OBJECT o` | rende **corrente** l'oggetto `o` (geometria e materiali restano) |
| Comando | `SCENE OBJECT o, flags` | rende corrente `o` e ne imposta i flag di materiale |
| Comando | `SCENE VERTEX x, y, z, u, v [, nx, ny, nz]` | aggiunge un vertice all'oggetto corrente |
| Comando | `SCENE VERTEX o, x, y, z, u, v [, nx, ny, nz]` | aggiunge il vertice all'oggetto **`o`**, senza cambiare il corrente |
| Comando | `SCENE QUAD a, b, c, d` | due triangoli sui quattro vertici indicati |
| Comando | `SCENE BOX x0, y0, z0, x1, y1, z1` | parallelepipedo: 24 vertici, 12 triangoli, UV per faccia |
| Comando | `SCENE BOX o, x0, y0, z0, x1, y1, z1` | lo stesso box, aggiunto all'oggetto **`o`** |
| Comando | `SCENE FACE o, a, b, c` | un triangolo sull'oggetto `o`, con indici **relativi** a quell'oggetto |
| Comando | `SCENE OBJPOS x, y, z, yaw` | posizione e rotazione dell'oggetto corrente |
| Comando | `SCENE OBJPOS o, x, y, z, yaw` | posizione e rotazione dell'oggetto **`o`** (stessa forma, un argomento in più) |
| Comando | `SCENE OBJSHOW o, on\|off` | `off` toglie l'oggetto `o` dal **disegno**, senza toccarne la geometria |
| Comando | `SCENE OBJLIGHT o, livello` | luce base `0…255` dell'oggetto `o` (il `luce` di `OBJECT`) |
| Comando | `SCENE CAMERA x, y, z, yaw, pitch [, roll]` | posizione (dell'**occhio**) e orientamento dell'osservatore, con tilt facoltativo |
| Comando | `SCENE PLAYER raggio, altezza, occhio, step` | misure della capsula del corpo |
| Comando | `SCENE MOVE avanti, destra` | sposta il corpo con collisione, scivolamento e gradini |
| Comando | `SCENE TURN dyaw [, dpitch]` | ruota lo sguardo, in gradi |
| Comando | `SCENE LIFT dy` | alza o abbassa il corpo di `dy` |
| Comando | `SCENE ZONE id, x1, y1, x2, y2, z1, z2 [, tag$]` | dichiara un volume nominato sul piano |
| Comando | `SCENE LIGHT dx, dy, dz, livello` | luce direzionale: normale di faccia, o per pixel se la mesh ha normali di vertice |
| Comando | `SCENE SHADOWS 0..2` | ombre della direzionale: 0 spento, 1 mappa dura, 2 PCF 2×2 |
| Comando | `SCENE FX 0..3` | post-effect sul frame: 0 spento, 1 vignette, 2 FXAA-lite, 3 entrambi |
| Comando | `SCENE PARTICLE n, x, y, z, size, r, g, b` | particella billboard colorata nello slot `n` (0..63) |
| Comando | `SCENE LAMP n, x, y, z, raggio, quantità` | lampada puntiforme (point), attenuazione lineare nel raggio |
| Comando | `SCENE LAMP n, x, y, z, raggio, quantità, dx, dy, dz, angolo` | lampada a cono (spot), semiangolo in gradi |
| Comando | `SCENE FOG d [, r, g, b]` | nebbia lineare alla distanza `d` (nero; con `r, g, b` si fonde verso il colore) |
| Comando | `SCENE FAR d` | oltre `d` la geometria si salta |
| Comando | `SCENE SKY repeat, shift` | cielo per angolo, con la texture corrente |
| Comando | `SCENE COLORMAP` | luce quantizzata a 32 livelli |
| Comando | `SCENE THING n, x, y, z, w, h` | billboard con la texture corrente |
| Comando | `SCENE THING POS n, x, y, z` | sposta la base del billboard `n` (posizione assoluta) |
| Comando | `SCENE THING MOVE n, dx, dy, dz` | sposta la base di `n` di `dx, dy, dz` (relativo) |
| Comando | `SCENE THING TEX n, tex` | texture del thing: `0` = corrente, `1…8` = slot del banco |
| Comando | `SCENE THING OFF n, uo, vo` | scosta le UV del thing di `uo, vo` unità di texture |
| Comando | `SCENE THING LIGHT n, livello` | luce base `0…255` del thing |
| Comando | `SCENE THING TRANS n, on\|off` | fusione al 50% col fondo (M-PALALPHA) |
| Comando | `SCENE SMOOTH on\|off` | filtro della texture: bilineare o nearest |
| Comando | `SCENE ALPHA on\|off` | alpha-test: i texel trasparenti si scartano o si disegnano |
| Comando | `SCENE TWOSIDED on\|off` | facce visibili da entrambi i lati (niente back-face cull) |
| Comando | `SCENE PICK on\|off` | buffer di id per pixel per `SCENE.PICK` (additivo, default off) |
| Comando | `SCENE SOFTWARE` | sceglie il renderer software (sempre disponibile) |
| Comando | `SCENE HARDWARE` | sceglie il renderer hardware OpenGL (errore catturabile se GPU/OpenGL assente) |
| Comando | `SCENE KEY o, t, x, y, z, yaw, pitch, roll` | keyframe TRS dell'oggetto al tempo `t` (secondi) |
| Comando | `SCENE TIME t` | tempo di scena: quello che `RENDER` usa per campionare le chiavi |
| Comando | `SCENE LOD o, dist, mesh` | oltre `dist` l'oggetto `o` disegna la geometria dell'oggetto `mesh` (il culling guarda quella disegnata) |
| Comando | `SCENE INSTANCE o, src` | `o` disegna geometria e materiale di `src`, con posizione, rotazione e colore di `o` |
| Comando | `SCENE RENDER` | rasterizza la scena nel target |
| Comando | `SCENE PRESENT` | copia il target 3D nella pagina 2D corrente |
| Comando | `SCENE SAVE path$` | salva il frame corrente in PNG |
| Comando | `SCENE SOUND n, freq, dur, x, y, z, dist, vol` | sorgente audio posizionale nello slot `n` (`1..16`): il listener è la camera |
| Comando | `SCENE TERRAIN <verbo> …` | terreno georeferenziato: `RESET`, `GRID`, `NODE`, `ORIGIN`, `TILE`, `SSE`, `RESIDENT`, `UPDATE`, `MORPH`, `MORPHFACTOR`, `SKIRT`, `SOURCE`, `ENCODING`, `CACHE`, `OFFLINE`, `PROFILE`, `HEIGHTFIELD`, `IMAGE`, `SHADOW`, `WATER`, `DETAIL`, `BAKETILE` (capitolo 4) |
| Funzione | `SCENE.VERTS()` | vertici dichiarati |
| Funzione | `SCENE.TRIS()` | triangoli dichiarati |
| Funzione | `SCENE.TEXSLOTS()` | slot del banco texture ancora liberi (`0…8`) |
| Funzione | `SCENE.DRAWN()` | triangoli effettivamente rasterizzati nell'ultimo `RENDER` |
| Funzione | `SCENE.CULLED()` | triangoli scartati (fuori frustum o back-face) |
| Funzione | `SCENE.PIXELS()` | pixel passati dal depth test nell'ultimo `RENDER` |
| Funzione | `SCENE.HASH()` | FNV-1a del frame (stesso frame ⇒ stesso numero) |
| Funzione | `SCENE.HWAVAIL()` | `1` se il renderer hardware è caricabile, `0` altrimenti |
| Funzione | `SCENE.RENDERER()` | renderer effettivo: `0` software, `1` hardware |
| Funzione | `SCENE.PIXEL(x, y)` | colore `0x00RRGGBB` del target, `−1` fuori dai limiti |
| Funzione | `SCENE.PICK(x, y)` | id dell'oggetto nel pixel: `0` fondo, `1..256` oggetto, `−1` senza target o fuori, `−2` buffer spento |
| Funzione | `SCENE.X()` / `SCENE.Y()` / `SCENE.Z()` | posizione dell'occhio (mondo) |
| Funzione | `SCENE.EYE()` | altezza dell'occhio sui piedi |
| Funzione | `SCENE.YAW()` / `SCENE.PITCH()` | orientamento in gradi |
| Funzione | `SCENE.HIT()` | esito dell'ultimo `MOVE`/`LIFT`: `1` parete, `2` fermo, `4` quota cambiata (maschera) |
| Funzione | `SCENE.FLOORAT(x, y, z)` | superficie calpestabile più alta a o sotto `y`, `−1000000` se nessuna |
| Funzione | `SCENE.CEILAT(x, y, z)` | soffitto più basso a o sopra `y`, `−1000000` se nessuno |
| Funzione | `SCENE.OBJON(o)` | `1` visibile, `0` spento con `OBJSHOW`, `−1` oggetto inesistente |
| Funzione | `SCENE.OBJX(o)` / `SCENE.OBJY(o)` / `SCENE.OBJZ(o)` | posizione dell'oggetto `o`, `−1000000` se non esiste |
| Funzione | `SCENE.OBJYAW(o)` | rotazione in gradi dell'oggetto `o`, `−1000000` se non esiste |
| Funzione | `SCENE.ZONE(x, y, z)` | id della prima zona che contiene il punto, `−1` se nessuna |
| Funzione | `SCENE.ZONETAG(id)` | tag della zona, `""` se l'id non esiste |
| Funzione | `SCENE.SOUNDGAIN(n)` | gain `0..1` della sorgente `n`, `−1` se vuoto o fuori `1..16` |
| Funzione | `SCENE.SOUNDPAN(n)` | pan `−1` sinistra … `+1` destra della sorgente `n`, `−2` se vuoto o fuori `1..16` |
| Funzione | `SCENE.TERRAINZ(lon, lat)` / `TERRAINMORPHZ(lon, lat)` / `TERRAINZENU(e, n)` | quota del campo, quota morphata e quota dal punto ENU (capitolo 4) |
| Funzione | `SCENE.TERRAINVALID(lon, lat)` / `TERRAINTILES()` / `TERRAINLOD(lon, lat)` / `TERRAINTRIS()` / `TERRAINTEX()` | tile del punto (`1`/`0`), tile residenti, lod più fine (`−1` se nessuno), triangoli del terreno, slot dell'immagine del terreno (`0` = nessuna) (capitolo 4) |

`IMPORT SCENE` è **obbligatoria**: il dominio non è implicito (come `WORLD` e `CLOCK`). Senza
l'import il programma non compila, sia per il comando sia per le letture qualificate:

```
namespace non importato: SCENE (aggiungi IMPORT SCENE).
```

---

## 2. Comandi

### `SCENE RESET`

Azzera vertici, triangoli, oggetti e statistiche, riporta la camera a `(0, 1.5, 6)` con
`yaw = pitch = 0` e fov `60`. **Non** libera il target: dopo un `RESET` si può ridichiarare la
scena e chiamare `RENDER` senza un nuovo `VIEW`.

### `SCENE CLEAR`

Azzera il **contenuto**: vertici, triangoli, oggetti, raggi, piste delle chiavi `KEY` e skin
(`BONES`/`WEIGHT`). L'oggetto corrente si chiude: il primo `OBJECT` dopo un `CLEAR` riparte da
`1`.

**Non** tocca la camera né la posizione del corpo, il target (`VIEW`), la texture, la luce
(`LIGHT`/`LAMP`), la nebbia (`FOG`/`FAR`), il cielo (`SKY`), `COLORMAP`, i flag (`SMOOTH`,
`ALPHA`, `TWOSIDED`, `AA`, `PICK`), le zone, le sorgenti audio e le statistiche storiche: si
azzera la scena, non l'ambiente. `CLEAR` **non libera** la memoria del target (un nuovo `VIEW`
non serve), ed è la differenza con `RESET`, che invece riporta anche la camera a `(0, 1.5, 6)`
fov `60`.

```basic
SCENE CLEAR                  ' stessa camera, stesso target, scena vuota
PRINT SCENE.VERTS(), SCENE.TRIS()   ' 0, 0
```

### `SCENE VIEW w, h, fov`

Alloca (o rialloca) il target `w×h` e lo riempie col fondo della scena (`0x0F1729`). `fov` è il
campo visivo **verticale** in gradi: valori validi `1 < fov < 179`, altrimenti il comando è
rifiutato e **il target precedente resta quello di prima**. Il rapporto d'aspetto è `w / h`.

#### Forma a cinque argomenti — `SCENE VIEW x, y, w, h, fov` (scissor)

Stesso target e stesso campo visivo della forma a tre; in più dichiara **dove** il frame atterra
nella pagina 2D: `PRESENT` lo copia in un sotto-rettangolo che parte da `(x, y)`, ritagliato
(**scissor**) ai bordi della pagina. `x, y` devono essere `0…8192`; `0, 0` equivale alla forma a
tre argomenti. La rasterizzazione non cambia: il target resta `w×h` e il clip del frustum è lo
stesso — cambia solo la destinazione della copia.

```basic
CANVAS NEW 320, 180 INTO pg : CANVAS USE pg
CANVAS CLEAR pg, 1

' pannello principale a tutto schermo
SCENE VIEW 0, 0, 320, 180, 55
SCENE RENDER : SCENE PRESENT

' pannello HUD 3D in basso a destra: 96x54, sopra il primo
SCENE VIEW 220, 122, 96, 54, 70
SCENE RENDER : SCENE PRESENT      ' scrive SOLO il rettangolo (220,122)-(315,175)
```

Semantica del ritaglio: un pannello che sborda a destra o in basso viene **troncato** (la parte
che non entra non è disegnata e non "va a capo" altrove); un pannello interamente fuori pagina
non scrive nulla e non è un errore. Serve a split-screen, minimappe e HUD 3D dentro una pagina
condivisa con la grafica 2D. La destinazione fa parte della **vista**, non del target: `RESET`
la riporta a `(0, 0)`, `SCENE CLEAR` no.

Prove: `shared/minitests/3d/scene_view_scissor.bas` (valori attesi, quattro gambe) e la golden
della pagina `shared/minitests/3d/golden/scissor.<rid>.png` (`gmb_3d_oracle --scissorcheck`,
nel gate `tools/sh/check_3d_oracle.sh`).

### `SCENE TEXTURE celle` / `SCENE TEXTURE "file.png"`

Definisce la texture della scena. È **un solo verbo con due forme**, distinte dal **tipo**
dell'argomento: un numero costruisce la scacchiera procedurale, una stringa carica un'immagine.

**Forma numerica — `SCENE TEXTURE celle`**

Scacchiera in scala di grigi di `celle × celle` quadrati, `8` pixel per cella (`1…64` celle ⇒
8…512 pixel di lato). Utile per le prove: non serve nessun file.

**Forma stringa — `SCENE TEXTURE "file.png"`**

Carica un **PNG** dal percorso indicato (relativo alla cwd del processo) e lo usa come materiale
di **tutti** i draw successivi:

```basic
SCENE TEXTURE "foto.png"           ' letterale
p$ = "tiles/granito.png"
SCENE TEXTURE p$                   ' variabile stringa: stessa forma
```

Parametri e semantica:

* **Formato**: solo PNG (RGB, RGBA, palette e trasparenza). Il decode è `png_decode`, l'unico del
  runtime: niente formati diversi, niente improvvisazione per gamba.
* **Dimensioni**: da 1 a **4096** pixel per lato; oltre, il comando è rifiutato.
* **Pixel**: ogni texel è RGBA8; l'alpha **0 scarta il frammento** (alpha-test), quindi un PNG con
  trasparenza ritaglia la geometria (foglie, grate, decal).
* **Orientamento**: la riga 0 del PNG resta in **alto** (convenzione di `gm_tex`), la stessa che
  usano le facce di `BOX` con UV `0…1`.
* **Filtro**: bilineare con wrap ripetuto: `SCENE VERTEX … 0, 10` fa ripetere la texture 10 volte.
* **Moltiplicazione**: il colore finale è texture × tinta dell'oggetto × luce di faccia. La tinta
  quindi **colora** la texture (`OBJECT 255, 200, 120` = caldo), non la sostituisce né la cancella.
* **Atomico**: se il file manca o non è un PNG valido, **la texture precedente resta** e la scena
  continua a disegnare con quella. L'errore si legge da `gmb_3d_last_error()` (come `WORLD LOAD`).
* **Durata**: la texture sopravvive a `SCENE RESET` (che azzera geometria e camera, non il
  materiale); per tornare alla scacchiera basta un `SCENE TEXTURE <celle>`.

Senza nessuna `TEXTURE` gli oggetti si disegnano col solo colore pieno della tinta: non è un
errore. La forma stringa è disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM,
VM/C) con gli stessi byte: la texture vive nel runtime C, le gambe gestite chiamano la stessa
facciata `gmb_scene_texture_file`.

Il PNG può essere RGB, RGBA (con trasparenza, utile con `SCENE ALPHA`) o a palette, con i
filtri standard delle righe: si leggono anche i PNG scritti da altri programmi, non solo quelli
salvati da `SCENE SAVE`.

MiniTest: `shared/minitests/3d/scene_texture_file.bas` (round-trip RENDER → SAVE → TEXTURE, con
anche il caso del file inesistente). Sample: `shared/samples/3d/TextureFile.bas`.

**Forma con lo slot — `SCENE TEXTURE n, celle` / `SCENE TEXTURE n, "file.png"`**

Il verbo ha anche un **banco di otto slot**: `n` è lo slot `1…8` (1-based) e la sorgente è la
stessa delle forme a un argomento, scelta dal **tipo** (numero = scacchiera, stringa = PNG).

```basic
SCENE TEXTURE 1, 4                 ' slot 1: scacchiera 4×4
SCENE TEXTURE 2, "pelle.png"       ' slot 2: PNG, e lo slot 2 diventa il corrente
SCENE THING TEX 3, 1               ' il solo billboard 3 usa lo slot 1
```

Caricare uno slot lo rende **corrente**: le forme a un argomento e i thing che non scelgono uno
slot continuano a usare quello corrente (`g_scene_tex` è l'alias dello slot corrente). Lo slot
`0` non esiste — `THING TEX n, 0` significa «usa il corrente». Un `n` fuori da `1…8` è un errore
BASIC catturabile e lascia intatti banco e slot corrente (atomico, come la forma a un
argomento). `SCENE RESET` non svuota il banco: le texture sono materiale, non geometria.

**Gli slot si condividono (P8/TEX-SHARE).** Un'immagine occupa **uno** slot anche se la citano
più cose: due `SCENE LOAD` dello stesso modello, due modelli che puntano allo stesso PNG, oppure
un `SCENE TEXTURE n, "x.png"` seguito da un modello che usa `x.png` finiscono sullo stesso slot
(la chiave è il **file canonico**). Il secondo caricamento non decodifica niente e non consuma
slot; le immagini *dentro* il GLB si riconoscono dai pixel, quindi la seconda copia viene
decodificata ma lo slot resta uno. `SCENE.TEXSLOTS()` dice quanti slot restano liberi, così un
programma sa se un altro modello ci sta prima di provarlo. Attenzione: sovrascrivere uno slot
condiviso (`SCENE TEXTURE n, …`) cambia l'immagine anche agli altri che lo usano. La palette di
un modello misto resta **per caricamento**: è la sua tabella di colori, non un'immagine.

MiniTest: `shared/minitests/3d/scene_texture_shared.bas` (condivisione fra LOAD e
`SCENE.TEXSLOTS()`), `shared/minitests/3d/scene_thing_opts.bas`.

### `SCENE OBJECT r, g, b [, flags [, luce]]`

Apre un **nuovo oggetto** e lo rende quello corrente: i `VERTEX`, `QUAD` e `BOX` successivi
appartengono a lui. `r, g, b` sono `0…255` e valgono come **tinta** (moltiplicata per la texture e
per la luce della faccia). Un oggetto senza vertici non disegna nulla.

I buffer della scena hanno **capacità dinamica**: partono da 512 oggetti, 32768 vertici e 16384
triangoli e **raddoppiano** quando la geometria cresce, quindi una scena da 200.000 triangoli
(16.667 box) è normale. La crescita avviene alla dichiarazione (`OBJECT`/`VERTEX`/`QUAD`/`BOX`),
mai durante `RENDER`: **il frame non alloca**, e `SCENE RESET` conserva la capacità acquisita
senza riallocare. I tetti restano come guardia di memoria — 65.536 oggetti, 4.194.304 vertici,
2.097.152 triangoli — e oltre il comando è rifiutato con un errore esplicito, lasciando la scena
com'era.

Con **cinque** argomenti si impostano anche i **flag di materiale** e la **luce base**
dell'oggetto:

| argomento | significato |
|---|---|
| `flags` | maschera: **1** masked (alpha-test), **2** traslucido (blend, disegnato per ultimo), **16** due lati. Gli altri bit si ignorano |
| `luce` | luce base `0…255` (default `255`), a cui le **lampade si sommano** |

La forma a tre argomenti resta identica (base `255`), quindi i programmi P3 non cambiano byte.
Flag e luce valgono per **quell'oggetto**, non per la scena: è la differenza rispetto a
`SMOOTH`/`ALPHA`/`TWOSIDED`, che sono globali. `flags` con bit `1` forza il masked anche con
`SCENE ALPHA OFF`; il bit `2` rende l'oggetto traslucido e lo sposta in fondo all'ordine di
disegno.

**Le forme che nominano un oggetto — `SCENE OBJECT o` / `SCENE OBJECT o, flags`**

Con **un** argomento il verbo non apre nulla: rende **corrente** l'oggetto `o` (`1…nobj`), così i
`VERTEX`/`QUAD`/`BOX` senza id tornano a scrivere lì. Con **due** argomenti rende corrente `o` e
ne imposta i flag di materiale (stessa maschera dei cinque argomenti, senza toccare tinta e
luce). Le forme si distinguono dall'**arità**, mai dal lessema: `OBJECT 1, 2` sono l'oggetto e i
flag, `OBJECT 1, 2, 3` è la tinta di un oggetto nuovo. La forma `OBJECT o, flags, luce` non
esiste, perché sarebbe indistinguibile dalla tinta a tre argomenti: per la luce c'è `OBJLIGHT`.

```basic
SCENE OBJECT 200, 90, 70      ' oggetto 1
SCENE BOX -4, 0, 0, -2, 2, 2
SCENE OBJECT 1                ' torna a scrivere nell'oggetto 1
SCENE OBJECT 2, 2             ' oggetto 2 corrente, traslucido
SCENE OBJLIGHT 2, 60
```

MiniTest: `shared/minitests/3d/scene_obj_reads.bas`.

### `SCENE VERTEX x, y, z, u, v`

Aggiunge un vertice **all'oggetto corrente** con la sua coordinata di texture `(u, v)` in unità
della texture (`u, v` in `0…1` coprono l'intera immagine). L'ordine dei vertici è quello del
poligono: `QUAD`/`BOX` li interpretano in quell'ordine.

**Winding**: i vertici si dichiarano in senso **antiorario visto da fuori**. Una faccia scritta al
contrario è una back-face e finisce in `SCENE.CULLED()`, non sullo schermo: se un oggetto
"sparisce", il primo sospetto è l'ordine dei vertici, non la camera.

**Forme a oggetto esplicito.** Con **6** argomenti il primo è l'oggetto: `SCENE VERTEX o, x, y, z,
u, v` scrive in `o` (`1…nobj`) **senza** cambiare l'oggetto corrente; con **9** argomenti la
forma porta anche la normale (`o, x, y, z, u, v, nx, ny, nz`), utile per la luce per vertice. La
forma a 8 argomenti (`x, y, z, u, v, nx, ny, nz`) resta quella dell'oggetto corrente. L'arità
decide tutto: 5 e 8 = corrente, 6 e 9 = `o` per primo.

```basic
SCENE OBJECT 200, 90, 70      ' oggetto 1
SCENE OBJECT 90, 200, 120     ' oggetto 2 (corrente)
SCENE VERTEX 1, -2, 0, 0, 0, 1   ' va nell'oggetto 1: il corrente resta il 2
```

### `SCENE QUAD a, b, c, d`

Due triangoli (`a-b-c` e `a-c-d`) sui vertici dell'oggetto corrente, indicati per **posizione**
(0 = primo vertice dell'oggetto, 1 = secondo, …). Utile per piani e pannelli.

### `SCENE BOX x0, y0, z0, x1, y1, z1`

Parallelepipedo allineato agli assi, in coordinate dell'oggetto: 24 vertici e 12 triangoli, con
UV `0…1` su ogni faccia. Le sei facce hanno **luci diverse** (`220, 160, 255, 110, 190, 140` per
`+X, −X, +Y, −Y, +Z, −Z`): è così che si legge il volume senza un modello di luce completo.

### `SCENE FACE o, a, b, c`

Aggiunge **un triangolo** all'oggetto `o` sui tre vertici `a, b, c`. Gli indici sono **relativi
all'oggetto** (il primo vertice che gli hai dato è `0`), come in `QUAD`: per una faccia singola
non serve inventare un quarto vertice, e non si tocca l'oggetto corrente — `FACE 2, …` lavora su
`2` e lascia corrente quello che era.

```basic
SCENE OBJECT 220, 220, 120
SCENE VERTEX -1, 0, 0, 0, 1
SCENE VERTEX  1, 0, 0, 1, 1
SCENE VERTEX  0, 3, 0, 0.5, 0
SCENE FACE 1, 0, 1, 2       ' un triangolo sull'oggetto 1
```

L'ordine dei vertici conta come in `QUAD`: con `TWOSIDED off` la faccia si vede da un lato solo.
Un indice fuori dai vertici dell'oggetto, o un oggetto inesistente, è un **errore BASIC**
catturabile con `TRY`/`CATCH`, mai un no-op.

### `SCENE OBJPOS x, y, z, yaw` · `SCENE OBJPOS o, x, y, z, yaw`

Posizione nel mondo e rotazione attorno all'asse verticale, in **gradi** (`0` = nessuna
rotazione). Il motore costruisce la matrice: il BASIC non maneggia matrici.

È **lo stesso verbo in due forme, distinte dall'arità**: quattro argomenti = oggetto corrente,
cinque = oggetto `o` per primo. La forma a cinque serve a collocare un oggetto già dichiarato
senza riaprirlo (e senza cambiare quale oggetto è corrente):

```basic
SCENE OBJPOS 0, 0, 0, 0            ' l'oggetto corrente
SCENE OBJPOS 2, 5, 0, 0, 45        ' l'oggetto 2, ruotato di 45 gradi
```

### `SCENE OBJSHOW o, on|off` · `SCENE OBJLIGHT o, livello`

`OBJSHOW off` toglie l'oggetto `o` dal **disegno**: i due pass di `RENDER` lo saltano, quindi non
finisce in `DRAWN`/`PIXELS`/`HASH` e non lascia pixel nel target. La **geometria resta**: vertici e
triangoli continuano a contare in `SCENE.VERTS()`/`SCENE.TRIS()`, e l'AABB, le quote
(`FLOORAT`/`CEILAT`), i raggi e la collisione del corpo continuano a vederlo — è la stessa scelta
di `LOD` e `INSTANCE` (nascondere il disegno non falsifica la fisica). `on` lo riporta nel frame.

`OBJLIGHT` cambia la **luce base** dell'oggetto `o` (`0…255`), quella che `OBJECT` accetta come
quarto argomento: si moltiplica con la texture e con la luce di faccia, quindi a `0` l'oggetto
diventa nero ma continua a essere disegnato (per spegnerlo serve `OBJSHOW off`). Il colore cambia,
i conteggi no.

```basic
SCENE OBJSHOW 2, off        ' una cassa fuori dal disegno, la collisione resta
SCENE OBJSHOW 2, on
SCENE OBJLIGHT 1, 60        ' la cassa 1 più scura, sempre nel frame
```

### Gli oggetti per indice: `o`

In tutti i verbi per oggetto `o` è **`1 … nobj`**, l'**ordine di dichiarazione** (il primo
`SCENE OBJECT` è `1`), esattamente come in `KEY`, `LOD`, `INSTANCE`, `WEIGHT`, `POSEBONE` e come
gli id letti da `SCENE.PICK`: un solo modo di nominare un oggetto nel dominio. Un `o` fuori
intervallo è un errore BASIC catturabile (codice `5`), coerente con le altre validazioni del
dominio.

MiniTest: `shared/minitests/3d/scene_obj_addr.bas` (`CLEAR`, `FACE`, `OBJPOS o`, `OBJSHOW`,
`OBJLIGHT`, id inesistente in `TRY`). Sample: `shared/samples/3d/SceneObjects.bas`.

Il sample stampa le misure della sua scena (due casse da 12 triangoli più una faccia singola):
`tris= 25`, `objs= 3`, `drawn= 25`, `hide2= 13`, `dim1= 25`, `moved= 25`, `cleared= 0`,
`rebuilt= 12`, `objs2= 1`. Valori identici sulle quattro gambe (`parity4 --gfx`: C99Native, IL,
PCode, VM/C).

### `SCENE CAMERA x, y, z, yaw, pitch [, roll]`

`yaw` in **gradi**: `0` guarda verso `+z`, `90` verso `+x`. `pitch` in **gradi**, negativo =
guarda in basso; il valore deve stare in `−89 … +89` (oltre, il comando è rifiutato e la camera
resta quella di prima).

`roll` è il **tilt vero** in gradi attorno alla direzione di vista (facoltativo, default `0`):
un roll positivo ruota la scena in senso orario attorno al centro dello schermo, uno negativo in
senso antiorario. La rotazione è rigida (le verticali si inclinano davvero, non è uno shear) e
vale per geometria, particelle, thing, cielo, pick, debug e selezione del terreno. La forma a
cinque argomenti riporta il roll a `0`; `TURN`, `MOVE` e `LIFT` conservano il roll, `SCENE RESET`
lo azzera. Un roll non finito è un errore catturabile (`SCENE CAMERA: coordinate non finite`) e
lascia la camera com'era.

`CAMERA` posiziona l'**occhio**, come in P3: i **piedi** stanno `EYE` sotto, e sono loro a
collidere. `SCENE.X/Y/Z` leggono l'occhio (quindi sono coerenti con quello che hai scritto in
`CAMERA`), `SCENE.EYE` è l'altezza dell'occhio sui piedi.

MiniTest: `shared/minitests/3d/scene_camera_roll.bas`. Sample: `shared/samples/3d/CameraRoll.bas`.

### `SCENE PLAYER raggio, altezza, occhio, step`

Misure della capsula del corpo, in unità del mondo: i default sono **14, 56, 46, 24** (raggio,
altezza, altezza dell'occhio, altezza massima di un gradino). `step` è anche la tolleranza per
salire un gradino: un ostacolo il cui tetto sta entro `piedi + step` si **calpesta**, non blocca.

### `SCENE MOVE avanti, destra`

Sposta il corpo sul piano (x, z): `avanti` lungo lo sguardo, `destra` di lato. Il movimento è a
passi piccoli (mai più di 32 sotto-passi, qualunque sia la distanza) e ogni passo risolve la
collisione con gli oggetti: **scivola** lungo le pareti invece di incastrarsi, **sale** i gradini
entro `step`, si **ferma** sotto un soffitto troppo basso. Il corpo non attraversa le pareti anche
con una richiesta enorme. L'esito finisce in `SCENE.HIT()`.

### `SCENE TURN dyaw [, dpitch]`

Ruota lo sguardo in **gradi** (`dyaw` attorno all'asse verticale, `dpitch` in verticale, `−` in
basso). `PITCH` resta in `−89 … +89`.

### `SCENE LIFT dy`

Alza (`+`) o abbassa (`−`) il corpo di `dy`, senza collisione: serve per scale, ascensori,
teletrasporti. Occhio e piedi si spostano insieme.

### `SCENE ZONE id, x1, y1, x2, y2, z1, z2 [, tag$]`

Dichiara un volume nominato. `y` è l'**altezza**; `x1…x2` e `z1…z2` sono gli estremi sul piano,
`y1…y2` in verticale. Il tag è una stringa facoltativa (default `""`). `SCENE.ZONE(x, y, z)`
risponde con l'id della **prima zona creata** che contiene il punto (non la più piccola): l'ordine
di creazione conta, e il punto vale già **2 unità sotto la base** (`y` entro `y1−2 … y2`), così una
zona che parte dal pavimento contiene anche chi ci sta sopra. `SCENE.ZONETAG(id)` rende il tag.
Le zone non sono viste dal renderer: servono alla logica (`IF SCENE.ZONE(...) = 1 THEN ...`).

### `SCENE LIGHT dx, dy, dz, livello`

Accende una **luce direzionale** (un sole, una lampada all'infinito) e da quel momento ogni
faccia è illuminata dal proprio orientamento: il motore calcola la **normale del triangolo** sulle
posizioni MONDO (dopo posizione e rotazione dell'oggetto) e la confronta con la direzione della
luce.

| parametro | significato |
|---|---|
| `dx, dy, dz` | direzione **verso la luce** (il vettore `L` di Lambert). Viene normalizzata dal runtime; `0, 1, 0` = luce dall'alto, `0, -1, 0` = dal basso, `1, 0, 0` = da destra. Una direzione nulla è un errore esplicito. |
| `livello` | luce `0…255` sulle facce **rivolte** alla sorgente (clampato). |

Come si calcola: `cos = max(0, normale · direzione)`, il coseno è quantizzato una volta in un
intero `0…255`, e la luce della faccia è una miscela **intera** fra un ambiente fisso di `40` e
`livello`: `luce = 40 + (livello - 40) * cos / 255`. Niente virgola nell'ultimo passo, quindi le
quattro gambe danno **gli stessi byte** (la sede del calcolo è una sola, il runtime C).

**Con le normali di vertice la luce si legge per pixel.** Se la mesh dichiara una normale per
vertice (`SCENE VERTEX` a 8 argomenti), la normale del triangolo non entra in gioco: il runtime
interpola le normali dei tre vertici su ogni pixel e applica lì la direzionale, con la stessa
direzione ma un fondo più basso:

`luce = base * (1 - k + k * (0.18 + 0.82 * max(0, N · L)))`, con `k = livello / 255`

dove `base` è la luce che il pixel avrebbe senza sole (tinta dell'oggetto e lampade) e `N` è la
normale interpolata. A `livello = 255` il versante rivolto alla luce resta pieno e quello
opposto scende al 18%: si legge ancora, non diventa nero. L'ombra è **continua** (niente gradini
di faccia), che è quello che serve a una superficie curva o a una griglia di quote — i tile del
`TERRAIN` dichiarano le normali di vertice, quindi un rilievo si legge senza wireframe. Senza
normali di vertice resta esattamente il percorso per faccia qui sopra: i due non si sommano mai.

Effetti sul resto della scena:

* la luce della faccia si moltiplica con la **tinta** dell'oggetto e con la **texture**, come prima:
  ombreggiare non cambia i colori, li scurisce;
* con `LIGHT` attiva la luce calcolata **sostituisce** la tabella fissa delle sei facce del cubo
  (`BOX`), che era una stilizzazione: i cubi diventano coerenti con l'orientamento reale;
* `LIGHT` è **stato del materiale**, come `TEXTURE`: sopravvive a `SCENE RESET`. Un secondo
  `SCENE LIGHT` sostituisce direzione e livello;
* senza `LIGHT` la scena si disegna esattamente come prima: la tabella per faccia del cubo resta,
  e gli hash dei frame non cambiano (è quello che blinda il MiniTest `scene_mesh`).

```basic
SCENE LIGHT 0.4, 0.9, 0.2, 235     ' sole alto a destra
SCENE RENDER
```

MiniTest: `shared/minitests/3d/scene_light.bas` (piano in su illuminato, piano laterale
illuminato e in ombra: `16777215`, `16777215`, `2631720`) e
`shared/minitests/3d/scene_light_pixel.bas` (normali di vertice: faccia rivolta piena
`6316128`, di taglio in ombra `1118481`, stessa mesh senza normali che torna per faccia
`6316128`, e la normale interpolata fra i due estremi). Sample:
`shared/samples/3d/LightFaces.bas` (il sole gira attorno a torri e pilastri).

### `SCENE LIGHT dx, dy, dz, livello, r, g, b` — luce colorata

La **stessa** luce direzionale con il colore: sette argomenti invece di quattro, la forma la
decide il numero di argomenti (`SCENE LIGHT` non è un verbo nuovo).

| parametro | significato |
|---|---|
| `r, g, b` | colore della luce, `0…255` per canale (clampato e arrotondato all'intero più vicino); `NaN`/`Inf` sono un errore esplicito `SCENE LIGHT: colore non finito` |

Il colore pesa **solo sulla direzionale**; le lampade restano additive neutre e l'ambiente di
`40` resta neutro. Per una faccia senza normali, con `cos` il coseno quantizzato `0…255` di
sempre: `dcol = livello * col / 255` e `luce_c = round(40 + (dcol - 40) * cos / 255)` per ogni
canale. Con le normali di vertice: `luce_c = round(base_c * (1 - k + k * f * col / 255))`, dove
`f` è il termine di Lambert di prima.

Un `SCENE LIGHT` a **quattro** argomenti riporta il colore a bianco (`255, 255, 255`), cioè al
percorso scalare di sempre: senza colore i byte del frame non cambiano. La luce colorata è
**stato del materiale**: sopravvive a `SCENE RESET`, come le altre forme di `LIGHT`.

```basic
SCENE LIGHT 0.4, 0.9, 0.2, 235, 255, 180, 90    ' sole arancione
SCENE LIGHT 0.4, 0.9, 0.2, 235                  ' torna bianco
```

MiniTest: `shared/minitests/3d/scene_light_color.bas` (colore bianco a 7 argomenti `16777215`,
colore `255,128,0` su faccia rivolta `16744448`, normali di vertice con `0,255,64` `65344`,
faccia di taglio in ambiente neutro `2631720`, luce colorata che sopravvive a `RESET`
`16711680`). Sample: `shared/samples/3d/ColorLightTone.bas`.

### Tonemap del frame: `AI SET OPTION "scene.tone", "1"`

Il tonemap è un'**opzione del registro** (`AI SET OPTION`, come `scene.no_gpu`), non una parola
chiave nuova e non una variabile d'ambiente. È spento di default: `""`, `0`, `off`, `false`,
`no` lo spengono, qualunque altro valore lo accende. Viene letto a ogni `SCENE RENDER`.

È un Reinhard con **esposizione 2** sul frame intero: `out = round(255 * x / (1 + x))` con
`x = 2c / 255`, cioè `(1022 * c + 255) / (510 + 4 * c)` in aritmetica intera. Il bianco `255`
diventa `170` (`0xAA`), i mezzi toni si comprimono senza scattare, il nero resta nero.
Il passaggio avviene **dopo** il readback del renderer hardware e **prima** di `HASH`, `SAVE`,
`PIXEL` e dell'overlay `DEBUG`: software e hardware danno gli stessi byte.

```basic
AI SET OPTION "scene.tone", "1"    ' tonemap acceso
SCENE RENDER
AI SET OPTION "scene.tone", ""     ' tonemap spento
```

MiniTest: `shared/minitests/3d/scene_light_color.bas` (bianco `0xFFAA` → `11184810`, rosso
`0xAA0000` → `11141120`, fondo `0x1B273E` → `1779518`; spento torna `16777215` e l'hash torna
uguale a quello senza tonemap). Chi scrive la voce nel test deve svuotarla alla fine: il
registro è persistito in `app.settings.json` come `scene.no_gpu`.

### `SCENE SHADOWS 0..2` — ombre della direzionale

Accende le **ombre** della luce direzionale (`SCENE LIGHT`): a ogni `SCENE RENDER` il motore
costruisce una mappa di profondità **ortografica 64×64** lungo la direzione della luce, che
copre l'AABB mondo della geometria effettivamente disegnata (LOD, instancing e skinning
compresi). L'ombra attenua **solo il termine direzionale**: l'ambiente resta (40 per faccia,
18% con normali di vertice). Senza `SCENE LIGHT` acceso o senza geometria non c'è mappa e il
frame non cambia.

| Modo | Effetto |
|---|---|
| `0` | spento (default): nessuna mappa, byte del frame identici a prima |
| `1` | mappa dura: un campione per punto |
| `2` | PCF 2×2: media di quattro texel vicini, bordo morbido di un texel |

Per faccia il coseno `q` (0…255) si scala del fattore dell'ombra al centro della faccia: in
ombra `q = 0` e resta l'ambiente `40`. Con le normali di vertice il fattore scala `shade` nel
nucleo per pixel: in ombra `shade = 0`, quindi `f = 0.18` e la luce scende al 18% della base.
Il confronto in profondità usa un bias costante di `0.02` (profondità normalizzata) per non
auto-ombreggiare il ricevente. `SCENE SHADOWS` è uno stato del modulo 3D e **sopravvive a
`SCENE RESET`/`CLEAR`** (come `DEBUG`, `AA` e `PICK`); spegnerlo è compito di
`SCENE SHADOWS 0`. Un modo fuori `0..2` è un errore esplicito
`SCENE SHADOWS: modo 0..2 (0 spento, 1 dura, 2 PCF)`.

```basic
SCENE LIGHT 0, 0.6, -0.8, 255
SCENE SHADOWS 1                      ' mappa dura
SCENE RENDER
SCENE SHADOWS 2                      ' PCF 2×2
SCENE RENDER
SCENE SHADOWS 0                      ' di nuovo spente
```

MiniTest: `shared/minitests/3d/scene_shadows.bas` (faccia in luce `212` / in ombra `40`,
normali `213` / `46`, PCF con pixel intermedio e hash diverso dalla mappa dura, ritorno a
spento con hash di partenza, sopravvivenza a `RESET`, errore catturabile sul modo 3). Sample:
`shared/samples/3d/ShadowMap.bas`.

### `SCENE FX 0..3` — post-effect sul frame

Applica un **post-effect a stampo** al frame finito, dopo il readback hardware e il tonemap e
prima dell'overlay `DEBUG`: `SCENE.PIXEL`, `SCENE.HASH` e `SCENE SAVE` vedono il frame
elaborato, e software e hardware danno gli stessi byte.

| Modo | Effetto |
|---|---|
| `0` | spento (default): nessuna modifica, byte del frame identici a prima |
| `1` | **vignette**: scurisce verso i bordi, il centro resta invariato |
| `2` | **FXAA-lite**: media a 5 punti sui pixel di bordo |
| `3` | entrambi: prima vignette, poi FXAA-lite |

La **vignette** usa la distanza quadratica dal centro normalizzata sul semi-diagonale:
`f = 255 − 150·d2/maxd` (intera), poi canale `round(c·f/255)`; agli angoli `f = 105`, al
centro `255`. L'**FXAA-lite** calcola la luma `(77R + 150G + 29B) >> 8`: se il contrasto con
almeno un vicino ortogonale è almeno `24`, sostituisce il pixel con la media di centro (peso
2) e quattro vicini (peso 1); le aree piatte restano identiche. I vicini ai bordi del frame
si limitano al bordo. `SCENE FX` è uno stato del modulo 3D e **sopravvive a `SCENE
RESET`/`CLEAR`** (come `SHADOWS`, `DEBUG` e `PICK`); spegnerlo è compito di `SCENE FX 0`.
Un modo fuori `0..3` è un errore esplicito
`SCENE FX: modo 0..3 (0 spento, 1 vignette, 2 FXAA, 3 entrambi)`.

```basic
SCENE FX 1                             ' vignette
SCENE RENDER
SCENE FX 2                             ' FXAA-lite
SCENE RENDER
SCENE FX 3                             ' entrambi
SCENE RENDER
SCENE FX 0                             ' di nuovo spento
```

MiniTest: `shared/minitests/3d/scene_fx.bas` (angolo scurito, centro invariato, pixel del
bordo fusi da FXAA-lite, aree piatte invariate, hash distinti, sopravvivenza a `RESET`,
errore catturabile sul modo 4, ritorno a spento con hash di partenza). Sample:
`shared/samples/3d/PostFX.bas`.

### `SCENE PARTICLE n, x, y, z, size, r, g, b` — particelle billboard

Dichiara una **particella** nello slot `n`: un quadrato colorato di lato `size` nel mondo,
centrato in `(x, y, z)`, sempre rivolto alla camera (billboard). Il disegno passa dalla
stessa pipeline delle mesh: clip, depth test, lampade, fog e color map valgono come per gli
altri oggetti, e software e hardware danno gli stessi byte. Le particelle sono **contenuto
della scena**: `SCENE RESET` e `SCENE CLEAR` le azzerano come thing e geometria.

| parametro | significato |
|---|---|
| `n` | slot della particella, `0…63` (64 slot); riscrivere lo slot lo sostituisce |
| `x, y, z` | centro del quadrato nel mondo (`y` è l'altezza) |
| `size` | lato del quadrato in unità mondo, positivo e finito |
| `r, g, b` | colore `0…255` per canale (clampato e arrotondato) |

Le particelle sono opache e si disegnano dopo gli oggetti opachi e prima di thing e
traslucidi: un oggetto traslucido si fonde sopra di loro, mentre il depth test decide chi
sta davanti. Una scena di sole particelle si disegna senza errore. Non sono pickabili
(`SCENE.PICK` non le riporta). Errori espliciti: slot fuori `0..63`, posizione non finita,
lato non positivo o non finito, colore non finito.

```basic
SCENE PARTICLE 0, 0, 0, 0, 2, 255, 64, 64     ' rossa al centro
SCENE PARTICLE 1, -2.5, 1.5, 1, 1.2, 64, 200, 255
SCENE RENDER
SCENE PARTICLE 0, 0, 0, 0, 3, 0, 128, 255    ' sostituisce lo slot 0
SCENE RENDER
```

MiniTest: `shared/minitests/3d/scene_particle.bas` (scena di sole particelle, centro rosso,
angolo di fondo, bordo del quadrato, riscrittura dello slot, clamp del colore, depth test
contro un quad, azzeramento con `RESET` e `CLEAR`, errori catturabili su slot 64 e lato 0).
Sample: `shared/samples/3d/Particles.bas`.

### `SCENE LAMP n, x, y, z, raggio, quantità`

Accende una **lampada puntiforme**. `n` è lo slot `0…7` (otto lampade per scena, come
`M-LIMITS`): riaccendere lo stesso slot la sostituisce, senza dover spegnere le altre.

| parametro | significato |
|---|---|
| `n` | slot della lampada, `0…7` |
| `x, y, z` | posizione nel mondo (`y` è l'altezza) |
| `raggio` | distanza entro cui illumina; `0` la spegne |
| `quantità` | luce aggiunta sul punto più vicino, `0…255` (clampata); `0` la spegne |

L'attenuazione è **lineare**: a distanza `d < raggio` la lampada aggiunge
`quantità × (1 − d/raggio)`; oltre il raggio non arriva nulla. La luce si somma alla luce base
dell'oggetto (quella di `OBJECT … , luce`) e si ferma a `255`: non si sovraespone oltre il
bianco. Il calcolo è **per pixel**, nel punto del mondo interpolato, quindi una faccia grande si
schiarisce solo dove la lampada è vicina.

```basic
SCENE OBJECT 255, 255, 255, 0, 40     ' base bassa: la lampada si vede
SCENE LAMP 0, 0, 1.5, 0, 2.5, 255     ' torcia accesa al centro
SCENE RENDER
```

MiniTest: `shared/minitests/3d/scene_lamp_point_spot.bas` (`13948116` al centro, `2631720`
all'angolo, fuori dal raggio).

### `SCENE LAMP n, x, y, z, raggio, quantità, dx, dy, dz, angolo`

La **stessa** lampada con un **cono**: dieci argomenti invece di sei, e il verbo è lo stesso — la
forma la decide il **numero di argomenti**, non un verbo diverso.

| parametro | significato |
|---|---|
| `dx, dy, dz` | direzione **verso ciò che si illumina** (normalizzata dal runtime); una direzione nulla è un errore esplicito |
| `angolo` | **semiangolo** del cono in gradi, `0 < angolo < 90`: pieno sull'asse, zero al bordo |

Dentro il cono vale `spot = (cos θ − cos angolo) / (1 − cos angolo)`, limitato a `0…1`, e si
moltiplica per l'attenuazione del raggio; fuori dal cono la lampada non aggiunge nulla. Un
`angolo` fuori da `(0, 90)` è un errore esplicito: non esiste un cono degenere silenzioso.

```basic
SCENE LAMP 0, 0, 2, -1, 6, 255, 0, 0, 1, 25   ' riflettore dal davanti, cono stretto
```

MiniTest: `shared/minitests/3d/scene_lamp_point_spot.bas` — con lo stesso raggio la puntiforme
illuminerebbe anche l'angolo; lo spot lo lascia a `2631720` (solo ambiente).

### `SCENE FOG d [, r, g, b]` · `SCENE FAR d`

Due limiti di distanza, entrambi **lineari** e indipendenti:

| comando | effetto | `0` |
|---|---|---|
| `SCENE FOG d` | la luce si moltiplica per `1 − distanza/d`: alla distanza `d` il pixel è nero | spegne il fog |
| `SCENE FOG d, r, g, b` | come sopra, ma ogni canale si fonde verso il colore `r, g, b` (`0…255`): `lv_c = round(lv_c·k + fog_c·(1−k))`, `k = 1 − distanza/d` | spegne il fog |
| `SCENE FAR d` | i triangoli la cui distanza media supera `d` sono **saltati** (contano in `CULLED()`) | spegne il limite |

`d` negativa o non finita e colori non finiti sono errori espliciti (`SCENE FOG: distanza non
negativa e finita`, `SCENE FOG: colore non finito`); i colori si arrotondano e si limitano a `0…255`.
Con 4 argomenti la nebbia colorata agisce sulla **luce** come quella nera, ma verso il colore
scelto: alla distanza `d` il pixel è `r, g, b` (non il colore del fondo). La forma a 1 argomento
riporta il colore a nero; `SCENE RESET` azzera distanza e colore. Un comando rifiutato non
cambia lo stato della nebbia.

**Software e hardware non sono byte-identici.** Il raster software calcola la luce e applica il
fog **per pixel**, nel punto interpolato del triangolo; il renderer hardware li valuta **per
vertice** e interpola il risultato sulla faccia. I due percorsi usano lo stesso nucleo RGB per
canale, ma la parità byte-per-byte col raster non è garantita su triangoli grandi (la fusione
verso `r, g, b` varia lungo la faccia) o con texture (campionamento e filtraggio differiscono).

```basic
SCENE FOG 40, 180, 200, 220   ' foschia azzurra: alla distanza 40 il pixel tende a (180,200,220)
```

MiniTest: `shared/minitests/3d/scene_fog.bas` (`8421504` = `0x808080` a metà distanza, `0` oltre),
`shared/minitests/3d/scene_fog_color.bas` (nero, rosso a metà distanza `16744576`, clamp,
colore pieno `660510`, ritorno a nero, `RESET`, errore colore non finito) e
`shared/minitests/3d/scene_far.bas` (geometria oltre il limite: fondo `988969` e `DRAWN() = 0`,
poi di nuovo `16711680` alzando `FAR`). Sample: `shared/samples/3d/FogColor.bas`.

### `SCENE SKY repeat, shift`

Riempie i pixel **non coperti** con la texture corrente mappata **per angolo** attorno
all'osservatore: il cielo non scrive la profondità e non vince mai un depth test, quindi la
geometria resta davanti.

| parametro | significato |
|---|---|
| `repeat` | quante volte la picture copre i 360°; `<= 0` vale `1` (un giro) |
| `shift` | sfasamento in **giri** (`0.5` = mezzo giro) |

**Entrambi obbligatori.** Il runtime **copia** la texture al momento della chiamata: un
`SCENE TEXTURE` successivo non cambia il cielo già impostato. Senza texture il comando è un
errore esplicito — un cielo nero silenzioso sembrerebbe un difetto del renderer. `RESET` spegne
il cielo.

```basic
SCENE TEXTURE "sky.png"
SCENE SKY 6, 0.25      ' sei giri e un quarto di sfasamento
```

MiniTest: `shared/minitests/3d/scene_sky.bas` (picture 8×8 a bordo verde e centro rosso: `65280`
al centro, `16711680` spostandosi, e il centro che diventa rosso con `shift 0.5`).

### `SCENE COLORMAP`

Accende la **quantizzazione a 32 livelli** della luce (`C-SAME-COLORMAP`): dopo lampade e fog,
`q = (luce × 31 + 127) / 255` e il livello diventa `q × 255 / 31`. Il default è **spento**, così
le scene P3 che non lo chiamano danno gli stessi byte di sempre; `RESET` lo spegne.

```basic
SCENE LIGHT 0, 1, 0, 100
SCENE COLORMAP        ' 100 → 98: la rampa a 32 livelli
```

MiniTest: `shared/minitests/3d/scene_colormap.bas` (`6579300` senza, `6447714` = `0x626262` con).

### `SCENE THING n, x, y, z, w, h`

Un **billboard**: un rettangolo texturizzato con la texture corrente, sempre rivolto
all'osservatore, con la **base** in `(x, y, z)` e `y` = altezza (la convenzione della superficie
`SCENE`). `w` e `h` sono larghezza e altezza in unità del mondo e devono essere `> 0`; `n` è lo
slot `0…255`. Il disegno è `masked` (alpha `0` = trasparente) e **due lati**, con depth test, e
usa la stessa pipeline delle mesh: niente seconda via di rasterizzazione. La luce del thing è piena (`255`) finché non la si cambia con `SCENE THING LIGHT`; texture e UV
sono quelle correnti finché non si usano `THING TEX` e `THING OFF`.

I thing si disegnano **dopo** gli opachi e **prima** dei traslucidi, da lontano a vicino. Un thing
senza texture viene saltato, e una scena di **soli thing** si disegna lo stesso.

```basic
SCENE TEXTURE "tree.png"
SCENE THING 0, 0, 0, 3, 1, 2      ' un albero 1×2 in piedi a (0,0,3)
```

MiniTest: `shared/minitests/3d/scene_thing.bas` (`16711680` sul corpo, `8943360` sul bordo
bilineare, `988969` sotto la base).

### I verbi per-thing: `SCENE THING POS|MOVE|TEX|OFF|LIGHT|TRANS`

Il billboard si dichiara una volta con `SCENE THING n, x, y, z, w, h`; i sei verbi ne cambiano
**un** aspetto senza ridichiararlo. Il verbo è su **due parole**, come `LLM TENSOR`: la seconda
parola si riconosce se **non** è seguita da una virgola, quindi `SCENE THING pos, 1, 2, 3, 4, 5`
resta il thing numero `pos` (una variabile può chiamarsi così).

| Verbo | Effetto |
|---|---|
| `THING POS n, x, y, z` | base **assoluta** del billboard |
| `THING MOVE n, dx, dy, dz` | base **più** `dx, dy, dz` (relativo, come `SCENE MOVE` per il corpo) |
| `THING TEX n, tex` | texture: `0` = corrente della scena, `1…8` = slot del banco (`SCENE TEXTURE n, …`) |
| `THING OFF n, uo, vo` | scostamento delle **UV** in unità di texture (`0.5` = mezza immagine) |
| `THING LIGHT n, livello` | luce base `0…255` del thing (le lampade si sommano) |
| `THING TRANS n, on\|off` | fusione al 50% col fondo, come i traslucidi di `M-PALALPHA` |

`n` è lo slot del thing (`0…255`, lo stesso di `SCENE THING`); un `n` mai dichiarato, uno slot
texture fuori da `1…8` e UV non finite sono errori BASIC catturabili, mai no-op. I verbi cambiano
il **disegno**, non i conteggi: `VERTS`/`TRIS`/`DRAWN` restano quelli della dichiarazione.

```basic
SCENE TEXTURE 1, 8
SCENE TEXTURE 2, "albero.png"
SCENE THING 0, 0, 0, 3, 1, 2
SCENE THING TEX 0, 2          ' l'albero usa il PNG, gli altri la scacchiera
SCENE THING OFF 0, 0.25, 0    ' scorre le UV di un quarto
SCENE THING TRANS 0, on       ' l'albero diventa traslucido
SCENE THING MOVE 0, 0, 0.1, 0 ' sale di 0.1 per frame
```

MiniTest: `shared/minitests/3d/scene_thing_opts.bas`. Sample: `shared/samples/3d/SceneThings.bas`.

### Ordine di disegno

`SCENE RENDER` segue un ordine fisso (`M-ORDER`): **cielo** → oggetti **opachi e masked** →
**thing** da lontano a vicino → **traslucidi** da lontano a vicino. I traslucidi si miscelano con
il fondo: un texel con **alpha 255** vale **metà e metà** (`50/50`), uno con **alpha < 255** vale
quella frazione (`M-PALALPHA`); masked e opachi ignorano l'alpha del texel e scrivono il pixel.
Il blend usa la distanza del pixel, quindi due vetri sovrapposti si compongono nell'ordine
corretto.

La scena può essere fatta di **solo cielo** o di **soli thing**: `RENDER` non pretende una mesh.

### `SCENE SMOOTH on|off` · `SCENE ALPHA on|off` · `SCENE TWOSIDED on|off`

Tre **flag di materiale** che il kernel aveva già (sono i campi `bilinear`, `masked` e
`two_sided` di `gmb_3d_material_t`) e che il BASIC non raggiungeva. Sono interruttori: `on`
oppure `off` (si accetta anche `1`/`0`), e valgono per **tutta la scena**, perché il materiale
in `SCENE` è uno solo.

| flag | `on` | `off` | default |
|---|---|---|---|
| `SMOOTH` | filtro **bilineare**: texture morbide, sfumate | **nearest**: texel netti, "pixel art" | `on` |
| `ALPHA` | **alpha-test**: i texel con alpha `0` sono scartati e si vede il fondo | i texel trasparenti si disegnano col loro RGB (i buchi diventano quadrati pieni) | `on` |
| `TWOSIDED` | le facce si vedono da **entrambi** i lati | **back-face cull**: le facce girate di schiena finiscono in `SCENE.CULLED()` | `off` |

I default sono quelli storici, quindi una scena che non chiama questi verbi dà **esattamente**
gli stessi byte di prima (i MiniTest `scene_mesh` e `scene_texture_file` restano verdi). I flag
sono stato del materiale e **sopravvivono a `SCENE RESET`**, come `TEXTURE` e `LIGHT`:
reimpostali esplicitamente se vuoi cambiarli a metà scena.

```basic
SCENE TEXTURE "FoliageAlpha.png"    ' PNG RGBA: i texel trasparenti sono buchi
SCENE ALPHA ON                       ' i buchi si scartano
SCENE TWOSIDED ON                    ' lastre visibili da dietro
SCENE RENDER
```

`ALPHA` ha senso solo con una texture che porti trasparenza: la scacchiera procedurale di
`SCENE TEXTURE n` è sempre opaca. MiniTest: `shared/minitests/3d/scene_material_flags.bas`
(alpha-test, cull e hash bilineare/nearest). Sample: `shared/samples/3d/MaterialFlags.bas` (fogliame
con buchi attorno a un anello di lastre, tre fasi con i flag scambiati).

### `SCENE AA on|off`

**Antialiasing per supersampling** (`SSAA 2x`): con `AA on` il frame si disegna su un target
**doppio** e ogni pixel del target vero è la **media** dei suoi quattro campioni. Costa quattro
volte i pixel sulla superficie e un target in più; con `AA off` (il **default**) non si alloca
niente e i byte sono esattamente quelli di una scena senza `AA`.

```basic
SCENE AA ON
SCENE RENDER
PRINT SCENE.PIXEL(320, 150)      ' colore mediato sui 4 campioni
```

Due cose da sapere:

* **l'id non si media**: con `SCENE PICK on` (e `AA on`) `SCENE.PICK(x, y)` torna l'id del
  campione a **profondità minima**, non un id "medio" (specifica `M-PICK-DEPTH`). Un pixel di
  bordo fra due oggetti appartiene al più vicino, non al fondo;
* **è stato di scena**, non dell'oggetto: sopravvive a `SCENE RESET`, come `SMOOTH`/`ALPHA`/
  `TWOSIDED` e `PICK`, e vale per tutte le istanze disegnate nel frame (`M-INST-MAT`).

MiniTest: `shared/minitests/3d/scene_aa.bas` (spento = byte di P4, acceso = media dei quattro
campioni, id non mediato), con lo stesso esito su C99Native, IL, PCode e VM/C.

### `SCENE PICK on|off`

Accende un **buffer di id per pixel**, additivo e **spento di default**: serve a sapere *quale
oggetto* ha scritto un pixel (`SCENE.PICK(x, y)`), per esempio per il click del mouse su una
scena 3D. Acceso, il rasterizzatore scrive in ogni pixel che vince il depth test l'id
dell'oggetto — l'**ordine di dichiarazione** degli `SCENE OBJECT` (`1..256`); fondo, cielo e
thing restano `0`. Con il pick spento **non si alloca nulla e non si scrive nulla**: colore,
`SCENE.PIXEL`, `HASH`, `SAVE` e `PRESENT` sono identici a una scena senza pick (le golden
restano valide). Lo stato **sopravvive a `SCENE RESET`**, come gli altri flag.

```basic
SCENE PICK ON
SCENE RENDER
PRINT "oggetto sotto il mouse: "; SCENE.PICK(MOUSE.X, MOUSE.Y)
```

Le sentinelle sono **due** e dicono cose diverse: `−2` = hai acceso la lettura senza
`SCENE PICK on`; `−1` = non c'è target (manca `SCENE VIEW`) oppure le coordinate sono fuori
— la stessa sentinella di `SCENE.PIXEL`. `0` è il fondo, non un errore.

MiniTest: `shared/minitests/3d/scene_pick.bas` (nessun target `−1`, pick spento `−2`,
occlusione, fondo `0` e fuori target `−1`, identico su C99Native, IL, PCode e VM/C).

### `SCENE SOFTWARE` · `SCENE HARDWARE`

Sceglie il **renderer** della scena (Piano-Motore-3D §PH). Esistono due percorsi:

* **software** (il riferimento): il rasterizzatore deterministico in `gmb_3d_frame.c`, sempre
  disponibile, base di golden, hash e MiniTest;
* **hardware** (livello 2): OpenGL 3.2 core **offscreen** su macOS, con contesto CGL e funzioni GL
  caricate a runtime (`gmb_3d_hw.c`), FBO RGBA8 + depth24, triangoli già clippati, luce e fog **per
  vertice** (non per pixel), texture/masked/translucente/tinta, linee `GL_LINES` con lo stesso clip
  e bias del raster software, readback RGBA→ARGB prima di `HASH`/`SAVE`/`PRESENT`. Fuori da macOS
  `SCENE.HWAVAIL()` vale `0` e il renderer resta software. La parità byte-per-byte col raster
  software non è garantita su triangoli grandi o con texture (vedi `SCENE FOG` e `M-HW-PARITY`).

Il default è **auto**: l'hardware si usa solo se `SCENE.HWAVAIL() = 1` **e** il video è reale
(finestra/present attivo); in headless (MiniTest, strumenti, CI) auto resta software.
`SCENE HARDWARE` esplicito forza il percorso hardware anche headless; se GPU/OpenGL non è
caricabile il comando è un **errore BASIC catturabile** (`TRY`) e il renderer non cambia.
`SCENE SOFTWARE` forza il software e riporta sempre `SCENE.RENDERER() = 0`. La scelta
**sopravvive a `SCENE RESET`** e `CLEAR` finché non cambia.

```basic
PRINT SCENE.HWAVAIL()        ' 1 su GPU/OpenGL disponibile, 0 altrove
SCENE SOFTWARE
SCENE RENDER
PRINT SCENE.RENDERER()       ' 0
IF SCENE.HWAVAIL() = 1 THEN
  SCENE HARDWARE
  SCENE RENDER
  PRINT SCENE.RENDERER()     ' 1
END IF
```

**Ramo senza GPU simulato (verifica ripetibile).** La voce `scene.no_gpu` del registro
opzioni (`AI SET OPTION "scene.no_gpu", "1"`, **nessuna variabile d'ambiente**) simula
l'assenza di GPU/OpenGL anche su una macchina che ce l'ha: `SCENE.HWAVAIL()` torna `0`,
`SCENE HARDWARE` dà l'errore catturabile (`SCENE HARDWARE: renderer hardware non
disponibile`), `SCENE.RENDERER()` resta `0` e il render software funziona. Con
`AI SET OPTION "scene.no_gpu", ""` (oppure `0`/`off`/`false`/`no`) la sonda reale torna
attiva; la voce non altera la sonda messa in cache. Gate (`sim= 1` in
`tools/sh/check_3d_renderers.sh`) e MiniTest (`3d/scene_renderer.bas`) usano questa voce
per coprire il ramo `HWAVAIL=0`.

**Parità misurata (gate `tools/sh/check_3d_renderers.sh`, 10 scene 64×48)**: 9 scene a scarto
medio 0,00–0,04/255 con 0 pixel oltre soglia, la scena con `SCENE LINE` a media 0,90/255 e 1%
di pixel diversi (limiti PH: media ≤ 2/255, pixel diversi ≤ 2%). Con `SCENE.HWAVAIL() = 0` il gate
stampa **SKIP dichiarato**, non un verde finto.

**Limiti dichiarati del renderer hardware**: `SCENE PICK` (buffer di id), il contatore `pixels`
di `SCENE.PIXELS()`/`SCENE.STATS("pixels")`, la normal map di dettaglio del terreno, l'overlay
`SCENE DEBUG` wireframe/normali e `AA` restano del renderer software o non si applicano in
hardware; l'overlay del frustum (`DEBUG 2+`) è disegnato in software dopo il readback. Per
questi usi scegliere `SCENE SOFTWARE`.

MiniTest: `shared/minitests/3d/scene_renderer.bas`. Sample: `shared/samples/3d/RendererBackend.bas`.

### `SCENE RENDER`

Rasterizza tutti gli oggetti nel target: clip contro i sei piani del frustum, divisione
prospettica, back-face, z-buffer, UV prospettici, campionamento bilineare con alpha-test. I
contatori (`DRAWN`, `CULLED`, `PIXELS`) sono **azzerati e ricalcolati** a ogni chiamata, e
`HASH()` diventa lo stesso numero per due frame identici — è la prova che il frame non porta
stato da un render all'altro.

`RENDER` non disegna nulla e restituisce un errore se manca il target (`VIEW` mai chiamato) o se
la scena non ha oggetti/triangoli. **Non** è un errore chiamarlo più volte: è il ciclo normale.

### `SCENE PRESENT`

È il **ponte** fra il 3D e il 2D: copia il **target 3D** (quello di `SCENE VIEW`/`SCENE RENDER`)
nella **pagina 2D corrente** — la stessa pagina in cui scrivono `PSET`, `LINE`, `PRINT` — e non
tocca né la geometria né l'immagine del frame 3D, che restano quelli dell'ultimo `RENDER`. Quello
che chiude è il **giro**: `SCENE.STATS("renders")` riparte da zero (vedi `SCENE.STATS`), mentre
`renders_max` conserva il massimo.

```basic
SCENE VIEW 320, 180, 55
SCENE RENDER
SCENE PRESENT              ' il 3D diventa lo sfondo della pagina
LINE (1, 1)-(318, 1), 3    ' HUD 2D disegnato SOPRA
```

#### Ordine: `RENDER` → `PRESENT` → 2D sopra

`PRESENT` non rasterizza: copia. L'ordine quindi conta, e nell'ordine sbagliato il risultato è
vuoto senza nessun errore:

1. `SCENE RENDER` scrive nel **target** del 3D;
2. `SCENE PRESENT` copia il target nella pagina 2D (dall'angolo in alto a sinistra, oppure in
   `(x, y)` se la vista è stata dichiarata con `SCENE VIEW x, y, w, h, fov`);
3. i comandi 2D successivi disegnano **sopra** il 3D, sulla stessa pagina.

Un `PRESENT` prima del primo `RENDER` è rifiutato: senza target non c'è niente da copiare. Un
`RENDER` dopo `PRESENT` **non** aggiorna la pagina: la copia è un fotogramma, non un
collegamento, quindi il ciclo corretto è `RENDER`, `PRESENT`, poi il 2D. Chiamare `PRESENT` due
volte di fila dà lo stesso risultato della prima (il target non è cambiato).

#### Copia 1:1, nessuna scalatura

La copia è **pixel per pixel** con lo stesso formato (il target e le pagine contengono lo stesso
valore `0x00RRGGBB`), **dall'origine della vista** (in alto a sinistra con `VIEW w, h, fov`;
in `(x, y)` con `VIEW x, y, w, h, fov`) e **ritagliata** alle due dimensioni più
piccole: se il target è `8×8` in una pagina `16×16`, riempie solo l'angolo in alto a sinistra e
il resto della pagina resta quello che c'era prima. Non c'è uno "stiramento" implicito: per
occupare tutta la pagina il target deve avere le **stesse dimensioni** (`SCENE VIEW` con la
larghezza e l'altezza della pagina, come fa `shared/samples/3d/PresentLoop.bas` con `320×180`).

`PRESENT` **non** azzera la pagina: sovrascrive la zona che il target copre, lascia il resto
intatto. È per questo che la pagina va preparata prima (sfondo 2D, `CANVAS CLEAR` o `CLS`).

#### Canvas o `SCREEN`: cambia solo la destinazione

La destinazione è sempre `active_page()`, la pagina 2D attiva, e si sceglie con i comandi 2D già
esistenti — `PRESENT` non ha varianti per l'uno o per l'altro:

| destinazione | come si attiva | che cosa succede |
|---|---|---|
| **canvas offscreen** | `CANVAS NEW w, h INTO c` + `CANVAS USE c` | caso headless: la pagina non è visibile, ma è leggibile con `CANVAS GET`, salvabile in PNG con `CANVAS SAVE` e confrontabile con `SCENE.HASH()` |
| **pagina dello schermo** | `SCREEN 12` (o `SCREEN 12, w, h, 32`) | la pagina è quella visibile: il **pump SDL** la mostra nella finestra al tick successivo |

Se nessuna pagina 2D è attiva, il comando è rifiutato con l'errore
`SCENE PRESENT: nessuna pagina 2D attiva (SCREEN o CANVAS USE prima)`: un canvas creato e mai
selezionato con `CANVAS USE` non conta.

#### Regola GPM

`PRESENT` scrive **memoria** (target → pagina) e va eseguito **dentro un task GPM**, che è l'unico
esecutore di codice BASIC (§0ter): è il task che esegue il ciclo di gioco a copiare, mai il
thread di un evento o di rete. Fuori da un task, con lo scheduler GPM attivo, il comando è
rifiutato in modo esplicito (`E_NO_TASK`, "fuori dal task GPM") invece di scrivere da un thread
che non possiede la pagina; nei tool e negli oracoli, dove lo scheduler non è attivo, la stessa
chiamata funziona in modo sincrono.

`PRESENT` **non tocca SDL**: Cocoa/SDL si chiamano solo dal main thread, il BASIC gira sul worker.
Con `SCREEN` la catena è: il worker copia nel buffer della pagina, il pump sul main thread la
posta a video al tick successivo. È anche il motivo per cui non c'è un "present" di SDL dentro
questo comando: lo fa già il pump della finestra.

MiniTest: `shared/minitests/3d/scene_present.bas` — un quad rosso in un target `8×8`, una pagina
`16×16` con sfondo palette 1: dentro il target si legge `1090453504` (`0xFF0000`), fuori resta
`1073741994` (`0x400000AA`), e una seconda `PRESENT` lascia il valore identico. Sample:
`shared/samples/3d/PresentLoop.bas` — 24 fotogrammi `320×180` su canvas, con `RENDER` → `PRESENT` → HUD
2D sopra e `CANVAS SAVE` per ogni frame; stampa `frame= 24  hash= 464449865  corner= 1074730793  centro= 1086957446  bordo= 1074730793` (identico sulle quattro gambe).

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C) con gli stessi byte:
la copia vive una volta sola nel modulo grafico che possiede le pagine (`gmb_gfx_present_argb`),
e il 3D fornisce solo il puntatore e le dimensioni del frame.

### `SCENE SAVE path$`

Scrive il frame corrente in PNG (stessa risoluzione del target, nessuna scala). È l'unico comando
del dominio che tocca il filesystem: serve ai test e alle catture, non al ciclo di gioco.

### `SCENE LOAD path$ [, o]`

Aggiunge all'oggetto corrente — o all'oggetto `o`, se lo si indica — la **geometria di un file**:
è il ponte fra il lavoro d'autore (Blender, un esportatore OBJ, il convertitore
`tools/basic/obj2gmbscene.bas`) e la scena che si disegna con `SCENE RENDER`.

```basic
SCENE OBJECT 200, 60, 60
SCENE LOAD "models/cube.obj"          ' nell'oggetto corrente
SCENE OBJECT 60, 120, 220
SCENE LOAD "models/cube.gmbscene", 2  ' nell'oggetto 2, senza spostare il corrente
```

| argomento | significato |
|---|---|
| `path$` | percorso del modello, relativo alla cartella del programma (come `WORLD LOAD`) |
| `o` | oggetto di destinazione `1..n`; **omesso** = l'oggetto corrente (quello dell'ultimo `SCENE OBJECT`) |

**Il formato lo decide il contenuto del file**, non l'estensione:

| contenuto | che cosa si carica |
|---|---|
| testo OBJ | vertici e facce; facce `v`, `v/vt`, `v//vn`, `v/vt/vn`, indici **negativi** relativi, poligoni scomposti a ventaglio. `vn` e i materiali sono ignorati (le normali le calcola il renderer) |
| documento `gmb-3d` con `kind:"mesh"` | i tre array piatti `vertices` (5 numeri per vertice: `x,y,z,u,v`) e `tris` (3 indici per triangolo); è il formato che scrive `obj2gmbscene.bas` |
| GLB o `.gltf` (glTF 2.0) | buffer dal BIN del GLB, da `data:` base64 o da file affiancati; nodi con matrice/`TRS`, accessor `POSITION`/`NORMAL`/`TEXCOORD_0`/`indices` (8/16/32 bit, anche `normalized`), primitive in `mode` 4/5/6. Materiali: `baseColorFactor` diventa la tinta e **ogni** `baseColorTexture` (PNG) prende uno slot del banco (8 per la scena, condivisi con `SCENE TEXTURE`). Il modello resta **un solo oggetto**: ogni triangolo ricorda la sua immagine e il disegno cambia texture a ogni materiale, quindi `OBJPOS`, tinta e flag valgono per tutto il modello. Una sola immagine è la texture dell'oggetto (come prima); più materiali senza texture diventano una palette 16×1; in un modello misto i materiali senza texture usano la palette e gli altri la loro immagine. Skin, animazioni e morph target non sono interpretati (bind pose); le texture JPEG sono rifiutate |

**Semantica.** La geometria si **accoda** a quella già presente: `SCENE LOAD` non azzera
l'oggetto, quindi due `LOAD` di fila sommano i vertici (e un `SCENE BOX` prima di un `LOAD` resta).
I triangoli portano l'indice dei vertici del file già traslato, quindi la geometria resta
coerente qualunque sia lo stato di partenza. Il caricamento è **atomico**: se il file manca o è
rotto non entra **niente** nella scena e l'errore è una normale eccezione BASIC, catturabile con
`TRY`/`CATCH` (o `ON ERROR`).

**Normali e luce.** Un modello glTF che dichiara l'accessor `NORMAL` entra in scena **con le
normali di vertice** (portate in scena con la **trasposta inversa** della matrice del nodo e
normalizzate, così una scala non uniforme non le piega): vale quindi il
percorso di `SCENE LIGHT` **per pixel** descritto sopra, e un modello curvo si ombreggia senza
gradini di faccia. Un file **senza** `NORMAL` resta sul percorso per faccia, come una mesh
dichiarata con `SCENE VERTEX` a 5 argomenti. MiniTest: `shared/minitests/3d/scene_load_gltf_light.bas`
(stesse posizioni con `NORMAL` diverse: decide la normale del file, non quella geometrica).

**Caricare su un oggetto già usato.** La geometria si somma a quella presente e gli indici del
file vengono ribasati sui vertici già dell'oggetto (senza lo spostamento le facce del modello
finirebbero sulla geometria precedente). Le immagini dei materiali si applicano **sempre**,
perché sono per triangolo; tinta e palette del modello invece solo se l'oggetto era vuoto:
l'oggetto ha una sola texture propria e un `LOAD` che si accoda non la cambia.

**Banco texture.** Gli slot sono 8 in tutta la scena e si dividono fra `SCENE TEXTURE`,
`SCENE THING` e i modelli caricati. Un modello con più materiali testurizzati consuma uno slot
per **immagine distinta** (due materiali sullo stesso PNG ne usano uno solo), più uno per la
palette se mescola materiali con e senza texture. `SCENE LOAD` conta gli slot che gli servono
**prima** di accodare: se non bastano l'errore è esplicito — `servono N slot texture, M liberi
su 8` — e la scena resta com'era, senza un modello caricato a metà con i colori sbagliati.

```basic
TRY
  SCENE LOAD "models/non_esiste.obj"
CATCH e AS ERR
  PRINT "modello assente"
END TRY
```

**Perché è un comando e non una funzione**: esegue un'azione (aggiunge geometria) e non restituisce
un valore; i conteggi si leggono con `SCENE.VERTS()`/`SCENE.TRIS()`.

MiniTest: `shared/minitests/3d/scene_load.bas` — OBJ (7 vertici, 3 triangoli), documento mesh
(4/2), file inesistente catturato **senza** toccare la scena, `LOAD` con oggetto esplicito che non
sposta il corrente, e un quad caricato da file effettivamente disegnato (`drawn= 2`).
Sample: `shared/samples/3d/mesh_load.bas` — lo stesso cubo nei due formati, affiancati e resi:
`v= 46  t= 24  err= 1  keep= 46/24  drawn= 16  hash= 937363937`, identico sulle quattro gambe.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C) con gli stessi byte:
lettura, validazione e accodamento vivono una volta sola nel runtime C (`gmb_3d_mesh_io.c`), le
gambe cambiano solo l'ABI che le chiama. Per ispezionare un GLB prima di usarlo c'è `gltfdump`
(§«3D tooling» di `tools/README.md`); il gate `tools/sh/check_3d_assets.sh` carica ogni asset mesh
con questa stessa funzione.

### `SCENE SOUND n, freq, dur, x, y, z, dist, vol`

Suona un tono e lo **lascia nella scena** come sorgente posizionale nello slot `n`: le due letture
`SCENE.SOUNDGAIN`/`SOUNDPAN` continuano a rispondere su quella sorgente finché lo slot non viene
riusato o la scena non viene azzerata. Il listener è la **camera**: non c'è un secondo listener da
configurare, gain e pan si calcolano dall'occhio e dallo `yaw` di `SCENE CAMERA`.

| argomento | significato |
|---|---|
| `n` | slot della sorgente, `1..16`; riusare uno slot ne **sostituisce** la sorgente |
| `freq` | frequenza del tono in Hz, `1..20000` |
| `dur` | durata in secondi, `0..30` (lo zero è rifiutato) |
| `x`, `y`, `z` | posizione della sorgente nel mondo; `y` è l'altezza, come tutto il dominio |
| `dist` | distanza entro cui la sorgente si sente, `≥ 0`; **`0` = nessuna attenuazione** |
| `vol` | volume della sorgente, `0..100` (100 = pieno) |

**Gain — attenuazione lineare.** `gain = clamp(1 − d / dist, 0, 1) × vol / 100`, con `d` la distanza
fra occhio e sorgente: sulla sorgente vale `vol/100`, a metà di `dist` la metà, oltre `dist` è `0`
(clampato, mai negativo). Con `dist = 0` non c'è caduta: il gain resta `vol/100` a qualunque
distanza — è la forma giusta per un suono d'interfaccia o per una musica.

**Pan.** Proiezione della direzione camera→sorgente sull'**asse destro** della camera, `−1`
sinistra … `+1` destra, clampata. A `yaw 0` il **+x è a sinistra**, la convenzione dello schermo
(la stessa di `SCENE.PIXEL`): una sorgente a `x` positivo dà pan **negativo**. Il **pitch non
entra** nel pan e una sorgente sull'occhio dà pan `0`.

**Dove si applica.** Nei campioni che il motore sintetizza, per canale: nessun mixer esterno, nessun
simbolo in più. Il tono parte con il gain e il pan del **momento del comando** (uno scatto);
`RENDER` ricalcola i valori della sorgente dalla camera corrente — sono gli stessi che leggono
`SOUNDGAIN`/`SOUNDPAN` — e il tono in corso li segue dal blocco successivo, senza ripartire. Una
sorgente ferma che finisce dietro le spalle cambia lato da sola.

**Gain `0` = nessun tono.** Oltre `dist` (o con `vol 0`) il gain è `0` e il motore non avvia proprio
il tono: la sorgente resta dichiarata nello slot, le due letture rispondono `0`, ma non si sente
niente — non è un errore, è l'attenuazione che ha fatto il suo lavoro.

**Voci.** Suonano insieme al massimo **8 sorgenti**: la voce di uno slot è `(n − 1) MOD 8` ed è
condivisa con `SOUND`/`PLAY_FILE`. La nona sorgente prende la voce di quella che la occupava — quel
tono si interrompe, ma lo slot **non** si svuota: le due letture restano per slot.

**Non attende.** È un effetto one-shot: il comando ritorna subito e non blocca il worker GPM
(§0ter), quindi si chiama dentro il ciclo che disegna il frame. Senza device (headless) non si
sente nulla, ma gain e pan si calcolano lo stesso: è esattamente ciò che rende la superficie
verificabile in CI.

`SCENE RESET` svuota gli slot con il resto della scena.

```
SCENE CAMERA 0, 46, 0, 0, 0
SCENE SOUND 1, 440, 0.15, 0, 46, 60, 0, 100     ' davanti, alla stessa quota dell'occhio
PRINT "g="; SCENE.SOUNDGAIN(1)                 ' g= 1  (dist 0 = nessuna attenuazione)
PRINT "p="; SCENE.SOUNDPAN(1)                  ' p= 0
SCENE SOUND 2, 880, 0.15, -40, 46, 10, 0, 60   ' a −x = a DESTRA dell'occhio
PRINT "p="; SCENE.SOUNDPAN(2)                  ' p≈ 0.97
```

MiniTest: `shared/minitests/3d/scene_sound.bas`, con gli stessi valori su C99Native, IL, PCode e
VM/C.

---

### `SCENE LINE x1, y1, z1, x2, y2, z2 [, o]`

Disegna un **segmento 3D** come geometria della scena. È il verbo del wireframe vero: non è
l'overlay diagnostico di `SCENE DEBUG`, che serve a guardare i difetti del rasterizzatore e non
scrive la profondità.

| Forma | Significato |
|---|---|
| `SCENE LINE x1, y1, z1, x2, y2, z2` | segmento dell'**oggetto corrente** (serve uno `SCENE OBJECT` prima) |
| `SCENE LINE o, x1, y1, z1, x2, y2, z2` | segmento dell'oggetto `o` (`1..nobj`), **senza** cambiare l'oggetto corrente |

Parametri: gli estremi nello **spazio dell'oggetto** (le stesse coordinate di `SCENE VERTEX`),
in unità mondo. L'oggetto li trasforma con il suo `SCENE OBJPOS` (posizione, yaw, pitch, roll),
quindi un cubo ruotato porta con sé i suoi spigoli.

Semantica:

* **tinta e luce** sono quelle dell'oggetto (`SCENE OBJECT r, g, b` e la luce base di
  `OBJLIGHT`, 0..255): il colore del pixel è `tinta * luce / 255`. Le lampade per pixel non si
  applicano ai segmenti, perché un filo non ha una normale con cui calcolare `N·L`;
* **profondità**: il segmento passa dal clip dei sei piani (`|x|,|y|,|z| ≤ w` in clip space),
  dalla divisione prospettica e dal **depth test**, e scrive la profondità. Quindi i fili dietro
  un solido restano nascosti e quelli davanti lo coprono: è ciò che `SCENE DEBUG 1` non fa. Il
  confronto usa un bias relativo (`d·1.02 + 0.02`), così un bordo coplanare a una faccia resta
  visibile invece di z-fightare;
* **identità**: con `SCENE PICK on` i pixel del segmento portano l'id dell'oggetto, come quelli
  dei triangoli; `SCENE.PICK(x, y)` li vede;
* **contatori**: i segmenti **non** entrano in `SCENE.VERTS()`/`SCENE.TRIS()` (non sono mesh) e
  i loro pixel passano dal depth test come gli altri, quindi si sommano a `SCENE.PIXELS()`;
* un segmento **interamente fuori** dal frustum (o dietro la camera) è scartato dal clip senza
  errori e senza pixel; coordinate NaN/Inf sono un errore BASIC catturabile da `TRY`/`ON ERROR`,
  con il testo canonico del runtime.

```
SCENE OBJECT 40, 90, 200
SCENE OBJPOS 0, 0, 0, 45
SCENE BOX -1, -1, -1, 1, 1, 1        ' il solido
SCENE OBJECT 255, 230, 90            ' i fili: tinta gialla
SCENE LINE -1, -1, -1, 1, -1, -1     ' uno spigolo dell'oggetto corrente
SCENE LINE 1, 0, 0, 0, 0, 0, 2       ' un asse dell'oggetto 1, senza cambiare il corrente
SCENE RENDER
```

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C): il segmento è
accodato al suo oggetto nel runtime C (`gmb_3d_cmd.c`) e rasterizzato da UN kernel condiviso
(`gmb_3d_line.c`), quindi i byte sono gli stessi ovunque.

MiniTest: `shared/minitests/3d/scene_line.bas` (id dell'oggetto nei due versi, colore della
tinta, pixel contati, segmento dietro la camera scartato).
Sample: `shared/samples/3d/Wireframe.bas` — cubo pieno con i 12 spigoli in rotazione.

### `SCENE DEBUG 0..3`

Accende un **overlay diagnostico** sul frame: serve a vedere i difetti del rasterizzatore in
un fotogramma invece di dedurli dal confronto fra golden. I modi sono cumulativi.

| Modo | Che cosa aggiunge | Colore |
|---|---|---|
| `0` | niente (spento, default) | — |
| `1` | wireframe: **bordi dei triangoli effettivamente disegnati** | verde `0x00FF00` |
| `2` | `1` + **frustum**: il tronco di vista in un diagramma in basso a destra | ciano `0x00FFFF` |
| `3` | `2` + **normali**: un segmento per vertice lungo la normale (mezze unità) | magenta `0xFF00FF` |

Perché il wireframe sta **dentro** il rasterizzatore e non in un pass separato: disegna il
bordo di ogni triangolo che ha superato clip, near/far, back-face cull e far-plane, cioè gli
stessi triangoli che hanno scritto i pixel. Un wireframe costruito dalla geometria dichiarata
mostrerebbe i triangoli *attesi*, e nasconderebbe proprio il difetto da cercare (un buco, una
faccia scartata, un clip sbagliato).

Tre proprietà che rendono il modo utilizzabile:

* **non altera la rasterizzazione**: l'overlay non scrive la profondità, quindi i triangoli
  successivi restano correttamente visibili; con `SCENE DEBUG 0` il frame è **identico** a
  prima (vedi il MiniTest, che confronta l'hash di andata e ritorno);
* **non conta**: `SCENE.DRAWN()`, `SCENE.TRIS()` e `SCENE.PIXELS()` non cambiano — l'overlay è
  diagnostica, non geometria, e non falsa le misure;
* **non si salva nello stato della scena**: non tocca materiali, oggetti o camera. È però
  un'impostazione di visualizzazione e **sopravvive a `SCENE RESET`** (come `SMOOTH`, `ALPHA`,
  `AA`): spegnerla è compito di `SCENE DEBUG 0`.

Il frustum si guarda **da fuori**, in un diagramma (piramide con l'apice nell'occhio) che occupa
il quadrato in basso a destra: proiettato con la camera stessa, il tronco degenererebbe sempre
nel **bordo del frame**, perché le facce laterali passano per l'occhio e per gli spigoli del
frame — un rettangolo che sembra una cornice e non dice niente. Il tronco del diagramma è
**near 0.1 / far 20**: il far è quello di visualizzazione, non il `SCENE FAR` della nebbia, così
la piramide sta nel riquadro. Le normali esistono solo per le mesh che le dichiarano (vertici
`SCENE VERTEX` a 8 argomenti, o `SCENE BOX`): senza normali il modo 3 è il modo 2.

```
SCENE DEBUG 1                 ' un difetto si guarda
SCENE RENDER
SCENE SAVE "Wire.png"
SCENE DEBUG 3
SCENE RENDER
SCENE SAVE "Normali.png"
SCENE DEBUG 0                 ' si torna esattamente al frame di prima
SCENE RENDER
```

Sample: `shared/samples/3d/DebugViews.bas`, che salva un PNG per ciascuno dei quattro modi.
MiniTest: `shared/minitests/3d/scene_debug.bas` — quattro hash distinti, ritorno a `0`
identico all'hash di partenza, contatori invariati, scan della riga centrale che trova il
verde del wireframe, e `h3 <> h2` (le normali disegnano davvero).

---

## 3. Letture

### `SCENE.OBJON(o)` / `SCENE.OBJX(o)` / `SCENE.OBJY(o)` / `SCENE.OBJZ(o)` / `SCENE.OBJYAW(o)`

Leggono lo **stato di un oggetto** (`o` = `1…nobj`, l'ordine di dichiarazione) dichiarato in
`shared/include/scene.inc` e disponibile su tutte e quattro le gambe. Sono letture: **non**
alzano errori e rispondono con le sentinelle documentate.

| Lettura | Ritorna |
|---|---|
| `SCENE.OBJON(o)` | `1` visibile, `0` spento con `OBJSHOW off`, `−1` oggetto inesistente |
| `SCENE.OBJX(o)` / `OBJY(o)` / `OBJZ(o)` | posizione (mondo) dell'oggetto, `−1000000` se non esiste |
| `SCENE.OBJYAW(o)` | rotazione in gradi, `−1000000` se non esiste |

La posizione è quella che `OBJPOS`/`KEY` hanno scritto (per le chiavi, quella del tempo di scena
corrente): è la stessa che il `RENDER` usa, non una seconda copia. Per le misure aggregate c'è
`SCENE.STATS`.

```basic
SCENE OBJPOS 2, 3, 4, 5, 30
PRINT SCENE.OBJX(2); SCENE.OBJY(2); SCENE.OBJZ(2); SCENE.OBJYAW(2)
PRINT SCENE.OBJON(2)      ' 1
PRINT SCENE.OBJON(9)      ' −1: non esiste
```

MiniTest: `shared/minitests/3d/scene_obj_reads.bas`.

### `SCENE.VERTS()` / `SCENE.TRIS()`

Geometria **dichiarata** (quella che hai scritto), non quella disegnata. Servono a verificare che
la scena sia stata costruita come credi: 1 quad = 4 vertici e 2 triangoli, 1 box = 24 e 12.

### `SCENE.DRAWN()` / `SCENE.CULLED()`

Triangoli passati al rasterizzatore e triangoli scartati nell'**ultimo** `RENDER`. Se
`DRAWN() = TRIS()` il culling non sta lavorando (di solito: tutto frontale, o scena troppo
piccola); se `DRAWN() = 0` la camera non vede nulla (posizione, `yaw`, oppure `pitch` fuori
limite). Il loro rapporto è la diagnosi più rapida di una scena "vuota".

### `SCENE.PIXELS()`

Pixel passati dal depth test, cioè quelli che hanno davvero scritto nel frame. È il numero che
dice se la scena **occupa** lo schermo o se è un puntino lontano.

### `SCENE.HASH()`

FNV-1a a 32 bit del frame: due `RENDER` identici danno lo stesso valore, un cambiamento di
geometria, camera o luce lo cambia. È il modo per confrontare due frame senza guardarli (ed è
quello che usa il MiniTest). Dopo `SCENE RESET` e prima di un `RENDER` vale `0`.

### `SCENE.PIXEL(x, y)`

Colore del target in `0x00RRGGBB` (come le pagine 2D): `r = INT(c / 65536) MOD 256`, eccetera.
Fuori dai limiti (`x < 0`, `y < 0`, `x ≥ w`, `y ≥ h`) restituisce `−1`: la sentinella è un
numero, non un colore, quindi non si confonde con il nero. Prima del primo `RENDER` restituisce
`−1` perché il target non esiste ancora.

### `SCENE.PICK(x, y)`

Id dell'oggetto che ha vinto il depth test nel pixel: `1..256` secondo l'ordine di
dichiarazione degli `SCENE OBJECT`, `0` dove non c'è geometria (fondo, cielo, thing). È il
complemento di `SCENE.PIXEL`: quello dice *che colore*, questo dice *chi*. Occlusione
compresa: se due oggetti si sovrappongono vince il più vicino, anche quando è disegnato per
primo. Richiede `SCENE PICK on`: con il target creato e il buffer spento risponde `−2`, che è
l'unico significato di `−2`. **Senza target** (`SCENE VIEW` mai chiamato) e **fuori dai
limiti** risponde `−1`, come `SCENE.PIXEL`: "assente o fuori" è la stessa sentinella in tutto
il dominio, quindi `−1` non si confonde col fondo (`0`) né con un pick spento (`−2`). Funziona
anche con `SCENE AA on` (l'id è quello del campione più vicino).

### Camera e corpo: `SCENE.X/Y/Z/EYE/YAW/PITCH/HIT`

`X/Y/Z` sono la posizione dell'**occhio** nel mondo, `EYE` l'altezza dell'occhio sui piedi,
`YAW`/`PITCH` l'orientamento in gradi. Servono a chiudere il ciclo «leggo, decido, muovo» senza
tornare al BASIC con variabili parallele: dopo un `MOVE` l'occhio è dove il motore l'ha messo, non
dove avevi chiesto di metterlo.

`HIT()` è l'esito dell'ultimo `MOVE`/`LIFT`, una **maschera**: `1` = una parete, `2` = fermo (la
richiesta non ha spostato nulla: eri già addosso), `4` = la quota è cambiata (gradino salito,
pavimento caduto). I valori si sommano (`3` = parete e fermo), quindi si leggono con `AND`, non
con `=`. Prima di ogni `MOVE` vale `0`.

### Audio posizionale: `SCENE.SOUNDGAIN(n)` / `SCENE.SOUNDPAN(n)`

Gain (`0..1`) e pan (`−1` … `+1`) della sorgente nello slot `n`: sono gli **stessi numeri** che il
motore applica ai campioni, cioè la parte verificabile di `SCENE SOUND` — quella che si legge in CI
senza device. Li aggiorna `RENDER`, ricalcolandoli dall'occhio e dallo `yaw` della camera corrente.

Le sentinelle seguono la convenzione del dominio (un numero, non un errore di superficie): `−1` per
il gain e `−2` per il pan quando lo slot è **vuoto** o fuori `1..16`. Il pan valido include `−1`
(sorgente tutta a sinistra), quindi la sua sentinella non può essere `−1`: è `−2`. Dopo
`SCENE RESET` le due letture tornano alle sentinelle.

### Quote: `SCENE.FLOORAT(x, y, z)` / `SCENE.CEILAT(x, y, z)`

`FLOORAT` è la superficie calpestabile **più alta a o sotto** `y` in quel punto, `CEILAT` il
soffitto **più basso a o sopra** `y`. `−1000000` significa «niente»: fuori dal mondo o sotto ogni
pavimento. Sono le letture che permettono di stare su un tavolo senza una fisica generale: chiedi
la quota e mettici il corpo con `LIFT`. Il flag `4` (**passabile**) non ferma il corpo ma
`FLOORAT` lo **vede** ancora, quindi un tappeto resta visibile alla lettura e attraversabile al
passo.

### Zone: `SCENE.ZONE(x, y, z)` / `SCENE.ZONETAG(id)`

`ZONE` risponde con l'id della **prima zona creata** che contiene il punto, `−1` se nessuna;
`ZONETAG(id)` con il suo tag (`""` se l'id non esiste). La logica tipica è una stanza che si
attiva entrando:

```
IF SCENE.ZONE(SCENE.X(), SCENE.Y(), SCENE.Z()) = 1 THEN
   PRINT "sei in " + SCENE.ZONETAG(1)
END IF
```

### Raggi: `SCENE.SHOOT(range)` · `SCENE.USE(reach)` · `SCENE.SEES(n)`

Il colpo parte dall'**occhio** e va lungo la vista (yaw e pitch compresi).

| Lettura | Risposta |
|---|---|
| `SCENE.SHOOT(range)` | `−1` = niente; altrimenti l'id di ciò che ha preso: **oggetto** (`1…n`, lo stesso id di `SCENE.PICK`) o **indice del thing** (`0…255`) |
| `SCENE.SHOTKIND()` | `0` niente, `1` oggetto, `2` thing: dice come leggere il numero di `SHOOT` |
| `SCENE.SHOTOBJ()` | l'id dell'oggetto colpito, `0` se il colpo non ha preso un oggetto (thing o niente) |
| `SCENE.SHOTDIST()` | distanza del colpo, `−1` se non c'è stato |
| `SCENE.SHOTX()` / `SHOTY()` / `SHOTZ()` | punto colpito, `−1000000` se non c'è stato |
| `SCENE.USE(reach)` | id dell'oggetto davanti entro `reach`, **qualunque sia il flag**, `−1` se niente |
| `SCENE.SEES(n)` | `1` = il thing `n` ha linea di vista verso l'occhio, `0` = non ce l'ha, `−1` = `n` non è un thing esistente |

Le regole che contano:

* **Flag 8 (see-through)** lascia passare colpi e vista; **flag 4 (passabile)** no: è solo
  collisione, non trasparenza. `USE` invece ignora i flag — è il verbo per «prendere quello che
  ho davanti», anche se è un vetro o una decorazione.
* I colpi si fermano sugli **oggetti**; i **thing** sono cilindri verticali larghi `w` (raggio
  `w/2`) alti `h`, con la base a `y`. `SEES` parte dal **70%** dell'altezza del thing.
* `SHOOT` sovrascrive lo stato dell'ultimo colpo a ogni chiamata; `USE` non lo tocca.
* Con la scena vuota o fuori gittata le sentinelle sono `−1`/`0`/`−1000000`: due «niente»
  diversi non si confondono con un id vero. Una gittata nulla o negativa non è un errore:
  torna `−1` come una scena vuota.

```
IF SCENE.SHOOT(200) >= 0 THEN
   IF SCENE.SHOTKIND() = 1 THEN PRINT "preso l'oggetto "; SCENE.SHOTOBJ()
   IF SCENE.SHOTKIND() = 2 THEN PRINT "preso il thing " ; SCENE.SHOOT(200)
   PRINT "a "; SCENE.SHOTDIST(); " passi"
END IF
IF SCENE.SEES(7) = 1 THEN PRINT "il thing 7 ti vede"
```

Disponibili su **C99Native, IL, PCode e VM/C** con gli stessi valori (MiniTest
`shared/minitests/3d/scene_rays.bas`; il gate `tools/sh/check_3d_oracle.sh` verifica
`SHOOT`/`USE`/`SEES` con 22 controlli headless).

### Animazione dichiarativa: `SCENE KEY` e `SCENE TIME`

Un oggetto può avere una **pista di chiavi**: invece di spostarlo a mano a ogni frame, dichiari
dove deve stare in certi istanti e il motore interpola.

```
SCENE OBJECT 255, 0, 0
SCENE BOX -1, -1, 0, 1, 1, 2          ' oggetto 1
SCENE KEY 1, 0, -20, 0, 60, 0, 0, 0   ' al tempo 0: x = -20, yaw 0
SCENE KEY 1, 2,  20, 0, 60, 0, 0, 0   ' al tempo 2: x = +20

SCENE TIME 1
SCENE RENDER                          ' l'oggetto è a x = 0: metà strada
```

| argomento | significato |
|---|---|
| `o` | numero dell'oggetto (`1..n`): l'ordine in cui hai dichiarato gli `SCENE OBJECT`, lo stesso di `SCENE.PICK` |
| `t` | istante della chiave, in **secondi** (`>= 0`) |
| `x, y, z` | posizione dell'oggetto |
| `yaw, pitch, roll` | rotazione in gradi (ordine Y→X→Z) |

**Chi campiona: `RENDER`.** `SCENE KEY` non muove niente — è una dichiarazione. Il campione si
calcola a ogni `RENDER` al tempo fissato da `SCENE TIME t` e viene scritto nell'oggetto, che da lì
si comporta come se avessi usato `SCENE OBJPOS`. Le chiavi si possono dichiarare in qualunque
ordine: si ordinano da sole.

**Fra due chiavi** si interpola linearmente, su tutte e sei le componenti, gradi compresi e senza
avvolgimento: da `yaw` 350 a 10 si passa per 180, non per 0 (se vuoi il giro corto, dichiara una
chiave intermedia a 360). **Fuori dall'intervallo** vale la chiave più vicina: prima della prima
vale la prima, dopo l'ultima vale l'ultima, nessuna estrapolazione. Due chiavi con lo stesso
tempo: vince la seconda che hai scritto.

**Il tempo lo muovi tu.** `SCENE TIME t` è un tempo assoluto in secondi e non avanza da solo (come
il `TICK` a passo fisso del mondo): lo stesso programma, con gli stessi `SCENE TIME`, produce
sempre gli stessi frame — condizione necessaria perché le golden restino valide. `SCENE RESET`
riporta il tempo a 0 e cancella tutte le piste.

**Tetti e limiti**, dichiarati e non sorprese: 32 chiavi per oggetto, 65536 per scena; oltre, il
comando è rifiutato con un errore (non ignorato). Un oggetto con pista è riportato al campione a
ogni `RENDER`: se lo sposti con `OBJPOS` e ha delle chiavi, vince la chiave. Il campionamento non
alloca: le piste crescono quando le dichiari, non mentre disegni.

MiniTest: `shared/minitests/3d/scene_key.bas` (posizione e clamp letti dal buffer di `PICK`, yaw e
pitch a 90° che mettono il quad di taglio, roll che cambia il frame). Oracolo:
`gmb_3d_oracle --keycheck` (49 controlli headless, dentro `tools/sh/check_3d_oracle.sh`).

### Livello di dettaglio: `SCENE LOD`

Un oggetto lontano non ha bisogno di tutti i suoi triangoli. `SCENE LOD o, dist, mesh` dice:
**oltre `dist`** unità di distanza dall'occhio, disegna la geometria dell'oggetto `mesh` al posto di
quella di `o`, con la posizione, la rotazione e il colore di `o`.

```
SCENE OBJECT 255, 0, 0
SCENE BOX -10, -10, -10, 10, 10, 10   ' oggetto 1: la versione dettagliata
SCENE OBJPOS 0, 0, 60, 0
SCENE OBJECT 120, 120, 120
SCENE BOX -2, -2, -2, 2, 2, 2         ' oggetto 2: la versione povera
SCENE OBJPOS 0, 0, 0, 0
SCENE LOD 1, 80, 2                    ' oltre 80 unità, l'oggetto 1 usa la mesh 2
```

**La soglia è stretta**: alla distanza esatta vince ancora la geometria piena, la mesh entra solo
**oltre**. Con `dist = 0` la mesh vale sempre (a meno che l'occhio non stia proprio nell'origine
dell'oggetto). La distanza si misura fra l'**occhio** della camera e l'**origine** dell'oggetto.

**Un livello solo.** La mesh è un oggetto come gli altri e continua a disegnarsi per conto suo: di
solito la si tiene lontana o fuori dal frustum. Se anche lei ha un suo `SCENE LOD`, non lo applica
quando fa da sostituta — niente catene e niente cicli. `SCENE LOD 1, 80, 1` (mesh uguale
all'oggetto) non fa niente e non è un errore.

**Identità e mondo non cambiano.** La geometria è quella della mesh, ma l'oggetto resta `o`:
`SCENE.PICK` risponde `o`, il colore è di `o`, e **quote, raggi e collisione** continuano a usare la
geometria dichiarata di `o` (il LOD è una scelta di disegno, non un cambio di collisione). Così un
cambio di dettaglio non sposta il pavimento sotto i piedi e le golden non cambiano. L'ultima
`SCENE LOD` su un oggetto vince; `SCENE RESET` la cancella con il resto della scena.

**Il culling guarda quello che disegni.** L'unica cosa che segue la geometria sostitutiva è il
test di frustum: usa l'AABB locale di `mesh` con la posizione e la rotazione di `o`, perché è
quella la scatola che finisce sullo schermo. Un oggetto può quindi essere fuori campo con la
geometria piena e dentro con la sostitutiva, o il contrario; `SCENE.DRAWN()` e `SCENE.CULLED()`
contano i triangoli della geometria scelta, non quelli dichiarati.

**Un oggetto senza geometria può ospitare solo il LOD.** Un `SCENE OBJECT` senza vertici sotto la
soglia non mostra niente (non ha geometria); oltre la soglia disegna la mesh con la sua posizione,
il suo colore e la sua identità. Non essendo nell'AABB mondo non è un ostacolo per `FLOORAT`,
raggi o collisione, ma `SCENE.PICK` lo restituisce dove la mesh copre il pixel. Se invece è la
mesh a essere vuota, oltre la soglia non si disegna niente: non è un errore, il test dei
triangoli è sulla geometria scelta.

MiniTest: `shared/minitests/3d/scene_lod.bas` (soglia, identità di `PICK`, copertura dello schermo,
un livello solo, `SHOOT` che usa la geometria dichiarata, `RESET`). Oracolo:
`gmb_3d_oracle --lodcheck` (35 controlli headless, dentro `tools/sh/check_3d_oracle.sh`).

### Instancing per materiale: `SCENE INSTANCE`

Molte copie dello stesso oggetto — sedie, lampioni, mattoni — non hanno bisogno di altrettante
copie di vertici e triangoli. `SCENE INSTANCE o, src` dice: l'oggetto `o` disegna **la geometria e
il materiale** dell'oggetto `src`, con la sua posizione, la sua rotazione e il suo colore.

```
SCENE OBJECT 200, 200, 200
SCENE BOX -5, -5, -5, 5, 5, 5        ' oggetto 1: la geometria condivisa, dichiarata una volta
SCENE OBJPOS 0, 0, 400, 0            ' fuori scena: non si vede da sé
SCENE OBJECT 255, 0, 0
SCENE OBJPOS -40, 0, 80, 0           ' oggetto 2: una collocazione
SCENE OBJECT 0, 255, 0
SCENE OBJPOS 40, 0, 80, 0            ' oggetto 3: un'altra
SCENE INSTANCE 2, 1
SCENE INSTANCE 3, 1
```

**Il materiale è quello della sorgente.** I flag (masked, traslucido, due lati) e la luce base
vengono da `src`; la tinta resta quella di `o`, così ogni istanza può avere il suo colore pur
condividendo la geometria. Texture, `SMOOTH`, `ALPHA`, `TWOSIDED` e `AA` sono stato di scena: uno
per frame, non uno per oggetto.

**La sorgente resta un oggetto come gli altri** e continua a disegnarsi per conto suo: di solito la
si tiene fuori scena o fuori dal frustum. **Un livello solo**: se anche lei è un'istanza (o ha un
`SCENE LOD`), non lo riapplica quando fa da sorgente. `SCENE INSTANCE 2, 2` riporta l'oggetto alla
propria geometria.

**`INSTANCE` e `LOD` si contendono la stessa scelta** («quale geometria»): l'ultima dichiarazione
vince e azzera l'altra. La differenza è nel materiale: il LOD tiene flag e luce dell'oggetto,
l'istanza prende quelli della sorgente.

**Identità e mondo non cambiano.** `SCENE.PICK` risponde `o`; quote, raggi e collisione continuano
a usare la geometria dichiarata di `o` — un ospite senza vertici non è un ostacolo. Il **culling
del frustum**, invece, guarda la geometria disegnata (quella della sorgente) con il modello di `o`:
un oggetto può essere in campo grazie all'istanza anche se la sua geometria dichiarata è fuori. Non
c'è soglia di distanza: l'istanza vale sempre; `SCENE RESET` la cancella con il resto della scena.

MiniTest: `shared/minitests/3d/scene_instance.bas` (geometria e materiale della sorgente, identità
di `PICK`, un livello solo, `src = o`, `LOD`/`INSTANCE` last-wins, raggi, `RESET`). Oracolo:
`gmb_3d_oracle --instcheck` (92 controlli headless, dentro `tools/sh/check_3d_oracle.sh`).

### Skinning: `SCENE BONES`, `POSEBONE`, `WEIGHT`, `ANIM`

Un albero che ondeggia, una porta a cerniera, un braccio: la geometria è una, ma i vertici non si
muovono tutti insieme. Lo skinning lega i vertici alle **ossa**, e ogni osso porta la sua
trasformazione.

```
SCENE BONES 2                        ' due ossa
SCENE OBJECT 200, 200, 200
SCENE BOX -5, -5, 0, 5, 5, 20        ' oggetto 1: la geometria
SCENE WEIGHT 1, 0, 1, 1              ' il vertice 0 (dentro l'oggetto) segue l'osso 1 al 100%
SCENE WEIGHT 1, 1, 1, 1
SCENE OBJPOS 0, 0, 60, 0
SCENE POSEBONE 1, 0, 0, 0, 30        ' l'osso 1 ruota di 30 gradi
SCENE RENDER
```

**La posa è una trasformazione nello spazio dell'oggetto**, come `OBJPOS`: `POSEBONE b, x, y, z,
yaw`, e la forma lunga `POSEBONE b, x, y, z, yaw, pitch, roll`. La posa di default è l'identità,
quindi finché non chiami `POSEBONE` non cambia niente, e riportare una posa a zero la riporta
esattamente all'identità.

**`WEIGHT o, v, bone, w`**: `o` è l'oggetto (`1..n`), `v` il vertice **contato da zero dentro
l'oggetto** (come gli indici di `QUAD`), `bone` l'osso (`1..BONES`) e `w` il peso `0..1`. Al massimo
**due influenze** per vertice — la terza è un errore esplicito. I pesi si **normalizzano alla
somma**: `0` non muove il vertice, `1` e `1` fra due ossa danno il punto medio, un peso solo vale
tutto anche se vale `0,25`.

**Cosa non cambia.** Come LOD e istanze, lo skinning è solo una scelta di disegno: `FLOORAT`,
`SHOOT`, `USE`, collisione e l'AABB mondo restano quelli della geometria **dichiarata**. Anche il
culling guarda la scatola dichiarata: una posa che porta i vertici molto fuori può essere scartata
prima di disegnare. Le normali dichiarate (`VERTEX` a 8 argomenti) **non** si skinano: la luce per
faccia sì, perché usa le posizioni skinnate.

**Costo e memoria.** I pesi sono 4 byte per vertice e i loro buffer nascono al primo `WEIGHT`: una
scena senza skinning non paga niente. `RENDER` non alloca. `SCENE BONES` azzera pose e pesi (cambiare
scheletro non lascia legature appese) e `SCENE RESET` azzera tutto.

**Animare senza scrivere la posa a ogni frame: `SCENE ANIM`.** È l'analogo di `SCENE KEY` per le
ossa: `SCENE ANIM b, t, x, y, z, yaw` (e la forma lunga con `pitch, roll`) dichiara una chiave
dell'osso `b` al tempo `t`, e `RENDER` le campiona al tempo di scena (`SCENE TIME`, lo stesso che
muove gli oggetti). Le chiavi si ordinano da sole, quindi si possono dichiarare in qualunque ordine;
prima della prima vale la prima, dopo l'ultima vale l'ultima; fra due si interpola linearmente su
tutte e sei le componenti.

```
SCENE BONES 1
SCENE WEIGHT 1, 0, 1, 1
SCENE ANIM 1, 0.0, 0, 0, 0, 0       ' a 0 s: posa dritta
SCENE ANIM 1, 1.0, 0, 0, 0, 30      ' a 1 s: ruotata di 30 gradi
SCENE TIME 0.5                       ' a metà tempo: 15 gradi
SCENE RENDER
```

La pista **scrive la posa dell'osso**, quindi `POSEBONE` e `ANIM` sono lo stesso stato: se ci sono
chiavi, sono loro a decidere (vengono campionate per ultime). Tetti dichiarati: 32 chiavi per osso e
65536 per scena; `SCENE BONES` svuota le piste insieme a pose e pesi (cambiare scheletro cambia il
significato degli indici degli ossi) e `SCENE RESET` azzera tutto. Attenzione a non confonderlo con
`WORLD ANIM`, che anima le picture dei settori: sono domini diversi.

MiniTest: `shared/minitests/3d/scene_skin.bas` (peso 0 e posa identità che non muovono niente, posa
che sposta il quad, fusione fra due ossa, peso singolo normalizzato, `RESET`) e
`shared/minitests/3d/scene_anim.bas` (chiavi a metà tempo, clamp prima/dopo, pista che batte il
`POSEBONE`). Oracolo: `gmb_3d_oracle --skincheck` (59 controlli headless, dentro
`tools/sh/check_3d_oracle.sh`).

### Statistiche per nome: `SCENE.STATS(nome$)`

Le stesse misure delle letture qui sopra, più i contatori che servono a capire **come** gira il
ciclo, con un nome invece che con una funzione per ognuna.

| `SCENE.STATS(...)` | Risposta |
|---|---|
| `"tris"` | triangoli dichiarati (come `SCENE.TRIS()`) |
| `"draw"` / `"culled"` / `"pixels"` | contatori dell'ultimo `RENDER` (come `DRAWN`/`CULLED`/`PIXELS`) |
| `"objs"` | oggetti dichiarati |
| `"bytes"` | memoria **riservata** dalla geometria (capacità, non uso): non scende con `RESET` |
| `"allocs"` | allocazioni del motore 3D dall'avvio del programma: **deve restare fermo mentre si disegna** |
| `"renders"` | quante volte hai chiamato `RENDER` nel frame in corso: `PRESENT` chiude il frame e lo azzera |
| `"renders_max"` | il massimo di `renders` da `RESET` in poi |
| altro | `−1`: nome sconosciuto (maiuscole e minuscole non contano) |

```
SCENE RENDER
PRINT "triangoli disegnati: "; SCENE.STATS("draw")
PRINT "allocazioni finora:   "; SCENE.STATS("allocs")
IF SCENE.STATS("renders") > 1 THEN PRINT "RENDER chiamato piu' di una volta in un frame!"
```

**Perché contano `allocs` e `renders`.** Sono le due invarianti del motore che non si vedono a
occhio: un frame che alloca (buffer nuovo, crescita) e un frame con più di un `RENDER` — tipico di
chi renderizza dentro un handler — si leggono qui. `allocs` non si azzera mai: se cresce mentre
disegni, c'è un'allocazione dentro il frame. `renders` si azzera a ogni `PRESENT` perché è il
present che chiude il giro.

**Il tempo di un frame non c'è.** Non è una dimenticanza: un orologio dentro `RENDER` misurerebbe
la macchina, non il motore, e sotto contesa non vuol dire niente. I millisecondi li dà il banco
(`tools/sh/bench_3d.sh`), che sta fuori e li stampa lui.

Disponibile su **C99Native, IL, PCode e VM/C** con gli stessi valori (MiniTest
`shared/minitests/3d/scene_stats.bas`; il gate `tools/sh/check_3d_oracle.sh` verifica le chiavi,
`renders_max` e il `RESET` con 22 controlli headless).

---

## 4. Terreno georeferenziato (SCENE TERRAIN)

Il terreno è una **superficie mesh come le altre**: i tile sono oggetti della scena, quindi
`RENDER`, clip, z-buffer, luce, `STATS` e la camera sono quelli di P3–P5. In più il motore sa
**dove** sta ogni tile sulla Terra: il campo di altezza è in gradi e quote WGS84, la scena è in
**ENU** (est, alto, nord in metri) su un'ancora dichiarata, e le quote possono venire da un campo
in memoria o da un DEM su disco (MBTiles, TMS, XYZ, anche su HTTP). Il dominio è sotto-verbi di
`SCENE`, non un namespace nuovo: un namespace proprio duplicherebbe camera, `VIEW`, `FOG`, `FAR`,
`RENDER` e `STATS`.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C) con gli stessi
parametri e gli stessi risultati: lo stato e i calcoli vivono nel runtime C. Serve `IMPORT SCENE`.

### 4.1 Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `SCENE TERRAIN RESET` | libera campo, ancora, tile e sorgente |
| Comando | `SCENE TERRAIN GRID n, lon0, lat0, lon1, lat1` | campo `n×n` con quote a 0 sull'extent in gradi; le opzioni della scena e l'immagine del terreno restano |
| Comando | `SCENE TERRAIN NODE i, j, z` | una quota del campo: colonna `i` da ovest, riga `j` da sud |
| Comando | `SCENE TERRAIN HEIGHTFIELD n, z()` | tutte le quote in un colpo, da un vettore `DOUBLE` |
| Comando | `SCENE TERRAIN ORIGIN lon, lat, h` | ancora ENU della scena (default: centro dell'extent a quota 0) |
| Comando | `SCENE TERRAIN TILE lod, x, y` | costruisce un tile e lo **pinna**: resta anche se la selezione non lo chiede |
| Comando | `SCENE TERRAIN SSE pixel` | errore a schermo tollerato (default `8`) |
| Comando | `SCENE TERRAIN RESIDENT n` | tetto dei tile della selezione (default `64`, massimo `256`) |
| Comando | `SCENE TERRAIN UPDATE` | ricalcola la selezione sulla camera corrente (`RENDER` lo fa da sé) |
| Comando | `SCENE TERRAIN MORPH on\|off` | morphing fra LOD (default **on**) |
| Comando | `SCENE TERRAIN MORPHFACTOR t` | fattore `0…1` forzato; `−1` torna all'automatico |
| Comando | `SCENE TERRAIN SKIRT metri` | fascia di bordo sotto ogni tile (default **2**, `0` la spegne) |
| Comando | `SCENE TERRAIN SOURCE kind$, path$` | da dove vengono le quote: `mbtiles` \| `tms` \| `xyz` |
| Comando | `SCENE TERRAIN ENCODING k [, scale]` | come il pixel diventa metri (default `2`) |
| Comando | `SCENE TERRAIN CACHE dir$ [, MB]` | cartella e tetto della cache su disco (default 256 MB) |
| Comando | `SCENE TERRAIN OFFLINE on\|off` | solo cache: la sorgente non viene interrogata |
| Comando | `SCENE TERRAIN PROFILE mode [, maxlod]` | griglia della piramide (`0` geodetico, `1` Mercatore) e tetto della discesa |
| Comando | `SCENE TERRAIN IMAGE "file.png" [, west, south, east, north]` | l'immagine del terreno in uno slot del banco fuori da quello corrente; box omesso = extent del campo |
| Comando | `SCENE TERRAIN REANCHOR km` | finestra della riancoratura dell'origine ENU (`0` = spenta, default) |
| Comando | `SCENE TERRAIN SHADOW on\|off` | ombra del rilievo: il terreno fa ombra a sé stesso (default **off**) |
| Comando | `SCENE TERRAIN WATER z [, colore]` | piano d'acqua a quota `z` con colore per profondità e onda deterministicamente nel tempo (`WATER 0` lo spegne) |
| Comando | `SCENE TERRAIN DETAIL "file.png" [, metri]` | normal map ripetuta con periodo `metri` (default `64`) che sposta la normale per pixel (`DETAIL ""` la toglie) |
| Comando | `SCENE TERRAIN BAKETILE lod, x, y [, path$]` | salva le quote del campo nel tile XYZ/TMS `(lod, x, y)` con l'encoding corrente, atomico e con la cache aggiornata |
| Comando | `SCENE TERRAIN GEOID on\|off` | quota ortometrica oltre l'ellissoide: somma l'ondulazione del geoide EGM96 a basso ordine (default **off**) |
| Comando | `SCENE TERRAIN VECTOR "file.json"` | legge un GeoJSON (`Point`, `LineString`, `Polygon`) e accoda i segmenti proiettati sul rilievo in un nuovo oggetto giallo `#FFDC40` |
| Funzione | `SCENE.TERRAINZ(lon, lat)` | quota del campo (bilineare), `0` fuori dall'extent |
| Funzione | `SCENE.TERRAINMORPHZ(lon, lat)` | quota della superficie che la scena **disegna** nel punto |
| Funzione | `SCENE.TERRAINZENU(e, n)` | quota del campo nel punto ENU della scena |
| Funzione | `SCENE.TERRAINVALID(lon, lat)` | `1` se il punto cade in un tile residente, `0` se no |
| Funzione | `SCENE.TERRAINTILES()` | tile residenti |
| Funzione | `SCENE.TERRAINLOD(lon, lat)` | lod più fine che copre il punto, `−1` se nessuno |
| Funzione | `SCENE.TERRAINTRIS()` | triangoli del terreno nella scena |
| Funzione | `SCENE.TERRAINTEX()` | slot del banco con l'immagine del terreno, `0` = nessuna |
| Funzione | `SCENE.TERRAINANCHORS()` | riancoraggi automatici dell'origine dall'ultimo campo |
| Funzione | `SCENE.LINES()` | segmenti della scena (`SCENE LINE` e tile vettoriali), non contano in `VERTS`/`TRIS` |

Le letture della cache sono chiavi di `SCENE.STATS`: `"terrain_hit"`, `"terrain_miss"`,
`"terrain_bytes"`.

### 4.2 Spazio, campo e tile

* **Scena = ENU in metri** sull'ancora: `x` est, `y` alto, `z` nord. Ogni vertice nasce da
  (lon, lat, quota) → ECEF → ENU con l'ellissoide WGS84 di `gmbgeo`: la curvatura terrestre è
  nella geometria, non un'approssimazione piana.
* **Campo = geografia**: `n×n` nodi su un extent in gradi, quote in metri. Colonna `i` da ovest,
  riga `j` da sud. Lo stesso campo che legge `GEO.TERRAINZ`.
* **Tile = 33×33 nodi** campionati sul campo o sul DEM: 1089 vertici e 2048 triangoli, più 128
  vertici e 256 triangoli di skirt (default). Il tile è **un oggetto della scena**, quindi
  `SCENE.VERTS()` e `SCENE.TRIS()` lo contano come gli altri.
* **Pinnato o scelto**: `TILE` costruisce ciò che chiedi; `SSE`/`RESIDENT`/`UPDATE` scelgono da
  sé i tile che servono alla camera. I due insiemi si sommano.
* **Texture e UV georeferenziate**: le UV di un nodo sono `(lon, lat)` relative all'**extent del
  campo**, non `0…1` del tile. Così `SCENE TEXTURE "orto.png"` veste l'**intero** rilievo: ogni
  tile campiona la sua parte dell'immagine e il confine fra due tile non la ripete. Senza campo
  (quote da una `SOURCE` sola) l'extent non è dichiarato e le UV tornano locali `0…1` per tile:
  l'immagine si ripete identica su ognuno. Provato da `shared/minitests/3d/scene_terrain_drape.bas`
  (due tile, immagine a due metà: i due tile hanno colori diversi e ognuno è uniforme).
* **L'immagine del terreno è sua, non della scena** (`P11.1b`): `SCENE TERRAIN IMAGE "orto.png"`
  carica il PNG in uno slot del banco scelto **fuori da quello corrente**, quindi un
  `SCENE TEXTURE "altro.png"` non la sostituisce e il terreno continua a disegnare la sua. La
  lettura `SCENE.TERRAINTEX()` dice lo slot in uso (`0` = nessuna).
  Con il **box** dichiarato (`IMAGE "orto.png", lon0, lat0, lon1, lat1`) l'immagine copre solo
  quella finestra geografica e le **parti fuori restano senza immagine** (disegnano come prima del
  comando: la texture corrente della scena, o la sola tinta se non ce n'è una); senza box il box è
  l'extent del campo, come in `P11.1a`. `SCENE TERRAIN IMAGE ""` toglie l'immagine, libera lo slot
  e riporta il frame a quello di prima; lo stesso fa `SCENE TERRAIN RESET` (non c'è più il terreno).
  `SCENE RESET`, `SCENE CLEAR` e `SCENE TERRAIN GRID` la **conservano**: è materiale del campo, e il
  campo in quei comandi resta. Provato da
  `shared/minitests/3d/scene_terrain_image.bas` (box sulla metà ovest: il tile ovest cambia, quello
  est no; `IMAGE ""` riporta l'hash di prima).
* **Stitching a indici condivisi** (`P11.3`): i tile **pinnati** adiacenti (stesso `lod`, lato
  in comune) e dello stesso passo di morph formano un solo oggetto della scena e condividono i
  33 nodi del lato: un vertice di bordo è uno solo, quindi `SCENE.VERTS()` scende di 33 vertici
  per ogni lato condiviso (quattro tile in fila: 4×1217 − 3×33 = 4769 invece di 4868). I
  triangoli non cambiano (`SCENE.TERRAINTRIS()` resta 2304 per tile, 2048 con `SKIRT 0`) e un
  frame con un tile pinnato resta identico a prima. I vertici di skirt restano per tile; i tile
  della selezione automatica restano un oggetto per tile (il loro passo di morph cambia in
  place). Provato da `shared/minitests/3d/scene_terrain_stitch.bas`.

```basic
IMPORT SCENE

SCENE RESET
SCENE VIEW 160, 120, 60, 8000        ' far 8000: un tile lod 14 è largo ~1,9 km
SCENE TERRAIN RESET                  ' il campo sopravvive a SCENE RESET

SCENE TERRAIN GRID 3, 11.25, 39.364013671875, 11.27197265625, 39.375
SCENE TERRAIN NODE 0, 0, 100
SCENE TERRAIN NODE 2, 2, 300
SCENE TERRAIN ORIGIN 11.260986328125, 39.3695068359375, 0
SCENE TERRAIN TILE 14, 8704, 4608

SCENE CAMERA 0, 400, -200, 0, -60
SCENE RENDER
PRINT "tile="; SCENE.TERRAINTILES(), " tris="; SCENE.TRIS(), " drawn="; SCENE.DRAWN()
```

**Ri-ancoratura dell'origine (P11.2).** L'origine ENU è il punto in cui nasce il frame delle
coordinate della scena. `SCENE TERRAIN REANCHOR km` dichiara una finestra intorno all'ancora
(default `0` = spenta): quando la camera si allontana più di `km`, l'origine si sposta sul
punto della vista e i tile si ricostruiscono **una volta**, con la stessa via di
`SCENE TERRAIN ORIGIN`. La camera resta sopra lo stesso punto: le sue coordinate sono
ricalcolate nel frame nuovo (ENU → ECEF → ENU), non traslate di un vettore.
`SCENE.TERRAINANCHORS()` conta gli spostamenti dall'ultimo campo (`TERRAIN RESET` e `GRID`
riportano il contatore a zero; un `TERRAIN ORIGIN` esplicito non si conta).
Il controllo non sta solo in `SCENE TERRAIN UPDATE`: **anche `SCENE RENDER` lo fa**, perché il
disegno chiama l'aggiornamento della selezione. Quindi un riancoraggio può arrivare da un
comando che il programma non ha scritto apposta: dopo un `RENDER` le letture `SCENE.X`,
`SCENE.Y` e `SCENE.Z` possono essere cambiate (la camera è la stessa sul terreno, ma le sue
coordinate nel frame nuovo sono altre) e `SCENE.TERRAINANCHORS()` può essere cresciuto.
Limite dichiarato: il **resto della scena** (oggetti, righe, cose) tiene le sue coordinate
numeriche, quindi dopo un riancoraggio si trova su un altro punto del terreno. Solo il
terreno segue la nuova ancora.
Due casi in cui il contatore **non** cresce: con una `SCENE LINE` (la coda della scena non si
può tagliare, quindi i tile non si ricostruiscono) e con `REANCHOR 0`. La finestra vale anche
per un'ancora scelta a mano: se `SCENE TERRAIN ORIGIN` è più lontano di `km` dalla camera, il
primo `UPDATE` o `RENDER` lo sposta.

**Ombra del rilievo (P11.4).** `SCENE TERRAIN SHADOW on` fa **ombrare il terreno da sé
stesso**: alla costruzione del tile ogni nodo della griglia lancia raggi verso la luce sul
campo delle quote, con la direzione della `SCENE LIGHT` corrente (un sole basso o sotto
l'orizzonte non produce ombre). Il risultato è un valore di luce per vertice, interpolato
sul triangolo: il lato a valle di un crinale si scurisce, il lato in luce non cambia. Acceso
il flag, i tile si ricostruiscono al primo `UPDATE` o `RENDER`; se cambia la direzione
della luce con il flag acceso, la ricostruzione segue al primo `RENDER`. Il costo è tutto
alla costruzione (nessuna allocazione per frame). Con `SHADOW off` — il default — i vertici
non vengono toccati e il frame è **identico** a prima. `SCENE TERRAIN GRID` conserva il
flag come morph e skirt; `SCENE RESET` e `SCENE TERRAIN RESET` lo riportano a spento.

**Acqua (P11.5).** `SCENE TERRAIN WATER z [, colore]` aggiunge un **piano d'acqua**
alla quota `z` (metri, dentro il rilievo del campo: `zmin < z < zmax`, altrimenti è un
errore catturabile; `WATER 0` la spegne). Il piano è un oggetto mesh normale **in coda
dopo i tile** — 33×33 nodi sull'extent del campo, 1089 vertici e 2048 triangoli — quindi
non c'è un secondo rasterizzatore: clip, z-buffer, luce e `RENDER` sono quelli di
sempre. Il colore dipende dalla **profondità** (quota dell'acqua meno quota del campo):
una texture di 128 colonne va dalla riva chiara al fondo scuro; `colore` è `0xRRGGBB`,
omesso = `0x2E6FA8`. L'**onda** è deterministica nel tempo di scena (`SCENE TIME`): due
sinusoidi in metri sul piano ENU (ampiezza 6 m, lunghezza d'onda ~125–180 m); a ogni
`RENDER` quota e normali dei vertici si riscrivono in place, senza allocazioni. Lo
stesso `SCENE TIME` dà lo stesso hash, un istante diverso cambia il frame, e tornando
all'istante di prima si torna all'hash di prima. Il piano non cambia i conteggi del
terreno (`SCENE.TERRAINTRIS()` conta solo i tile) e `WORLD TICK` non lo tocca.
`SCENE TERRAIN GRID` spegne l'acqua (la quota dichiarata valeva per il rilievo vecchio);
`SCENE RESET` e `SCENE TERRAIN RESET` la spengono e liberano lo slot della texture.

**Normal map / dettaglio (P11.6).** `SCENE TERRAIN DETAIL "file.png" [, metri]` carica
una **normal map** in uno slot del banco scelto fuori da quello corrente (come l'immagine
del terreno) e la ripete con periodo `metri` (default `64`; deve essere `> 0` e
`≤ 100000`). L'immagine è una seconda texture: **non** sostituisce l'immagine del terreno
e `SCENE TEXTURE` non la tocca. La ripetizione usa un secondo canale UV (UV2) misurato in
metri sul piano ENU, quindi due tile adiacenti ripetono senza cuciture. Per ogni pixel il
raster campiona la normal map e **ruota la normale** nel piano tangente (T = est, B = nord,
N = normale del vertice) prima del nucleo luce: i byte decodificano `(c − 128)/127`, così
una mappa piatta `(128, 128, 255)` lascia la normale identica e un pendio noto cambia il
fattore di luce del valore atteso. `DETAIL ""` toglie la mappa, libera lo slot e riporta
il frame **identico** a prima; `SCENE TERRAIN GRID` la conserva come l'immagine, `SCENE
RESET` e `SCENE CLEAR` la conservano, `SCENE TERRAIN RESET` la toglie.

**Scrittura delle quote nella sorgente (P11.7).** `SCENE TERRAIN BAKETILE lod, x, y
[, path$]` salva il **rilievo del campo** (`GRID` + `NODE`/`HEIGHTFIELD`) in un tile
XYZ/TMS con l'encoding corrente (`ENCODING 0/1/2`), campionando i 33×33 nodi del
tile. Senza `path$` la destinazione esce dalla `SOURCE` xyz/tms configurata (cartella o
template, con `flipY` per TMS; la sorgente HTTP e MBTiles non si scrivono in questo
modo); con `path$` si scrive nel file indicato. Il file nasce da `tmp` + `rename`
(atomico) e, se la cache è accesa, il blob e il sidecar `.k` si aggiornano con il
CRC nuovo: la lettura successiva del tile è un **hit** e vede le quote nuove. La
scrittura non cambia le opzioni della scena; la coda dei tile si ricostruisce al
prossimo `UPDATE`/`RENDER`. Un PNG troncato o corrotto presente nella sorgente è un
errore esplicito, non un buco silenzioso. Provato da
`shared/minitests/3d/scene_terrain_baketile.bas`.

**Ondulazione del geoide (P11.8).** `SCENE TERRAIN GEOID on` interpreta le quote del
campo o della sorgente come **ortometriche** (sopra il geoide) e somma ai nodi di ogni
tile l'ondulazione `N(lon, lat)` per ottenere le quote ellissoidali della geometria. Il
modello è EGM96 a **griglia 15°** (13 righe × 24 colonne, interpolazione bilineare con
wrap sul meridiano), dichiarato nel runtime e con errore dichiarato **±15 m**; nessun
file esterno e nessuna rete. Al centro del tile lod 14 (8704, 4608) `N = 40.404 m`
contro `43.417 m` di EGM96. Le letture `SCENE.TERRAINZ` e `SCENE.TERRAINZENU` restano
la quota del campo (ortometrica); `SCENE.TERRAINMORPHZ` e i vertici disegnati sono
ellissoidali (`H + N`). `SCENE TERRAIN GRID` conserva il flag come le altre opzioni; un
cambio di flag ricostruisce i tile al prossimo `UPDATE`/`RENDER`; `SCENE RESET` e
`SCENE TERRAIN RESET` lo riportano a spento. Un argomento diverso da `on`/`off` è un
errore catturabile. Provato da `shared/minitests/3d/scene_terrain_geoid.bas`.

**Tile vettoriali (P11.9).** `SCENE TERRAIN VECTOR "file.json"` legge un GeoJSON
`FeatureCollection`: `features[].geometry` con `Point` (un punto, segmento nullo),
`LineString` (`N−1` segmenti) e `Polygon` (anelli chiusi, un segmento per lato; la
chiusura già presente non aggiunge un segmento nullo). Ogni coordinata `[lon, lat]`
è proiettata sul rilievo del campo (quota `SCENE.TERRAINZ`; con `GEOID on` si somma
`N` come ai vertici dei tile) e i segmenti vanno in un **nuovo oggetto** di colore
`#FFDC40` (luce piena), senza cambiare l'oggetto corrente. I segmenti non aggiungono
vertici né triangoli: `SCENE.LINES()` (alias `SCENE.STATS("lines")`) cresce del
numero di segmenti, `SCENE.VERTS()`/`TRIS()` restano. La lettura e la proiezione sono
**atomiche**: file illeggibile, JSON non valido, `features` mancante, tipo non
supportato, coordinate fuori dai limiti o fuori dal campo sono errori BASIC
catturabili e la scena resta com'era. Il comando chiede un campo (`GRID`) e un'ancora;
come `SCENE LINE`, i segmenti impediscono i tagli/ricostruzioni della coda del terreno
(`TERRAIN RESET`, `GRID`, `ORIGIN`, riancoraggio), quindi va chiamato dopo aver
costruito i tile. Provato da `shared/minitests/3d/scene_terrain_vector.bas`.

### 4.3 Default, `RESET` e costi

| Voce | Default | `SCENE RESET` | `SCENE TERRAIN RESET` |
|---|---|---|---|
| campo e ancora | nessuno | **restano** (sono geografia) | liberati |
| tile e sorgente | nessuna | restano | liberati |
| morphing / fattore / skirt | `on` / automatico / `2` | **tornano ai default** | tornano ai default |
| finestra di riancoratura | spenta (`0`) | **resta** | torna a `0` |
| ombra del rilievo | spenta (`SHADOW off`) | torna spenta | torna spenta |
| geoide | spento (`GEOID off`) | torna spento | torna spento |
| acqua | spenta (`WATER 0`) | torna spenta | torna spenta (slot libero) |
| `SSE` / `RESIDENT` | `8` / `64` | **restano** | tornano ai default |
| `PROFILE` | geodetico, `maxlod 18` | torna ai default | torna ai default |
| immagine del terreno | nessuna | **resta** | liberata (lo slot torna libero) |
| normal map / dettaglio | nessuna (`DETAIL ""`) | **resta** | liberata (lo slot torna libero) |

Il reset del terreno è **`SCENE TERRAIN RESET`**. `SCENE TERRAIN GRID` ricostruisce il campo ma
**conserva le opzioni della scena**: `SSE`, `RESIDENT`, `MORPH`, `MORPHFACTOR`, `SKIRT`, `SHADOW`, `GEOID` e l'**immagine
del terreno** (`SCENE.TERRAINTEX()` non cambia), come una camera nuova non cambia la texture della
scena. La tolgono solo `IMAGE ""` e `SCENE TERRAIN RESET`, che liberano lo slot. Stessa regola
per la **normal map** (`DETAIL`): `GRID` la conserva, `DETAIL ""` e `TERRAIN RESET` la tolgono.
L'**acqua** invece si spegne con `GRID`: la quota dichiarata valeva per il rilievo vecchio.

Un cambio di passo di morph si scrive **in place**: i contatori non cambiano. Un cambio di `SKIRT`
cambia la topologia, quindi la coda della scena si ricostruisce. Un `UPDATE` scrive la geometria;
le letture (`TERRAINZ`, `TERRAINMORPHZ`, …) leggono ciò che è costruito, quindi vanno fatte dopo.

### 4.4 Errori

Tutti catturabili con `TRY`/`ON ERROR`; la scena resta quella di prima.

| Situazione | Esempio di messaggio |
|---|---|
| tile fuori dalla piramide | `SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1` |
| `TILE` senza campo o senza ancora | `SCENE TERRAIN TILE: serve un campo (SCENE TERRAIN GRID prima)` |
| `SSE`/`RESIDENT`/`SKIRT`/`MORPHFACTOR` fuori scala | `SCENE TERRAIN SKIRT: metri tra 0 e 1000` |
| `SOURCE` con `kind$` sconosciuto o percorso vuoto | `SCENE TERRAIN SOURCE: kind mbtiles\|tms\|xyz` |
| `ENCODING` fuori da `0…2` | `SCENE TERRAIN ENCODING: 0 grigio, 1 terrarium, 2 terrain-rgb` |
| `CACHE` oltre 4096 MB | `SCENE TERRAIN CACHE: megabyte tra 0 e 4096` |
| `PROFILE` con `mode` diverso da 0/1 | `SCENE TERRAIN PROFILE: mode 0 geodetico | 1 Mercatore` |
| `HEIGHTFIELD` senza campo o vettore corto | `SCENE TERRAIN HEIGHTFIELD: il vettore deve avere almeno n*n quote` |
| `IMAGE` con un box degenere o fuori dai limiti | `SCENE TERRAIN IMAGE: box non valido (max > min, lon in -180..180, lat in -90..90)` |
| `IMAGE` con il banco texture pieno | `SCENE TERRAIN IMAGE: nessuno slot libero nel banco texture` |
| `IMAGE` con un PNG illeggibile | `SCENE TERRAIN IMAGE: PNG non decodificabile` |
| `REANCHOR` fuori scala | `SCENE TERRAIN REANCHOR: chilometri tra 0 e 20000` |
| `WATER` con quota fuori dal rilievo o colore non valido | `SCENE TERRAIN WATER: quota fuori dal rilievo (0.000..300.000)` / `SCENE TERRAIN WATER: colore tra 0 e 16777215` |
| `DETAIL` con periodo non valido o banco pieno | `SCENE TERRAIN DETAIL: metri tra 0 e 100000` / `SCENE TERRAIN DETAIL: nessuno slot libero nel banco texture` |
| `BAKETILE` senza campo, senza `SOURCE`/`path$` o con coordinate fuori piramide | `SCENE TERRAIN BAKETILE: serve un campo (SCENE TERRAIN GRID prima)` / `SCENE TERRAIN BAKETILE: serve SOURCE xyz|tms o un path` / `SCENE TERRAIN BAKETILE: lod 0..22 e x, y in 0..2^lod-1` |
| PNG troncato o corrotto in una sorgente | `SCENE TERRAIN SOURCE: PNG non decodificabile o troncato` |
| `GEOID` con argomento diverso da `on`/`off` | `SCENE TERRAIN GEOID: on|off` |
| `VECTOR` senza campo, con file illeggibile o JSON non valido | `SCENE TERRAIN VECTOR: serve un campo (SCENE TERRAIN GRID prima)` / `SCENE TERRAIN VECTOR: file non leggibile` / `SCENE TERRAIN VECTOR: JSON non valido` |
| `VECTOR` con GeoJSON non valido, tipo sconosciuto o punto fuori dal campo | `SCENE TERRAIN VECTOR: features: atteso un array` / `SCENE TERRAIN VECTOR: geometry.type non supportato "..." (Point, LineString, Polygon)` / `SCENE TERRAIN VECTOR: punto fuori dal campo (lon, lat)` |

Un **tile assente** non è un errore: la griglia resta a 0 e il terreno buca, così il difetto si
vede invece di fermare il programma.

### 4.5 Guide collegate e verifiche

Il terreno ha quattro guide di dettaglio:

* `Guide/utente/SCENE-TERRAIN-PROFILE-Guida-Utente.md` — `PROFILE`, `HEIGHTFIELD`,
  `SCENE.TERRAINZENU`;
* `Guide/utente/SCENE-TERRAIN-MORPH-Guida-Utente.md` — `MORPH`, `MORPHFACTOR`, `SKIRT`,
  `SCENE.TERRAINMORPHZ`;
* `Guide/utente/SCENE-TERRAIN-SOURCE-Guida-Utente.md` — `SOURCE`, `ENCODING`, `CACHE`, `OFFLINE`;
* `Guide/utente/SCENE-TERRAIN-HTTP-Guida-Utente.md` — la stessa `SOURCE` con un URL XYZ/TMS.

MiniTest: `shared/minitests/3d/scene_terrain.bas`, `scene_terrain_select.bas`,
`scene_terrain_morph.bas`, `scene_terrain_source.bas`, `scene_terrain_profile.bas`,
`scene_terrain_http.bas`, `scene_terrain_drape.bas`, `scene_terrain_image.bas`,
`scene_terrain_reanchor.bas`, `scene_terrain_shadow.bas`, `scene_terrain_water.bas`,
`scene_terrain_detail.bas`, `scene_terrain_baketile.bas`, `scene_terrain_geoid.bas`,
`scene_terrain_vector.bas`. Sample: `shared/samples/3d/terrain_field.bas` (campo, selezione, morph,
lettori, HTTP locale) e `shared/samples/3d/TerrainWalk.bas` (cinque posizioni da ovest a est sul
DEM, con l'occhio alla quota del punto da `SCENE.TERRAINZENU`). Le golden del terreno sono in
`shared/minitests/3d/golden/`
(`terrain_tile`, `terrain_skirt0`, `terrain_morph`) e le verifica `tools/sh/check_3d_oracle.sh`;
il banco dei tempi è `tools/sh/bench_3d.sh --terrain N` (con `--shadow` per
l'ombra del rilievo).

---

## 5. Errori e diagnosi

I comandi **non hanno valore di ritorno** leggibile (§1), ma un comando **rifiutato è un errore
BASIC di runtime** (codice `5`), catturabile con `ON ERROR`/`TRY`: non è più un no-op silenzioso.
Il messaggio è quello canonico della facciata C e il gate
`tools/sh/check_scene_negatives.sh` verifica che sia **identico** su C99Native, IL, PCode e VM/C,
con lo **stesso exit code** (`6` a runtime; `2` per arità sbagliata, che è un errore di
compilazione).

**Arità esatta.** Ogni verbo accetta solo le forme dichiarate: `OBJECT` 1, 2, 3 o 5 argomenti,
`VERTEX` 5, 6, 8 o 9, `BOX` 6 o 7, `TEXTURE` 1 o 2, `LAMP` 6 o 10, `CAMERA` 5 o 6, i verbi
per-thing il loro numero fisso, gli altri un numero fisso. Le forme intermedie (`OBJECT` a 4, `BOX` a 5, `VERTEX` a
7, `LAMP` a 7-9) e gli argomenti in più sono un errore di compilazione con il testo della forma,
non un comando a metà.

**Valori rifiutati** (NaN/Inf compresi: un non-finito non entra nel kernel):

| Verbo | Regola | Messaggio |
|---|---|---|
| `VIEW` | `w`,`h` 1..8192; `x`,`y` 0..8192 (forma a 5); `fov` 1..179 e finito | `SCENE VIEW: …` |
| `TEXTURE` | celle 1..64; PNG leggibile, max 4096 per lato | `SCENE TEXTURE: …` |
| `TEXTURE` (slot) | slot `1…8`; sorgente come sopra | `SCENE TEXTURE: slot tra 1 e 8` |
| `VERTEX`/`BOX`/`OBJPOS`/`CAMERA` | coordinate e roll finiti; serve un oggetto corrente | `SCENE …: coordinate non finite` / `… serve un oggetto corrente` |
| `VERTEX`/`BOX` (id esplicito) | `o` in `1…nobj` | `SCENE VERTEX: oggetto inesistente (1..nobj)` |
| `OBJECT o` | `o` in `1…nobj` | `SCENE OBJECT: oggetto inesistente (1..nobj)` |
| `THING POS/MOVE/TEX/OFF/LIGHT/TRANS` | thing dichiarato, slot texture `0…8`, valori finiti | `SCENE THING: thing non dichiarato (SCENE THING n, x, y, z, w, h prima)` |
| `QUAD` | indici dentro i vertici dell'oggetto | `SCENE QUAD: indice di vertice fuori range` |
| `CAMERA` | `pitch` tra −89 e 89; `roll` finito | `SCENE CAMERA: pitch tra -89 e 89 gradi` / `SCENE CAMERA: coordinate non finite` |
| `LIGHT` | direzione non nulla e finita | `SCENE LIGHT: direzione nulla` / `… non finita` |
| `SHADOWS` | modo `0..2` | `SCENE SHADOWS: modo 0..2 (0 spento, 1 dura, 2 PCF)` |
| `FX` | modo `0..3` | `SCENE FX: modo 0..3 (0 spento, 1 vignette, 2 FXAA, 3 entrambi)` |
| `PARTICLE` | slot `0..63`; posizione, lato e colore finiti; lato > 0 | `SCENE PARTICLE: lo slot deve essere tra 0 e 63` / `… posizione non finita` / `… dimensione positiva e finita` / `… colore non finito` |
| `LAMP` | slot 0..7; raggio ≥ 0 e finito | `SCENE LAMP: lo slot deve essere tra 0 e 7` |
| `LAMP` (spot) | direzione non nulla; angolo 0..90 | `SCENE LAMP SPOT: …` |
| `FOG`/`FAR` | distanza ≥ 0 e finita | `SCENE FOG: distanza non negativa e finita` |
| `SKY` | texture impostata; `repeat`/`shift` finiti | `SCENE SKY: nessuna texture (SCENE TEXTURE prima di SKY)` |
| `THING` | slot 0..255; `w`,`h` > 0 e finiti | `SCENE THING: indice tra 0 e 255` |
| `RENDER`/`SAVE`/`PRESENT` | target creato da `VIEW`/`RENDER` | `SCENE RENDER: nessun target (SCENE VIEW prima)` |
| `OBJECT` | massimo 256 oggetti per scena | `SCENE OBJECT: massimo 256 oggetti per scena` |
| `SOUND` | slot `1..16`; `freq` 1..20000 Hz; `dur` 0..30 s (escluso 0); posizione finita; `dist` ≥ 0; `vol` 0..100 | `SCENE SOUND: …` |
| `HARDWARE` | GPU/OpenGL caricabile a runtime (`SCENE.HWAVAIL() = 1`) | `SCENE HARDWARE: renderer hardware non disponibile` |

I colori di `OBJECT` e i livelli di `LIGHT`/`LAMP` restano **clampati** 0..255 (comportamento
documentato, non un errore).

Sintomi che restano **diagnostica di scena** (nessun errore, si leggono dallo stato):

| Sintomo | Causa probabile |
|---|---|
| `DRAWN() = 0` e `TRIS() > 0` | camera fuori scena, `yaw` sbagliato, oppure `VIEW` mai chiamato |
| `DRAWN() = TRIS()` | vertici in ordine **orario** (fronti tutte verso la camera) o scena dentro il frustum |
| un oggetto non compare | `OBJPOS` chiamato **prima** di `OBJECT`, oppure oggetto aperto e mai riempito |
| il frame è tutto del colore di fondo | `RESET` dopo aver dichiarato la geometria |
| `PIXEL()` sempre `−1` | coordinate fuori dal target |
| un oggetto resta nero | luce base `0` e nessuna lampada, oppure `FOG` più corto della distanza |
| una lampada non si vede | `raggio 0`, `quantità 0`, oppure oggetto già a luce `255` |

`IMPORT SCENE` dimenticata: il programma non compila (`namespace non importato: SCENE`).

---

## 6. Programma completo

```basic
IMPORT SCENE

SUB Main()
  ' Target e inquadratura: 320x150, campo visivo verticale di 60 gradi.
  SCENE RESET
  SCENE VIEW 320, 150, 60
  SCENE TEXTURE 8

  ' Piano d'appoggio 40x40, antiorario visto da sopra (+y).
  SCENE OBJECT 90, 150, 220
  SCENE VERTEX -20, 0, -20, 0, 0
  SCENE VERTEX -20, 0,  20, 0, 8
  SCENE VERTEX  20, 0,  20, 8, 8
  SCENE VERTEX  20, 0, -20, 8, 0
  SCENE QUAD 0, 1, 2, 3

  ' Un cubo 2x2x2 appoggiato sul piano.
  SCENE OBJECT 220, 90, 60
  SCENE BOX -1, 0, -1, 1, 2, 1
  SCENE OBJPOS 0, 0, 0, 0

  ' Camera in alto a destra, che guarda verso l'origine.
  SCENE CAMERA 14, 9, 18, 220, -12
  SCENE RENDER

  PRINT "vertici:  "; SCENE.VERTS()
  PRINT "triangoli:"; SCENE.TRIS()
  PRINT "disegnati:"; SCENE.DRAWN()
  PRINT "scartati: "; SCENE.CULLED()
  PRINT "pixel:    "; SCENE.PIXELS()
  PRINT "hash:     "; SCENE.HASH()

  IF SCENE.DRAWN() <= 0 THEN
    PRINT "la camera non vede la scena: controlla CAMERA (yaw/pitch)"
  END IF
END SUB
```

Output misurato su questa macchina (identico sulle quattro gambe, a meno dello spazio finale che
il `PRINT` aggiunge e dell'hash, che è a 32 bit ma stabile per lo stesso frame):

```
vertici:   28
triangoli: 14
disegnati: 11
scartati:  6
pixel:     20767
hash:      2805902046
```

`DRAWN()` + `CULLED()` = 17 > `TRIS()` = 14: i due contatori **non** sono una partizione della
geometria. Un triangolo tagliato dal frustum viene scomposto e contato in `CULLED` (il pezzo
dietro la camera o oltre il bordo) **e** in `DRAWN` (il pezzo che resta); `TRIS()` resta la
geometria dichiarata. Per questo i contatori si leggono insieme, mai come somma.

### Polimorfismo della superficie 3D

Tre forme polimorfiche, tutte decise dal **tipo dell'argomento** o dal **contesto**, mai da un
verbo diverso:

| verbo | forme | come si distingue |
|---|---|---|
| `SCENE TEXTURE` | scacchiera procedurale / immagine PNG | numero → scacchiera, stringa → file |
| `SCENE LOAD` | documento `gmb-3d` `kind:"mesh"`, OBJ o GLB | il **contenuto** del file: `WORLD` rifiuta `kind:"mesh"`, `SCENE` rifiuta `kind:"sectors"` |
| `SCENE PRESENT` | pagina 2D corrente (canvas o `SCREEN`) | il **contesto** di disegno del task: il 3D non sceglie la destinazione, la eredita |
| `SCENE OBJPOS` | oggetto corrente / oggetto `o` | l'**arità**: 4 argomenti = corrente, 5 = `o` per primo (mai il lessema) |
| `SCENE TEXTURE` | texture corrente / texture dello slot `n` | l'**arità**: 1 argomento = corrente, 2 = `n` per primo |
| `SCENE VERTEX` / `SCENE BOX` | oggetto corrente / oggetto `o` | l'**arità**: `VERTEX` 5 o 8 = corrente, 6 o 9 = `o`; `BOX` 6 = corrente, 7 = `o` |
| `SCENE OBJECT` | apre un oggetto con la tinta / rende corrente / rende corrente coi flag | l'**arità**: 3 o 5 = tinta, 1 = `o`, 2 = `o` + flag |
| `SCENE THING POS\|MOVE\|TEX\|OFF\|LIGHT\|TRANS` | sei verbi su una parola chiave `THING` | la **seconda parola** del verbo, riconosciuta solo se non è seguita da una virgola |

Le **letture** non sono mai polimorfiche: `SCENE.PIXEL`, `SCENE.PICK`, `SCENE.STATS` e le quote
tornano un numero con la stessa sentinella su tutte le gambe. Il renderer **software** resta
**headless e deterministico**: nessun comando 3D dipende da driver, finestra o GPU, e l'unico
confine con il 2D è `PRESENT` (più l'ingresso dei file: `TEXTURE`, `LOAD`, risolti rispetto alla
cartella del programma). Il renderer **hardware** è opt-in con `SCENE HARDWARE` (o auto con
video reale) e la sua disponibilità si legge da `SCENE.HWAVAIL()`.

---

## 7. Che cosa non c'è ancora

La superficie `SCENE` copre oggi tutti i verbi e le letture elencati in §1 (P3 + P4 + la
superficie interattiva di P5 + l'audio posizionale di P6 + SCENE v2, cioè indirizzamento per
oggetto, forme a id esplicito, banco texture, verbi per-thing e letture `SCENE.OBJ*` + il terreno
georeferenziato di P10, capitolo 4, e il renderer hardware di PH con `SCENE SOFTWARE`/`HARDWARE`).
Mancano, e arriveranno con le fasi successive del piano:

* `WORLD`;
* la forma `OBJECT o, flags, luce` (sarebbe indistinguibile dalla tinta a tre argomenti: per la
  luce c'è `OBJLIGHT`);
* il present **a video** e il tetto dei frame: `SCENE PRESENT` porta il target nella pagina 2D
  (canvas o `SCREEN`), e la finestra la mostra il pump SDL al tick successivo; il controllo del
  frame rate resta fuori dal dominio;
* nel **renderer hardware**: `PICK`, il contatore `pixels` di `STATS`/`PIXELS`, la normal map del
  terreno, l'overlay `DEBUG` wireframe/normali e `AA` restano software o non si applicano (vedi
  `SCENE SOFTWARE` · `SCENE HARDWARE`).

MiniTest che bloccano i numeri: `shared/minitests/3d/scene_mesh.bas`,
`scene_texture_file.bas`, `scene_light.bas`, `scene_material_flags.bas`, `scene_present.bas` per
la P3, `scene_lamp_point_spot.bas`, `scene_fog.bas`, `scene_far.bas`, `scene_sky.bas`,
`scene_colormap.bas`, `scene_thing.bas` per la P4, e `scene_move.bas` (corpo, `MOVE`/`TURN`/
`LIFT`, `HIT`, letture camera), `scene_zones.bas` (zone, tag, `FLOORAT`/`CEILAT`, passabile) e
`scene_rays.bas` (raggi, flag 8 contro flag 4, linea di vista), `scene_stats.bas` (`SCENE.STATS`,
`renders`/`renders_max`, `RESET`) e `scene_walk.bas` (controllore di input: mask, mouse-look,
salto, accovacciato) per la superficie interattiva, `scene_obj_addr.bas` (`CLEAR`, `FACE`,
`OBJPOS o`, `OBJSHOW`, `OBJLIGHT`), `scene_thing_opts.bas` (`TEXTURE n, …`, i sei verbi per-thing,
slot e id inesistenti in `TRY`) e `scene_obj_reads.bas` (forme a id esplicito e letture `OBJ*`,
sentinelle comprese) per SCENE v2 e `scene_renderer.bas` per PH — tutti con gli stessi valori su C99Native, IL, PCode e VM/C.
Sample: `shared/samples/3d/MeshBasics.bas`, `TextureFile.bas`, `LightFaces.bas`, `MaterialFlags.bas`,
`PresentLoop.bas`, `Walk.bas`, `SceneObjects.bas`, `SceneThings.bas`, `RendererBackend.bas`.

### Ciclo di gioco: pad, mouse-look, salto, accovacciato

Il motore non ha un "controller": ha i verbi del corpo (`PLAYER`, `MOVE`, `TURN`, `LIFT`), le
quote (`FLOORAT`) e i lettori di input del linguaggio — `JOY.MASK(0)` (**1** su, **2** giù,
**4** sinistra, **8** destra, **16** fuoco, **32** secondo tasto) e `MOUSE.X/Y` con
`MOUSE.PRESENT()`. Il primo passo di un gioco sta in poche righe, dentro il task GPM che
disegna il frame:

```
SCENE PLAYER 14, 56, 46, 24           ' raggio, altezza, occhio, step
m = JOY.MASK(0)
fwd = (m MOD 2) - ((m \ 2) MOD 2)     ' su − giù: le opposte si annullano
side = ((m \ 8) MOD 2) - ((m \ 4) MOD 2)
dx = MOUSE.X - lastx                  ' mouse-look: il DELTA, non la posizione
dy = MOUSE.Y - lasty
lastx = MOUSE.X
lasty = MOUSE.Y
pitch = SCENE.PITCH() - dy * 2        ' 2 gradi per pixel
IF pitch > 88 THEN pitch = 88         ' TURN rifiuta ±89: il clamp è qui
IF pitch < -88 THEN pitch = -88
SCENE TURN dx * 2, pitch - SCENE.PITCH()
SCENE MOVE fwd, side
```

Il **salto** non è un comando: è una velocità verticale che il gioco integra e che atterra sulla
quota chiesta a `FLOORAT` (i piedi sono `SCENE.Y() - SCENE.EYE()`):

```
IF fuoco = 1 AND grounded = 1 THEN
  vy = 10
  grounded = 0
END IF
IF grounded = 0 THEN
  vy = vy - 2                         ' gravità per frame
  SCENE LIFT vy
  feet = SCENE.Y() - SCENE.EYE()
  fl = SCENE.FLOORAT(SCENE.X(), feet, SCENE.Z())
  IF fl > -1000000 THEN
    IF feet <= fl THEN
      SCENE LIFT fl - feet
      vy = 0
      grounded = 1
    END IF
  END IF
END IF
```

L'**accovacciato** è `SCENE PLAYER` con l'occhio più basso (`PLAYER 14, 56, 20, 24`): `PLAYER`
conserva i piedi, quindi la testa scende e il corpo non sprofonda. La collisione non cambia — è
una scelta di telecamera, dichiarata in specifica (`M-INPUT-CROUCH`).

**Il passo va sospeso in aria.** `MOVE` riappoggia il corpo alla superficie calpestabile entro lo
`step`: è ciò che fa scendere le scale senza fisica, ma da in aria riporta giù, e un salto che
continua a chiamare `MOVE` non si stacca mai. Il salto si fa con `LIFT`, il passo si dà solo a
piedi a terra:

```
IF grounded = 1 THEN
  SCENE MOVE fwd, side
END IF
```

Senza device i lettori valgono `0` e non aprono niente, quindi lo stesso codice gira in CI. Il
sample `shared/samples/3d/Walk.bas` tiene il controllore identico e cambia una sola cosa: `LIVE` a `1`
legge pad e mouse veri, a `0` segue un copione deterministico. Il MiniTest
`shared/minitests/3d/scene_walk.bas` blinda la matematica (mask → vettore, clamp del pitch,
salto e atterraggio, accovacciato) sulle quattro gambe.

**Un dettaglio che fa perdere un pomeriggio**: l'AABB di un oggetto è l'**unione** dei suoi `BOX`.
Due pareti lontane nello stesso `SCENE OBJECT` fanno una scatola che contiene il giocatore, e la
collisione lo espelle lontano. Una parete, un oggetto.
