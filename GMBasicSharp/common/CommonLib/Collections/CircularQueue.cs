// FILE: Interpreter.Gpm.Collections.CircularQueue.Core.cs
// CircularQueue — wrapper managed del kernel condiviso C typeCode 20
// (`gmb_coll_enqueue/dequeue/peek/at` in `gmb_collections.c`). Buffer circolare,
// capacità, overflow e ordine vivono solo nel runtime C; qui restano l'API pubblica
// CommonLib e la mappa token→T per i valori generici.

using System;
using System.Collections;
using System.Collections.Generic;

namespace CommonLib.Collections;

public class CircularQueue<T> : IEnumerable<T>
{
    private readonly long _handle;
    private readonly Dictionary<double, T> _values = new();
    private long _nextToken = 1;

    public int Count => _handle == 0 ? 0 : CollectionsNative.RingCount(_handle);

    public int Capacity => _handle == 0 ? 0 : CollectionsNative.RingCapacity(_handle);

    public CircularQueue(int capacity)
    {
        if (capacity <= 0)
            throw new ArgumentException("La capacità deve essere maggiore di 0.", nameof(capacity));
        _handle = CollectionsNative.RingCreate(capacity);
        if (_handle < 0)
            throw new InvalidOperationException("CircularQueue: il runtime C non ha allocato il buffer.");
    }

    ~CircularQueue()
    {
        if (_handle != 0) CollectionsNative.RingFree(_handle);
    }

    public void Enqueue(T item)
    {
        var cap = Capacity;
        if (cap > 0 && Count == cap && CollectionsNative.RingPeek(_handle, out var oldest) != 0)
            _values.Remove(oldest);
        var token = (double)_nextToken++;
        _values[token] = item;
        CollectionsNative.RingEnqueue(_handle, token);
    }

    public T Dequeue()
    {
        if (Count == 0)
            throw new InvalidOperationException("La coda è vuota.");
        if (CollectionsNative.RingDequeue(_handle, out var token) == 0)
            throw new InvalidOperationException("La coda è vuota.");
        var item = _values.TryGetValue(token, out var v) ? v : default!;
        _values.Remove(token);
        return item;
    }

    public T Peek()
    {
        if (Count == 0)
            throw new InvalidOperationException("La coda è vuota.");
        if (CollectionsNative.RingPeek(_handle, out var token) == 0)
            throw new InvalidOperationException("La coda è vuota.");
        return _values.TryGetValue(token, out var v) ? v : default!;
    }

    public void Clear()
    {
        CollectionsNative.RingClear(_handle);
        _values.Clear();
        _nextToken = 1;
    }

    public IEnumerator<T> GetEnumerator()
    {
        var count = Count;
        for (var i = 0; i < count; i++)
        {
            if (CollectionsNative.RingGet(_handle, i, out var token) == 0) yield break;
            if (_values.TryGetValue(token, out var v)) yield return v;
        }
    }

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}
