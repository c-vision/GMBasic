// FILE: tests/GMBASIC.IlBackend.Tests/MediaCBackedTests.cs
// Verifica ImageUtils e VideoUtils sul runtime C condiviso (gmb_image.c / gmb_video.c).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class MediaCBackedTests
{
    [Fact]
    public void ImageUtils_Uses_C_Kernel()
    {
        // 3x2 RGBA con alpha esplicito
        byte[] rgba = [
            255, 0, 0, 128,  0, 255, 0, 200,  0, 0, 255, 255,
            10, 20, 30, 40,  200, 100, 50, 60,  1, 2, 3, 4
        ];
        var png = ImageUtils.EncodePng(rgba, 3, 2);
        Assert.NotEmpty(png);

        var dir = Path.Combine(Path.GetTempPath(), "gmb_media_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var path = Path.Combine(dir, "img.png");
            Assert.True(ImageUtils.TryWritePng(path, rgba, 3, 2, out var err), err);
            Assert.True(ImageUtils.TryReadPng(path, out var w, out var h, out var decoded, out err), err);
            Assert.Equal(3, w);
            Assert.Equal(2, h);
            Assert.Equal(rgba, decoded);

            var resized = ImageUtils.ResizeNearest(rgba, 3, 2, 6, 4);
            Assert.Equal(6 * 4 * 4, resized.Length);
            Assert.Equal(rgba[..4], resized[..4]);
            Assert.Equal(new byte[] { 0, 0, 255, 255 }, resized[((1 * 6 + 5) * 4)..((1 * 6 + 5) * 4 + 4)]);

            Assert.True(ImageUtils.TryCrop(rgba, 3, 2, 1, 0, 2, 2, out var crop, out var cw, out var ch));
            Assert.Equal(2, cw);
            Assert.Equal(2, ch);
            Assert.Equal(new byte[] { 0, 255, 0, 200 }, crop[..4]);
            Assert.False(ImageUtils.TryCrop(rgba, 3, 2, 10, 10, 2, 2, out _, out _, out _));

            var e = ImageUtils.PerceptualEmbed(rgba, 3, 2);
            Assert.Equal(64, e.Length);
            var norm = Math.Sqrt(e.Sum(v => v * v));
            Assert.InRange(norm, 0.999999, 1.000001);

            Assert.False(ImageUtils.TryReadPng(Path.Combine(dir, "missing.png"), out _, out _, out _, out var eMissing));
            Assert.Equal("[AI Image: file not found]", eMissing);
            Assert.False(ImageUtils.TryWritePng(dir, rgba, 3, 2, out var eWrite));
            Assert.Equal($"[AI Image: scrittura fallita: Impossibile scrivere il file: {dir}]", eWrite);
            Assert.False(ImageUtils.HasPngExt("x.jpg"));
            Assert.False(ImageUtils.HasPngExt(null));
            Assert.True(ImageUtils.HasPngExt("x.PNG"));
        }
        finally { try { Directory.Delete(dir, true); } catch { } }
    }

    [Fact]
    public void VideoUtils_Uses_C_Kernel()
    {
        var dir = Path.Combine(Path.GetTempPath(), "gmb_vid_" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var y4m = Path.Combine(dir, "clip.y4m");
            // 2x2 YUV420, 2 frame; header W2 H2 F25:1
            var bytes = new List<byte>();
            void Add(string s) => bytes.AddRange(System.Text.Encoding.ASCII.GetBytes(s));
            Add("YUV4MPEG2 W2 H2 F25:1 C420\n");
            Add("FRAME\n");
            bytes.AddRange([235, 235, 235, 235, 128, 128]); // bianco
            Add("FRAME\n");
            bytes.AddRange([16, 16, 16, 16, 128, 128]);    // nero
            File.WriteAllBytes(y4m, bytes.ToArray());

            Assert.True(VideoUtils.TryReadY4mInfo(y4m, out var w, out var h, out var fps, out var frames, out var err), err);
            Assert.Equal(2, w);
            Assert.Equal(2, h);
            Assert.Equal(25, fps);
            Assert.Equal(2, frames);

            Assert.True(VideoUtils.TryReadY4mFrame(y4m, 0, out w, out h, out var f0, out err), err);
            Assert.Equal(2, w);
            Assert.Equal(2, h);
            Assert.Equal(2 * 2 * 4, f0.Length);
            Assert.Equal(255, f0[3]);
            Assert.True(f0[0] > 200);

            Assert.True(VideoUtils.TryReadY4mFrame(y4m, 1, out _, out _, out var f1, out err), err);
            Assert.True(f1[0] < 40);

            Assert.False(VideoUtils.TryReadY4mFrame(y4m, 9, out _, out _, out _, out var eRange));
            Assert.Contains("indice frame fuori range", eRange);
            Assert.False(VideoUtils.TryReadY4mFrame(y4m, -1, out _, out _, out _, out var eNeg));
            Assert.Contains("indice frame negativo", eNeg);
            Assert.False(VideoUtils.TryReadY4mInfo(Path.Combine(dir, "missing.y4m"), out _, out _, out _, out _, out var eMiss));
            Assert.Equal("[AI Video: file not found]", eMiss);
            Assert.False(VideoUtils.HasY4mExt("clip.mp4"));
            Assert.False(VideoUtils.HasY4mExt(null));
            Assert.True(VideoUtils.HasY4mExt("clip.Y4M"));
        }
        finally { try { Directory.Delete(dir, true); } catch { } }
    }
}
