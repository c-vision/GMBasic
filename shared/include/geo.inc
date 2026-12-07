' geo.inc — namespace GEO: geometria piana / GIS (pacchetto gmbgeo, FFI).
'
' Una geometria è un ARRAY di `GeoPoint` + il numero di vertici n. Il layout del
' TYPE (due double) è identico a quello della struct C `geo_pt`: il buffer viaggia
' contiguo, zero-copy in ingresso e copy-out in uscita. Le funzioni che restituiscono
' un punto lo fanno per valore (GeoPoint); il bounding box torna come `GeoBox`.
'
' Poligoni: vertici in ordine, senza ripetere il primo; l'ordine antiorario dà area
' positiva. Gli array di uscita sono forniti dal chiamante; `cap` è il numero massimo
' di vertici scrivibili.
'
' NON duplica la superficie che c'è già:
'   - distanze BATCH su matrici  -> SPATIAL.PDIST / CDIST / DISTANCEMATRIX
'   - indici dei vertici dello scafo -> SPATIAL.CONVEXHULL (qui il poligono)
'   - trigonometria              -> MATH
'   - operazioni su matrici      -> MATRIX

NAMESPACE GEO

TYPE GeoPoint
  X AS DOUBLE
  Y AS DOUBLE
END TYPE

TYPE GeoBox
  MinX AS DOUBLE
  MinY AS DOUBLE
  MaxX AS DOUBLE
  MaxY AS DOUBLE
END TYPE

' Punto a tre componenti: coordinate ECEF (X, Y, Z in metri) oppure, quando la
' funzione lo dichiara, est/nord/alto o lon/lat/quota. Tre double, per valore.
TYPE GeoPoint3
  X AS DOUBLE
  Y AS DOUBLE
  Z AS DOUBLE
END TYPE

' ── misure ────────────────────────────────────────────────────────────────
' Area firmata (shoelace): positiva se il poligono è in senso antiorario.
DECLARE NATIVE FUNCTION POLYAREA LIB "gmbgeo" ALIAS "ofx_geo_poly_area" (p() AS GeoPoint, n AS LONG) AS DOUBLE
' Perimetro se closed <> 0, altrimenti lunghezza della polilinea aperta.
DECLARE NATIVE FUNCTION PERIMETER LIB "gmbgeo" ALIAS "ofx_geo_perimeter" (p() AS GeoPoint, n AS LONG, closed AS LONG) AS DOUBLE
' Centroide per valore: area-ponderato se il poligono è chiuso (n >= 3), altrimenti
' media dei vertici.
DECLARE NATIVE FUNCTION CENTROID LIB "gmbgeo" ALIAS "ofx_geo_centroid" (p() AS GeoPoint, n AS LONG) AS GeoPoint
' Distanza euclidea fra due punti (per le matrici di distanze vedi SPATIAL).
DECLARE FUNCTION DIST LIB "gmbgeo" ALIAS "ofx_geo_dist" (a AS GeoPoint, b AS GeoPoint) AS DOUBLE

' ── predicati e distanze ──────────────────────────────────────────────────
DECLARE NATIVE FUNCTION POINTINPOLY LIB "gmbgeo" ALIAS "ofx_geo_point_in_poly" (q AS GeoPoint, p() AS GeoPoint, n AS LONG) AS LONG
DECLARE FUNCTION ONSEGMENT LIB "gmbgeo" ALIAS "ofx_geo_on_segment" (q AS GeoPoint, a AS GeoPoint, b AS GeoPoint) AS LONG
DECLARE FUNCTION DISTPOINTSEG LIB "gmbgeo" ALIAS "ofx_geo_dist_point_seg" (q AS GeoPoint, a AS GeoPoint, b AS GeoPoint) AS DOUBLE
DECLARE FUNCTION DISTSEGSEG LIB "gmbgeo" ALIAS "ofx_geo_dist_seg_seg" (a AS GeoPoint, b AS GeoPoint, c AS GeoPoint, d AS GeoPoint) AS DOUBLE

' ── intersezione fra segmenti ─────────────────────────────────────────────
DECLARE FUNCTION SEGINTERSECT LIB "gmbgeo" ALIAS "ofx_geo_seg_intersect" (a AS GeoPoint, b AS GeoPoint, c AS GeoPoint, d AS GeoPoint) AS LONG
' Punto di intersezione in out(0) (array di 1 GeoPoint); ritorna 1 se esiste.
DECLARE FUNCTION SEGINTERSECTION LIB "gmbgeo" ALIAS "ofx_geo_seg_intersection__ffi" (a AS GeoPoint, b AS GeoPoint, c AS GeoPoint, d AS GeoPoint, out_() AS GeoPoint) AS LONG

' ── forma ─────────────────────────────────────────────────────────────────
' Inviluppo convesso (monotone chain): scrive i vertici in out(), ritorna quanti.
DECLARE NATIVE FUNCTION CONVEXHULL LIB "gmbgeo" ALIAS "ofx_geo_convex_hull" (p() AS GeoPoint, n AS LONG, out_() AS GeoPoint, cap AS LONG) AS LONG
' Bounding box per valore.
DECLARE NATIVE FUNCTION BBOX LIB "gmbgeo" ALIAS "ofx_geo_bbox" (p() AS GeoPoint, n AS LONG) AS GeoBox
' Douglas-Peucker: semplifica in out() (cap vertici), ritorna il numero di vertici.
DECLARE NATIVE FUNCTION SIMPLIFY LIB "gmbgeo" ALIAS "ofx_geo_simplify" (p() AS GeoPoint, n AS LONG, tol AS DOUBLE, out_() AS GeoPoint, cap AS LONG) AS LONG
DECLARE NATIVE FUNCTION TRANSLATE LIB "gmbgeo" ALIAS "ofx_geo_translate" (p() AS GeoPoint, n AS LONG, dx AS DOUBLE, dy AS DOUBLE, out_() AS GeoPoint) AS LONG
DECLARE NATIVE FUNCTION SCALE LIB "gmbgeo" ALIAS "ofx_geo_scale" (p() AS GeoPoint, n AS LONG, sx AS DOUBLE, sy AS DOUBLE, out_() AS GeoPoint) AS LONG
' Rotazione attorno all'origine, gradi (senso antiorario).
DECLARE NATIVE FUNCTION ROTATE LIB "gmbgeo" ALIAS "ofx_geo_rotate" (p() AS GeoPoint, n AS LONG, deg AS DOUBLE, out_() AS GeoPoint) AS LONG
' Ritaglio soggetto ∩ clip CONVESSO (Sutherland-Hodgman, clip antiorario).
DECLARE NATIVE FUNCTION CLIP LIB "gmbgeo" ALIAS "ofx_geo_clip" (subj() AS GeoPoint, ns AS LONG, clip() AS GeoPoint, nc AS LONG, out_() AS GeoPoint, cap AS LONG) AS LONG

' ── proiezioni e geodesia ─────────────────────────────────────────────────
' Web Mercator: GeoPoint(X = est metri, Y = nord metri) da lon/lat in gradi.
DECLARE FUNCTION PROJECT LIB "gmbgeo" ALIAS "ofx_geo_project" (lon AS DOUBLE, lat AS DOUBLE) AS GeoPoint
' Inversa: GeoPoint(X = lon, Y = lat) in gradi.
DECLARE FUNCTION UNPROJECT LIB "gmbgeo" ALIAS "ofx_geo_unproject" (x AS DOUBLE, y AS DOUBLE) AS GeoPoint
' Distanza geodesica in metri (sfera, R = 6378137).
DECLARE FUNCTION HAVERSINE LIB "gmbgeo" ALIAS "ofx_geo_haversine" (lon1 AS DOUBLE, lat1 AS DOUBLE, lon2 AS DOUBLE, lat2 AS DOUBLE) AS DOUBLE

' ── ellissoide WGS84, ECEF e frame locale ENU ──────────────────────────────
' Parametri dell'ellissoide WGS84 (a e b in metri, f schiacciamento, e2 = f(2-f)).
' HAVERSINE/PROJECT restano sulla SFERA (R = a): qui la geodesia ellissoidica,
' che serve al terreno (quote, tile, conversione fra datum e piano locale).
DECLARE FUNCTION WGS84A LIB "gmbgeo" ALIAS "ofx_geo_wgs84_a" () AS DOUBLE
DECLARE FUNCTION WGS84B LIB "gmbgeo" ALIAS "ofx_geo_wgs84_b" () AS DOUBLE
DECLARE FUNCTION WGS84F LIB "gmbgeo" ALIAS "ofx_geo_wgs84_f" () AS DOUBLE
DECLARE FUNCTION WGS84E2 LIB "gmbgeo" ALIAS "ofx_geo_wgs84_e2" () AS DOUBLE
' Geodetiche (lon, lat in gradi; quota in metri) -> ECEF in metri.
DECLARE FUNCTION GEODETICTOECEF LIB "gmbgeo" ALIAS "ofx_geo_geodetic_to_ecef" (lon AS DOUBLE, lat AS DOUBLE, alt AS DOUBLE) AS GeoPoint3
' Inversa: ECEF -> GeoPoint3 con X = lon, Y = lat (gradi), Z = quota (metri).
DECLARE FUNCTION ECEFTOGEODETIC LIB "gmbgeo" ALIAS "ofx_geo_ecef_to_geodetic" (x AS DOUBLE, y AS DOUBLE, z AS DOUBLE) AS GeoPoint3
' Frame ENU con origine sul punto geodetico: scrive in fr() quattro GeoPoint3 —
' fr(0) = origine in ECEF, fr(1) = est, fr(2) = nord, fr(3) = alto (versori
' unitari). Ritorna 0. L'array deve avere 4 elementi.
DECLARE NATIVE FUNCTION ENUFRAME LIB "gmbgeo" ALIAS "ofx_geo_enu_frame" (lon AS DOUBLE, lat AS DOUBLE, alt AS DOUBLE, fr() AS GeoPoint3) AS LONG
' ECEF -> est/nord/alto (metri) nel frame ENU con origine sul punto geodetico dato.
DECLARE FUNCTION ECEFTOENU LIB "gmbgeo" ALIAS "ofx_geo_ecef_to_enu" (lon AS DOUBLE, lat AS DOUBLE, alt AS DOUBLE, p AS GeoPoint3) AS GeoPoint3
' Est/nord/alto (metri) -> ECEF: inversa esatta della precedente.
DECLARE FUNCTION ENUTTOECEF LIB "gmbgeo" ALIAS "ofx_geo_enu_to_ecef" (lon AS DOUBLE, lat AS DOUBLE, alt AS DOUBLE, p AS GeoPoint3) AS GeoPoint3

' ── quadtree dei tile (modello TileKey/Profile) ────────────────────────────
' mode: 0 = profilo geodetico globale WGS84, 1 = profilo Web Mercator globale.
' La griglia ha 2^lod x 2^lod tile: `x` cresce verso EST, `y` cresce verso SUD
' (origine in alto a sinistra, come i tile XYZ). Gli extent sono in GRADI; la
' mapResolution e' in GRADI/pixel per il geodetico e in METRI/pixel all'equatore
' per Mercator. Child/genitore/vicino sono pura aritmetica di indici: la chiave
' torna in un array di 3 LONG (lod, x, y).
' 1 se (lod,x,y) sta nella griglia del profilo.
DECLARE FUNCTION TILEVALID LIB "gmbgeo" ALIAS "ofx_geo_tile_valid" (mode AS LONG, lod AS LONG, x AS LONG, y AS LONG) AS LONG
' Tile per lato al livello lod (2^lod); 0 se il livello supera il massimo (22).
DECLARE FUNCTION TILENUMTILES LIB "gmbgeo" ALIAS "ofx_geo_tile_num_tiles" (mode AS LONG, lod AS LONG) AS LONG
' Extent del tile in e() (4 double): minlon, minlat, maxlon, maxlat. 1 = scritto.
DECLARE NATIVE FUNCTION TILEEXTENT LIB "gmbgeo" ALIAS "ofx_geo_tile_extent" (mode AS LONG, lod AS LONG, x AS LONG, y AS LONG, e() AS DOUBLE) AS LONG
' Figlio: quadrant 0..3 (bit 0 = est, bit 1 = sud). out(0..2) = lod, x, y.
' 0 se quadrante non valido o se il figlio supererebbe il livello massimo (22).
DECLARE NATIVE FUNCTION TILECHILD LIB "gmbgeo" ALIAS "ofx_geo_tile_child" (mode AS LONG, lod AS LONG, x AS LONG, y AS LONG, quadrant AS LONG, out_() AS LONG) AS LONG
' Genitore (lod-1, x/2, y/2); 0 se il tile e' già al livello 0.
DECLARE NATIVE FUNCTION TILEPARENT LIB "gmbgeo" ALIAS "ofx_geo_tile_parent" (mode AS LONG, lod AS LONG, x AS LONG, y AS LONG, out_() AS LONG) AS LONG
' Vicino di (dx, dy) passi; 0 se uscirebbe dalla griglia (i bordi non si attraversano).
DECLARE NATIVE FUNCTION TILENEIGHBOR LIB "gmbgeo" ALIAS "ofx_geo_tile_neighbor" (mode AS LONG, lod AS LONG, x AS LONG, y AS LONG, dx AS LONG, dy AS LONG, out_() AS LONG) AS LONG
' Unità del profilo per pixel: gradi/pixel (geodetico) o metri/pixel (Mercatore).
DECLARE FUNCTION TILEMAPRES LIB "gmbgeo" ALIAS "ofx_geo_tile_map_res" (mode AS LONG, lod AS LONG, x AS LONG, y AS LONG) AS DOUBLE

' ── campo di altezza (heightfield) in memoria — handle 7501+ ──────────────
' Griglia n x n sull'extent [min_lon, max_lon] x [min_lat, max_lat] in GRADI;
' il nodo (i, j) ha `i` verso EST (longitudine) e `j` verso NORD (latitudine);
' l'indice piatto e' j*n+i (righe = latitudine), lo stesso ordine di un'immagine
' letta riga per riga. Quote in METRI sull'ellissoide WGS84. La quota fra i nodi
' e' BILINEARE sui quattro nodi della cella, bordo incluso; fuori dall'extent non
' c'e' quota (TERRAINVALID lo dice, TERRAINZ torna 0 e non inventa un valore).
' L'origine del frame ENU e' PER CAMPO (TERRAINORIGIN), come `SCENE TERRAIN
' ORIGIN` nella scena: TERRAINENU/TERRAINPOINTENU danno est, nord, alto in metri,
' quindi la curvatura terrestre sta gia' nella geometria del tile.
' Nuovo campo n x n (n >= 2, massimo 4096) con quote a 0; 0 = errore.
DECLARE FUNCTION TERRAINNEW LIB "gmbgeo" ALIAS "ofx_geo_terrain_new" (n AS LONG, min_lon AS DOUBLE, min_lat AS DOUBLE, max_lon AS DOUBLE, max_lat AS DOUBLE) AS LONG
DECLARE FUNCTION TERRAINFREE LIB "gmbgeo" ALIAS "ofx_geo_terrain_free" (h AS LONG) AS LONG
' Nodi per lato (0 se l'handle non e' valido).
DECLARE FUNCTION TERRAINNODES LIB "gmbgeo" ALIAS "ofx_geo_terrain_nodes" (h AS LONG) AS LONG
' Carica tutte le n*n quote dall'array piatto (indice j*n+i).
DECLARE NATIVE FUNCTION TERRAINLOAD LIB "gmbgeo" ALIAS "ofx_geo_terrain_load" (h AS LONG, z() AS DOUBLE) AS LONG
DECLARE FUNCTION TERRAINSETNODE LIB "gmbgeo" ALIAS "ofx_geo_terrain_set_node" (h AS LONG, i AS LONG, j AS LONG, z AS DOUBLE) AS LONG
DECLARE FUNCTION TERRAINNODE LIB "gmbgeo" ALIAS "ofx_geo_terrain_node" (h AS LONG, i AS LONG, j AS LONG) AS DOUBLE
' 1 se il punto geodetico e' dentro l'extent del campo.
DECLARE FUNCTION TERRAINVALID LIB "gmbgeo" ALIAS "ofx_geo_terrain_valid" (h AS LONG, lon AS DOUBLE, lat AS DOUBLE) AS LONG
' Quota bilineare in metri (0 fuori dall'extent: vedi TERRAINVALID).
DECLARE FUNCTION TERRAINZ LIB "gmbgeo" ALIAS "ofx_geo_terrain_z" (h AS LONG, lon AS DOUBLE, lat AS DOUBLE) AS DOUBLE
' Ancora del frame ENU del campo: lon, lat in gradi e quota in metri.
DECLARE FUNCTION TERRAINORIGIN LIB "gmbgeo" ALIAS "ofx_geo_terrain_origin" (h AS LONG, lon0 AS DOUBLE, lat0 AS DOUBLE, alt0 AS DOUBLE) AS LONG
' Nodo (i, j) -> est, nord, alto in metri nel frame ENU ancorato: out(0..2).
DECLARE NATIVE FUNCTION TERRAINENU LIB "gmbgeo" ALIAS "ofx_geo_terrain_enu" (h AS LONG, i AS LONG, j AS LONG, out_() AS DOUBLE) AS LONG
' Punto geodetico -> est, nord, alto (quota bilineare): out(0..2).
DECLARE NATIVE FUNCTION TERRAINPOINTENU LIB "gmbgeo" ALIAS "ofx_geo_terrain_point_enu" (h AS LONG, lon AS DOUBLE, lat AS DOUBLE, out_() AS DOUBLE) AS LONG

' ── overlay booleano di poligoni semplici (Greiner-Hormann) ────────────────
' op: 0 = intersezione, 1 = unione, 2 = differenza (A - B). Ritorna i vertici del
' risultato (0 = vuoto, -1 errore); poligoni non degeneri, anche non convessi.
DECLARE NATIVE FUNCTION OVERLAY LIB "gmbgeo" ALIAS "ofx_geo_overlay" (a() AS GeoPoint, na AS LONG, b() AS GeoPoint, nb AS LONG, out_() AS GeoPoint, cap AS LONG, op AS LONG) AS LONG

' ── spatial join: coppie (i,j) di poligoni che si intersezionano ──────────
' aoff/boff = offset (na+1, nb+1) nell'array piatto di GeoPoint: il poligono k è
' [off(k) .. off(k+1)). pairs() riceve 2*count indici; ritorna il numero di coppie.
DECLARE NATIVE FUNCTION SPATIALJOIN LIB "gmbgeo" ALIAS "ofx_geo_spatial_join" (a() AS GeoPoint, aoff() AS LONG, na AS LONG, b() AS GeoPoint, boff() AS LONG, nb AS LONG, pairs() AS LONG, cap AS LONG) AS LONG

' ── I/O GeoJSON / WKT ─────────────────────────────────────────────────────
' Parse in out() (cap vertici); info(0) = 1 se il poligono è chiuso. Ritorna n.
DECLARE NATIVE FUNCTION GEOJSONPARSE LIB "gmbgeo" ALIAS "ofx_geo_geojson_parse" (json AS STRING, out_() AS GeoPoint, cap AS LONG, info() AS LONG) AS LONG
DECLARE NATIVE FUNCTION WKTPARSE LIB "gmbgeo" ALIAS "ofx_geo_wkt_parse" (wkt AS STRING, out_() AS GeoPoint, cap AS LONG, info() AS LONG) AS LONG
' Scorciatoia POINT, per valore.
DECLARE FUNCTION WKTPOINT LIB "gmbgeo" ALIAS "ofx_geo_wkt_point" (wkt AS STRING) AS GeoPoint
' Serializzano (stringa gestita dal runtime: la copia avviene al ritorno).
DECLARE NATIVE FUNCTION GEOJSONWRITE LIB "gmbgeo" ALIAS "ofx_geo_geojson_write" (p() AS GeoPoint, n AS LONG, closed AS LONG) AS STRING
DECLARE NATIVE FUNCTION WKTWRITE LIB "gmbgeo" ALIAS "ofx_geo_wkt_write" (p() AS GeoPoint, n AS LONG, closed AS LONG) AS STRING

' ── indice spaziale a griglia uniforme — handle 7301+ ─────────────────────
DECLARE NATIVE FUNCTION GRIDNEW LIB "gmbgeo" ALIAS "ofx_geo_grid_new" (p() AS GeoPoint, n AS LONG, cell AS DOUBLE) AS LONG
' Indici dei punti nella finestra `box`; ritorna quanti.
DECLARE NATIVE FUNCTION GRIDQUERY LIB "gmbgeo" ALIAS "ofx_geo_grid_query" (h AS LONG, box AS GeoBox, idx() AS LONG, cap AS LONG) AS LONG
DECLARE FUNCTION GRIDFREE LIB "gmbgeo" ALIAS "ofx_geo_grid_free" (h AS LONG) AS LONG
