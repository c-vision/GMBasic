/* gmb_speed_ffi.c — adattatori FFI per il namespace SPEED.
 *
 * PERCHÉ. Le funzioni SPEED (`INFO`, `SETDURABILITY`, `VALIDATE`, `EOF`, …) erano
 * builtin: IL/PCode le implementavano in C# sul motore managed, VM/C e C99Native
 * in C. Ora il motore è UNO (`gmb_db_speed_*` in libgmb_db, vedi
 * `Basic.Databases.Speed.NativeSpeed`), quindi le funzioni diventano FFI
 * (`shared/include/speed.inc`) sulla STESSA dylib: comandi e funzioni vedono lo
 * stesso database/cursore (§0bis, una istanza per processo).
 *
 * PONTE. Tutte queste funzioni operano sul database SPEED CORRENTE
 * (`gmb_db_current_speed()`), come fanno VM/C e C99Native: l'alias è accettato
 * per compatibilità di firma. BIT = -1/0 (convenzione delle 4 gambe).
 */
#include "gmb_db.h"
#include "gmb_runtime.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_MSC_VER)
#define GMB_SPD_TLS __declspec(thread)
#else
#define GMB_SPD_TLS __thread
#endif

static GMB_SPD_TLS char* g_spd_buf;
static GMB_SPD_TLS size_t g_spd_cap;

/* Copia una stringa nel buffer per-thread (vale fino alla chiamata successiva
 * sullo stesso thread) e ne libera l'originale. */
static const char* spd_ret(char* s)
{
    size_t n = s ? strlen(s) : 0;
    if (n + 1 > g_spd_cap)
    {
        char* nb = (char*)realloc(g_spd_buf, n + 1);
        if (!nb) { free(s); return ""; }
        g_spd_buf = nb;
        g_spd_cap = n + 1;
    }
    if (n) memcpy(g_spd_buf, s, n);
    g_spd_buf[n] = 0;
    free(s);
    return g_spd_buf;
}

/* gmb_string_t (stringa runtime) → buffer TLS, liberando la stringa runtime. */
static const char* spd_ret_str(gmb_string_t s)
{
    char* copy = strdup(s.data ? s.data : "");
    gmb_string_free(&s);
    return spd_ret(copy);
}

/* SPEED.INFO() → riepilogo JSON dello stato del database corrente. */
const char* ofx_speed_info(void)
{
    return spd_ret_str(gmb_db_speed_info_str(gmb_db_current_speed()));
}

/* SPEED.SETDURABILITY(mode) → modalità applicata ("Full"/"Buffered"). */
const char* ofx_speed_setdurability(const char* mode)
{
    return spd_ret_str(gmb_db_speed_set_durability_str(gmb_db_current_speed(), mode ? mode : ""));
}

/* SPEED.FLUSHDURABILITY() → -1 (BIT vero) se il fsync è riuscito. */
int ofx_speed_flushdurability(void)
{
    return gmb_db_speed_flush_durability(gmb_db_current_speed()) == GMB_DB_OK ? -1 : 0;
}

/* SPEED.BEGINGROUPCOMMIT() → -1 se il group-commit è iniziato. */
int ofx_speed_begingroupcommit(void)
{
    return gmb_db_speed_begin_group_commit(gmb_db_current_speed()) == GMB_DB_OK ? -1 : 0;
}

/* SPEED.ENDGROUPCOMMIT() → -1 se il group-commit è stato chiuso. */
int ofx_speed_endgroupcommit(void)
{
    return gmb_db_speed_end_group_commit(gmb_db_current_speed()) == GMB_DB_OK ? -1 : 0;
}

/* SPEED.VALIDATE() → -1 se il database è integro (controllo sempre completo:
 * il flag "full" delle varianti di ariità è informativo, come in C99Native). */
/* Handle del database per alias ("" = corrente). */
static int64_t spd_db_handle(const char* alias)
{
    int64_t h;
    if (alias && alias[0]) {
        h = gmb_db_speed_db_by_alias(alias);
        if (h > 0) return h;
    }
    return gmb_db_current_speed();
}

int ofx_speed_validate(void)
{
    return gmb_db_speed_validate(gmb_db_current_speed(), NULL, 0) == GMB_DB_OK ? -1 : 0;
}

/* VALIDATE(<arg>): l'argomento può essere un ALIAS di database oppure il flag `full`
 * (-1/1/TRUE scritti come numero: il linguaggio ammette overload solo per ARITÀ, quindi
 * `VALIDATE(-1)` arriva qui come stringa "-1"). Alias → valida QUEL database (prima
 * l'argomento era ignorato); flag → scansione completa sul database corrente. */
int ofx_speed_validate_db(const char* alias)
{
    int64_t h;
    if (alias && alias[0]) {
        int i, numeric = 1;
        for (i = 0; alias[i]; i++) {
            char c = alias[i];
            if (!(c >= '0' && c <= '9') && c != '-' && c != '+' && c != '.' && c != ' ') { numeric = 0; break; }
        }
        if (numeric) return gmb_db_speed_validate_full(gmb_db_current_speed(), NULL, 0) == GMB_DB_OK ? -1 : 0;
    }
    h = spd_db_handle(alias);
    return gmb_db_speed_validate(h, NULL, 0) == GMB_DB_OK ? -1 : 0;
}

/* VALIDATE(alias, full). */
int ofx_speed_validate_db_full(const char* alias)
{
    return gmb_db_speed_validate_full(spd_db_handle(alias), NULL, 0) == GMB_DB_OK ? -1 : 0;
}

/* SPEED.EOF([alias]) → -1 se il cursore è oltre l'ultimo record.
 * L'alias risolve la tabella (come GO/GET); senza alias si usa la tabella
 * corrente del database. */
int ofx_speed_eof(const char* alias)
{
    /* L'alias va risolto PRIMA di leggere l'handle: la risoluzione commuta il database
     * corrente su quello che possiede la tabella. Con l'ordine inverso, con due database
     * aperti, si interrogava l'ULTIMO aperto (DbSpeedFullTests: `SPEED.EOF` "no" su
     * VM/C e C99Native contro "si" su IL/PCode). */
    int tableId = (alias && alias[0]) ? gmb_db_speed_table_by_alias(alias) : -1;
    int64_t h = gmb_db_current_speed();
    if (tableId < 0) tableId = gmb_db_speed_curtable(h);
    return gmb_db_speed_eof(h, tableId) ? -1 : 0;
}
