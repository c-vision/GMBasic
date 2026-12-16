// FILE: CommonLib.ArrayUtils.cs
// Facciata C-backed: gli algoritmi vivono in `gmb_arrayutils_abi.c` (runtime C condiviso);
// qui restano l'API pubblica e l'adattamento host all'Array .NET.
namespace CommonLib;

public static class ArrayUtils
{
    /// <summary>Mescola casualmente gli elementi di un array usando Fisher-Yates in-place.</summary>
    public static void Shuffle(Array array) => ArrayUtilsNative.Shuffle(array);

    /// <summary>Inverte l'ordine degli elementi di un array in-place.</summary>
    public static void Reverse(Array array) => ArrayUtilsNative.Reverse(array);

    /// <summary>Ricerca binaria in un array ordinato. Ritorna indice 0-based o -1.</summary>
    public static int BinarySearch(Array array, object? value)
        => ArrayUtilsNative.BinarySearch(array, value);

    /// <summary>Concatena gli elementi di un array in una stringa, separati dal delimitatore.</summary>
    public static string Join(Array array, string separator = ",")
        => ArrayUtilsNative.Join(array, separator);

    /// <summary>Suddivide un array in blocchi di dimensione fissa.</summary>
    public static Array Chunk(Array array, int chunkSize)
    {
        ArgumentOutOfRangeException.ThrowIfNegativeOrZero(chunkSize);
        return ArrayUtilsNative.Chunk(array, chunkSize);
    }

    /// <summary>Appiattisce un array annidato di qualsiasi profondità.</summary>
    public static Array Flatten(Array array) => ArrayUtilsNative.Flatten(array);

    /// <summary>Ridimensiona un array con padding fino alla lunghezza desiderata.</summary>
    public static Array Pad(Array array, int newLength, object? padValue = null)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(newLength);
        return ArrayUtilsNative.Pad(array, newLength, padValue);
    }

    /// <summary>Combina più array elemento per elemento (zip).</summary>
    public static Array Zip(params Array[] arrays)
    {
        if (arrays is null || arrays.Length == 0)
            throw new ArgumentException("Devi fornire almeno un array a Zip.");
        return ArrayUtilsNative.Zip(arrays);
    }
}
