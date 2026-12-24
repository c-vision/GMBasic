// FILE: CommonLib.App.EventDispatcherNative.cs
// Bridge P/Invoke al dispatcher eventi del runtime C condiviso (`gmb_event_dispatcher_*`
// in `gmb_tui_app.c`, lib `gmb_gfx`).
using System;
using System.Runtime.InteropServices;

namespace CommonLib.App;

internal static class EventDispatcherNative
{
    private const string Lib = "gmb_gfx";

    static EventDispatcherNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(EventDispatcherNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr New();
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_encode_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int EncodeKey(int key, int modifiers);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_register_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void RegisterKey(IntPtr d, int combo, IntPtr fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_register_window_h", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void RegisterWindowH(IntPtr d, int kind, int handle, IntPtr fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_register_mouse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void RegisterMouse(IntPtr d, int kind, IntPtr fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_dispatch_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int DispatchKey(IntPtr d, int combo);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_dispatch_window_h", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void DispatchWindowH(IntPtr d, int kind, int handle);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_dispatch_mouse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void DispatchMouse(IntPtr d, int kind, int x, int y);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_has_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HasKey(IntPtr d, int combo);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_unregister_key", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void UnregisterKey(IntPtr d, int combo);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_unregister_window_h", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void UnregisterWindowH(IntPtr d, int kind, int handle);
    [DllImport(Lib, EntryPoint = "gmb_event_dispatcher_unregister_mouse", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void UnregisterMouse(IntPtr d, int kind);

    [DllImport(Lib, EntryPoint = "gmb_event_add_control_register", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void AddControlRegister(int control, int ev, IntPtr fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_event_add_control_unregister", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void AddControlUnregister(int control, int ev);
    [DllImport(Lib, EntryPoint = "gmb_event_add_control_dispatch", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void AddControlDispatch(int control, int ev);
    [DllImport(Lib, EntryPoint = "gmb_event_add_sprite_register", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void AddSpriteRegister(int plural, IntPtr fn, IntPtr ctx);
    [DllImport(Lib, EntryPoint = "gmb_event_add_sprite_unregister", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void AddSpriteUnregister(int plural);
    [DllImport(Lib, EntryPoint = "gmb_event_add_sprite_dispatch", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void AddSpriteDispatch(int plural);
}
