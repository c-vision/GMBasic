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
        switch (CollectionsNative.SparseCheckInit(maxValue, capacity))
        {
            case 1:
                throw new ArgumentOutOfRangeException(nameof(maxValue), CollectionsNative.ErrorText(28));
            case 2:
                throw new ArgumentOutOfRangeException(nameof(capacity), CollectionsNative.ErrorText(29));
        }
        _maxValue = maxValue;
        _handle = CollectionsNative.SparseCreate(maxValue, capacity);
        if (_handle < 0)
            throw new InvalidOperationException(CollectionsNative.ErrorText(30));
    }

    ~SparseSet()
    {
        if (_handle != 0) CollectionsNative.SparseFree(_handle);
    }

    private void ThrowIfOutOfRange(int value)
    {
        if (CollectionsNative.SparseCheckValue(_handle, value) != 0)
            throw new InvalidOperationException(CollectionsNative.ErrorText(31, value, _maxValue));
    }

    public void Add(int value)
    {
        ThrowIfOutOfRange(value);
        var r = CollectionsNative.SparseAdd(_handle, value);
        if (r == 0) return;
        if (r < 0)
            throw new InvalidOperationException(CollectionsNative.ErrorText(32));
    }

    public bool Remove(int value)
    {
        ThrowIfOutOfRange(value);
        return CollectionsNative.SparseRemove(_handle, value) > 0;
    }

    public bool HasItem(int value) => CollectionsNative.SparseContains(_handle, value) > 0;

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
