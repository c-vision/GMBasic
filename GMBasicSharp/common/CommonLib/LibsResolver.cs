// FILE: CommonLib.LibsResolver.cs
//
// LibsResolver — UN solo punto che risponde a "dammi la libreria nativa <file>" per il
// mondo C#: cache → manifest (GMBasicModules) → download+sha → path. Nessun loader deve più
// conoscere i percorsi: MlNativeEngine, CGfxNative, TrayUtils, SqlCsvExtension, FfiService e
// CoreLibsBootstrap chiedono qui.
//
// MODELLO (Knowledge/GMBasicModules-Repo-Fidati.md, Resources-libs-Classificazione-Confine.md)
//   c-vision/GMBasicModules è l'UNICA fonte. Un indice, `libs-manifest.json`, descrive per RID:
//     groups:  support | engine | core  → release GitHub (zip per gruppo)
//              torch                    → EXTERNAL (download.pytorch.org), stesso protocollo
//     files:   nome → { gruppo, sha256, size }   ← è questo che rende il download GRANULARE
//   Le librerie si scaricano ON-DEMAND in `~/.gmbasic/libs/<rid>/` (configurabile con
//   `paths.libsCacheDir`). Il repo non le contiene e non le distribuisce.
//
// REGOLE
//   * niente variabili d'ambiente per configurare (AGENTS §Regola-primaria): settings, non env;
//   * nessun risultato silenzioso: se un file non è risolvibile si lancia un errore ESPLICITO
//     con l'elenco dei posti cercati;
//   * la cache è verificata con sha256 (un file corrotto viene riscaricato, non usato);
//   * il compilatore NON è richiesto: i tre gruppi arrivano firmati/verificati dall'indice.

using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace CommonLib;

/// <summary>Errore esplicito di risoluzione di una libreria nativa (mai silenzioso).</summary>
public sealed class LibsResolutionException : Exception
{
    public LibsResolutionException(string message) : base(message) { }
}

public sealed record LibsManifestFile(
    [property: JsonPropertyName("group")] string Group,
    /// <summary>URL del SINGOLO file (modello "un asset per file", kind="files"). Se è
    /// presente, il resolver scarica solo questo file invece dell'archivio del gruppo.</summary>
    [property: JsonPropertyName("url")] string? Url,
    [property: JsonPropertyName("sha256")] string? Sha256,
    [property: JsonPropertyName("size")] long Size);

public sealed record LibsGroupRid(
    [property: JsonPropertyName("archive")] string? Archive,
    [property: JsonPropertyName("url")] string? Url,
    [property: JsonPropertyName("sha256")] string? Sha256,
    [property: JsonPropertyName("size")] long Size,
    [property: JsonPropertyName("extractRoot")] string? ExtractRoot);

public sealed record LibsGroup(
    [property: JsonPropertyName("kind")] string? Kind,
    [property: JsonPropertyName("tag")] string? Tag,
    [property: JsonPropertyName("rids")] Dictionary<string, LibsGroupRid>? Rids);

public sealed record LibsRid(
    [property: JsonPropertyName("groups")] Dictionary<string, LibsGroup>? Groups,
    [property: JsonPropertyName("files")] Dictionary<string, LibsManifestFile>? Files);

public sealed record LibsManifest(
    [property: JsonPropertyName("version")] string? Version,
    [property: JsonPropertyName("cacheDir")] string? CacheDir,
    [property: JsonPropertyName("rids")] Dictionary<string, LibsRid>? Rids);

/// <summary>Stato di un file rispetto alla cache (per `gmb libs status`/`check`).</summary>
public enum LibsFileStatus { Cached, Missing, BadSha }

public sealed record LibsFileState(string Name, string Group, LibsFileStatus Status, long Size);

public static class LibsResolver
{
    /// <summary>Indice canonico: copia versionata nel repo, altrimenti scaricato da `main`.</summary>
    public const string ManifestUrl =
        "https://raw.githubusercontent.com/c-vision/GMBasicModules/main/libs-manifest.json";

    /// <summary>Gruppi che compongono il runtime "base": senza questi nessuna dylib nostra si carica.
    /// `engine` NON è il motore AI ma il suo PLUMBING (codec/token/vision wrapper): ogni `libgmb_*`
    /// linka `libllmcodec_{fp8,ggml,mlx_affine}` e `libllmtoken` (verificato con `otool -L`, e un
    /// dlopen senza di loro fallisce con "Library not loaded"). I motori pesanti (MLX/llama) stanno
    /// nel gruppo `llmmotor`, che serve solo per l'inferenza locale.</summary>
    public static readonly string[] LegacyBaseGroups = ["support", "core", "engine"];

    /// <summary>Gruppo UNICO che rende un'app funzionante (dal 2026-10-30): boot + core + engine +
    /// support. Esiste perché `core` richiede `engine` e i nostri runtime linkano terze parti:
    /// tenerli separati produceva combinazioni installabili ma non funzionanti.</summary>
    public const string RuntimeGroup = "runtime";

    /// <summary>Gruppo del PAYLOAD DI COMPILAZIONE (header + statiche nostre).</summary>
    public const string DevGroup = "dev";

    /// <summary>Gruppo delle NOSTRE lib FFI (amqp, grpc, kafka, media, mqtt, nats, protobuf):
    /// caricate con `DECLARE … LIB` a runtime, mai linkate. Sono ~290 KB in tutto e servono perché
    /// `REQUIRE amqp` funzioni SUBITO su ogni gamba: la VM/C gira in un processo esterno
    /// (`gmb_vm_host`) che non ha un `<exe>.libs.txt` e quindi non può scaricarle on-demand, e la
    /// gamba C99 le scarica accanto all'eseguibile. Con `ffi` nei gruppi base il `gmb libs ensure`
    /// (e il bootstrap) le mette in cache una volta per tutte.</summary>
    public const string FfiGroup = "ffi";

    private static readonly Dictionary<string, string[]> _baseGroups = new(StringComparer.Ordinal);
    private static readonly object _baseGroupsLock = new();

    /// <summary>Gruppi base per il RID, risolti sull'indice: `runtime` se l'indice lo espone,
    /// altrimenti i tre storici (`support`+`core`+`engine`) degli indici fino al 2026-10-29.
    /// NON è una costante: cambiare la costante a mano ruppe `gmb setup status` ("stato=assente")
    /// sui RID nuovi, dove `core`/`engine` non esistono più.</summary>
    public static string[] BaseGroupsFor(string? rid = null)
    {
        rid ??= Rid();
        lock (_baseGroupsLock)
        {
            if (_baseGroups.TryGetValue(rid, out var hit)) return hit;
            var res = LegacyBaseGroups;
            try
            {
                var m = LoadManifestAsync().GetAwaiter().GetResult();
                if (m.Rids is not null && m.Rids.TryGetValue(rid, out var r) && r.Files is not null
                    && r.Files.Values.Any(f => string.Equals(f.Group, RuntimeGroup, StringComparison.OrdinalIgnoreCase)))
                    res = [RuntimeGroup];
                // `ffi` (le nostre lib FFI, ~290 KB): se l'indice lo espone per questo RID va
                // garantito insieme al runtime — vedi la nota su FfiGroup (VM/C non ha libs.txt).
                if (m.Rids is not null && m.Rids.TryGetValue(rid, out var rf) && rf.Files is not null
                    && rf.Files.Values.Any(f => string.Equals(f.Group, FfiGroup, StringComparison.OrdinalIgnoreCase)))
                    res = [.. res, FfiGroup];
            }
            catch { /* indice non leggibile: si resta sui gruppi storici */ }
            _baseGroups[rid] = res;
            return res;
        }
    }

    /// <summary>Gruppi che un'app deve avere per funzionare (vedi `BaseGroupsFor`).</summary>
    public static string[] BaseGroups => BaseGroupsFor();

    /// <summary>Motori di inferenza locale (MLX + metallib, llama.cpp/ggml/mtmd + wrapper).</summary>
    public const string MotorGroup = "llmmotor";

    /// <summary>Gruppo esterno (pytorch.org), scaricato per-file quando serve.</summary>
    public const string TorchGroup = "torch";

    // ── percorsi ────────────────────────────────────────────────────────────────────────────
    /// <summary>Radice della cache librerie (`~/.gmbasic/libs`, override in paths.libsCacheDir).</summary>
    public static string CacheRoot => GmbiPaths.LibsCacheRoot;

    /// <summary>Cartella della cache per il RID: `<cache>/<rid>/` (piatta, nomi di file reali).</summary>
    public static string CacheDir(string rid) => GmbiPaths.LibsCacheDir(rid);

    /// <summary>RID della macchina corrente: delega a GmbBoot (C `gmb_rid`).</summary>
    public static string Rid() => GmbBoot.Rid();

    /// <summary>Cartelle "legacy" (checkout di sviluppo) da cui importare una libreria assente
    /// in cache: prima di scaricare si prova a copiare da qui (una volta sola). Ordine e
    /// composizione nel runtime C (`gmb_libs_legacy_dirs_joined`).</summary>
    public static IEnumerable<string> LegacyDirs(string rid)
    {
        _ = GmbiPaths.RepoRoot;
        return LibsResolverNative.LegacyDirs(rid, FileSystemUtils.CoreAppPath());
    }

    // ── manifest ────────────────────────────────────────────────────────────────────────────
    /// <summary>Percorso del manifest usato: la `config/` CONDIVISA alla radice del monorepo
    /// (una sola copia; `Resources/` è per font e immagini, non per gli indici).</summary>
    public static string LocalManifestPath => LibsResolverNative.ManifestLocalPath(GmbiPaths.SharedConfigDir);

    /// <summary>Copia spedita con l'app (distribuzione senza checkout): &lt;exe&gt;/config/libs-manifest.json
    /// (la build la prende dalla `config/` condivisa).</summary>
    public static string ShippedManifestPath => LibsResolverNative.ManifestShippedPath(AppContext.BaseDirectory);

    /// <summary>Carica il manifest: copia nel repo → copia spedita → cache locale → download da `main`.</summary>
    public static async Task<LibsManifest> LoadManifestAsync(HttpClient? http = null, Action<string>? log = null,
        CancellationToken ct = default)
    {
        var cached = LibsResolverNative.ManifestCachePath();
        foreach (var p in new[] { LocalManifestPath, ShippedManifestPath, cached })
        {
            if (!FileSystemUtilsNative.FileExists(p)) continue;
            try
            {
                var m = JsonSerializer.Deserialize<LibsManifest>(FileReadWriteUtils.CoreReadAllText(p));
                if (m?.Rids is { Count: > 0 }) return m;
            }
            catch (Exception ex) { log?.Invoke($"[libs] manifest illeggibile ({p}): {ex.Message}"); }
        }

        http ??= new HttpClient { Timeout = TimeSpan.FromMinutes(2) };
        log?.Invoke($"[libs] scarico l'indice: {ManifestUrl}");
        EnsureDir(CacheRoot);
        var tmp = cached + ".part";
        try
        {
            await ArchiveFetcher.DownloadAsync(http, ManifestUrl, tmp, null, ct).ConfigureAwait(false);
            var json = FileReadWriteUtils.CoreReadAllText(tmp);
            var man = JsonSerializer.Deserialize<LibsManifest>(json)
                      ?? throw new LibsResolutionException($"indice non valido: {ManifestUrl}");
            if (FileSystemUtilsNative.WriteIfChanged(cached, System.Text.Encoding.UTF8.GetBytes(json)) < 0)
                throw new IOException($"Impossibile scrivere il manifest in cache: {cached}");
            return man;
        }
        finally
        {
            FileSystemUtilsNative.DeleteFile(tmp);
        }
    }

    /// <summary>File del gruppo dichiarati nel manifest per il RID.</summary>
    public static IReadOnlyList<string> GroupFiles(LibsManifest m, string rid, string group)
    {
        if (m.Rids is null || !m.Rids.TryGetValue(rid, out var r) || r.Files is null) return [];
        var names = new string[r.Files.Count];
        var groups = new string[r.Files.Count];
        var i = 0;
        foreach (var kv in r.Files)
        {
            names[i] = kv.Key;
            groups[i] = kv.Value.Group;
            i++;
        }
        return LibsResolverNative.GroupFiles(names, groups, group);
    }

    // ── stato ───────────────────────────────────────────────────────────────────────────────
    /// <summary>Stato dei file del manifest rispetto alla cache (sha verificato nel C).</summary>
    public static IReadOnlyList<LibsFileState> Status(LibsManifest m, string rid)
        => StatusFiltered(m, rid, null);

    private static IReadOnlyList<LibsFileState> StatusFiltered(LibsManifest m, string rid,
        string[]? wantedGroups)
    {
        var list = new List<LibsFileState>();
        if (m.Rids is null || !m.Rids.TryGetValue(rid, out var r) || r.Files is null) return list;
        var names = new string[r.Files.Count];
        var groups = new string[r.Files.Count];
        var shas = new string?[r.Files.Count];
        var i = 0;
        foreach (var kv in r.Files)
        {
            names[i] = kv.Key;
            groups[i] = kv.Value.Group;
            shas[i] = kv.Value.Sha256;
            i++;
        }
        var (sortedNames, statuses) = LibsResolverNative.ScanStatus(rid, names, groups, shas, wantedGroups);
        for (var k = 0; k < sortedNames.Length; k++)
        {
            if (!r.Files.TryGetValue(sortedNames[k], out var f)) continue;
            var st = statuses[k] switch
            {
                0 => LibsFileStatus.Cached,
                1 => LibsFileStatus.Missing,
                2 => LibsFileStatus.BadSha,
                _ => throw new IOException($"Stato cache non valido per '{CachePath(rid, sortedNames[k])}'"),
            };
            list.Add(new LibsFileState(sortedNames[k], f.Group, st, f.Size));
        }
        return list;
    }

    // ── ensure ──────────────────────────────────────────────────────────────────────────────
    /// <summary>Garantisce TUTTI i file di un gruppo, scaricando il bundle una sola volta.</summary>
    public static async Task<int> EnsureGroupAsync(string group, string? rid = null, Action<string>? log = null,
        HttpClient? http = null, CancellationToken ct = default)
    {
        rid ??= Rid();
        var m = await LoadManifestAsync(http, log, ct).ConfigureAwait(false);
        var names = GroupFiles(m, rid, group);
        if (names.Count == 0)
            throw new LibsResolutionException(
                $"il gruppo '{group}' non ha file per il RID '{rid}' nell'indice (version {m.Version})");
        var n = await EnsureAsync(names, rid, log, http, ct).ConfigureAwait(false);
        // alias da linker anche per i file già in cache (idempotente)
        foreach (var name in names)
        {
            var p = CachePath(rid, name);
            if (FileSystemUtilsNative.FileExists(p)) EnsureLinkerAlias(p);
        }
        return n;
    }

    /// <summary>Garantisce un singolo file (lo trova nel suo gruppo tramite l'indice).</summary>
    public static Task<string> EnsureAsync(string fileName, string? rid = null, Action<string>? log = null,
        HttpClient? http = null, CancellationToken ct = default)
        => EnsureOneAsync(fileName, rid ?? Rid(), log, http, ct);

    /// <summary>Garantisce un insieme di file, raggruppati per bundle (un download per gruppo).</summary>
    public static async Task<int> EnsureAsync(IEnumerable<string> fileNames, string? rid = null,
        Action<string>? log = null, HttpClient? http = null, CancellationToken ct = default)
    {
        rid ??= Rid();
        var m = await LoadManifestAsync(http, log, ct).ConfigureAwait(false);
        if (m.Rids is null || !m.Rids.TryGetValue(rid, out var r) || r.Files is null)
            throw new LibsResolutionException($"RID '{rid}' assente nell'indice (version {m.Version})");
        http ??= new HttpClient { Timeout = TimeSpan.FromMinutes(30) };

        var requested = fileNames as IList<string> ?? fileNames.ToList();
        var requestedArr = new string[requested.Count];
        for (var i = 0; i < requestedArr.Length; i++) requestedArr[i] = requested[i] ?? "";
        var missing = new List<string>();
        foreach (var n in LibsResolverNative.DistinctNames(requestedArr))
        {
            var path = CachePath(rid, n);
            if (FileSystemUtilsNative.FileExists(path) && ArchiveFetcher.VerifySha256(path, r.Files[n].Sha256)) continue;
            missing.Add(n);
        }
        if (missing.Count == 0) return 0;

        var missingNames = missing.ToArray();
        var missingGroups = new string[missingNames.Length];
        var hasUrl = new int[missingNames.Length];
        for (var i = 0; i < missingNames.Length; i++)
        {
            var f = r.Files[missingNames[i]];
            missingGroups[i] = f.Group;
            hasUrl[i] = string.IsNullOrEmpty(f.Url) ? 0 : 1;
        }
        var part = LibsResolverNative.PartitionMissing(missingNames, missingGroups, hasUrl);
        var done = 0;
        var pos = 0;
        for (var gi = 0; gi < part.Groups.Length; gi++)
        {
            var gname = part.Groups[gi];
            var directCount = part.DirectCounts[gi];
            var archivedCount = part.ArchivedCounts[gi];
            // Modello "un asset per file" (kind="files"): ogni file ha il proprio URL → si
            // scarica SOLO quello (nessun archivio di gruppo).
            for (var j = 0; j < directCount; j++)
            {
                var n = part.OrderedNames[pos++];
                done += await InstallFileAsync(n, r.Files[n], rid, log, http, ct).ConfigureAwait(false);
            }
            if (archivedCount == 0) continue;
            var archived = new string[archivedCount];
            for (var j = 0; j < archivedCount; j++) archived[j] = part.OrderedNames[pos++];
            if (r.Groups is null || !r.Groups.TryGetValue(gname, out var g) || g.Rids is null
                || !g.Rids.TryGetValue(rid, out var gr) || string.IsNullOrEmpty(gr.Url))
                throw new LibsResolutionException(
                    $"gruppo '{gname}' senza URL per il RID '{rid}' nell'indice (version {m.Version})");
            done += await InstallFromArchiveAsync(gname, gr, r.Files, archived, rid, log, http, ct)
                        .ConfigureAwait(false);
        }
        return done;
    }

    private static string CachePath(string rid, string name)
        => LibsResolverNative.CachePath(rid, name)
           ?? throw new InvalidOperationException($"Percorso cache libreria non calcolabile: {rid}/{name}");

    private static void EnsureDir(string dir)
    {
        if (!FileSystemUtilsNative.MkdirP(dir))
            throw new IOException($"Impossibile creare la directory: {dir}");
    }

    /// <summary>Scarica UN file dal suo URL (modello per-file), verifica lo sha256 e lo mette in
    /// cache in modo atomico (<c>.part</c> → rename). Un file per richiesta: nessun archivio.</summary>
    private static async Task<int> InstallFileAsync(string name, LibsManifestFile f, string rid,
        Action<string>? log, HttpClient http, CancellationToken ct)
    {
        if (string.IsNullOrEmpty(f.Url))
            throw new LibsResolutionException($"'{name}': URL assente nell'indice");
        var dest = CachePath(rid, name);
        EnsureDir(FileSystemUtilsNative.PathDirName(dest));
        var tmp = dest + ".part";
        try
        {
            log?.Invoke($"[libs] scarico {name} ({Fmt(f.Size)})");
            await ArchiveFetcher.DownloadAsync(http, f.Url, tmp, null, ct).ConfigureAwait(false);
            if (!ArchiveFetcher.VerifySha256(tmp, f.Sha256))
            {
                FileSystemUtilsNative.DeleteFile(tmp);
                throw new LibsResolutionException(
                    $"sha256 di '{name}' NON valido dopo il download (asset appena ripubblicato? la CDN può servire byte vecchi: riprova tra 1-2 minuti)");
            }
            if (FileSystemUtilsNative.MoveFile(tmp, dest) != 0)
                throw new IOException($"Impossibile spostare '{tmp}' in '{dest}'");
            EnsureLinkerAlias(dest);
            log?.Invoke($"[libs]   ✓ {name}");
            return 1;
        }
        catch
        {
            FileSystemUtilsNative.DeleteFile(tmp);
            throw;
        }
    }

    private static async Task<string> EnsureOneAsync(string fileName, string rid, Action<string>? log,
        HttpClient? http, CancellationToken ct)
    {
        var m = await LoadManifestAsync(http, log, ct).ConfigureAwait(false);
        var path = CachePath(rid, fileName);

        if (m.Rids is not null && m.Rids.TryGetValue(rid, out var r) && r.Files is not null
            && r.Files.TryGetValue(fileName, out var f))
        {
            if (FileSystemUtilsNative.FileExists(path) && ArchiveFetcher.VerifySha256(path, f.Sha256)) return path;
            await EnsureAsync([fileName], rid, log, http, ct).ConfigureAwait(false);
            if (FileSystemUtilsNative.FileExists(path) && ArchiveFetcher.VerifySha256(path, f.Sha256)) return path;
            throw new LibsResolutionException($"'{fileName}' non è stato installato correttamente in {path}");
        }

        // non indicizzato: importo dal checkout legacy (una volta), mai silenziosamente assente
        EnsureDir(CacheDir(rid));
        _ = GmbiPaths.RepoRoot;
        var legacy = LibsResolverNative.ImportLegacy(rid, fileName, path, FileSystemUtils.CoreAppPath());
        if (legacy.Status == 1)
        {
            log?.Invoke($"[libs] '{fileName}' importato dal checkout: {legacy.Source}");
            return path;
        }
        if (legacy.Status == 2)
            throw new IOException($"Impossibile copiare '{legacy.Source}' in '{path}'");
        if (legacy.Status < 0)
            throw new LibsResolutionException($"Import legacy fallito per '{fileName}'.");
        throw new LibsResolutionException(
            $"'{fileName}' non è nell'indice delle librerie (version {m.Version}) e non esiste in: " +
            legacy.Tried + ". Aggiungerlo a un gruppo con tools/libs_publish_gh.sh.");
    }

    /// <summary>Scarica (una volta) il bundle e ne estrae SOLO i file richiesti, verificando lo sha.</summary>
    private static async Task<int> InstallFromArchiveAsync(string group, LibsGroupRid gr,
        Dictionary<string, LibsManifestFile> files, string[] wanted, string rid, Action<string>? log,
        HttpClient http, CancellationToken ct)
    {
        if (string.IsNullOrEmpty(gr.Url))
            throw new LibsResolutionException($"gruppo '{group}': URL mancante per il RID '{rid}'");

        var downloads = LibsResolverNative.DownloadsDir();
        EnsureDir(downloads);
        var archive = LibsResolverNative.DownloadArchivePath(group, gr.Archive);
        var reused = FileSystemUtilsNative.FileExists(archive) && ArchiveFetcher.VerifySha256(archive, gr.Sha256);

        if (!reused)
        {
            // Download con RETRY: subito dopo un `gh release upload --clobber` la CDN di GitHub
            // può ancora servire i byte VECCHI per qualche decina di secondi (caso reale: sha
            // mismatch al primo tentativo, corretto al secondo). Si riprova, poi errore esplicito.
            var attempts = string.IsNullOrEmpty(gr.Sha256) ? 1 : 3;
            for (var attempt = 1; attempt <= attempts; attempt++)
            {
                log?.Invoke($"[libs] scarico il gruppo '{group}' ({Fmt(gr.Size)}) — {gr.Url}" +
                            (attempt > 1 ? $"  (tentativo {attempt}/{attempts})" : ""));
                var lastPct = -1;
                await ArchiveFetcher.DownloadAsync(http, gr.Url, archive, (done, total) =>
                {
                    if (total <= 0) return;
                    var pct = (int)(done * 100 / total);
                    if (pct >= lastPct + 20) { lastPct = pct; log?.Invoke($"[libs]   {pct}% ({Fmt(done)}/{Fmt(total)})"); }
                }, ct).ConfigureAwait(false);
                if (string.IsNullOrEmpty(gr.Sha256) || ArchiveFetcher.VerifySha256(archive, gr.Sha256))
                    break;
                if (attempt == attempts)
                    throw new LibsResolutionException(
                        $"sha256 dell'archivio '{FileSystemUtilsNative.PathFileName(archive)}' NON valido dopo {attempts} tentativi " +
                        "(asset appena ripubblicato? la CDN può servire i byte vecchi: riprova tra 1-2 minuti)");
                log?.Invoke($"[libs]   sha non corrispondente (CDN in aggiornamento) — riprovo tra 5s…");
                FileSystemUtilsNative.DeleteFile(archive);
                await Task.Delay(TimeSpan.FromSeconds(5), ct).ConfigureAwait(false);
            }
        }
        else log?.Invoke($"[libs] archivio '{group}' già scaricato e verificato: {archive}");

        var dir = CacheDir(rid);
        EnsureDir(dir);
        var installed = 0;
        foreach (var name in wanted)
        {
            ct.ThrowIfCancellationRequested();
            var dest = CachePath(rid, name);
            EnsureDir(FileSystemUtilsNative.PathDirName(dest));
            var tmp = dest + ".part";
            if (LibsResolverNative.ExtractEntry(archive, name, gr.ExtractRoot ?? "", tmp) == 0)
                throw new LibsResolutionException(
                    $"'{name}' non è dentro il bundle '{group}' ({FileSystemUtilsNative.PathFileName(archive)}) — indice e asset divergono");
            if (files.TryGetValue(name, out var f) && !ArchiveFetcher.VerifySha256(tmp, f.Sha256))
            {
                FileSystemUtilsNative.DeleteFile(tmp);
                throw new LibsResolutionException($"sha256 di '{name}' NON valido dopo l'estrazione (bundle '{group}')");
            }
            if (FileSystemUtilsNative.MoveFile(tmp, dest) != 0)
                throw new IOException($"Impossibile spostare '{tmp}' in '{dest}'");
            EnsureLinkerAlias(dest);
            installed++;
            log?.Invoke($"[libs]   ✓ {name} ({Fmt(files.TryGetValue(name, out var z) ? z.Size : 0)})");
        }

        // l'archivio non serve più: la cache tiene i FILE (verificati), non i bundle
        FileSystemUtilsNative.DeleteFile(archive);
        return installed;
    }

    /// <summary>Alias per il LINKER: dai bundle arrivano i soname versionati
    /// (`libzstd.1.5.7.dylib`, `libcrypto.3.dylib`, `liblz4.1.10.0.dylib`), ma `-lzstd`/`find_library`
    /// cercano il nome NON versionato. Crea un symlink relativo `lib<base>.dylib` quando manca
    /// (idempotente; `prune` non li tocca perché sono symlink derivati).</summary>
    private static void EnsureLinkerAlias(string path)
    {
        try { _ = LibsResolverNative.EnsureAlias(path); }
        catch { /* niente symlink (es. Windows senza privilegi): il file versionato resta usabile */ }
    }

    private static string Fmt(long b) =>
        b >= 1_048_576 ? $"{b / 1048576.0:F1} MB" : b >= 1024 ? $"{b / 1024.0:F0} KB" : $"{b} B";

    /// <summary>Verifica di integrità dei gruppi indicati (uso: bootstrap, CI, `gmb libs check`).</summary>
    public static async Task<IReadOnlyList<LibsFileState>> CheckAsync(IEnumerable<string>? groups = null,
        string? rid = null, HttpClient? http = null, CancellationToken ct = default)
    {
        rid ??= Rid();
        var m = await LoadManifestAsync(http, null, ct).ConfigureAwait(false);
        return StatusFiltered(m, rid, groups?.ToArray());
    }

    /// <summary>Elenco dei gruppi presenti nell'indice per il RID (con numero di file e byte).</summary>
    public static IReadOnlyList<(string Group, int Files, long Bytes, string Kind, string? Tag)> Groups(
        LibsManifest m, string rid)
    {
        if (m.Rids is null || !m.Rids.TryGetValue(rid, out var r) || r.Files is null) return [];
        var groups = new string[r.Files.Count];
        var sizes = new long[r.Files.Count];
        var i = 0;
        foreach (var kv in r.Files)
        {
            groups[i] = kv.Value.Group;
            sizes[i] = kv.Value.Size;
            i++;
        }
        var summary = LibsResolverNative.GroupsSummary(groups, sizes);
        if (summary.Length == 0) return [];
        var lines = StringUtilsNative.SplitTokens(summary, "\n");
        var result = new List<(string Group, int Files, long Bytes, string Kind, string? Tag)>(lines.Length);
        foreach (var line in lines)
        {
            var p1 = line.IndexOf('\t');
            var p2 = p1 < 0 ? -1 : line.IndexOf('\t', p1 + 1);
            if (p1 <= 0 || p2 <= p1) continue;
            if (!int.TryParse(line.AsSpan(p1 + 1, p2 - p1 - 1), out var files)) continue;
            if (!long.TryParse(line.AsSpan(p2 + 1), out var bytes)) continue;
            var key = line[..p1];
            var grp = r.Groups is not null && r.Groups.TryGetValue(key, out var gg) ? gg : null;
            result.Add((key, files, bytes, grp?.Kind ?? "github-release", grp?.Tag));
        }
        return result;
    }
}
