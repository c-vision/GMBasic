// FILE: CommonLib.Keyboard.LineEditorNative.cs
// Bridge P/Invoke all'editor di riga del runtime C condiviso (`gmb_line_edit_abi.c`,
// esportato da gmb_runtime_core).
using System;
using System.Runtime.InteropServices;

namespace CommonLib.Keyboard;

internal static class LineEditorNative
{
    private const string Lib = "gmb_runtime_core";

    static LineEditorNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(LineEditorNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr New();

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_text", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr Text(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_free_str", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void FreeStr(IntPtr s);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_cursor", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Cursor(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_length", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Length(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_set_cursor", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetCursor(IntPtr h, int pos);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_insert", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Insert(IntPtr h, uint ch);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_set_text", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetText(IntPtr h, [MarshalAs(UnmanagedType.LPUTF8Str)] string? text);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_apply_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ApplyKey(IntPtr h, int keyCode);

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_handle_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HandleKey(IntPtr h, int keyCode, uint keyChar);

    internal const int KeyNone = 0;
    internal const int KeyText = 1;
    internal const int KeyEnter = 2;
    internal const int KeyEdit = 3;
    internal const int KeyMove = 4;

    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind);
    [DllImport(Lib, EntryPoint = "gmb_line_edit_abi_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_error_free(IntPtr p);

    internal static string ErrorText(int kind)
    {
        var p = p_error_text(kind);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }
}
