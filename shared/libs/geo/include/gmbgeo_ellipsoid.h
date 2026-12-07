/* SPDX-License-Identifier: LicenseRef-PUL-1.1
 * Copyright (c) 2026 Gaetano Minardi. Tutti i diritti riservati.
 * Licenza: Personal Use License (PUL) v1.1.
 *
 * gmbgeo_ellipsoid.h — estensione di gmbgeo: ellissoide di riferimento, conversione
 * geodetiche ↔ ECEF (Earth-Centered, Earth-Fixed) e frame locale ENU (East-North-Up).
 * Self-contained (C99 + libm). Estensione di questo pacchetto: `gmbgeo.h` resta la
 * copia dell'upstream, questo file contiene solo cio' che aggiungiamo noi.
 *
 * Convenzioni (le stesse della superficie BASIC, `GEO.*` in `geo.inc`):
 *   - longitudine/latitudine in GRADI (lat positiva a nord), quota in METRI sul
 *     geoide di riferimento (h = 0 e' la superficie dell'ellissoide);
 *   - coordinate ECEF e vettori ENU in METRI, terna destrorsa;
 *   - il frame ENU ha origine sul punto geodetico dato e assi UNITARI: `east`,
 *     `north`, `up` ruotano soltanto (la traslazione e' in `origin`).
 *
 * Un punto non valido e' solo un puntatore NULL: le funzioni ritornano 0 in quel
 * caso e -1 altrimenti non c'e' nulla da segnalare (lat/lon fuori range sono
 * accettati: la formula e' periodica in longitudine e simmetrica in latitudine).
 */
#ifndef GMBGEO_ELLIPSOID_H
#define GMBGEO_ELLIPSOID_H

#ifdef __cplusplus
extern "C" {
#endif

/* Ellissoide di riferimento: semi-asse maggiore `a`, semi-asse minore `b`,
 * schiacciamento `f` ed eccentricita' al quadrato `e2`. */
typedef struct {
    double a;
    double b;
    double f;
    double e2;
} geo_ellipsoid;

/* Punto/versore a tre componenti (ECEF oppure E/N/U a seconda del contesto). */
typedef struct {
    double x, y, z;
} geo_vec3;

/* Frame locale ENU: origine ECEF + i tre versori (est, nord, alto). */
typedef struct {
    geo_vec3 origin;
    geo_vec3 east;
    geo_vec3 north;
    geo_vec3 up;
} geo_frame;

/* Inizializza un ellissoide da semi-asse maggiore e schiacciamento INVERSO
 * (WGS84: a = 6378137.0, inv_f = 298.257223563). */
void geo_ellipsoid_init(geo_ellipsoid* e, double a, double inv_flattening);

/* Ellissoide WGS84 (riferimento statico, sola lettura). */
const geo_ellipsoid* geo_ellipsoid_wgs84(void);

/* Geodetiche (lon, lat in gradi; alt in metri) -> ECEF. 0 = ok, -1 = puntatore NULL. */
int geo_geodetic_to_ecef(const geo_ellipsoid* e, double lon_deg, double lat_deg,
                         double alt, geo_vec3* out);

/* ECEF -> geodetiche (lon, lat in gradi; alt in metri). Iterativo (Bowring
 * classico, punto fisso sulla latitudine), ~1e-13 rad in <= 8 iterazioni; ai poli
 * (p = 0) la longitudine e' 0 e la latitudine e' +/-90.
 * 0 = ok, -1 = puntatore NULL. */
int geo_ecef_to_geodetic(const geo_ellipsoid* e, const geo_vec3* p,
                         double* lon_deg, double* lat_deg, double* alt);

/* Frame ENU con origine sul punto geodetico (lon, lat, alt). 0 = ok, -1 = NULL. */
int geo_enu_frame(const geo_ellipsoid* e, double lon_deg, double lat_deg,
                  double alt, geo_frame* out);

/* ECEF -> ENU nel frame dato: componente est, nord, alto (metri). 0 = ok, -1 = NULL. */
int geo_ecef_to_enu(const geo_frame* f, const geo_vec3* p, geo_vec3* out);

/* ENU (est, nord, alto in metri) -> ECEF, inversa esatta della precedente. */
int geo_enu_to_ecef(const geo_frame* f, const geo_vec3* p, geo_vec3* out);

#ifdef __cplusplus
}
#endif
#endif /* GMBGEO_ELLIPSOID_H */
