// FILE: CommonLib.Collections.NativeCallbacks.cs
// Callback C#→C per i kernel generici: comparatore token (heap/mappe) e euristica A*.
// Delegate statici tenuti in vita da campi statici; il contesto è un GCHandle allo stato
// managed (solo lettura di dizionari token→valore, nessuna BASIC eseguita).

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Collections;

internal interface ITokenCompareState
{
    int CompareTokens(double a, double b);
    Exception? Error { get; set; }
}

internal interface IGraphHeuristicState
{
    double Heuristic(string node, string target);
    Exception? Error { get; set; }
}

internal static class NativeCallbacks
{
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate int TokenCompareDelegate(IntPtr ctx, double a, double b);

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    internal delegate double GraphHeuristicDelegate(IntPtr ctx, IntPtr node, IntPtr target);

    internal static readonly TokenCompareDelegate TokenCompare = OnTokenCompare;
    internal static readonly GraphHeuristicDelegate GraphHeuristic = OnGraphHeuristic;

    internal static IntPtr TokenComparePointer
        => Marshal.GetFunctionPointerForDelegate(TokenCompare);

    internal static IntPtr GraphHeuristicPointer
        => Marshal.GetFunctionPointerForDelegate(GraphHeuristic);

    private static int OnTokenCompare(IntPtr ctx, double a, double b)
    {
        if (ctx == IntPtr.Zero) return 0;
        var state = GCHandle.FromIntPtr(ctx).Target as ITokenCompareState;
        if (state is null) return 0;
        try { return state.CompareTokens(a, b); }
        catch (Exception ex) { state.Error = ex; return 0; }
    }

    private static double OnGraphHeuristic(IntPtr ctx, IntPtr node, IntPtr target)
    {
        if (ctx == IntPtr.Zero) return 0;
        var state = GCHandle.FromIntPtr(ctx).Target as IGraphHeuristicState;
        if (state is null) return 0;
        try
        {
            return state.Heuristic(Marshal.PtrToStringUTF8(node) ?? "",
                                   Marshal.PtrToStringUTF8(target) ?? "");
        }
        catch (Exception ex) { state.Error = ex; return 0; }
    }
}
