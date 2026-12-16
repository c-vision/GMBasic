// FILE: Interpreter.Gpm.Collections.BinaryIndexedTree.Core.cs
// BinaryIndexedTree — wrapper managed del kernel condiviso C typeCode 10
// (`gmb_coll_bitree_*` in `gmb_collections.c`): l'albero di Fenwick vive solo nel runtime C.
// L'API pubblica CommonLib resta invariata; T è numerico per contratto ed è convertito a double.

using System.Globalization;

namespace CommonLib.Collections;

public class BinaryIndexedTree<T> where T : notnull
{
    private readonly long _handle;
    private readonly int _size;

    /// <summary>Numero di elementi della struttura.</summary>
    public int Count => _size;

    public BinaryIndexedTree(T[] source)
    {
        _size = source.Length;
        var vals = new double[_size];
        for (var i = 0; i < _size; i++) vals[i] = ToDouble(source[i]);
        _handle = CollectionsNative.BitreeCreate(vals, _size);
        if (_handle < 0)
            throw new System.InvalidOperationException("BinaryIndexedTree: il runtime C non ha allocato la struttura.");
    }

    ~BinaryIndexedTree()
    {
        if (_handle != 0) CollectionsNative.BitreeFree(_handle);
    }

    public void Update(int index, T delta)
    {
        if (index < 0 || index >= _size) return;
        CollectionsNative.BitreeUpdate(_handle, index, ToDouble(delta));
    }

    public T Query(int index)
    {
        if (index < 0 || index >= _size) return default!;
        return FromDouble(CollectionsNative.BitreeQuery(_handle, index));
    }

    public T QueryRange(int start, int end)
    {
        if (start > end) return default!;
        var endVal = Query(end);
        if (start == 0) return endVal;
        var startVal = Query(start - 1);
        return FromDouble(ToDouble(endVal) - ToDouble(startVal));
    }

    private static double ToDouble(T value)
        => Convert.ToDouble(value, CultureInfo.InvariantCulture);

    private static T FromDouble(double value)
        => (T)Convert.ChangeType(value, typeof(T), CultureInfo.InvariantCulture);
}
