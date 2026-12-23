// FILE: tests/GMBASIC.IlBackend.Tests/MouseInputCBackedTests.cs
// Verifica MouseInput sul kernel C condiviso (gmb_runtime_core → gmb_mouse_input.c):
// parser SGR, coda, pump, limiti e posizione.
using System.Reflection;
using System.Text;
using Xunit;

namespace Basic.IlBackend.Tests;

public class MouseInputCBackedTests
{
    private static void Feed(string seq)
    {
        var data = Encoding.ASCII.GetBytes(seq);
        var process = typeof(CommonLib.MouseInput).GetMethod("ProcessInput",
            BindingFlags.NonPublic | BindingFlags.Static)!;
        process.Invoke(null, new object[] { data, data.Length });
    }

    [Fact]
    public void MouseInput_SetEnabled_Transizione_Sul_C()
    {
        var t = typeof(CommonLib.MouseInput).Assembly.GetType("CommonLib.MouseNative")!;
        var m = t.GetMethod("SetEnabled", BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public)!;
        int Set(int on) => (int)m.Invoke(null, new object[] { on })!;

        Set(0);
        Assert.Equal(0, Set(0));   // già disabilitato
        Assert.Equal(1, Set(1));   // transizione spento → acceso
        Assert.Equal(0, Set(1));   // già acceso
        Assert.Equal(1, Set(0));   // transizione acceso → spento
        Assert.Equal(0, Set(0));   // già spento
        Assert.False(CommonLib.MouseInput.Enabled);
    }

    [Fact]
    public void MouseInput_Uses_C_Kernel()
    {
        CommonLib.MouseInput.Limit(15, 15, 5, 5);
        CommonLib.MouseInput.SetPosition(100, 100);
        Assert.Equal(15, CommonLib.MouseInput.LastX);
        Assert.Equal(15, CommonLib.MouseInput.LastY);

        CommonLib.MouseInput.Unlimit();
        CommonLib.MouseInput.SetPosition(3, 4);
        Assert.Equal(3, CommonLib.MouseInput.LastX);
        Assert.Equal(4, CommonLib.MouseInput.LastY);

        CommonLib.MouseInput.Limit(5, 5, 15, 15);
        CommonLib.MouseInput.SetPosition(1, 30);
        Assert.Equal(5, CommonLib.MouseInput.LastX);
        Assert.Equal(15, CommonLib.MouseInput.LastY);
        CommonLib.MouseInput.Unlimit();

        Feed("\x1b[<1;10;20M");
        CommonLib.MouseInput.PumpEvents();
        Assert.True(CommonLib.MouseInput.HasMoved);
        Assert.Equal(10, CommonLib.MouseInput.LastX);
        Assert.Equal(20, CommonLib.MouseInput.LastY);
        Assert.Equal(1, CommonLib.MouseInput.LastButtons);

        // release: il vecchio PumpEvents non azzera LastButtons (buttons=0 e scroll=0).
        Feed("\x1b[<1;10;20m");
        CommonLib.MouseInput.PumpEvents();
        Assert.Equal(1, CommonLib.MouseInput.LastButtons);

        Feed("\x1b[<65;11;21M");
        CommonLib.MouseInput.PumpEvents();
        Assert.Equal(11, CommonLib.MouseInput.LastX);
        Assert.Equal(21, CommonLib.MouseInput.LastY);
        Assert.Equal(-1, CommonLib.MouseInput.LastScrollDelta);
        Assert.Equal(0, CommonLib.MouseInput.LastButtons);
    }
}
