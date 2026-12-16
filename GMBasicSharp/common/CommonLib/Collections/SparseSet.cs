// FILE: CommonLib/Collections/SparseSet.cs
// Sparse Set — wrapper managed del kernel condiviso C `gmb_sparseset_*`
// (`gmb_collections_extra.c`): dense/sparse, Count/Capacity/Add/Remove/HasItem/Clear
// vivono solo nel runtime C. Qui restano l'API pubblica CommonLib e le validazioni.

using System;
using System.Collections;
using System.Collections.Generic;

namespace CommonLib.Collections;

public class SparseSet : IEnumerable<int>
{
    private readonly long _handle;
    private readonly int _maxValue;

    public int Count => _handle == 0 ? 0 : CollectionsNative.SparseCount(_handle);

    public int Capacity => _handle == 0 ? 0 : CollectionsNative.SparseCapacity(_handle);

    public SparseSet(int maxValue, int capacity)
    {
        if (maxValue < 0)
            throw new ArgumentOutOfRangeException(nameof(maxValue), "Il valore massimo non può essere negativo.");
        if (capacity < 0)
            throw new ArgumentOutOfRangeException(nameof(capacity), "La capacità non può essere negativa.");
        _maxValue = maxValue;
        _handle = CollectionsNative.SparseCreate(maxValue, capacity);
        if (_handle < 0)
            throw new InvalidOperationException("SparseSet: il runtime C non ha allocato la struttura.");
    }

    ~SparseSet()
    {
        if (_handle != 0) CollectionsNative.SparseFree(_handle);
    }

    public void Add(int value)
    {
        if (value < 0 || value > _maxValue)
            throw new InvalidOperationException(
                $"Il valore {value} è fuori dall'intervallo consentito [0, {_maxValue}].");
        var r = CollectionsNative.SparseAdd(_handle, value);
        if (r == 0) return;
        if (r < 0)
            throw new InvalidOperationException("Lo Sparse Set ha raggiunto la sua capacità massima.");
    }

    public bool Remove(int value)
    {
        if (value < 0 || value > _maxValue)
            throw new InvalidOperationException(
                $"Il valore {value} è fuori dall'intervallo consentito [0, {_maxValue}].");
        return CollectionsNative.SparseRemove(_handle, value) > 0;
    }

    public bool HasItem(int value)
    {
        if (value < 0 || value > _maxValue) return false;
        return CollectionsNative.SparseContains(_handle, value) > 0;
    }

    public void Clear() => CollectionsNative.SparseClear(_handle);

    public IEnumerator<int> GetEnumerator()
    {
        var n = Count;
        if (n <= 0) yield break;
        var arr = new int[n];
        var got = CollectionsNative.SparseToArray(_handle, arr, arr.Length);
        for (var i = 0; i < got; i++) yield return arr[i];
    }

    IEnumerator IEnumerable.GetEnumerator() => GetEnumerator();
}
