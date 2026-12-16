// FILE: Interpreter.Gpm.Collections.RedBlackTree.cs
// RedBlackTree — wrapper managed della mappa ordinata condivisa C typeCode 9
// (`gmb_collections.c`, comparatore callback IComparer<TKey>). Ordinamento, ricerca,
// min/max e iterazione in ordine vivono nel kernel C.

using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;

namespace CommonLib.Collections;

public class RedBlackTree<TKey, TValue> : IKeyValueIndexable where TKey : IComparable<TKey>
{
    private readonly NativeMap<TKey, TValue> _map =
        new(9, Comparer<TKey>.Default);

    public int Count => _map.Count;

    public void Add(TKey key, TValue value) => _map.Add(key, value);

    public bool TryGetValue(TKey key, [MaybeNullWhen(false)] out TValue value)
        => _map.TryGetValue(key, out value);

    public bool ContainsKey(TKey key) => _map.ContainsKey(key);

    public bool Remove(TKey key) => _map.Remove(key);

    public void Clear() => _map.Clear();

    public IEnumerable<KeyValuePair<TKey, TValue>> InOrderTraversal() => _map.Pairs();

    bool IKeyValueIndexable.TryGetValue(object? key, out object? value)
    {
        if (key is TKey k && _map.TryGetValue(k, out var v))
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
            if (value is TValue v) _map.Add(k, v);
            else if (value is null && default(TValue) is null) _map.Add(k, default!);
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
