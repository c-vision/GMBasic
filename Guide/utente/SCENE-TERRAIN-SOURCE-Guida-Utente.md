# `SCENE TERRAIN SOURCE` / `ENCODING` / `CACHE` / `OFFLINE` — guida utente

Il terreno di `SCENE` può prendere le quote da un **campo dichiarato in memoria**
(`SCENE TERRAIN GRID` + `NODE`) oppure da un **DEM su disco**: un archivio MBTiles, una cartella
in schema TMS o una cartella/template XYZ. Questi quattro comandi dicono *dove* sta il dato, *come*
si legge il pixel, *dove* si conserva ciò che si è letto e *se* la sorgente si può interrogare.

Sono disponibili su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C) con gli stessi
parametri e gli stessi risultati: lo stato e i lettori vivono nel runtime C (`gmb_runtime_c`) e le
gambe gestite chiamano la stessa facciata. Servono `IMPORT SCENE` e un'ancora
(`SCENE TERRAIN ORIGIN`) più almeno un tile: `SCENE TERRAIN TILE lod, x, y` oppure la selezione
automatica, che in modalità sorgente resta **vuota** (senza `GRID` non c'è un dominio su cui
discendere: contano i tile pinnati).

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `SCENE TERRAIN SOURCE kind$, path$` | sceglie la sorgente: `mbtiles` \| `tms` \| `xyz` |
| Comando | `SCENE TERRAIN ENCODING k [, scale]` | come il pixel diventa metri (default `2`) |
| Comando | `SCENE TERRAIN CACHE dir$ [, MB]` | cartella e tetto della cache su disco (default 256 MB) |
| Comando | `SCENE TERRAIN OFFLINE on\|off` | solo cache: la sorgente non viene mai interrogata |
| Lettura | `SCENE.STATS("terrain_hit"\|"terrain_miss"\|"terrain_bytes")` | contatori della cache |

I comandi non hanno valore di ritorno (§1 di `AGENTS.md`: il comando scrive, la funzione legge) e
un argomento rifiutato è un **errore BASIC catturabile** con `TRY`/`ON ERROR`, non un no-op.

I quattro comandi cambiano lo stato della scena: **invalidano la coda ricopiabile del terreno**
(`snap_stale`) e il tile viene ricostruito al successivo `SCENE TERRAIN UPDATE` (o `SCENE RENDER`).
Senza quell'invalidazione la ricostruzione ricopierebbe i vertici vecchi e il terreno mostrerebbe
la quota di prima: è il difetto corretto scrivendo il MiniTest.

---

## 2. Parametri

### 2.1 `SOURCE kind$, path$`

| `kind$` | `path$` | `y` |
|---|---|---|
| `xyz` | cartella oppure template | **dall'alto** (schema XYZ/Google) |
| `tms` | cartella oppure template | **dal basso** (schema TMS/OSGeo) |
| `mbtiles` | un **file** SQLite | riga `tile_row = 2^z − 1 − y` (cioè TMS) |

`kind$` non distingue maiuscole e minuscole. Una cartella diventa il template
`<cartella>/{z}/{x}/{y}.{ext}`; un percorso con `{` è già un template. Segnaposto:

| Segnaposto | Valore |
|---|---|
| `{z}` | livello di zoom (lod) del tile |
| `{x}` | colonna |
| `{y}` | riga nello schema del `kind$` |
| `{flipY}` | `2^z − 1 − y` (per mescolare i due schemi nello stesso template) |
| `{ext}` | estensione: `png` di default, quella del percorso, oppure `metadata('format')` per MBTiles |

`path$` deve stare sotto i 1024 caratteri e non può essere vuoto. Per MBTiles il percorso è il
**file**, non la cartella; il formato dei blob lo dichiara l'archivio (`SELECT value FROM metadata
WHERE name='format'`, `png` se manca), non il nome del file.

### 2.2 `ENCODING k [, scale]`

| `k` | Formula (metri) | Uso |
|---|---|---|
| `0` | `r · scale` | heightmap in scala di grigi (usa il canale rosso, cioè il grigio) |
| `1` | `r·256 + g + b/256 − 32768` | **terrarium** (Mapzen/AWS Terrain Tiles) |
| `2` | `(r·65536 + g·256 + b)·0.1 − 10000` | **terrain-rgb** (Mapbox), default |

`scale` vale **solo** per `k = 0` (default `1`); un valore non positivo o oltre `1e6` viene
riportato a `1`. `k` fuori da `0…2` è un errore catturabile.

La quota del nodo è il **bilineare sul pixel** (riga 0 dell'immagine = **nord**, mentre la griglia
33×33 ha `j = 0` a sud): il ricampionamento da 256² a 33² non è un'anteprima, è la stessa lettura
che risponde a «quanto è alto qui».

### 2.3 `CACHE dir$ [, MB]`

| Argomento | Significato |
|---|---|
| `dir$` | cartella della cache (creata se manca, fino a 1024 caratteri) |
| `MB` | tetto in megabyte, `0…4096`; omesso o negativo = **invariato** (256 al primo uso) |

`MB 0` **spegne la cache e la svuota**: è il modo deterministico con cui un test (o un sample)
riparte da zero. La cartella può essere relativa alla cartella di lavoro del programma.

### 2.4 `OFFLINE on|off`

`on` (o un valore diverso da 0) vieta di interrogare la sorgente: si legge **solo** la cache.
`off` riapre le letture. Un `OFFLINE on` su una cache vuota non è un errore: i tile sono vuoti
(quota 0, il terreno buca) e la lettura mancata è contata a parte (`notfound`), **non** come
`terrain_miss`.

---

## 3. Semantica

### 3.1 Ordine di lettura di un tile

1. **Cache positiva**: `<dir>/<hash>/g0/<lod>/<x>/<y>.<ext>` con sidecar `.k` coerente
   (lunghezza, CRC32, encoding) → si decodifica, `terrain_hit` +1.
2. **Cache negativa**: `<…>/<y>.none` con istante entro il TTL (24 h) → tile vuoto, `notfound` +1.
3. **`OFFLINE on`** → tile vuoto, `notfound` +1.
4. **Sorgente** → `terrain_miss` +1; assente → `.none` (solo con cache accesa) e griglia a 0;
   presente → si decodifica, e con la cache accesa si scrive (atomico) e si aggiorna il sidecar.

Un tile assente **non è un errore**: la griglia resta a 0 e il terreno buca, così il difetto si
vede invece di fermare il programma. Sono errori veri, catturabili, un `kind$` sconosciuto, un
percorso vuoto/troppo lungo, un `ENCODING` fuori range, un `MB` oltre 4096 e un file MBTiles che
non si apre in sola lettura.

### 3.2 Formato della cache

```
<cache>/<hash sorgente 8 hex>/g0/<lod>/<x>/<y>.<ext>    blob come arriva (già compresso)
<cache>/<hash sorgente 8 hex>/g0/<lod>/<x>/<y>.k        len crc32 ext encoding istante
<cache>/<hash sorgente 8 hex>/g0/<lod>/<x>/<y>.none     cache negativa (istante, TTL 86400 s)
```

* **Scrittura atomica**: `…tmp.<pid>` poi `rename`; un `.tmp` orfano non è mai un hit.
* **Corruzione**: CRC diverso o lunghezza diversa → si cancellano blob e sidecar e si rilegge
  dalla sorgente (l'errore non si propaga al programma).
* **Cambio di encoding**: il sidecar porta l'encoding, quindi un blob letto con un'altra codifica
  non è un hit: si rilegge dalla sorgente.
* **Budget**: potatura LRU per istante d'uso ogni **64 scritture** (mai per frame); il sidecar si
  riscrive a ogni hit proprio per tenere l'istante aggiornato. I `.none` costano zero byte ma si
  potano per numero (tetto **4096**).
* `terrain_bytes` è la dimensione corrente della cache (blob + 24 byte di sidecar per scrittura),
  ricalcolata dalla potatura.

L'hash della cartella deriva da `kind$` + `path$`: due sorgenti diverse non si mescolano, la stessa
sorgente ritrova la propria cache anche fra esecuzioni.

### 3.3 Campi, quote e morphing

Con una sorgente attiva la quota **propria** di un tile viene dalla sorgente (33×33 nodi); senza,
dal campo dichiarato (`GRID`/`NODE`). `SCENE TERRAIN RESET` chiude il DB, azzera sorgente, encoding
(`2`), cache (spenta), offline e contatori: si torna al campo.

Il **campo non è necessario** in modalità sorgente (`GRID` può mancare): `TERRAIN TILE` costruisce
lo stesso. Il morphing (P10.4) e `SCENE.TERRAINMORPHZ` leggono l'unica copia di quote del tile,
quindi valgono anche sulle quote lette da disco. L'AABB di culling usa la forchetta verticale del
campo dichiarato; solo **senza** campo si allarga (−1000…9000 m), perché non c'è nulla da cui
stimare.

### 3.4 Contatori

| Chiave | Significato |
|---|---|
| `SCENE.STATS("terrain_hit")` | tile serviti dalla cache |
| `SCENE.STATS("terrain_miss")` | letture andate alla sorgente (anche quelle finite male) |
| `SCENE.STATS("terrain_bytes")` | byte correnti nella cache |

Le chiavi sono alias di letture che esistono già (contratto `M-STATS`): una chiave sconosciuta
vale `−1`.

---

## 4. Esempi

### 4.1 Tre percorsi, lo stesso DEM

```basic
IMPORT SCENE

SCENE RESET
SCENE VIEW 96, 64, 60, 8000
SCENE CAMERA 0, 5000, 0, 0, 85
SCENE TERRAIN GRID 33, 11.25, 39.364013671875, 11.27197265625, 39.375
SCENE TERRAIN ORIGIN 11.260986328125, 39.3695068359375, 0
SCENE TERRAIN MORPH off

SCENE TERRAIN CACHE "cache", 0          ' spenta e svuotata: test deterministico
SCENE TERRAIN ENCODING 0                ' grigio × 1
SCENE TERRAIN SOURCE "xyz", "dem/xyz"
SCENE TERRAIN TILE 14, 8704, 4608
SCENE TERRAIN UPDATE
PRINT "xyz="; SCENE.TERRAINMORPHZ(11.260986328125, 39.3695068359375)

SCENE TERRAIN SOURCE "tms", "dem/tms"   ' stesse immagini, riga dal basso
SCENE TERRAIN UPDATE
PRINT "tms="; SCENE.TERRAINMORPHZ(11.260986328125, 39.3695068359375)

SCENE TERRAIN SOURCE "mbtiles", "dem/dem.mbtiles"
SCENE TERRAIN UPDATE
PRINT "mbt="; SCENE.TERRAINMORPHZ(11.260986328125, 39.3695068359375)
```

I tre `PRINT` stampano lo stesso numero: il percorso cambia, il heightfield no.

### 4.2 Cache: la seconda passata non tocca la sorgente

```basic
SCENE TERRAIN CACHE "cache", 16
SCENE TERRAIN SOURCE "xyz", "dem/xyz"
SCENE TERRAIN UPDATE
PRINT "miss="; SCENE.STATS("terrain_miss")     ' 1
SCENE TERRAIN ENCODING 0                       ' stessa codifica: invalida la coda
SCENE TERRAIN UPDATE
PRINT "hit="; SCENE.STATS("terrain_hit")       ' 1 — letto dalla cache
```

### 4.3 Offline

```basic
SCENE TERRAIN OFFLINE on
SCENE TERRAIN SOURCE "xyz", "dem/xyz"
SCENE TERRAIN UPDATE                            ' nessun accesso: solo cache (vuota → quota 0)
SCENE TERRAIN OFFLINE off
```

---

## 5. Disponibilità e verifiche

* Quattro gambe: **C99Native, IL, PCodeVM, VM/C**, stessi valori; lato C anche `cc` **e**
  `zig cc` (A/B obbligatorio quando si tocca la gamba C).
* **MiniTest**: `shared/minitests/3d/scene_terrain_source.bas` (fixture PNG 8×8 grigia in
  `shared/minitests/3d/terrain_fixtures/`, tile 14/8704/4608 nei tre schemi + `dem.mbtiles`).
  Valori misurati: `xyz= 117.5`, `tms= 117.5`, `mbt= 117.5`, `src= 1`, `hit= 1`, `z2= 117.5`,
  `hole= 0` (tile assente), `off= 0` (offline su sorgente mai vista), `bad= 2|4` (kind ed encoding
  rifiutati, la scena resta).
* **Sample**: `shared/samples/3d/terrain_field.bas`, sezione P10.5/P10.6 → `src1= src2= src3=
  src4= 135`, `cache= 1 / 3`, `off= 0`, `badsrc= 2`, parità 4 gambe.
* Contatori, cache e invalidazione stanno in `GMBasic/native/gmb_runtime_c/src/gmb_3d_terrain_src.c`
  e `gmb_3d_terrain.c`; i comandi sono `SCENE_TERRAIN_SOURCE|ENCODING|CACHE|OFFLINE`
  (`SysCall` 591…594) su TokenKind, parser C# e C, emitter C99, IL, PCode e VM/C.

## 6. Limiti dichiarati

* **HTTP non c'è**: `path$` è sempre un percorso locale. XYZ/TMS su rete erano il passo P10.7 del
  piano e restano fuori da questo consegnato (niente rete nei test).
* Si decodifica **PNG** (8/16 bit, grigio/RGB/RGBA/palette) in memoria; un blob che non è un PNG
  valido è un tile vuoto, non un errore.
* `PROFILE` (geodetico/Mercatore) e `HEIGHTFIELD` restano ai passi successivi: oggi la cache scrive
  nella cartella di profilo `g0` (geodetico).

## 7. Riferimenti

* Piano: `docs/Piano-Motore-3D.md`, §P10.5 (lettori) e §P10.6 (cache su disco).
* Guida collegata: `Guide/utente/SCENE-TERRAIN-MORPH-Guida-Utente.md` (morphing, skirts,
  `SCENE.TERRAINMORPHZ`).
* `Guide/utente/Polimorfismo-Guida-Utente.md` per la regola comando/funzione.
