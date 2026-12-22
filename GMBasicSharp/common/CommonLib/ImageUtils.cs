// FILE: CommonLib.ImageUtils.cs
// Wrapper delle primitive PNG in-memory del runtime C condiviso (`gmb_image.c`):
// decode/encode RGBA, resize/crop nearest-neighbor ed embedding percettivo vivono in C.

using System.Runtime.InteropServices;

namespace CommonLib;

public static class ImageUtils
{
    public const int MaxDim = 16384;
    public const int EmbedGrid = 8;

    public static bool HasPngExt(string? path)
        => StringUtilsNative.EndsWith(path, ".png") != 0;

    /// <summary>Encode RGBA → byte PNG (8-bit RGBA, filtro 0). Usato anche per scrivere file.</summary>
    public static byte[] EncodePng(byte[] rgba, int w, int h)
    {
        var input = rgba ?? [];
        if (MediaNative.ImageEncodePngRgba(input, (nuint)input.Length, w, h,
                out var ptr, out var len) == 0 || ptr == IntPtr.Zero)
            throw new InvalidOperationException(
                MediaNative.ErrorString(MediaNative.ImageError(), "[AI Image: encode PNG fallito]"));
        try
        {
            var result = new byte[checked((int)len)];
            if (result.Length > 0) Marshal.Copy(ptr, result, 0, result.Length);
            return result;
        }
        finally { MediaNative.Free(ptr); }
    }

    public static bool TryWritePng(string path, byte[] rgba, int w, int h, out string error)
    {
        error = "";
        try
        {
            var png = EncodePng(rgba, w, h);
            if (FileSystemUtilsNative.WriteIfChanged(path, png) < 0)
                throw new System.IO.IOException($"Impossibile scrivere il file: {path}");
            return true;
        }
        catch (Exception ex) { error = $"[AI Image: scrittura fallita: {ex.Message}]"; return false; }
    }

    /// <summary>Decodifica PNG 8-bit non interlacciato → RGBA.</summary>
    public static bool TryReadPng(string path, out int w, out int h, out byte[] rgba, out string error)
    {
        w = 0; h = 0; rgba = []; error = "";
        if (MediaNative.ImageReadPngRgba(path, out var ptr, out w, out h) == 0 || ptr == IntPtr.Zero)
        {
            error = MediaNative.ErrorString(MediaNative.ImageError(), "[AI Image: decode PNG fallito]");
            return false;
        }
        try
        {
            var len = checked(w * h * 4);
            rgba = new byte[len];
            if (len > 0) Marshal.Copy(ptr, rgba, 0, len);
            return true;
        }
        finally { MediaNative.Free(ptr); }
    }

    public static byte[] ResizeNearest(byte[] src, int sw, int sh, int dw, int dh)
    {
        var input = src ?? [];
        if (MediaNative.ImageResizeRgba(input, (nuint)input.Length, sw, sh, dw, dh, out var ptr) == 0
            || ptr == IntPtr.Zero)
            return [];
        try
        {
            var len = checked(dw * dh * 4);
            var dst = new byte[len];
            if (len > 0) Marshal.Copy(ptr, dst, 0, len);
            return dst;
        }
        finally { MediaNative.Free(ptr); }
    }

    /// <summary>Ritaglio con clamp; false se il rettangolo è del tutto fuori immagine.</summary>
    public static bool TryCrop(byte[] src, int sw, int sh, int x, int y, int w, int h,
        out byte[] dst, out int cw, out int ch)
    {
        dst = []; cw = 0; ch = 0;
        var input = src ?? [];
        if (MediaNative.ImageCropRgba(input, (nuint)input.Length, sw, sh, x, y, w, h,
                out var ptr, out cw, out ch) == 0 || ptr == IntPtr.Zero)
            return false;
        try
        {
            var len = checked(cw * ch * 4);
            dst = new byte[len];
            if (len > 0) Marshal.Copy(ptr, dst, 0, len);
            return true;
        }
        finally { MediaNative.Free(ptr); }
    }

    public static double[] PerceptualEmbed(byte[] rgba, int w, int h)
    {
        var input = rgba ?? [];
        var e = new double[EmbedGrid * EmbedGrid];
        MediaNative.ImageEmbedRgba(input, (nuint)input.Length, w, h, e);
        return e;
    }
}
