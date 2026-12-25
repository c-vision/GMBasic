// FILE: CommonLib.FirstUseBootstrapNative.cs
// Bridge P/Invoke al bootstrap di primo uso del runtime C (`gmb_first_use_*` in
// `gmb_first_use.c`, esportato da libgmb_boot).
using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class FirstUseBootstrapNative
{
    private const string Lib = "gmb_boot";

    static FirstUseBootstrapNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(FirstUseBootstrapNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_first_use_marker_present", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_marker_present();

    [DllImport(Lib, EntryPoint = "gmb_first_use_find_admin", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_find_admin([MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? pathEnv, byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_first_use_host_admin", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_host_admin([MarshalAs(UnmanagedType.LPUTF8Str)] string? appBase,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? pathEnv, int noBootstrap,
        byte[] outBuf, nuint cap);

    internal static bool MarkerPresent()
    {
        try { return p_marker_present() != 0; } catch { return false; }
    }

    internal static string FindAdmin(string? appBase, string? pathEnv)
    {
        try
        {
            var buf = new byte[4600];
            return p_find_admin(appBase, pathEnv, buf, (nuint)buf.Length) == 1 ? Decode(buf) : string.Empty;
        }
        catch { return string.Empty; }
    }

    internal static int HostAdmin(string? appBase, string? pathEnv, bool noBootstrap, out string admin)
    {
        admin = string.Empty;
        try
        {
            var buf = new byte[4600];
            var rc = p_host_admin(appBase, pathEnv, noBootstrap ? 1 : 0, buf, (nuint)buf.Length);
            if (rc == 1) admin = Decode(buf);
            return rc;
        }
        catch { return 2; }
    }

    [DllImport(Lib, EntryPoint = "gmb_first_use_skip_bootstrap", CallingConvention = CallingConvention.Cdecl)]
    private static extern int p_skip_bootstrap(int argc, IntPtr argv);

    [DllImport(Lib, EntryPoint = "gmb_first_use_admin_missing_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_admin_missing_warning();

    [DllImport(Lib, EntryPoint = "gmb_first_use_exec_failed_warning", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_exec_failed_warning([MarshalAs(UnmanagedType.LPUTF8Str)] string? message);

    [DllImport(Lib, EntryPoint = "gmb_first_use_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free(IntPtr p);

    internal static bool SkipBootstrap(string[]? args)
    {
        if (args is null || args.Length == 0) return false;
        var ptrs = new IntPtr[args.Length];
        var arr = Marshal.AllocHGlobal(IntPtr.Size * args.Length);
        try
        {
            for (var i = 0; i < args.Length; i++)
            {
                ptrs[i] = Marshal.StringToCoTaskMemUTF8(args[i] ?? "");
                Marshal.WriteIntPtr(arr, i * IntPtr.Size, ptrs[i]);
            }
            return p_skip_bootstrap(args.Length, arr) != 0;
        }
        catch { return false; }
        finally
        {
            foreach (var p in ptrs) if (p != IntPtr.Zero) Marshal.FreeCoTaskMem(p);
            Marshal.FreeHGlobal(arr);
        }
    }

    private static string? Take(IntPtr p)
    {
        if (p == IntPtr.Zero) return null;
        try { return Marshal.PtrToStringUTF8(p); }
        finally { p_free(p); }
    }

    internal static string? AdminMissingWarning()
    {
        try { return Take(p_admin_missing_warning()); } catch { return null; }
    }

    internal static string? ExecFailedWarning(string? message)
    {
        try { return Take(p_exec_failed_warning(message)); } catch { return null; }
    }

    private static string Decode(byte[] buf)
    {
        var len = Array.IndexOf(buf, (byte)0);
        if (len < 0) len = buf.Length;
        return System.Text.Encoding.UTF8.GetString(buf, 0, len);
    }
}
