// ANTI-STALE del runner test_ilrun (2026-12-10).
//
// PERCHÉ. `test_ilrun` esegue UN sample sulle gambe IL/PCode/VM-C usando le COPIE degli
// assembly del compilatore dentro il proprio `bin/<config>/net10.0`. Quelle copie sono
// aggiornate solo da un `dotnet build` del runner: nessuno lo fa prima della run (lo fa il
// gate xUnit per il progetto di test, non per i runner in `tools/runners/`). Dopo una
// modifica a `GMBasicSharp/*` una run diretta misura quindi codice VECCHIO, senza dirlo.
// Caso reale (2026-12-09): `test_ilrun.dll` + `GMBasic.Runtime.dll` del 16:35, `HttpService.cs`
// delle 18:44 → una GET su un file statico dava 404 (falso negativo) e faceva sospettare un
// bug HTTP che non esisteva.
//
// COSA FA. All'avvio (prima di caricare qualunque assembly del compilatore) confronta il
// mtime dei DLL tracciati nel proprio `bin` con il sorgente `.cs`/`.csproj` più recente del
// progetto corrispondente. Se una copia è più vecchia del suo sorgente:
//   1. ricostruisce il runner (`dotnet build` del csproj, output su stderr: stdout resta
//      l'output del programma BASIC);
//   2. rilancia sé stesso (`--freshness-reexec`) con gli argomenti originali, così misura
//      il codice NUOVO.
// Se anche dopo la ricostruzione resta stale, si ferma con un errore esplicito (exit 7):
// mai una misura falsa. Nessuna variabile d'ambiente, nessun interruttore per ignorarlo.

using System.Diagnostics;

namespace GmbTooling;

public static class RunnerFreshness
{
    /// <summary>Argomento interno del re-exec: NON è un parametro d'uso del runner.</summary>
    public const string ReexecFlag = "--freshness-reexec";

    /// <summary>Assembly del compilatore → cartella sorgente (relativa alla root del monorepo).
    /// Un DLL assente nel bin viene saltato (se manca, il runner fallisce da solo al primo uso).</summary>
    private static readonly (string Assembly, string SourceDir)[] Tracked =
    [
        ("Ast", "GMBasicSharp/common/Ast"),
        ("Lexer", "GMBasicSharp/common/Lexer"),
        ("Parser", "GMBasicSharp/common/Parser"),
        ("Compilation", "GMBasicSharp/common/Compilation"),
        ("Linker", "GMBasicSharp/common/Linker"),
        ("Compiler", "GMBasicSharp/common/Compiler"),
        ("CommonLib", "GMBasicSharp/common/CommonLib"),
        ("ClipperLib", "GMBasicSharp/common/ClipperLib"),
        ("CommonGraphics", "GMBasicSharp/common/CommonGraphics"),
        ("Pipeline", "GMBasicSharp/common/Pipeline"),
        ("GMBasic.StdLib", "GMBasicSharp/common/StdLib"),
        ("GMBasic.StdLib.Runtime", "GMBasicSharp/common/StdLib.Runtime"),
        ("GMBasic.IlBackend", "GMBasicSharp/common/IlBackendCodegen"),
        ("GMBasic.Runtime.IL", "GMBasicSharp/common/IlBackendRuntime"),
        ("GMBasic.Runtime", "GMBasicSharp/common/BRT"),
        ("Executor", "GMBasicSharp/Executor"),
        ("test_ilrun", "tools/runners/test_ilrun"),
    ];

    /// <summary>Tolleranza fra mtime del sorgente e mtime della DLL: il filesystem può
    /// arrotondare e l'ordine di scrittura nella stessa build non è garantito. Con 2 s non si
    /// producono falsi positivi su build reali; una modifica vera resta sempre rilevata.</summary>
    private static readonly TimeSpan Tolerance = TimeSpan.FromSeconds(2);

    /// <summary>
    /// Ritorna gli argomenti della run (senza <see cref="ReexecFlag"/>). Ricostruisce e
    /// rilancia il processo se le DLL sono stale; termina il processo (exit 7) se la
    /// ricostruzione non è possibile o non risolve.
    /// </summary>
    public static string[] EnsureFreshOrReexec(string[] rawArgs)
    {
        var args = rawArgs.Where(a => a != ReexecFlag).ToArray();
        var reexec = rawArgs.Length != args.Length;

        var root = FindRepoRoot();
        if (root is null) return args;   // fuori dal checkout: nessun confronto possibile

        var binDir = AppContext.BaseDirectory;
        var stale = FindStale(root, binDir);
        if (stale.Count == 0) return args;

        var detail = string.Join(Environment.NewLine + "       ", stale.Take(6));
        if (reexec)
            Fail("ricostruito, ma le DLL sono ANCORA più vecchie dei sorgenti (clock/build anomali)" +
                 Environment.NewLine + "       " + detail);

        var csproj = Path.Combine(root, "tools", "runners", "test_ilrun", "test_ilrun.csproj");
        Console.Error.WriteLine("[fresh] test_ilrun stale: ricostruisco prima di eseguire (misura sul codice NUOVO)");
        Console.Error.WriteLine("       " + detail);

        var psi = new ProcessStartInfo("dotnet")
        {
            WorkingDirectory = root,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            UseShellExecute = false,
        };
        psi.ArgumentList.Add("build");
        psi.ArgumentList.Add(csproj);
        psi.ArgumentList.Add("-v");
        psi.ArgumentList.Add("q");
        psi.ArgumentList.Add("--nologo");

        string buildOut, buildErr;
        int buildExit;
        try
        {
            using var proc = Process.Start(psi) ?? throw new InvalidOperationException("dotnet non avviato");
            var outTask = proc.StandardOutput.ReadToEndAsync();
            var errTask = proc.StandardError.ReadToEndAsync();
            proc.WaitForExit();
            buildOut = outTask.GetAwaiter().GetResult();
            buildErr = errTask.GetAwaiter().GetResult();
            buildExit = proc.ExitCode;
        }
        catch (Exception ex)
        {
            Fail($"impossibile avviare 'dotnet build': {ex.Message}");
            return args;   // irraggiungibile
        }

        if (buildExit != 0)
        {
            var lines = (buildErr + "\n" + buildOut)
                .Split('\n')
                .Select(l => l.Trim())
                .Where(l => l.Contains("error", StringComparison.OrdinalIgnoreCase))
                .Take(10)
                .ToArray();
            Fail($"rebuild FALLITO (dotnet build exit={buildExit}) — mi fermo: un runner vecchio dà misure false" +
                 Environment.NewLine + "       " + string.Join(Environment.NewLine + "       ", lines));
        }

        // Rilancia il processo ricostruito: è l'unico modo per misurare il codice nuovo
        // (gli assembly già caricati in questo processo sono quelli vecchi).
        var dll = Path.Combine(binDir, "test_ilrun.dll");
        var runPsi = new ProcessStartInfo("dotnet")
        {
            WorkingDirectory = Environment.CurrentDirectory,
            UseShellExecute = false,
        };
        runPsi.ArgumentList.Add(dll);
        runPsi.ArgumentList.Add(ReexecFlag);
        foreach (var a in args) runPsi.ArgumentList.Add(a);
        using var child = Process.Start(runPsi) ?? throw new InvalidOperationException("re-exec non avviato");
        child.WaitForExit();
        Environment.Exit(child.ExitCode);
        return args;   // irraggiungibile
    }

    private static List<string> FindStale(string root, string binDir)
    {
        var problems = new List<string>();
        foreach (var (assembly, relDir) in Tracked)
        {
            var dll = Path.Combine(binDir, assembly + ".dll");
            var srcDir = Path.Combine(root, relDir.Replace('/', Path.DirectorySeparatorChar));
            if (!File.Exists(dll) || !Directory.Exists(srcDir)) continue;

            var newest = NewestSource(srcDir);
            if (newest is not { } src) continue;

            var dllTime = File.GetLastWriteTimeUtc(dll);
            if (src.Time > dllTime + Tolerance)
                problems.Add($"{assembly}.dll è del {dllTime:yyyy-MM-dd HH:mm:ss}Z " +
                             $"ma '{Path.GetRelativePath(root, src.File)}' è del {src.Time:yyyy-MM-dd HH:mm:ss}Z");
        }
        return problems;
    }

    private static (string File, DateTime Time)? NewestSource(string dir)
    {
        (string File, DateTime Time)? best = null;
        foreach (var f in Directory.EnumerateFiles(dir, "*.cs", SearchOption.AllDirectories))
        {
            var norm = f.Replace('\\', '/');
            if (norm.Contains("/obj/") || norm.Contains("/bin/")) continue;
            var t = File.GetLastWriteTimeUtc(f);
            if (best is null || t > best.Value.Time) best = (f, t);
        }
        foreach (var f in Directory.EnumerateFiles(dir, "*.csproj", SearchOption.TopDirectoryOnly))
        {
            var t = File.GetLastWriteTimeUtc(f);
            if (best is null || t > best.Value.Time) best = (f, t);
        }
        return best;
    }

    private static string? FindRepoRoot()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        while (dir is not null)
        {
            if (Directory.Exists(Path.Combine(dir.FullName, "GMBasicSharp", "common", "Parser")))
                return dir.FullName;
            dir = dir.Parent;
        }
        return null;
    }

    private static void Fail(string message)
    {
        Console.Error.WriteLine("[fresh] " + message);
        Console.Error.WriteLine("       rimedio: dotnet build tools/runners/test_ilrun");
        Environment.Exit(7);
    }
}
