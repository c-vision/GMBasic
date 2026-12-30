// FILE: CommonLib.App.EventDispatcher.cs (C-backed — dispatcher unico nel runtime C)
// Lo stato di registrazione key/window/mouse e il dispatch vivono nel runtime C
// (gmb_event_dispatcher_t, libgmb_gfx): il C# registra le sue action come HOOK
// opzionali null-safe (fn pointer + GCHandle come ctx) e il C fa il dispatch.
// Le parti non presenti nel dispatcher C (sprite collision, eventi controllo)
// restano gestite in C# (additive).
using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;
using CommonLib.Keyboard;
using CommonLib.Consoles.Tui;

namespace CommonLib.App;

/// <summary>
/// Dispatcher eventi unificato (ON KEY / ON MOUSE / ON WINDOW / CTRL+C).
/// Store key/window/mouse e dispatch nel C (<c>gmb_event_dispatcher_t</c>); il C# registra
/// i suoi callback e il C li invoca (hook opzionali, null-safe). Additivi in C#: collisioni
/// sprite e eventi controllo.
/// </summary>
public sealed class EventDispatcher
{
    public static EventDispatcher Instance { get; } = new();

    /* HANDLE PIGRO: `gmb_event_dispatcher_new()` è una P/Invoke su libgmb_gfx e il tipo viene
     * toccato all'avvio: creandolo nel ctor statico si caricava `libgmb_gfx` (+SDL, ~8 MB) anche
     * per un programma che stampa una riga. Ora nasce alla PRIMA operazione di evento. */
    private static IntPtr _d;
    private static bool _dInit;

    private static IntPtr D()
    {
        if (!_dInit)
        {
            _dInit = true;
            try { _d = EventDispatcherNative.New(); }
            catch { _d = IntPtr.Zero; }
        }
        if (_d == IntPtr.Zero)
            throw new NotSupportedException(TuiPrimitivesNative.ErrorText(4));
        return _d;
    }

    // ── Trampolini (una volta sola): il C li invoca col ctx (GCHandle dell'action) ──
    private delegate void CtxCb(IntPtr ctx);
    private delegate void CtxXYCb(IntPtr ctx, int x, int y);

    private static readonly CtxCb _keyTramp = KeyTramp;
    private static readonly CtxCb _winTramp = WinTramp;
    private static readonly CtxXYCb _mouseTramp = MouseTramp;
    private static readonly IntPtr _keyTrampPtr = Marshal.GetFunctionPointerForDelegate(_keyTramp);
    private static readonly IntPtr _winTrampPtr = Marshal.GetFunctionPointerForDelegate(_winTramp);
    private static readonly IntPtr _mouseTrampPtr = Marshal.GetFunctionPointerForDelegate(_mouseTramp);

    private static void KeyTramp(IntPtr ctx) { try { ((Action)GCHandle.FromIntPtr(ctx).Target!)(); } catch { } }
    private static void WinTramp(IntPtr ctx) { try { ((Action)GCHandle.FromIntPtr(ctx).Target!)(); } catch { } }
    private static void MouseTramp(IntPtr ctx, int x, int y) { try { ((Action<int, int>)GCHandle.FromIntPtr(ctx).Target!)(x, y); } catch { } }

    private readonly object _lock = new();
    private readonly List<(int Combo, GCHandle H)> _keyHandles = new();
    private readonly List<(int Kind, int Handle, GCHandle H)> _winHandles = new();
    private readonly List<(int Kind, GCHandle H)> _mouseHandles = new();

    // Additivi (registri C in gmb_tui_app.c): qui solo gli handle GCHandle da liberare.
    private readonly List<(bool Plural, GCHandle H)> _spriteHandles = new();
    private readonly List<(int Control, int Ev, GCHandle H)> _controlHandles = new();

    private static int Encode(KeyCombination c) => EventDispatcherNative.EncodeKey((int)c.Key, (int)c.Modifiers);

    // ── Registrazione ──
    public void RegisterKey(KeyCombination combo, Action action)
    {
        if (action is null) return;
        int comboInt = Encode(combo);
        lock (_lock)
        {
            var h = GCHandle.Alloc(action);
            _keyHandles.Add((comboInt, h));
            EventDispatcherNative.RegisterKey(D(), comboInt, _keyTrampPtr, GCHandle.ToIntPtr(h));
        }
    }

    public void UnregisterKey(KeyCombination combo)
    {
        int comboInt = Encode(combo);
        lock (_lock)
        {
            for (int i = _keyHandles.Count - 1; i >= 0; i--)
                if (_keyHandles[i].Combo == comboInt) { _keyHandles[i].H.Free(); _keyHandles.RemoveAt(i); }
            EventDispatcherNative.UnregisterKey(D(), comboInt);
        }
    }

    /// <summary>True se ON KEY (o equivalente) ha un handler per questa combinazione.</summary>
    public bool HasKeyHandler(KeyCombination combo)
    {
        lock (_lock)
            return EventDispatcherNative.HasKey(D(), Encode(combo)) != 0;
    }

    public void RegisterWindow(int kind, Action action) => RegisterWindow(kind, -1, action);

    /// <summary>ON WINDOW &lt;ev&gt; OF &lt;handle&gt;: la registrazione vale solo per quella
    /// finestra. handle = -1 → qualunque finestra (forma senza OF).</summary>
    public void RegisterWindow(int kind, int handle, Action action)
    {
        if (action is null) return;
        lock (_lock)
        {
            for (int i = _winHandles.Count - 1; i >= 0; i--)
                if (_winHandles[i].Kind == kind && _winHandles[i].Handle == handle)
                { _winHandles[i].H.Free(); _winHandles.RemoveAt(i); }
            var h = GCHandle.Alloc(action);
            _winHandles.Add((kind, handle, h));
            EventDispatcherNative.RegisterWindowH(D(), kind, handle, _winTrampPtr, GCHandle.ToIntPtr(h));
        }
    }

    public void UnregisterWindow(int kind) => UnregisterWindow(kind, -1);

    public void UnregisterWindow(int kind, int handle)
    {
        lock (_lock)
        {
            for (int i = _winHandles.Count - 1; i >= 0; i--)
                if (_winHandles[i].Kind == kind && _winHandles[i].Handle == handle)
                { _winHandles[i].H.Free(); _winHandles.RemoveAt(i); }
            EventDispatcherNative.UnregisterWindowH(D(), kind, handle);
        }
    }

    public void RegisterMouse(int kind, Action<int, int> action)
    {
        if (action is null) return;
        lock (_lock)
        {
            var h = GCHandle.Alloc(action);
            _mouseHandles.Add((kind, h));
            EventDispatcherNative.RegisterMouse(D(), kind, _mouseTrampPtr, GCHandle.ToIntPtr(h));
        }
    }

    public void UnregisterMouse(int kind)
    {
        lock (_lock)
        {
            for (int i = _mouseHandles.Count - 1; i >= 0; i--)
                if (_mouseHandles[i].Kind == kind) { _mouseHandles[i].H.Free(); _mouseHandles.RemoveAt(i); }
            EventDispatcherNative.UnregisterMouse(D(), kind);
        }
    }

    // ── Additivi (dispatch nel C) ──
    public void RegisterSpriteCollision(bool plural, Action handler)
    {
        if (handler is null) return;
        lock (_lock)
        {
            var h = GCHandle.Alloc(handler);
            _spriteHandles.Add((plural, h));
            EventDispatcherNative.AddSpriteRegister(plural ? 1 : 0, _keyTrampPtr, GCHandle.ToIntPtr(h));
        }
    }

    public void UnregisterSpriteCollision(bool plural)
    {
        lock (_lock)
        {
            for (int i = _spriteHandles.Count - 1; i >= 0; i--)
                if (_spriteHandles[i].Plural == plural)
                { _spriteHandles[i].H.Free(); _spriteHandles.RemoveAt(i); }
            EventDispatcherNative.AddSpriteUnregister(plural ? 1 : 0);
        }
    }

    public void RegisterControlEvent(int control, int ev, Action action)
    {
        if (action is null) return;
        lock (_lock)
        {
            var h = GCHandle.Alloc(action);
            _controlHandles.Add((control, ev, h));
            EventDispatcherNative.AddControlRegister(control, ev, _keyTrampPtr, GCHandle.ToIntPtr(h));
        }
    }

    public void UnregisterControlEvent(int control, int ev)
    {
        lock (_lock)
        {
            for (int i = _controlHandles.Count - 1; i >= 0; i--)
                if (_controlHandles[i].Control == control && _controlHandles[i].Ev == ev)
                { _controlHandles[i].H.Free(); _controlHandles.RemoveAt(i); }
            EventDispatcherNative.AddControlUnregister(control, ev);
        }
    }

    public void DispatchControlEvent(int control, int ev)
    {
        lock (_lock) EventDispatcherNative.AddControlDispatch(control, ev);
    }

    // ── Dispatch ──
    /// <summary>Inoltra un evento tastiera. Ritorna true se l'evento è stato consumato.</summary>
    public bool DispatchKey(KeyCombination combo)
    {
        lock (_lock)
            return EventDispatcherNative.DispatchKey(D(), Encode(combo)) != 0;
    }

    public void DispatchWindow(int kind) => DispatchWindow(kind, -1);

    /// <summary>Inoltra un evento finestra con l'HANDLE della finestra che l'ha prodotto
    /// (le registrazioni senza OF, handle -1, valgono per tutte).</summary>
    public void DispatchWindow(int kind, int handle)
    {
        lock (_lock)
            EventDispatcherNative.DispatchWindowH(D(), kind, handle);
    }

    public void DispatchMouse(int kind, int x, int y)
    {
        lock (_lock)
            EventDispatcherNative.DispatchMouse(D(), kind, x, y);
    }

    /// <summary>Inoltra una collisione sprite. plural=true → handler "COLLISIONS"
    /// (invocato ad ogni tick con l'array aggiornato); false → handler singolo.</summary>
    public void DispatchSpriteCollision(bool plural)
    {
        lock (_lock) EventDispatcherNative.AddSpriteDispatch(plural ? 1 : 0);
    }
}
