// FILE: CommonLib.Keyboard.KeyboardInputNative.cs
// Bridge P/Invoke all'input tastiera iniettato del runtime C condiviso
// (`gmb_kbd_abi_*` in `gmb_line_edit_abi.c`, esportato da gmb_runtime_core).
using System;
using System.Runtime.InteropServices;

namespace CommonLib.Keyboard;

internal static class KeyboardInputNative
{
    private const string Lib = "gmb_runtime_core";

    static KeyboardInputNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(KeyboardInputNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_kbd_abi_key_for_char", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int KeyForChar(uint ch);

    [DllImport(Lib, EntryPoint = "gmb_kbd_abi_split_input", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_split_input([MarshalAs(UnmanagedType.LPWStr)] string keys, nuint len,
        out IntPtr outKeys, out nuint outKeyCount,
        out IntPtr outLines, out IntPtr outLineLens, out nuint outLineCount);

    [DllImport(Lib, EntryPoint = "gmb_kbd_abi_free_split", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free_split(IntPtr keys, IntPtr lines, IntPtr lineLens);

    internal static bool SplitInput(string? keys, out string keyChars, out string[] lines)
    {
        keyChars = string.Empty;
        lines = [];
        var s = keys ?? string.Empty;
        if (p_split_input(s, (nuint)s.Length, out var keysPtr, out var keyCount,
                out var linesPtr, out var lensPtr, out var lineCount) == 0)
            return false;
        try
        {
            keyChars = Decode(keysPtr, keyCount);
            var count = checked((int)lineCount);
            var result = new string[count];
            var offset = 0;
            for (var i = 0; i < count; i++)
            {
                var len = (int)Marshal.ReadIntPtr(lensPtr, i * IntPtr.Size);
                result[i] = DecodeOffset(linesPtr, offset, len);
                offset += len;
            }
            lines = result;
            return true;
        }
        finally { p_free_split(keysPtr, linesPtr, lensPtr); }
    }

    private static string Decode(IntPtr ptr, nuint count)
    {
        var len = checked((int)count);
        if (len <= 0 || ptr == IntPtr.Zero) return string.Empty;
        var chars = new char[len];
        Marshal.Copy(ptr, chars, 0, len);
        return new string(chars);
    }

    private static string DecodeOffset(IntPtr ptr, int offset, int count)
    {
        if (count <= 0 || ptr == IntPtr.Zero) return string.Empty;
        var chars = new char[count];
        Marshal.Copy(IntPtr.Add(ptr, offset * sizeof(char)), chars, 0, count);
        return new string(chars);
    }
}
