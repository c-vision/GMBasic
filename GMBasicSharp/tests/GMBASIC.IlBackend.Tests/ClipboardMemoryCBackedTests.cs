// FILE: tests/GMBASIC.IlBackend.Tests/ClipboardMemoryCBackedTests.cs
// Verifica ClipboardService e SystemMemory sul runtime C condiviso.
using CommonLib;
using CommonLib.Clipboard;
using Xunit;

namespace Basic.IlBackend.Tests;

public class ClipboardMemoryCBackedTests
{
    [Fact]
    public void ClipboardService_Uses_C_Kernel()
    {
        var clip = new ClipboardService();
        clip.Clear();
        Assert.Null(clip.GetText());
        clip.SetText("hello clipboard");
        Assert.Equal("hello clipboard", clip.GetText());
        clip.SetText("caffè ✓");
        Assert.Equal("caffè ✓", clip.GetText());
        clip.Clear();
        Assert.Null(clip.GetText());
        clip.SetText(null);
        Assert.Null(clip.GetText());
    }

    [Fact]
    public void SystemMemory_Uses_C_Kernel()
    {
        var total = SystemMemory.TotalBytes();
        var avail = SystemMemory.AvailableReclaimableBytes();
        Assert.True(total > 0);
        Assert.True(avail > 0);
        Assert.True(avail <= total);
    }
}
