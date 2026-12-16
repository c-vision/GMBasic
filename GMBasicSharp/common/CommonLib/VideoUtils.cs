// FILE: CommonLib.VideoUtils.cs
// Wrapper delle primitive video Y4M del runtime C condiviso (`gmb_video.c`):
// info e frame RGBA in memoria sono calcolati dal C (§0bis).

using System.Runtime.InteropServices;

namespace CommonLib;

public static class VideoUtils
{
    public static bool HasY4mExt(string? path) =>
        !string.IsNullOrEmpty(path) && path.EndsWith(".y4m", StringComparison.OrdinalIgnoreCase);

    public static bool TryReadY4mInfo(string path, out int w, out int h, out int fps, out int frames, out string error)
    {
        w = 0; h = 0; fps = 0; frames = 0; error = "";
        if (MediaNative.VideoInfoInts(path, out w, out h, out fps, out frames) == 0)
        {
            error = MediaNative.ErrorString(MediaNative.VideoError(), "[AI Video: errore]");
            return false;
        }
        return true;
    }

    public static bool TryReadY4mFrame(string path, int index, out int w, out int h, out byte[] rgba, out string error)
    {
        w = 0; h = 0; rgba = []; error = "";
        if (MediaNative.VideoFrameRgba(path, index, out var ptr, out w, out h) == 0 || ptr == IntPtr.Zero)
        {
            error = MediaNative.ErrorString(MediaNative.VideoError(), "[AI Video: errore]");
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
}
