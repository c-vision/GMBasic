/* gmb_3d_terrain_mesh.h — P10.4: lo spazio MESH del terreno (morphing e skirts).
 *
 * Perché a parte: la quota è GEOGRAFIA (la calcola `gmbgeo`), il vertice della
 * scena è `gmb_3d_*`; fra i due c'è la mesh — il delta di morph fra la quota
 * propria e quella del genitore, il fattore quantizzato e l'anello di bordo delle
 * skirts. Sono formule di mesh: qui NON si campiona il campo, non si tocca la
 * scena e non si include `gmbgeo.h` (§P10.4.4: entra `z[]`, escono delta e indici).
 */
#ifndef GMB_3D_TERRAIN_MESH_H
#define GMB_3D_TERRAIN_MESH_H

/* `dz[(j·n+i)] = quota del GENITORE − quota propria` nel nodo (i,j) della
 * griglia n×n del figlio. La superficie del genitore è il bilineare sui SUOI
 * nodi, che cadono sugli indici PARI della griglia del figlio (32 celle, genitore
 * a passo doppio): indice pari = quota propria, dispari = media dei due vicini,
 * entrambi dispari = media dei quattro angoli della cella del genitore. */
void gmb_terrain_morph_dz(const double* own, int n, double* dz);

/* Quota da disegnare nel nodo: `own + (1−t)·dz`. t=1 → quota propria, t=0 →
 * quota del genitore (esatta: `own + (parent−own)`). */
double gmb_terrain_morph_z(double own, double dz, double t);

/* Fattore automatico del morph dalla SSE del tile e dal target: 0 sotto
 * `target/2` (forma del genitore), 1 dal target in su (forma propria), lineare
 * in mezzo e QUANTIZZATO a `steps` passi (un vertice si riscrive solo al cambio
 * di passo). */
double gmb_terrain_morph_frac(double sse, double target, int steps);

/* Anello di bordo di una griglia n×n, in senso ANTIORARIO visto dall'alto (x=est,
 * z=nord): sud, est, nord, ovest, angoli una volta sola — `4·(n−1)` indici.
 * Scrive al massimo `cap` indici e ritorna quanti ne ha scritti (0 = cap corto). */
int gmb_terrain_skirt_ring(int n, int* ring, int cap);

#endif /* GMB_3D_TERRAIN_MESH_H */
