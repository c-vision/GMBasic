// FILE: tests/GMBASIC.IlBackend.Tests/EventDispatcherCBackedTests.cs
// Verifica dispatcher eventi su runtime C (gmb_event_dispatcher_* in libgmb_gfx).
using CommonLib.App;
using CommonLib.Keyboard;
using Xunit;

namespace Basic.IlBackend.Tests;

public class EventDispatcherCBackedTests
{
    [Fact]
    public void Key_Window_Mouse_Dispatch_Sul_C()
    {
        var ed = EventDispatcher.Instance;
        var combo = new KeyCombination(ConsoleKey.F24, ConsoleModifiers.Control | ConsoleModifiers.Shift);
        ed.UnregisterKey(combo);
        int keyHits = 0;
        ed.RegisterKey(combo, () => keyHits++);
        Assert.True(ed.HasKeyHandler(combo));
        Assert.False(ed.HasKeyHandler(new KeyCombination(ConsoleKey.F24, ConsoleModifiers.Control)));
        Assert.True(ed.DispatchKey(combo));
        Assert.Equal(1, keyHits);
        ed.UnregisterKey(combo);
        Assert.False(ed.HasKeyHandler(combo));
        Assert.False(ed.DispatchKey(combo));

        const int winKind = 424242;
        ed.UnregisterWindow(winKind, 77);
        int winHits = 0;
        ed.RegisterWindow(winKind, 77, () => winHits++);
        ed.DispatchWindow(winKind, 77);
        Assert.Equal(1, winHits);
        ed.DispatchWindow(winKind, 78);
        Assert.Equal(1, winHits);
        ed.UnregisterWindow(winKind, 77);
        ed.DispatchWindow(winKind, 77);
        Assert.Equal(1, winHits);

        const int mouseKind = 434343;
        ed.UnregisterMouse(mouseKind);
        int mx = 0, my = 0, mouseHits = 0;
        ed.RegisterMouse(mouseKind, (x, y) => { mouseHits++; mx = x; my = y; });
        ed.DispatchMouse(mouseKind, 12, 34);
        Assert.Equal(1, mouseHits);
        Assert.Equal(12, mx);
        Assert.Equal(34, my);
        ed.UnregisterMouse(mouseKind);
        ed.DispatchMouse(mouseKind, 1, 2);
        Assert.Equal(1, mouseHits);

        int spriteHits = 0;
        Action sprite = () => spriteHits++;
        ed.UnregisterSpriteCollision(true);
        ed.RegisterSpriteCollision(true, sprite);
        ed.DispatchSpriteCollision(true);
        Assert.Equal(1, spriteHits);
        ed.DispatchSpriteCollision(false);
        Assert.Equal(1, spriteHits);
        ed.UnregisterSpriteCollision(true);
        ed.DispatchSpriteCollision(true);
        Assert.Equal(1, spriteHits);

        int ctlHits = 0;
        Action ctl = () => ctlHits++;
        const int ctlId = 777, ctlEv = 888;
        ed.UnregisterControlEvent(ctlId, ctlEv);
        ed.RegisterControlEvent(ctlId, ctlEv, ctl);
        ed.DispatchControlEvent(ctlId, ctlEv);
        Assert.Equal(1, ctlHits);
        ed.DispatchControlEvent(ctlId, ctlEv + 1);
        Assert.Equal(1, ctlHits);
        ed.UnregisterControlEvent(ctlId, ctlEv);
        ed.DispatchControlEvent(ctlId, ctlEv);
        Assert.Equal(1, ctlHits);
    }
}
