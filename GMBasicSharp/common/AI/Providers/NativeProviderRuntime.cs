// FILE: Basic.Providers.NativeProviderRuntime
//
// Configurazione dei provider nel runtime C CONDIVISO (`libgmb_runtime_core`), l'unica
// istanza per processo dopo la rifondazione "C unico motore" (fase 1/2). Serve a far sì
// che VECTORDB via FFI (shim in `libgmb_bsp`, stessa core) veda `AI SET ACTIVE %EMBEDDING`
// senza alcun mirroring di stato: il registry C è la fonte, qui si chiama direttamente.
//
// Direzione unica C# → C (AGENTS): se la dylib non c'è, i metodi sono no-op (false).
using System.Runtime.InteropServices;
using System.Text.Json;

namespace Basic.Providers;

public static class NativeProviderRuntime
{
    private const string Lib = "gmb_runtime_core";

    static NativeProviderRuntime()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(NativeProviderRuntime).Assembly,
                (name, _, _) => CommonLib.GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* un altro tipo dell'assembly ha già installato lo stesso resolver */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_provider_register_kind", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CRegister(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string role,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string kind,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string config);

    [DllImport(Lib, EntryPoint = "gmb_provider_set_active_explicit", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CSetActiveExplicit(
        [MarshalAs(UnmanagedType.LPUTF8Str)] string role,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string name);

    /// <summary>Registra (o aggiorna) il provider nel registry C. False se la dylib manca.</summary>
    public static bool Register(string role, string name, string kind, string configJson)
    {
        try { return CRegister(role, name, kind ?? "", configJson ?? "{}") == 1; }
        catch (DllNotFoundException) { return false; }
        catch (EntryPointNotFoundException) { return false; }
    }

    /// <summary>`AI SET ACTIVE %EMBEDDING/RERANKER, alias` sul registry C (explicit).</summary>
    public static bool SetActive(string role, string name)
    {
        try { return CSetActiveExplicit(role, name) == 1; }
        catch (DllNotFoundException) { return false; }
        catch (EntryPointNotFoundException) { return false; }
    }

    /// <summary>Porta nel registry C kind/config dell'alias (dal ProviderServer C#) e lo attiva.
    /// Il registry C resta l'unica fonte per l'embedding: nessuno stato duplicato.</summary>
    public static void SyncActive(string role, string name)
    {
        var ps = ProviderServer.Instance;
        string kind = ps.GetKind(name) ?? "";
        var cfg = ps.GetConfigMap(name);
        string json;
        try { json = JsonSerializer.Serialize(cfg); } catch { json = "{}"; }
        Register(role, name, kind, json);
        SetActive(role, name);
    }
}
