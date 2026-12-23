// FILE: CommonLib.Consoles.Tui.NativeValtype.cs
// Lettera di tipo VAL (U/L/N/C/D/A/O) dal runtime C condiviso (`gmb_valtype_letter`
// in `gmb_core.c`, esporto da `gmb_runtime_core`): unica sorgente per ValType.
using System;
using System.Runtime.InteropServices;

namespace CommonLib.Consoles.Tui;

public static class NativeValtype
{
    private const string Lib = "gmb_runtime_core";

    // Valori di gmb_type_kind_t (include/gmb_runtime.h).
    public const int NIL = 0, INT = 1, DOUBLE = 2, BOOL = 3, STRING = 4, ARRAY = 5,
        OBJECT = 6, DATETIME = 7, CURRENCY = 8;

    static NativeValtype()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(NativeValtype).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_valtype_letter", CallingConvention = CallingConvention.Cdecl,
        CharSet = CharSet.Ansi)]
    private static extern IntPtr gmb_valtype_letter(int kind);

    /// <summary>Lettera VAL dal kernel C (`gmb_valtype_letter` in `gmb_core.c`):
    /// NIL→U, BOOL→L, INT/DOUBLE/CURRENCY→N, STRING→C, ARRAY→A, DATETIME→D, altro→O.</summary>
    public static string Letter(int kind)
    {
        var p = gmb_valtype_letter(kind);
        if (p == IntPtr.Zero) return "O";
        return Marshal.PtrToStringAnsi(p) ?? "O";
    }
}
