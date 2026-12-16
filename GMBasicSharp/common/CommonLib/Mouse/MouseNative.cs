// FILE: CommonLib.Mouse.MouseNative.cs
// Bridge P/Invoke al kernel mouse del runtime C condiviso (`gmb_mouse_input.c`,
// esportato da `gmb_runtime_core`). Qui solo marshalling dell'ABI piatta.

using System;
using System.Runtime.InteropServices;

namespace CommonLib;

internal static class MouseNative
{
    private const string Lib = "gmb_runtime_core";

    static MouseNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(MouseNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_last_x", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int LastX();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_last_y", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int LastY();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_last_buttons", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int LastButtons();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_last_scroll_delta", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int LastScrollDelta();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_enabled", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int Enabled();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_has_moved", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HasMoved();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_enable", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Enable();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_disable", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Disable();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_process", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Process(byte[] buffer, int count);

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_pump", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Pump();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_show", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Show();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_hide", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Hide();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_set_position", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetPosition(int x, int y);

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_limit", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Limit(int x1, int y1, int x2, int y2);

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_unlimit", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Unlimit();

    [DllImport(Lib, EntryPoint = "gmb_mouse_input_set_cursor", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetCursor(int cursorId);
}
