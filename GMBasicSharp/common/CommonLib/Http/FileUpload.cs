// FILE: CommonLib.Http.FileUpload.cs
// Core di validazione file upload: delega a gmb_upload_allowed_extension /
// gmb_upload_detect_type / gmb_upload_safe_name del runtime C condiviso (gmb_encoding.c).

using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

/// <summary>
/// Core condiviso di validazione file upload: whitelist estensione, sniffing magic-number,
/// nome file sicuro. Le implementazioni vivono nel runtime C (§0bis).
/// </summary>
public static class FileUpload
{
    /// <summary>True se l'estensione del file è nella whitelist (case-insensitive).</summary>
    public static bool HasAllowedExtension(string fileName, IEnumerable<string> allowedExtensions)
    {
        var list = allowedExtensions.ToList();
        if (list.Count == 0) return false;
        var ptrs = new List<IntPtr>(list.Count);
        var arrayPtr = IntPtr.Zero;
        try
        {
            foreach (var ext in list)
                ptrs.Add(Marshal.StringToCoTaskMemUTF8(ext ?? ""));
            arrayPtr = Marshal.AllocHGlobal(IntPtr.Size * ptrs.Count);
            for (var i = 0; i < ptrs.Count; i++)
                Marshal.WriteIntPtr(arrayPtr, i * IntPtr.Size, ptrs[i]);
            return HttpNative.UploadAllowedExtension(fileName ?? "", arrayPtr, ptrs.Count) != 0;
        }
        finally
        {
            if (arrayPtr != IntPtr.Zero) Marshal.FreeHGlobal(arrayPtr);
            foreach (var p in ptrs) Marshal.FreeCoTaskMem(p);
        }
    }

    /// <summary>Sniffa il content-type dai primi byte (magic number). Ritorna null se sconosciuto.</summary>
    public static string? DetectContentType(byte[] head)
    {
        if (head == null || head.Length == 0) return null;
        var ptr = HttpNative.UploadDetectType(head, (ulong)head.Length);
        if (ptr == IntPtr.Zero) return null;
        var s = Marshal.PtrToStringUTF8(ptr) ?? "";
        return s.Length == 0 ? null : s;
    }

    /// <summary>Sanifica un nome file: rimuove separatori di path e risalite, limita lunghezza.</summary>
    public static string SecureFileName(string fileName)
    {
        var ptr = HttpNative.UploadSafeName(fileName ?? "");
        if (ptr == IntPtr.Zero) return "file";
        try { return Marshal.PtrToStringUTF8(ptr) ?? "file"; }
        finally { HttpNative.Free(ptr); }
    }
}
