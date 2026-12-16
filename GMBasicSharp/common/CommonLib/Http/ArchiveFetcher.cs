// FILE: CommonLib.Http.ArchiveFetcher.cs
// Download + verifica sha256 + estrazione archivi: tutte le operazioni di protocollo/IO
// vivono nel runtime C condiviso (`gmb_archive_*` / `gmb_fetch_*`). Qui resta l'API pubblica
// e l'orchestrazione della cartella temporanea per FetchArchiveAsync.

using System.Net.Http;
using System.Text;

namespace CommonLib;

/// <summary>Download + verifica sha256 + estrazione archivi: una sola implementazione condivisa.</summary>
public static class ArchiveFetcher
{
    /// <summary>Scarica <paramref name="url"/> in <paramref name="destFile"/> (streaming, con progress).</summary>
    public static async Task<string> DownloadAsync(HttpClient http, string url, string destFile,
        Action<long, long>? progress = null, CancellationToken ct = default)
    {
        _ = http; // API storica: il trasporto è il client HTTP C condiviso
        await Task.Run(() => DownloadSync(url, destFile, progress, ct), ct).ConfigureAwait(false);
        return destFile;
    }

    private static void DownloadSync(string url, string destFile, Action<long, long>? progress, CancellationToken ct)
    {
        ArchiveNative.ProgressFn? p = progress is null
            ? null
            : (_, done, total, _, _) => progress(done, total >= 0 ? total : done);
        ArchiveNative.CancelFn cancel = _ => ct.IsCancellationRequested ? 1 : 0;
        var err = new byte[512];
        var rc = ArchiveNative.Download(url, destFile, p, IntPtr.Zero, cancel, IntPtr.Zero,
            err, (nuint)err.Length);
        GC.KeepAlive(p);
        GC.KeepAlive(cancel);
        if (rc == 0) return;
        if (ct.IsCancellationRequested) throw new OperationCanceledException(ct);
        var msg = ReadCString(err);
        throw new HttpRequestException(string.IsNullOrEmpty(msg) ? "HTTP download failed" : msg);
    }

    /// <summary>True se il file esiste, è non vuoto e il suo sha256 coincide con <paramref name="expectedSha"/>
    /// (o se <paramref name="expectedSha"/> è vuoto).</summary>
    public static bool VerifySha256(string path, string? expectedSha)
    {
        if (string.IsNullOrEmpty(expectedSha)) return true;
        return ArchiveNative.FetchVerifyFile(path, expectedSha.Trim(), 0) != 0;
    }

    /// <summary>Estrae un archivio in destDir. Formati: .zip, .tar.gz/.tgz, .tar, .gz (singolo file).
    /// Un formato non riconosciuto è trattato come file singolo (copiato in destDir).</summary>
    public static void Extract(string archivePath, string destDir)
    {
        if (ArchiveNative.Extract(archivePath, destDir) != 0)
            throw new IOException($"Estrazione archivio fallita: {archivePath}");
    }

    /// <summary>
    /// Scarica in una cartella temp, verifica lo sha256 (se dato) ed estrae in <paramref name="destDir"/>.
    /// Ritorna (ok, errore, byteScaricati).
    /// </summary>
    public static async Task<(bool Ok, string? Error, long Bytes)> FetchArchiveAsync(
        HttpClient http, string url, string destDir, string? sha256,
        Action<long, long>? progress = null, CancellationToken ct = default)
    {
        var tmp = Path.Combine(Path.GetTempPath(), "gmb_fetch_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(tmp);
        try
        {
            var suffix = url.EndsWith(".tar.gz", StringComparison.OrdinalIgnoreCase)
                ? ".tar.gz" : Path.GetExtension(new Uri(url).AbsolutePath);
            var archivePath = Path.Combine(tmp, "archive" + suffix);
            await DownloadAsync(http, url, archivePath, progress, ct).ConfigureAwait(false);
            var bytes = new FileInfo(archivePath).Length;
            if (!VerifySha256(archivePath, sha256))
                return (false, "sha256 non combacia dopo il download (archivio corrotto o URL cambiato)", bytes);
            Extract(archivePath, destDir);
            return (true, null, bytes);
        }
        finally
        {
            try { Directory.Delete(tmp, recursive: true); } catch { }
        }
    }

    private static string ReadCString(byte[] buf)
    {
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return n == 0 ? string.Empty : Encoding.UTF8.GetString(buf, 0, n);
    }
}
