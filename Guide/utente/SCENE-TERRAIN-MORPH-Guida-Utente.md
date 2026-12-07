# `SCENE TERRAIN MORPH` / `MORPHFACTOR` / `SKIRT` — guida utente

Il terreno georeferenziato di `SCENE` disegna ogni tile con una griglia 33×33 (32×32 celle,
2048 triangoli). Quando due tile vicini hanno LOD diversi, il confine fra l'uno e l'altro non
combacia: il più grosso ha i vertici dove il più fine ha il centro di una cella. Il motore
chiude quel dislivello in due modi, e questi tre comandi li governano:

* **morphing** — il tile appena comparso non nasce subito con la sua quota, ma con la **forma
  del genitore** (lo stesso LOD, una risoluzione in meno) e prende la propria solo quando è
  abbastanza vicino. Il passaggio è **quantizzato a 8 passi**, quindi due camere nello stesso
  passo danno vertici identici: niente tremolio e niente vertici diversi a ogni centimetro.
* **skirt** — una fascia verticale di bordo sotto ogni tile (default 2 m) che tappa la fessura
  residua fra due LOD. La si spegne solo per scelta, e allora la cucitura si vede.

Sono disponibili su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C) con gli stessi
parametri e gli stessi risultati: lo stato vive nel runtime C e le gambe gestite chiamano la
stessa facciata. Servono `IMPORT SCENE` e un terreno già dichiarato (`SCENE TERRAIN GRID`,
`NODE`, `ORIGIN`, e almeno un `TILE` o la selezione automatica di P10.3).

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `SCENE TERRAIN MORPH on\|off` | accende o spegne il morphing (default **on**) |
| Comando | `SCENE TERRAIN MORPHFACTOR t` | forza il fattore `0…1`; `−1` torna all'automatico |
| Comando | `SCENE TERRAIN SKIRT metri` | altezza della fascia di bordo (default **2**, `0` la spegne) |
| Funzione | `SCENE.TERRAINMORPHZ(lon, lat)` | quota della superficie **morphata** che la scena disegna nel punto |

I comandi non hanno valore di ritorno (§1 di `AGENTS.md`: il comando scrive, la funzione legge) e
un argomento rifiutato è un **errore BASIC catturabile** con `TRY`/`ON ERROR`, non un no-op.

`SCENE TERRAIN UPDATE` (o un `SCENE RENDER`) applica le modifiche: i tre comandi cambiano lo
stato, la geometria si riallinea al passo successivo. `TERRAINMORPHZ` legge ciò che è
**costruito**, quindi va interrogata dopo un `UPDATE`/`RENDER`.

---

## 2. Parametri

| Parametro | Tipo | Significato |
|---|---|---|
| `on` / `off` | parola chiave o numero | `on` (o un valore diverso da 0) morphing attivo; `off` (o 0) ogni tile disegna la **propria** quota |
| `t` | numero | fattore forzato: `0` = forma del genitore, `1` = quota propria; `−1` = automatico dall'SSE |
| `metri` | numero | metri di fascia sotto il bordo del tile: `0` spegne, massimo `1000` |
| `lon`, `lat` | numeri | coordinate geodetiche in gradi del punto da leggere |

`MORPH` accetta solo la forma a un argomento (`SCENE TERRAIN MORPH on, off` è un errore di
compilazione); `MORPHFACTOR` e `SKIRT` accettano **un** argomento numerico obbligatorio.

`MORPH` **non** tocca il fattore forzato: dopo `MORPH off` … `MORPH on` il fattore resta quello
di prima. Per tornare all'automatico si usa `SCENE TERRAIN MORPHFACTOR -1`.

---

## 3. Semantica

### 3.1 Il fattore `t` e la sua quantizzazione

Ogni tile porta con sé un passo di morph `k` da `0` a `8`; il fattore applicato è `t = k/8`.
`t = 0` è la **forma del genitore**, `t = 1` la **quota propria**, i passi intermedi sono medie.

La quota disegnata è

```
Z = Z_propria + (1 − t) · dz        dz = Z_genitore − Z_propria
```

`Z_propria` è il bilineare sul campo (la stessa quota di `SCENE.TERRAINZ`), `Z_genitore` è il
bilineare sui **nodi a indice pari** della griglia 33×33 del figlio: il genitore ha 16×16 celle,
quindi i suoi nodi cadono esattamente sugli indici pari del figlio, e i nodi dispari valgono la
media dei vicini (bordo) o dei quattro angoli (centro cella). `dz` dipende solo dal tile, quindi si
calcola **una volta per passo**, non a ogni frame.

I passi sono otto e il fattore si arrotonda al più vicino: `0,5` → `4/8`, `0,3` → `2/8 = 0,25`,
`0,9` → `7/8`. È questa quantizzazione che rende il morph deterministico: due camere nello stesso
passo producono gli stessi vertici, e il passaggio di LOD non “sfarfalla”.

### 3.2 Automatico, forzato, spento: la precedenza

Con `MORPHFACTOR -1` (default) il passo viene dalla selezione: con `target` = `SCENE TERRAIN SSE`
e `sse` del tile,

```
t = clamp( (sse − target/2) / (target/2), 0, 1 )
```

cioè il tile che sta entrando nella banda mostra il genitore, quello che arriva al target mostra la
forma propria. La precedenza è **fissa** e va letta in quest'ordine:

| Ordine | Condizione | Passo applicato |
|---|---|---|
| 1 | `SCENE TERRAIN MORPH off` | sempre `8` (quota propria) — **`off` vince su `MORPHFACTOR`** |
| 2 | `MORPHFACTOR t` con `t ≥ 0` | passo forzato `round(8·t)` |
| 3 | altrimenti | automatico dall'SSE, come sopra |

I tile **pinnati** con `SCENE TERRAIN TILE lod, x, y` non nascono da una soglia di SSE: usano la
forma propria, oppure il fattore forzato se c'è. Con `MORPH off` usano comunque la forma propria.

### 3.3 La skirt

`SCENE TERRAIN SKIRT metri` aggiunge, per ogni tile, un anello di bordo abbassato di `metri`
sotto la quota dei nodi di confine: `4·(n−1) = 128` vertici e `2·128 = 256` triangoli in più.
L'anello gira sud → est → nord → ovest (antiorario visto dall'alto) e le facce sono rivolte
**fuori**, verso il tile vicino: è la parete che chiude la fessura fra due LOD.

| `SKIRT` | Vertici per tile | Triangoli per tile |
|---|---|---|
| `2` (default) o qualunque valore > 0 | **1217** (1089 + 128) | **2304** (2048 + 256) |
| `0` | **1089** | **2048** |

`SKIRT 0` è una scelta dichiarata, non un errore: la cucitura fra LOD diversi si vede, e serve
come **test negativo** (con le skirt la differenza fra due LOD adiacenti è zero).

### 3.4 Che cosa costa cambiare un valore

* **Cambia solo il passo di morph** (la camera si avvicina o si allontana dentro la banda, oppure
  si forza un altro `MORPHFACTOR`): i vertici del tile si riscrivono **in place**
  (`terrain_update_verts`), posizioni e AABB compresi. La coda della scena non si taglia, gli altri
  tile non si toccano e `SCENE.VERTS()`/`SCENE.TRIS()` **non cambiano** (1217/2304 con la skirt).
* **Cambia l'insieme dei tile** (selezione o `RESIDENT`): i tile che restano si **ricopiano** dallo
  snapshot della coda precedente (`terrain_copy_tile`, stessi vertici e UV, nessun ricampionamento)
  e si costruiscono solo i nuovi.
* **Cambia `SKIRT`**: cambia la **topologia** del tile, quindi la coda si ricostruisce
  (2048 triangoli con `SKIRT 0`). Non è una riscrittura in place.

Il morph è escluso dal confronto dell'insieme: un cambio di passo non ricostruisce mai la coda.

### 3.5 `SCENE.TERRAINMORPHZ(lon, lat)`

Restituisce la quota della superficie che la scena **disegna** nel punto: il bilineare sulla
griglia **morphata** del tile residente più fine che copre `(lon, lat)`, allo stesso passo con cui
quel tile è stato costruito. È il contraltare di `SCENE.TERRAINZ`, che legge il campo “proprio”
senza morph:

| Lettura | Che cosa misura |
|---|---|
| `SCENE.TERRAINZ(lon, lat)` | il campo: la quota propria, indipendente da tile e morph |
| `SCENE.TERRAINMORPHZ(lon, lat)` | quello che si vede: con `t = 0` la quota del genitore, con `t = 1` la propria |

Torna `0` se nessun tile residente copre il punto, come `TERRAINZ` fuori dall'extent del campo.
Non solleva mai: un punto scoperto è `0`, non un errore.

### 3.6 Default e `SCENE RESET`

| Voce | Default | `SCENE RESET` |
|---|---|---|
| morphing | attivo | **riporta attivo** |
| fattore | automatico (`−1`) | **riporta automatico** |
| skirt | `2` m | **riporta 2** |

`RESET` riporta la scena allo stato iniziale, **opzioni del terreno comprese**: senza questo, un
programma che finiva con `MORPH off` lasciava il morph spento al programma successivo nello stesso
processo (le gambe gestite ne girano tre di fila).

---

## 4. Errori

| Comando | Regola | Messaggio |
|---|---|---|
| `MORPH` | un solo argomento `on`/`off` (o numerico) | `SCENE TERRAIN MORPH on\|off` |
| `MORPHFACTOR` | numero finito, `−1…1` | `SCENE TERRAIN MORPHFACTOR: t tra 0 e 1 (-1 = automatico)` |
| `SKIRT` | numero finito, `0…1000` | `SCENE TERRAIN SKIRT: metri tra 0 e 1000` |

`NaN` e `Inf` sono rifiutati come gli altri valori fuori scala. L'errore è catturabile e **non
cambia la scena**: un `SKIRT -1` dentro un `TRY` lascia la fascia com'era. L'arità sbagliata è
invece un errore di **compilazione**, con il testo della forma.

---

## 5. Programma completo

Campo 33×33 sui nodi di un tile `lod 14` (quota alternata `100`/`140`: il genitore vale `100`, il
figlio `140`), tile pinnato e camera che guarda in su, così i conteggi sono quelli di un solo tile
e non dipendono dalla selezione.

```basic
IMPORT SCENE

CONST LON_W = 11.25                  ' tile lod 14, x 8704
CONST LAT_N = 39.375                 ' riga 4608
CONST DLON = 0.02197265625           ' 360 / 2^14
CONST DLAT = 0.010986328125          ' 180 / 2^14
CONST NODELON = 0.0006866455078125   ' DLON / 32: passo dei 33 nodi del tile
CONST NODELAT = 0.00034332275390625  ' DLAT / 32

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM lon AS DOUBLE
  DIM lat AS DOUBLE

  SCENE RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE CAMERA 0, 5000, 0, 0, 85

  SCENE TERRAIN GRID 33, LON_W, LAT_N - DLAT, LON_W + DLON, LAT_N
  FOR j = 0 TO 32
    FOR i = 0 TO 32
      SCENE TERRAIN NODE i, j, 100 + 10 * j + 40 * (i MOD 2)
    NEXT i
  NEXT j
  SCENE TERRAIN ORIGIN LON_W + DLON / 2, LAT_N - DLAT / 2, 0

  ' Nodo (9,8) del tile: quota propria 100 + 80 + 40 = 220, genitore 100 + 80 = 180.
  lon = LON_W + NODELON * 9
  lat = LAT_N - DLAT + NODELAT * 8
  SCENE TERRAIN TILE 14, 8704, 4608

  SCENE TERRAIN MORPHFACTOR 1
  SCENE TERRAIN UPDATE
  PRINT "t=1   z="; SCENE.TERRAINMORPHZ(lon, lat)
  SCENE TERRAIN MORPHFACTOR 0.5
  SCENE TERRAIN UPDATE
  PRINT "t=0,5 z="; SCENE.TERRAINMORPHZ(lon, lat)
  SCENE TERRAIN MORPHFACTOR 0
  SCENE TERRAIN UPDATE
  PRINT "t=0   z="; SCENE.TERRAINMORPHZ(lon, lat)
  SCENE TERRAIN MORPH off
  SCENE TERRAIN UPDATE
  PRINT "off   z="; SCENE.TERRAINMORPHZ(lon, lat)
  SCENE TERRAIN MORPH on
  SCENE TERRAIN MORPHFACTOR -1

  PRINT "skirt 2: "; SCENE.VERTS(); " / "; SCENE.TRIS()
  SCENE TERRAIN SKIRT 0
  SCENE TERRAIN UPDATE
  PRINT "skirt 0: "; SCENE.VERTS(); " / "; SCENE.TRIS()
END SUB
```

Output misurato sulla gamba C99Native (identico su IL, PCode e VM/C):

```
t=1   z= 220
t=0,5 z= 200
t=0   z= 180
off   z= 220
skirt 2:  1217  /  2304
skirt 0:  1089  /  2048
```

Le due righe finali sono la prova che il morph si scrive **in place** e la skirt no: cambiare
fattore non sposta i contatori, cambiare `SKIRT` sì.

---

## 6. Verifiche

**MiniTest** `shared/minitests/3d/scene_terrain_morph.bas` — oracolo deterministico con il
fattore forzato, così i numeri non dipendono dalla camera:

```
' EXPECT: field= 220|own= 220|v1= 1217|t1= 2304|half= 200|v2= 1217|t2= 2304|par= 180|off= 220|v0= 1089|t0= 2048|back= 1217|bad= 2|bad= 4
```

Copre: quota di campo contro quota morphata, `t = 1 / 0,5 / 0`, `MORPH off` che vince sul fattore
forzato, i conteggi in place, `SKIRT 0`/`SKIRT 2`, e i due argomenti fuori range dentro `TRY`.

**Sample** `shared/samples/3d/terrain_field.bas`, sezione «morphing quantizzato e skirts (P10.4)»:
campo 33×33 con una calotta, punto sul nodo `(17,16)` del tile pinnato.

```
m1= 451.5625|mh= 452.34375|m0= 453.125|sk2= 1217 / 2304|sk0= 1089 / 2048|skb= 1217 / 2304
```

**Comandi** (gamba nativa di default, poi parità):

```bash
GMB_MINI_ONLY="3d/scene_terrain_morph.bas" bash tools/sh/test_minitests_c99native --cc cc
GMB_MINI_ONLY="3d/scene_terrain_morph.bas" bash tools/sh/test_minitests_c99native --cc tools/sh/zcc
GMB_SKIP_DOTNET_BUILD=1 zsh tools/sh/test_minitests_parity.sh "3d/scene_terrain_morph.bas"
zsh tools/sh/parity4 "$PWD/shared/samples/3d/terrain_field.bas"
```

I MiniTest che bloccano i conteggi con la skirt accesa sono anche `3d/scene_terrain.bas` e
`3d/scene_terrain_select.bas` (2304 triangoli per tile): se cambia la forma del tile, cambiano
prima quei numeri, poi questo.

---

## 7. Note

* Il morph **non** è un effetto grafico: è la continuità geometrica fra LOD. Con `MORPH off` il
  passaggio di livello si vede come uno scatto di quota; con `SKIRT 0` resta la fessura.
* `MORPHFACTOR` esiste per i **test** (e per un fermo immagine deterministico): in un gioco si
  lascia `−1` e si regola `SCENE TERRAIN SSE` (quanto errore a schermo si tollera), che è la
  stessa manopola che decide quando un tile si spezza.
* La skirt è un anello **per tile**, non una cucitura fra tile: due tile allo stesso LOD fanno
  scendere due fasce dallo stesso bordo. La cucitura che conta è quella fra LOD diversi, dove le
  quote dei due bordi non coincidono e la fascia del più fine copre il gradino.
