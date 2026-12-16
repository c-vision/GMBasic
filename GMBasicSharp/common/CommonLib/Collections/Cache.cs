// FILE: Interpreter.Gpm.Collections.Cache.Core.cs
// Cache — wrapper managed del kernel condiviso C typeCode 16 (storage, scadenze TTL,
// capacity FIFO, pulizia). Qui restano l'API pubblica CommonLib, il timer di pulizia e
// le mappe TKey↔id stringa / token→TValue.

using System;
using System.Collections;
using System.Collections.Generic;
using System.Threading;

namespace CommonLib.Collections;

public class Cache<TKey, TValue> : IDisposable, IEnumerable<KeyValuePair<TKey, TValue>>, IKeyValueIndexable where TKey : notnull
{
    private readonly long _handle;
    private readonly Dictionary<TKey, string> _keyToId = new();
    private readonly Dictionary<string, TKey> _idToKey = new();
    private readonly Dictionary<string, double> _tokenById = new();
    private readonly Dictionary<double, TValue> _values = new();
    private readonly Timer? _cleanupTimer;
    private long _nextId = 1;
    private long _nextToken = 1;

    public int Count => _handle == 0 ? 0 : CollectionsNative.CacheCount(_handle);

    public Cache(int? capacity = null, TimeSpan? cleanupFrequency = null)
    {
        _handle = CollectionsNative.CacheCreate(capacity is > 0 ? capacity.Value : 0);
        if (_handle < 0)
            throw new InvalidOperationException("Cache: il runtime C non ha allocato la cache.");
        if (cleanupFrequency.HasValue)
            _cleanupTimer = new Timer(_ => CleanupExpired(), null,
                cleanupFrequency.Value, cleanupFrequency.Value);
    }

    ~Cache()
    {
        if (_handle != 0) CollectionsNative.CacheFree(_handle);
    }

    private string IdFor(TKey key)
    {
        if (_keyToId.TryGetValue(key, out var id)) return id;
        id = "k" + _nextId++;
        _keyToId[key] = id;
        _idToKey[id] = key;
        return id;
    }

    public void Set(TKey key, TValue value, TimeSpan? timeToLive = null)
    {
        var id = IdFor(key);
        var token = (double)_nextToken++;
        _values[token] = value;
        var ttl = timeToLive.HasValue
            ? (timeToLive.Value <= TimeSpan.Zero ? -1.0 : timeToLive.Value.TotalSeconds)
            : 0.0;
        CollectionsNative.CacheSet(_handle, id, token, ttl);
        if (_tokenById.TryGetValue(id, out var oldToken)) _values.Remove(oldToken);
        _tokenById[id] = token;
    }

    public bool TryGetValue(TKey key, out TValue? value)
    {
        if (!_keyToId.TryGetValue(key, out var id))
        {
            value = default;
            return false;
        }
        if (CollectionsNative.CacheGet(_handle, id, out var token) == 0)
        {
            CollectionsNative.CacheRemove(_handle, id);
            DropKey(id);
            value = default;
            return false;
        }
        value = _values.TryGetValue(token, out var v) ? v : default;
        return true;
    }

    public bool Remove(TKey key)
    {
        if (!_keyToId.TryGetValue(key, out var id)) return false;
        var removed = CollectionsNative.CacheRemove(_handle, id) != 0;
        DropKey(id);
        return removed;
    }

    private void DropKey(string id)
    {
        if (_idToKey.TryGetValue(id, out var k)) _keyToId.Remove(k);
        _idToKey.Remove(id);
        if (_tokenById.Remove(id, out var token)) _values.Remove(token);
    }

    public void Clear()
    {
        CollectionsNative.CacheClear(_handle);
        _keyToId.Clear();
        _idToKey.Clear();
        _tokenById.Clear();
        _values.Clear();
        _nextId = 1;
        _nextToken = 1;
    }

    private void CleanupExpired() => CollectionsNative.CacheCleanup(_handle);

    public void Dispose()
    {
        _cleanupTimer?.Dispose();
    }

    public IEnumerator<KeyValuePair<TKey, TValue>> GetEnumerator()
    {
        var ids = CollectionsNative.CacheKeys(_handle);
        foreach (var id in ids)
        {
            if (!_idToKey.TryGetValue(id, out var key)) continue;
            if (TryGetValue(key, out var value))
                yield return new KeyValuePair<TKey, TValue>(key, value!);
        }
    }

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();

    // ── IKeyValueIndexable (dispatch non riflessivo per la PCodeVM) ──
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
            if (value is TValue v) Set(k, v);
            else if (value is null && default(TValue) is null) Set(k, default!);
        }
    }

    bool IKeyValueIndexable.TryGetMin(out object? key, out object? value)
    {
        key = null;
        value = null;
        return false;
    }

    bool IKeyValueIndexable.TryGetMax(out object? key, out object? value)
    {
        key = null;
        value = null;
        return false;
    }

    IEnumerable<KeyValuePair<object?, object?>> IKeyValueIndexable.Entries()
    {
        foreach (var kv in this)
            yield return new KeyValuePair<object?, object?>(kv.Key, kv.Value);
    }
}
