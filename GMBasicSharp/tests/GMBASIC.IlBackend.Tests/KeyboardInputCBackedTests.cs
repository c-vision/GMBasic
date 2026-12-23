// FILE: tests/GMBASIC.IlBackend.Tests/KeyboardInputCBackedTests.cs
// Verifica la policy di input tastiera iniettato sul runtime C condiviso (gmb_kbd_abi_*):
// split righe/tasti del servizio headless e mappatura carattere→ConsoleKey di SendKeys.
using CommonLib.Clipboard;
using CommonLib.Keyboard;
using Xunit;

namespace Basic.IlBackend.Tests;

public class KeyboardInputCBackedTests
{
    [Fact]
    public void Headless_QueueInputString_Split_Righe_E_Tasti_Sul_C()
    {
        using var kb = new HeadlessKeyboardService();
        kb.QueueInputString("ab\r\ncd\ne\n\rf\r\n\r\nè");

        Assert.Equal("ab", kb.ReadLine(null));
        Assert.Equal("cd", kb.ReadLine(null));
        Assert.Equal("e", kb.ReadLine(null));
        Assert.Equal("f", kb.ReadLine(null));
        Assert.Equal("è", kb.ReadLine(null));
        Assert.Null(kb.ReadLine(null));

        var expected = "abcdefè";
        foreach (var ch in expected)
        {
            var key = kb.TryReadKey();
            Assert.NotNull(key);
            Assert.Equal(ch, key!.Value.KeyChar);
        }
        Assert.Null(kb.TryReadKey());

        kb.QueueInputString("\r\n\r\n");
        Assert.Null(kb.ReadLine(null));
        Assert.Null(kb.TryReadKey());
    }

    [Fact]
    public void Console_SendKeys_Mappa_CR_LF_E_BS_Sul_C()
    {
        using var kb = new KeyboardServiceConsole(new ClipboardService());
        kb.SendKeys("a\r\n\bZè");

        var keys = new List<ConsoleKeyInfo>();
        while (kb.TryReadKey(false) is { } k) keys.Add(k);

        Assert.Equal(6, keys.Count);
        Assert.Equal(('a', (ConsoleKey)0), (keys[0].KeyChar, keys[0].Key));
        Assert.Equal(('\r', ConsoleKey.Enter), (keys[1].KeyChar, keys[1].Key));
        Assert.Equal(('\n', ConsoleKey.Enter), (keys[2].KeyChar, keys[2].Key));
        Assert.Equal(('\b', ConsoleKey.Backspace), (keys[3].KeyChar, keys[3].Key));
        Assert.Equal(('Z', (ConsoleKey)0), (keys[4].KeyChar, keys[4].Key));
        Assert.Equal(('è', (ConsoleKey)0), (keys[5].KeyChar, keys[5].Key));
    }
}
