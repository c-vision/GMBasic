// FILE: Interpreter.Gpm.Collections.BinaryHeap.Core.cs
// BinaryHeap — wrapper managed del kernel condiviso C `gmb_heap_*` (heap binario su
// token double con comparatore callback): heapify/estrazione/ordine interno vivono in C.
// Qui restano l'API pubblica CommonLib e la mappa token→T.

using System;
using System.Collections;
using System.Collections.Generic;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;

namespace CommonLib.Collections;

public class BinaryHeap<T> : IEnumerable<T> where T : notnull
{
    private sealed class HeapState : ITokenCompareState
    {
        public readonly Dictionary<double, T> Values = new();
        public readonly IComparer<T> Comparer;
        public Exception? Error { get; set; }

        public HeapState(IComparer<T> comparer) => Comparer = comparer;

        public int CompareTokens(double a, double b)
            => Comparer.Compare(Values[a], Values[b]);
    }

    private readonly IntPtr _handle;
    private readonly HeapState _state;
    private readonly GCHandle _ctx;
    private long _nextToken = 1;

    public int Count => _handle == IntPtr.Zero ? 0 : CollectionsNative.HeapCount(_handle);

    public BinaryHeap(IComparer<T> comparer)
    {
        _state = new HeapState(comparer ?? Comparer<T>.Default);
        _ctx = GCHandle.Alloc(_state);
        _handle = CollectionsNative.HeapNew(NativeCallbacks.TokenComparePointer, GCHandle.ToIntPtr(_ctx));
        if (_handle == IntPtr.Zero)
        {
            _ctx.Free();
            throw new InvalidOperationException("BinaryHeap: il runtime C non ha allocato l'heap.");
        }
    }

    ~BinaryHeap()
    {
        if (_handle != IntPtr.Zero) CollectionsNative.HeapFree(_handle);
        if (_ctx.IsAllocated) _ctx.Free();
    }

    private void ThrowIfError()
    {
        if (_state.Error is { } ex)
        {
            _state.Error = null;
            ExceptionDispatchInfo.Capture(ex).Throw();
        }
    }

    public void Add(T item)
    {
        var token = (double)_nextToken++;
        _state.Values[token] = item;
        var ok = CollectionsNative.HeapAdd(_handle, token);
        ThrowIfError();
        if (ok == 0)
        {
            _state.Values.Remove(token);
            throw new InvalidOperationException("BinaryHeap: inserimento rifiutato dal runtime C.");
        }
    }

    public T Extract()
    {
        if (Count == 0) throw new InvalidOperationException("L'heap è vuoto.");
        if (CollectionsNative.HeapExtract(_handle, out var token) == 0)
            throw new InvalidOperationException("L'heap è vuoto.");
        ThrowIfError();
        var value = _state.Values.TryGetValue(token, out var v) ? v : default!;
        _state.Values.Remove(token);
        return value;
    }

    public T Peek()
    {
        if (Count == 0) throw new InvalidOperationException("L'heap è vuoto.");
        if (CollectionsNative.HeapPeek(_handle, out var token) == 0)
            throw new InvalidOperationException("L'heap è vuoto.");
        ThrowIfError();
        return _state.Values.TryGetValue(token, out var v) ? v : default!;
    }

    public void Clear()
    {
        CollectionsNative.HeapClear(_handle);
        _state.Values.Clear();
        _nextToken = 1;
    }

    public T[] ToArray()
    {
        var n = Count;
        if (n <= 0) return [];
        var tokens = new double[n];
        var got = CollectionsNative.HeapToArray(_handle, tokens, tokens.Length);
        ThrowIfError();
        var result = new T[got];
        for (var i = 0; i < got; i++)
            result[i] = _state.Values.TryGetValue(tokens[i], out var v) ? v : default!;
        return result;
    }

    public IEnumerator<T> GetEnumerator()
    {
        foreach (var item in ToArray()) yield return item;
    }

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}
