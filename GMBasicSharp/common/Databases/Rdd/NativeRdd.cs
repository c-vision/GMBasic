// FILE: Basic.Databases.Rdd.NativeRdd
//
// P/Invoke al motore RDD del runtime C condiviso (`gmb_rdd_*` in libgmb_runtime_core), la
// stessa implementazione usata da VM/C e C99Native. I driver managed (ARRAY/CSV/DELIM/SDF)
// sono solo ADATTATORI: storage, navigazione, ordine, SEEK, delete/pack/zap vivono nel C.
//
// Direzione unica C# → C (AGENTS): nessun percorso managed alternativo.
using System.Runtime.InteropServices;
using System.Text;

namespace Basic.Databases.Rdd;

internal static class NativeRdd
{
    private const string Lib = "gmb_runtime_core";

    static NativeRdd()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(NativeRdd).Assembly,
                static (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato il resolver */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_rdd_use", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CUse(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string alias,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string driver);

    [DllImport(Lib, EntryPoint = "gmb_rdd_use_delim", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CUseDelim(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string path,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string alias,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string driver,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string separator,
        int hasHeader);

    [DllImport(Lib, EntryPoint = "gmb_rdd_close", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CClose(int area);

    [DllImport(Lib, EntryPoint = "gmb_rdd_select", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSelect(int area);

    [DllImport(Lib, EntryPoint = "gmb_rdd_selected_area", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSelectedArea();

    [DllImport(Lib, EntryPoint = "gmb_rdd_set_fields", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetFields([MarshalAs(UnmanagedType.LPUTF8Str)] string namesCsv);

    [DllImport(Lib, EntryPoint = "gmb_rdd_field_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldCount();

    [DllImport(Lib, EntryPoint = "gmb_rdd_field_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFieldName(int idx, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_rdd_lastrec", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLastRec();

    [DllImport(Lib, EntryPoint = "gmb_rdd_gotop", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoTop();

    [DllImport(Lib, EntryPoint = "gmb_rdd_gobottom", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoBottom();

    [DllImport(Lib, EntryPoint = "gmb_rdd_go", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGo(int recno);

    [DllImport(Lib, EntryPoint = "gmb_rdd_skip", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSkip(int n);

    [DllImport(Lib, EntryPoint = "gmb_rdd_go_pos", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGoPos(int pos);

    [DllImport(Lib, EntryPoint = "gmb_rdd_order_pos", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COrderPos();

    [DllImport(Lib, EntryPoint = "gmb_rdd_order_count", CallingConvention = CallingConvention.Cdecl)]
    private static extern int COrderCount();

    [DllImport(Lib, EntryPoint = "gmb_rdd_eof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CEof();

    [DllImport(Lib, EntryPoint = "gmb_rdd_bof", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CBof();

    [DllImport(Lib, EntryPoint = "gmb_rdd_found", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CFound();

    [DllImport(Lib, EntryPoint = "gmb_rdd_deleted", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDeleted();

    [DllImport(Lib, EntryPoint = "gmb_rdd_get_field", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetField(int idx, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_rdd_get_field_by_name", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CGetFieldByName([MarshalAs(UnmanagedType.LPUTF8Str)] string name, byte[] buf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_rdd_append", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CAppend([MarshalAs(UnmanagedType.LPUTF8Str)] string valuesCsv);

    [DllImport(Lib, EntryPoint = "gmb_rdd_replace_field", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CReplaceField(int idx, [MarshalAs(UnmanagedType.LPUTF8Str)] string value);

    [DllImport(Lib, EntryPoint = "gmb_rdd_delete", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CDelete();

    [DllImport(Lib, EntryPoint = "gmb_rdd_recall", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRecall();

    [DllImport(Lib, EntryPoint = "gmb_rdd_pack", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CPack();

    [DllImport(Lib, EntryPoint = "gmb_rdd_zap", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CZap();

    [DllImport(Lib, EntryPoint = "gmb_rdd_set_order", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetOrder([MarshalAs(UnmanagedType.LPUTF8Str)] string? field);

    [DllImport(Lib, EntryPoint = "gmb_rdd_seek_managed", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSeekManaged([MarshalAs(UnmanagedType.LPUTF8Str)] string key, int numeric);

    [DllImport(Lib, EntryPoint = "gmb_rdd_locate", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CLocate(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string field,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string value);

    // ── Helper con selezione dell'area (il motore C ha un'area corrente) ──
    private static T InArea<T>(int area, Func<T> fn)
    {
        var prev = CSelectedArea();
        if (area > 0 && prev != area) CSelect(area);
        try { return fn(); }
        finally { if (prev > 0 && prev != area) CSelect(prev); }
    }

    private static void InArea(int area, Action fn) => InArea<object?>(area, () => { fn(); return null; });

    public static int Use(string path, string alias, string driver)
    {
        var prev = CSelectedArea();
        var area = CUse(path ?? "", alias ?? "", driver ?? "");
        if (prev > 0) CSelect(prev);
        return area;
    }

    public static int UseDelim(string path, string alias, string driver, string separator, bool hasHeader)
    {
        var prev = CSelectedArea();
        var area = CUseDelim(path ?? "", alias ?? "", driver ?? "", separator ?? ",", hasHeader ? 1 : 0);
        if (prev > 0) CSelect(prev);
        return area;
    }

    public static int Close(int area) => CClose(area);

    public static void SetFields(int area, string namesCsv)
        => InArea(area, () => { CSetFields(namesCsv); });

    public static int FieldCount(int area) => InArea(area, CFieldCount);

    public static string FieldName(int area, int idx)
    {
        var buf = new byte[128];
        InArea(area, () => { CFieldName(idx, buf, buf.Length); });
        var end = Array.IndexOf(buf, (byte)0);
        if (end < 0) end = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, end);
    }

    public static int LastRec(int area) => InArea(area, CLastRec);
    public static void GoTop(int area) => InArea(area, () => { CGoTop(); });
    public static void GoBottom(int area) => InArea(area, () => { CGoBottom(); });
    public static void Go(int area, int recno) => InArea(area, () => { CGo(recno); });
    public static void Skip(int area, int n) => InArea(area, () => { CSkip(n); });
    public static void GoPos(int area, int pos) => InArea(area, () => { CGoPos(pos); });

    public static int OrderPos(int area) => InArea(area, COrderPos);
    public static int OrderCount(int area) => InArea(area, COrderCount);

    public static bool Eof(int area) => InArea(area, CEof) != 0;
    public static bool Bof(int area) => InArea(area, CBof) != 0;
    public static bool Found(int area) => InArea(area, CFound) != 0;
    public static bool Deleted(int area) => InArea(area, CDeleted) != 0;

    public static string GetField(int area, int idx)
    {
        var buf = new byte[8192];
        InArea(area, () => { CGetField(idx, buf, buf.Length); });
        var end = Array.IndexOf(buf, (byte)0);
        if (end < 0) end = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, end);
    }

    public static string GetFieldByName(int area, string name)
    {
        var buf = new byte[8192];
        InArea(area, () => { CGetFieldByName(name, buf, buf.Length); });
        var end = Array.IndexOf(buf, (byte)0);
        if (end < 0) end = buf.Length;
        return Encoding.UTF8.GetString(buf, 0, end);
    }

    public static int Append(int area, string valuesCsv) => InArea(area, () => CAppend(valuesCsv));
    public static void ReplaceField(int area, int idx, string value)
        => InArea(area, () => { CReplaceField(idx, value); });

    public static void Delete(int area) => InArea(area, () => { CDelete(); });
    public static void Recall(int area) => InArea(area, () => { CRecall(); });
    public static void Pack(int area) => InArea(area, () => { CPack(); });
    public static void Zap(int area) => InArea(area, () => { CZap(); });

    public static void SetOrder(int area, string? field) => InArea(area, () => { CSetOrder(field); });

    public static bool SeekManaged(int area, string key, bool numeric)
        => InArea(area, () => CSeekManaged(key, numeric ? 1 : 0)) == 1;

    public static bool Locate(int area, string field, string value)
        => InArea(area, () => CLocate(field, value)) == 1;
}
