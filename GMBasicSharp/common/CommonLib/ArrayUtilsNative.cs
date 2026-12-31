// FILE: CommonLib.ArrayUtilsNative.cs
// Bridge P/Invoke + callback adapter per gli algoritmi ArrayUtils in `gmb_arrayutils_abi.c`.
// Gli algoritmi (Fisher-Yates, reverse, binary search, join, chunk, flatten DFS, pad, zip)
// vivono in C; qui solo l'accesso all'Array .NET via callback statici.
using System;
using System.Collections.Generic;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;
using System.Text;

namespace CommonLib;

internal static class ArrayUtilsNative
{
    private const string Lib = "gmb_runtime_core";

    static ArrayUtilsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(ArrayUtilsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da CommonLib */ }
    }

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void SwapCb(IntPtr ctx, int i, int j);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int CmpCb(IntPtr ctx, int index);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int StrLenCb(IntPtr ctx, int index);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int StrWriteCb(IntPtr ctx, int index, IntPtr buf, int cap);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void ChunkCb(IntPtr ctx, int chunkIndex, int offset, int size);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int IsArrayCb(IntPtr ctx, int node);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int ChildCountCb(IntPtr ctx, int node);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int ChildAtCb(IntPtr ctx, int node, int index);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void LeafCb(IntPtr ctx, int node);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void PadCb(IntPtr ctx, int dstIndex, int srcIndex);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int ArrLenCb(IntPtr ctx, int arrayIndex);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void ZipBeginAllCb(IntPtr ctx, int minLen, int nArrays);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void ZipRowCb(IntPtr ctx, int row);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate void ZipCellCb(IntPtr ctx, int row, int col);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)] private delegate int ComparePairCb(IntPtr ctx, int a, int b);

    [DllImport(Lib, EntryPoint = "gmb_arr_shuffle", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ShuffleNative(IntPtr ctx, int n, SwapCb swap);
    [DllImport(Lib, EntryPoint = "gmb_arr_reverse", CallingConvention = CallingConvention.Cdecl)]
    private static extern void ReverseNative(IntPtr ctx, int n, SwapCb swap);
    [DllImport(Lib, EntryPoint = "gmb_arr_binary_search", CallingConvention = CallingConvention.Cdecl)]
    private static extern int BinarySearchNative(IntPtr ctx, int n, CmpCb cmp);
    [DllImport(Lib, EntryPoint = "gmb_arr_join", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr JoinNative(IntPtr ctx, int n, StrLenCb len, StrWriteCb write,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sep);
    [DllImport(Lib, EntryPoint = "gmb_arr_chunk", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ChunkNative(IntPtr ctx, int n, int chunkSize, ChunkCb emit);
    [DllImport(Lib, EntryPoint = "gmb_arr_flatten", CallingConvention = CallingConvention.Cdecl)]
    private static extern int FlattenNative(IntPtr ctx, int root, IsArrayCb isArray,
        ChildCountCb childCount, ChildAtCb childAt, LeafCb leaf);
    [DllImport(Lib, EntryPoint = "gmb_arr_pad", CallingConvention = CallingConvention.Cdecl)]
    private static extern int PadNative(IntPtr ctx, int oldLen, int newLen, PadCb set);
    [DllImport(Lib, EntryPoint = "gmb_arr_check_pad_len", CallingConvention = CallingConvention.Cdecl)]
    private static extern int CheckPadLenNative(int newLen);
    [DllImport(Lib, EntryPoint = "gmb_arr_zip", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ZipNative(IntPtr ctx, int nArrays, ArrLenCb arrayLen,
        ZipBeginAllCb beginAll, ZipRowCb beginRow, ZipCellCb setCell, ZipRowCb endRow);
    [DllImport(Lib, EntryPoint = "gmb_arr_minmax_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int MinMaxIndexNative(IntPtr ctx, int n, int wantMax, ComparePairCb cmp);
    [DllImport(Lib, EntryPoint = "gmb_arr_clamp_index", CallingConvention = CallingConvention.Cdecl)]
    private static extern int ClampIndexNative(IntPtr ctx, ComparePairCb cmp);
    [DllImport(Lib, EntryPoint = "gmb_arr_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void Free(IntPtr p);
    [DllImport(Lib, EntryPoint = "gmb_arr_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind);
    [DllImport(Lib, EntryPoint = "gmb_arr_error_free", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_error_free(IntPtr p);

    internal static string ErrorText(int kind)
    {
        var p = p_error_text(kind);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_error_free(p); }
    }

    private sealed class SwapState { public Array Array = null!; }
    private sealed class CmpState { public Array Array = null!; public object? Value; }
    private sealed class JoinState { public byte[][] Items = null!; }
    private sealed class ChunkState { public Array Source = null!; public Type ElementType = null!; public List<Array> Chunks = new(); }
    private sealed class FlattenState { public List<object?> Nodes = new(); public List<object?> Leaves = new(); }
    private sealed class PadState { public Array Source = null!; public object? PadValue; public Array Result = null!; }
    private sealed class ZipState
    {
        public Array[] Arrays = null!;
        public object?[]? Result;
        public object?[]? Tuple;
        public int NArrays;
    }
    private sealed class ComparePairState
    {
        public IComparable[] Items = null!;
        public ExceptionDispatchInfo? Error;
    }

    private static void SwapImpl(IntPtr ctx, int i, int j)
    {
        var st = (SwapState)GCHandle.FromIntPtr(ctx).Target!;
        var a = st.Array;
        var tmp = a.GetValue(i);
        a.SetValue(a.GetValue(j), i);
        a.SetValue(tmp, j);
    }

    private static int CmpImpl(IntPtr ctx, int index)
    {
        var st = (CmpState)GCHandle.FromIntPtr(ctx).Target!;
        return Comparer<object>.Default.Compare(st.Array.GetValue(index), st.Value);
    }

    private static int StrLenImpl(IntPtr ctx, int index)
        => ((JoinState)GCHandle.FromIntPtr(ctx).Target!).Items[index].Length;

    private static int StrWriteImpl(IntPtr ctx, int index, IntPtr buf, int cap)
    {
        var b = ((JoinState)GCHandle.FromIntPtr(ctx).Target!).Items[index];
        var n = Math.Min(b.Length, cap);
        if (n > 0) Marshal.Copy(b, 0, buf, n);
        return n;
    }

    private static void ChunkImpl(IntPtr ctx, int chunkIndex, int offset, int size)
    {
        var st = (ChunkState)GCHandle.FromIntPtr(ctx).Target!;
        var chunk = Array.CreateInstance(st.ElementType, size);
        Array.Copy(st.Source, offset, chunk, 0, size);
        st.Chunks.Add(chunk);
    }

    private static int IsArrayImpl(IntPtr ctx, int node) => ((FlattenState)GCHandle.FromIntPtr(ctx).Target!).Nodes[node] is Array ? 1 : 0;
    private static int ChildCountImpl(IntPtr ctx, int node) => ((Array)((FlattenState)GCHandle.FromIntPtr(ctx).Target!).Nodes[node]!).Length;
    private static int ChildAtImpl(IntPtr ctx, int node, int index)
    {
        var st = (FlattenState)GCHandle.FromIntPtr(ctx).Target!;
        var child = ((Array)st.Nodes[node]!).GetValue(index);
        st.Nodes.Add(child);
        return st.Nodes.Count - 1;
    }
    private static void LeafImpl(IntPtr ctx, int node)
    {
        var st = (FlattenState)GCHandle.FromIntPtr(ctx).Target!;
        st.Leaves.Add(st.Nodes[node]);
    }

    private static void PadImpl(IntPtr ctx, int dstIndex, int srcIndex)
    {
        var st = (PadState)GCHandle.FromIntPtr(ctx).Target!;
        st.Result.SetValue(srcIndex >= 0 ? st.Source.GetValue(srcIndex) : st.PadValue, dstIndex);
    }

    private static int ArrLenImpl(IntPtr ctx, int arrayIndex)
        => ((ZipState)GCHandle.FromIntPtr(ctx).Target!).Arrays[arrayIndex].Length;
    private static void ZipBeginAllImpl(IntPtr ctx, int minLen, int nArrays)
    {
        var st = (ZipState)GCHandle.FromIntPtr(ctx).Target!;
        st.NArrays = nArrays;
        st.Result = new object?[minLen];
    }
    private static void ZipBeginRowImpl(IntPtr ctx, int row)
        => ((ZipState)GCHandle.FromIntPtr(ctx).Target!).Tuple = new object?[((ZipState)GCHandle.FromIntPtr(ctx).Target!).NArrays];
    private static void ZipSetCellImpl(IntPtr ctx, int row, int col)
    {
        var st = (ZipState)GCHandle.FromIntPtr(ctx).Target!;
        st.Tuple![col] = st.Arrays[col].GetValue(row);
    }
    private static void ZipEndRowImpl(IntPtr ctx, int row)
    {
        var st = (ZipState)GCHandle.FromIntPtr(ctx).Target!;
        st.Result![row] = st.Tuple;
        st.Tuple = null;
    }

    private static readonly SwapCb SwapFn = SwapImpl;
    private static readonly CmpCb CmpFn = CmpImpl;
    private static readonly StrLenCb StrLenFn = StrLenImpl;
    private static readonly StrWriteCb StrWriteFn = StrWriteImpl;
    private static readonly ChunkCb ChunkFn = ChunkImpl;
    private static readonly IsArrayCb IsArrayFn = IsArrayImpl;
    private static readonly ChildCountCb ChildCountFn = ChildCountImpl;
    private static readonly ChildAtCb ChildAtFn = ChildAtImpl;
    private static readonly LeafCb LeafFn = LeafImpl;
    private static readonly PadCb PadFn = PadImpl;
    private static readonly ArrLenCb ArrLenFn = ArrLenImpl;
    private static readonly ZipBeginAllCb ZipBeginAllFn = ZipBeginAllImpl;
    private static readonly ZipRowCb ZipBeginRowFn = ZipBeginRowImpl;
    private static readonly ZipCellCb ZipSetCellFn = ZipSetCellImpl;
    private static readonly ZipRowCb ZipEndRowFn = ZipEndRowImpl;
    private static int ComparePairImpl(IntPtr ctx, int a, int b)
    {
        var st = (ComparePairState)GCHandle.FromIntPtr(ctx).Target!;
        try { return st.Items[a].CompareTo(st.Items[b]); }
        catch (Exception ex) { st.Error ??= ExceptionDispatchInfo.Capture(ex); return 0; }
    }
    private static readonly ComparePairCb ComparePairFn = ComparePairImpl;

    internal static int MinMaxIndex(IComparable[] items, bool wantMax)
    {
        var st = new ComparePairState { Items = items };
        var idx = -1;
        WithCtx(st, ctx => idx = MinMaxIndexNative(ctx, items.Length, wantMax ? 1 : 0, ComparePairFn));
        st.Error?.Throw();
        if (idx < 0) throw new InvalidOperationException(ErrorText(2));
        return idx;
    }

    internal static int ClampIndex(IComparable[] items)
    {
        var st = new ComparePairState { Items = items };
        var idx = -1;
        WithCtx(st, ctx => idx = ClampIndexNative(ctx, ComparePairFn));
        st.Error?.Throw();
        return idx;
    }

    private static void WithCtx<T>(T state, Action<IntPtr> call)
    {
        var h = GCHandle.Alloc(state);
        try { call(GCHandle.ToIntPtr(h)); }
        finally { h.Free(); }
    }

    internal static void Shuffle(Array array)
    {
        var st = new SwapState { Array = array };
        WithCtx(st, ctx => ShuffleNative(ctx, array.Length, SwapFn));
    }

    internal static void Reverse(Array array)
    {
        var st = new SwapState { Array = array };
        WithCtx(st, ctx => ReverseNative(ctx, array.Length, SwapFn));
    }

    internal static int BinarySearch(Array array, object? value)
    {
        var st = new CmpState { Array = array, Value = value };
        var rc = -1;
        WithCtx(st, ctx => rc = BinarySearchNative(ctx, array.Length, CmpFn));
        return rc;
    }

    internal static string Join(Array array, string separator)
    {
        var items = new byte[array.Length][];
        for (var i = 0; i < array.Length; i++)
            items[i] = Encoding.UTF8.GetBytes(array.GetValue(i)?.ToString() ?? "");
        var st = new JoinState { Items = items };
        var p = IntPtr.Zero;
        WithCtx(st, ctx => p = JoinNative(ctx, array.Length, StrLenFn, StrWriteFn, separator));
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { Free(p); }
    }

    internal static Array Chunk(Array array, int chunkSize)
    {
        var elementType = array.GetType().GetElementType() ?? typeof(object);
        var st = new ChunkState { Source = array, ElementType = elementType };
        var rc = -1;
        WithCtx(st, ctx => rc = ChunkNative(ctx, array.Length, chunkSize, ChunkFn));
        if (rc < 0) throw new ArgumentOutOfRangeException(nameof(chunkSize));
        return st.Chunks.ToArray();
    }

    internal static Array Flatten(Array array)
    {
        var elementType = array.GetType().GetElementType() ?? typeof(object);
        while (elementType is { IsArray: true })
            elementType = elementType.GetElementType() ?? typeof(object);
        var st = new FlattenState();
        st.Nodes.Add(array);
        WithCtx(st, ctx => FlattenNative(ctx, 0, IsArrayFn, ChildCountFn, ChildAtFn, LeafFn));
        var flat = Array.CreateInstance(elementType, st.Leaves.Count);
        for (var i = 0; i < st.Leaves.Count; i++) flat.SetValue(st.Leaves[i], i);
        return flat;
    }

    internal static Array Pad(Array array, int newLength, object? padValue)
    {
        if (CheckPadLenNative(newLength) != 0) throw new ArgumentOutOfRangeException(nameof(newLength));
        var elementType = array.GetType().GetElementType() ?? typeof(object);
        var result = Array.CreateInstance(elementType, newLength);
        var st = new PadState { Source = array, PadValue = padValue, Result = result };
        WithCtx(st, ctx => PadNative(ctx, array.Length, newLength, PadFn));
        return result;
    }

    internal static Array Zip(Array[]? arrays)
    {
        var st = new ZipState { Arrays = arrays ?? Array.Empty<Array>() };
        var rc = -1;
        WithCtx(st, ctx => rc = ZipNative(ctx, arrays?.Length ?? 0, ArrLenFn, ZipBeginAllFn, ZipBeginRowFn, ZipSetCellFn, ZipEndRowFn));
        if (rc < 0) throw new ArgumentException(ErrorText(1));
        return st.Result ?? new object?[0];
    }
}
