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
            throw new NotSupportedException("EventDispatcher: dispatcher C (libgmb_gfx) non disponibile.");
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

    // Additivi (non nel dispatcher C).
    private readonly List<(bool Plural, Action Handler)> _spriteCollisionHandlers = new();
    private readonly List<(int Control, int Ev, Action Action)> _controlHandlers = new();

    private static int Encode(KeyCombination c) => (int)c.Key | ((int)c.Modifiers << 16);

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

    // ── Additivi C# ──
    public void RegisterSpriteCollision(bool plural, Action handler)
    {
        lock (_lock) _spriteCollisionHandlers.Add((plural, handler));
    }

    public void UnregisterSpriteCollision(bool plural)
    {
        lock (_lock) _spriteCollisionHandlers.RemoveAll(h => h.Plural == plural);
    }

    public void RegisterControlEvent(int control, int ev, Action action) { lock (_lock) _controlHandlers.Add((control, ev, action)); }
    public void UnregisterControlEvent(int control, int ev) { lock (_lock) _controlHandlers.RemoveAll(h => h.Control == control && h.Ev == ev); }
    public void DispatchControlEvent(int control, int ev)
    {
        List<Action> actions;
        lock (_lock) actions = _controlHandlers.Where(h => h.Control == control && h.Ev == ev).Select(h => h.Action).ToList();
        foreach (var a in actions) { try { a(); } catch { } }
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
        List<Action> actions;
        lock (_lock)
        {
            actions = _spriteCollisionHandlers.Where(h => h.Plural == plural).Select(h => h.Handler).ToList();
        }
        foreach (var a in actions) { try { a(); } catch { } }
    }
}
