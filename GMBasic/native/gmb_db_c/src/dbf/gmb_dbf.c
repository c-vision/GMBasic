/* FILE: gmb_dbf.c — ABI gmb_db_dbf_* delega a DbfEngine (port 1:1) */
#include "gmb_db_internal.h"
#include "gmb_runtime.h"
#include "gmb_db_port.h"

/* Default path per i file DBF aperti con percorso relativo (parita' C# DbfSetDefaultPath). */
static char g_dbf_default_path[1024] = "";
/* SET DELETED / SET EXACT / SET NEAR / SET UNIQUE sono impostazioni GLOBALI di sessione
 * (Clipper): valgono per TUTTE le aree, comprese quelle aperte dopo il SET. */
static int g_dbf_set_deleted_on = 0;
static int g_dbf_set_exact_on = 0;
static int g_dbf_set_near_on = 0;
static int g_dbf_set_unique_on = 0;
void gmb_dbf_resolve_path(const char* path, char* out, int cap);

static int dbf_parse_fields(const char* defs, DbfField* fields, int* nfields)
{
    char parts[GMB_DB_MAX_FIELDS][256];
    int n = gmb_db_split_csv(defs, parts, GMB_DB_MAX_FIELDS);
    int i;
    *nfields = 0;
    if (n <= 0) return GMB_DB_ERR;
    for (i = 0; i < n; i++) {
        /* name deve contenere l'INTERO nome: con name[12]/ni<10 un nome >10 char
         * ("Descrizione") veniva troncato lasciando `p` sull'11° carattere, letto come
         * TYPE-CODE → campo con tipo/lunghezza sbagliati (header DBF corrotto). */
        char name[64];
        char type = 'C';
        int len = 10, dec = 0;
        const char* p = parts[i];
        int ni = 0;
        memset(name, 0, sizeof(name));
        while (*p && *p != ':' && ni < (int)sizeof(name) - 1)
            name[ni++] = (char)toupper((unsigned char)*p++);
        if (*p == ':') p++;
        if (*p) type = (char)toupper((unsigned char)*p++);
        if (*p == ':') p++;
        if (*p) len = atoi(p);
        while (*p && *p != ':') p++;
        if (*p == ':') dec = atoi(p + 1);
        if (len <= 0 || len > 255) len = 10;
        /* CURRENCY DBF = 8 byte (i64 scalato ×10000, `fp_parse_currency`/WriteCurrency).
         * Lo schema emette Y:16 (CURRENCY ISAM = decimal .NET 16 byte): forzare 8 qui. */
        if (type == 'Y') len = 8;
        fields[*nfields] = DbfField_Create(name, (uint8_t)type, (uint8_t)len, (uint8_t)dec);
        (*nfields)++;
    }
    return GMB_DB_OK;
}

/* Un campo e' NASCOSTO se e' la colonna di sistema VFP _NullFlags (tipo '0', flag 0x01):
 * non fa parte dello schema visibile ma occupa byte nel record (bitmap dei NULL). */
static int dbf_field_is_system(const DbfField* f)
{
    if (!f) return 0;
    if (f->Type == '0') return 1;
    if ((f->Flags & DBF_FIELD_FLAG_SYSTEM)
        && strcasecmp(f->Name, "_NullFlags") == 0) return 1;
    return 0;
}

static void dbf_cache_meta(gmb_handle_t* hh)
{
    DbfEngine* e = hh->u.dbf.engine;
    const DbfHeader* hdr;
    const DbfField* fields;
    int n = 0, i, visible = 0, nullable = 0, vbit = 0;
    unsigned int off = 0;
    if (!e) return;
    hdr = DbfEngine_GetHeader(e);
    fields = DbfEngine_GetFields(e, &n);
    hh->u.dbf.version = hdr ? hdr->VersionByte : 0;
    hh->u.dbf.rec_count = hdr ? hdr->NumberOfRecords : 0;
    hh->u.dbf.header_len = hdr ? hdr->HeaderLength : 0;
    hh->u.dbf.rec_len = hdr ? hdr->RecordLength : 0;
    hh->u.dbf.null_flags_present = 0;
    hh->u.dbf.null_flags_offset = 0;
    hh->u.dbf.null_flags_len = 0;
    hh->u.dbf.nullable_count = 0;
    for (i = 0; i < n; i++) {
        unsigned int fieldOff = off;
        off += fields[i].Length;
        if (dbf_field_is_system(&fields[i])) {
            /* _NullFlags: bitmap alla fine del record (payload-relative). */
            hh->u.dbf.null_flags_present = 1;
            hh->u.dbf.null_flags_offset = (int)fieldOff;
            hh->u.dbf.null_flags_len = fields[i].Length;
            continue;
        }
        if (visible >= GMB_DB_MAX_FIELDS) continue;
        {
            gmb_dbf_field_t* f = &hh->u.dbf.fields[visible];
            memset(f, 0, sizeof(*f));
            memcpy(f->name, fields[i].Name, 11);
            f->type = (char)fields[i].Type;
            f->length = fields[i].Length;
            f->decimals = fields[i].DecimalCount;
            f->offset = fieldOff;
            f->flags = fields[i].Flags;
            f->nullable = (fields[i].Flags & DBF_FIELD_FLAG_NULLABLE) ? 1 : 0;
            f->null_bit = -1;
            f->varlen_bit = -1;
            /* VFP: i bit "varlength" di V/Q precedono i bit NULL, nell'ordine fisico.
             * Per un V/Q nullable il bit NULL segue il suo bit varlength. */
            if (f->type == 'V' || f->type == 'Q') f->varlen_bit = vbit++;
            if (f->nullable) {
                f->null_bit = vbit++;
                nullable++;
                hh->u.dbf.nullable_count++;
            }
            f->autoinc_next = fields[i].AutoIncrementNext;
            f->autoinc_step = fields[i].AutoIncrementStep ? fields[i].AutoIncrementStep : 1;
            f->engine_index = i;
            visible++;
        }
    }
    hh->u.dbf.field_count = visible;
}

void gmb_dbf_sync(gmb_handle_t* hh)
{
    DbfEngine* e;
    const DbfHeader* hdr;
    if (!hh || !hh->u.dbf.engine) return;
    e = hh->u.dbf.engine;
    hdr = DbfEngine_GetHeader(e);
    hh->u.dbf.recno = DbfEngine_GetCurrentRecordNumber(e);
    hh->u.dbf.eof = DbfEngine_get_Eof(e);
    hh->u.dbf.bof = DbfEngine_get_Bof(e);
    hh->u.dbf.found = DbfEngine_get_Found(e);
    if (hdr) hh->u.dbf.rec_count = hdr->NumberOfRecords;
}

/* CREATE crea il file E lo APRE (come il C#: `g_dbf_wa = gmb_db_dbf_create(path, defs)`
 * nell'emitter emitter C#). Ritorna l'handle (>=0) o -1: prima ritornava uno STATO e non
 * apriva nulla → dopo il CREATE l'area corrente non esisteva (DBF APPEND/… fallivano).
 * L'apertura imposta anche l'area corrente (gmb_db_set_current_dbf dentro gmb_db_dbf_open). */
int64_t gmb_db_dbf_create(const char* path, const char* field_defs)
{
    DbfField fields[GMB_DB_MAX_FIELDS];
    int nfields = 0;
    char resolved[1024];
    if (!path || dbf_parse_fields(field_defs, fields, &nfields) != GMB_DB_OK) {
        gmb_db_set_err("invalid field defs");
        return -1;
    }
    gmb_dbf_resolve_path(path, resolved, (int)sizeof(resolved));
    if (DbfFile_CreateNew(resolved, "windows-1252", fields, nfields) != GMB_DB_OK) {
        gmb_db_set_err("cannot create dbf");
        return -1;
    }
    return gmb_db_dbf_open(resolved);
}

int gmb_db_dbf_set_default_path(const char* path)
{
    if (!path) { g_dbf_default_path[0] = 0; return GMB_DB_OK; }
    snprintf(g_dbf_default_path, sizeof(g_dbf_default_path), "%s", path);
    return GMB_DB_OK;
}

/* Risolve un percorso: se relativo e c'e' un default path, lo antepone. */
void gmb_dbf_resolve_path(const char* path, char* out, int cap)
{
    if (path && *path && g_dbf_default_path[0]
        && !strchr(path, '/') && !strchr(path, '\\'))
    {
        snprintf(out, cap, "%s/%s", g_dbf_default_path, path);
    }
    else
    {
        snprintf(out, cap, "%s", path ? path : "");
    }
}

/* Assegna il primo numero d'area 1-based libero fra le aree DBF aperte (ordine di
 * apertura, come IL/PCode). Le aree DBF della VM/C/C99 vivono qui, non nel RDD. */
static int dbf_area_alloc(void)
{
    for (int a = 1; a < GMB_DB_MAX_HANDLES; a++) {
        int used = 0;
        for (int64_t i = 1; i < GMB_DB_MAX_HANDLES; i++) {
            if (g_handles[i].kind != GMB_H_DBF) continue;
            if (g_handles[i].u.dbf.area == a) { used = 1; break; }
        }
        if (!used) return a;
    }
    return 0;
}

int64_t gmb_db_dbf_open(const char* path)
{
    int64_t h;
    gmb_handle_t* hh;
    if (!path) {
        gmb_db_set_err("null path");
        return -1;
    }
    char resolved[1024];
    {
        /* Prima apertura della sessione (nessuna area DBF aperta): le impostazioni
         * GLOBALI ripartono dai default Clipper. Servono a non "ereditare" SET DELETED/
         * EXACT/NEAR/UNIQUE da un'esecuzione precedente nello stesso processo (harness
         * IL/PCode/VM che esegue piu' programmi di fila). */
        int i, any = 0;
        for (i = 1; i < GMB_DB_MAX_HANDLES; i++)
            if (g_handles[i].kind == GMB_H_DBF) { any = 1; break; }
        if (!any) {
            g_dbf_set_deleted_on = 0;
            g_dbf_set_exact_on = 0;
            g_dbf_set_near_on = 0;
            g_dbf_set_unique_on = 0;
        }
    }
    gmb_dbf_resolve_path(path, resolved, (int)sizeof(resolved));
    h = gmb_db_alloc(GMB_H_DBF);
    if (h < 0) return -1;
    hh = &g_handles[h];
    hh->u.dbf.area = 0;
    strncpy(hh->u.dbf.path, resolved, sizeof(hh->u.dbf.path) - 1);
    hh->u.dbf.fp = NULL;
    hh->u.dbf.engine = DbfEngine_New(resolved, NULL, 0, 1, LockingStrategy_IntraProcess);
    if (!hh->u.dbf.engine) {
        hh->kind = GMB_H_FREE;
        gmb_db_set_err("cannot open dbf");
        
        return -1;
    }
    /* Nuova area: eredita le impostazioni GLOBALI di sessione (SET DELETED/EXACT/NEAR/
     * UNIQUE valgono anche per le aree aperte DOPO il comando). */
    DbfEngine_SetDeleted(hh->u.dbf.engine, g_dbf_set_deleted_on);
    DbfEngine_SetExact(hh->u.dbf.engine, g_dbf_set_exact_on);
    (void)DbfEngine_SetNear(hh->u.dbf.engine, g_dbf_set_near_on);
    hh->u.dbf.deleted_on = g_dbf_set_deleted_on;
    hh->u.dbf.unique_index = g_dbf_set_unique_on;
    dbf_cache_meta(hh);
    hh->u.dbf.area = dbf_area_alloc();
    /* Apertura: il cursore va sul PRIMO record (parity IL/PCode/VM: dopo un USE BOF è
     * falso e RECNO vale 1). Prima restava recno=0/bof=1 → "bof_iniziale" si invece di no
     * (§ MiniTests/dbf/dbf_state.bas). */
    if (hh->u.dbf.rec_count > 0) DbfEngine_GoTop(hh->u.dbf.engine);
    gmb_dbf_sync(hh);
    /* L'area APERTA diventa quella CORRENTE: senza questa riga un DBF USE dopo un DBF CLOSE
     * lasciava gmb_db_current_dbf() sull'handle CHIUSO → USED/RECSIZE/FIELDNAME/RECNO
     * davano 0/-1/"" (il "gap del reopen" documentato in MiniTests/dbf/dbf_state.bas: la VM/C
     * lo mascherava col proprio layer alias, C99 e C99Native no). */
    gmb_db_set_current_dbf(h);
    return h;
}

int gmb_db_dbf_close(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh) return GMB_DB_ERR;
    if (hh->u.dbf.engine) {
        DbfEngine_Dispose(hh->u.dbf.engine);
        hh->u.dbf.engine = NULL;
    }
    if (hh->u.dbf.fp) {
        fclose(hh->u.dbf.fp);
        hh->u.dbf.fp = NULL;
    }
    free(hh->u.dbf.idx);
    hh->u.dbf.idx = NULL;
    free(hh->u.dbf.locate_cond);
    hh->u.dbf.locate_cond = NULL;
    hh->u.dbf.area = 0;
    hh->kind = GMB_H_FREE;
    /* Se questa ERA l'area corrente, torna a un'altra area DBF aperta: senza, i comandi
     * area-correnti successivi (es. DBF AGGREGATE dopo DBF CLOSE di un'area temporanea) non
     * trovano l'area (g_last_dbf sull'handle chiuso). Parità C# (DataSession.Unregister). */
    gmb_db_dbf_after_close(h);
    return GMB_DB_OK;
}

int gmb_db_dbf_gotop(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    /* GO TOP con SET DELETED ON / filtro attivo: il cursore va sul primo record
     * VISIBILE (come GoTopInternal); prima usava GoTop fisico e il DO WHILE
     * mostrava un record cancellato (parità IL). */
    DbfEngine_GoTopInternal(hh->u.dbf.engine);
    gmb_dbf_sync(hh);
        gmb_db_dbf_sync_relations(h);
return GMB_DB_OK;
}

int gmb_db_dbf_gobottom(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    DbfEngine_GoBottom(hh->u.dbf.engine);
    gmb_dbf_sync(hh);
        gmb_db_dbf_sync_relations(h);
return GMB_DB_OK;
}

int gmb_db_dbf_go(int64_t h, int recno)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_PositionAtRecord(hh->u.dbf.engine, recno) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
        gmb_db_dbf_sync_relations(h);
return GMB_DB_OK;
}

int gmb_db_dbf_skip(int64_t h, int n)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    DbfEngine_Skip(hh->u.dbf.engine, n);
    gmb_dbf_sync(hh);
        gmb_db_dbf_sync_relations(h);
return GMB_DB_OK;
}

int gmb_db_dbf_eof(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.eof : 1;
}

int gmb_db_dbf_bof(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.bof : 1;
}

int gmb_db_dbf_found(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.found : 0;
}

int gmb_db_dbf_recno(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.recno : 0;
}

int gmb_db_dbf_lastrec(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? (int)hh->u.dbf.rec_count : 0;
}

int gmb_db_dbf_deleted(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return 0;
    return DbfEngine_IsCurrentRecordDeleted(hh->u.dbf.engine);
}

int gmb_db_dbf_field_count(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.field_count : 0;
}

/* RECSIZE: somma delle lunghezze dei campi, stessa semantica di C99 C#/PCode (senza il
 * byte di flag cancellazione). Prima la VM/C non la implementava (§ dbf_state.bas). */
/* LOOKUP(returnField, searchExpr, searchField [, area]) sul layer DBF: scan del primo record
 * in cui searchField == searchExpr, poi lettura di returnField (stringa vuota se non trovato).
 * Serve alla VM/C: il layer RDD ha gmb_rdd_locate, ma un'area aperta con DBF USE vive QUI
 * (§ MiniTests/dbf/dbf_lock_filter.bas). */
/* LOOKUP con risultato su HEAP (malloc, liberare con free): il campo restituito puo' essere
 * un MEMO o una stringa lunga, quindi niente buffer fisso. Ritorna NULL se i campi non
 * esistono; stringa vuota se nessun record corrisponde. */
static char* dbf_lookup_alloc(int64_t h, const char* retField, const char* searchVal, const char* searchField)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int i, sf = -1, rf = -1, found = 0;
    if (!hh || !hh->u.dbf.engine || !retField || !searchField) return NULL;
    for (i = 0; i < hh->u.dbf.field_count; i++) {
        if (strcasecmp(hh->u.dbf.fields[i].name, searchField) == 0) sf = i;
        if (strcasecmp(hh->u.dbf.fields[i].name, retField) == 0) rf = i;
    }
    if (sf < 0 || rf < 0) return NULL;
    gmb_db_dbf_gotop(h);
    for (i = 0; i < hh->u.dbf.rec_count; i++) {
        char* buf = gmb_db_dbf_get_field_alloc(h, sf);
        if (buf) {
            /* I campi DBF sono padded a destra: si confrontano TRIMMATI (parity engine C#). */
            size_t bl = strlen(buf);
            const char* sv = searchVal ? searchVal : "";
            while (bl > 0 && buf[bl - 1] == ' ') buf[--bl] = 0;
            if (strcasecmp(buf, sv) == 0) { free(buf); found = 1; break; }
            free(buf);
        }
        gmb_db_dbf_skip(h, 1);
    }
    if (found) return gmb_db_dbf_get_field_alloc(h, rf);
    {
        char* empty = (char*)malloc(1);
        if (empty) empty[0] = 0;
        return empty;
    }
}

int gmb_db_dbf_lookup(int64_t h, const char* retField, const char* searchVal, const char* searchField, char* out, int cap)
{
    char* text;
    if (!out || cap <= 0) return GMB_DB_ERR;
    out[0] = 0;
    text = dbf_lookup_alloc(h, retField, searchVal, searchField);
    if (!text) return GMB_DB_ERR;
    snprintf(out, (size_t)cap, "%s", text);
    free(text);
    return GMB_DB_OK;
}

char* gmb_db_dbf_lookup_alloc(int64_t h, const char* retField, const char* searchVal, const char* searchField)
{
    return dbf_lookup_alloc(h, retField, searchVal, searchField);
}

int gmb_db_dbf_record_size(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int i, sum = 0;
    if (!hh) return GMB_DB_ERR;
    for (i = 0; i < hh->u.dbf.field_count; i++) sum += hh->u.dbf.fields[i].length;
    return sum;
}

int gmb_db_dbf_field_name(int64_t h, int idx, char* buf, int cap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || idx < 0 || idx >= hh->u.dbf.field_count || !buf || cap <= 0) return GMB_DB_ERR;
    strncpy(buf, hh->u.dbf.fields[idx].name, (size_t)cap - 1);
    buf[cap - 1] = 0;
    gmb_db_trim_field(buf);
    return GMB_DB_OK;
}

/* Tipo del campo DBF i-esimo ('C'/'N'/'F'/'L'/'D'/'M'... o 0/err). Per il record-scope
 * EVAL: permette di costruire un gmb_val_t con il tipo giusto (numerico vs stringa). */
/* Lunghezza in byte del campo i-esimo (0 = errore). */
int gmb_db_dbf_field_length(int64_t h, int idx)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || idx < 0 || idx >= hh->u.dbf.field_count) return 0;
    return (int)hh->u.dbf.fields[idx].length;
}

/* Decimali dichiarati del campo i-esimo (0 = nessuno / errore). */
int gmb_db_dbf_field_decimals(int64_t h, int idx)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || idx < 0 || idx >= hh->u.dbf.field_count) return 0;
    return (int)hh->u.dbf.fields[idx].decimals;
}

int gmb_db_dbf_field_type(int64_t h, int idx)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || idx < 0 || idx >= hh->u.dbf.field_count) return 0;
    return (int)hh->u.dbf.fields[idx].type;
}

/* Bit del campo nel bitmap VFP _NullFlags (record grezzo: [0] = delete flag). */
static int dbf_field_null_bit(gmb_handle_t* hh, int idx)
{
    if (!hh || idx < 0 || idx >= hh->u.dbf.field_count) return -1;
    return hh->u.dbf.fields[idx].nullable ? hh->u.dbf.fields[idx].null_bit : -1;
}

/* Bit `bit` del bitmap _NullFlags nel record GREZZO (include il delete flag a [0]). */
static int dbf_record_bit(gmb_handle_t* hh, const uint8_t* rec, int bit)
{
    int off;
    if (bit < 0 || !hh->u.dbf.null_flags_present) return 0;
    off = 1 + hh->u.dbf.null_flags_offset + bit / 8;
    if (off < 0 || off >= (int)hh->u.dbf.rec_len) return 0;
    return (rec[off] >> (bit % 8)) & 1;
}

static int dbf_record_field_is_null(gmb_handle_t* hh, const uint8_t* rec, int idx)
{
    return dbf_record_bit(hh, rec, dbf_field_null_bit(hh, idx));
}

/* `rec` include il byte di delete (record grezzo letto da DbfFile). */
static void dbf_record_set_null(gmb_handle_t* hh, uint8_t* rec, int idx, int isNull)
{
    int bit = dbf_field_null_bit(hh, idx);
    int off;
    if (bit < 0 || !hh->u.dbf.null_flags_present) return;
    off = 1 + hh->u.dbf.null_flags_offset + bit / 8;
    if (off < 0 || off >= (int)hh->u.dbf.rec_len) return;
    if (isNull) rec[off] |= (uint8_t)(1u << (bit % 8));
    else rec[off] &= (uint8_t)~(1u << (bit % 8));
}

/* `payload` NON include il byte di delete (buffer di APPEND): offset diretto. */
/* Bit nel PAYLOAD (senza delete flag). */
static void dbf_payload_set_bit(gmb_handle_t* hh, uint8_t* payload, int bit, int on)
{
    int off;
    if (bit < 0 || !hh->u.dbf.null_flags_present) return;
    off = hh->u.dbf.null_flags_offset + bit / 8;
    if (off < 0 || off >= (int)hh->u.dbf.rec_len - 1) return;
    if (on) payload[off] |= (uint8_t)(1u << (bit % 8));
    else payload[off] &= (uint8_t)~(1u << (bit % 8));
}

static void dbf_payload_set_null(gmb_handle_t* hh, uint8_t* payload, int idx, int isNull)
{
    dbf_payload_set_bit(hh, payload, dbf_field_null_bit(hh, idx), isNull);
}

/* Testo COMPLETO del campo i-esimo su HEAP (niente tetto 4096 sul record ne' 255 sul
 * valore). La capacita' si ricava dal MEMO quando il campo e' M/G (il contenuto vive nel
 * .dbt/.fpt), altrimenti dalla lunghezza dichiarata del campo (i formattatori di
 * date/valute ci stanno abbondantemente). Ritorna NULL in errore; liberare con free. */
static char* dbf_field_text_alloc(gmb_handle_t* hh, int idx)
{
    uint8_t* rec;
    gmb_dbf_field_t* f;
    DbfField df;
    MemoFile* memo;
    DbfFile* dbf;
    char* out;
    int isDeleted = 0;
    int cap = 256;
    if (!hh || !hh->u.dbf.engine || idx < 0 || idx >= hh->u.dbf.field_count) return NULL;
    if (hh->u.dbf.rec_len == 0) return NULL;
    dbf = DbfEngine_get_DbfFile(hh->u.dbf.engine);
    if (!dbf) return NULL;
    rec = (uint8_t*)malloc(hh->u.dbf.rec_len);
    if (!rec) return NULL;
    if (DbfFile_ReadRawRecordInto(dbf, hh->u.dbf.recno, rec, (int)hh->u.dbf.rec_len, &isDeleted) != GMB_DB_OK) {
        free(rec);
        return NULL;
    }
    f = &hh->u.dbf.fields[idx];
    /* VFP NULL: il valore e' assente; la proiezione testuale e' vuota (la lettura
     * tipizzata restituisce NIL, vedi gmb_db_dbf_field_val_name). */
    if (dbf_record_field_is_null(hh, rec, idx)) {
        out = (char*)malloc(1);
        if (!out) { free(rec); return NULL; }
        out[0] = 0;
        free(rec);
        return out;
    }
    /* VFP Varchar/Varbinary (0x32/0x42): se il bit "varlength" e' 1, l'ultimo byte del
     * campo e' la lunghezza effettiva; se e' 0 l'intero campo e' dato (nessun byte di
     * lunghezza). Si legge ESATTAMENTE la lunghezza effettiva. */
    if ((f->type == 'V' || f->type == 'Q') && f->varlen_bit >= 0) {
        int eff = (int)f->length;
        if (dbf_record_bit(hh, rec, f->varlen_bit)) {
            int last = rec[1 + f->offset + f->length - 1];
            if (last < 0) last = 0;
            if (last > (int)f->length - 1) last = (int)f->length - 1;
            eff = last;
            out = (char*)malloc((size_t)eff + 1);
            if (!out) { free(rec); return NULL; }
            if (eff > 0) memcpy(out, rec + 1 + f->offset, (size_t)eff);
            out[eff] = 0;
            while (eff > 0 && out[eff - 1] == 0) out[--eff] = 0;
            free(rec);
            return out;
        }
    }
    memo = DbfEngine_get_MemoFile(hh->u.dbf.engine);
    if ((f->type == 'M' || f->type == 'G') && memo && !MemoFile_IsNull(memo)) {
        int mi = DbfFieldParser_ParseMemoIndex(rec + 1 + f->offset, (int)f->length);
        if (mi > 0) {
            MemoData md;
            memset(&md, 0, sizeof(md));
            if (MemoFile_GetMemo(memo, mi, &md) == GMB_DB_OK) {
                int n = md.Length;
                while (n > 0 && md.Data && md.Data[n - 1] == 0) n--;
                if (n + 2 > cap) cap = n + 2;
                MemoData_Dispose(&md);
            }
        }
    }
    if (f->length + 2 > cap) cap = f->length + 2;
    out = (char*)malloc((size_t)cap);
    if (!out) { free(rec); return NULL; }
    out[0] = 0;
    memset(&df, 0, sizeof(df));
    snprintf(df.Name, sizeof(df.Name), "%s", f->name);
    df.Type = (uint8_t)f->type;
    df.Length = f->length;
    df.DecimalCount = f->decimals;
    /* §0bis — DECODIFICA tramite il PARSER CANONICO (DbfFieldParser_Parse): unica fonte di
     * verità type→testo. NON copiare i byte grezzi: i tipi BINARI (CURRENCY 'Y', INTEGER,
     * DateTime, Double) diventavano garbage (bug ricorrente: il memcpy grezzo è stato
     * reintrodotto più volte). Il file MEMO va passato sempre: con NULL un campo M si legge
     * vuoto su TUTTE le gambe. */
    if (DbfFieldParser_Parse(&df, rec + 1 + f->offset, (int)f->length, memo, out, cap) != GMB_DB_OK)
        out[0] = 0;
    free(rec);
    return out;
}

int gmb_db_dbf_get_field(int64_t h, int idx, char* buf, int cap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char* text;
    if (!buf || cap <= 0) return GMB_DB_ERR;
    buf[0] = 0;
    text = dbf_field_text_alloc(hh, idx);
    if (!text) return GMB_DB_ERR;
    snprintf(buf, (size_t)cap, "%s", text);
    free(text);
    return GMB_DB_OK;
}

/* Variante DINAMICA: il chiamante riceve il testo completo (malloc) e lo libera con
 * gmb_db_free. Usata dal P/Invoke C# e dai backend per non avere tetti nei buffer. */
char* gmb_db_dbf_get_field_alloc(int64_t h, int idx)
{
    return dbf_field_text_alloc(gmb_db_get(h, GMB_H_DBF), idx);
}

/* VFP: 1 = campo NULL nel record corrente, 0 = non nullo / non nullable. */
int gmb_db_dbf_field_is_null(int64_t h, int idx)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int isNull = 0;
    if (!hh || !hh->u.dbf.engine || idx < 0 || idx >= hh->u.dbf.field_count) return 0;
    if (DbfEngine_FieldIsNull(hh->u.dbf.engine, hh->u.dbf.fields[idx].engine_index, &isNull) != GMB_DB_OK)
        return 0;
    return isNull ? 1 : 0;
}

/* VFP: imposta/azzera il NULL del campo corrente (1 = NULL). */
int gmb_db_dbf_set_null(int64_t h, int idx, int isNull)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine || idx < 0 || idx >= hh->u.dbf.field_count) return GMB_DB_ERR;
    if (DbfEngine_SetFieldNull(hh->u.dbf.engine, hh->u.dbf.fields[idx].engine_index, isNull ? 1 : 0) != GMB_DB_OK)
        return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* Come gmb_db_dbf_set_null ma per NOME (anche nomi >10: il nome su disco e' troncato). */
int gmb_db_dbf_set_null_by_name(int64_t h, const char* name, int isNull)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char tr[12];
    int i;
    size_t nl;
    if (!hh || !hh->u.dbf.engine || !name) return GMB_DB_ERR;
    nl = strlen(name);
    if (nl > 10) nl = 10;
    memcpy(tr, name, nl);
    tr[nl] = 0;
    for (i = 0; i < hh->u.dbf.field_count; i++) {
        if (strcasecmp(hh->u.dbf.fields[i].name, tr) == 0) {
            if (DbfEngine_SetFieldNull(hh->u.dbf.engine, hh->u.dbf.fields[i].engine_index,
                                       isNull ? 1 : 0) != GMB_DB_OK)
                return GMB_DB_ERR;
            gmb_dbf_sync(hh);
            return GMB_DB_OK;
        }
    }
    return GMB_DB_ERR;
}

/* REPLACE <campo> WITH NIL su una tabella SENZA bitmap VFP: si mantiene il comportamento
 * storico (campo vuoto) invece di lasciare il valore invariato. */
int gmb_db_dbf_set_null_or_empty(int64_t h, const char* name, int isNull)
{
    if (gmb_db_dbf_set_null_by_name(h, name, isNull) == GMB_DB_OK) return GMB_DB_OK;
    if (!isNull) return GMB_DB_ERR;
    return gmb_db_dbf_replace_field_name(h, name, "");
}

void gmb_db_free(void* p)
{
    free(p);
}

static void dbf_write_field_bytes(unsigned char* dest, const gmb_dbf_field_t* f, const char* value,
                                 MemoFile* memo)
{
    /* §0bis — CODIFICA tramite il WRITER CANONICO (DbfFieldWriter_Write): unica fonte di
     * verità testo→byte. NON copiare il testo grezzo: i tipi BINARI (CURRENCY 'Y', INTEGER,
     * DateTime, Double) corrompono il record (bug ricorrente). */
    DbfField df;
    memset(&df, 0, sizeof(df));
    snprintf(df.Name, sizeof(df.Name), "%s", f->name);
    df.Type = (uint8_t)f->type;
    df.Length = f->length;
    df.DecimalCount = f->decimals;
    DbfFieldWriter_Write(dest, (int)f->length, &df, value ? value : "", memo);
}

/* Limite del VALORE testuale di un campo (memo incluse): 16 MB, lo stesso tetto del
 * motore memo. Prima ogni cella CSV era troncata a 255 byte (memo/stringhe lunghe perse). */
#define GMB_DBF_VALUE_MAX (16 * 1024 * 1024)

/* Split CSV con CELLE DINAMICHE (niente tetto 255): supporta i valori quotati con virgole
 * e doppi apici. Ritorna il numero di celle; `*out` va liberato con dbf_free_cells. */
static int dbf_split_csv_dyn(const char* csv, char*** out)
{
    const char* p = csv ? csv : "";
    int n = 0, cap = 16;
    char** v;
    *out = NULL;
    if (!p) return 0;
    v = (char**)malloc((size_t)cap * sizeof(char*));
    if (!v) return 0;
    while (*p) {
        size_t len = 0, alc = 64;
        char* cell = (char*)malloc(alc);
        if (!cell) break;
        if (*p == '"') {
            p++;
            while (*p) {
                if (*p == '"') {
                    if (p[1] == '"') { p++; }
                    else { p++; break; }
                }
                if (len + 2 > alc) {
                    char* nc = (char*)realloc(cell, alc * 2);
                    if (!nc) { free(cell); cell = NULL; break; }
                    cell = nc; alc *= 2;
                }
                cell[len++] = *p++;
            }
            if (*p == ',') p++;
        } else {
            while (*p && *p != ',') {
                if (len + 2 > alc) {
                    char* nc = (char*)realloc(cell, alc * 2);
                    if (!nc) { free(cell); cell = NULL; break; }
                    cell = nc; alc *= 2;
                }
                cell[len++] = *p++;
            }
            if (*p == ',') p++;
        }
        if (!cell) break;
        cell[len] = 0;
        if (n == cap) {
            char** nv = (char**)realloc(v, (size_t)(cap * 2) * sizeof(char*));
            if (!nv) { free(cell); break; }
            v = nv; cap *= 2;
        }
        v[n++] = cell;
    }
    *out = v;
    return n;
}

static void dbf_free_cells(char** cells, int n)
{
    int i;
    if (!cells) return;
    for (i = 0; i < n; i++) free(cells[i]);
    free(cells);
}

/* V/Q (VFP 0x32/0x42): valore + byte di lunghezza nell'ultimo byte quando c'e' spazio.
 * Con valore >= lunghezza del campo il bit varlength resta 0 e il campo e' pieno. */
static void dbf_write_varlen(gmb_handle_t* hh, unsigned char* payload, int idx, const char* value)
{
    gmb_dbf_field_t* f = &hh->u.dbf.fields[idx];
    int len = (int)f->length;
    int vlen = value ? (int)strlen(value) : 0;
    unsigned char* dest = payload + f->offset;
    int pad = (f->type == 'V') ? ' ' : 0;
    if (len <= 0) return;
    if (vlen >= len) {
        memset(dest, pad, (size_t)len);
        if (value) memcpy(dest, value, (size_t)len);
        dbf_payload_set_bit(hh, payload, f->varlen_bit, 0);
        return;
    }
    memset(dest, pad, (size_t)(len - 1));
    if (vlen > 0) memcpy(dest, value, (size_t)vlen);
    dest[len - 1] = (unsigned char)vlen;
    dbf_payload_set_bit(hh, payload, f->varlen_bit, 1);
}

/* Riempe `rec` (payload) dai VALORI TESTUALI nell'ORDINE dello schema. Unico punto di
 * scrittura per APPEND/APPEND MANY, sia da array che da CSV. `nulls[i] != 0` scrive il
 * campo come NULL VFP (bit nel bitmap _NullFlags); con nulls == NULL nessun NULL. */
static int dbf_build_record_texts(gmb_handle_t* hh, const char* const* vals, const int* nulls,
                                  int nv, unsigned char* rec)
{
    int i, payload = (int)hh->u.dbf.rec_len - 1;
    /* Zero (non spazi): il campo di sistema _NullFlags deve partire a 0 (nessun NULL). */
    memset(rec, 0, (size_t)payload);
    for (i = 0; i < hh->u.dbf.field_count; i++) {
        int isNull = nulls && i < nv && nulls[i] && hh->u.dbf.fields[i].nullable;
        if (isNull) {
            DbfField df;
            memset(&df, 0, sizeof(df));
            snprintf(df.Name, sizeof(df.Name), "%s", hh->u.dbf.fields[i].name);
            df.Type = (uint8_t)hh->u.dbf.fields[i].type;
            df.Length = hh->u.dbf.fields[i].length;
            df.DecimalCount = hh->u.dbf.fields[i].decimals;
            DbfFieldWriter_WriteBlank(rec + hh->u.dbf.fields[i].offset,
                                      (int)hh->u.dbf.fields[i].length, &df,
                                      DbfEngine_get_MemoFile(hh->u.dbf.engine));
            dbf_payload_set_null(hh, rec, i, 1);
            if ((hh->u.dbf.fields[i].type == 'V' || hh->u.dbf.fields[i].type == 'Q')
                && hh->u.dbf.fields[i].varlen_bit >= 0 && hh->u.dbf.fields[i].length > 0) {
                rec[hh->u.dbf.fields[i].offset + hh->u.dbf.fields[i].length - 1] = 0;
                dbf_payload_set_bit(hh, rec, hh->u.dbf.fields[i].varlen_bit, 1);
            }
        } else if ((hh->u.dbf.fields[i].type == 'V' || hh->u.dbf.fields[i].type == 'Q')
                   && hh->u.dbf.fields[i].varlen_bit >= 0) {
            dbf_write_varlen(hh, rec, i, (vals && i < nv) ? vals[i] : NULL);
        } else {
            dbf_write_field_bytes(rec + hh->u.dbf.fields[i].offset, &hh->u.dbf.fields[i],
                                  (vals && i < nv && vals[i]) ? vals[i] : "",
                                  DbfEngine_get_MemoFile(hh->u.dbf.engine));
        }
    }
    return payload;
}

static int dbf_build_record(gmb_handle_t* hh, const char* values_csv, unsigned char* rec)
{
    char** cells = NULL;
    int n = dbf_split_csv_dyn(values_csv, &cells);
    int payload = dbf_build_record_texts(hh, (const char* const*)cells, NULL, n, rec);
    dbf_free_cells(cells, n);
    return payload;
}

int gmb_db_dbf_append(int64_t h, const char* values_csv)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    unsigned char* rec;
    int payload, rc;
    if (!hh || !hh->u.dbf.engine || hh->u.dbf.rec_len == 0) return GMB_DB_ERR;
    rec = (unsigned char*)malloc(hh->u.dbf.rec_len);
    if (!rec) return GMB_DB_ERR;
    payload = dbf_build_record(hh, values_csv, rec);
    rc = DbfEngine_AppendRecord(hh->u.dbf.engine, rec, payload);
    free(rec);
    if (rc != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    /* APPEND lascia il cursore sul record appena scritto (parity IL: dopo un append BOF è
     * falso e RECNO punta all'ultimo). Senza questo, dopo il CREATE/APPEND l'area restava in
     * stato BOF (MiniTests/dbf/dbf_state.bas: "bof_iniziale" si invece di no). */
    if (hh->u.dbf.rec_count > 0) gmb_db_dbf_go(h, (int)hh->u.dbf.rec_count);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* APPEND di UN record da valori testuali (niente CSV: nessun tetto per cella, i MEMO
 * lunghi arrivano interi). Usato dal P/Invoke e dalla VM/C. */
int gmb_db_dbf_append_values(int64_t h, const char* const* values, int n)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    unsigned char* rec;
    int payload, rc;
    if (!hh || !hh->u.dbf.engine || hh->u.dbf.rec_len == 0) return GMB_DB_ERR;
    rec = (unsigned char*)malloc(hh->u.dbf.rec_len);
    if (!rec) return GMB_DB_ERR;
    payload = dbf_build_record_texts(hh, values, NULL, n, rec);
    rc = DbfEngine_AppendRecord(hh->u.dbf.engine, rec, payload);
    free(rec);
    if (rc != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    if (hh->u.dbf.rec_count > 0) gmb_db_dbf_go(h, (int)hh->u.dbf.rec_count);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* Come gmb_db_dbf_append_values, con maschera NULL (VFP): nulls[i] != 0 = campo NULL. */
int gmb_db_dbf_append_values_null(int64_t h, const char* const* values, const int* nulls, int n)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    unsigned char* rec;
    int payload, rc;
    if (!hh || !hh->u.dbf.engine || hh->u.dbf.rec_len == 0) return GMB_DB_ERR;
    rec = (unsigned char*)malloc(hh->u.dbf.rec_len);
    if (!rec) return GMB_DB_ERR;
    payload = dbf_build_record_texts(hh, values, nulls, n, rec);
    rc = DbfEngine_AppendRecord(hh->u.dbf.engine, rec, payload);
    free(rec);
    if (rc != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    if (hh->u.dbf.rec_count > 0) gmb_db_dbf_go(h, (int)hh->u.dbf.rec_count);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* APPEND MANY con maschera NULL piatta (nrows x nfields). */
int gmb_db_dbf_append_many_values_null(int64_t h, const char* const* values, const int* nulls,
                                       int nrows, int nfields)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    unsigned char* payloads;
    int i, payload;
    if (!hh || !hh->u.dbf.engine || !values || nrows <= 0 || nfields <= 0) return 0;
    if (hh->u.dbf.rec_len == 0) return 0;
    payload = (int)hh->u.dbf.rec_len - 1;
    payloads = (unsigned char*)malloc((size_t)payload * (size_t)nrows);
    if (!payloads) return 0;
    for (i = 0; i < nrows; i++)
        dbf_build_record_texts(hh, values + (i * nfields),
                               nulls ? nulls + (i * nfields) : NULL, nfields,
                               payloads + (size_t)i * (size_t)payload);
    if (DbfEngine_AppendManyRecords(hh->u.dbf.engine, payloads, payload, nrows) != GMB_DB_OK) {
        free(payloads);
        return 0;
    }
    free(payloads);
    dbf_cache_meta(hh);
    if (hh->u.dbf.rec_count > 0) gmb_db_dbf_go(h, (int)hh->u.dbf.rec_count);
    gmb_dbf_sync(hh);
    return nrows;
}

/* APPEND MANY da valori piatti (nrows x nfields) nello ordine dello schema. */
int gmb_db_dbf_append_many_values(int64_t h, const char* const* values, int nrows, int nfields)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    unsigned char* payloads;
    int i, payload;
    if (!hh || !hh->u.dbf.engine || !values || nrows <= 0 || nfields <= 0) return 0;
    if (hh->u.dbf.rec_len == 0) return 0;
    payload = (int)hh->u.dbf.rec_len - 1;
    payloads = (unsigned char*)malloc((size_t)payload * (size_t)nrows);
    if (!payloads) return 0;
    for (i = 0; i < nrows; i++)
        dbf_build_record_texts(hh, values + (i * nfields), NULL, nfields,
                               payloads + (size_t)i * (size_t)payload);
    if (DbfEngine_AppendManyRecords(hh->u.dbf.engine, payloads, payload, nrows) != GMB_DB_OK) {
        free(payloads);
        return 0;
    }
    free(payloads);
    dbf_cache_meta(hh);
    if (hh->u.dbf.rec_count > 0) gmb_db_dbf_go(h, (int)hh->u.dbf.rec_count);
    gmb_dbf_sync(hh);
    return nrows;
}

/* APPEND da gmb_val_t (emitter C99 / VM/C): converte ogni valore nel testo canonico del
 * runtime (date/valute come le stampa il C) e appende. Nessun tetto per cella. */
int gmb_db_dbf_append_boxed(int64_t h, const gmb_val_t* vals, int n)
{
    gmb_string_t* strs;
    const char** texts;
    int* nulls;
    int i, rc;
    if (!vals || n <= 0) return 0;
    strs = (gmb_string_t*)calloc((size_t)n, sizeof(*strs));
    texts = (const char**)calloc((size_t)n, sizeof(*texts));
    nulls = (int*)calloc((size_t)n, sizeof(int));
    if (!strs || !texts || !nulls) { free(strs); free(texts); free(nulls); return GMB_DB_ERR; }
    for (i = 0; i < n; i++) {
        if (vals[i].kind == GMB_TYPE_NIL) {
            nulls[i] = 1;
            texts[i] = "";
            strs[i] = gmb_string_alloc("");
        } else {
            strs[i] = gmb_val_to_string_or_empty(vals[i]);
            texts[i] = (strs[i].data && strs[i].data[0]) ? strs[i].data : "";
        }
    }
    rc = gmb_db_dbf_append_values_null(h, texts, nulls, n);
    for (i = 0; i < n; i++) gmb_string_free(&strs[i]);
    free(strs);
    free(texts);
    free(nulls);
    return rc;
}

/* APPEND MANY dal mondo gestito, senza gmb_list_t/gmb_val_t (che sono oggetti del runtime
 * C e non attraversano il P/Invoke): `records` = un CSV per record, nell'ordine dello
 * schema. Passa da DbfEngine_AppendManyRecords (group commit). Ritorna il NUMERO di
 * record scritti. */
int gmb_db_dbf_append_many_csv(int64_t h, const char* const* records, int n)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    unsigned char* payloads;
    int i, payload;
    if (!hh || !hh->u.dbf.engine || !records || n <= 0) return 0;
    if (hh->u.dbf.rec_len == 0) return 0;
    payload = (int)hh->u.dbf.rec_len - 1;
    payloads = (unsigned char*)malloc((size_t)payload * (size_t)n);
    if (!payloads) return 0;
    for (i = 0; i < n; i++)
        dbf_build_record(hh, records[i], payloads + (size_t)i * (size_t)payload);
    if (DbfEngine_AppendManyRecords(hh->u.dbf.engine, payloads, payload, n) != GMB_DB_OK) {
        free(payloads);
        return 0;
    }
    free(payloads);
    dbf_cache_meta(hh);
    if (hh->u.dbf.rec_count > 0) gmb_db_dbf_go(h, (int)hh->u.dbf.rec_count);
    gmb_dbf_sync(hh);
    return n;
}

int gmb_db_dbf_replace_field(int64_t h, int idx, const char* value)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine || idx < 0 || idx >= hh->u.dbf.field_count) return GMB_DB_ERR;
    if (DbfEngine_ReplaceField(hh->u.dbf.engine, idx, value) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* Durability: FULL -> fsync ad ogni auto-commit; qualunque altro (BATCH/PERIODIC/NONE)
 * -> Buffered (il WAL resta, flush rimandato). Parita' C# DbfSetDurability. */
static int dbf_durability_from_mode(const char* mode)
{
    if (!mode) return (int)DbfDurabilityMode_Full;
    if (strcasecmp(mode, "FULL") == 0) return (int)DbfDurabilityMode_Full;
    return (int)DbfDurabilityMode_Buffered;
}

int gmb_db_dbf_set_durability(int64_t h, const char* mode)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_SetDurability(hh->u.dbf.engine, (DbfDurabilityMode)dbf_durability_from_mode(mode));
}

int gmb_db_dbf_flush_durability(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    DbfEngine_FlushDurability(hh->u.dbf.engine);
    return GMB_DB_OK;
}

#ifndef _WIN32
#include <sys/file.h>
#include <unistd.h>
#endif

/* DBF SET EXCLUSIVE: flock esclusivo (LOCK_EX) sul file quando on, rilascio quando off.
 * Parita' del SEMANTICO Clipper 'EXCLUSIVE' (la variante C# e' un no-op commentato). */
int gmb_db_dbf_set_exclusive(int64_t h, int on)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
#ifdef __APPLE__
    {
        int fd = open(hh->u.dbf.path, O_RDWR);
        if (fd < 0) return GMB_DB_ERR;
        if (flock(fd, on ? LOCK_EX : LOCK_UN) != 0) { close(fd); return GMB_DB_ERR; }
        close(fd);
    }
#endif
    hh->u.dbf.exclusive = on ? 1 : 0;
    return GMB_DB_OK;
}

/* DBF SET SCHEMA ON: all'open successivo la coerenza interna dello schema viene
 * validata (campo count > 0, lunghezza record = 1 flag + somma lunghezze campi).
 * Parita' del SEMANTICO 'strict schema' (la C# e' un no-op commentato). */
static int dbf_schema_consistent(const DbfHeader* hdr, const DbfField* fields, int n)
{
    int i, sum = 0;
    if (!hdr || !fields || n <= 0) return 0;
    for (i = 0; i < n; i++) sum += fields[i].Length;
    if ((int)hdr->RecordLength != 1 + sum) return 0;
    return 1;
}

int gmb_db_dbf_set_schema_strict(int64_t h, int on)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh) return GMB_DB_ERR;
    hh->u.dbf.strict_schema = on ? 1 : 0;
    return GMB_DB_OK;
}

/* ── SET RELATION: registry globale (figlio → padre + chiave). Su navigazione del
 * padre (gmb_db_dbf_sync_relations chiamato da go/gotop/gobottom/skip) il figlio
 * viene riposizionato con SEEK sul valore corrente della chiave del padre — parita'
 * Clipper/CoreDb (la C# lo fa in DataSession, driver-level). */
#define GMB_DBF_MAX_RELATIONS 16
/* `key` e' l'ESPRESSIONE chiave (nome campo o espressione composta): dinamica, una
 * espressione lunga non va troncata a 127 byte. */
static struct { int64_t child; int64_t parent; char* key; } g_dbf_relations[GMB_DBF_MAX_RELATIONS];
static int g_dbf_relations_n = 0;

static char* dbf_rel_strdup(const char* s)
{
    size_t n = s ? strlen(s) : 0;
    char* d = (char*)malloc(n + 1);
    if (!d) return NULL;
    if (n) memcpy(d, s, n);
    d[n] = 0;
    return d;
}

static void dbf_clear_outgoing(int64_t parent)
{
    int i;
    for (i = 0; i < g_dbf_relations_n; ) {
        if (g_dbf_relations[i].parent == parent) {
            free(g_dbf_relations[i].key);
            g_dbf_relations[i] = g_dbf_relations[g_dbf_relations_n - 1];
            g_dbf_relations_n--;
        } else i++;
    }
}

int gmb_db_dbf_set_relation_ex(int64_t child, int64_t parent, const char* keyExpr, int additive)
{
    int i;
    /* `SET RELATION TO` senza chiave/figlio (Clipper): rimuove TUTTE le relazioni uscenti
     * dall'area padre corrente — parità con ClearOutgoingRelations del C#. */
    if (child <= 0 && parent > 0 && (!keyExpr || !keyExpr[0])) {
        dbf_clear_outgoing(parent);
        return GMB_DB_OK;
    }
    if (child <= 0 || parent <= 0) return GMB_DB_ERR;
    /* `SET RELATION TO INTO <figlio>` (chiave omessa): si usa l'espressione dell'indice
     * CONTROLLANTE del figlio, valutata sui campi del padre (semantica Clipper). */
    if (!keyExpr || !keyExpr[0]) {
        gmb_handle_t* ch = gmb_db_get(child, GMB_H_DBF);
        if (ch && ch->u.dbf.engine) {
            const char* ae = DbfEngine_GetActiveKeyExpression(ch->u.dbf.engine);
            if (ae && *ae) keyExpr = ae;
        }
        if (!keyExpr || !keyExpr[0]) return GMB_DB_ERR;   /* figlio senza indice: nessuna relazione */
    }
    /* Senza ADDITIVE la nuova relazione SOSTITUISCE quelle gia' uscenti dal padre
     * (default Clipper); il figlio stesso viene aggiornato in place piu' sotto. */
    if (!additive) {
        for (i = 0; i < g_dbf_relations_n; ) {
            if (g_dbf_relations[i].parent == parent && g_dbf_relations[i].child != child) {
                free(g_dbf_relations[i].key);
                g_dbf_relations[i] = g_dbf_relations[g_dbf_relations_n - 1];
                g_dbf_relations_n--;
            } else i++;
        }
    }
    for (i = 0; i < g_dbf_relations_n; i++) {
        if (g_dbf_relations[i].child == child) {
            char* nk = dbf_rel_strdup(keyExpr ? keyExpr : "");
            if (!nk) return GMB_DB_ERR;
            free(g_dbf_relations[i].key);
            g_dbf_relations[i].parent = parent;
            g_dbf_relations[i].key = nk;
            return GMB_DB_OK;
        }
    }
    if (g_dbf_relations_n >= GMB_DBF_MAX_RELATIONS) return GMB_DB_ERR;
    {
        char* nk = dbf_rel_strdup(keyExpr ? keyExpr : "");
        if (!nk) return GMB_DB_ERR;
        g_dbf_relations[g_dbf_relations_n].child = child;
        g_dbf_relations[g_dbf_relations_n].parent = parent;
        g_dbf_relations[g_dbf_relations_n].key = nk;
    }
    g_dbf_relations_n++;
    return GMB_DB_OK;
}

int gmb_db_dbf_set_relation(int64_t child, int64_t parent, const char* keyExpr)
{
    /* Chiamanti storici (ABI a 3 argomenti): comportamento precedente = ADDITIVE. */
    return gmb_db_dbf_set_relation_ex(child, parent, keyExpr, 1);
}

/* DBRELATION: espressione chiave della relazione attiva per l'area (stringa vuota se non
 * c'e' relazione) — stessa semantica di IlRuntime.DbfRelation. Prima la VM/C non l'aveva. */
int gmb_db_dbf_relation_key(int64_t h, char* buf, int cap)
{
    int i;
    if (!buf || cap <= 0) return GMB_DB_ERR;
    buf[0] = 0;
    for (i = 0; i < g_dbf_relations_n; i++)
        if (g_dbf_relations[i].parent == h) {   /* DBRELATION si legge dall'area PADRE */
            snprintf(buf, (size_t)cap, "%s", g_dbf_relations[i].key ? g_dbf_relations[i].key : "");
            return GMB_DB_OK;
        }
    return GMB_DB_OK;   /* nessuna relazione attiva → stringa vuota (non un errore) */
}

int gmb_db_dbf_eval_condition(int64_t h, const char* expression)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return 0;
    return DbfEngine_EvaluateCondition(hh->u.dbf.engine, expression);
}

int gmb_db_dbf_clear_relation_from(int64_t child, int64_t parent)
{
    int i;
    for (i = 0; i < g_dbf_relations_n; i++) {
        if (g_dbf_relations[i].child == child && g_dbf_relations[i].parent == parent) {
            free(g_dbf_relations[i].key);
            g_dbf_relations[i] = g_dbf_relations[g_dbf_relations_n - 1];
            g_dbf_relations_n--;
            return GMB_DB_OK;
        }
    }
    return GMB_DB_OK;   /* nessuna relazione fra le due aree: no-op (Clipper) */
}

int gmb_db_dbf_clear_relation(int64_t child)
{
    int i;
    for (i = 0; i < g_dbf_relations_n; i++) {
        if (g_dbf_relations[i].child == child) {
            free(g_dbf_relations[i].key);
            if (i < g_dbf_relations_n - 1)
                g_dbf_relations[i] = g_dbf_relations[g_dbf_relations_n - 1];
            g_dbf_relations_n--;
            return GMB_DB_OK;
        }
    }
    return GMB_DB_OK;
}

typedef struct { int64_t parent; } DbfRelEvalCtx;

/* Getter del valutatore per la chiave di relazione: i nomi dell'espressione sono campi
 * del record CORRENTE del padre (stessa semantica dei filtri DBF). */
static int dbf_rel_eval_get(void* ctx, const char* fieldName, gmb_val_t* out)
{
    DbfRelEvalCtx* c = (DbfRelEvalCtx*)ctx;
    if (!out) return -1;
    *out = gmb_val_nil();
    if (!c || !fieldName || !*fieldName) return 0;
    *out = gmb_db_dbf_field_val_name(c->parent, fieldName);
    return 0;
}

/* Profondita' della sincronizzazione a CATENA (padre -> figlio -> nipote). Un ciclo nelle
 * relazioni (A->B->A) non deve ricorrere all'infinito. */
static int s_rel_sync_depth = 0;

int gmb_db_dbf_sync_relations(int64_t parent)
{
    int i, rc = GMB_DB_OK;
    if (s_rel_sync_depth >= 8) return GMB_DB_OK;
    s_rel_sync_depth++;
    for (i = 0; i < g_dbf_relations_n; i++) {
        if (g_dbf_relations[i].parent == parent) {
            gmb_handle_t* ph = gmb_db_get(parent, GMB_H_DBF);
            gmb_handle_t* ch = gmb_db_get(g_dbf_relations[i].child, GMB_H_DBF);
            char* keytext = NULL;
            int fidx;
            if (!ph || !ch || !ph->u.dbf.engine || !ch->u.dbf.engine) continue;
            fidx = -1;
            for (int q = 0; q < ph->u.dbf.field_count && fidx < 0; q++)
                if (strcasecmp(ph->u.dbf.fields[q].name, g_dbf_relations[i].key) == 0) fidx = q;
            if (fidx >= 0) {
                /* Nome di campo: testo dinamico (i MEMO non vanno troncati a 255). */
                keytext = DbfEngine_GetFieldTextAlloc(ph->u.dbf.engine, fidx);
            } else {
                /* ESPRESSIONE composta (`UPPER(Nome)+"-"+UPPER(Cognome)`): si rivaluta a
                 * ogni navigazione del padre col motore delle espressioni; prima si cercava
                 * un campo con quel nome e la relazione falliva in silenzio. */
                DbfRelEvalCtx ec;
                gmb_val_t v = gmb_val_nil();
                ec.parent = parent;
                if (gmb_eval_filter_env(g_dbf_relations[i].key, dbf_rel_eval_get, NULL, &ec,
                                        NULL, NULL, NULL, NULL, NULL, &v) != 0) {
                    rc = GMB_DB_ERR;
                    continue;
                }
                {
                    gmb_string_t sv = gmb_val_to_string(v);
                    keytext = dbf_rel_strdup(sv.data ? sv.data : "");
                    /* Solo i kind che gmb_val_to_string ALLOCA: per STRING e' un alias del
                     * valore (liberarlo sarebbe un double free). */
                    if (v.kind == GMB_TYPE_INT || v.kind == GMB_TYPE_DOUBLE
                        || v.kind == GMB_TYPE_CURRENCY || v.kind == GMB_TYPE_DATETIME
                        || v.kind == GMB_TYPE_BOOL || v.kind == GMB_TYPE_NIL)
                        gmb_string_free(&sv);
                }
            }
            if (!keytext) { rc = GMB_DB_ERR; continue; }
            { char* t1 = keytext + strlen(keytext); while (t1 > keytext && (t1[-1] == ' ' || t1[-1] == '\t')) *--t1 = 0; }
            if (gmb_db_dbf_seek(g_dbf_relations[i].child, keytext) != GMB_DB_OK)
                rc = GMB_DB_ERR;
            free(keytext);
        }
    }
    s_rel_sync_depth--;
    return rc;
}

/* ── DBF LIST: itera i record (ABI pubblica) e stampa i campi selezionati
 * (console o file). Parita' del comando Clipper LIST. ---- */
static int dbf_field_index_public(gmb_handle_t* hh, const char* name)
{
    int q;
    for (q = 0; q < hh->u.dbf.field_count; q++)
        if (strcasecmp(hh->u.dbf.fields[q].name, name) == 0) return q;
    return -1;
}

/* Lettura di un campo DBF PER NOME (name→index), per il late-binding Clipper di un campo
 * nudo (`ITEM` → `_dbRecord.ITEM`, che il linker C# riscrive in FieldAccess). Parità con le
 * gambe IL/PCode/VM-C, che risolvono il campo a runtime dallo schema. */
int gmb_db_dbf_get_field_name(int64_t h, const char* name, char* buf, int cap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int idx;
    if (!hh || !name || !buf || cap <= 0) return GMB_DB_ERR;
    buf[0] = 0;
    idx = dbf_field_index_public(hh, name);
    if (idx < 0) return GMB_DB_ERR;
    return gmb_db_dbf_get_field(h, idx, buf, cap);
}

/* Lettura TIPIZZATA di un campo DBF per NOME → gmb_val_t (logico se L, CURRENCY se N/F/Y,
 * stringa altrimenti). È la late-binding Clipper del campo nudo: parità col runtime C#
 * `_dbRecord.<campo>` (IlRuntime/VM-C/pcode). Un campo NUMERICO (N/F) e un CURRENCY (Y) sono
 * resi come CURRENCY (numerico + scala letta dal formato: 100.00 → scale 2), come il decimal
 * della gamba PCode: PRINT "100.00", CSTR " 100.00", aritmetica/confronti numerici
 * (gmb_val_to_double → 100). Prima il campo Y cadeva sul ramo STRINGA → sui backend C
 * (VM/C, C99, C99Native) VALTYPE/TYPENAME davano "C"/"STRING", STR$ dava 0 e i confronti
 * non erano numerici, mentre IL/PCode lo leggevano come currency. */
gmb_val_t gmb_db_dbf_field_val_name(int64_t h, const char* name)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int idx, ty;
    char* buf;
    gmb_val_t result;
    if (!hh || !name) return gmb_make_val_double(0);
    /* Nessun record corrente (BOF/EOF): il campo non ha valore → stringa vuota.
     * Prima restituiva 0 e `PRINT … ; Importo` stampava " 0" su c99/c99n mentre
     * IL/VM-C (lettura testuale) stampavano vuoto (§8 relazione su ID 1). */
    if (hh->u.dbf.bof || hh->u.dbf.eof) return gmb_make_val_string("");
    idx = dbf_field_index_public(hh, name);
    if (idx < 0) return gmb_make_val_double(0);
    ty = (int)hh->u.dbf.fields[idx].type;
    /* VFP NULL: la lettura TIPIZZATA restituisce NIL (PRINT vuoto, TYPENAME "NIL"),
     * come una variabile NIL del linguaggio; la proiezione testuale resta vuota. */
    if (dbf_field_null_bit(hh, idx) >= 0) {
        int isNull = 0;
        if (DbfEngine_FieldIsNull(hh->u.dbf.engine, hh->u.dbf.fields[idx].engine_index, &isNull) == GMB_DB_OK
            && isNull) {
            gmb_val_t nilv;
            memset(&nilv, 0, sizeof(nilv));
            nilv.kind = GMB_TYPE_NIL;
            return nilv;
        }
    }
    /* Dinamico: un MEMO/stringa lunga non deve essere troncato a 4095. */
    buf = dbf_field_text_alloc(hh, idx);
    if (!buf) return gmb_make_val_string("");
    if (ty == 'L') {
        result = gmb_make_val_bool((buf[0] == 'T' || buf[0] == 't' || buf[0] == 'Y'
                                    || buf[0] == 'y' || buf[0] == '1') ? -1 : 0);
        free(buf);
        return result;
    }
    /* DATE ('D') = "YYYYMMDD" su disco → OADate in un kind DATETIME, come il motore gestito
     * (`DbfFieldParser.ParseDate` → DateTime). Prima tornava la STRINGA "20261205": su VM/C
     * `DBF GET` su un campo DATE dava testo (PRINT vuoto, STR 0) contro "05/12/2026 00:00:00"
     * e STR=OADate su IL/PCode — misurato con /tmp/probe_dbf_types.bas. */
    if (ty == 'D' && buf[0] >= '1' && buf[0] <= '9') {
        int y = (buf[0] - '0') * 1000 + (buf[1] - '0') * 100 + (buf[2] - '0') * 10 + (buf[3] - '0');
        int m = (buf[4] - '0') * 10 + (buf[5] - '0');
        int d = (buf[6] - '0') * 10 + (buf[7] - '0');
        if (m >= 1 && m <= 12 && d >= 1 && d <= 31) {
            result = gmb_make_val_datetime(gmb_dt_dateserial(y, m, d));
            free(buf);
            return result;
        }
    }
    /* VFP Integer (I) e AutoIncrement (+): INTERO, come IL/PCode (long). Prima cadeva sul
     * ramo STRINGA: su C99/VM/C `PRINT ...; ID` dava "50" e su IL/PCode " 50" — parita'
     * rotta sulle letture di campo numeriche binarie. */
    if (ty == 'I' || ty == '+')
    {
        result = gmb_make_val_int((gmb_int_t)strtoll(buf, NULL, 10));
        free(buf);
        return result;
    }
    /* N/F/Y (Numeric/Float/Currency) e B (Double): NUMERICO con la scala del testo. */
    if (ty == 'N' || ty == 'F' || ty == 'Y' || ty == 'B')
    {
        const char* p = strchr(buf, '.');
        int sc = 0;
        if (p) for (p++; *p >= '0' && *p <= '9'; p++) sc++;
        result = gmb_make_val_currency(atof(buf), sc);
        free(buf);
        return result;
    }
    result = gmb_make_val_string(buf);
    free(buf);
    return result;
}

/* DBF GET <variabile UDT>: campi del record corrente dentro l'istanza (vedi gmb_db.h).
 * Ogni campo del layout viene letto per NOME dal record corrente (late binding, come la forma
 * non tipizzata): così il TYPE può dichiarare nomi più lunghi dei 10 caratteri su disco. */
int gmb_db_dbf_get_udt(int64_t h, gmb_obj_t* o, const char* layout)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    const char* p;
    uint8_t* base;
    if (!hh || !hh->u.dbf.engine || !o || !o->data || !layout) return GMB_DB_ERR;
    base = (uint8_t*)o->data;
    p = layout;
    while (p && *p) {
        const char* c1 = strchr(p, ':');
        const char* comma;
        char fname[64];
        size_t fl;
        long off;
        int ty = 1;
        gmb_val_t v;
        if (!c1) break;
        fl = (size_t)(c1 - p);
        if (fl >= sizeof fname) fl = sizeof fname - 1;
        memcpy(fname, p, fl);
        fname[fl] = 0;
        off = atol(c1 + 1);
        { const char* c2 = strchr(c1 + 1, ':');
          if (c2) ty = atoi(c2 + 1); }
        v = gmb_db_dbf_field_val_name(h, fname);
        if (ty == 2) {
            /* campo STRING: la struct del transpiler lo dichiara gmb_string_t */
            gmb_string_t sv = gmb_val_to_string_or_empty(v);
            memcpy(base + off, &sv, sizeof sv);
        } else {
            gmb_double_t dv = (gmb_double_t)gmb_val_to_double(v);
            memcpy(base + off, &dv, sizeof dv);
        }
        comma = strchr(p, ',');
        if (!comma) break;
        p = comma + 1;
    }
    return GMB_DB_OK;
}

/* Buffer di riga DINAMICO per LIST/REPORT: niente tetti fissi (prima 256 byte per cella
 * e 2048 per riga: un memo lungo o una tabella larga venivano troncati). */
static int dbf_line_grow(char** buf, size_t* cap, size_t need)
{
    size_t nc = *cap ? *cap : 256;
    char* nb;
    while (nc < need) nc *= 2;
    if (nc == *cap) return 0;
    nb = (char*)realloc(*buf, nc);
    if (!nb) return -1;
    *buf = nb;
    *cap = nc;
    return 0;
}

static int dbf_line_append(char** buf, size_t* cap, size_t* len, const char* s, int sep)
{
    size_t sl = s ? strlen(s) : 0;
    size_t need = *len + (sep ? 1 : 0) + sl + 1;
    if (dbf_line_grow(buf, cap, need) != 0) return -1;
    if (sep) (*buf)[(*len)++] = ' ';
    if (sl) memcpy(*buf + *len, s, sl);
    *len += sl;
    (*buf)[*len] = 0;
    return 0;
}

/* Testo di un campo senza gli spazi finali (semantica storica di LIST/REPORT). */
static void dbf_trim_end_inplace(char* s)
{
    char* t;
    if (!s) return;
    t = s + strlen(s);
    while (t > s && (t[-1] == ' ' || t[-1] == '\t')) *--t = 0;
}

static int gmb_db_dbf_list_impl(int64_t h, const char* fieldsCsv, const char* destination,
                                int toPrint, const char* forText, const char* whileText)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    FILE* out;
    char* allf = NULL;
    if (!hh) return GMB_DB_ERR;
    /* DBF LIST nudo (senza FIELDS) = TUTTI i campi (semantica Clipper), non righe vuote.
     * Prima fieldsCsv="" → nessun campo → una riga vuota per record. */
    if (!fieldsCsv || !*fieldsCsv) {
        int cap = 256;
        for (;;) {
            allf = (char*)malloc((size_t)cap);
            if (!allf) return GMB_DB_ERR;
            allf[0] = 0;
            if (gmb_db_dbf_fields(h, allf, cap) == GMB_DB_OK && (int)strlen(allf) < cap - 1) break;
            free(allf);
            allf = NULL;
            if (cap >= 64 * 1024) break;
            cap *= 2;
        }
        if (allf && allf[0]) fieldsCsv = allf;
    }
    /* Il destinatario di LIST TO <file> è un FILE DI TESTO, non un DBF: si apre
     * rispetto alla CWD come fa `IO.FileExists("x")` (parità IL: §8B stampava
     * "File creato" su il/vmc ma non su c99/c99n perché il file finiva nel
     * default path dei DBF). */
    out = (toPrint || !destination || !*destination) ? stdout : fopen(destination, "w");
    if (!out) { free(allf); return GMB_DB_ERR; }
    /* Itera nell'ORDINE ATTIVO (indice/fisico): GO TOP + SKIP, NON go(r) fisico. Prima la
     * LIST ignorava l'indice attivo (SET ORDER) e usciva in ordine fisico. */
    gmb_db_dbf_gotop(h);
    while (!gmb_db_dbf_eof(h)) {
        size_t cap = 256, lp = 0;
        /* WHILE: si FERMA al primo record (visibile) che non soddisfa. FOR: salta i
         * non soddisfacenti e continua. Prima entrambe erano applicate come filtro. */
        if (whileText && *whileText
            && !DbfEngine_EvaluateCondition(hh->u.dbf.engine, whileText))
            break;
        if (forText && *forText
            && !DbfEngine_EvaluateCondition(hh->u.dbf.engine, forText)) {
            gmb_db_dbf_skip(h, 1);
            continue;
        }
        char* line = (char*)malloc(cap);
        const char* p = fieldsCsv ? fieldsCsv : "";
        int fi = 0;
        if (!line) { free(allf); if (out != stdout) fclose(out); return GMB_DB_ERR; }
        line[0] = 0;
        while (*p) {
            char fn[64];
            int k = 0;
            char* txt = NULL;
            while (*p && *p != ',' && k < 63) fn[k++] = *p++;
            fn[k] = 0;
            if (*p == ',') p++;
            {
                int idx = dbf_field_index_public(hh, fn);
                if (idx >= 0) txt = dbf_field_text_alloc(hh, idx);
            }
            if (txt) dbf_trim_end_inplace(txt);
            if (dbf_line_append(&line, &cap, &lp, txt ? txt : "", fi > 0) != 0) { free(txt); break; }
            free(txt);
            fi++;
        }
        fprintf(out, "%s\n", line);
        free(line);
        gmb_db_dbf_skip(h, 1);
    }
    if (out != stdout) fclose(out);
    free(allf);
    return GMB_DB_OK;
}

int gmb_db_dbf_list(int64_t h, const char* fieldsCsv, const char* destination, int toPrint)
{
    return gmb_db_dbf_list_impl(h, fieldsCsv, destination, toPrint, NULL, NULL);
}

int gmb_db_dbf_list_cond(int64_t h, const char* fieldsCsv, const char* destination, int toPrint,
                         const char* forText, const char* whileText)
{
    return gmb_db_dbf_list_impl(h, fieldsCsv, destination, toPrint, forText, whileText);
}

/* ── DBF CREATE VIEW: registry nome -> path del file DBF corrente (snapshot). ---- */
#define GMB_DBF_MAX_VIEWS 32
static struct { char name[64]; char path[1024]; } g_dbf_views[GMB_DBF_MAX_VIEWS];
static int g_dbf_views_n = 0;

int gmb_db_dbf_create_view(const char* viewName)
{
    gmb_handle_t* hh = gmb_db_get(gmb_db_current_dbf(), GMB_H_DBF);
    int i;
    if (!viewName || !*viewName || !hh) return GMB_DB_ERR;
    for (i = 0; i < g_dbf_views_n; i++) {
        if (strcasecmp(g_dbf_views[i].name, viewName) == 0) {
            snprintf(g_dbf_views[i].path, sizeof(g_dbf_views[i].path), "%s", hh->u.dbf.path);
            return GMB_DB_OK;
        }
    }
    if (g_dbf_views_n >= GMB_DBF_MAX_VIEWS) return GMB_DB_ERR;
    snprintf(g_dbf_views[g_dbf_views_n].name, 64, "%s", viewName);
    snprintf(g_dbf_views[g_dbf_views_n].path, sizeof(g_dbf_views[g_dbf_views_n].path), "%s", hh->u.dbf.path);
    g_dbf_views_n++;
    return GMB_DB_OK;
}

int gmb_db_dbf_drop_view(const char* viewName)
{
    int i;
    if (!viewName) return GMB_DB_ERR;
    for (i = 0; i < g_dbf_views_n; i++) {
        if (strcasecmp(g_dbf_views[i].name, viewName) == 0) {
            if (i < g_dbf_views_n - 1) g_dbf_views[i] = g_dbf_views[g_dbf_views_n - 1];
            g_dbf_views_n--;
            return GMB_DB_OK;
        }
    }
    return GMB_DB_ERR;
}

/* ── DBF AGGREGATE: group-by sulla chiave con funzioni (SUM/AVG/COUNT/MIN/MAX) sul
 * testo "SUM(f),AVG(g)". Il file dest ha la chiave + una colonna numerica per agg. ---- */
int gmb_db_dbf_aggregate(int64_t h, const char* keyField, const char* destPath, const char* aggregations)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int keyIdx, aggN = 0, i;
    char func[32][8], aggField[32][64];
    double sums[32]; long counts[32]; double mins[32], maxs[32];
    char lastKey[256], curKey[256];
    int haveGroup = 0;
    int64_t dh;
    if (!hh || !keyField || !destPath) return GMB_DB_ERR;
    keyIdx = dbf_field_index_public(hh, keyField);
    if (keyIdx < 0) return GMB_DB_ARG;
    /* parsa aggregazioni */
    {
        const char* p = aggregations ? aggregations : "";
        char tmp[256];
        while (*p && aggN < 32) {
            int k = 0; while (*p && *p != ',' && k < 255) tmp[k++] = *p++; tmp[k] = 0; if (*p == ',') p++;
            char* paren = strchr(tmp, '(');
            if (paren) {
                char fn[8]; int fl = 0; char* q = tmp;
                while (q < paren && fl < 7) fn[fl++] = *q++;
                fn[fl] = 0; { char* t1 = fn + strlen(fn); while (t1 > fn && (t1[-1]==' '||t1[-1]=='\t')) *--t1 = 0; }
                snprintf(func[aggN], 8, "%s", fn);
                char* f2 = paren + 1; char* f3 = strchr(f2, ')');
                int w = f3 ? (int)(f3 - f2) : 0; if (w > 63) w = 63;
                memcpy(aggField[aggN], f2, (size_t)w); aggField[aggN][w] = 0;
                { char* t1 = aggField[aggN] + strlen(aggField[aggN]); while (t1 > aggField[aggN] && (t1[-1]==' '||t1[-1]=='\t')) *--t1 = 0; }
                { char* t2 = aggField[aggN]; while (*t2 && (*t2==' '||*t2=='\t')) t2++; memmove(aggField[aggN], t2, strlen(t2)+1); }
                aggN++;
            }
        }
    }
    for (i = 0; i < aggN; i++) { sums[i] = 0; counts[i] = 0; mins[i] = 0; maxs[i] = 0; }
    /* crea dest: chiave + 1 colonna per agg */
    {
        char defs[1024]; int pd = 0;
        const gmb_dbf_field_t* kf = &hh->u.dbf.fields[keyIdx];
        pd += snprintf(defs + pd, (int)sizeof(defs) - pd, "%s:%c:%d", kf->name, kf->type, kf->length);
        for (i = 0; i < aggN; i++)
            pd += snprintf(defs + pd, (int)sizeof(defs) - pd, ",%s_%s:N:18:2", func[i], aggField[i]);
        /* gmb_db_dbf_create crea E APRE (ritorna l'handle): usarlo DIRETTAMENTE. Prima si
         * faceva create() + open() → DUE handle per lo stesso file: quello del create restava
         * APERTO e VUOTO (leak) e, alla chiusura di un'area successiva, diventava la "più
         * recente area aperta" → il 2° DBF AGGREGATE leggeva 0 record. */
        dh = gmb_db_dbf_create(destPath, defs);
        if (dh <= 0) return GMB_DB_ERR;
    }
    gmb_db_set_current_dbf(dh);
    /* Itera nell'ORDINE ATTIVO (indice/fisico) via GO TOP + SKIP: il raggruppamento per chiave
     * richiede l'ordine attivo (Clipper AGGREGATE su dati ordinati). Prima go(r) FISICO →
     * gruppi sparsi (Nord,Sud,Nord,Sud invece di Nord,Sud). */
    gmb_db_dbf_gotop(h);
    while (!gmb_db_dbf_eof(h)) {
        char num[64];
        if (gmb_db_dbf_get_field(h, keyIdx, curKey, (int)sizeof(curKey)) != 0) curKey[0] = 0;
        if (haveGroup && strcmp(curKey, lastKey) != 0) {
            /* scrivi riga gruppo */
            char csv[1024]; int cp = 0;
            { char* t1 = lastKey + strlen(lastKey); while (t1 > lastKey && (t1[-1]==' '||t1[-1]=='\t')) *--t1 = 0; }
            cp += snprintf(csv + cp, (int)sizeof(csv) - cp, "%s", lastKey);
            for (i = 0; i < aggN; i++) {
                double v = 0;
                if      (strcasecmp(func[i], "SUM") == 0) v = sums[i];
                else if (strcasecmp(func[i], "AVG") == 0) v = counts[i] ? sums[i] / counts[i] : 0;
                else if (strcasecmp(func[i], "COUNT") == 0) v = (double)counts[i];
                else if (strcasecmp(func[i], "MIN") == 0) v = mins[i];
                else if (strcasecmp(func[i], "MAX") == 0) v = maxs[i];
                cp += snprintf(csv + cp, (int)sizeof(csv) - cp, ",%g", v);
            }
            gmb_db_dbf_append(dh, csv);
            memset(sums, 0, sizeof(double) * 32); memset(counts, 0, sizeof(long) * 32);
            memset(mins, 0, sizeof(double) * 32); memset(maxs, 0, sizeof(double) * 32);
        }
        snprintf(lastKey, sizeof(lastKey), "%s", curKey);
        haveGroup = 1;
        for (i = 0; i < aggN; i++) {
            int idx = dbf_field_index_public(hh, aggField[i]);
            if (idx < 0) continue;
            if (gmb_db_dbf_get_field(h, idx, num, (int)sizeof(num)) != 0) num[0] = 0;
            {
                double v = atof(num);
                if      (strcasecmp(func[i], "SUM") == 0) sums[i] += v;
                else if (strcasecmp(func[i], "AVG") == 0) { sums[i] += v; counts[i]++; }
                else if (strcasecmp(func[i], "COUNT") == 0) counts[i]++;
                else if (strcasecmp(func[i], "MIN") == 0) { if (counts[i] == 0 || v < mins[i]) mins[i] = v; counts[i]++; }
                else if (strcasecmp(func[i], "MAX") == 0) { if (counts[i] == 0 || v > maxs[i]) maxs[i] = v; counts[i]++; }
            }
        }
        gmb_db_dbf_skip(h, 1);
    }
    if (haveGroup) {
        char csv[1024]; int cp = 0;
        { char* t1 = lastKey + strlen(lastKey); while (t1 > lastKey && (t1[-1]==' '||t1[-1]=='\t')) *--t1 = 0; }
        cp += snprintf(csv + cp, (int)sizeof(csv) - cp, "%s", lastKey);
        for (i = 0; i < aggN; i++) {
            double v = 0;
            if      (strcasecmp(func[i], "SUM") == 0) v = sums[i];
            else if (strcasecmp(func[i], "AVG") == 0) v = counts[i] ? sums[i] / counts[i] : 0;
            else if (strcasecmp(func[i], "COUNT") == 0) v = (double)counts[i];
            else if (strcasecmp(func[i], "MIN") == 0) v = mins[i];
            else if (strcasecmp(func[i], "MAX") == 0) v = maxs[i];
            cp += snprintf(csv + cp, (int)sizeof(csv) - cp, ",%g", v);
        }
        gmb_db_dbf_append(dh, csv);
    }
    gmb_db_dbf_close(dh);
    gmb_db_set_current_dbf(h);
    return GMB_DB_OK;
}

/* ── DBF REPORT: stampa i record (versione base; il FORM non e' interpretato — la
 * C# non ha mai implementato DBF REPORT nel backend IL). ---- */
int gmb_db_dbf_report(int64_t h, const char* formFile, const char* destination, int toPrint)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    FILE* out;
    int32_t n, r, fi;
    char destRes[1024];
    if (!hh) return GMB_DB_ERR;
    (void)formFile;
    if (destination && *destination) { gmb_dbf_resolve_path(destination, destRes, (int)sizeof(destRes)); destination = destRes; }
    out = (toPrint || !destination || !*destination) ? stdout : fopen(destination, "w");
    if (!out) return GMB_DB_ERR;
    (void)n;
    /* REPORT elenca i record VISIBILI nell'ordine attivo (GO TOP + SKIP), non i record
     * FISICI: SET FILTER e SET DELETED devono valere come per LIST (prima il ciclo
     * `go(r)` per numero stampava anche i record filtrati/cancellati). */
    gmb_db_dbf_gotop(h);
    for (r = 0; !gmb_db_dbf_eof(h); r++) {
        size_t cap = 256, lp = 0;
        char* line = (char*)malloc(cap);
        if (!line) { if (out != stdout) fclose(out); return GMB_DB_ERR; }
        line[0] = 0;
        for (fi = 0; fi < hh->u.dbf.field_count; fi++) {
            char* txt = dbf_field_text_alloc(hh, fi);
            if (txt) dbf_trim_end_inplace(txt);
            if (dbf_line_append(&line, &cap, &lp, txt ? txt : "", fi > 0) != 0) { free(txt); break; }
            free(txt);
        }
        fprintf(out, "%s\n", line);
        free(line);
        gmb_db_dbf_skip(h, 1);
    }
    if (out != stdout) fclose(out);
    return GMB_DB_OK;
}

int gmb_db_dbf_join_with_fields(int64_t h1, int64_t h2, const char* destPath, const char* condition,
                                const char* fieldsCsv)
{
    gmb_handle_t* a = gmb_db_get(h1, GMB_H_DBF);
    gmb_handle_t* b = gmb_db_get(h2, GMB_H_DBF);
    char alA[64], alB[64];
    if (!a || !a->u.dbf.engine || !b || !b->u.dbf.engine || !destPath) return GMB_DB_ERR;
    /* Alias per le condizioni qualificate Alias.Campo (il bare resta A-poi-B). */
    if (gmb_db_dbf_get_alias(h1, alA, (int)sizeof(alA)) != GMB_DB_OK) alA[0] = 0;
    if (gmb_db_dbf_get_alias(h2, alB, (int)sizeof(alB)) != GMB_DB_OK) alB[0] = 0;
    {
        char res[1024];
        gmb_dbf_resolve_path(destPath, res, (int)sizeof(res));
        return DbfEngine_Join(a->u.dbf.engine, b->u.dbf.engine, res, condition, alA, alB, fieldsCsv);
    }
}

/* JOIN senza proiezione (tutti i campi visibili): wrapper storico. */
int gmb_db_dbf_join_with(int64_t h1, int64_t h2, const char* destPath, const char* condition)
{
    return gmb_db_dbf_join_with_fields(h1, h2, destPath, condition, NULL);
}

int gmb_db_dbf_update(int64_t h, const char* fieldsCsv, const char* exprsCsv)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_Update(hh->u.dbf.engine, fieldsCsv, exprsCsv);
}

/* DBF UPDATE ON <key> FROM <alias> REPLACE …: per ogni record della DESTINAZIONE cerca nel
 * SORGENTE il record con lo stesso <key> e applica le sostituzioni. Nomi nudi = campi della
 * destinazione; `<alias>.<campo>` = campi del sorgente (parità Clipper). */
int gmb_db_dbf_update_on(int64_t dest_h, int64_t src_h, const char* src_alias,
                         const char* keyField, const char* fieldsCsv, const char* exprsCsv)
{
    gmb_handle_t* d = gmb_db_get(dest_h, GMB_H_DBF);
    gmb_handle_t* s = gmb_db_get(src_h, GMB_H_DBF);
    if (!d || !d->u.dbf.engine || !s || !s->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_UpdateOn(d->u.dbf.engine, s->u.dbf.engine, src_alias, keyField,
                              fieldsCsv, exprsCsv);
}

int gmb_db_dbf_validate(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_ValidateIntegrity(hh->u.dbf.engine) == GMB_DB_OK ? GMB_DB_OK : GMB_DB_ERR;
}

int gmb_db_dbf_delete(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_DeleteCurrent(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_recall(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_RecallCurrent(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_pack(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_Pack(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}


/* --- FASE 3: ABI DBF estesa (parita' con i syscall C#) --- */

int gmb_db_dbf_append_blank(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_AppendBlankRecord(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_append_from_ranged(int64_t h, const char* sourceFilePath, const char* condition,
                                  const char* fieldsCsv, const char* whileCondition,
                                  int scopeKind, int scopeCount)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !sourceFilePath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(sourceFilePath, res, (int)sizeof(res));
    if (DbfEngine_AppendFromCond(hh->u.dbf.engine, res, condition, fieldsCsv, whileCondition,
                                 scopeKind, scopeCount) != GMB_DB_OK)
        return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_append_from_fields_while(int64_t h, const char* sourceFilePath, const char* condition,
                                        const char* fieldsCsv, const char* whileCondition)
{
    return gmb_db_dbf_append_from_ranged(h, sourceFilePath, condition, fieldsCsv, whileCondition, 0, 0);
}

int gmb_db_dbf_append_from_fields(int64_t h, const char* sourceFilePath, const char* condition,
                                  const char* fieldsCsv)
{
    return gmb_db_dbf_append_from_fields_while(h, sourceFilePath, condition, fieldsCsv, NULL);
}

int gmb_db_dbf_append_from_cond(int64_t h, const char* sourceFilePath, const char* condition)
{
    return gmb_db_dbf_append_from_fields(h, sourceFilePath, condition, NULL);
}

int gmb_db_dbf_append_from_sdf(int64_t h, const char* sourceFilePath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !sourceFilePath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(sourceFilePath, res, (int)sizeof(res));
    if (DbfEngine_AppendFromText(hh->u.dbf.engine, res, 0, 0, 0) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_append_from_delimited(int64_t h, const char* sourceFilePath, int delim, int quoted)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !sourceFilePath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(sourceFilePath, res, (int)sizeof(res));
    if (DbfEngine_AppendFromText(hh->u.dbf.engine, res, 1, (char)(delim ? delim : ','), quoted) != GMB_DB_OK)
        return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_append_from(int64_t h, const char* sourceFilePath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !sourceFilePath) return GMB_DB_ERR;
    /* Default path (DBF SET DEFAULT TO): come open/create. Senza, un nome relativo veniva
     * aperto rispetto alla CWD del processo e il file non si trovava. */
    gmb_dbf_resolve_path(sourceFilePath, res, (int)sizeof(res));
    if (DbfEngine_AppendFrom(hh->u.dbf.engine, res) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_copy_to_ranged(int64_t h, const char* destPath, const char* fieldsCsv,
                              int format, int delim, int quoted,
                              const char* forText, const char* whileText,
                              int scopeKind, int scopeCount)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !destPath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(destPath, res, (int)sizeof(res));
    if (format == 1 || format == 2)
        return DbfEngine_CopyToTextCond(hh->u.dbf.engine, res, fieldsCsv, format == 2,
                                        (char)(delim ? delim : ','), quoted, forText, whileText,
                                        scopeKind, scopeCount);
    return DbfEngine_CopyToFieldsCond(hh->u.dbf.engine, res, fieldsCsv, forText, whileText,
                                      scopeKind, scopeCount);
}

int gmb_db_dbf_copy_to_scope(int64_t h, const char* destPath, const char* fieldsCsv,
                             int format, int delim, int quoted,
                             const char* forText, const char* whileText)
{
    return gmb_db_dbf_copy_to_ranged(h, destPath, fieldsCsv, format, delim, quoted,
                                     forText, whileText, 0, 0);
}

int gmb_db_dbf_copy_to_fields(int64_t h, const char* destPath, const char* fieldsCsv)
{
    return gmb_db_dbf_copy_to_scope(h, destPath, fieldsCsv, 0, 0, 0, NULL, NULL);
}

int gmb_db_dbf_copy_to(int64_t h, const char* destPath)
{
    return gmb_db_dbf_copy_to_fields(h, destPath, NULL);
}

int gmb_db_dbf_copy_to_text(int64_t h, const char* destPath, const char* fieldsCsv,
                            int delimited, int delim, int quoted)
{
    return gmb_db_dbf_copy_to_scope(h, destPath, fieldsCsv, delimited ? 2 : 1, delim, quoted, NULL, NULL);
}

int gmb_db_dbf_sort_to(int64_t h, const char* destPath, const char* fieldName, int descending)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !destPath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(destPath, res, (int)sizeof(res));
    return DbfEngine_SortTo(hh->u.dbf.engine, res, fieldName, descending);
}

/* SORT multi-chiave: fieldsCsv "Citta,Saldo", descCsv "0,1" (1 = discendente).
 * Parità IL (`DbfSortStmt`→fields[]+descending[]): prima l'API accettava UN solo campo
 * e i backend C passavano solo il primo → ordine diverso da IL su SORT a più chiavi
 * (ClipperDbfLateBinding §6: "poi Saldo Decrescente"). */
int gmb_db_dbf_sort_to_multi_ranged(int64_t h, const char* destPath, const char* fieldsCsv,
                                    const char* descCsv, const char* forText, const char* whileText,
                                    int scopeKind, int scopeCount)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !destPath || !fieldsCsv) return GMB_DB_ERR;
    gmb_dbf_resolve_path(destPath, res, (int)sizeof(res));
    return DbfEngine_SortToMultiCond(hh->u.dbf.engine, res, fieldsCsv, descCsv, forText, whileText,
                                     scopeKind, scopeCount);
}

int gmb_db_dbf_sort_to_multi_scope(int64_t h, const char* destPath, const char* fieldsCsv,
                                   const char* descCsv, const char* forText, const char* whileText)
{
    return gmb_db_dbf_sort_to_multi_ranged(h, destPath, fieldsCsv, descCsv, forText, whileText, 0, 0);
}

int gmb_db_dbf_sort_to_multi(int64_t h, const char* destPath, const char* fieldsCsv, const char* descCsv)
{
    return gmb_db_dbf_sort_to_multi_scope(h, destPath, fieldsCsv, descCsv, NULL, NULL);
}

int gmb_db_dbf_copy_structure(int64_t h, const char* newFilePath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !newFilePath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(newFilePath, res, (int)sizeof(res));
    return DbfEngine_CloneStructure(hh->u.dbf.engine, res);
}

int gmb_db_dbf_copy_structure_extended(int64_t h, const char* newFilePath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char res[1024];
    if (!hh || !hh->u.dbf.engine || !newFilePath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(newFilePath, res, (int)sizeof(res));
    return DbfEngine_CopyStructureExtended(hh->u.dbf.engine, res);
}

int64_t gmb_db_dbf_create_from(const char* newFilePath, const char* structureFilePath)
{
    char dres[1024], sres[1024];
    if (!newFilePath || !structureFilePath) return -1;
    gmb_dbf_resolve_path(newFilePath, dres, (int)sizeof(dres));
    gmb_dbf_resolve_path(structureFilePath, sres, (int)sizeof(sres));
    if (DbfEngine_CreateFromStructure(dres, sres) != GMB_DB_OK) return -1;
    /* CREATE crea E APRE (come gmb_db_dbf_create). */
    return gmb_db_dbf_open(dres);
}

int gmb_db_dbf_total_on_ranged(int64_t h, const char* destPath, const char* keyField,
                               const char* sumFieldsCsv, const char* condition, const char* whileCondition,
                               int scopeKind, int scopeCount)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char parts[GMB_DB_MAX_FIELDS][256];
    const char* sumFields[GMB_DB_MAX_FIELDS];
    char res[1024];
    int n, i;
    if (!hh || !hh->u.dbf.engine || !destPath) return GMB_DB_ERR;
    gmb_dbf_resolve_path(destPath, res, (int)sizeof(res));
    destPath = res;
    n = sumFieldsCsv ? gmb_db_split_csv(sumFieldsCsv, parts, GMB_DB_MAX_FIELDS) : 0;
    for (i = 0; i < n; i++) sumFields[i] = parts[i];
    return DbfEngine_TotalOnCond(hh->u.dbf.engine, destPath, keyField, sumFields, n, condition,
                                 whileCondition, scopeKind, scopeCount);
}

int gmb_db_dbf_total_on_scope(int64_t h, const char* destPath, const char* keyField,
                              const char* sumFieldsCsv, const char* condition, const char* whileCondition)
{
    return gmb_db_dbf_total_on_ranged(h, destPath, keyField, sumFieldsCsv, condition, whileCondition, 0, 0);
}

int gmb_db_dbf_aggregate_expr(int64_t h, const char* expression, int kind,
                              const char* condition, const char* whileCondition,
                              int scopeKind, int scopeCount,
                              double* outValue, double* outCount)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_AggregateScoped(hh->u.dbf.engine, expression, kind, condition, whileCondition,
                                     scopeKind, scopeCount, outValue, outCount);
}

int gmb_db_dbf_total_on_cond(int64_t h, const char* destPath, const char* keyField,
                             const char* sumFieldsCsv, const char* condition)
{
    return gmb_db_dbf_total_on_scope(h, destPath, keyField, sumFieldsCsv, condition, NULL);
}

int gmb_db_dbf_total_on(int64_t h, const char* destPath, const char* keyField,
                        const char* sumFieldsCsv)
{
    return gmb_db_dbf_total_on_cond(h, destPath, keyField, sumFieldsCsv, NULL);
}

int gmb_db_dbf_zap(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_Zap(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_set_filter(int64_t h, const char* expression)
{
    /* La condizione può arrivare SERIALIZZATA (ExprPlain del compilatore C#): un letterale
     * stringa porta le virgolette esterne → DBFILTER() le mostrerebbe (parità con IL/PCode,
     * che restituiscono il testo nudo). Si tolgono SOLO se esterne. */
    char unquoted[1024];
    if (expression && expression[0] == '"') {
        size_t n = strlen(expression);
        if (n >= 2 && expression[n - 1] == '"') {
            size_t i;
            for (i = 1; i + 1 < n && i - 1 < sizeof(unquoted) - 1; i++) unquoted[i - 1] = expression[i];
            unquoted[i - 1] = 0;
            expression = unquoted;
        }
    }
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_SetFilter(hh->u.dbf.engine, expression) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

/* Scansione condivisa da LOCATE/CONTINUE: il filtro e' la condizione (gia' normalizzata
 * da set_filter), si escludono i cancellati se SET DELETED ON. Si ferma sul primo record
 * che soddisfa; senza match lascia il cursore a EOF. */
static int dbf_locate_scan(gmb_handle_t* hh)
{
    DbfEngine* e = hh->u.dbf.engine;
    int found = 0;
    while (DbfEngine_IsCurrentRecordValid(e)) {
        /* SET DELETED ON (deleted_on=1) nasconde i cancellati; OFF (default) li rende
         * visibili, quindi il predicato e' "!ON || non cancellato". */
        if (DbfEngine_EvaluateFilter(e)
            && (!hh->u.dbf.deleted_on || !DbfEngine_IsCurrentRecordDeleted(e))) {
            found = 1;
            break;
        }
        DbfEngine_SkipInternal(e, 1);
    }
    return found;
}

/* LOCATE con SCOPE (Clipper): kind 0=ALL (default, dal primo record dello scope),
 * 1=NEXT n (n record a partire dal CORRENTE), 2=REST (dal corrente a EOF),
 * 3=RECORD n (solo il record fisico n). whileText ferma la scansione al primo record
 * che non soddisfa (evaluato prima del FOR, come per LIST). CONTINUE ignora scope e
 * WHILE (solo il FOR resta attivo), come documentato da CA-Clipper. */
int gmb_db_dbf_locate_scoped(int64_t h, const char* condition, int scopeKind, int scopeCount,
                             const char* whileText)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    DbfEngine* e;
    char prev[1024], eff[1024];
    int found = 0;
    if (!hh || !(e = hh->u.dbf.engine) || !condition || !*condition) return GMB_DB_ERR;
    if (gmb_db_dbf_get_filter(h, prev, (int)sizeof(prev)) != GMB_DB_OK) prev[0] = 0;
    /* LOCATE rispetta il FILTRO UTENTE: la condizione di ricerca si combina con quello
     * attivo (prima il filtro veniva SOSTITUITO, quindi LOCATE trovava anche record che
     * SET FILTER aveva reso invisibili). Il testo combinato e' quello che CONTINUE
     * rivaluta; il filtro utente viene ripristinato dopo la scansione. */
    if (prev[0])
        snprintf(eff, sizeof(eff), "(%s) AND (%s)", condition, prev);
    else
        snprintf(eff, sizeof(eff), "%s", condition);
    /* Il FOR e' valutato DIRETTAMENTE record per record (EvaluateCondition): impostarlo
     * come filtro farebbe saltare i record non corrispondenti a SkipInternal, e NEXT
     * conterebbe i MATCH invece dei record esaminati. Il filtro utente resta attivo. */
    free(hh->u.dbf.locate_cond);
    hh->u.dbf.locate_cond = strdup(eff);
    if (scopeKind == 0) DbfEngine_GoTopInternal(e);
    else if (scopeKind == 3 && scopeCount > 0) {
        (void)DbfEngine_PositionAtRecord(e, scopeCount);
    }
    /* NEXT/REST partono dal record in cui si trova il cursore. */
    if (scopeKind == 3) {
        if (DbfEngine_IsCurrentRecordValid(e)
            && (!whileText || !*whileText || DbfEngine_EvaluateCondition(e, whileText))
            && DbfEngine_EvaluateCondition(e, condition)
            && DbfEngine_EvaluateFilter(e)
            && (!hh->u.dbf.deleted_on || !DbfEngine_IsCurrentRecordDeleted(e)))
            found = 1;
    } else {
        int examined = 0;
        int limit = scopeKind == 1 ? (scopeCount > 0 ? scopeCount : 0) : -1;
        while (!DbfEngine_get_Eof(e) && (limit < 0 || examined < limit)) {
            if (!DbfEngine_IsCurrentRecordValid(e)) {   /* cancellato nascosto */
                DbfEngine_StepOne(e);
                continue;
            }
            if (whileText && *whileText && !DbfEngine_EvaluateCondition(e, whileText)) break;
            examined++;
            if (DbfEngine_EvaluateCondition(e, condition)
                && DbfEngine_EvaluateFilter(e)
                && (!hh->u.dbf.deleted_on || !DbfEngine_IsCurrentRecordDeleted(e))) {
                found = 1;
                break;
            }
            DbfEngine_StepOne(e);
        }
        /* Scope esaurito senza match: cursore a EOF (come il LOCATE ALL storico). Per
         * RECORD n il record pointer resta sul record indicato. */
        if (!found && scopeKind != 3) {
            DbfEngine_GoBottomInternal(e);
            while (!DbfEngine_get_Eof(e)) DbfEngine_StepOne(e);
        }
    }
    /* Ripristina il filtro utente SENZA GoTop: il cursore resta sul record trovato. */
    DbfEngine_SetFilterText(e, prev);
    gmb_dbf_sync(hh);                     /* recno/eof/bof (azzera anche found) */
    hh->u.dbf.found = found;              /* FOUND() = esito del LOCATE */
    gmb_db_dbf_sync_relations(h);
    return found ? GMB_DB_OK : GMB_DB_NOTFOUND;
}

int gmb_db_dbf_locate(int64_t h, const char* condition)
{
    return gmb_db_dbf_locate_scoped(h, condition, 0, 0, NULL);
}

int gmb_db_dbf_continue(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char prev[1024];
    int found = 0;
    if (!hh || !hh->u.dbf.engine || !hh->u.dbf.locate_cond) return GMB_DB_ERR;
    if (gmb_db_dbf_get_filter(h, prev, (int)sizeof(prev)) != GMB_DB_OK) prev[0] = 0;
    /* La condizione si applica SENZA GoTop: CONTINUE deve ripartire dal record corrente. */
    if (DbfEngine_SetFilterText(hh->u.dbf.engine, hh->u.dbf.locate_cond) != GMB_DB_OK)
        return GMB_DB_ERR;
    /* Si riparte dal record SUCCESSIVO all'ultimo trovato (se il cursore e' valido). */
    if (DbfEngine_IsCurrentRecordValid(hh->u.dbf.engine))
        DbfEngine_SkipInternal(hh->u.dbf.engine, 1);
    found = dbf_locate_scan(hh);
    DbfEngine_SetFilterText(hh->u.dbf.engine, prev);
    gmb_dbf_sync(hh);
    hh->u.dbf.found = found;
    gmb_db_dbf_sync_relations(h);
    return found ? GMB_DB_OK : GMB_DB_NOTFOUND;
}

int gmb_db_dbf_get_filter(int64_t h, char* out, int outCap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine || !out || outCap <= 0) return GMB_DB_ERR;
    const char* f = DbfEngine_GetFilterExpression(hh->u.dbf.engine);
    if (!f) { out[0] = 0; return GMB_DB_OK; }
    snprintf(out, (size_t)outCap, "%s", f);
    return GMB_DB_OK;
}

int gmb_db_dbf_set_unique(int64_t h, int on)
{
    int i;
    (void)h;
    g_dbf_set_unique_on = on ? 1 : 0;
    for (i = 1; i < GMB_DB_MAX_HANDLES; i++) {
        if (g_handles[i].kind == GMB_H_DBF && g_handles[i].u.dbf.engine)
            g_handles[i].u.dbf.unique_index = g_dbf_set_unique_on;
    }
    return GMB_DB_OK;
}

int gmb_db_dbf_set_deleted(int64_t h, int on)
{
    int i;
    (void)h;
    g_dbf_set_deleted_on = on ? 1 : 0;
    for (i = 1; i < GMB_DB_MAX_HANDLES; i++) {
        if (g_handles[i].kind == GMB_H_DBF && g_handles[i].u.dbf.engine) {
            g_handles[i].u.dbf.deleted_on = g_dbf_set_deleted_on;
            DbfEngine_SetDeleted(g_handles[i].u.dbf.engine, on);
        }
    }
    return GMB_DB_OK;
}

int gmb_db_dbf_set_near(int64_t h, int on)
{
    int i;
    (void)h;
    g_dbf_set_near_on = on ? 1 : 0;
    for (i = 1; i < GMB_DB_MAX_HANDLES; i++)
        if (g_handles[i].kind == GMB_H_DBF && g_handles[i].u.dbf.engine)
            (void)DbfEngine_SetNear(g_handles[i].u.dbf.engine, on);
    return GMB_DB_OK;
}

int gmb_db_dbf_set_exact(int64_t h, int on)
{
    int i;
    (void)h;
    g_dbf_set_exact_on = on ? 1 : 0;
    /* SET EXACT governa ANCHE i confronti `=` (non solo i SEEK): il flag vive nel
     * runtime condiviso, così l'operatore `=` (OP_CMP_EQ) e i filtri DBF lo vedono. */
    gmb_set_exact(on);
    for (i = 1; i < GMB_DB_MAX_HANDLES; i++)
        if (g_handles[i].kind == GMB_H_DBF && g_handles[i].u.dbf.engine)
            DbfEngine_SetExact(g_handles[i].u.dbf.engine, on);
    return GMB_DB_OK;
}

int gmb_db_dbf_set_replication(int64_t h, const char* logPath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_SetReplication(hh->u.dbf.engine, logPath);
}

int gmb_db_dbf_apply_replication(int64_t h, const char* replLogPath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_ApplyReplication(hh->u.dbf.engine, replLogPath);
}

int gmb_db_dbf_follow_replication(int64_t h, const char* replLogPath, const char* checkpointPath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_FollowReplication(hh->u.dbf.engine, replLogPath, checkpointPath);
}

/* RLOCK/FLOCK: lock in-process di record/file. Il runtime DBF C non aveva un lock manager
 * (la VM/C ritornava sempre 0): tabella per-handle condivisa da VM/C, C99 e C99Native
 * (§0bis). GMB_DB_OK = lock acquisito (la VM mappa su -1, come IL/PCode). */
#define GMB_DBF_MAX_LOCKS 64
static struct { int64_t h; int rlock; int flock; } g_dbf_locks[GMB_DBF_MAX_LOCKS];
static int dbf_lock_slot(int64_t h)
{
    int i, free_slot = -1;
    if (h <= 0) return -1;
    for (i = 0; i < GMB_DBF_MAX_LOCKS; i++) {
        if (g_dbf_locks[i].h == h) return i;
        if (free_slot < 0 && g_dbf_locks[i].h == 0) free_slot = i;
    }
    if (free_slot >= 0) g_dbf_locks[free_slot].h = h;
    return free_slot;
}
int gmb_db_dbf_rlock(int64_t h) { int sl = dbf_lock_slot(h); if (sl < 0) return GMB_DB_ERR; g_dbf_locks[sl].rlock = 1; return GMB_DB_OK; }
int gmb_db_dbf_flock(int64_t h) { int sl = dbf_lock_slot(h); if (sl < 0) return GMB_DB_ERR; g_dbf_locks[sl].flock = 1; return GMB_DB_OK; }
/* Rilascio (UNLOCK / UNLOCK ALL): il motore sapeva SOLO acquisire (rlock/flock), quindi un
 * programma che bloccava e rilasciava restava bloccato. Stessa tabella per-handle (§0bis). */
int gmb_db_dbf_unlock(int64_t h)
{
    int sl = dbf_lock_slot(h);
    if (sl < 0) return GMB_DB_ERR;
    g_dbf_locks[sl].rlock = 0;
    return GMB_DB_OK;
}
int gmb_db_dbf_unlock_all(int64_t h)
{
    int sl = dbf_lock_slot(h);
    if (sl < 0) return GMB_DB_ERR;
    g_dbf_locks[sl].rlock = 0;
    g_dbf_locks[sl].flock = 0;
    return GMB_DB_OK;
}

/* Scrittura del SIDECAR di schema (.gms) in formato GMS1 — lo stesso che il managed scrive
 * e che `DbfSchemaManager_ReadSchemaBytes` legge (magic "GMS1", stringhe con lunghezza
 * 7-bit come BinaryWriter, int32 little-endian). `defs` = "Nome:tag:len,...", dove tag è il
 * byte del DataType BASIC (MapDataTypeTag): il motore C non conosce i tipi BASIC, li passa
 * il chiamante (driver), così la funzionalità non si perde con lo switch al motore C. */
static char* gms_put_str(char* p, const char* s)
{
    size_t n = strlen(s), v = n;
    while (v >= 0x80) { *p++ = (char)((v & 0x7F) | 0x80); v >>= 7; }
    *p++ = (char)v;
    memcpy(p, s, n);
    return p + n;
}
static char* gms_put_i32(char* p, int v)
{
    memcpy(p, &v, 4);   /* little-endian (BinaryReader del managed) */
    return p + 4;
}

int gmb_db_dbf_write_schema_sidecar(int64_t h, const char* type_name, const char* defs)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char* buf;
    char* p;
    int nf = 0, i;
    const char* q;
    if (!hh || !defs || !type_name) return GMB_DB_ERR;
    /* conta i campi */
    for (q = defs; *q; ) {
        nf++;
        q = strchr(q, ',');
        if (!q) break;
        q++;
    }
    buf = (char*)calloc(1, (size_t)256 + strlen(defs) * 2 + strlen(type_name) + (size_t)nf * 16);
    if (!buf) return GMB_DB_ERR;
    p = buf;
    memcpy(p, "GMS1", 4); p += 4;
    p = gms_put_str(p, type_name);
    p = gms_put_i32(p, nf);
    for (q = defs, i = 0; *q; i++) {
        const char* comma = strchr(q, ',');
        size_t seg = comma ? (size_t)(comma - q) : strlen(q);
        char name[64];
        int tag = 0, len = 0;
        const char* c1 = memchr(q, ':', seg);
        size_t nl = c1 ? (size_t)(c1 - q) : seg;
        if (nl > 63) nl = 63;
        memcpy(name, q, nl); name[nl] = 0;
        if (c1 && c1 + 1 < q + seg) {
            const char* c2 = memchr(c1 + 1, ':', (size_t)((q + seg) - (c1 + 1)));
            tag = atoi(c1 + 1);
            if (c2) len = atoi(c2 + 1);
        }
        p = gms_put_str(p, name);
        p = gms_put_i32(p, len);
        *p++ = (char)tag;
        p = gms_put_i32(p, len);
        if (!comma) break;
        q = comma + 1;
    }
    {
        int rc = DbfSchemaManager_WriteSchemaBytes(hh->u.dbf.path, (const uint8_t*)buf, (int)(p - buf));
        free(buf);
        return rc == GMB_DB_OK ? GMB_DB_OK : GMB_DB_ERR;
    }
}

/* Lunghezza fisica del file (BYTES): il motore la conosce (DbfFile_GetFileLength), l'API DBF
 * non la esponeva (il managed usava GetFileLength del proprio motore). */
int64_t gmb_db_dbf_file_length(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return -1;
    return DbfEngine_GetFileLength(hh->u.dbf.engine);
}

int gmb_db_dbf_begin_group_commit(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    DbfEngine_BeginGroupCommit(hh->u.dbf.engine);
    return GMB_DB_OK;
}

int gmb_db_dbf_end_group_commit(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    DbfEngine_EndGroupCommit(hh->u.dbf.engine);
    return GMB_DB_OK;
}

int gmb_db_dbf_begin_transaction(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    return DbfEngine_BeginTransaction(hh->u.dbf.engine);
}

int gmb_db_dbf_commit(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_Commit(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}

int gmb_db_dbf_rollback(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    if (DbfEngine_Rollback(hh->u.dbf.engine) != GMB_DB_OK) return GMB_DB_ERR;
    dbf_cache_meta(hh);
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}


/* Nomi campo DBF separati da virgola — per il marshalling dict->CSV nel VM/C. */
int gmb_db_dbf_fields(int64_t h, char* out, int outCap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    const DbfField* fields;
    int n = 0, i, pos = 0;
    if (!hh || !hh->u.dbf.engine || !out || outCap <= 0) return GMB_DB_ERR;
    fields = DbfEngine_GetFields(hh->u.dbf.engine, &n);
    if (!fields) return GMB_DB_ERR;
    for (i = 0; i < n; i++) {
        if (pos >= outCap - 1) break;
        pos += snprintf(out + pos, (size_t)(outCap - pos), "%s%s",
            i ? "," : "", fields[i].Name);
    }
    return GMB_DB_OK;
}


/* Data ultimo aggiornamento (header DBF): YYYYMMDD -> stringa. */
int gmb_db_dbf_lupdate(int64_t h, char* out, int outCap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    const DbfHeader* hdr;
    if (!hh || !hh->u.dbf.engine || !out || outCap <= 0) return GMB_DB_ERR;
    hdr = DbfEngine_GetHeader(hh->u.dbf.engine);
    if (!hdr) return GMB_DB_ERR;
    /* L'header DBF scrive l'anno come DateTime.Now.Year % 100 (DbfFile.cs:275/348), NON
     * "anni dal 1900": con +1900 un file del 2026 (byte 26) dava 1926 (§ MiniTests/dbf/
     * dbf_replication.bas: VMC "19260911"). Il riferimento è il path PCode, che costruisce
     * GbDate(2000 + Year, Month, Day) e stampa "2026-09-11": stesso anno e stesso formato. */
    /* Il byte è "Year - 1900" (writer C, DbfFile_CreateNew: 126 per il 2026) oppure
     * "Year % 100" (writer C#): la regola sotto copre ENTRAMBI (126 -> 2026, 26 -> 2026). */
    {
        int yy = (int)hdr->Year < 100 ? 2000 + (int)hdr->Year : 1900 + (int)hdr->Year;
        snprintf(out, (size_t)outCap, "%04d-%02d-%02d", yy, (int)hdr->Month, (int)hdr->Day);
    }
    return GMB_DB_OK;
}


/* Replace campo per NOME (usa DbfEngine_ReplaceFieldName). */
int gmb_db_dbf_replace_field_name(int64_t h, const char* fieldName, const char* value)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine || !fieldName) return GMB_DB_ERR;
    if (DbfEngine_ReplaceFieldName(hh->u.dbf.engine, fieldName, value) != GMB_DB_OK) return GMB_DB_ERR;
    gmb_dbf_sync(hh);
    return GMB_DB_OK;
}


/* DBF.APPENDMANY(list): bulk insert da LIST OF UDT boxate (gmb_udt_box). Per ogni
 * elemento: risolve il layout UDT dal type_name (registrato dall'emitter con
 * gmb_type_register_udt + offsetof), legge i campi in ordine di schema e appende. */
/* Variante per gli emitter C: prende un ARRAY di valori boxati (l'array di UDT del C
 * generato) invece di una gmb_list_t già costruita — così l'emissione resta una ESPRESSIONE
 * pura (niente blocchi `({…})` dentro gli statement, che rompevano le label del gestore
 * errori) e ritorna il numero di record scritti. */
static int dbf_append_many_with_layout(int64_t h, gmb_list_t list, const char* layout);

int gmb_db_dbf_append_many_boxed(int64_t h, const gmb_val_t* vals, int n)
{
    gmb_list_t l = gmb_list_new();
    int i, rc = 0;
    if (!vals || n <= 0) return 0;
    for (i = 0; i < n; i++) gmb_list_add(&l, vals[i]);
    rc = dbf_append_many_with_layout(h, l, NULL);
    gmb_list_free(&l);
    /* Il runtime ritorna uno STATO (GMB_DB_OK = 0): il builtin, come IlRuntime.*AppendMany,
     * ritorna il NUMERO di record scritti (l'oracolo dei MiniTest è "appendmany: 2"). */
    /* append_many ritorna il NUMERO di record scritti (o <= 0 in errore): è il valore che
     * l'oracolo espone (IlRuntime.*AppendMany → records.Count). */
    return rc > 0 ? rc : 0;
}

int gmb_db_dbf_append_many_boxed_layout(int64_t h, const gmb_val_t* vals, int n, const char* layout)
{
    gmb_list_t l = gmb_list_new();
    int i, rc = 0;
    if (!vals || n <= 0) return 0;
    for (i = 0; i < n; i++) gmb_list_add(&l, vals[i]);
    rc = dbf_append_many_with_layout(h, l, layout);
    gmb_list_free(&l);
    return rc > 0 ? rc : 0;
}

int gmb_db_dbf_append_many(int64_t h, gmb_list_t list)
{
    return dbf_append_many_with_layout(h, list, NULL);
}

int gmb_db_dbf_append_many_layout(int64_t h, gmb_list_t list, const char* layout)
{
    return dbf_append_many_with_layout(h, list, layout);
}

/* Campo nel layout esplicito "nome:offset:tipo,..." (sintassi del registro UDT). */
static int dbf_layout_field(const char* layout, const char* field, long* off, int* type)
{
    const char* p = layout;
    size_t fl = strlen(field);
    while (p && *p) {
        const char* col1 = strchr(p, ':');
        if (!col1) break;
        if ((size_t)(col1 - p) == fl && strncasecmp(p, field, fl) == 0) {
            const char* col2;
            *off = atol(col1 + 1);
            col2 = strchr(col1 + 1, ':');
            *type = col2 ? atoi(col2 + 1) : 0;
            return 1;
        }
        {   const char* comma = strchr(p, ',');
            if (!comma) break;
            p = comma + 1; }
    }
    return 0;
}

static int dbf_append_many_with_layout(int64_t h, gmb_list_t list, const char* layout)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !hh->u.dbf.engine) return GMB_DB_ERR;
    char fieldsBuf[4096];
    if (gmb_db_dbf_fields(h, fieldsBuf, sizeof(fieldsBuf)) != GMB_DB_OK) return GMB_DB_ERR;
        /* Parse nomi campi schema: gmb_db_dbf_fields ritorna "ID,NAME" (solo nomi, ',' separati). */
    char fnames[GMB_DB_MAX_FIELDS][64];
    int nf = 0;
    {
        char* p = fieldsBuf;
        while (*p && nf < GMB_DB_MAX_FIELDS) {
            char* comma = strchr(p, ',');
            size_t fl = comma ? (size_t)(comma - p) : strlen(p);
            if (fl > 63) fl = 63;
            memcpy(fnames[nf], p, fl); fnames[nf][fl] = 0;
            nf++;
            if (!comma) break;
            p = comma + 1;
        }
    }
    int ok = 0;
    for (size_t i = 0; i < list.count; i++) {
        gmb_val_t v = gmb_list_get(list, (gmb_int_t)i);
        if (v.kind != GMB_TYPE_OBJECT || !v.v_ptr) continue;
        gmb_obj_t* o = (gmb_obj_t*)v.v_ptr;
        const char* tn = o->type_name;
        if (!tn || !*tn) continue;
        /* tn = "gmb_udt_Row" → "Row" */
        const char* udt = strstr(tn, "gmb_udt_");
        udt = udt ? udt + strlen("gmb_udt_") : tn;
        const uint8_t* base = (const uint8_t*)o->data;
        /* Valori come LISTA (non un CSV in char[4096]): una stringa con virgola non
         * spostava piu' i campi e una tabella larga (22 campi da 200 = 4.4 KB) non veniva
         * troncata a 4095 byte. Le celle sono dinamiche (memo/stringhe intere). */
        char* vals[GMB_DB_MAX_FIELDS];
        int f;
        for (f = 0; f < nf; f++) vals[f] = NULL;
        for (f = 0; f < nf; f++) {
            long off = 0; int t = 0;
            if (layout && layout[0]) {
                if (dbf_layout_field(layout, fnames[f], &off, &t))
                    vals[f] = gmb_type_udt_read_field_alloc(base, off, t);
            } else if (gmb_type_udt_lookup(udt, fnames[f], &off, &t)) {
                vals[f] = gmb_type_udt_read_field_alloc(base, off, t);
            }
            if (!vals[f]) {
                vals[f] = (char*)malloc(1);
                if (vals[f]) vals[f][0] = 0;
            }
        }
        if (gmb_db_dbf_append_values(h, (const char* const*)vals, nf) == GMB_DB_OK) ok++;
        for (f = 0; f < nf; f++) free(vals[f]);
    }
    return ok;
}

/* Variante gmb_string_t di get_filter (C99: niente buffer inline nell'emitter). */
gmb_string_t gmb_db_dbf_get_filter_str(int64_t h)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    const char* f = NULL;
    if (hh && hh->u.dbf.engine) f = DbfEngine_GetFilterExpression(hh->u.dbf.engine);
    /* Nessun buffer fisso: un filtro lungo (>4095) veniva troncato nella stringa resa. */
    return gmb_string_alloc(f ? f : "");
}

/* ALIAS()/SELECTED() usati dagli emitter C (C99Native): stanno qui e non nel
 * runtime RDD perché devono consultare ENTRAMBI — l'alias dell'area DBF e quello RDD. */
gmb_string_t gmb_db_dbf_get_alias_str(int64_t h)
{
    char buf[128]; buf[0] = 0;
    if (gmb_db_dbf_get_alias(h, buf, (int)sizeof(buf)) != GMB_DB_OK) buf[0] = 0;
    return gmb_string_alloc(buf);
}

gmb_string_t gmb_alias(int area)
{
    char buf[128]; buf[0] = 0;
    (void)area;
    if (gmb_db_dbf_get_alias(gmb_db_current_dbf(), buf, (int)sizeof(buf)) != GMB_DB_OK || !buf[0])
        gmb_rdd_alias(buf, (int)sizeof(buf));
    return gmb_string_alloc(buf);
}

int gmb_db_current_area(void)
{
    int64_t h = gmb_db_current_dbf();
    if (h <= 0) return 0;
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.area : 0;
}

int gmb_db_area_of_alias(const char* alias)
{
    int64_t h = gmb_db_dbf_find_handle_by_alias(alias);
    if (h <= 0) return 0;
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    return hh ? hh->u.dbf.area : 0;
}

gmb_double_t gmb_selected(const char* alias)
{
    if (!alias || !alias[0]) return 0;
    /* `SELECTED(<numero>)` e `<numero>` passato come stringa: è il NUMERO d'area 1-based,
     * non un alias. Ritorna l'area se è aperta, altrimenti 0 (parità IL/PCode). */
    {
        char* end = NULL;
        double n = strtod(alias, &end);
        if (end && end != alias && *end == 0 && n >= 1 && n <= 65535 && n == (double)(int)n)
            return gmb_db_dbf_find_handle_by_area((int)n) > 0 ? n : 0;
    }
    {
        /* ISAM: gli alias ISAM sono in g_handles[].u.isam.alias (gmb_db_isam_set_alias),
         * NON nel registro RDD → gmb_rdd_select_alias dava 0 (ISAM.SELECTED=0 sulle gambe C). */
        int64_t ih = gmb_db_isam_selected(alias);
        if (ih > 0) return (gmb_double_t)ih;
    }
    return (gmb_double_t)gmb_rdd_select_alias(alias);
}

/* SET/GET ALIAS dell'area DBF: ALIAS() e SELECTED() nel mondo C (una sola area). */
int gmb_db_dbf_set_alias(int64_t h, const char* alias)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh) return GMB_DB_ERR;
    snprintf(hh->u.dbf.alias, sizeof(hh->u.dbf.alias), "%s", alias ? alias : "");
    return GMB_DB_OK;
}

int gmb_db_dbf_get_alias(int64_t h, char* out, int cap)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (!hh || !out || cap <= 0) return GMB_DB_ERR;
    snprintf(out, (size_t)cap, "%s", hh->u.dbf.alias);
    return GMB_DB_OK;
}

int64_t gmb_db_dbf_find_handle_by_area(int area)
{
    if (area <= 0) return 0;
    for (int64_t i = 1; i < GMB_DB_MAX_HANDLES; i++) {
        if (g_handles[i].kind != GMB_H_DBF) continue;
        if (g_handles[i].u.dbf.area == area) return i;
    }
    return 0;
}

int64_t gmb_db_dbf_find_handle_by_alias(const char* alias)
{
    if (!alias || !alias[0]) return 0;
    char buf[64];
    for (int64_t i = 1; i < GMB_DB_MAX_HANDLES; i++) {
        if (g_handles[i].kind != GMB_H_DBF) continue;
        if (gmb_db_dbf_get_alias(i, buf, (int)sizeof(buf)) != GMB_DB_OK) continue;
        if (strcasecmp(buf, alias) == 0) return i;
    }
    return 0;
}

/* INDEXORD: numero dell'ordine attivo (0 = fisico) — LongType in StdLib, NON una stringa. */
gmb_double_t gmb_indexord_dbl(int area)
{
    /* L'area CORRENTE può essere ISAM o DBF: prima si guardava solo il DBF, quindi con
     * `ISAM OPEN … INDEXED BY ID` INDEXORD() rispondeva 0 anche avendo un ordine attivo
     * (divergenza con IL/PCode trovata dallo sweep 2026-11-17, `isam/isam_gap_probe`). */
    int64_t hisam = gmb_db_current_isam();
    if (hisam > 0) {
        int ord = gmb_db_isam_get_order(hisam);
        if (ord > 0) return (gmb_double_t)ord;
    }
    {
        gmb_handle_t* hh = gmb_db_get(gmb_db_current_dbf(), GMB_H_DBF);
        (void)area;
        return hh ? (gmb_double_t)hh->u.dbf.active_order : 0.0;
    }
}

/* INDEXORD/INDEXKEY/NETERR/FIELDTYPE: REFERENZIATI dal transpiler C#
 * (C99CodeEmitter.Builtin.Core.cs: gmb_indexord/gmb_indexkey/gmb_neterr/gmb_fieldtype) e mai
 * definiti → il C generato non compilava. Vivono nel runtime DBF condiviso (§0bis). */
gmb_string_t gmb_indexord(int area)
{
    int64_t h = gmb_db_current_dbf();
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int ai;
    (void)area;
    if (!hh || hh->u.dbf.active_order <= 0) return gmb_string_alloc("");
    ai = hh->u.dbf.active_order - 1;
    if (ai >= hh->u.dbf.index_count) return gmb_string_alloc("");
    {
        const char* p = strrchr(hh->u.dbf.index_path[ai], '/');
        return gmb_string_alloc(p ? p + 1 : hh->u.dbf.index_path[ai]);
    }
}

gmb_string_t gmb_indexkey(int area)
{
    int64_t h = gmb_db_current_dbf();
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    int ai;
    char buf[128]; buf[0] = 0;
    (void)area;
    if (!hh || hh->u.dbf.active_order <= 0) return gmb_string_alloc("");
    ai = hh->u.dbf.active_order - 1;
    if (ai >= hh->u.dbf.index_count) return gmb_string_alloc("");
    if (gmb_db_dbf_field_name(h, hh->u.dbf.index_key_field[ai], buf, (int)sizeof(buf)) != GMB_DB_OK) buf[0] = 0;
    return gmb_string_alloc(buf);
}

/* NETERR: il motore C delle aree non ha un layer di rete → nessun errore di rete (0).
 * Non è uno stub silenzioso: è l'assenza del sottosistema, dichiarata qui. */
gmb_double_t gmb_neterr(int area)
{
    (void)area;
    return 0.0;
}

/* FIELDTYPE(n): lettera del tipo DBF del campo n (C/N/L/D/...) come stringa. */
gmb_string_t gmb_fieldtype(int idx)
{
    int64_t h = gmb_db_current_dbf();
    int t = gmb_db_dbf_field_type(h, idx);
    char buf[8];
    buf[0] = (char)(t ? t : 'C');
    buf[1] = 0;
    return gmb_string_alloc(buf);
}

/* SETREPLICATION come espressione: ritorna il PATH del log (StringType), vuoto se fallisce
 * — stessa semantica di IlRuntime.DbfSetReplication e del ramo PCode. */
gmb_string_t gmb_db_dbf_set_replication_str(int64_t h, const char* logPath)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    if (gmb_db_dbf_set_replication(h, logPath) != GMB_DB_OK) return gmb_string_alloc("");
    /* Ritorna il path RISOLTO dal motore, non quello passato: `DbfEngine_SetReplication`
     * trasforma "."/"DEFAULT" in `<percorso tabella>.repl` (identica regola del motore di
     * riferimento, `modules/Database/DBF/DbfEngine.cs:SetReplication`), e il backend IL indeed
     * ritorna quel path. Prima si ritornava la stringa in ingresso → con
     * `DBF.SETREPLICATION(Primary, ".")` la VM/C stampava `Replication log: .` mentre IL
     * stampava `/.../work/dbf_repl.dbf.repl` (misurato su DbfReplication.bas). */
    if (hh && hh->u.dbf.engine)
    {
        const char* rp = DbfEngine_GetReplicationLogPath(hh->u.dbf.engine);
        if (rp && rp[0]) return gmb_string_alloc(rp);
    }
    return gmb_string_alloc("");
}

/* LOOKUP come espressione (parity IlRuntime.DbfLookup / gmb_bf_446 codice 445). */
/* GET come espressione (C99/VM/C): testo completo del campo, allocato dinamicamente. */
gmb_string_t gmb_db_dbf_get_field_str(int64_t h, int idx)
{
    char* t = gmb_db_dbf_get_field_alloc(h, idx);
    gmb_string_t s = gmb_string_alloc(t ? t : "");
    if (t) free(t);
    return s;
}

gmb_string_t gmb_db_dbf_lookup_str(int64_t h, const char* retField, const char* searchVal, const char* searchField)
{
    char* t = dbf_lookup_alloc(h, retField, searchVal, searchField);
    gmb_string_t s = gmb_string_alloc(t ? t : "");
    if (t) free(t);
    return s;
}

/* Versione STRINGA di field_name / relation_key: l'emitter C99Native (e i backend che
 * devono produrre un'espressione) non possono usare le varianti con buffer di uscita. */
gmb_string_t gmb_db_dbf_field_name_str(int64_t h, int idx)
{
    char buf[64]; buf[0] = 0;
    if (gmb_db_dbf_field_name(h, idx, buf, (int)sizeof(buf)) != GMB_DB_OK) buf[0] = 0;
    return gmb_string_alloc(buf);
}

gmb_string_t gmb_db_dbf_relation_key_str(int64_t h)
{
    char buf[512]; buf[0] = 0;
    if (gmb_db_dbf_relation_key(h, buf, (int)sizeof(buf)) != GMB_DB_OK) buf[0] = 0;
    return gmb_string_alloc(buf);
}

gmb_string_t gmb_db_dbf_lupdate_str(int64_t h)
{
    char buf[64]; buf[0] = 0;
    gmb_db_dbf_lupdate(h, buf, sizeof(buf));
    return gmb_string_alloc(buf);
}

/* ══════════════════════════════════════════════════════════════════════════
 * DBF EXPORT / IMPORT (CSV, JSON) — parità con IlRuntime.ExportToFile/ImportFromFile.
 * Formato CSV: riga di intestazione coi nomi campo, poi un record per riga, valori
 * RFC 4180 (virgolette se contengono , " CR LF). Formato JSON: array di oggetti indentato
 * a 2 spazi (`"campo": valore`), numeri/bool nativi, resto stringa.
 * fmt: 0 = CSV, 1 = JSON. I record cancellati sono esportati come gli altri (parità C#).
 * ════════════════════════════════════════════════════════════════════════ */
static void dbfx_trim(char* s)
{
    char* e = s + strlen(s);
    char* b = s;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
    while (*b == ' ' || *b == '\t') b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

static void dbfx_csv_put(FILE* f, const char* v)
{
    int q = 0; const char* p;
    for (p = v; *p; p++) if (*p == ',' || *p == '"' || *p == '\n' || *p == '\r') { q = 1; break; }
    if (!q) { fputs(v, f); return; }
    fputc('"', f);
    for (p = v; *p; p++) { if (*p == '"') fputc('"', f); fputc(*p, f); }
    fputc('"', f);
}

static void dbfx_json_str(FILE* f, const char* v)
{
    const char* p;
    fputc('"', f);
    for (p = v; *p; p++) {
        unsigned char ch = (unsigned char)*p;
        if (ch == '"') fputs("\\\"", f);
        else if (ch == '\\') fputs("\\\\", f);
        else if (ch == '\n') fputs("\\n", f);
        else if (ch == '\r') fputs("\\r", f);
        else if (ch == '\t') fputs("\\t", f);
        else if (ch < 0x20) fprintf(f, "\\u%04x", ch);
        else fputc((int)ch, f);
    }
    fputc('"', f);
}

int gmb_db_dbf_export(int64_t h, const char* path, int fmt)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    FILE* f; int nf, i, first = 1;
    if (!hh || !path || !*path) return GMB_DB_ERR;
    nf = gmb_db_dbf_field_count(h);
    if (nf <= 0) return GMB_DB_ERR;
    f = fopen(path, "w");
    if (!f) return GMB_DB_ERR;
    if (fmt == 0) {
        for (i = 0; i < nf; i++) {
            char nm[64]; nm[0] = 0;
            gmb_db_dbf_field_name(h, i, nm, (int)sizeof(nm));
            if (i) fputc(',', f);
            dbfx_csv_put(f, nm);
        }
        fputc('\n', f);
    } else fputs("[\n", f);
    gmb_db_dbf_gotop(h);
    while (!gmb_db_dbf_eof(h)) {
        if (fmt == 1) { fputs(first ? "  {\n" : ",\n  {\n", f); }
        first = 0;
        for (i = 0; i < nf; i++) {
            char nm[64]; int ty;
            char* txt;
            nm[0] = 0;
            gmb_db_dbf_field_name(h, i, nm, (int)sizeof(nm));
            /* Cella DINAMICA: prima txt[512] troncava i MEMO oltre 511 byte (export CSV/JSON
             * perdeva la coda del valore). */
            txt = gmb_db_dbf_get_field_alloc(h, i);
            if (!txt) { txt = (char*)calloc(1, 1); if (!txt) { fclose(f); return GMB_DB_ERR; } }
            ty = gmb_db_dbf_field_type(h, i);
            if (ty == 'N' || ty == 'F' || ty == 'I' || ty == 'B' || ty == 'Y') {
                dbfx_trim(txt);   /* numerici: spazi ai due lati = padding */
            } else {
                /* Caratteri/Memo: lo spazio INIZIALE e' DATO, si toglie solo il padding
                 * finale (prima dbfx_trim toglieva anche il leading: `" abc"` esportato
                 * diventava `abc`, perdita di dato nel round-trip CSV/JSON). */
                char* e = txt + strlen(txt);
                while (e > txt && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\r' || e[-1] == '\n')) *--e = 0;
            }
            if (fmt == 0) {
                if (i) fputc(',', f);
                dbfx_csv_put(f, txt);
            } else {
                fputs("    ", f); dbfx_json_str(f, nm); fputs(": ", f);
                if ((ty == 'N' || ty == 'F' || ty == 'I' || ty == 'B' || ty == 'Y') && txt[0]) fputs(txt, f);
                else if (ty == 'L') fputs((txt[0] == 'T' || txt[0] == 't' || txt[0] == 'Y' || txt[0] == 'y' || txt[0] == '1') ? "true" : "false", f);
                else dbfx_json_str(f, txt);
                fputs(i + 1 < nf ? ",\n" : "\n", f);
            }
            free(txt);
        }
        if (fmt == 0) fputc('\n', f); else fputs("  }", f);
        gmb_db_dbf_skip(h, 1);
    }
    if (fmt == 1) fputs(first ? "]" : "\n]", f);
    fclose(f);
    return GMB_DB_OK;
}

/* Legge l'intero file in memoria (NUL-terminato); NULL se assente. */
static char* dbfx_slurp(const char* path)
{
    FILE* f = fopen(path, "rb"); long n; char* b;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n < 0) { fclose(f); return NULL; }
    b = (char*)malloc((size_t)n + 1);
    if (!b) { fclose(f); return NULL; }
    if (n > 0 && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); fclose(f); return NULL; }
    b[n] = 0; fclose(f);
    if (n >= 3 && (unsigned char)b[0] == 0xEF && (unsigned char)b[1] == 0xBB && (unsigned char)b[2] == 0xBF)
        memmove(b, b + 3, (size_t)n - 2);
    return b;
}

/* ── Import dinamico: celle e liste senza tetti ─────────────────────────────
 * Prima ogni valore era copiato in `char[512]` (troncamento a 511 byte) e i campi
 * erano limitati a 64 (DBFX_MAXF). Ora le celle e le liste crescono con realloc:
 * EXPORT/IMPORT round-trip di MEMO lunghi e tabelle larghe. */

typedef struct { char* s; size_t cap, len; } DbfxBuf;
typedef struct { char** items; int n, cap; } DbfxList;

static char* dbfx_strdup(const char* s)
{
    size_t n = s ? strlen(s) : 0;
    char* d = (char*)malloc(n + 1);
    if (!d) return NULL;
    if (n) memcpy(d, s, n);
    d[n] = 0;
    return d;
}

static int dbfx_buf_reserve(DbfxBuf* b, size_t need)
{
    size_t nc = b->cap ? b->cap : 64;
    char* nb;
    if (need <= b->cap) return 0;
    while (nc < need) nc *= 2;
    nb = (char*)realloc(b->s, nc);
    if (!nb) return -1;
    b->s = nb;
    b->cap = nc;
    return 0;
}

static int dbfx_buf_putc(DbfxBuf* b, char c)
{
    if (dbfx_buf_reserve(b, b->len + 2) != 0) return -1;
    b->s[b->len++] = c;
    b->s[b->len] = 0;
    return 0;
}

static void dbfx_buf_reset(DbfxBuf* b)
{
    b->len = 0;
    if (b->s) b->s[0] = 0;
}

static int dbfx_list_push(DbfxList* l, const char* s)
{
    if (l->n == l->cap) {
        int nc = l->cap ? l->cap * 2 : 16;
        char** ni = (char**)realloc(l->items, (size_t)nc * sizeof(char*));
        if (!ni) return -1;
        l->items = ni;
        l->cap = nc;
    }
    l->items[l->n] = dbfx_strdup(s ? s : "");
    if (!l->items[l->n]) return -1;
    l->n++;
    return 0;
}

static void dbfx_list_clear(DbfxList* l)
{
    int i;
    for (i = 0; i < l->n; i++) free(l->items[i]);
    l->n = 0;
}

static void dbfx_list_free(DbfxList* l)
{
    dbfx_list_clear(l);
    free(l->items);
    l->items = NULL;
    l->cap = 0;
}

/* Un record importato: nome campo → valore testuale. */
static int dbfx_put_record(int64_t h, gmb_handle_t* hh, char* const* names, char* const* vals, int n)
{
    int i;
    if (gmb_db_dbf_append_blank(h) != GMB_DB_OK) return GMB_DB_ERR;
    for (i = 0; i < n; i++) {
        int idx = dbf_field_index_public(hh, names[i]);
        if (idx >= 0) gmb_db_dbf_replace_field(h, idx, vals[i]);
    }
    return GMB_DB_OK;
}

static int dbfx_import_csv(int64_t h, gmb_handle_t* hh, char* s)
{
    DbfxList names = {0}, vals = {0};
    DbfxBuf cell = {0};
    int header = 1, inq = 0, rows = 0, bad = 0;
    for (;; s++) {
        char ch = *s;
        int end = (ch == 0);
        if (inq) {
            if (ch == '"') {
                if (s[1] == '"') { if (dbfx_buf_putc(&cell, '"') != 0) { bad = 1; break; } s++; }
                else inq = 0;
            } else if (!end) {
                if (dbfx_buf_putc(&cell, ch) != 0) { bad = 1; break; }
            }
        } else if (ch == '"') inq = 1;
        else if (ch == ',' || ch == '\n' || end) {
            if (!(end && cell.len == 0 && vals.n == 0)) {
                if (!cell.s && dbfx_buf_putc(&cell, 0) != 0) { bad = 1; break; }
                cell.len = cell.s ? strlen(cell.s) : 0;
                if (header) {
                    dbfx_trim(cell.s);
                    if (dbfx_list_push(&names, cell.s) != 0) { bad = 1; break; }
                } else if (dbfx_list_push(&vals, cell.s) != 0) { bad = 1; break; }
            }
            dbfx_buf_reset(&cell);
            if (ch == '\n' || end) {
                if (header) header = 0;
                else if (vals.n > 0) {
                    int n = vals.n < names.n ? vals.n : names.n;
                    if (dbfx_put_record(h, hh, names.items, vals.items, n) == GMB_DB_OK) rows++;
                    dbfx_list_clear(&vals);
                }
            }
        } else if (ch != '\r') {
            if (dbfx_buf_putc(&cell, ch) != 0) { bad = 1; break; }
        }
        if (end) break;
    }
    free(cell.s);
    dbfx_list_free(&names);
    dbfx_list_free(&vals);
    return bad ? -1 : rows;
}

static int dbfx_import_json(int64_t h, gmb_handle_t* hh, char* s)
{
    DbfxList names = {0}, vals = {0};
    DbfxBuf v = {0};
    int rows = 0, bad = 0;
    while (*s && *s != '{') s++;
    while (*s == '{') {
        s++;
        for (;;) {
            char key[256];
            int kl = 0;
            while (*s && *s != '"' && *s != '}') s++;
            if (*s != '"') break;
            s++;
            while (*s && *s != '"') { if (kl < (int)sizeof(key) - 1) key[kl++] = *s; s++; }
            key[kl] = 0;
            if (*s == '"') s++;
            while (*s && *s != ':') s++;
            if (*s == ':') s++;
            while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
            dbfx_buf_reset(&v);
            if (*s == '"') {
                s++;
                while (*s && *s != '"') {
                    char c = *s;
                    if (c == '\\' && s[1]) {
                        s++; c = *s;
                        if (c == 'n') c = '\n'; else if (c == 'r') c = '\r'; else if (c == 't') c = '\t';
                        else if (c == 'u' && s[1] && s[2] && s[3] && s[4]) {
                            char hx[5]; memcpy(hx, s + 1, 4); hx[4] = 0;
                            c = (char)strtol(hx, NULL, 16); s += 4;
                        }
                    }
                    if (dbfx_buf_putc(&v, c) != 0) { bad = 1; break; }
                    s++;
                }
                if (bad) break;
                if (*s == '"') s++;
            } else {
                while (*s && *s != ',' && *s != '}' && *s != '\n' && *s != '\r') {
                    if (dbfx_buf_putc(&v, *s) != 0) { bad = 1; break; }
                    s++;
                }
                if (bad) break;
                if (!v.s && dbfx_buf_putc(&v, 0) != 0) { bad = 1; break; }
                dbfx_trim(v.s);
                v.len = strlen(v.s);
                if (strcmp(v.s, "true") == 0) { dbfx_buf_reset(&v); dbfx_buf_putc(&v, 'T'); }
                else if (strcmp(v.s, "false") == 0) { dbfx_buf_reset(&v); dbfx_buf_putc(&v, 'F'); }
                else if (strcmp(v.s, "null") == 0) dbfx_buf_reset(&v);
            }
            if (dbfx_list_push(&names, key) != 0 || dbfx_list_push(&vals, v.s ? v.s : "") != 0) {
                bad = 1;
                break;
            }
        }
        if (bad) break;
        while (*s && *s != '}') s++;
        if (*s == '}') s++;
        if (names.n > 0 && dbfx_put_record(h, hh, names.items, vals.items, names.n) == GMB_DB_OK) rows++;
        dbfx_list_clear(&names);
        dbfx_list_clear(&vals);
        while (*s && *s != '{' && *s != ']') s++;
    }
    free(v.s);
    dbfx_list_free(&names);
    dbfx_list_free(&vals);
    return bad ? -1 : rows;
}

int gmb_db_dbf_import(int64_t h, const char* path, int fmt)
{
    gmb_handle_t* hh = gmb_db_get(h, GMB_H_DBF);
    char* buf; int rows;
    if (!hh || !path || !*path) return GMB_DB_ERR;
    buf = dbfx_slurp(path);
    if (!buf) return GMB_DB_ERR;
    rows = fmt == 1 ? dbfx_import_json(h, hh, buf) : dbfx_import_csv(h, hh, buf);
    free(buf);
    /* IMPORT APPENDE record al file: la cache meta dell'handle (rec_count per LASTREC,
     * campi) va riletta, altrimenti LASTREC resta quella di PRIMA dell'import (misurato:
     * 2 import su un'area da 2 record davano 2 invece di 4/6). */
    if (rows >= 0) dbf_cache_meta(hh);
    gmb_db_dbf_gotop(h);
    return rows >= 0 ? GMB_DB_OK : GMB_DB_ERR;
}
