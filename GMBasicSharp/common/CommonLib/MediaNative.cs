// FILE: CommonLib.MediaNative.cs
// Bridge P/Invoke alle primitive immagine/video in-memory del runtime C condiviso
// (`gmb_image.c` / `gmb_video.c`, esportate da `gmb_runtime_core`).

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class MediaNative
{
    private const string Lib = "gmb_runtime_core";

    static MediaNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(MediaNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }



    [DllImport(Lib, EntryPoint = "gmb_media_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Free(IntPtr p);

    [DllImport(Lib, EntryPoint = "gmb_image_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_image_error_text(int kind);

    [DllImport(Lib, EntryPoint = "gmb_image_write_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_image_write_error_text([MarshalAs(UnmanagedType.LPUTF8Str)] string? message);

    [DllImport(Lib, EntryPoint = "gmb_video_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_video_error_text();

    internal static string ImageErrorText(int kind)
    {
        var p = p_image_error_text(kind);
        return p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
    }

    internal static string ImageWriteError(string? message)
    {
        var p = p_image_write_error_text(message);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static string VideoErrorText()
    {
        var p = p_video_error_text();
        return p == IntPtr.Zero ? string.Empty : Marshal.PtrToStringUTF8(p) ?? string.Empty;
    }

    [DllImport(Lib, EntryPoint = "gmb_image_read_png_rgba", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ImageReadPngRgba([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        out IntPtr rgba, out int w, out int h);

    [DllImport(Lib, EntryPoint = "gmb_image_encode_png_rgba", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ImageEncodePngRgba(byte[] rgba, nuint rgbaLen, int w, int h,
        out IntPtr data, out nuint dataLen);

    [DllImport(Lib, EntryPoint = "gmb_image_resize_rgba", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ImageResizeRgba(byte[] src, nuint srcLen,
        int sw, int sh, int dw, int dh, out IntPtr dst);

    [DllImport(Lib, EntryPoint = "gmb_image_crop_rgba", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ImageCropRgba(byte[] src, nuint srcLen,
        int sw, int sh, int x, int y, int w, int h,
        out IntPtr dst, out int cw, out int ch);

    [DllImport(Lib, EntryPoint = "gmb_image_embed_rgba", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int ImageEmbedRgba(byte[] rgba, nuint rgbaLen, int w, int h,
        [Out] double[] out64);

    [DllImport(Lib, EntryPoint = "gmb_video_info_ints", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int VideoInfoInts([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        out int w, out int h, out int fps, out int frames);

    [DllImport(Lib, EntryPoint = "gmb_video_frame_rgba", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int VideoFrameRgba([MarshalAs(UnmanagedType.LPUTF8Str)] string? path,
        int index, out IntPtr rgba, out int w, out int h);

}
