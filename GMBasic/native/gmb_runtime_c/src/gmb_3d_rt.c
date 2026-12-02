/* gmb_3d_rt.c — sonda di IDENTITÀ dell'immagine del runtime (una sola copia).
 *
 * `gmb_3d` è una dylib che NON porta con sé il runtime: i simboli `gmb_*` che usa
 * (GPM, valori, JSON, present) si risolvono a load-time contro l'eseguibile host
 * (`-undefined dynamic_lookup` su Mach-O, `--allow-shlib-undefined` su ELF) e
 * l'host li esporta grazie a `-export_dynamic` (INTERFACE di gmb_runtime).
 *
 * Il 2026-11-29 il target linkava anche `libgmb_runtime.a`: la dylib si ritrovava
 * una SECONDA copia di gmb_c99gpm.c (`gmb_cur`, `g_parks`) e di gmb_graphics.c,
 * quindi host e dylib vedevano due stati diversi — E_BUSY al secondo task, claim
 * vivo dopo END del non-proprietario, park 0 su WORLD LOAD.
 *
 * Questa sonda rende quel difetto OSSERVABILE: restituisce l'indirizzo con cui
 * QUESTA immagine ha risolto due funzioni che portano stato globale del GPM.
 * L'oracolo confronta i due valori con i propri: uguali = una sola immagine;
 * diversi = è tornata la copia doppia. Non tocca stato e non alloca.
 */
#include "gmb_3d.h"
#include "gmb_c99gpm.h"

#include <stddef.h>

const void* gmb_3d_runtime_fn(int which)
{
    switch (which)
    {
        case 0:  return (const void*)&gmb_c99gpm_active;  /* g_gpm_active   */
        case 1:  return (const void*)&gmb_cur;            /* task corrente  */
        default: return NULL;
    }
}
