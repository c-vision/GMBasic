# gmbgeo — geometria piana / GIS (namespace BASIC `GEO`)

**Prefisso C:** `geo_` · **Dipendenze:** C99 + libm (self-contained)

Port FFI di **gmbgeo** (ispirato a shapely/geopandas): misure, predicati, distanze,
forme (hull/simplify/trasformazioni), ritaglio, overlay booleano, geodesia (sferica e
ellissoidica), I/O GeoJSON/WKT e indice spaziale a griglia.

## Rappresentazione

Ogni geometria è un **array del TYPE `GeoPoint`** (`X`, `Y` AS DOUBLE) + il numero di
vertici `n`. Il layout del TYPE è identico a quello della struct C `geo_pt`, quindi il
buffer viaggia contiguo (copy-in/copy-out dell FFI) e i punti singoli si passano e
tornano **per valore**. Il bounding box è il TYPE `GeoBox` (`MinX`, `MinY`, `MaxX`,
`MaxY`). Poligoni: vertici in ordine, senza ripetere il primo; area/perimetro
assumono il verso (antiorario = area positiva).

## Superficie (`shared/include/geo.inc`, `IMPORT GEO`)

| famiglia | funzioni |
|---|---|
| misure | `POLYAREA`, `PERIMETER`, `CENTROID` (ritorna `GeoPoint`), `DIST` |
| forma (ritorni) | `CENTROID` → `GeoPoint`, `BBOX` → `GeoBox` |
| predicati / distanze | `POINTINPOLY`, `ONSEGMENT`, `DISTPOINTSEG`, `DISTSEGSEG` |
| intersezione | `SEGINTERSECT`, `SEGINTERSECTION` (punto in `out(0)`, array di 1 `GeoPoint`) |
| forma | `BBOX` (`out(0..3)=minx,miny,maxx,maxy`), `CONVEXHULL`, `SIMPLIFY` (Douglas-Peucker), `TRANSLATE`, `SCALE`, `ROTATE`, `CLIP` (Sutherland-Hodgman, clip convesso antiorario) |
| geodesia | `PROJECT`/`UNPROJECT` (ritornano `GeoPoint`: est/nord in metri, lon/lat in gradi), `HAVERSINE` (metri, sfera R=6378137) |
| ellissoide / frame | `WGS84A/B/F/E2`, `GEODETICTOECEF`, `ECEFTOGEODETIC` (lon/lat/quota → `GeoPoint3`), `ENUFRAME` (array di 4 `GeoPoint3`), `ECEFTOENU`, `ENUTTOECEF` |
| quadtree tile | `TILEVALID`, `TILENUMTILES`, `TILEEXTENT`, `TILECHILD`, `TILEPARENT`, `TILENEIGHBOR`, `TILEMAPRES` (modello `TileKey`/`Profile`: griglia 2^lod, y verso sud, extent in gradi, risoluzione in gradi/pixel o metri/pixel) |
| campo di altezza | `TERRAINNEW`, `TERRAINFREE`, `TERRAINNODES`, `TERRAINLOAD`, `TERRAINSETNODE`, `TERRAINNODE`, `TERRAINVALID`, `TERRAINZ` (quota **bilineare**), `TERRAINORIGIN`, `TERRAINENU`, `TERRAINPOINTENU` (handle 7501+; griglia n×n, `i` verso est e `j` verso nord, indice `j*n+i`, quote WGS84 in metri). L'origine ENU è **per handle** e va dichiarata con `TERRAINORIGIN` prima di `TERRAINENU`/`TERRAINPOINTENU`: senza, le due letture tornano `-1` invece di un frame al (0,0,0) che sembrerebbe valido |
| overlay | `OVERLAY` (0=intersezione, 1=unione, 2=differenza A−B; Greiner-Hormann) |
| spatial join | `SPATIALJOIN` (offset `aoff`/`boff` sull array di `GeoPoint`, coppie in `pairs()`) |
| I/O | `GEOJSONPARSE`, `GEOJSONWRITE`, `WKTPARSE`, `WKTPOINT`, `WKTWRITE` |
| indice | `GRIDNEW`, `GRIDQUERY` (finestra `GeoBox`), `GRIDFREE` (handle 7301+) |

## Cosa NON è qui (già coperto dalla superficie BASIC)

`GEO.CONVEXHULL` restituisce il **poligono** (xs/ys) e `SPATIAL.CONVEXHULL` gli
**indici** dei vertici su una matrice X/Y: sono due forme diverse, entrambe disponibili.
`GEO.WKTWRITE` è un'aggiunta (gmbgeo ha solo il parser WKT): serve al round-trip dei test.

| gmbgeo | dove |
|---|---|
| distanze batch fra insiemi di punti | `SPATIAL.PDIST` / `CDIST` / `DISTANCEMATRIX` — `GEO.DIST` resta la primitiva **scalare** usata anche dalle altre funzioni |
| trigonometria (sin/cos per rotazioni custom) | `MATH` |
| operazioni su matrici | `MATRIX` |
| esperimenti/varianti non geometriche | — |

## Sorgenti

| file | origine |
|---|---|
| `src/gmbgeo.c`, `src/gmbgeo_ops.c`, `include/gmbgeo.h` | `gmbsuite/gmbgeo` (copia identica) |
| `src/gmbgeo_ellipsoid.c`, `include/gmbgeo_ellipsoid.h` | estensione di questo pacchetto: ellissoide WGS84, ECEF, frame ENU (l'header upstream resta intatto) |
| `src/gmbgeo_tile.c`, `include/gmbgeo_tile.h` | estensione di questo pacchetto: quadtree dei tile (`TileKey`/`Profile`), extent e map resolution |
| `src/gmbgeo_terrain.c`, `include/gmbgeo_terrain.h` | estensione di questo pacchetto: campo di altezza in memoria, quota bilineare, ancoraggio ENU dei nodi (fase P10.1 del piano 3D) |
| `src/geo_ffi.c` | shim ABI di questo pacchetto (array paralleli, handle griglia, ellissoide) |

## Guida, sample e prove

- Guida utente (vault): `Guide/utente/GEO-Guida-Utente.md` (riferimento completo).
- Sample: `shared/samples/Geo/GeoWorkbench.bas` (pratica edilizia completa: lotti, zona
  edificabile, strada, point of interest, export GeoJSON, ricerca per finestra) e
  `shared/samples/Geo/GeoTerrainCamera.bas` (sorvola un DEM 5 × 5 con una camera a 300 m dal
  suolo: quota del punto sotto la camera, vertici in ENU, culling sul cono di vista). I MiniTest
  coprono tutte le cinquantasette funzioni del namespace; i due sample le usano dal lato pratico.
- Manuale: `docs/manual/capitoli/V.31c-geo.md`.
- Parità: `zsh tools/sh/parity4 ../shared/samples/Geo/GeoWorkbench.bas` e
  `zsh tools/sh/parity4 ../shared/samples/Geo/GeoTerrainCamera.bas`.

## Build e test

```sh
shared/libs/geo/build.sh
GMB_MINI_ONLY="geo/geo_planar.bas" tools/sh/test_minitests_c99native
zsh tools/sh/test_minitests_parity.sh "geo/geo_io.bas"
zsh tools/sh/test_minitests_parity.sh "geo/geo_ellipsoid.bas"
zsh tools/sh/test_minitests_parity.sh "geo/geo_tile.bas"
zsh tools/sh/test_minitests_parity.sh "geo/geo_terrain.bas"
```

MiniTest: `geo/geo_planar.bas` (misure, predicati, forma, clip, overlay),
`geo/geo_io.bas` (proiezioni, I/O GeoJSON/WKT, spatial join, griglia),
`geo/geo_ellipsoid.bas` (WGS84, geodetiche↔ECEF, frame ENU), `geo/geo_tile.bas`
(quadtree: bordi della griglia, figli/genitori/vicini, extent, map resolution) e
`geo/geo_terrain.bas` (campo di altezza: nodi esatti, bilineare, centro e bordi,
fuori extent, ENU dei nodi contro la catena `GEODETICTOECEF`+`ECEFTOENU`).

## Note sui tipi UDT

La superficie usa **una sola forma UDT** (`GeoPoint3`, tre double) oltre ai `GeoPoint`
storici: il runtime gestito costruisce un tipo-ombra per ogni forma e due forme distinte
nello stesso programma non sono supportate (`FfiService` definisce un assembly dinamico
omonimo per ciascuna: «Could not load type ... from assembly 'FfiUdtShapes'»). Per questo
il frame ENU è un array di quattro `GeoPoint3` e non un TYPE annidato.
