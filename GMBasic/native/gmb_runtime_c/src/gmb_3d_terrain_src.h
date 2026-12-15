/* gmb_3d_terrain_src.h — P10.5/P10.6: sorgenti del terreno e cache su disco.
 *
 * Confine: qui si legge un BLOB (file o riga MBTiles), lo si mette in cache e si
 * decodifica in quote; la MESH non entra (sta in `gmb_3d_terrain.c`), la
 * geografia nemmeno (l'extent arriva già calcolato). È il «lettore» del piano
 * §P10.5 e la cache §P10.6, in un file solo per non far crescere il dispatcher
 * del terreno oltre le 1200 righe (§0quater).
 *
 * Stato e regole:
 *  - `SOURCE kind$, path$`: `mbtiles` (file SQLite), `tms`, `xyz` (cartella o
 *    template con `{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`). Il default `xyz` è
 *    anche quello della forma a cartella: `dir/{z}/{x}/{y}.{ext}`.
 *  - `tms`/`xyz` con `path$` che comincia `http://`/`https://` (P10.7): l'URL è
 *    il template e il tile si scarica con `gmb_fetch_curl` in memoria; la cache
 *    su disco e `OFFLINE` valgono esattamente come per il disco (la cache si
 *    consulta PRIMA della rete e un `OFFLINE` non apre nessuna connessione).
 *  - `ENCODING k [, scale]`: `0` grigio × scale, `1` terrarium, `2` terrain-rgb
 *    (default 2, la convenzione delle heightmap RGB del web).
 *  - `CACHE path$ [, MB]`: blob + sidecar `.k` (lunghezza, crc32, formato,
 *    encoding, istante), negativa `.none` (TTL 24 h), scrittura atomica
 *    `tmp`+`rename`, budget LRU. `MB 0` = cache spenta (e si pota tutto).
 *  - `OFFLINE on`: la sorgente non si apre; i miss diventano tile vuoti e si
 *    contano a parte (`notfound`), `terrain_miss` non cresce.
 *
 * La decodifica usa `png_decode`, l'unico decoder PNG del runtime: legge da
 * memoria, quindi un blob MBTiles non deve passare da un file temporaneo.
 */
#ifndef GMB_3D_TERRAIN_SRC_H
#define GMB_3D_TERRAIN_SRC_H

#include <stdint.h>

/* Tipi di sorgente: 0 = nessuna (quote dal campo `SCENE TERRAIN GRID`). */
#define GMB_TERRAIN_SRC_NONE     0
#define GMB_TERRAIN_SRC_XYZ      1
#define GMB_TERRAIN_SRC_TMS      2
#define GMB_TERRAIN_SRC_MBTILES  3

/* `SCENE RESET`: sorgente, cache, contatori e handle SQLite tornano a zero. */
void    gmb_terrain_src_cleared(void);

/* Comandi (0 = ok, GMB_3D_E_* = errore con messaggio già impostato). */
int64_t gmb_terrain_src_set(int kind, const char* path);
int64_t gmb_terrain_src_encoding(int64_t k, double scale);
int64_t gmb_terrain_src_cache(const char* dir, double megabytes);
int64_t gmb_terrain_src_offline(int64_t on);

/* 1 = una sorgente è configurata: le quote del tile vengono da lì. */
int     gmb_terrain_src_active(void);

/* Quote di un tile su una griglia n×n (riga `j` verso NORD, `j=0` = lat_s).
 * 0 = dati letti e decodificati, 1 = nessun dato (h azzerata: il terreno buca,
 * scelta dichiarata dal piano), -1 = errore interno (h azzerata). */
int     gmb_terrain_src_heights(int lod, int x, int y, double* h, int n,
                                double lon_w, double lon_e,
                                double lat_n, double lat_s);

/* P11.7 — `SCENE TERRAIN BAKETILE`: scrive le quote `h` (n×n, riga j verso
 * nord) nel tile XYZ/TMS `(lod, x, y)` come PNG con l'encoding corrente, atomico
 * (`tmp` + `rename`). `path` NULL/vuoto = percorso dalla sorgente xyz/tms
 * configurata; altrimenti è il file di destinazione. Se la cache è accesa
 * aggiorna blob e sidecar (CRC nuovo). 0 = OK, GMB_3D_E_* = errore con
 * messaggio già impostato. */
int64_t gmb_terrain_src_baketile(int lod, int x, int y, const char* path,
                                 const double* h, int n);

/* Contatori per `SCENE.STATS`: hit/miss/bytes (le negative sono `notfound`). */
double  gmb_terrain_src_stat(const char* key);

/* 1 se dall'ultima chiamata una lettura HTTP è fallita per rete/server (NON un
 * 404, che è un tile assente). Il messaggio è già in `gmb_3d_set_error`: chi ha
 * chiesto le quote deve fallire invece di disegnare un buco silenzioso. */
int     gmb_terrain_src_take_net_error(void);

#endif /* GMB_3D_TERRAIN_SRC_H */
