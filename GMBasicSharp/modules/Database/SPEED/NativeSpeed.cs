// FILE: Basic.Databases.Speed.NativeSpeed
// ReSharper disable once CheckNamespace

/* Unica porta P/Invoke del motore SPEED verso il runtime C (`gmb_db`, motore
 * `native/gmb_db_c/src/speed/`, lo STESSO che usano VM/C e C99Native).
 *
 * PERCHÉ ESISTE (2026-12-01): il motore SPEED gestito (la classe `Database` di
 * questo modulo) era l'archivio dei comandi su IL/PCode, mentre VM/C e C99Native
 * usavano il C: due database diversi sullo stesso percorso, quindi le funzioni
 * FFI (`SPEED.INFO`, `SPEED.SETMANY`, …) non avrebbero visto i dati scritti da
 * `SPEED PUT`. Ora memtable, WAL, SST, cursori, indici e manifest vivono SOLO nel
 * C: una istanza per processo (§0bis), come per LEDGER.
 *
 * Direzione unica ammessa: C# → C (P/Invoke). Nessun C → C#.
 */
using System.Runtime.InteropServices;

namespace Basic.Databases.Speed;

/// <summary>Ponte P/Invoke al motore SPEED C (<c>gmb_db_speed_*</c> in <c>libgmb_db</c>).</summary>
internal static class NativeSpeed
{
    /// <summary>Nome del modulo per <see cref="DllImportAttribute"/>: risolto da
    /// <c>CommonLib.GmbBoot</c> (cache <c>~/.gmbasic/libs/&lt;rid&gt;</c> o build locale).</summary>
    private const string Lib = "gmb_db";

    static NativeSpeed()
    {
        try { NativeLibrary.SetDllImportResolver(typeof(NativeSpeed).Assembly, Resolve); }
        catch (InvalidOperationException) { /* già impostato da un altro tipo dello stesso assembly */ }
    }

    private static IntPtr Resolve(string name, System.Reflection.Assembly assembly, DllImportSearchPath? search)
        => CommonLib.GmbBoot.ResolveDllImport(name);

    // ========================================================================
    // P/Invoke grezzo
    // ========================================================================

    [DllImport(Lib, EntryPoint = "gmb_db_speed_open", CallingConvention = CallingConvention.Cdecl)]
    private static extern long COpen([MarshalAs(UnmanagedType.LPUTF8Str)] string dir);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_close", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CClose(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_create_table", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCreateTable(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string typeName,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string fieldsCsv);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_set", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSet(long h, int tableId, byte[] key, int klen, byte[] val, int vlen);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_get", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGet(long h, int tableId, byte[] key, int klen, IntPtr val, ref int vlen);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_delete", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDelete(long h, int tableId, byte[] key, int klen);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_compact", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCompact(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_create_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCreateIndex(long h, int tableId, [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
                                           [MarshalAs(UnmanagedType.LPUTF8Str)] string keyExpression, int keyLength);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_drop_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDropIndex(long h, int tableId, [MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_set_order", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetOrder(long h, int tableId, [MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_go_top", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoTop(long h, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_go_bottom", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoBottom(long h, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_skip", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSkip(long h, int tableId, int recordCount);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_seek", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSeek(long h, int tableId, byte[] key, int keyLen,
                                    [MarshalAs(UnmanagedType.LPUTF8Str)] string? indexName);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_get_current", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetCurrent(long h, int tableId, IntPtr val, ref int vlen);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_eof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEof(long h, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_bof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBof(long h, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_get_current_key", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetCurrentKey(long h, int tableId, IntPtr key, ref int klen);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_get_current_index_key", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetCurrentIndexKey(long h, int tableId, IntPtr key, ref int klen);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_scan_json", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr CScanJson(long h, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_zap", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CZap(long h, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_validate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CValidate(long h, IntPtr outBuf, int outCap);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_set_durability", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetDurability(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string mode);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_flush_durability", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFlushDurability(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_begin_group_commit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBeginGroupCommit(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_end_group_commit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEndGroupCommit(long h);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_create_view", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CCreateView(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string viewName,
                                          [MarshalAs(UnmanagedType.LPUTF8Str)] string planJson);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_refresh_view", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRefreshView(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string viewName);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_drop_view", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDropView(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string viewName);

    /// <summary>`gmb_string_t` del runtime C (stringa con ref-count): restituita BY VALUE
    /// da `gmb_db_speed_select`, va liberata con `gmb_string_free`.</summary>
    [StructLayout(LayoutKind.Sequential)]
    private struct GString
    {
        public IntPtr Data;
        public nuint Length;
        public int RefCount;
    }

    [DllImport(Lib, EntryPoint = "gmb_db_speed_select", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSelect(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string planJson, out GString outJson);

    [DllImport(Lib, EntryPoint = "gmb_string_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CStringFree(ref GString s);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_register_table_alias", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRegisterTableAlias([MarshalAs(UnmanagedType.LPUTF8Str)] string alias, int tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_table_by_alias", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CTableByAlias([MarshalAs(UnmanagedType.LPUTF8Str)] string alias);

    // ========================================================================
    // Wrapper comodi (protocollo buffer a due chiamate, decodifica JSON)
    // ========================================================================

    internal static long Open(string dir) => COpen(dir);
    internal static int Close(long h) => CClose(h);

    internal static int CreateTable(long h, string typeName, string fieldsCsv) => CCreateTable(h, typeName, fieldsCsv);

    internal static int Set(long h, int tableId, byte[] key, byte[] value) => CSet(h, tableId, key, key.Length, value, value.Length);

    internal static int Delete(long h, int tableId, byte[] key) => CDelete(h, tableId, key, key.Length);

    internal static int Compact(long h) => CCompact(h);

    internal static int CreateIndex(long h, int tableId, string name, string keyExpression, int keyLength)
        => CCreateIndex(h, tableId, name, keyExpression, keyLength);

    internal static int DropIndex(long h, int tableId, string name) => CDropIndex(h, tableId, name);

    internal static int Use(long h, int tableId) => CUse(h, tableId);

    [DllImport(Lib, EntryPoint = "gmb_db_speed_use", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CUse(long h, int tableId);

    internal static int SetOrder(long h, int tableId, string name) => CSetOrder(h, tableId, name ?? "");

    internal static int GoTop(long h, int tableId) => CGoTop(h, tableId);
    internal static int GoBottom(long h, int tableId) => CGoBottom(h, tableId);
    internal static int Skip(long h, int tableId, int n) => CSkip(h, tableId, n);

    internal static int Seek(long h, int tableId, byte[] key, string? indexName)
        => CSeek(h, tableId, key, key.Length, string.IsNullOrEmpty(indexName) ? null : indexName);

    internal static int Eof(long h, int tableId) => CEof(h, tableId);
    internal static int Bof(long h, int tableId) => CBof(h, tableId);

    internal static int Zap(long h, int tableId) => CZap(h, tableId);

    internal static int SetDurability(long h, bool full) => CSetDurability(h, full ? "Full" : "Buffered");
    internal static int FlushDurability(long h) => CFlushDurability(h);
    internal static int BeginGroupCommit(long h) => CBeginGroupCommit(h);
    internal static int EndGroupCommit(long h) => CEndGroupCommit(h);

    internal static int SetFilter(long h, string? filterExpr) => CSetFilter(h, filterExpr ?? "");

    [DllImport(Lib, EntryPoint = "gmb_db_speed_set_filter", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetFilter(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string filterExpr);

    /// <summary>Crea/ricalcola la vista: tabella fisica popolata eseguendo il piano di query.</summary>
    internal static int CreateView(long h, string viewName, string planJson) => CCreateView(h, viewName, planJson);

    /// <summary>Ricalcola la vista usando il piano salvato alla CREATE.</summary>
    internal static int RefreshView(long h, string viewName) => CRefreshView(h, viewName);

    /// <summary>Rimuove la vista: tabella fisica (il C la droppa) e registrazione.</summary>
    internal static int DropView(long h, string viewName) => CDropView(h, viewName);

    /// <summary>`SPEED SELECT` eseguito dal motore C: piano JSON (formato di
    /// `gmb_speed_query.c`) → array JSON di righe (oggetti per alias/display name).</summary>
    internal static string Select(long h, string planJson)
    {
        var rc = CSelect(h, planJson, out var s);
        try
        {
            return rc != 0 || s.Data == IntPtr.Zero || s.Length == 0
                ? ""
                : Marshal.PtrToStringUTF8(s.Data, (int)s.Length) ?? "";
        }
        finally { CStringFree(ref s); }
    }

    [DllImport(Lib, EntryPoint = "gmb_db_speed_make_current", CallingConvention = CallingConvention.Cdecl)]
    private static extern void CMakeCurrent(long h);

    internal static void MakeCurrent(long h) => CMakeCurrent(h);

    internal static void RegisterTableAlias(string alias, int tableId) => CRegisterTableAlias(alias, tableId);
    internal static int TableByAlias(string alias) => CTableByAlias(alias);

    /// <summary>Legge il valore di una chiave; null se assente.</summary>
    internal static byte[]? Get(long h, int tableId, byte[] key)
        => ReadBuffer((IntPtr buf, ref int len) => CGet(h, tableId, key, key.Length, buf, ref len));

    /// <summary>Record alla posizione corrente del cursore; null se non c'è.</summary>
    internal static byte[]? GetCurrent(long h, int tableId)
        => ReadBuffer((IntPtr buf, ref int len) => CGetCurrent(h, tableId, buf, ref len));

    internal static byte[]? GetCurrentKey(long h, int tableId)
        => ReadBuffer((IntPtr buf, ref int len) => CGetCurrentKey(h, tableId, buf, ref len));

    internal static byte[]? GetCurrentIndexKey(long h, int tableId)
        => ReadBuffer((IntPtr buf, ref int len) => CGetCurrentIndexKey(h, tableId, buf, ref len));

    /// <summary>Snapshot di tutte le coppie vive (base64 nel JSON del motore).</summary>
    internal static List<(byte[] Key, byte[]? Value)> Scan(long h, int tableId)
    {
        var result = new List<(byte[] Key, byte[]? Value)>();
        var ptr = CScanJson(h, tableId);
        if (ptr == IntPtr.Zero) return result;
        var json = Marshal.PtrToStringUTF8(ptr);
        if (string.IsNullOrEmpty(json)) return result;
        try
        {
            using var doc = System.Text.Json.JsonDocument.Parse(json);
            foreach (var item in doc.RootElement.EnumerateArray())
            {
                var keyB64 = item.TryGetProperty("k", out var kEl) ? kEl.GetString() : null;
                var valB64 = item.TryGetProperty("v", out var vEl) ? vEl.GetString() : null;
                var key = string.IsNullOrEmpty(keyB64) ? Array.Empty<byte>() : Convert.FromBase64String(keyB64);
                var val = string.IsNullOrEmpty(valB64) ? null : Convert.FromBase64String(valB64);
                result.Add((key, val));
            }
        }
        catch (System.Text.Json.JsonException) { /* snapshot illeggibile: nessuna riga */ }
        return result;
    }

    /// <summary>Verifica di integrità; ritorna (rc, messaggio) come dal motore C.</summary>
    internal static (int Rc, string Message) Validate(long h)
    {
        var buffer = Marshal.AllocHGlobal(1024);
        try
        {
            var rc = CValidate(h, buffer, 1024);
            return (rc, Marshal.PtrToStringUTF8(buffer) ?? "");
        }
        finally { Marshal.FreeHGlobal(buffer); }
    }

    /// <summary>Nome del tipo C accettato da <c>gmb_db_speed_create_table</c> ("StringType", …).</summary>
    internal static string TypeName(DataType type) => type switch
    {
        Basic.StringType => "StringType",
        Basic.BitType => "BitType",
        Basic.ByteType => "ByteType",
        Basic.SByteType => "SByteType",
        Basic.IntegerType => "IntegerType",
        Basic.UIntegerType => "UIntegerType",
        Basic.LongType => "LongType",
        Basic.ULongType => "ULongType",
        Basic.QuadType => "QuadType",
        Basic.UQuadType => "UQuadType",
        Basic.SingleType => "SingleType",
        Basic.DoubleType => "DoubleType",
        Basic.CurrencyType => "CurrencyType",
        Basic.DateType => "DateType",
        Basic.DateTimeType => "DateTimeType",
        Basic.JsonType => "JsonType",
        _ => "StringType",
    };

    /// <summary>Protocollo "capacità in *len": prima chiamata con buffer nullo per la
    /// lunghezza reale, seconda con il buffer dimensionato.</summary>
    private delegate int BufferReader(IntPtr buffer, ref int length);

    private static byte[]? ReadBuffer(BufferReader read)
    {
        var len = 0;
        var rc = read(IntPtr.Zero, ref len);
        if (len <= 0) return rc == 0 ? Array.Empty<byte>() : null;
        var buffer = Marshal.AllocHGlobal(len);
        try
        {
            var cap = len;
            rc = read(buffer, ref cap);
            if (rc != 0 || cap <= 0) return null;
            var result = new byte[cap];
            Marshal.Copy(buffer, result, 0, cap);
            return result;
        }
        finally { Marshal.FreeHGlobal(buffer); }
    }
}
