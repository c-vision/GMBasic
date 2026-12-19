// FILE: Interpreter.Gpm.Collections.BPlusTree.cs
// BPlusTree — wrapper managed della mappa ordinata condivisa C typeCode 26
// (`gmb_collections.c`, comparatore callback IComparer<TKey>). L'ordine B+ è un dettaglio
// interno: semantica e iterazione ordinata vivono nel kernel C.

using System;
using System.Collections;
using System.Collections.Generic;

namespace CommonLib.Collections;

public class BPlusTree<TKey, TValue> : IEnumerable<KeyValuePair<TKey, TValue>>, IKeyValueIndexable where TKey : notnull
{
    private readonly NativeMap<TKey, TValue> _map;

    public int Count => _map.Count;

    public BPlusTree(int order, IComparer<TKey>? comparer = null)
    {
        if (CollectionsNative.MapCheckBptreeOrder(order) != 0)
            throw new ArgumentException("L'ordine di un B+ Tree deve essere almeno 3.", nameof(order));
        _map = new NativeMap<TKey, TValue>(26, comparer ?? Comparer<TKey>.Default);
    }

    public bool TryGetMin(out TKey? key, out TValue? value)
    {
        if (_map.TryGetMin(out var k, out var v)) { key = k; value = v; return true; }
        key = default;
        value = default;
        return false;
    }

    public bool TryGetMax(out TKey? key, out TValue? value)
    {
        if (_map.TryGetMax(out var k, out var v)) { key = k; value = v; return true; }
        key = default;
        value = default;
        return false;
    }

    public void Add(TKey key, TValue value) => _map.Add(key, value);

    public bool TryGetValue(TKey key, out TValue? value)
    {
        if (_map.TryGetValue(key, out var v)) { value = v; return true; }
        value = default;
        return false;
    }

    public bool Delete(TKey key) => _map.Remove(key);

    public void Clear() => _map.Clear();

    public IEnumerator<KeyValuePair<TKey, TValue>> GetEnumerator()
        => _map.Pairs().GetEnumerator();

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();

    bool IKeyValueIndexable.TryGetValue(object? key, out object? value)
    {
        if (key is TKey k && TryGetValue(k, out var v))
        {
            value = v;
            return true;
        }
        value = null;
        return false;
    }

    void IKeyValueIndexable.Set(object? key, object? value)
    {
        if (key is TKey k)
        {
            if (value is TValue v) Add(k, v);
            else if (value is null && default(TValue) is null) Add(k, default!);
        }
    }

    bool IKeyValueIndexable.TryGetMin(out object? key, out object? value)
    {
        if (_map.TryGetMin(out var k, out var v))
        {
            key = k;
            value = v;
            return true;
        }
        key = null;
        value = null;
        return false;
    }

    bool IKeyValueIndexable.TryGetMax(out object? key, out object? value)
    {
        if (_map.TryGetMax(out var k, out var v))
        {
            key = k;
            value = v;
            return true;
        }
        key = null;
        value = null;
        return false;
    }

    IEnumerable<KeyValuePair<object?, object?>> IKeyValueIndexable.Entries()
    {
        foreach (var kv in _map.Pairs())
            yield return new KeyValuePair<object?, object?>(kv.Key, kv.Value);
    }
}
