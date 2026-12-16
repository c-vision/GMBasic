// FILE: CommonLib.Clipboard.ClipboardNative.cs
// Bridge P/Invoke alla clipboard del runtime C condiviso (`gmb_clipboard_*` in
// `gmb_console.c`, esportato da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Clipboard;

internal static class ClipboardNative
{
    private const string Lib = "gmb_runtime_core";

    static ClipboardNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ClipboardNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_clipboard_get_buf", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GetBuf([Out] byte[] outBuf, int maxLen);

    [DllImport(Lib, EntryPoint = "gmb_clipboard_set", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Set([MarshalAs(UnmanagedType.LPUTF8Str)] string? text);

    [DllImport(Lib, EntryPoint = "gmb_clipboard_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Clear();
}
