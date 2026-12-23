// FILE: tests/GMBASIC.IlBackend.Tests/KeyboardLineEditorCBackedTests.cs
// Verifica l'editor di riga C di ReadLineRequest (buffer/cursore/editing).
using System.Reflection;
using System.Text;
using CommonLib.Keyboard;
using Xunit;

namespace Basic.IlBackend.Tests;

public class KeyboardLineEditorCBackedTests
{
    [Fact]
    public void LineEditor_Buffer_Cursore_Editing_Sul_C()
    {
        var req = new ReadLineRequest(null!, new StringBuilder("caffè"), ">", new TaskCompletionSource<string?>());
        var prop = typeof(ReadLineRequest).GetProperty("Editor",
            BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public)!;
        var ed = prop.GetValue(req)!;
        var t = ed.GetType();
        string Text() => (string)t.GetProperty("Text", BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public)!.GetValue(ed)!;
        int Cursor() => (int)t.GetProperty("Cursor", BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public)!.GetValue(ed)!;
        int Apply(ConsoleKey k) => (int)t.GetMethod("ApplyKey", BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public)!.Invoke(ed, [k])!;
        void Insert(char c) => t.GetMethod("InsertChar", BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public)!.Invoke(ed, [c]);

        Assert.Equal("caffè", Text());
        Assert.Equal(5, Cursor());

        Assert.Equal(2, Apply(ConsoleKey.LeftArrow));
        Assert.Equal(4, Cursor());
        Insert('X');
        Assert.Equal("caffXè", Text());
        Assert.Equal(5, Cursor());

        Assert.Equal(1, Apply(ConsoleKey.Backspace));
        Assert.Equal("caffè", Text());
        Assert.Equal(4, Cursor());

        Assert.Equal(1, Apply(ConsoleKey.Delete));
        Assert.Equal("caff", Text());
        Assert.Equal(4, Cursor());

        Assert.Equal(2, Apply(ConsoleKey.Home));
        Assert.Equal(0, Cursor());
        Assert.Equal(1, Apply(ConsoleKey.Delete));
        Assert.Equal("aff", Text());
        Assert.Equal(2, Apply(ConsoleKey.RightArrow));
        Assert.Equal(1, Cursor());
        Assert.Equal(2, Apply(ConsoleKey.End));
        Assert.Equal(3, Cursor());
        Assert.Equal(0, Apply(ConsoleKey.LeftArrow) == 2 ? 0 : 1);
        Assert.Equal(0, Apply((ConsoleKey)12345));

        Assert.Equal(2, Apply(ConsoleKey.Home));
        Assert.Equal(1, Apply(ConsoleKey.Backspace) == 0 ? 1 : 0);
        Assert.Equal("aff", Text());
        ((IDisposable)ed).Dispose();
    }

    [Fact]
    public void LineEditor_HandleKey_Sul_C()
    {
        var type = typeof(ReadLineRequest).Assembly.GetType("CommonLib.Keyboard.LineEditor")!;
        var ed = Activator.CreateInstance(type,
            BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public,
            null, new object?[] { "abc" }, null)!;
        var handle = type.GetMethod("HandleKey",
            BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public)!;
        int Handle(ConsoleKey k, char c) => (int)handle.Invoke(ed, [k, c])!;
        const int None = 0, Text = 1, Enter = 2, Edit = 3, Move = 4;
        Assert.Equal(Enter, Handle(ConsoleKey.Enter, '\r'));
        Assert.Equal(Text, Handle((ConsoleKey)12345, 'Z'));
        Assert.Equal(None, Handle((ConsoleKey)12345, '\0'));
        Assert.Equal(None, Handle((ConsoleKey)12345, '\t'));
        Assert.Equal(None, Handle((ConsoleKey)12345, (char)0x7F));
        Assert.Equal(Move, Handle(ConsoleKey.Home, '\0'));
        Assert.Equal(Move, Handle(ConsoleKey.RightArrow, '\0'));
        Assert.Equal(Move, Handle(ConsoleKey.RightArrow, '\0'));
        Assert.Equal(Move, Handle(ConsoleKey.RightArrow, '\0'));
        Assert.Equal(None, Handle(ConsoleKey.RightArrow, '\0'));
        Assert.Equal(Edit, Handle(ConsoleKey.Backspace, '\b'));
        Assert.Equal(Edit, Handle(ConsoleKey.Backspace, '\b'));
        Assert.Equal(Edit, Handle(ConsoleKey.Backspace, '\b'));
        Assert.Equal(None, Handle(ConsoleKey.Backspace, '\b'));
        ((IDisposable)ed).Dispose();
    }
}
