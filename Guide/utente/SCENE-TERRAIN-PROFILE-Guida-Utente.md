# `SCENE TERRAIN PROFILE` / `HEIGHTFIELD` e `SCENE.TERRAINZENU` — guida utente

Il terreno georeferenziato di `SCENE` è una **piramide di tile**: ogni livello dimezza il lato
della cella e quadruplica il numero di tile, e ogni tile ha un *extent* in gradi. Due cose
dipendono da come è fatta quella piramide:

* **dove cadono i confini dei tile** (l'extent di un tile) e quindi quali tile coprono il tuo
  campo;
* **quanto in fondo la selezione automatica può scendere** (che cella minima può chiedere).

`SCENE TERRAIN PROFILE` sceglie la griglia della piramide e il tetto della discesa;
`SCENE TERRAIN HEIGHTFIELD` riempie un campo intero in un colpo (invece di un `NODE` per nodo); la
funzione `SCENE.TERRAINZENU` legge la quota nel punto della scena, cioè la via di ritorno dalla
geometria alla geografia.

Sono disponibili su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C) con gli stessi
parametri e gli stessi risultati: stato e calcoli vivono nel runtime C e le gambe gestite
chiamano la stessa facciata. Serve `IMPORT SCENE`.

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `SCENE TERRAIN PROFILE mode [, maxlod]` | griglia della piramide (`0` geodetico, `1` Mercatore) e tetto della discesa |
| Comando | `SCENE TERRAIN HEIGHTFIELD n, z()` | campo `n×n` in un colpo dal vettore delle quote |
| Funzione | `SCENE.TERRAINZENU(e, n)` | quota del campo nel punto **ENU** della scena (est, nord in metri) |

I comandi non hanno valore di ritorno (§1 di `AGENTS.md`: il comando scrive, la funzione legge) e
un argomento rifiutato è un **errore BASIC catturabile** con `TRY`/`ON ERROR`, non un no-op.

`HEIGHTFIELD` richiede un campo **già esistente**: l'extent (le quattro coordinate) lo dichiara
`SCENE TERRAIN GRID`, che non si può dedurre dalle sole quote. In pratica:

```basic
SCENE TERRAIN GRID 2, LON0, LAT0, LON0 + 0.02, LAT0 + 0.02   ' solo l'extent
SCENE TERRAIN HEIGHTFIELD 2, q()                              ' ...e qui le quote
```

Il vettore si passa con la forma `q()` (o `q`), come per gli altri comandi che vogliono un
vettore. Deve essere `DOUBLE` e avere **almeno `n*n`** elementi: se ne ha di più si usano i primi
`n*n`.

---

## 2. Parametri

| Parametro | Valori | Default | Significato |
|---|---|---|---|
| `mode` | `0`, `1` | `0` | `0` = geodetico globale WGS84 (Plate Carrée), `1` = Web Mercatore |
| `maxlod` | `0…22` | `18` | livello massimo della discesa: nessun tile più fine di `2^maxlod` celle per lato |
| `n` | `2…4096` | — | nodi per lato del campo (`n` colonne, `n` righe) |
| `z()` | vettore `DOUBLE` | — | almeno `n*n` quote finite, in metri |
| `e`, `n` | metri | — | coordinate ENU rispetto all'ancora (`SCENE TERRAIN ORIGIN`) |

`PROFILE` senza `maxlod` usa `18`; il comando **cambia entrambi** i valori, quindi
`SCENE TERRAIN PROFILE 0` riporta il tetto a 18 anche se prima era 5.

---

## 3. Semantica

### 3.1 Il profilo è la griglia, non il campo

Il profilo descrive **come è fatta la piramide**:

* `mode 0` — il mondo è un rettangolo di 360° × 180°: il tile `(lod, x, y)` ha lati
  `360/2^lod` × `180/2^lod` in gradi. È la griglia dei tile "quadrati in gradi" (XYZ/TMS
  classici) e il default.
* `mode 1` — il mondo è il quadrato di **Web Mercatore**: longitudine ±180°, latitudine
  ±85,05112877980659, un solo lato per entrambi gli assi. Gli extent dei tile sono quindi
  quadrati anche in gradi di Mercatore.

L'extent di un tile non si ricalcola a mano: la funzione è la stessa di `GEO.TILEGETEXTENT`
(`geo_tile_get_extent`), compilata nella dylib del motore 3D — **una sola formula** in tutto il
monorepo.

> Nota dichiarata: per Mercatore la libreria interpola la **latitudine linearmente** sull'extent
> ±85,0511… invece di applicare la vera inversa della proiezione. È il comportamento di
> `GEO.TILEGETEXTENT`, e il motore 3D non ne inventa un secondo.

Il campo (la geografia) **non** dipende dal profilo: le stesse quote, lo stesso extent in gradi.
Quello che cambia è quali tile le coprono, e quindi i residenti.

### 3.2 `maxlod`: il tetto della discesa

`maxlod` è il livello più fine che la selezione automatica (`SCENE TERRAIN UPDATE`, `SSE`,
`RESIDENT`) può chiedere. Serve a fermare la discesa dove i dati non ci sono: una sorgente che
arriva a `z=14` non ha senso spinta a `lod 18` (si pagherebbero tile vuoti).

Il tetto vale anche per la **radice**: con un campo di 0,02° e `maxlod 5` la cella radice è
`360/2^5 = 11,25°`, che contiene il campo intero — quindi **un** tile, e il LOD del centro è
esattamente 5. Senza tetto (`18`) la stessa scena scende al livello che copre il campo (nel
MiniTest: 15).

Il valore si legge anche come "quanto fine può essere il tile più fine", non come "quanti tile":
il numero dei residenti lo decide `RESIDENT`.

### 3.3 `HEIGHTFIELD`: il campo in un colpo

`SCENE TERRAIN HEIGHTFIELD n, z()` scrive tutte le quote in una chiamata sola:

* **ordine** — riga `j` dal **sud** (latitudine crescente), colonna `i` da **ovest**
  (longitudine crescente), indice piatto `j*n + i`. È la stessa convenzione di
  `GEO.TERRAIN`/`gmbgeo_terrain.h`, quindi un DEM letto dal BASIC non va trasposto;
* **extent** — quello del campo esistente: `HEIGHTFIELD` non sposta il dominio, lo riempie.
  Per cambiare dominio si richiama `GRID`;
* **effect** — il campo vecchio viene sostituito, `zmin`/`zmax` ricalcolati, la coda
  ricopiabile invalidata (`snap_stale`) e i tile si ricostruiscono al primo
  `UPDATE`/`RENDER`. **Ancora e tile pinnati restano**: il dominio non è cambiato;
* **rifiuti** — nessun campo (manca `GRID`), `n` fuori 2…4096, vettore corto, quota non
  finita: errore catturabile, e in caso di errore **il campo di prima resta intatto** (le
  quote si validano tutte prima di costruire).

Rispetto a `GRID` + `n*n` chiamate a `NODE`, `HEIGHTFIELD` è la via per i terreni piccoli e per i
test: una chiamata, un vettore, nessun loop nel BASIC. `NODE` resta la via puntuale (una quota
che cambia mentre il terreno è già costruito).

### 3.4 `SCENE.TERRAINZENU(e, n)`: dalla scena alla geografia

Il frame della scena è **ENU** sull'ancora: `x` est, `y` nord, `z` su. I vertici del terreno sono
posizionati con la proiezione ENU → ECEF → geodetico; `TERRAINZENU` fa il cammino **inverso**:

```
(e, n, 0) → ECEF (geo_enu_to_ecef) → geodetico (geo_ecef_to_geodetic) → quota bilineare
```

È l'inversa esatta, non un'approssimazione lineare in gradi: a 45° di latitudine un metro di
`x` non è un metro di longitudine, e la conversione lo sa.

Poiché il punto è preso sulla quota **0** del piano tangente, la latitudine/longitudine ottenute
sono quelle della proiezione sul terreno: la quota letta è quella del campo in quel punto.

Ritorna **0** (la stessa sentinella di `TERRAINZ`) quando manca l'ancora, manca il campo o il
punto cade fuori dall'extent. `SCENE.TERRAINZENU(0, 0)` è quindi la quota **all'ancora**: se
l'ancora è il centro del campo, è la quota di quel punto.

### 3.5 Che cosa costa cambiare un valore

| Comando | Effetto immediato |
|---|---|
| `PROFILE` | residenti, pinnati e coda ricopiabile a zero (gli extent sono altri); il **campo resta**; la geometria dei tile esce dalla scena |
| `HEIGHTFIELD` | campo sostituito, `snap_stale`, tile ricostruiti al prossimo `UPDATE`; ancora e pinnati restano |
| `TERRAINZENU` | nessuno: è una lettura |

Dopo un `PROFILE` serve un `UPDATE` (o un `RENDER`) prima di leggere i residenti: subito dopo il
comando `SCENE.TERRAINTILES()` è `0` e `SCENE.TERRAINLOD` è `-1`.

### 3.6 Default e `SCENE RESET`

| Evento | Effetto sul profilo | Effetto sul campo |
|---|---|---|
| avvio del processo | geodetico, `maxlod 18` | nessun campo |
| `SCENE RESET` | torna a geodetico / 18 | **resta** (è stato geografico) |
| `SCENE TERRAIN RESET` | torna a geodetico / 18 | liberato |

Il campo che sopravvive a `SCENE RESET` è voluto: la geografia di una scena non è la scena. Ma
vuol dire che un programma che vuole partire da zero **deve** chiamare `SCENE TERRAIN RESET`, non
solo `SCENE RESET` — altrimenti il risultato dipende da chi è girato prima nello stesso processo
(le gambe gestite ne eseguono uno dopo l'altro). È il difetto che il MiniTest ha trovato: senza
`TERRAIN RESET` il primo `HEIGHTFIELD` senza `GRID` non falliva su IL/PCode, perché un campo di
un test precedente era ancora lì.

---

## 4. Errori

Tutti catturabili con `TRY`/`ON ERROR`; la scena resta quella di prima.

| Situazione | Messaggio |
|---|---|
| `mode` diverso da 0/1 | `SCENE TERRAIN PROFILE: mode 0 geodetico | 1 Mercatore` |
| `maxlod` fuori 0…22 | `SCENE TERRAIN PROFILE: maxlod tra 0 e 22` |
| `HEIGHTFIELD` senza campo | `SCENE TERRAIN HEIGHTFIELD: serve un campo (SCENE TERRAIN GRID dichiara l'extent prima)` |
| `n` fuori 2…4096 | `SCENE TERRAIN HEIGHTFIELD: n tra 2 e 4096 nodi per lato` |
| vettore corto o assente | `SCENE TERRAIN HEIGHTFIELD: il vettore deve avere almeno n*n quote` |
| quota `NaN`/`Inf` | `SCENE TERRAIN HEIGHTFIELD: quota non finita` |

`TERRAINZENU` non è un comando: non fallisce, ritorna `0` come `TERRAINZ`.

---

## 5. Programma completo

Un 2×2 di quote 0/10/20/30 su 0,02° × 0,02° a cavallo dell'equatore: la media al centro è 15 m,
e la si ritrova per le due vie (geografica e ENU).

```basic
IMPORT SCENE

CONST LON0 = 0
CONST LAT0 = 0
CONST DLON = 0.02
CONST DLAT = 0.02
CONST CLON = 0.01
CONST CLAT = 0.01

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM h(4) AS DOUBLE

  SCENE RESET
  SCENE TERRAIN RESET            ' il campo sopravvive a SCENE RESET: qui lo si vuole libero
  SCENE VIEW 96, 64, 60, 8000

  FOR j = 0 TO 1                 ' riga j dal SUD
    FOR i = 0 TO 1               ' colonna i da OVEST
      h(j * 2 + i) = 10 * (j * 2 + i)
    NEXT i
  NEXT j

  SCENE TERRAIN GRID 2, LON0, LAT0, LON0 + DLON, LAT0 + DLAT   ' l'extent
  SCENE TERRAIN HEIGHTFIELD 2, h()                             ' ...e le quote
  SCENE TERRAIN PROFILE 0, 18    ' geodetico, tetto della discesa 18 (il default)
  SCENE TERRAIN ORIGIN CLON, CLAT, 0

  PRINT "z="; SCENE.TERRAINZ(CLON, CLAT)         ' 15: media dei quattro nodi
  PRINT "zen="; SCENE.TERRAINZENU(0, 0)          ' 15: il punto ENU (0,0) è l'ancora
  PRINT "est="; SCENE.TERRAINZENU(1000, 0)       ' sale (0→10 verso est)
  PRINT "fuori="; SCENE.TERRAINZENU(50000, 0)    ' 0: fuori dall'extent

  ' Il tetto della discesa: la radice è una cella 11,25°, il campo ci sta dentro.
  SCENE TERRAIN PROFILE 0, 5
  SCENE CAMERA 0, 2000, 0, 0, -80
  SCENE TERRAIN SSE 8
  SCENE TERRAIN UPDATE
  PRINT "tile="; SCENE.TERRAINTILES()            ' 1
  PRINT "lod="; SCENE.TERRAINLOD(CLON, CLAT)     ' 5

  ' Mercatore: residenti azzerati, campo intatto, il primo UPDATE li rifà.
  SCENE TERRAIN PROFILE 1, 18
  PRINT "dopo="; SCENE.TERRAINTILES()            ' 0
  PRINT "campo="; SCENE.TERRAINZ(CLON, CLAT)     ' 15
  SCENE TERRAIN UPDATE
  PRINT "merc="; SCENE.TERRAINTILES()
END SUB
```

Esecuzione (`C99Native`):

```
z= 15
zen= 15
est= 19.4915763280098
fuori= 0
tile= 1
lod= 5
dopo= 0
campo= 15
merc= 8
```

---

## 6. Verifiche

* **MiniTest** `shared/minitests/3d/scene_terrain_profile.bas` — i numeri del programma qui sopra
  più i rifiuti: `bad= 2` (senza `GRID`), `z= 15`, `zen= 15`, `up= down= north= 1`, `out= 0`,
  `t5= 1`, `l5= 5`, `l18= 15`, `merc= 0`, `zm= 15`, `tm= 8`, `lm= 15`, `bad= 4|6|8|10` (mode,
  maxlod, `n`, vettore corto). Eseguito su **quattro gambe** (`test_minitests_parity.sh`) e con
  **due compilatori** `cc` e `zcc` (`test_minitests_c99native --cc`).
* **Sample** `shared/samples/3d/terrain_field.bas`, sezione "resti di P10": `hf= 15 / 15`,
  `prof= 0 / 15`, `merc= 8 / 15`, `badhf= 2`, con `parity4` (`il`, `pcode`, `vmc`, `c99n`).
* **Gate**: `check_enum_ids` (`SCENE_TERRAIN_PROFILE|HEIGHTFIELD = 595..596`), `no_stub`,
  `check_file_size`, `check_ffi_surface`.

---

## 7. Note

* Il profilo **non** tocca `TERRAINZ`/`TERRAINMORPHZ`: sono letture di geografia, in gradi,
  indipendenti dalla proiezione della piramide.
* `TERRAINZENU` presume il piano tangente all'ancora: a decine di chilometri dall'ancora
  l'approssimazione del piano si vede (la quota è comunque quella del campo nel punto
  proiettato). Per letture lontane conviene spostare l'ancora.
* Con `mode 1` il `lod` di un punto è il livello della piramide **Mercatore**, quindi non
  coincide con il `z` di una sorgente XYZ: il `z` della sorgente è la chiave di `SOURCE`, il
  `lod` della selezione è un indice della piramide scelta.
* `maxlod` non è il `RESIDENT`: il primo limita il livello, il secondo quanti tile stanno in
  memoria.
