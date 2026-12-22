// FILE: CommonLib.Consoles.Tui.ControlStyleNative.cs
// Bridge P/Invoke a gmb_control_style_* del runtime C condiviso (`gmb_tui_style.c`,
// esportato da `gmb_runtime_core`). Lo struct C e' specchiato per layout; il managed
// ControlStyle resta un wrapper/API pubblica.

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Consoles.Tui;

internal static class ControlStyleNative
{
    private const string Lib = "gmb_runtime_core";

    [StructLayout(LayoutKind.Sequential)]
    internal struct CColor
    {
        public byte r, g, b, is_default;
    }

    // Specchio esatto di gmb_control_style_t (include/gmb_tui_widgets.h).
    [StructLayout(LayoutKind.Sequential)]
    internal struct CStyle
    {
        public byte has_fg, has_bg, has_fg_focus, has_bg_focus,
            has_fg_error, has_bg_error, has_sel_fg, has_sel_bg;
        public CColor fg, bg, fg_focus, bg_focus, fg_error, bg_error, sel_fg, sel_bg;
        public byte fill_char;
        public int role;
        public int role_aa;
        public int is_explicit;
    }

    static ControlStyleNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ControlStyleNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [DllImport(Lib, EntryPoint = "gmb_control_style_init", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Init(ref CStyle s);

    [DllImport(Lib, EntryPoint = "gmb_control_style_default", CallingConvention = CallingConvention.Cdecl)]
    internal static extern CStyle Default();

    [DllImport(Lib, EntryPoint = "gmb_control_style_from_theme", CallingConvention = CallingConvention.Cdecl)]
    internal static extern CStyle FromTheme(ref NativeTheme.CTheme t);

    [DllImport(Lib, EntryPoint = "gmb_control_style_effective", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void Effective(ref CStyle s,
        [MarshalAs(UnmanagedType.I1)] bool focused,
        [MarshalAs(UnmanagedType.I1)] bool error,
        [MarshalAs(UnmanagedType.I1)] bool selected,
        out CColor fg, out CColor bg);

    [DllImport(Lib, EntryPoint = "gmb_control_style_with_colors", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WithColors(ref CStyle s, CColor fg, CColor bg);

    [DllImport(Lib, EntryPoint = "gmb_control_style_with_focus_colors", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WithFocusColors(ref CStyle s, CColor fg, CColor bg);

    [DllImport(Lib, EntryPoint = "gmb_control_style_with_error_colors", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WithErrorColors(ref CStyle s, CColor fg, CColor bg);

    [DllImport(Lib, EntryPoint = "gmb_control_style_with_selected_colors", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WithSelectedColors(ref CStyle s, CColor fg, CColor bg);

    [DllImport(Lib, EntryPoint = "gmb_control_style_with_fill", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void WithFill(ref CStyle s, byte fill);

    [DllImport(Lib, EntryPoint = "gmb_control_style_get_color", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GetColor(ref CStyle s, int field, out CColor c);

    [DllImport(Lib, EntryPoint = "gmb_control_style_set_color", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetColor(ref CStyle s, int field, CColor c, int has);

    [DllImport(Lib, EntryPoint = "gmb_control_style_is_explicit", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int IsExplicit(ref CStyle s);
}
