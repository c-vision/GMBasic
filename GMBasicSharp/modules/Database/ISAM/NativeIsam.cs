// FILE: Basic.ISAM.NativeIsam
// ReSharper disable once CheckNamespace

/* Unica porta P/Invoke del motore ISAM verso il runtime C (`gmb_db`, motore
 * `native/gmb_db_c/src/isam/`, lo STESSO che usano VM/C e C99Native).
 *
 * PERCHÉ ESISTE (2026-12-05): il motore ISAM gestito era l'unico a servire IL/PCode,
 * mentre VM/C e C99Native usavano il C. Due implementazioni dello stesso formato
 * significano due encodings delle chiavi (il C usa 8 byte sortable per i numeri, il
 * gestito testo zero-padded) e due semantichè da tenere allineate a mano. Ora un solo
 * motore: questo ponte espone `gmb_db_isam_*` e `NativeIsamEngine` ci costruisce sopra
 * la facciata usata dal runtime.
 *
 * Direzione unica ammessa: C# → C (P/Invoke). Nessun C → C#.
 */
using System.Runtime.InteropServices;
using System.Text;

namespace Basic.ISAM;

/// <summary>Ponte P/Invoke al motore ISAM C (<c>gmb_db_isam_*</c> in <c>libgmb_db</c>).</summary>
internal static class NativeIsam
{
    /// <summary>Nome del modulo per <see cref="DllImportAttribute"/>: risolto da
    /// <c>CommonLib.GmbBoot</c> (cache <c>~/.gmbasic/libs/&lt;rid&gt;</c> o build locale).</summary>
    private const string Lib = "gmb_db";

    static NativeIsam()
    {
        try { NativeLibrary.SetDllImportResolver(typeof(NativeIsam).Assembly, Resolve); }
        catch (InvalidOperationException) { /* già impostato da un altro tipo dello stesso assembly */ }
    }

    private static IntPtr Resolve(string name, System.Reflection.Assembly assembly, DllImportSearchPath? search)
        => CommonLib.GmbBoot.ResolveDllImport(name);

    // ========================================================================
    // P/Invoke grezzo
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_isam_create", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCreate([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
                                      [MarshalAs(UnmanagedType.LPUTF8Str)] string schema);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_open", CallingConvention = CallingConvention.Cdecl)]
    private static extern long COpen([MarshalAs(UnmanagedType.LPUTF8Str)] string path);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_open_schema", CallingConvention = CallingConvention.Cdecl)]
    private static extern long COpenSchema([MarshalAs(UnmanagedType.LPUTF8Str)] string path,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string schemaDef);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_close", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CClose(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_set_alias", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CSetAlias(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string alias);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_insert", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CInsert(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string valuesCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_appendmany", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppendMany(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string recordsCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_put", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPut(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string valuesCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_delete", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDelete(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_recall", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRecall(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_deleted", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDeleted(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_replication_ship", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplicationShip(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string host, int port);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_replication_recv", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplicationRecv(long h, int port);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_go", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGo(long h, int recno);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_go_top", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoTop(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_go_bottom", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoBottom(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_skip", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSkip(long h, int n);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_seek", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSeek(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_found", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFound(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_eof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEof(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_bof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBof(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_recno", CallingConvention = CallingConvention.Cdecl)]
    private static extern long CRecno(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_recsize", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRecSize(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_read", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRead(long h, int fieldIdx, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_field_type", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldType(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_field_length", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldLength(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_fields", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFields(long h, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_pack", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPack(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_reindex", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReindex(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_repair", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRepair(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_zap", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CZap(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_import_dbf", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CImportDbf(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string dbfPath);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_export", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CExport(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string path, int format);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_import", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CImport(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string path, int format);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_set_filter", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetFilter(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string expression);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_set_order", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetOrder(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string indexName);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_get_order", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetOrder(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_create_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCreateIndex(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string indexName,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string keyExpression, int keyLength);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_drop_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDropIndex(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string indexName);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_lock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_unlock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CUnlock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_flock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFlock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_funlock", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFunlock(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_validate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CValidate(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_integrity", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CIntegrity(long h, byte[] outJson, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_info", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CInfo(long h, byte[] outJson, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_backup", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBackup(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destDir);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_snapshot", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSnapshot(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destFile);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_copy_to", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCopyTo(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                     [MarshalAs(UnmanagedType.LPUTF8Str)] string? forCondition);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_sort_to", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSortTo(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                     [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldName, int descending,
                                     [MarshalAs(UnmanagedType.LPUTF8Str)] string? forCondition);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_sort_to_multi", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSortToMulti(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldsCsv,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string dirsCsv,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string? forCondition);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_join_with", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CJoinWith(long h1, long h2, [MarshalAs(UnmanagedType.LPUTF8Str)] string destPath,
                                       [MarshalAs(UnmanagedType.LPUTF8Str)] string leftField,
                                       [MarshalAs(UnmanagedType.LPUTF8Str)] string rightField);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_begin_transaction", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBeginTransaction(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_commit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCommit(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_rollback", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRollback(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_set_durability", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetDurability(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string mode);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_flushdurability", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFlushDurability(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_set_replication", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetReplication(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string? logPath);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_apply_replication", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CApplyReplication(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string replLogPath);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_follow_replication", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFollowReplication(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string replLogPath,
                                                 [MarshalAs(UnmanagedType.LPUTF8Str)] string? checkpointPath);

    /// <summary>`gmb_string_t` del runtime C (stringa con ref-count): restituita BY VALUE
    /// da `gmb_db_isam_*_str`, va liberata con `gmb_string_free`.</summary>
    [StructLayout(LayoutKind.Sequential)]
    private struct GString
    {
        public IntPtr Data;
        public nuint Length;
        public int RefCount;
    }

    [DllImport(Lib, EntryPoint = "gmb_string_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CStringFree(ref GString s);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_info_str", CallingConvention = CallingConvention.Cdecl)]
    private static extern GString CInfoStr(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_integrity_str", CallingConvention = CallingConvention.Cdecl)]
    private static extern GString CIntegrityStr(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_log_str", CallingConvention = CallingConvention.Cdecl)]
    private static extern GString CLogStr(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_isam_set_replication_str", CallingConvention = CallingConvention.Cdecl)]
    private static extern GString CSetReplicationStr(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string logPath);

    // ── Offline toolkit (stesso motore C, funzioni esportate da libgmb_db) ──
    [DllImport(Lib, EntryPoint = "IsamOfflineToolkit_RecoverWal", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COfflineRecoverWal([MarshalAs(UnmanagedType.LPUTF8Str)] string filePath);

    [DllImport(Lib, EntryPoint = "IsamOfflineToolkit_Repair", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COfflineRepair([MarshalAs(UnmanagedType.LPUTF8Str)] string filePath);

    [DllImport(Lib, EntryPoint = "IsamOfflineToolkit_SchemaJson", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSchemaJson([MarshalAs(UnmanagedType.LPUTF8Str)] string filePath,
                                          byte[] outBuf, int cap);

    [DllImport(Lib, EntryPoint = "IsamPageChecksum_TryValidate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPageChecksumTryValidate(byte[] page, int pageLen, out uint storedChecksum);

    [DllImport(Lib, EntryPoint = "ReplicationTcpShipper_ShipOnce", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplicationShipOnce(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string replLogPath,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string host,
        int port,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? shipCheckpointPath);

    private static string TakeString(ref GString s)
    {
        try
        {
            if (s.Data == IntPtr.Zero) return "";
            return Marshal.PtrToStringUTF8(s.Data) ?? "";
        }
        finally
        {
            if (s.Data != IntPtr.Zero) { try { CStringFree(ref s); } catch { } }
        }
    }

    // ========================================================================
    // Wrapper comodi
    // ========================================================================

    internal static int Create(string path, string schemaDef) => CCreate(path, schemaDef);
    internal static long Open(string path) => COpen(path);
    internal static long OpenSchema(string path, string schemaDef) => COpenSchema(path, schemaDef);
    internal static int Close(long h) => CClose(h);
    internal static void SetAlias(long h, string alias) => CSetAlias(h, alias);

    internal static int Insert(long h, string csv) => CInsert(h, csv);
    internal static int AppendMany(long h, string recordsCsv) => CAppendMany(h, recordsCsv);
    internal static int Put(long h, string csv) => CPut(h, csv);
    internal static int Delete(long h) => CDelete(h);
    internal static int Recall(long h) => CRecall(h);
    internal static int Deleted(long h) => CDeleted(h);
    internal static int ReplicationShip(long h, string host, int port) => CReplicationShip(h, host, port);
    internal static int ReplicationRecv(long h, int port) => CReplicationRecv(h, port);

    // Offline toolkit: WAL recovery, repair completo (prepare+open+reindex) e checksum pagina.
    internal static int OfflineRecoverWal(string filePath) => COfflineRecoverWal(filePath);
    internal static int OfflineRepair(string filePath) => COfflineRepair(filePath);
    internal static int PageChecksumTryValidate(byte[] page, out uint storedChecksum)
        => CPageChecksumTryValidate(page, page.Length, out storedChecksum);

    /// <summary>Schema ISCH del file in JSON (motore C): base di `Config.IsamSchema` nel runtime.</summary>
    internal static string SchemaJson(string filePath)
    {
        var buf = new byte[65536];
        var n = CSchemaJson(filePath, buf, buf.Length);
        if (n < 0)
            throw new InvalidDataException($"Schema ISAM illeggibile (gmb_db rc={n}): {filePath}");
        return Encoding.UTF8.GetString(buf, 0, n);
    }

    /// <summary>Spedisce le righe pendenti di un log `.repl` a un receiver TCP (C: stessi
    /// ACK/offset/checkpoint del mittente originale). Ritorna le righe spedite o un rc &lt;0.</summary>
    internal static int ReplicationShipOnce(string replLogPath, string host, int port, string? checkpointPath)
        => CReplicationShipOnce(replLogPath, host, port, checkpointPath);

    internal static int Go(long h, int recno) => CGo(h, recno);
    internal static int GoTop(long h) => CGoTop(h);
    internal static int GoBottom(long h) => CGoBottom(h);
    internal static int Skip(long h, int n) => CSkip(h, n);
    internal static int Seek(long h, string key) => CSeek(h, key ?? "");

    internal static int Found(long h) => CFound(h);
    internal static int Eof(long h) => CEof(h);
    internal static int Bof(long h) => CBof(h);
    internal static long Recno(long h) => CRecno(h);
    internal static int Count(long h) => CCount(h);
    internal static int RecSize(long h) => CRecSize(h);

    /// <summary>Legge un campo come testo (il motore C trimma i testi, come il vecchio
    /// `RecordMarshaller.ReadField`: `TrimEnd('\0',' ')`). Buffer ampio: i testi possono
    /// superare i 255 byte (fino a 1 MB).</summary>
    internal static string ReadField(long h, int idx)
    {
        var len = CFieldLength(h, idx);
        var cap = len > 0 ? len + 1 : 4096;
        if (cap < 64) cap = 64;
        var buf = new byte[cap];
        if (CRead(h, idx, buf, cap) != 0) return "";
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, n);
    }

    internal static int FieldType(long h, int idx) => CFieldType(h, idx);
    internal static int FieldLength(long h, int idx) => CFieldLength(h, idx);

    internal static string Fields(long h)
    {
        var buf = new byte[8192];
        return CFields(h, buf, buf.Length) == 0
            ? Encoding.UTF8.GetString(buf, 0, Array.IndexOf(buf, (byte)0) is var n && n >= 0 ? n : buf.Length)
            : "";
    }

    internal static int Pack(long h) => CPack(h);
    internal static int Reindex(long h) => CReindex(h);
    internal static int Repair(long h) => CRepair(h);
    internal static int Zap(long h) => CZap(h);
    internal static int ImportDbf(long h, string dbfPath) => CImportDbf(h, dbfPath);
    internal static int ExportArea(long h, string path, int format) => CExport(h, path, format);
    internal static int ImportArea(long h, string path, int format) => CImport(h, path, format);

    internal static int SetFilter(long h, string? expr) => CSetFilter(h, expr ?? "");
    internal static int SetOrder(long h, string? name) => CSetOrder(h, name ?? "");
    internal static int GetOrder(long h) => CGetOrder(h);
    internal static int CreateIndex(long h, string name, string keyExpression, int keyLength)
        => CCreateIndex(h, name, keyExpression ?? "", keyLength);
    internal static int DropIndex(long h, string name) => CDropIndex(h, name);

    internal static int Lock(long h) => CLock(h);
    internal static int Unlock(long h) => CUnlock(h);
    internal static int Flock(long h) => CFlock(h);
    internal static int Funlock(long h) => CFunlock(h);

    internal static int Validate(long h) => CValidate(h);

    internal static string IntegrityJson(long h)
    {
        var g = CIntegrityStr(h);
        return TakeString(ref g);
    }

    internal static string InfoJson(long h)
    {
        var g = CInfoStr(h);
        return TakeString(ref g);
    }

    internal static string LogSummary(long h)
    {
        var g = CLogStr(h);
        return TakeString(ref g);
    }

    internal static int Backup(long h, string destDir) => CBackup(h, destDir);
    internal static int Snapshot(long h, string destFile) => CSnapshot(h, destFile);
    internal static int CopyTo(long h, string destPath, string? cond) => CCopyTo(h, destPath, cond);
    internal static int SortTo(long h, string destPath, string field, int desc, string? cond)
        => CSortTo(h, destPath, field, desc, cond);
    internal static int SortToMulti(long h, string destPath, string fieldsCsv, string dirsCsv, string? cond)
        => CSortToMulti(h, destPath, fieldsCsv, dirsCsv, cond);
    internal static int JoinWith(long h1, long h2, string destPath, string left, string right)
        => CJoinWith(h1, h2, destPath, left, right);

    internal static int BeginTransaction(long h) => CBeginTransaction(h);
    internal static int Commit(long h) => CCommit(h);
    internal static int Rollback(long h) => CRollback(h);
    internal static int SetDurability(long h, string mode) => CSetDurability(h, mode);
    internal static int FlushDurability(long h) => CFlushDurability(h);

    internal static int SetReplication(long h, string? logPath) => CSetReplication(h, logPath);
    internal static string SetReplicationStr(long h, string logPath)
    {
        var g = CSetReplicationStr(h, logPath);
        return TakeString(ref g);
    }
    internal static int ApplyReplication(long h, string logPath) => CApplyReplication(h, logPath);
    internal static int FollowReplication(long h, string logPath, string? checkpoint)
        => CFollowReplication(h, logPath, checkpoint);
}
