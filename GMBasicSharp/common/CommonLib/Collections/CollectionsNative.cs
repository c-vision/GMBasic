// FILE: CommonLib.Collections.CollectionsNative.cs
// Collezioni CommonLib non generiche (HyperLogLog, Trie, SparseSet): le gambe MANAGED
// (IL/PCodeVM) chiamano il runtime C condiviso via P/Invoke (`gmb_collections_flat`).
// Una sola sorgente: gmb_hll_* per HLL, gmb_coll_trie_* per Trie, gmb_sparseset_* per
// SparseSet (gli stessi kernel usati da VM/C e C99Native). Nessun fallback managed.

using System;
using System.Runtime.InteropServices;

namespace CommonLib.Collections;

internal static class CollectionsNative
{
    private const string Lib = "gmb_collections_flat";

    static CollectionsNative()
    {
        try
        {
            NativeLibrary.SetDllImportResolver(typeof(CollectionsNative).Assembly,
                (name, _, _) => GmbBoot.ResolveDllImport(name));
        }
        catch (InvalidOperationException) { /* resolver già installato da un altro tipo di CommonLib */ }
    }

    // ── HyperLogLog ────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_hll_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr HllNew(int p);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HllFree(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HllClear(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_precision", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HllPrecision(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double HllCount(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_error", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double HllError(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_merge", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HllMerge(IntPtr dst, IntPtr src);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_hash_bytes", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong HllHashBytes([In] byte[] data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_hash_nil", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong HllHashNil();

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_hash_bool", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong HllHashBool(int b);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_hash_double", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong HllHashDouble(double d);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_hash_string", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong HllHashString([In] byte[]? data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_hash_other", CallingConvention = CallingConvention.Cdecl)]
    internal static extern ulong HllHashOther([In] byte[]? data, nuint len);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_add_hash", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HllAddHash(IntPtr h, ulong hash);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_serialize", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HllSerialize(IntPtr h, [Out] byte[] outBuf, nuint cap);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_deserialize", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr HllDeserialize([In] byte[] data, nuint len);

    // ── SparseSet ──────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long SparseCreate(int maxValue, int capacity);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SparseFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_add", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseAdd(long h, int value);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_remove", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseRemove(long h, int value);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_contains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseContains(long h, int value);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SparseClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_capacity", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseCapacity(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_to_array", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseToArray(long h, [Out] int[] outBuf, int cap);

    // ── Trie ───────────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_trie_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long TrieCreate();

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void TrieFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_add", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TrieAdd(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string s);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_remove", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TrieRemove(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string s);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_contains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TrieContains(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string s);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_startswith", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TrieStartsWith(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string prefix);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void TrieClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TrieCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_words", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeTrieWords(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_trie_find_all", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeTrieFindAll(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string prefix, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_free_strings", CallingConvention = CallingConvention.Cdecl)]
    private static extern void FreeStrings(IntPtr arr, int n);

    // ── BinaryIndexedTree ──────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_bitree_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long BitreeCreate([In] double[]? vals, int n);

    [DllImport(Lib, EntryPoint = "gmb_colf_bitree_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void BitreeFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_bitree_update", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void BitreeUpdate(long h, int idx, double delta);

    [DllImport(Lib, EntryPoint = "gmb_colf_bitree_query", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BitreeQuery(long h, int idx);

    [DllImport(Lib, EntryPoint = "gmb_colf_bitree_query_range", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double BitreeQueryRange(long h, int lo, int hi);

    // ── ConsistentHash ─────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_hashring_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long HashRingCreate(int replicas);

    [DllImport(Lib, EntryPoint = "gmb_colf_hashring_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HashRingFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hashring_add_node", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HashRingAddNode(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_hashring_remove_node", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HashRingRemoveNode(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_hashring_get_node", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr HashRingGetNode(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key);

    // ── CircularQueue / RingBuffer ─────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_ring_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long RingCreate(int capacity);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void RingFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void RingClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_enqueue", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingEnqueue(long h, double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_dequeue", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingDequeue(long h, out double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_peek", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingPeek(long h, out double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_get", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingGet(long h, int idx, out double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_capacity", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingCapacity(long h);

    private static string[] TakeStrings(IntPtr arr, int n)
    {
        if (arr == IntPtr.Zero || n <= 0)
        {
            if (arr != IntPtr.Zero) FreeStrings(arr, n);
            return [];
        }
        try
        {
            var result = new string[n];
            for (var i = 0; i < n; i++)
            {
                var p = Marshal.ReadIntPtr(arr, i * IntPtr.Size);
                result[i] = Marshal.PtrToStringUTF8(p) ?? "";
            }
            return result;
        }
        finally
        {
            FreeStrings(arr, n);
        }
    }

    internal static string[] TrieWords(long h)
    {
        var ptr = NativeTrieWords(h, out var n);
        return TakeStrings(ptr, n);
    }

    internal static string[] TrieFindAll(long h, string prefix)
    {
        var ptr = NativeTrieFindAll(h, prefix, out var n);
        return TakeStrings(ptr, n);
    }
}
