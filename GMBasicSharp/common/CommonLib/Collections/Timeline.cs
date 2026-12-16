// FILE: Interpreter.Gpm.Collections.Timeline.Core.cs
// Timeline — wrapper managed della mappa ordinata per chiave int64 (UTC ticks) sopra il
// kernel condiviso C typeCode 18. Ordinamento, ricerca, min/max e range vivono in C;
// qui restano l'API pubblica e le mappe ticks→DateTimeOffset / token→T.

using System;
using System.Collections;
using System.Collections.Generic;

namespace CommonLib.Collections;

public class Timeline<T> : IEnumerable<KeyValuePair<DateTimeOffset, T>>
{
    private readonly long _handle;
    private readonly Dictionary<long, DateTimeOffset> _keys = new();
    private readonly Dictionary<long, double> _tokenByKey = new();
    private readonly Dictionary<double, T> _values = new();
    private long _nextToken = 1;

    public Timeline()
    {
        _handle = CollectionsNative.TimelineCreate();
        if (_handle < 0)
            throw new InvalidOperationException("Timeline: il runtime C non ha allocato la struttura.");
    }

    ~Timeline()
    {
        if (_handle != 0) CollectionsNative.TimelineFree(_handle);
    }

    public int Count => _handle == 0 ? 0 : CollectionsNative.TimelineCount(_handle);

    public void Add(DateTimeOffset timestamp, T value)
    {
        var ticks = timestamp.UtcTicks;
        var token = (double)_nextToken++;
        _values[token] = value;
        if (CollectionsNative.TimelineAdd(_handle, ticks, token) == 0)
        {
            _values.Remove(token);
            throw new InvalidOperationException("Timeline: inserimento rifiutato dal runtime C.");
        }
        if (_tokenByKey.TryGetValue(ticks, out var oldToken)) _values.Remove(oldToken);
        if (!_keys.ContainsKey(ticks)) _keys[ticks] = timestamp;
        _tokenByKey[ticks] = token;
    }

    public bool Remove(DateTimeOffset timestamp)
    {
        var ticks = timestamp.UtcTicks;
        if (CollectionsNative.TimelineRemove(_handle, ticks) == 0) return false;
        _keys.Remove(ticks);
        if (_tokenByKey.Remove(ticks, out var token)) _values.Remove(token);
        return true;
    }

    public bool TryGetValue(DateTimeOffset timestamp, out T? value)
    {
        var ticks = timestamp.UtcTicks;
        if (CollectionsNative.TimelineGet(_handle, ticks, out var token) == 0)
        {
            value = default;
            return false;
        }
        value = _values.TryGetValue(token, out var v) ? v : default;
        return true;
    }

    public bool Contains(DateTimeOffset timestamp)
        => CollectionsNative.TimelineContains(_handle, timestamp.UtcTicks) != 0;

    public void Clear()
    {
        CollectionsNative.TimelineClear(_handle);
        _keys.Clear();
        _tokenByKey.Clear();
        _values.Clear();
        _nextToken = 1;
    }

    public KeyValuePair<DateTimeOffset, T> First()
    {
        if (Count == 0) throw new InvalidOperationException("La timeline è vuota.");
        if (CollectionsNative.TimelineMin(_handle, out var ticks, out var token) == 0)
            throw new InvalidOperationException("La timeline è vuota.");
        return MakePair(ticks, token);
    }

    public KeyValuePair<DateTimeOffset, T> Last()
    {
        if (Count == 0) throw new InvalidOperationException("La timeline è vuota.");
        if (CollectionsNative.TimelineMax(_handle, out var ticks, out var token) == 0)
            throw new InvalidOperationException("La timeline è vuota.");
        return MakePair(ticks, token);
    }

    private KeyValuePair<DateTimeOffset, T> MakePair(long ticks, double token)
    {
        var key = _keys.TryGetValue(ticks, out var dt) ? dt : new DateTimeOffset(ticks, TimeSpan.Zero);
        var val = _values.TryGetValue(token, out var v) ? v : default!;
        return new KeyValuePair<DateTimeOffset, T>(key, val);
    }

    private IEnumerable<KeyValuePair<DateTimeOffset, T>> RangeIterator(long lo, long hi)
    {
        var n = Count;
        if (n <= 0) yield break;
        var keys = new long[n];
        var vals = new double[n];
        var got = CollectionsNative.TimelinePairs(_handle, lo, hi, keys, vals, n);
        for (var i = 0; i < got; i++) yield return MakePair(keys[i], vals[i]);
    }

    public IEnumerable<KeyValuePair<DateTimeOffset, T>> GetRange(DateTimeOffset start, DateTimeOffset end)
        => RangeIterator(start.UtcTicks, end.UtcTicks);

    public IEnumerator<KeyValuePair<DateTimeOffset, T>> GetEnumerator()
        => RangeIterator(long.MinValue, long.MaxValue).GetEnumerator();

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}
