// FILE: CommonLib.Http.ArchiveFetcher.cs
// Download + verifica sha256 + estrazione archivi: tutte le operazioni di protocollo/IO
// vivono nel runtime C condiviso (`gmb_archive_*` / `gmb_fetch_*`). Qui resta l'API pubblica
// e l'orchestrazione della cartella temporanea per FetchArchiveAsync.

using System.Net.Http;
using System.Runtime.InteropServices;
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
        throw new HttpRequestException(ReadCString(err));
    }

    /// <summary>True se il file esiste, è non vuoto e il suo sha256 coincide con <paramref name="expectedSha"/>
    /// (o se <paramref name="expectedSha"/> è vuoto). Policy in C (`gmb_archive_verify_sha256`).</summary>
    public static bool VerifySha256(string path, string? expectedSha)
        => ArchiveNative.VerifySha256(path, expectedSha) != 0;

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
        _ = http;
        return await Task.Run(() =>
        {
            ArchiveNative.ProgressFn? p = progress is null
                ? null
                : (_, done, total, _, _) => progress(done, total >= 0 ? total : done);
            ArchiveNative.CancelFn cancel = _ => ct.IsCancellationRequested ? 1 : 0;
            var rc = ArchiveNative.Fetch(url, destDir, sha256, p, IntPtr.Zero, cancel, IntPtr.Zero,
                out var bytes, out var errPtr);
            GC.KeepAlive(p);
            GC.KeepAlive(cancel);
            var error = errPtr == IntPtr.Zero ? null : (Marshal.PtrToStringUTF8(errPtr) ?? "");
            if (errPtr != IntPtr.Zero) ArchiveNative.FreeStr(errPtr);
            if (rc == 0) return (true, null, bytes);
            if (rc == 1) return (false, error, bytes);
            if (ct.IsCancellationRequested || rc == -2) throw new OperationCanceledException(ct);
            if (rc == -1) throw new HttpRequestException(error ?? "");
            throw new IOException(error ?? "");
        }, ct).ConfigureAwait(false);
    }

    private static string ReadCString(byte[] buf)
    {
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = buf.Length;
        return n == 0 ? string.Empty : Encoding.UTF8.GetString(buf, 0, n);
    }
}
