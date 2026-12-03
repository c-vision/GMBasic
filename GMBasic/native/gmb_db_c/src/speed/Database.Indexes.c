/* FILE: native/gmb_db_c/src/SPEED/Database.Indexes.c */
/* Port 1:1 di modules/Database/SPEED/Database.Indexes.cs */
/* Ogni riga del C# è sotto come // — nessun commento, attributo o riga persa. */
#include "../../include/gmb_db_port.h"
#include <unistd.h>

/* --- C# originale --- */
//// FILE: Basic.Databases.Speed.Database.Indexes
//// ReSharper disable InconsistentNaming
//// ReSharper disable CheckNamespace
//
//namespace Basic.Databases.Speed;
//
//public partial class Database
//{
//    /// <summary>
//    /// Creates a secondary index table, registers it in the main table schema, and populates it.
//    /// </summary>
//    /// <param name="mainTableId">Main table identifier.</param>
//    /// <param name="indexDef">Secondary index definition.</param>
//    /// <param name="keyEvaluator">Optional evaluator for complex key expressions.</param>
//    /// <returns>Metadata for the new index table.</returns>
//    public TableMetadata CreateSecondaryIndex(int mainTableId, Config.SpeedIndexDefinition indexDef,
//        ExpressionEvaluator? keyEvaluator = null)
//    {
//        ArgumentNullException.ThrowIfNull(indexDef);
//        if (!Manifest.TryGetTable(mainTableId, out var mainMeta) || mainMeta is null)
//            throw new InvalidOperationException($"Tabella con ID {mainTableId} non trovata.");
//
//        if (keyEvaluator is not null)
//            _indexKeyEvaluators[mainTableId] = keyEvaluator;
//
//        var indexTableName = GetIndexTableName(mainMeta.Name, indexDef.Name);
//        if (Manifest.TryGetTable(indexTableName, out var existing) && existing is not null)
//            return existing;
//
//        var indexSchema = BuildIndexTableSchema(mainMeta.Name, indexDef);
//        lock (_lock)
//        {
//            Manifest.AddSecondaryIndex(mainMeta.Name, indexDef);
//            var indexMeta = Manifest.CreateTable(indexSchema);
//            _tableLocks.TryAdd(indexMeta.Id, new object());
//            PopulateIndexTable(mainTableId, indexMeta.Id, indexDef);
//            Manifest.Save();
//            return indexMeta;
//        }
//    }
//
//    /// <summary>
//    /// Validates manifest readability and SST file presence; optionally compares index row counts.
//    /// ponytail: index row count vs main table is O(n) scan — skipped when main table exceeds 10k rows.
//    /// </summary>
//    /// <returns>Validation outcome.</returns>
//    public (bool IsValid, string Message) ValidateIntegrity() =>
//        ValidateSecondaryIndexCounts(enforceAllTableSizes: false);
//
//    /// <summary>
//    /// Offline/ops integrity: SST footers + secondary index row counts without the 10k cap.
//    /// ponytail: O(n) per table — CLI <c>validate --full</c> only; runtime uses <see cref="ValidateIntegrityQuick"/>.
//    /// </summary>
//    /// <returns>Validation outcome.</returns>
//    public (bool IsValid, string Message) ValidateIntegrityFull()
//    {
//        var quick = ValidateIntegrityQuick();
//        if (!quick.IsValid)
//        {
//            return quick;
//        }
//
//        return ValidateSecondaryIndexCounts(enforceAllTableSizes: true);
//    }
//
//    private (bool IsValid, string Message) ValidateSecondaryIndexCounts(bool enforceAllTableSizes)
//    {
//        var errors = new List<string>();
//        try
//        {
//            foreach (var table in Manifest.GetAllTables())
//            {
//                foreach (var level in table.SstFilesByLevel.Keys.OrderBy(k => k))
//                {
//                    foreach (var fileName in table.GetFilesForLevel(level))
//                    {
//                        var path = Path.Combine(DatabasePath, Config.SstDirectoryName, fileName);
//                        if (!File.Exists(path))
//                        {
//                            errors.Add($"SST mancante per tabella '{table.Name}': {fileName}");
//                        }
//                    }
//                }
//            }
//
//            foreach (var table in Manifest.GetAllTables().Where(t => !IsIndexTableName(t.Name)))
//            {
//                if (table.Schema.SecondaryKeys.Count == 0) continue;
//                var mainCount = Scan(table.Id).Count(kvp => kvp.Value is not null);
//                if (!enforceAllTableSizes && mainCount > 10_000) continue;
//
//                foreach (var indexDef in table.Schema.SecondaryKeys)
//                {
//                    var indexTableName = GetIndexTableName(table.Name, indexDef.Name);
//                    if (!Manifest.TryGetTable(indexTableName, out var indexMeta) || indexMeta is null)
//                    {
//                        errors.Add($"Tabella-indice mancante: {indexTableName}");
//                        continue;
//                    }
//
//                    var indexCount = Scan(indexMeta.Id).Count(kvp => kvp.Value is not null);
//                    if (indexCount != mainCount)
//                    {
//                        errors.Add(
//                            $"Conteggio indice '{indexDef.Name}' ({indexCount}) != main '{table.Name}' ({mainCount})");
//                    }
//                }
//            }
//        }
//        catch (Exception ex)
//        {
//            return (false, ex.Message);
//        }
//
//        return errors.Count == 0 ? (true, "OK") : (false, string.Join("; ", errors));
//    }
//
//    /// <summary>
//    /// Fast integrity check: manifest SST presence + readable SST footers + O(1) manifest row-count sanity when trusted.
//    /// ponytail: no O(n) scan — use <see cref="ValidateIntegrityFull"/> for full index parity offline.
//    /// </summary>
//    /// <returns>Validation outcome.</returns>
//    public (bool IsValid, string Message) ValidateIntegrityQuick()
//    {
//        var errors = new List<string>();
//        try
//        {
//            foreach (var table in Manifest.GetAllTables())
//            {
//                foreach (var level in table.SstFilesByLevel.Keys.OrderBy(k => k))
//                {
//                    foreach (var fileName in table.GetFilesForLevel(level))
//                    {
//                        var path = Path.Combine(DatabasePath, Config.SstDirectoryName, fileName);
//                        if (!File.Exists(path))
//                        {
//                            errors.Add($"SST mancante per tabella '{table.Name}': {fileName}");
//                            continue;
//                        }
//
//                        if (!SstReader.TryValidateFooter(path, out var footerError))
//                        {
//                            errors.Add($"SST non leggibile '{fileName}': {footerError}");
//                        }
//                    }
//                }
//            }
//
//            foreach (var table in Manifest.GetAllTables().Where(t => !IsIndexTableName(t.Name)))
//            {
//                if (table.Schema.SecondaryKeys.Count == 0) continue;
//                if (!Manifest.IsRowCountTrusted(table.Id)) continue;
//
//                var mainCount = Manifest.GetRowCount(table.Id);
//                foreach (var indexDef in table.Schema.SecondaryKeys)
//                {
//                    var indexTableName = GetIndexTableName(table.Name, indexDef.Name);
//                    if (!Manifest.TryGetTable(indexTableName, out var indexMeta) || indexMeta is null)
//                    {
//                        errors.Add($"Tabella-indice mancante: {indexTableName}");
//                        continue;
//                    }
//
//                    if (!Manifest.IsRowCountTrusted(indexMeta.Id)) continue;
//
//                    var indexCount = Manifest.GetRowCount(indexMeta.Id);
//                    if (indexCount != mainCount)
//                    {
//                        errors.Add(
//                            $"Conteggio manifest indice '{indexDef.Name}' ({indexCount}) != main '{table.Name}' ({mainCount})");
//                    }
//                }
//            }
//        }
//        catch (Exception ex)
//        {
//            return (false, ex.Message);
//        }
//
//        return errors.Count == 0 ? (true, "OK") : (false, string.Join("; ", errors));
//    }
//
//    private void EnsureSecondaryIndexTables(TableMetadata mainMeta)
//    {
//        if (mainMeta.Schema.SecondaryKeys.Count == 0) return;
//
//        lock (_lock)
//        {
//            foreach (var indexDef in mainMeta.Schema.SecondaryKeys)
//            {
//                var indexTableName = GetIndexTableName(mainMeta.Name, indexDef.Name);
//                if (Manifest.TryGetTable(indexTableName, out _))
//                    continue;
//
//                var indexSchema = BuildIndexTableSchema(mainMeta.Name, indexDef);
//                var indexMeta = Manifest.CreateTable(indexSchema);
//                _tableLocks.TryAdd(indexMeta.Id, new object());
//                PopulateIndexTable(mainMeta.Id, indexMeta.Id, indexDef);
//            }
//
//            Manifest.Save();
//        }
//    }
//
//    private void PopulateIndexTable(int mainTableId, int indexTableId, Config.SpeedIndexDefinition indexDef)
//    {
//        if (!Manifest.TryGetTable(mainTableId, out var mainMeta) || mainMeta is null) return;
//
//        var count = 0L;
//        foreach (var record in Scan(mainTableId))
//        {
//            if (record.Value is null) continue;
//            var row = DeserializeRecord(record.Value, mainMeta.Schema);
//            var indexKey = ComputeIndexKeyBytes(mainTableId, indexDef, row, mainMeta.Schema);
//            if (indexKey is null) continue;
//            WriteIndexEntry(indexTableId, indexKey, record.Key);
//            count++;
//        }
//
//        Manifest.SetRowCount(indexTableId, count);
//    }
//
//    private void MaintainSecondaryIndexesOnPut(int mainTableId, byte[] pk, byte[]? oldRecordBytes, byte[] newRecordBytes)
//    {
//        if (!Manifest.TryGetTable(mainTableId, out var mainMeta) || mainMeta is null) return;
//        if (mainMeta.Schema.SecondaryKeys.Count == 0) return;
//
//        var newRow = DeserializeRecord(newRecordBytes, mainMeta.Schema);
//        Dictionary<string, object?>? oldRow = oldRecordBytes is not null
//            ? DeserializeRecord(oldRecordBytes, mainMeta.Schema)
//            : null;
//
//        foreach (var indexDef in mainMeta.Schema.SecondaryKeys)
//        {
//            if (!TryResolveIndexTableId(mainMeta.Name, indexDef.Name, out var indexTableId)) continue;
//
//            if (oldRow is not null)
//            {
//                var oldIndexKey = ComputeIndexKeyBytes(mainTableId, indexDef, oldRow, mainMeta.Schema);
//                if (oldIndexKey is not null)
//                    WriteIndexDelete(indexTableId, oldIndexKey);
//            }
//
//            var newIndexKey = ComputeIndexKeyBytes(mainTableId, indexDef, newRow, mainMeta.Schema);
//            if (newIndexKey is not null)
//                WriteIndexEntry(indexTableId, newIndexKey, pk);
//        }
//    }
//
//    private void MaintainSecondaryIndexesOnDelete(int mainTableId, byte[] pk, byte[]? oldRecordBytes)
//    {
//        if (oldRecordBytes is null) return;
//        if (!Manifest.TryGetTable(mainTableId, out var mainMeta) || mainMeta is null) return;
//
//        var oldRow = DeserializeRecord(oldRecordBytes, mainMeta.Schema);
//        foreach (var indexDef in mainMeta.Schema.SecondaryKeys)
//        {
//            if (!TryResolveIndexTableId(mainMeta.Name, indexDef.Name, out var indexTableId)) continue;
//            var oldIndexKey = ComputeIndexKeyBytes(mainTableId, indexDef, oldRow, mainMeta.Schema);
//            if (oldIndexKey is not null)
//                WriteIndexDelete(indexTableId, oldIndexKey);
//        }
//    }
//
//    private void WriteIndexEntry(int indexTableId, byte[] indexKey, byte[] primaryKey)
//    {
//        AdjustRowCountOnSet(indexTableId, indexKey);
//        var wal = GetOrCreateWal(indexTableId);
//        wal.LogSet(indexTableId, indexKey, primaryKey);
//        MaybeFlushWal(wal);
//        GetOrCreateMemtable(indexTableId).Set(indexKey, primaryKey);
//    }
//
//    private void WriteIndexDelete(int indexTableId, byte[] indexKey)
//    {
//        AdjustRowCountOnDelete(indexTableId, indexKey);
//        var wal = GetOrCreateWal(indexTableId);
//        wal.LogDelete(indexTableId, indexKey);
//        MaybeFlushWal(wal);
//        GetOrCreateMemtable(indexTableId).Delete(indexKey);
//    }
//
//    private byte[]? ComputeIndexKeyBytes(int mainTableId, Config.SpeedIndexDefinition indexDef,
//        Dictionary<string, object?> row, Config.SpeedSchema schema)
//    {
//        object? keyObject;
//        if (_indexKeyEvaluators.TryGetValue(mainTableId, out var evaluator))
//        {
//            keyObject = evaluator(indexDef.KeyExpression, row);
//        }
//        else if (!TryGetFieldValue(row, indexDef.KeyExpression, out keyObject) &&
//                 !TryGetFieldValue(row, indexDef.Name, out keyObject))
//        {
//            // ponytail: complex expressions require SetIndexKeyEvaluator from GPM
//            return null;
//        }
//
//        return SpeedMarshaller.ToBytes(keyObject, indexDef.DataType, schema);
//    }
//
//    private static bool TryGetFieldValue(Dictionary<string, object?> row, string fieldName, out object? value) =>
//        row.TryGetValue(fieldName, out value);
//
//    private static Dictionary<string, object?> DeserializeRecord(byte[] recordBytes, Config.SpeedSchema schema) =>
//        (Dictionary<string, object?>)SpeedMarshaller.FromBytes(recordBytes, schema);
//
//    private static Config.SpeedSchema BuildIndexTableSchema(string mainTableName, Config.SpeedIndexDefinition indexDef)
//    {
//        return new Config.SpeedSchema(
//            GetIndexTableName(mainTableName, indexDef.Name),
//            [new Config.SpeedFieldSchema("PK", indexDef.DataType, indexDef.KeyLength)],
//            new Config.SpeedIndexDefinition(
//                indexDef.Name,
//                indexDef.KeyExpression,
//                indexDef.DataType,
//                indexDef.KeyLength,
//                true,
//                indexDef.IsUnsafe),
//            []);
//    }
//
//    private static string GetIndexTableName(string mainTableName, string indexName) =>
//        $"_idx_{mainTableName}_{indexName}";
//
//    private bool TryResolveIndexTableId(string mainTableName, string indexName, out int indexTableId)
//    {
//        indexTableId = -1;
//        var indexTableName = GetIndexTableName(mainTableName, indexName);
//        if (!Manifest.TryGetTable(indexTableName, out var indexMeta) || indexMeta is null)
//            return false;
//        indexTableId = indexMeta.Id;
//        return true;
//    }
//
//    private bool IsMainDataTable(int tableId)
//    {
//        if (!Manifest.TryGetTable(tableId, out var meta) || meta is null) return false;
//        return !IsIndexTableName(meta.Name);
//    }
//
//    private static bool IsIndexTableName(string tableName) =>
//        tableName.StartsWith("_idx_", StringComparison.Ordinal);
//
//    private bool HasSecondaryIndexes(int tableId)
//    {
//        if (!Manifest.TryGetTable(tableId, out var meta) || meta is null)
//        {
//            return false;
//        }
//
//        return meta.Schema.SecondaryKeys.Count > 0;
//    }
//
//    /// <summary>
//    /// Recupera il valore precedente per manutenzione indici: memtable prima, SST solo se assente in memoria.
//    /// ponytail: insert puro senza chiave in memtable evita scan SST (oldValue null).
//    /// </summary>
//    private byte[]? TryGetOldValueForIndex(int tableId, byte[] key)
//    {
//        var memtable = GetOrCreateMemtable(tableId);
//        if (memtable.Get(key, out var memValue))
//        {
//            return memValue;
//        }
//
//        return GetCommitted(tableId, key);
//    }
//
//    /// <summary>Reads committed state, bypassing the active transaction buffer.</summary>
//    private byte[]? GetCommitted(int tableId, byte[] key)
//    {
//        Memtable currentMemtable = GetOrCreateMemtable(tableId);
//        if (currentMemtable.Get(key, out var memValue)) return memValue;
//
//        if (Manifest.TryGetTable(tableId, out var tableMetadata) && tableMetadata != null)
//        {
//            foreach (var sstFileName in tableMetadata.SstFilesByLevel.Keys.OrderBy(k => k)
//                         .SelectMany(level => tableMetadata.GetFilesForLevel(level).Reverse()))
//            {
//                var reader = _sstReaderCache.GetOrAdd(Path.Combine(DatabasePath, Config.SstDirectoryName, sstFileName),
//                    path => new SstReader(path));
//                if (reader.TryFind(key, out var sstValue)) return sstValue;
//            }
//        }
//
//        return null;
//    }
//}

/* --- C (corrispondenza funzione-per-funzione: riempito file per file) --- */

#include <unistd.h>

static int db_idx_is_index_name(const char* name)
{
    return name && strncmp(name, "_idx_", 5) == 0;
}

int Database_IsMainDataTable(Database* self, int tableId)
{
    char name[128];
    if (!self || !Database_GetManifest(self)) return 0;
    if (!Manifest_TryGetTable(Database_GetManifest(self), tableId, name, (int)sizeof(name))) return 0;
    return !db_idx_is_index_name(name);
}

static int db_idx_resolve(Database* self, int mainTableId, const char* indexName, int* indexTableId)
{
    char mainName[128], idxName[256];
    if (!self || !indexName || !indexTableId) return 0;
    if (!Manifest_TryGetTable(Database_GetManifest(self), mainTableId, mainName, (int)sizeof(mainName)))
        return 0;
    Manifest_IndexTableName(mainName, indexName, idxName, (int)sizeof(idxName));
    return Manifest_TryGetTableByName(Database_GetManifest(self), idxName, indexTableId);
}

static const uint8_t* db_idx_key(const uint8_t* value, int valueLen, int keyLength, int* outLen)
{
    if (!value || valueLen <= 0) {
        *outLen = 0;
        return NULL;
    }
    if (keyLength > 0 && keyLength < valueLen) {
        *outLen = keyLength;
        return value;
    }
    *outLen = valueLen;
    return value;
}

/* Chiave d'indice da un record JSON (`{"Campo":valore,...}`): estrae il valore del
 * campo `field` e lo rende TESTO (i numeri senza decimali superflui), così l'ordine
 * lessicografico della tabella-indice segue il campo e non il testo dell'intero
 * record. Serve perché il motore C scrive i record come JSON (VM/C, C99Native e, da
 * 2026-12-02, anche IL/PCode): senza, `SpeedMarshaller_ExtractField` (formato binario)
 * falliva e `db_idx_key` usava il record INTERO come chiave, rendendo `SET ORDER`
 * un ordinamento per testo del record anziché per campo indicizzato. */
#define IDX_TAG_NUM  1
#define IDX_TAG_TEXT 2

static int db_idx_json_field_key(const uint8_t* value, int valueLen, const char* field,
                                 uint8_t** out, int* outLen)
{
    char stackbuf[4096];
    char* js;
    gmb_dict_t d;
    gmb_val_t v;
    gmb_string_t text = {0};   /* inizializzato: il ramo NUMERICO non lo assegna */
    int ok = 0;
    if (out) *out = NULL;
    if (outLen) *outLen = 0;
    if (!value || valueLen <= 0 || !field || !field[0]) return 0;
    if (value[0] != '{') return 0; /* non è JSON: lascia decidere agli altri percorsi */
    js = (valueLen + 1 <= (int)sizeof(stackbuf)) ? stackbuf : (char*)malloc((size_t)valueLen + 1);
    if (!js) return 0;
    memcpy(js, value, (size_t)valueLen);
    js[valueLen] = 0;
    memset(&d, 0, sizeof(d));
    gmb_json_parse_to_dict(js, &d);
    v = gmb_dict_get(d, field);
    /* TAG dell'encoding nel primo byte della chiave:
     *   0x01 = NUMERICO, seguito dal double "sortable" a 8 byte (ordine numerico sotto
     *          confronto lessicografico; il TESTO di un numero non lo conserva:
     *          "10" < "9" — con le chiavi testuali un range darebbe risultati sbagliati
     *          e `SET ORDER` un ordine lessicografico);
     *   0x02 = TESTO.
     * Il tag è costante per tutte le entry di un indice, quindi non altera l'ordine; e
     * rende i range dei due encoding DISGIUNTI, così il pianificatore può provarli
     * entrambi senza ambiguità (non serve conoscere il tipo del campo dal manifesto,
     * che su VM/C/PCode non è affidabile). */
    if (v.kind == GMB_TYPE_INT || v.kind == GMB_TYPE_DOUBLE || v.kind == GMB_TYPE_CURRENCY) {
        uint8_t* nb = (uint8_t*)malloc(9);
        if (nb) {
            nb[0] = IDX_TAG_NUM;
            gmb_speed_sortable_double_bytes(gmb_val_to_double(v), nb + 1);
            *out = nb;
            *outLen = 9;
            ok = 1;
        }
        gmb_dict_free(&d);
        if (js != stackbuf) free(js);
        return ok;
    }
    text = gmb_val_to_text(v);
    if (text.data && text.length > 0) {
        /* STRING*N: il record porta il campo RIEMPITO (`"A       "`), mentre il
         * letterale del WHERE non lo è (`"A"`). La chiave d'indice si costruisce
         * senza spazi/NUL finali, come fa il facade C# in lettura (TrimEnd). */
        size_t tl = text.length;
        while (tl > 0 && (text.data[tl - 1] == ' ' || text.data[tl - 1] == '\0')) tl--;
        if (tl > 0) {
            *out = (uint8_t*)malloc(tl + 1);
            if (*out) {
                (*out)[0] = IDX_TAG_TEXT;
                memcpy(*out + 1, text.data, tl);
                *outLen = (int)tl + 1;
                ok = 1;
            }
        }
    }
    gmb_string_free(&text);
    gmb_dict_free(&d);
    if (js != stackbuf) free(js);
    return ok;
}

static uint8_t* db_idx_materialize_key(Database* self, int tableId, const uint8_t* value, int valueLen,
                                       const char* keyExpression, int keyLength, int* outLen)
{
    uint8_t* extracted = NULL;
    int elen = 0;
    const uint8_t* k;
    uint8_t* copy;
    if (outLen) *outLen = 0;
    if (!self || !value || valueLen <= 0) return NULL;
    if (keyExpression && keyExpression[0] &&
        db_idx_json_field_key(value, valueLen, keyExpression, &extracted, &elen)) {
        /* keyLength non si applica: la chiave porta il tag + l'encoding completo. */
        if (outLen) *outLen = elen;
        return extracted;
    }
    if (keyExpression && keyExpression[0] &&
        Database_EvalIndexKey(self, tableId, keyExpression, value, valueLen, &extracted, &elen)) {
        if (keyLength > 0 && keyLength < elen) elen = keyLength;
        if (outLen) *outLen = elen;
        return extracted;
    }
    if (keyExpression && keyExpression[0] &&
        Manifest_FieldCount(Database_GetManifest(self), tableId) > 0 &&
        SpeedMarshaller_ExtractField(Database_GetManifest(self), tableId, value, valueLen,
                                     keyExpression, &extracted, &elen) && extracted) {
        if (keyLength > 0 && keyLength < elen) elen = keyLength;
        if (outLen) *outLen = elen;
        return extracted;
    }
    free(extracted);
    k = db_idx_key(value, valueLen, keyLength, outLen);
    if (!k || !outLen || *outLen <= 0) return NULL;
    copy = (uint8_t*)malloc((size_t)*outLen);
    if (!copy) return NULL;
    memcpy(copy, k, (size_t)*outLen);
    return copy;
}

/* ── Layout delle chiavi d'indice: chiave 0x00 0x00 pk ───────────────────────
 * La tabella-indice è una tabella SPEED come le altre e tiene UNA entry per RECORD:
 * la chiave deve quindi contenere anche la primary key. Il layout storico usava la
 * sola chiave (`Database_Set(indexTable, chiave, pk)`), quindi i record con lo
 * stesso valore si SOVRASCRIVEVANO: un indice su un campo non unico perdeva righe e
 * un WHERE indicizzato restituiva una riga invece di N.
 * Formato: escape(chiave) || 0x00 0x00 || pk, escape: 0x00 -> 0x00 0x01.
 * Il terminatore rende il prefisso univoco; il range [prefisso, prefisso||0x01)
 * seleziona esattamente le entry di quel valore. */
#define IDX_LAYOUT_MULTI 4

static int idx_esc_len(const uint8_t* k, int n)
{
    int i, len = 0;
    for (i = 0; i < n; i++) len += (k[i] == 0) ? 2 : 1;
    return len;
}

/* escape di `k` in `out`; ritorna la lunghezza scritta, -1 se non ci sta. */
static int idx_esc_into(const uint8_t* k, int n, uint8_t* out, int cap)
{
    int i, o = 0;
    for (i = 0; i < n; i++) {
        if (k[i] == 0) {
            if (o + 2 > cap) return -1;
            out[o++] = 0; out[o++] = 1;
        } else {
            if (o + 1 > cap) return -1;
            out[o++] = k[i];
        }
    }
    return o;
}

/* entry = escape(chiave) || 0x00 0x00 || pk */
static uint8_t* idx_compose(const uint8_t* key, int keyLen, const uint8_t* pk, int pkLen, int* outLen)
{
    uint8_t* out;
    int el, o;
    if (outLen) *outLen = 0;
    if (!key || keyLen <= 0 || !pk || pkLen <= 0) return NULL;
    el = idx_esc_len(key, keyLen);
    out = (uint8_t*)malloc((size_t)el + 2 + (size_t)pkLen);
    if (!out) return NULL;
    o = idx_esc_into(key, keyLen, out, el);
    if (o < 0) { free(out); return NULL; }
    out[o++] = 0; out[o++] = 0;
    memcpy(out + o, pk, (size_t)pkLen);
    o += pkLen;
    if (outLen) *outLen = o;
    return out;
}

/* prefisso = escape(chiave) || 0x00 0x00 ; fine = escape(chiave) || 0x00 0x01 */
static int idx_prefix_range(const uint8_t* key, int keyLen,
                            uint8_t** start, int* startLen, uint8_t** end, int* endLen)
{
    uint8_t *s, *e;
    int el, o;
    if (start) *start = NULL;
    if (end) *end = NULL;
    if (startLen) *startLen = 0;
    if (endLen) *endLen = 0;
    if (!key || keyLen <= 0) return 0;
    el = idx_esc_len(key, keyLen);
    s = (uint8_t*)malloc((size_t)el + 2);
    e = (uint8_t*)malloc((size_t)el + 2);
    if (!s || !e) { free(s); free(e); return 0; }
    o = idx_esc_into(key, keyLen, s, el);
    if (o < 0) { free(s); free(e); return 0; }
    memcpy(e, s, (size_t)o);
    s[o] = 0; s[o + 1] = 0;
    e[o] = 0; e[o + 1] = 1;
    if (start) *start = s; else free(s);
    if (startLen) *startLen = o + 2;
    if (end) *end = e; else free(e);
    if (endLen) *endLen = o + 2;
    return 1;
}

static void db_idx_write_entry(Database* self, int indexTableId, const uint8_t* indexKey, int indexKeyLen,
                              const uint8_t* pk, int pkLen)
{
    uint8_t* entry;
    int elen = 0;
    if (!self || !indexKey || indexKeyLen <= 0 || !pk || pkLen <= 0) return;
    entry = idx_compose(indexKey, indexKeyLen, pk, pkLen, &elen);
    if (!entry) return;
    Database_Set(self, indexTableId, entry, elen, pk, pkLen);
    free(entry);
}

static void db_idx_write_delete(Database* self, int indexTableId, const uint8_t* indexKey, int indexKeyLen,
                               const uint8_t* pk, int pkLen)
{
    uint8_t* entry;
    int elen = 0;
    if (!self || !indexKey || indexKeyLen <= 0) return;
    if (!pk || pkLen <= 0) { Database_Delete(self, indexTableId, indexKey, indexKeyLen); return; }
    entry = idx_compose(indexKey, indexKeyLen, pk, pkLen, &elen);
    if (!entry) return;
    Database_Delete(self, indexTableId, entry, elen);
    free(entry);
}

void Database_MaintainSecondaryIndexesOnPut(Database* self, int tableId,
                                            const uint8_t* pk, int pkLen,
                                            const uint8_t* oldVal, int oldLen,
                                            const uint8_t* newVal, int newLen)
{
    int n, i;
    if (!self || !Database_IsMainDataTable(self, tableId)) return;
    n = Manifest_SecondaryKeyCount(Database_GetManifest(self), tableId);
    for (i = 0; i < n; i++) {
        char iname[64], expr[64];
        int keyLength = 0, indexTableId = 0, klen = 0;
        const uint8_t* k;
        if (!Manifest_GetSecondaryKey(Database_GetManifest(self), tableId, i, iname, (int)sizeof(iname),
                                      expr, (int)sizeof(expr), &keyLength))
            continue;
        if (!db_idx_resolve(self, tableId, iname, &indexTableId)) continue;
        if (oldVal && oldLen > 0) {
            k = db_idx_materialize_key(self, tableId, oldVal, oldLen, expr, keyLength, &klen);
            if (k) { db_idx_write_delete(self, indexTableId, k, klen, pk, pkLen); free((void*)k); }
        }
        k = db_idx_materialize_key(self, tableId, newVal, newLen, expr, keyLength, &klen);
        if (k) { db_idx_write_entry(self, indexTableId, k, klen, pk, pkLen); free((void*)k); }
    }
}

void Database_MaintainSecondaryIndexesOnDelete(Database* self, int tableId,
                                               const uint8_t* pk, int pkLen,
                                               const uint8_t* oldVal, int oldLen)
{
    int n, i;
    if (!self || !oldVal || oldLen <= 0 || !Database_IsMainDataTable(self, tableId)) return;
    n = Manifest_SecondaryKeyCount(Database_GetManifest(self), tableId);
    for (i = 0; i < n; i++) {
        char iname[64], expr[64];
        int keyLength = 0, indexTableId = 0, klen = 0;
        const uint8_t* k;
        if (!Manifest_GetSecondaryKey(Database_GetManifest(self), tableId, i, iname, (int)sizeof(iname),
                                      expr, (int)sizeof(expr), &keyLength))
            continue;
        if (!db_idx_resolve(self, tableId, iname, &indexTableId)) continue;
        k = db_idx_materialize_key(self, tableId, oldVal, oldLen, expr, keyLength, &klen);
        if (k) { db_idx_write_delete(self, indexTableId, k, klen, pk, pkLen); free((void*)k); }
    }
}

int Database_CreateSecondaryIndex(Database* self, int mainTableId, const char* indexName,
                                  const char* keyExpression, int keyLength)
{
    char mainName[128], idxName[256];
    int existing = 0, indexTableId, keyLenDef = 0;
    DatabaseScan* scan;
    Manifest* man;
    if (!self || !indexName || !indexName[0]) return -1;
    man = Database_GetManifest(self);
    if (!man || !Manifest_TryGetTable(man, mainTableId, mainName, (int)sizeof(mainName))) return -1;
    if (db_idx_is_index_name(mainName)) return -1;
    Manifest_IndexTableName(mainName, indexName, idxName, (int)sizeof(idxName));
    if (Manifest_TryGetTableByName(man, idxName, &existing) && existing > 0) return existing;
    if (Manifest_AddSecondaryIndex(man, mainName, indexName, keyExpression, keyLength) != GMB_DB_OK)
        return -1;
    indexTableId = Database_CreateTable(self, idxName);
    if (indexTableId <= 0) return -1;
    keyLenDef = keyLength;
    {
        scan = Database_Scan(self, mainTableId);
    if (scan) {
        uint8_t *k = NULL, *v = NULL;
        int kl = 0, vl = 0;
        while (Database_ScanNext(scan, &k, &kl, &v, &vl)) {
            int ikl = 0;
            uint8_t* ik;
            if (v && vl > 0) {
                ik = db_idx_materialize_key(self, mainTableId, v, vl, keyExpression, keyLenDef, &ikl);
                if (ik) { db_idx_write_entry(self, indexTableId, ik, ikl, k, kl); free(ik); }
            }
            free(k);
            free(v);
        }
        Database_ScanDispose(scan);
    }
    }
    Manifest_Save(man);
    return indexTableId;
}

/* ── Ricostruzione degli indici scritti col layout storico ───────────────────
 * Un DB creato prima del layout multi-entry ha tabelle-indice con una entry per
 * valore (duplicati persi): si svuotano e si ricostruiscono dalla tabella principale,
 * poi si marca `KeyLayout = 2` nel manifest. Costa O(righe) UNA volta per database. */
int Database_MigrateIndexLayout(Database* self)
{
    Manifest* man;
    int n, t, changed = 0;
    if (!self || !(man = Database_GetManifest(self))) return 0;
    n = Manifest_TableCount(man);
    for (t = 0; t < n; t++) {
        int id = 0, secN, s;
        char tname[128];
        if (!Manifest_GetTableIdAt(man, t, &id) || id <= 0) continue;
        if (!Manifest_TryGetTable(man, id, tname, (int)sizeof(tname))) continue;
        if (db_idx_is_index_name(tname)) continue;
        secN = Manifest_SecondaryKeyCount(man, id);
        for (s = 0; s < secN; s++) {
            char iname[64], expr[64], idxName[256];
            int keyLength = 0, idxId = 0;
            if (!Manifest_GetSecondaryKey(man, id, s, iname, (int)sizeof(iname),
                                          expr, (int)sizeof(expr), &keyLength))
                continue;
            if (Manifest_SecondaryKeyLayout(man, id, s) >= IDX_LAYOUT_MULTI) continue;
            Manifest_IndexTableName(tname, iname, idxName, (int)sizeof(idxName));
            if (Manifest_TryGetTableByName(man, idxName, &idxId) && idxId > 0) {
                DatabaseScan* sc = Database_Scan(self, idxId);
                if (sc) {
                    uint8_t* k = NULL; int kl = 0;
                    uint8_t* v = NULL; int vl = 0;
                    while (Database_ScanNext(sc, &k, &kl, &v, &vl)) {
                        Database_Delete(self, idxId, k, kl);
                        free(k); free(v);
                        k = NULL; v = NULL;
                    }
                    Database_ScanDispose(sc);
                }
                sc = Database_Scan(self, id);
                if (sc) {
                    uint8_t* k = NULL; int kl = 0;
                    uint8_t* v = NULL; int vl = 0;
                    while (Database_ScanNext(sc, &k, &kl, &v, &vl)) {
                        if (v && vl > 0) {
                            int ikl = 0;
                            uint8_t* ik = db_idx_materialize_key(self, id, v, vl, expr, keyLength, &ikl);
                            if (ik) { db_idx_write_entry(self, idxId, ik, ikl, k, kl); free(ik); }
                        }
                        free(k); free(v);
                        k = NULL; v = NULL;
                    }
                    Database_ScanDispose(sc);
                }
            }
            Manifest_SetSecondaryKeyLayout(man, id, s, IDX_LAYOUT_MULTI);
            changed = 1;
        }
    }
    if (changed) Manifest_Save(man);
    return changed;
}

/* Tabella-indice secondaria sul campo `field` (nome del campo o espressione
 * dell'indice): -1 se non esiste. Usata dal pianificatore di query. */
int Database_FindSecondaryIndexField(Database* self, int tableId, const char* field,
                                     char* nameOut, int nameCap, int* indexTableId)
{
    Manifest* man;
    char tname[128], idxName[256];
    int secN, s, idxId = 0;
    if (indexTableId) *indexTableId = -1;
    if (nameOut && nameCap) nameOut[0] = 0;
    if (!self || !field || !field[0] || !(man = Database_GetManifest(self))) return -1;
    if (!Manifest_TryGetTable(man, tableId, tname, (int)sizeof(tname))) return -1;
    secN = Manifest_SecondaryKeyCount(man, tableId);
    for (s = 0; s < secN; s++) {
        char iname[64], expr[64];
        if (!Manifest_GetSecondaryKey(man, tableId, s, iname, (int)sizeof(iname),
                                      expr, (int)sizeof(expr), NULL))
            continue;
        if (gmb_strcasecmp(expr, field) != 0) continue;
        Manifest_IndexTableName(tname, iname, idxName, (int)sizeof(idxName));
        if (!Manifest_TryGetTableByName(man, idxName, &idxId) || idxId <= 0) return -1;
        if (nameOut && nameCap) snprintf(nameOut, (size_t)nameCap, "%s", iname);
        if (indexTableId) *indexTableId = idxId;
        return idxId;
    }
    return -1;
}

/* Bytes della chiave d'indice per un letterale del WHERE, con il TAG dell'encoding:
 *   tag 1 (IDX_TAG_NUM)  -> double sortable a 8 byte (preceduto dal tag)
 *   tag 2 (IDX_TAG_TEXT) -> testo
 * Il pianificatore prova i due tag: i range sono disgiunti, quindi nessuna ambiguità. */
int Database_IndexKeyBytes(const char* text, int textLen, int tag,
                           uint8_t** out, int* outLen)
{
    if (out) *out = NULL;
    if (outLen) *outLen = 0;
    if (!text || textLen <= 0) return 0;
    if (tag == IDX_TAG_NUM) {
        uint8_t* b = (uint8_t*)malloc(9);
        if (!b) return 0;
        b[0] = IDX_TAG_NUM;
        gmb_speed_sortable_double_bytes(atof(text), b + 1);
        if (out) *out = b; else free(b);
        if (outLen) *outLen = 9;
        return 1;
    }
    {
        uint8_t* b = (uint8_t*)malloc((size_t)textLen + 1);
        if (!b) return 0;
        b[0] = IDX_TAG_TEXT;
        memcpy(b + 1, text, (size_t)textLen);
        if (out) *out = b; else free(b);
        if (outLen) *outLen = textLen + 1;
        return 1;
    }
}

/* entry = escape(chiave) || 0x00 <term>   (term 0 = prima entry, 1 = prima successiva) */
static uint8_t* idx_build(const uint8_t* key, int keyLen, int term, int* outLen)
{
    uint8_t* out;
    int el, o;
    if (outLen) *outLen = 0;
    if (!key || keyLen <= 0) return NULL;
    el = idx_esc_len(key, keyLen);
    out = (uint8_t*)malloc((size_t)el + 2);
    if (!out) return NULL;
    o = idx_esc_into(key, keyLen, out, el);
    if (o < 0) { free(out); return NULL; }
    out[o] = 0;
    out[o + 1] = (uint8_t)(term ? 1 : 0);
    if (outLen) *outLen = o + 2;
    return out;
}

/* Range [start,end) sull'indice per un confronto con `key`:
 *   '='  uguaglianza (o prefisso di BETWEEN)
 *   '>'  strettamente maggiore        'g'  maggiore o uguale
 *   '<'  strettamente minore          'l'  minore o uguale
 * Il confronto è fra chiavi GREZZE (numeri = 8 byte sortable), quindi l'ordine
 * lessicografico coincide con quello dei valori. */
/* Limite di un tag: la chiave di un solo byte `tag` sta PRIMA di tutte le entry di
 * quel tag, `tag+1` sta DOPO. Serve a chiudere un range aperto dentro il proprio
 * encoding: senza, `>= x` con il tag numerico scorrerebbe anche le entry testuali. */
static uint8_t* idx_tag_bound(int tag, int* outLen)
{
    uint8_t* b = (uint8_t*)malloc(1);
    if (b) b[0] = (uint8_t)tag;
    if (outLen) *outLen = b ? 1 : 0;
    return b;
}

int Database_IndexRange(const uint8_t* key, int keyLen, int op,
                        uint8_t** start, int* startLen, uint8_t** end, int* endLen)
{
    int sl = 0, el = 0;
    uint8_t* s = NULL;
    uint8_t* e = NULL;
    int tag;
    if (start) *start = NULL;
    if (end) *end = NULL;
    if (startLen) *startLen = 0;
    if (endLen) *endLen = 0;
    if (!key || keyLen <= 0) return 0;
    tag = key[0];   /* primo byte = TAG dell'encoding (1 numerico, 2 testo) */
    switch (op) {
        case '=': s = idx_build(key, keyLen, 0, &sl); e = idx_build(key, keyLen, 1, &el); break;
        case '>': s = idx_build(key, keyLen, 1, &sl); e = idx_tag_bound(tag + 1, &el); break;
        case 'g': s = idx_build(key, keyLen, 0, &sl); e = idx_tag_bound(tag + 1, &el); break;
        case '<': s = idx_tag_bound(tag, &sl);       e = idx_build(key, keyLen, 0, &el); break;
        case 'l': s = idx_tag_bound(tag, &sl);       e = idx_build(key, keyLen, 1, &el); break;
        default: return 0;
    }
    if (start) *start = s; else free(s);
    if (end) *end = e; else free(e);
    if (startLen) *startLen = sl;
    if (endLen) *endLen = el;
    return 1;
}

/* Chiave LOGICA (senza suffisso pk) di una entry d'indice: */
int Database_IndexKeyFromEntry(const uint8_t* entry, int entryLen, const uint8_t** key, int* keyLen)
{
    int i;
    if (key) *key = NULL;
    if (keyLen) *keyLen = 0;
    if (!entry || entryLen <= 0) return 0;
    for (i = 0; i + 1 < entryLen; i++) {
        if (entry[i] == 0 && entry[i + 1] == 0) {
            if (key) *key = entry;
            if (keyLen) *keyLen = i;   /* ancora con l'escape: il chiamante lo toglie */
            return 1;
        }
    }
    if (key) *key = entry;
    if (keyLen) *keyLen = entryLen;
    return 1;
}

static int db_idx_append_err(char* msg, int cap, const char* add)
{
    size_t n;
    if (!msg || cap <= 0 || !add) return 0;
    n = strlen(msg);
    if (n == 0) {
        snprintf(msg, (size_t)cap, "%s", add);
        return 1;
    }
    snprintf(msg + n, (size_t)(cap - (int)n), "; %s", add);
    return 1;
}

static int64_t db_idx_scan_live(Database* self, int tableId)
{
    DatabaseScan* scan;
    int64_t count = 0;
    uint8_t *k = NULL, *v = NULL;
    int kl = 0, vl = 0;
    scan = Database_Scan(self, tableId);
    if (!scan) return 0;
    while (Database_ScanNext(scan, &k, &kl, &v, &vl)) {
        if (v && vl > 0) count++;
        free(k);
        free(v);
    }
    Database_ScanDispose(scan);
    return count;
}

static int db_idx_check_sst(Database* self, char* msg, int cap)
{
    Manifest* man;
    int t, n, level, nf, ok = 1;
    const char* pathRoot;
    if (!self) return 0;
    man = Database_GetManifest(self);
    pathRoot = Database_GetPath(self);
    n = Manifest_TableCount(man);
    for (t = 0; t < n; t++) {
        int id = 0;
        char tname[128];
        if (!Manifest_GetTableIdAt(man, t, &id) || id <= 0) continue;
        if (!Manifest_TryGetTable(man, id, tname, (int)sizeof(tname))) continue;
        for (level = 0; level < 8; level++) {
            char names[64][256];
            int i;
            nf = Manifest_GetFilesForLevel(man, id, level, names, 64);
            for (i = 0; i < nf; i++) {
                char fpath[1100], err[128], line[320];
                snprintf(fpath, sizeof(fpath), "%s/%s/%s", pathRoot, Config_SstDirectoryName, names[i]);
                if (access(fpath, F_OK) != 0) {
                    snprintf(line, sizeof(line), "SST mancante per tabella '%s': %s", tname, names[i]);
                    db_idx_append_err(msg, cap, line);
                    ok = 0;
                    continue;
                }
                if (!SstReader_TryValidateFooter(fpath, err, (int)sizeof(err))) {
                    snprintf(line, sizeof(line), "SST non leggibile '%s': %s", names[i], err);
                    db_idx_append_err(msg, cap, line);
                    ok = 0;
                }
            }
        }
    }
    return ok;
}

static int db_idx_check_index_manifest_counts(Database* self, char* msg, int cap)
{
    Manifest* man;
    int t, n, ok = 1;
    if (!self) return 0;
    man = Database_GetManifest(self);
    n = Manifest_TableCount(man);
    for (t = 0; t < n; t++) {
        int id = 0, secN, s;
        char tname[128];
        int64_t mainCount;
        if (!Manifest_GetTableIdAt(man, t, &id) || id <= 0) continue;
        if (!Manifest_TryGetTable(man, id, tname, (int)sizeof(tname))) continue;
        if (strncmp(tname, "_idx_", 5) == 0) continue;
        secN = Manifest_SecondaryKeyCount(man, id);
        if (secN <= 0) continue;
        if (!Manifest_IsRowCountTrusted(man, id)) continue;
        mainCount = Manifest_GetRowCount(man, id);
        for (s = 0; s < secN; s++) {
            char iname[64], idxName[256], line[320];
            int idxId = 0;
            int64_t indexCount;
            if (!Manifest_GetSecondaryKey(man, id, s, iname, (int)sizeof(iname), NULL, 0, NULL))
                continue;
            Manifest_IndexTableName(tname, iname, idxName, (int)sizeof(idxName));
            if (!Manifest_TryGetTableByName(man, idxName, &idxId) || idxId <= 0) {
                snprintf(line, sizeof(line), "Tabella-indice mancante: %s", idxName);
                db_idx_append_err(msg, cap, line);
                ok = 0;
                continue;
            }
            if (!Manifest_IsRowCountTrusted(man, idxId)) continue;
            indexCount = Manifest_GetRowCount(man, idxId);
            if (indexCount != mainCount) {
                snprintf(line, sizeof(line),
                         "Conteggio manifest indice '%s' (%lld) != main '%s' (%lld)",
                         iname, (long long)indexCount, tname, (long long)mainCount);
                db_idx_append_err(msg, cap, line);
                ok = 0;
            }
        }
    }
    return ok;
}

static int db_idx_check_index_scan_counts(Database* self, int enforceAll, char* msg, int cap)
{
    Manifest* man;
    int t, n, ok = 1, repaired = 0;
    if (!self) return 0;
    man = Database_GetManifest(self);
    n = Manifest_TableCount(man);
    for (t = 0; t < n; t++) {
        int id = 0, secN, s;
        char tname[128];
        int64_t mainCount;
        if (!Manifest_GetTableIdAt(man, t, &id) || id <= 0) continue;
        if (!Manifest_TryGetTable(man, id, tname, (int)sizeof(tname))) continue;
        if (strncmp(tname, "_idx_", 5) == 0) continue;
        /* Modalità RAPIDA: per le tabelle grandi si salta la scansione e ci si fida del
         * conteggio del manifest (>10.000 righe): `SPEED.VALIDATE()` resta O(1) e la
         * verifica riga-per-riga la fa `SPEED.VALIDATE(..., -1)` (enforceAll). */
        if (!enforceAll && Manifest_IsRowCountTrusted(man, id) &&
            Manifest_GetRowCount(man, id) > 10000)
            continue;
        mainCount = db_idx_scan_live(self, id);
        /* Il RowCount del manifest è un HINT: dopo una chiusura non pulita può essere
         * stantio (PUT non salvate). Qui lo si verifica contro le righe REALI e, se
         * diverge, lo si riallinea (è metadato derivato: i dati non si toccano). */
        if (Manifest_IsRowCountTrusted(man, id) && Manifest_GetRowCount(man, id) != mainCount) {
            char line[320];
            snprintf(line, sizeof(line), "RowCount manifest '%s' (%lld) != righe reali (%lld): riallineato",
                     tname, (long long)Manifest_GetRowCount(man, id), (long long)mainCount);
            db_idx_append_err(msg, cap, line);
            Manifest_SetRowCount(man, id, mainCount);
            repaired = 1;
        }
        secN = Manifest_SecondaryKeyCount(man, id);
        if (secN <= 0) continue;
        if (!enforceAll && mainCount > 10000) continue;
        for (s = 0; s < secN; s++) {
            char iname[64], idxName[256], line[320];
            int idxId = 0;
            int64_t indexCount;
            if (!Manifest_GetSecondaryKey(man, id, s, iname, (int)sizeof(iname), NULL, 0, NULL))
                continue;
            Manifest_IndexTableName(tname, iname, idxName, (int)sizeof(idxName));
            if (!Manifest_TryGetTableByName(man, idxName, &idxId) || idxId <= 0) {
                snprintf(line, sizeof(line), "Tabella-indice mancante: %s", idxName);
                db_idx_append_err(msg, cap, line);
                ok = 0;
                continue;
            }
            indexCount = db_idx_scan_live(self, idxId);
            if (indexCount != mainCount) {
                snprintf(line, sizeof(line),
                         "Conteggio indice '%s' (%lld) != main '%s' (%lld)",
                         iname, (long long)indexCount, tname, (long long)mainCount);
                db_idx_append_err(msg, cap, line);
                ok = 0;
            }
        }
    }
    return ok;
}

/* Valore di valutazione dell'hook chiave-d'indice: libera il buffer e azzera. */
void SpeedEvalValue_Clear(SpeedEvalValue* v)
{
    if (!v) return;
    free(v->bytes);
    memset(v, 0, sizeof(*v));
}

/* Hook di default: risolve il nome di campo nella riga (celle per alias) e ne copia i
 * byte. Prima viveva in QueryPlan.c (piano di query C# rimosso il 2026-12-02): qui resta
 * solo ciò che serve a `Database_EvalIndexKey` e al self-check degli indici. */
int SpeedExpressionEvaluator_Dummy(const char* expressionString, const QueryResultRow* rowContext,
                                   void* user, SpeedEvalValue* out)
{
    int c, n;
    (void)user;
    if (out) memset(out, 0, sizeof(*out));
    if (!expressionString || !out) return GMB_DB_ARG;
    if (!rowContext) { out->isNull = 1; return GMB_DB_OK; }
    n = (int)strlen(expressionString);
    for (c = 0; c < rowContext->CellN; c++) {
        const QueryResultCell* cell = &rowContext->Cells[c];
        if (strcasecmp(cell->Alias, expressionString) != 0) continue;
        if (!cell->Bytes || cell->Len <= 0) { out->isNull = 1; return GMB_DB_OK; }
        out->bytes = (uint8_t*)malloc((size_t)cell->Len);
        if (!out->bytes) return GMB_DB_ERR;
        memcpy(out->bytes, cell->Bytes, (size_t)cell->Len);
        out->len = cell->Len;
        return GMB_DB_OK;
    }
    /* nome qualificato "Alias.Campo": prova la coda dopo l'ultimo '.' */
    {
        const char* dot = strrchr(expressionString, '.');
        if (dot && dot[1] && n > 0) return SpeedExpressionEvaluator_Dummy(dot + 1, rowContext, user, out);
    }
    out->isNull = 1;
    return GMB_DB_OK;
}

int Database_ValidateIntegrityQuick(Database* self, char* message, int messageCap)
{
    int ok;
    if (message && messageCap > 0) message[0] = 0;
    if (!self) {
        if (message && messageCap) snprintf(message, (size_t)messageCap, "null");
        return 0;
    }
    ok = db_idx_check_sst(self, message, messageCap);
    if (!db_idx_check_index_manifest_counts(self, message, messageCap)) ok = 0;
    if (ok && message && messageCap && message[0] == 0) snprintf(message, (size_t)messageCap, "OK");
    return ok;
}

int Database_ValidateIntegrity(Database* self, char* message, int messageCap)
{
    int ok;
    if (message && messageCap > 0) message[0] = 0;
    if (!self) {
        if (message && messageCap) snprintf(message, (size_t)messageCap, "null");
        return 0;
    }
    ok = db_idx_check_sst(self, message, messageCap);
    if (!db_idx_check_index_scan_counts(self, 0, message, messageCap)) ok = 0;
    if (ok && message && messageCap && message[0] == 0) snprintf(message, (size_t)messageCap, "OK");
    return ok;
}

int Database_ValidateIntegrityFull(Database* self, char* message, int messageCap)
{
    if (!Database_ValidateIntegrityQuick(self, message, messageCap)) return 0;
    if (message && messageCap > 0) message[0] = 0;
    if (!db_idx_check_index_scan_counts(self, 1, message, messageCap)) return 0;
    if (message && messageCap) snprintf(message, (size_t)messageCap, "OK");
    return 1;
}

int Database_Indexes_SelfCheck(void)
{
    char dir[] = "native/gmb_db_c/build/speedidx_XXXXXX";
    Database* db;
    int tableId, idxId, vlen, found, nsec;
    uint8_t *val;
    char iname[64];
    if (!mkdtemp(dir)) return -60;
    db = Database_Open(dir);
    if (!db) return -61;
    tableId = Database_CreateTable(db, "Person");
    if (tableId <= 0) { Database_Dispose(db); return -62; }
    if (Database_Set(db, tableId, (const uint8_t*)"k001", 4, (const uint8_t*)"alice", 5) != GMB_DB_OK) {
        Database_Dispose(db); return -63;
    }
    if (Database_Set(db, tableId, (const uint8_t*)"k002", 4, (const uint8_t*)"bobxx", 5) != GMB_DB_OK) {
        Database_Dispose(db); return -63;
    }
    idxId = Database_CreateSecondaryIndex(db, tableId, "ByName", "Name", 0);
    if (idxId <= 0) { Database_Dispose(db); return -64; }
    found = Database_Get(db, idxId, (const uint8_t*)"alice", 5, &val, &vlen);
    if (!found || vlen != 4 || memcmp(val, "k001", 4) != 0) {
        free(val); Database_Dispose(db); return -65;
    }
    free(val);
    if (Database_Set(db, tableId, (const uint8_t*)"k001", 4, (const uint8_t*)"carol", 5) != GMB_DB_OK) {
        Database_Dispose(db); return -66;
    }
    if (Database_Get(db, idxId, (const uint8_t*)"alice", 5, &val, &vlen)) {
        free(val); Database_Dispose(db); return -67;
    }
    found = Database_Get(db, idxId, (const uint8_t*)"carol", 5, &val, &vlen);
    if (!found || memcmp(val, "k001", 4) != 0) { free(val); Database_Dispose(db); return -68; }
    free(val);
    if (Database_Delete(db, tableId, (const uint8_t*)"k002", 4) != GMB_DB_OK) {
        Database_Dispose(db); return -69;
    }
    if (Database_Get(db, idxId, (const uint8_t*)"bobxx", 5, &val, &vlen)) {
        free(val); Database_Dispose(db); return -70;
    }
    nsec = Manifest_SecondaryKeyCount(Database_GetManifest(db), tableId);
    if (nsec != 1 || !Manifest_GetSecondaryKey(Database_GetManifest(db), tableId, 0, iname, (int)sizeof(iname),
                                               NULL, 0, NULL) || strcmp(iname, "ByName") != 0) {
        Database_Dispose(db); return -71;
    }
    Database_Dispose(db);
    db = Database_Open(dir);
    if (!db) return -72;
    if (!Manifest_TryGetTableByName(Database_GetManifest(db), "_idx_Person_ByName", &idxId) || idxId <= 0) {
        Database_Dispose(db); return -73;
    }
    found = Database_Get(db, idxId, (const uint8_t*)"carol", 5, &val, &vlen);
    if (!found || memcmp(val, "k001", 4) != 0) { free(val); Database_Dispose(db); return -74; }
    free(val);
    Database_RebuildManifestRowCounts(db);
    if (Manifest_GetRowCount(Database_GetManifest(db), tableId) != 1) {
        Database_Dispose(db); return -75;
    }
    if (Database_DropIndex(db, tableId, "ByName") != GMB_DB_OK) {
        Database_Dispose(db); return -76;
    }
    if (Manifest_SecondaryKeyCount(Database_GetManifest(db), tableId) != 0) {
        Database_Dispose(db); return -77;
    }
    if (Manifest_TryGetTableByName(Database_GetManifest(db), "_idx_Person_ByName", &idxId)) {
        Database_Dispose(db); return -78;
    }
    Database_SetIndexKeyEvaluator(db, tableId, SpeedExpressionEvaluator_Dummy, NULL);
    {
        char vmsg[256];
        if (!Database_ValidateIntegrityQuick(db, vmsg, (int)sizeof(vmsg))) {
            Database_Dispose(db); return -79;
        }
    }
    Database_Dispose(db);
    return GMB_DB_OK;
}
