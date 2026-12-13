# `SCENE TERRAIN SOURCE` su HTTP (XYZ/TMS) — guida utente

Con `SCENE TERRAIN SOURCE "xyz"` o `"tms"` il secondo argomento non deve essere per forza una
cartella: può essere un **URL** (`http://` o `https://`). Il template dei tile è lo stesso del
disco (`{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`) e il tile scaricato prende la strada di sempre —
**cache su disco, decodifica PNG, quote** — quindi non nasce un secondo percorso nel motore.

```basic
SCENE TERRAIN SOURCE "xyz", "https://tuo.server/tiles/{z}/{x}/{y}.png"
SCENE TERRAIN UPDATE
```

Il trasporto è quello del motore di download del runtime (`gmb_fetch_curl`): redirect (max 10),
timeout di connessione, soglia di stallo, `Accept`/`User-Agent`, e nei messaggi d'errore l'URL
compare **senza query string** (le URL firmate sono credenziali). Non esiste una seconda
implementazione HTTP.

Disponibile su **tutte e quattro le gambe** (C99Native, IL, PCodeVM, VM/C): la logica sta nel
runtime C, le gambe gestite chiamano la stessa facciata. Serve `IMPORT SCENE`.

---

## 1. Sintassi

| Forma | Sintassi | Che cosa fa |
|---|---|---|
| Comando | `SCENE TERRAIN SOURCE "xyz", url$` | XYZ su HTTP, `y` dall'alto (convenzione slippy) |
| Comando | `SCENE TERRAIN SOURCE "tms", url$` | TMS su HTTP, `y` dal basso (usa `{flipY}`) |

`url$` è un **template**. Se non contiene `{`, è una base e il motore appende la convenzione:

| `kind` | `path$` dato | template effettivo |
|---|---|---|
| `xyz` | `https://host/tiles` | `https://host/tiles/{z}/{x}/{y}.{ext}` |
| `xyz` | `https://host/tiles/{z}/{x}/{y}.png` | quello dato |
| `tms` | `https://host/tms/` | `https://host/tms/{z}/{x}/{flipY}.{ext}` (lo `/` finale non raddoppia) |

Segnaposto: `{z}` livello, `{x}` colonna, `{y}` riga XYZ, `{flipY}` riga TMS (`2^z−1−y`),
`{ext}` estensione dedotta dal template (`png` se assente).

---

## 2. Che cosa vale, e da dove viene

| Aspetto | Comportamento |
|---|---|
| Trasporto | `gmb_fetch_curl` (stesso motore dei download di cervelli/librerie) |
| Timeout | connessione 10 s, stallo 20 s sotto 512 B/s |
| Redirect | seguiti, massimo 10 |
| Dimensione massima | 64 MB per tile (oltre: errore, non troncamento silenzioso) |
| Decodifica | `ENCODING` come per il disco (`0`, `1`, `2`) |
| Cache | la stessa del disco (blob + `.k` con lunghezza/CRC/formato/istante) |
| `OFFLINE` | nessuna connessione: solo cache |
| 404 / 410 | **tile assente**, non errore |
| Altri errori | **errore esplicito** catturabile |

---

## 3. Semantica

### 3.1 La cache si consulta PRIMA della rete

`SCENE TERRAIN CACHE dir$, MB` vale identica:

* **hit** → il blob si legge dal disco e **nessuna richiesta** parte (`terrain_hit` cresce);
* **miss** → una richiesta HTTP, poi il blob scaricato si scrive in cache come qualunque altro
  (scrittura atomica + sidecar `.k`), quindi la lettura successiva è un hit;
* `MB 0` → cache **spenta e svuotata**: ogni lettura è una richiesta. È il modo deterministico
  con cui un test riparte da zero.

La cartella di cache è per **sorgente** (hash di tipo + percorso): cambiare URL è un'altra
cache, due server non si mescolano.

### 3.2 `OFFLINE on` non apre nessuna connessione

Con `OFFLINE on` la rete non si tocca **mai**: si guarda la cache, e se il tile non c'è il
terreno buca (griglia a 0). Un programma offline resta veloce e deterministico.

È una promessa *verificabile*: puntando la sorgente a una **porta chiusa** con `OFFLINE on`,
`UPDATE` non fallisce (se partisse una richiesta sarebbe un errore di rete).

### 3.3 Un 404 non è un guasto

Un tile che il server non ha (`404`, `410`) è **assente**, come un file che non c'è sul disco:

* la griglia del tile è 0, il terreno buca, nessun errore;
* il fatto si ricorda in una cache **negativa** (`.none`, TTL 24 h) così non si richiede lo
  stesso tile a ogni `UPDATE`.

Tutto il resto (connessione rifiutata, DNS, TLS, 5xx, risposta vuota o troncata) **è un errore**:
vedi §4.

### 3.4 Il guasto è esplicito, non un buco

Un errore di rete alza `GMB_3D_E_NET` con il messaggio del trasporto; lo alzano `UPDATE` e
`TILE`, quindi si cattura con `TRY`/`ON ERROR` e la scena resta quella di prima. L'errore è
«colloso» fino al comando che ha chiesto le quote: così un guasto non si maschera da tile
mancante (che sarebbe indistinguibile da un 404).

Un tile fallito **non** entra nella cache negativa: al tentativo successivo si riprova.

### 3.5 Perché il server dei test è statico

La lettura HTTP **blocca** il thread che esegue il BASIC (è una chiamata sincrona al runtime C).
Per questo la verifica usa un server locale con `HTTP STATIC`: il file lo manda il thread del
server, senza bisogno che il GPM esegua un handler. Un handler BASIC in-process, sulla gamba
gestita, resterebbe in attesa mentre il worker è fermo nella lettura.

---

## 4. Errori

Tutti catturabili; la scena resta.

| Situazione | Esito |
|---|---|
| 404 / 410 | tile assente (0), cache negativa, nessun errore |
| connessione rifiutata / DNS / TLS | errore `GMB_3D_E_NET` con il messaggio del trasporto |
| 401 / 403 | errore, messaggio «accesso negato» (nessun token inviato) |
| 5xx | errore (il trasporto lo considera riprovabile, la lettura del tile no) |
| risposta vuota, troncata, > 64 MB | errore |
| build senza libcurl | errore esplicito («runtime senza libcurl») — nessuno stub |
| `OFFLINE on` | non è un errore: tile assente |

---

## 5. Programma completo

Server locale che serve una cartella di tile, poi lettura con cache e senza.

```basic
IMPORT SCENE
IMPORT HTTP

SUB Main()
  DIM hcfg AS HTTPCONFIG = NEW HTTPCONFIG
  HTTP STATIC "/xyz", "tiles"          ' tiles/14/8704/4608.png
  hcfg.Port = 8801
  HTTP CONFIG hcfg
  HTTP SERVER 8801
  SLEEP 400

  SCENE RESET
  SCENE TERRAIN RESET
  SCENE VIEW 96, 64, 60, 8000
  SCENE TERRAIN GRID 33, 11.25, 39.364013671875, 11.27197265625, 39.375
  SCENE TERRAIN ORIGIN 11.260986328125, 39.3695068359375, 0
  SCENE TERRAIN MORPH off
  SCENE TERRAIN ENCODING 0

  ' Senza cache: il tile arriva dalla rete.
  SCENE TERRAIN CACHE "bin/cache", 0
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:8801/xyz/{z}/{x}/{y}.png"
  SCENE TERRAIN TILE 14, 8704, 4608
  PRINT "rete="; SCENE.TERRAINMORPHZ(11.2554931640625, 39.3695068359375)

  ' Con cache: si scrive su disco; con il server fermo la quota viene dal disco.
  SCENE TERRAIN CACHE "bin/cache", 8
  SCENE TERRAIN SOURCE "xyz", "http://127.0.0.1:8801/xyz/{z}/{x}/{y}.png"
  SCENE TERRAIN UPDATE
  HTTP SERVER STOP
  SCENE TERRAIN ENCODING 0
  SCENE TERRAIN UPDATE
  PRINT "cache="; SCENE.TERRAINMORPHZ(11.2554931640625, 39.3695068359375)
END SUB
```

Esecuzione (C99Native, fixture 8×8 grigia `100 + 10·colonna`):

```
rete= 117.5
cache= 117.5
```

---

## 6. Verifiche

* **MiniTest** `shared/minitests/3d/scene_terrain_http.bas` — server locale `HTTP STATIC` sulle
  fixture del P10.5, nessuna rete esterna. Valori: `http= 117.5`, `miss= 1`, `nf= 0` (404),
  `hit= 1`, `cache= 117.5` (server fermo), `nocache= 0` (`OFFLINE` + porta chiusa),
  `net= 2` (porta chiusa con `OFFLINE off`: errore catturato), `off= 0`. Eseguito sulle
  **quattro gambe** (`test_minitests_parity.sh`) e con i **due compilatori** `cc` e `zcc`.
* **Sample** `shared/samples/3d/terrain_field.bas`, sezione P10.7: `http= 135`,
  `httpcache= 135` con `parity4` (`il`, `pcode`, `vmc`, `c99n`).
* **Esempio visivo** `shared/samples/3d/terrain_http_view.bas`: serve un DEM 512×512 da
  `samples/3d/terrain_http/12/2176/1152.png` con `HTTP STATIC`, lo legge via HTTP
  (`ENCODING 0, 10`), lo renderizza e salva il frame in `bin/terrain_http_view.png`
  (`SCENE SAVE`). Il sole basso (`SCENE LIGHT 0.62, 0.28, -0.73, 255`) legge il rilievo **per
  pixel** grazie alle normali di vertice dei tile: nessun wireframe. Valori: `z= 1032.5`,
  `tris= 2304`, `drawn= 1368`, `hash= 1506418934`, con `parity4` OK sulle quattro gambe.
  Senza `GRID` il sample pinna il tile e non lascia domain alla selezione automatica: il frame
  è identico su tutte le gambe.
* **Gate**: `check_enum_ids`, `no_stub`, `check_file_size`, `check_ffi_surface` (nessun comando
  o lettura nuovi: P10.7 è una capacità di `SOURCE`).

---

## 7. Note

* Le sorgenti HTTP sono pensate per **tile DEM** (heightmap): non c'è autenticazione a token
  (`SOURCE` non ha un argomento per il Bearer) e non c'è parallelismo — la lettura è sincrona,
  un tile alla volta, come quella su disco.
* Un server lento si sente: con la cache spenta la costruzione di N tile è N richieste in
  sequenza. Con la cache accesa la seconda esecuzione non tocca la rete.
* Non si mette in cache un **404** (`.none`, TTL 24 h) e non si mette in cache un tile
  **fallito** per rete: al primo `UPDATE` successivo si riprova.
* Nessuna variabile d'ambiente: il trasporto si configura da sé (timeout/soglie nel codice),
  e i parametri del terreno restano quelli dei comandi (`CACHE`, `OFFLINE`, `ENCODING`).
