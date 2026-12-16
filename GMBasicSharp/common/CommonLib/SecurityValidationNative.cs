// FILE: CommonLib.SecurityValidationNative.cs
// Bridge P/Invoke al core di validazione del runtime C condiviso (`gmb_validation.c`,
// esportato da `gmb_runtime_core`). Qui solo marshalling dell'ABI piatta.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class SecurityValidationNative
{
    private const string Lib = "gmb_runtime_core";

    static SecurityValidationNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(SecurityValidationNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_validation_required", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Required([MarshalAs(UnmanagedType.LPUTF8Str)] string? value);

    [DllImport(Lib, EntryPoint = "gmb_validation_email", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Email([MarshalAs(UnmanagedType.LPUTF8Str)] string? value);

    [DllImport(Lib, EntryPoint = "gmb_validation_url", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Url([MarshalAs(UnmanagedType.LPUTF8Str)] string? value);

    [DllImport(Lib, EntryPoint = "gmb_validation_credit_card", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CreditCard([MarshalAs(UnmanagedType.LPUTF8Str)] string? value);

    [DllImport(Lib, EntryPoint = "gmb_validation_length", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Length([MarshalAs(UnmanagedType.LPUTF8Str)] string? value,
        int minLen, int maxLen);
}
