// FILE: CommonLib.LibsResolverNative.cs
// Bridge P/Invoke a gmb_libs_* del runtime C condiviso (`gmb_libs_abi.c`):
// estrazione entry ZIP e alias del linker.
using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class LibsResolverNative
{
    private const string Lib = "gmb_runtime_core";

    static LibsResolverNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(LibsResolverNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_libs_extract_entry", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ExtractEntry([MarshalAs(UnmanagedType.LPUTF8Str)] string archive,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string extractRoot,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string dest);

    [DllImport(Lib, EntryPoint = "gmb_libs_ensure_alias", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EnsureAlias([MarshalAs(UnmanagedType.LPUTF8Str)] string path);
}
