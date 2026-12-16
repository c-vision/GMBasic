// FILE: CommonLib/Collections/OrderedSet.cs
// OrderedSet — insieme unico in ordine di inserimento sopra il kernel condiviso C
// typeCode 3 (`gmb_coll_add/remove/contains/at`). Ordine e storage vivono in C; qui
// restano l'API e l'indice managed per l'uguaglianza di object?.

using System;
using System.Collections;
using System.Collections.Generic;

namespace CommonLib.Collections;

public sealed class OrderedSet : IEnumerable<object?>
{
    private static readonly object NullKey = new();
    private readonly long _handle;
    private readonly Dictionary<object, double> _index = new();
    private readonly Dictionary<double, object?> _values = new();
    private long _nextToken = 1;

    public OrderedSet()
    {
        _handle = CollectionsNative.SetCreate();
        if (_handle < 0)
            throw new InvalidOperationException("OrderedSet: il runtime C non ha allocato l'insieme.");
    }

    ~OrderedSet()
    {
        if (_handle != 0) CollectionsNative.SetFree(_handle);
    }

    public int Count => _handle == 0 ? 0 : CollectionsNative.SetCount(_handle);

    private static object KeyOf(object? value) => value ?? NullKey;

    public bool Add(object? value)
    {
        var key = KeyOf(value);
        if (_index.ContainsKey(key)) return false;
        var token = (double)_nextToken++;
        if (CollectionsNative.SetAdd(_handle, token) == 0) return false;
        _index[key] = token;
        _values[token] = value;
        return true;
    }

    public bool Contains(object? value)
    {
        if (!_index.TryGetValue(KeyOf(value), out var token)) return false;
        return CollectionsNative.SetContains(_handle, token) != 0;
    }

    public bool Remove(object? value)
    {
        var key = KeyOf(value);
        if (!_index.TryGetValue(key, out var token)) return false;
        if (CollectionsNative.SetRemove(_handle, token) == 0) return false;
        _index.Remove(key);
        _values.Remove(token);
        return true;
    }

    public void Clear()
    {
        CollectionsNative.SetClear(_handle);
        _index.Clear();
        _values.Clear();
        _nextToken = 1;
    }

    public List<object?> ToList()
    {
        var n = Count;
        var result = new List<object?>(Math.Max(0, n));
        if (n <= 0) return result;
        var tokens = new double[n];
        var got = CollectionsNative.SetTokens(_handle, tokens, tokens.Length);
        for (var i = 0; i < got; i++)
            if (_values.TryGetValue(tokens[i], out var v)) result.Add(v);
        return result;
    }

    public IEnumerator<object?> GetEnumerator() => ToList().GetEnumerator();

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}
