// FILE: CommonLib.Http.HttpServerCertificate.cs
// Certificato server TLS: la risoluzione PEM/PKCS#12 (file unico, chiave accanto, fallback
// PKCS#12) vive nel runtime C condiviso (`gmb_http_cert_resolve`, usata anche dal server C).
// Qui resta solo la costruzione dell'oggetto X509Certificate2 per SslStream.

using System;
using System.Runtime.InteropServices;
using System.Security.Cryptography.X509Certificates;

namespace CommonLib.Http;

/// <summary>Certificato server TLS da PEM o PFX (stessa accettazione delle gambe native).</summary>
public static class HttpServerCertificate
{
    /// <summary>Ritorna il certificato o null se il file non è leggibile/non è un certificato.</summary>
    public static X509Certificate2? Load(string? path, string? password)
    {
        if (string.IsNullOrEmpty(path)) return null;
        try
        {
            if (HttpProtocolNative.CertResolve(path, out var isPem, out var certPtr, out var keyPtr) != 0)
                return null;
            try
            {
                var certPath = certPtr == IntPtr.Zero
                    ? path : Marshal.PtrToStringUTF8(certPtr) ?? path;
                if (isPem != 0)
                {
                    var keyPath = keyPtr == IntPtr.Zero ? null : Marshal.PtrToStringUTF8(keyPtr);
                    return string.IsNullOrEmpty(keyPath)
                        ? X509Certificate2.CreateFromPemFile(certPath)
                        : X509Certificate2.CreateFromPemFile(certPath, keyPath);
                }
                return LoadPkcs12(certPath, password);
            }
            finally
            {
                if (certPtr != IntPtr.Zero) HttpProtocolNative.WireFree(certPtr);
                if (keyPtr != IntPtr.Zero) HttpProtocolNative.WireFree(keyPtr);
            }
        }
        catch
        {
            return null;
        }
    }

    private static X509Certificate2 LoadPkcs12(string path, string? password)
        => string.IsNullOrEmpty(password)
            ? X509CertificateLoader.LoadPkcs12FromFile(path, null)
            : X509CertificateLoader.LoadPkcs12FromFile(path, password);
}
