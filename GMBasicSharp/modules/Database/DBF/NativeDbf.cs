// FILE: Basic.DBF.NativeDbf
// ReSharper disable once CheckNamespace

/* Unica porta P/Invoke del motore DBF verso il runtime C (`gmb_db`, motore
 * `native/gmb_db_c/src/dbf/`, lo STESSO che usano VM/C e C99Native).
 *
 * PERCHÉ (2026-12-05): il motore DBF gestito (`DbfEngine`, 13k righe) era l'unico a
 * servire IL/PCode, mentre VM/C e C99Native usavano il C. Due implementazioni dello
 * stesso formato `.dbf` = due modi di scrivere date/logici/memo e due indici da tenere
 * allineati a mano. Stesso percorso già fatto per ISAM e SPEED: il motore è UNO (C), qui
 * c'è solo il ponte.
 *
 * Direzione unica ammessa: C# → C (P/Invoke). Nessun C → C#.
 */
using System.Runtime.InteropServices;

namespace Basic.DBF;

/// <summary>Ponte P/Invoke al motore DBF C (<c>gmb_db_dbf_*</c> in <c>libgmb_db</c>).</summary>
internal static class NativeDbf
{
    /// <summary>Modulo per <see cref="DllImportAttribute"/>: risolto da <c>CommonLib.GmbBoot</c>
    /// (cache <c>~/.gmbasic/libs/&lt;rid&gt;</c> o build locale).</summary>
    private const string Lib = "gmb_db";

    static NativeDbf()
    {
        try { NativeLibrary.SetDllImportResolver(typeof(NativeDbf).Assembly, Resolve); }
        catch (InvalidOperationException) { /* già impostato da un altro tipo dello stesso assembly */ }
    }

    private static IntPtr Resolve(string name, System.Reflection.Assembly assembly, DllImportSearchPath? search)
        => CommonLib.GmbBoot.ResolveDllImport(name);

    // ========================================================================
    // Ciclo di vita
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_create", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CCreate([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
                                       [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldDefs);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_open", CallingConvention = CallingConvention.Cdecl)]
    private static extern long COpen([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_close", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CClose(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_alias", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CSetAlias(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string alias);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_default_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CSetDefaultPath([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    // ========================================================================
    // Navigazione e stato del cursore
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_gotop", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoTop(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_gobottom", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoBottom(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_go", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGo(long h, int recno);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_skip", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSkip(long h, int n);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_eof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEof(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_bof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBof(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_found", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFound(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_recno", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRecNo(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_lastrec", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLastRec(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_deleted", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDeleted(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_deleted", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetDeleted(long h, int on);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_exact", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetExact(long h, int on);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_near", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetNear(long h, int on);

    // ========================================================================
    // Schema e campi
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_field_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_field_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldName(long h, int idx, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_field_type", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldType(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_field_length", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldLength(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_field_decimals", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldDecimals(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_fields", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldsCsv(long h, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_get_field", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetField(long h, int idx, byte[] buf, int cap);

    // Varianti DINAMICHE: restituiscono un buffer malloc'd (va liberato con gmb_db_free).
    // Servono per i MEMO/stringhe lunghe: un buffer fisso tronca il valore.
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_get_field_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CGetFieldAlloc(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CFree(IntPtr p);

    // Visual FoxPro: NULL del campo (bitmap _NullFlags).
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_field_is_null", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldIsNull(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_null", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetNull(long h, int idx, int isNull);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_null_by_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetNullByName(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string name, int isNull);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_get_field_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetFieldName(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
                                            byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_record_size", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRecordSize(long h);

    // ========================================================================
    // Scrittura
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppend(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string valuesCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_many_csv", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendManyCsv(long h, IntPtr[] records, int n);

    // APPEND da VALORI (non CSV): nessun tetto per cella e nessun problema di virgole/apici
    // nei MEMO. values = valori nell'ORDINE dello schema.
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_values", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendValues(long h, IntPtr[] values, int n);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_many_values", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendManyValues(long h, IntPtr[] values, int nrows, int nfields);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_values_null", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendValuesNull(long h, IntPtr[] values, int[] nulls, int n);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_many_values_null", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendManyValuesNull(long h, IntPtr[] values, int[] nulls, int nrows, int nfields);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_blank", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendBlank(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_replace_field_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplaceFieldName(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldName,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string value);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_delete", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDelete(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_recall", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRecall(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_pack", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPack(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_zap", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CZap(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_reindex", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReindex(long h);

    // ========================================================================
    // Indici e ordine
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_index_on", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexOn(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string expression,
                                       [MarshalAs(UnmanagedType.LPUTF8Str)] string indexPath, int unique);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_index_on_tag", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexOnTag(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string expression,
                                          [MarshalAs(UnmanagedType.LPUTF8Str)] string indexPath, int unique,
                                          [MarshalAs(UnmanagedType.LPUTF8Str)] string tag);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_order", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetOrder(long h, int order);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_order_by_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetOrderByName(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string indexName);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_get_order", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetOrder(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_open_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COpenIndex(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string indexPath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_close_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCloseIndex(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_index_key_expression", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexKeyExpression(long h, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_unlock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CUnlock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_unlock_all", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CUnlockAll(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_file_length", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CFileLength(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_lupdate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLastUpdate(long h, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_write_schema_sidecar", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CWriteSchemaSidecar(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string typeName,
                                                  [MarshalAs(UnmanagedType.LPUTF8Str)] string defs);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_seek", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSeek(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key);

    // ========================================================================
    // Filtri, relazioni, aggregazioni
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetIndex(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string path, int closeFirst);

    internal static int SetIndex(long h, string path, int closeFirst) => CSetIndex(h, path, closeFirst);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_unique", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetUnique(long h, int on);

    internal static int SetUnique(long h, int on) => CSetUnique(h, on);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_list_cond", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CListCond(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldsCsv,
                                        [MarshalAs(UnmanagedType.LPUTF8Str)] string destination,
                                        int toPrint,
                                        [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                        [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText);

    internal static int ListCond(long h, string fieldsCsv, string destination, int toPrint,
                                 string? forText, string? whileText)
        => CListCond(h, fieldsCsv, destination, toPrint, forText, whileText);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_locate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLocate(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string condition);

    /* LOCATE con scope Clipper (0=ALL 1=NEXT 2=REST 3=RECORD) e WHILE. */
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_locate_scoped", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLocateScoped(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string condition,
                                            int scopeKind, int scopeCount,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_continue", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CContinue(long h);

    internal static int RecSize(long h) => CRecordSize(h);
    internal static int Locate(long h, string condition) => CLocate(h, condition);
    internal static int LocateScoped(long h, string condition, int scopeKind, int scopeCount, string? whileText)
        => CLocateScoped(h, condition, scopeKind, scopeCount, string.IsNullOrEmpty(whileText) ? null : whileText);
    internal static int Continue(long h) => CContinue(h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_filter", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetFilter(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string? expression);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_get_filter", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetFilter(long h, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_lookup", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLookup(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string retField,
                                      [MarshalAs(UnmanagedType.LPUTF8Str)] string searchVal,
                                      [MarshalAs(UnmanagedType.LPUTF8Str)] string searchField,
                                      byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_lookup_alloc", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CLookupAlloc(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string retField,
                                              [MarshalAs(UnmanagedType.LPUTF8Str)] string searchVal,
                                              [MarshalAs(UnmanagedType.LPUTF8Str)] string searchField);

    // ========================================================================
    // Operazioni su file (COPY/SORT/TOTAL/APPEND FROM)
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_to", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyTo(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath);

    /* COPY TO con PROIEZIONE FIELDS (lista "A,B"): NULL/vuoto = tutti i campi. */
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_to_fields", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyToFields(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? fields);

    /* COPY TO unificato (DBF/SDF/DELIMITED) con scope FOR/WHILE espliciti. */
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_to_ranged", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyToRanged(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? fieldsCsv,
                                            int format, int delim, int quoted,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText,
                                            int scopeKind, int scopeCount);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_to_scope", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyToScope(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string? fieldsCsv,
                                           int format, int delim, int quoted,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_structure", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyStructure(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string newFilePath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_structure_extended", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyStructureExtended(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string newFilePath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_create_from", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CCreateFrom([MarshalAs(UnmanagedType.LPUTF8Str)] string newFilePath,
                                          [MarshalAs(UnmanagedType.LPUTF8Str)] string structureFilePath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_sort_to_multi", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSortToMulti(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldsCsv,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string descCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_sort_to_multi_ranged", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSortToMultiRanged(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                                 [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldsCsv,
                                                 [MarshalAs(UnmanagedType.LPUTF8Str)] string descCsv,
                                                 [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                                 [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText,
                                                 int scopeKind, int scopeCount);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_sort_to_multi_scope", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSortToMultiScope(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldsCsv,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string descCsv,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_total_on_cond", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CTotalOnCond(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string keyField,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string sumFieldsCsv,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_total_on_ranged", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CTotalOnRanged(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                             [MarshalAs(UnmanagedType.LPUTF8Str)] string keyField,
                                             [MarshalAs(UnmanagedType.LPUTF8Str)] string sumFieldsCsv,
                                             [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                             [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText,
                                             int scopeKind, int scopeCount);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_aggregate_expr", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAggregateExpr(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string expression,
                                             int kind,
                                             [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition,
                                             [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileCondition,
                                             int scopeKind, int scopeCount,
                                             out double outValue, out double outCount);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_total_on_scope", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CTotalOnScope(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string keyField,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string sumFieldsCsv,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? forText,
                                            [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileText);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_from_ranged", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendFromRanged(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceFilePath,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? fields,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileCondition,
                                                int scopeKind, int scopeCount);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_from_fields_while", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendFromFieldsWhile(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceFilePath,
                                                     [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition,
                                                     [MarshalAs(UnmanagedType.LPUTF8Str)] string? fields,
                                                     [MarshalAs(UnmanagedType.LPUTF8Str)] string? whileCondition);

    /* APPEND FROM con PROIEZIONE FIELDS (lista "A,B"): NULL = tutti i campi comuni. */
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_from_fields", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendFromFields(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceFilePath,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition,
                                                [MarshalAs(UnmanagedType.LPUTF8Str)] string? fields);

    /* APPEND FROM <file> SDF | DELIMITED: sorgente di TESTO (una riga per record). */
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_from_sdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendFromSdf(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceFilePath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_from_delimited", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendFromDelimited(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceFilePath,
                                                   int delim, int quoted);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_append_from_cond", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendFromCond(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string sourceFilePath,
                                              [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_join_with", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CJoinWith(long h1, long h2, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                        [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition);

    /* JOIN con PROIEZIONE (`FIELDS`): lista "A.ID,B.NOME" (null = tutti i campi). */
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_join_with_fields", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CJoinWithFields(long h1, long h2, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                              [MarshalAs(UnmanagedType.LPUTF8Str)] string? condition,
                                              [MarshalAs(UnmanagedType.LPUTF8Str)] string? fields);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_export", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CExport(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string path, int fmt);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_import", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CImport(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string path, int fmt);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_validate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CValidate(long h, byte[] buf, int cap);

    // ========================================================================
    // Transazioni, lock, durabilità, replicazione
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_begin_transaction", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBeginTransaction(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_commit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCommit(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_rollback", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRollback(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_rlock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRLock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_flock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFLock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_durability", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetDurability(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string mode);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_flush_durability", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFlushDurability(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_begin_group_commit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBeginGroupCommit(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_end_group_commit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEndGroupCommit(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_set_replication", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CSetReplication(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string? logPath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_apply_replication", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CApplyReplication(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string replLogPath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_follow_replication", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFollowReplication(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string? replLogPath,
                                                 [MarshalAs(UnmanagedType.LPUTF8Str)] string? checkpointPath);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_replication_ship", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplicationShip(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string host, int port);

    [DllImport(Lib, EntryPoint = "gmb_db_dbf_replication_recv", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplicationRecv(long h, int port);

    // ========================================================================
    // API gestite (usate dalla facciata)
    // ========================================================================

    internal static long Create(string path, string fieldDefs) => CCreate(path, fieldDefs);
    internal static long Open(string path) => COpen(path);
    internal static int Close(long h) => CClose(h);
    internal static void SetAlias(long h, string alias) => CSetAlias(h, alias);
    internal static void SetDefaultPath(string path) => CSetDefaultPath(path);

    internal static bool Eof(long h) => CEof(h) != 0;
    internal static bool Bof(long h) => CBof(h) != 0;
    internal static bool Found(long h) => CFound(h) != 0;
    internal static int RecNo(long h) => CRecNo(h);
    internal static int LastRec(long h) => CLastRec(h);
    internal static bool Deleted(long h) => CDeleted(h) != 0;
    internal static int RecordSize(long h) => CRecordSize(h);

    internal static string FieldName(long h, int idx)
    {
        var buf = new byte[128];
        return CFieldName(h, idx, buf, buf.Length) == 0 ? ReadUtf8(buf) : "";
    }

    internal static char FieldType(long h, int idx) => (char)CFieldType(h, idx);
    internal static int FieldCount(long h) => CFieldCount(h);
    internal static int FieldLength(long h, int idx) => CFieldLength(h, idx);
    internal static int FieldDecimals(long h, int idx) => CFieldDecimals(h, idx);

    internal static string FieldsCsv(long h)
    {
        var buf = new byte[4096];
        return CFieldsCsv(h, buf, buf.Length) == 0 ? ReadUtf8(buf) : "";
    }

    internal static string Field(long h, int idx) => TakeAlloc(CGetFieldAlloc(h, idx));

    internal static string FieldByName(long h, string name)
    {
        // La variante alloc non ha un "by name": si risolve l'indice dallo schema e si legge
        // il campo dinamicamente (stessa semantica case-insensitive del motore C).
        var count = CFieldCount(h);
        var buf = new byte[128];
        for (var i = 0; i < count; i++)
        {
            if (CFieldName(h, i, buf, buf.Length) == 0 &&
                string.Equals(ReadUtf8(buf), name, StringComparison.OrdinalIgnoreCase))
                return Field(h, i);
        }
        return "";
    }

    /// <summary>Copia una stringa UTF-8 restituita su heap dal motore C e libera il buffer.</summary>
    private static string TakeAlloc(IntPtr p)
    {
        if (p == IntPtr.Zero) return "";
        try { return Marshal.PtrToStringUTF8(p) ?? ""; }
        finally { CFree(p); }
    }

    internal static string? FilterText(long h)
    {
        var buf = new byte[4096];
        return CGetFilter(h, buf, buf.Length) == 0 ? ReadUtf8(buf) : null;
    }

    internal static string Lookup(long h, string retField, string searchVal, string searchField)
        => TakeAlloc(CLookupAlloc(h, retField, searchVal, searchField));

    internal static string ValidateMessage(long h)
    {
        var buf = new byte[2048];
        return CValidate(h, buf, buf.Length) == 0 ? ReadUtf8(buf) : "";
    }

    internal static string ReadUtf8(byte[] buf)
    {
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return System.Text.Encoding.UTF8.GetString(buf, 0, n);
    }

    // Esposizione delle funzioni che la facciata chiama direttamente (una riga per simbolo).
    internal static int GoTop(long h) => CGoTop(h);
    internal static int GoBottom(long h) => CGoBottom(h);
    internal static int Go(long h, int recno) => CGo(h, recno);
    internal static int Skip(long h, int n) => CSkip(h, n);
    internal static int SetDeleted(long h, int on) => CSetDeleted(h, on);
    internal static int SetExact(long h, int on) => CSetExact(h, on);
    internal static int SetNear(long h, int on) => CSetNear(h, on);
    internal static int Append(long h, string csv) => CAppend(h, csv);

    /// <summary>APPEND di un record da valori testuali nell'ORDINE dello schema (nessun CSV:
    /// i MEMO con virgole/apici e le stringhe lunghe arrivano interi).</summary>
    internal static int AppendValues(long h, string[] values) => AppendValues(h, values, null);

    internal static int AppendValues(long h, string[] values, int[]? nulls)
    {
        var ptrs = ToUtf8Array(values);
        try
        {
            return nulls is null
                ? CAppendValues(h, ptrs, values.Length)
                : CAppendValuesNull(h, ptrs, nulls, values.Length);
        }
        finally { FreeUtf8Array(ptrs); }
    }

    internal static int AppendManyValues(long h, string[][] rows, int nfields) =>
        AppendManyValues(h, rows, nfields, null);

    internal static int AppendManyValues(long h, string[][] rows, int nfields, int[]? nulls)
    {
        if (rows.Length == 0) return 0;
        var flat = new string[rows.Length * nfields];
        for (var r = 0; r < rows.Length; r++)
        {
            var row = rows[r];
            for (var f = 0; f < nfields; f++) flat[r * nfields + f] = f < row.Length ? row[f] : "";
        }
        var ptrs = ToUtf8Array(flat);
        try
        {
            return nulls is null
                ? CAppendManyValues(h, ptrs, rows.Length, nfields)
                : CAppendManyValuesNull(h, ptrs, nulls, rows.Length, nfields);
        }
        finally { FreeUtf8Array(ptrs); }
    }

    internal static bool FieldIsNull(long h, int idx) => CFieldIsNull(h, idx) != 0;
    internal static int SetNull(long h, int idx, bool isNull) => CSetNull(h, idx, isNull ? 1 : 0);
    internal static int SetNullByName(long h, string name, bool isNull) => CSetNullByName(h, name, isNull ? 1 : 0);

    private static IntPtr[] ToUtf8Array(string[] values)
    {
        var ptrs = new IntPtr[values.Length];
        for (var i = 0; i < values.Length; i++) ptrs[i] = Marshal.StringToCoTaskMemUTF8(values[i] ?? "");
        return ptrs;
    }

    private static void FreeUtf8Array(IntPtr[] ptrs)
    {
        for (var i = 0; i < ptrs.Length; i++)
            if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
    }

    /// <summary>APPEND MANY in blocco (un CSV per record, group commit lato C). Il C non può
    /// ricevere gmb_list_t/gmb_val_t dal P/Invoke: la variante CSV passa dallo stesso
    /// DbfEngine_AppendManyRecords, quindi il percorso bulk resta UNO.</summary>
    internal static int AppendManyCsv(long h, string[] records)
    {
        if (records.Length == 0) return 0;
        var ptrs = new IntPtr[records.Length];
        try
        {
            for (var i = 0; i < records.Length; i++)
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(records[i] ?? "");
            return CAppendManyCsv(h, ptrs, records.Length);
        }
        finally
        {
            for (var i = 0; i < ptrs.Length; i++)
                if (ptrs[i] != IntPtr.Zero) Marshal.FreeCoTaskMem(ptrs[i]);
        }
    }
    internal static int AppendBlank(long h) => CAppendBlank(h);
    internal static int ReplaceFieldName(long h, string field, string value) => CReplaceFieldName(h, field, value);
    internal static int Delete(long h) => CDelete(h);
    internal static int Recall(long h) => CRecall(h);
    internal static int Pack(long h) => CPack(h);
    internal static int Zap(long h) => CZap(h);
    internal static int Reindex(long h) => CReindex(h);
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_index_on_cond", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIndexOnCond(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string expression,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string indexPath,
                                           int unique,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string? tag,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string condition);

    internal static int IndexOnCond(long h, string expr, string indexPath, int unique, string? tag, string condition)
        => CIndexOnCond(h, expr, indexPath, unique, string.IsNullOrEmpty(tag) ? null : tag, condition);
    internal static int IndexOn(long h, string expr, string indexPath, int unique) => CIndexOn(h, expr, indexPath, unique);
    internal static int IndexOnTag(long h, string expr, string indexPath, int unique, string tag)
        => CIndexOnTag(h, expr, indexPath, unique, tag);
    internal static int SetOrder(long h, int order) => CSetOrder(h, order);
    internal static int GetOrder(long h) => CGetOrder(h);
    internal static int OpenIndex(long h, string indexPath) => COpenIndex(h, indexPath);
    internal static int CloseIndex(long h, string name) => CCloseIndex(h, name);
    internal static int Unlock(long h) => CUnlock(h);
    internal static int UnlockAll(long h) => CUnlockAll(h);
    internal static long FileLength(long h) => CFileLength(h);
    internal static string LastUpdate(long h)
    {
        var buf = new byte[32];
        return CLastUpdate(h, buf, buf.Length) == 0 ? ReadUtf8(buf) : "";
    }
    internal static int WriteSchemaSidecar(long h, string typeName, string defs) => CWriteSchemaSidecar(h, typeName, defs);

    internal static string IndexKeyExpression(long h)
    {
        var buf = new byte[512];
        return CIndexKeyExpression(h, buf, buf.Length) == 0 ? ReadUtf8(buf) : "";
    }
    internal static int SetOrderByName(long h, string name) => CSetOrderByName(h, name);
    internal static int Seek(long h, string key) => CSeek(h, key);
    internal static int SetFilter(long h, string? expr) => CSetFilter(h, expr);
    [DllImport(Lib, EntryPoint = "gmb_db_dbf_copy_to_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyToText(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                          [MarshalAs(UnmanagedType.LPUTF8Str)] string? fieldsCsv,
                                          int delimited, int delim, int quoted);

    internal static int CopyToText(long h, string dest, string? fields, bool delimited, int delim, bool quoted)
        => CCopyToText(h, dest, string.IsNullOrEmpty(fields) ? null : fields, delimited ? 1 : 0, delim, quoted ? 1 : 0);

    internal static int CopyTo(long h, string dest, string? fields = null)
        => string.IsNullOrEmpty(fields) ? CCopyTo(h, dest) : CCopyToFields(h, dest, fields);
    internal static int CopyStructure(long h, string dest) => CCopyStructure(h, dest);
    internal static int CopyStructureExtended(long h, string dest) => CCopyStructureExtended(h, dest);
    internal static long CreateFrom(string dest, string structurePath) => CCreateFrom(dest, structurePath);
    internal static int SortToMulti(long h, string dest, string fieldsCsv, string descCsv) => CSortToMulti(h, dest, fieldsCsv, descCsv);
    internal static int TotalOnCond(long h, string dest, string keyField, string sumFields, string? cond) => CTotalOnCond(h, dest, keyField, sumFields, cond);
    internal static int AppendFromCond(long h, string source, string? cond, string? fields = null,
                                       string? whileCond = null)
        => AppendFromRanged(h, source, cond, fields, whileCond, 0, 0);
    internal static int AppendFromRanged(long h, string source, string? cond, string? fields,
                                         string? whileCond, int scopeKind, int scopeCount)
        => CAppendFromRanged(h, source, cond,
                             string.IsNullOrEmpty(fields) ? null : fields,
                             string.IsNullOrEmpty(whileCond) ? null : whileCond,
                             scopeKind, scopeCount);
    internal static int CopyToScope(long h, string dest, string? fields, int format, int delim, bool quoted,
                                    string? forText, string? whileText)
        => CopyToRanged(h, dest, fields, format, delim, quoted, forText, whileText, 0, 0);
    internal static int CopyToRanged(long h, string dest, string? fields, int format, int delim, bool quoted,
                                     string? forText, string? whileText, int scopeKind, int scopeCount)
        => CCopyToRanged(h, dest, string.IsNullOrEmpty(fields) ? null : fields, format, delim, quoted ? 1 : 0,
                         string.IsNullOrEmpty(forText) ? null : forText,
                         string.IsNullOrEmpty(whileText) ? null : whileText,
                         scopeKind, scopeCount);
    internal static int SortToMultiScope(long h, string dest, string fieldsCsv, string descCsv,
                                         string? forText, string? whileText)
        => SortToMultiRanged(h, dest, fieldsCsv, descCsv, forText, whileText, 0, 0);
    internal static int SortToMultiRanged(long h, string dest, string fieldsCsv, string descCsv,
                                          string? forText, string? whileText, int scopeKind, int scopeCount)
        => CSortToMultiRanged(h, dest, fieldsCsv, descCsv,
                              string.IsNullOrEmpty(forText) ? null : forText,
                              string.IsNullOrEmpty(whileText) ? null : whileText,
                              scopeKind, scopeCount);
    internal static int TotalOnScope(long h, string dest, string keyField, string sumFields,
                                     string? forText, string? whileText)
        => TotalOnRanged(h, dest, keyField, sumFields, forText, whileText, 0, 0);
    internal static int AggregateExpr(long h, string expression, int kind, string? condition,
                                      string? whileCondition, int scopeKind, int scopeCount,
                                      out double outValue, out double outCount)
        => CAggregateExpr(h, expression, kind, condition, whileCondition, scopeKind, scopeCount,
                          out outValue, out outCount);

    internal static int TotalOnRanged(long h, string dest, string keyField, string sumFields,
                                      string? forText, string? whileText, int scopeKind, int scopeCount)
        => CTotalOnRanged(h, dest, keyField, sumFields,
                          string.IsNullOrEmpty(forText) ? null : forText,
                          string.IsNullOrEmpty(whileText) ? null : whileText,
                          scopeKind, scopeCount);
    internal static int AppendFromSdf(long h, string source) => CAppendFromSdf(h, source);
    internal static int AppendFromDelimited(long h, string source, int delim, bool quoted)
        => CAppendFromDelimited(h, source, delim, quoted ? 1 : 0);
    internal static int JoinWith(long h1, long h2, string dest, string? cond, string? fields = null)
        => string.IsNullOrEmpty(fields) ? CJoinWith(h1, h2, dest, cond) : CJoinWithFields(h1, h2, dest, cond, fields);
    internal static int Export(long h, string path, int fmt) => CExport(h, path, fmt);
    internal static int Import(long h, string path, int fmt) => CImport(h, path, fmt);
    internal static int BeginTransaction(long h) => CBeginTransaction(h);
    internal static int Commit(long h) => CCommit(h);
    internal static int Rollback(long h) => CRollback(h);
    internal static int RLock(long h) => CRLock(h);
    internal static int FLock(long h) => CFLock(h);
    internal static int SetDurability(long h, string mode) => CSetDurability(h, mode);
    internal static int FlushDurability(long h) => CFlushDurability(h);
    internal static int BeginGroupCommit(long h) => CBeginGroupCommit(h);
    internal static int EndGroupCommit(long h) => CEndGroupCommit(h);
    internal static long SetReplication(long h, string? logPath) => CSetReplication(h, logPath);
    internal static int ApplyReplication(long h, string replLogPath) => CApplyReplication(h, replLogPath);
    internal static int FollowReplication(long h, string? replLogPath, string? checkpointPath) => CFollowReplication(h, replLogPath, checkpointPath);
    internal static int ReplicationShip(long h, string host, int port) => CReplicationShip(h, host, port);
    internal static int ReplicationRecv(long h, int port) => CReplicationRecv(h, port);
}
