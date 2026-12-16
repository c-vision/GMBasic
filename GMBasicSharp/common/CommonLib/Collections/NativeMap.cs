// FILE: CommonLib.Collections.NativeMap.cs
// Store chiave→valore per RedBlackTree<TKey,TValue> e BPlusTree<TKey,TValue> sopra la
// mappa del runtime C (typeCode 9/26) con comparatore callback IComparer<TKey>.
// Ordinamento, ricerca, min/max e coppie ordinate vivono nel kernel C; qui restano
// l'API e la mappa token→chiave/valore.

using System;
using System.Collections.Generic;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;

namespace CommonLib.Collections;

internal sealed class NativeMap<TKey, TValue> : ITokenCompareState
{
    private readonly long _handle;
    private readonly IComparer<TKey> _comparer;
    private readonly Dictionary<double, TKey> _keysByToken = new();
    private readonly Dictionary<double, TValue> _valuesByToken = new();
    private GCHandle _ctx;
    private long _nextToken = 1;

    public NativeMap(int typeCode, IComparer<TKey> comparer)
    {
        _comparer = comparer;
        _handle = CollectionsNative.MapCreate(typeCode);
        if (_handle < 0)
            throw new InvalidOperationException("Map: il runtime C non ha allocato la struttura.");
        _ctx = GCHandle.Alloc(this);
        CollectionsNative.MapSetKeyCmp(_handle,
            NativeCallbacks.TokenComparePointer, GCHandle.ToIntPtr(_ctx));
    }

    ~NativeMap()
    {
        if (_handle != 0) CollectionsNative.MapFree(_handle);
        if (_ctx.IsAllocated) _ctx.Free();
    }

    Exception? ITokenCompareState.Error { get; set; }

    int ITokenCompareState.CompareTokens(double a, double b)
        => _comparer.Compare(_keysByToken[a], _keysByToken[b]);

    private void ThrowIfError()
    {
        var ex = ((ITokenCompareState)this).Error;
        if (ex is null) return;
        ((ITokenCompareState)this).Error = null;
        ExceptionDispatchInfo.Capture(ex).Throw();
    }

    private double NewToken()
        => (double)_nextToken++;

    private double Probe(TKey key)
    {
        var token = NewToken();
        _keysByToken[token] = key;
        return token;
    }

    private void DropProbe(double probe)
    {
        _keysByToken.Remove(probe);
    }

    public int Count => _handle == 0 ? 0 : CollectionsNative.MapCount(_handle);

    public void Add(TKey key, TValue value)
    {
        var probe = Probe(key);
        try
        {
            if (CollectionsNative.MapFind(_handle, probe, out var canonKey, out var oldVal) != 0)
            {
                ThrowIfError();
                DropProbe(probe);
                var valToken = NewToken();
                _valuesByToken[valToken] = value;
                if (CollectionsNative.MapSet(_handle, canonKey, valToken) == 0)
                {
                    _valuesByToken.Remove(valToken);
                    throw new InvalidOperationException("Map: aggiornamento rifiutato dal runtime C.");
                }
                ThrowIfError();
                _valuesByToken.Remove(oldVal);
                return;
            }
            ThrowIfError();
            var newValToken = NewToken();
            _valuesByToken[newValToken] = value;
            if (CollectionsNative.MapSet(_handle, probe, newValToken) == 0)
            {
                _valuesByToken.Remove(newValToken);
                throw new InvalidOperationException("Map: inserimento rifiutato dal runtime C.");
            }
            ThrowIfError();
        }
        catch
        {
            if (_keysByToken.Remove(probe)) { /* nuovo non inserito: rimuovi */ }
            throw;
        }
    }

    public bool TryGetValue(TKey key, out TValue value)
    {
        var probe = Probe(key);
        try
        {
            var found = CollectionsNative.MapFind(_handle, probe, out _, out var valToken) != 0;
            ThrowIfError();
            if (!found) { value = default!; return false; }
            value = _valuesByToken.TryGetValue(valToken, out var v) ? v : default!;
            return true;
        }
        finally { DropProbe(probe); }
    }

    public bool ContainsKey(TKey key)
    {
        var probe = Probe(key);
        try
        {
            var found = CollectionsNative.MapFind(_handle, probe, out _, out _) != 0;
            ThrowIfError();
            return found;
        }
        finally { DropProbe(probe); }
    }

    public bool Remove(TKey key)
    {
        var probe = Probe(key);
        try
        {
            if (CollectionsNative.MapFind(_handle, probe, out var canonKey, out var valToken) == 0)
            {
                ThrowIfError();
                return false;
            }
            ThrowIfError();
            if (CollectionsNative.MapRemove(_handle, canonKey) == 0)
            {
                ThrowIfError();
                return false;
            }
            ThrowIfError();
            _keysByToken.Remove(canonKey);
            _valuesByToken.Remove(valToken);
            return true;
        }
        finally { DropProbe(probe); }
    }

    public void Clear()
    {
        CollectionsNative.MapClear(_handle);
        _keysByToken.Clear();
        _valuesByToken.Clear();
        _nextToken = 1;
    }

    public bool TryGetMin(out TKey key, out TValue value)
    {
        if (CollectionsNative.MapMin(_handle, out var k, out var v) == 0)
        {
            ThrowIfError();
            key = default!; value = default!;
            return false;
        }
        ThrowIfError();
        key = _keysByToken.TryGetValue(k, out var kk) ? kk : default!;
        value = _valuesByToken.TryGetValue(v, out var vv) ? vv : default!;
        return true;
    }

    public bool TryGetMax(out TKey key, out TValue value)
    {
        if (CollectionsNative.MapMax(_handle, out var k, out var v) == 0)
        {
            ThrowIfError();
            key = default!; value = default!;
            return false;
        }
        ThrowIfError();
        key = _keysByToken.TryGetValue(k, out var kk) ? kk : default!;
        value = _valuesByToken.TryGetValue(v, out var vv) ? vv : default!;
        return true;
    }

    public List<KeyValuePair<TKey, TValue>> Pairs()
    {
        var n = Count;
        if (n <= 0) return [];
        var keys = new double[n];
        var vals = new double[n];
        var got = CollectionsNative.MapPairs(_handle, keys, vals, n);
        ThrowIfError();
        var result = new List<KeyValuePair<TKey, TValue>>(got);
        for (var i = 0; i < got; i++)
        {
            var k = _keysByToken.TryGetValue(keys[i], out var kk) ? kk : default!;
            var v = _valuesByToken.TryGetValue(vals[i], out var vv) ? vv : default!;
            result.Add(new KeyValuePair<TKey, TValue>(k, v));
        }
        return result;
    }
}
