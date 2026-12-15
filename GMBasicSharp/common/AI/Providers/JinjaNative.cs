// FILE: Basic.Providers.JinjaNative
// Ponte C# → C del motore Jinja del runtime condiviso (LLMJinja in libgmb_bsp).
// Sostituisce il vecchio motore Jinja C# (common/Jinja, deprecato): il template e i
// messaggi del chat transcript vengono renderizzati dal motore C, l'unica sorgente
// della semantica Jinja2 usata da VM/C e C99Native.
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

namespace Basic.Providers;

internal sealed class JinjaRenderException : Exception
{
    public JinjaRenderException(string msg) : base(msg) { }
}

internal static class JinjaNative
{
    private const string Lib = "gmb_bsp";

    [DllImport(Lib, EntryPoint = "gmb_chat_template_render_messages", CallingConvention = CallingConvention.Cdecl, CharSet = CharSet.Ansi)]
    private static extern IntPtr RenderMessages(
        [MarshalAs(UnmanagedType.LPStr)] string tpl,
        [MarshalAs(UnmanagedType.LPArray, ArraySubType = UnmanagedType.LPStr)] string[] roles,
        [MarshalAs(UnmanagedType.LPArray, ArraySubType = UnmanagedType.LPStr)] string[] contents,
        int n, int addGenerationPrompt,
        [MarshalAs(UnmanagedType.LPStr)] string? bos,
        [MarshalAs(UnmanagedType.LPStr)] string? eos,
        [Out] byte[] err, int errcap);

    [DllImport(Lib, EntryPoint = "gmb_chat_template_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);

    // LLMJinja usa un errore statico di processo (g_err): serializza le chiamate dal mondo
    // gestito (i template sono corti; il costo è trascurabile).
    private static readonly object Gate = new();

    static JinjaNative() => AiNativeResolver.EnsureRegistered(typeof(JinjaNative).Assembly);

    /// <summary>Renderizza un chat template con `messages=[{role,content},...]`,
    /// `add_generation_prompt`, `bos_token`, `eos_token` tramite il motore Jinja C.
    /// Lancia <see cref="JinjaRenderException"/> su template non supportato o errore di eval.</summary>
    internal static string Render(string template, IReadOnlyList<(string Role, string Content)> messages,
        bool addGenerationPrompt, string? bos, string? eos)
    {
        var n = messages.Count;
        var roles = new string[n];
        var contents = new string[n];
        for (var i = 0; i < n; i++)
        {
            roles[i] = messages[i].Role ?? "";
            contents[i] = messages[i].Content ?? "";
        }
        var err = new byte[512];
        lock (Gate)
        {
            var p = RenderMessages(template ?? "", roles, contents, n, addGenerationPrompt ? 1 : 0,
                bos, eos, err, err.Length);
            if (p == IntPtr.Zero)
            {
                var len = Array.IndexOf(err, (byte)0);
                if (len < 0) len = err.Length;
                throw new JinjaRenderException(Encoding.UTF8.GetString(err, 0, len));
            }
            try { return Marshal.PtrToStringUTF8(p) ?? ""; }
            finally { Free(p); }
        }
    }
}
