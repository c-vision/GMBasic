// CommonLib.FirstUseBootstrap.cs — PRIMO USO della CLI C# (`gmbcs`).
//
// PERCHÉ DELEGA. La logica di "procura quello che manca" — librerie native per RID e
// compilatore zig (gruppo `toolchain`) — vive UNA sola volta, nel runtime C
// (`GMBasic/native/gmb_runtime_c/src/gmb_first_use.c`), ed è invocabile con
// `gmbadmin first-use`. Qui non si duplica: si esegue quel comando. Vantaggi concreti:
//   * una sola politica di download (indice, sha256, estrazione `--strip-components=1`);
//   * niente decompressione xz in C# (System.Formats.Tar non legge `.tar.xz`);
//   * stessa scelta di ambito per tutti: `bootstrapScope` nei settings.
//
// COSTO A CACHE COMPLETA: un controllo di esistenza di `~/.gmbasic/.first-use-*` → si esce
// subito, senza processo e senza rete.
//
// NON BLOCCA MAI: se `gmbadmin` non c'è o la rete è giù, si stampa un avviso e `gmbcs`
// prosegue con ciò che ha.

using System;
using System.Diagnostics;
using System.IO;
using System.Linq;

namespace CommonLib;

public static class FirstUseBootstrap
{
    /// <summary>Trova `gmbadmin` (layout relativi all'eseguibile, poi PATH) — policy nel C.</summary>
    internal static string? FindAdminIn(string appBase, string? pathEnv)
    {
        var found = FirstUseBootstrapNative.FindAdmin(appBase, pathEnv);
        return found.Length == 0 ? null : found;
    }

    /// <summary>Marker di primo uso presente per QUALUNQUE RID (la cache è già completa).</summary>
    internal static bool MarkerPresent() => FirstUseBootstrapNative.MarkerPresent();

    /// <summary>Da chiamare all'inizio di `gmbcs`: scarica ciò che manca al primo uso.</summary>
    public static void EnsureAtFirstUse(string[] args)
    {
        var noBootstrap = args.Any(a => a == "--no-bootstrap");
        var rc = FirstUseBootstrapNative.HostAdmin(AppContext.BaseDirectory,
            Environment.GetEnvironmentVariable("PATH") ?? "", noBootstrap, out var admin);
        if (rc == 0) return;
        if (rc != 1 || admin.Length == 0)
        {
            Console.Error.WriteLine(
                "[first-use] gmbadmin non trovato: librerie/toolchain non verificate.\n" +
                "            rimedio: `gmb libs ensure` (oppure installare gmbadmin accanto a gmbcs).");
            return;
        }
        try
        {
            var psi = new ProcessStartInfo(admin, "first-use")
            {
                UseShellExecute = false,
                RedirectStandardError = false,
                RedirectStandardOutput = false,
            };
            using var p = Process.Start(psi);
            p?.WaitForExit();
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine($"[first-use] non eseguito: {ex.Message} — `gmb libs ensure` per il rimedio.");
        }
    }
}
