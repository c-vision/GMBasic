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

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_serialized_size", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HllSerializedSize(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_hll_deserialize_checked", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HllDeserializeChecked([In] byte[] data, nuint len, int expectedPrecision,
        out IntPtr outHandle, out int reason);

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

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_check_init", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseCheckInit(int maxValue, int capacity);

    [DllImport(Lib, EntryPoint = "gmb_colf_sparseset_check_value", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SparseCheckValue(long h, int value);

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

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_enqueue_evicted", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingEnqueueEvicted(long h, double token, out double evicted);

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

    [DllImport(Lib, EntryPoint = "gmb_colf_ring_check_capacity", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int RingCheckCapacity(int capacity);

    // ── BinaryHeap ─────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_heap_new", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr HeapNew(IntPtr cmp, IntPtr ctx);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HeapFree(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void HeapClear(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HeapCount(IntPtr h);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_add", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HeapAdd(IntPtr h, double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_peek", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HeapPeek(IntPtr h, out double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_extract", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HeapExtract(IntPtr h, out double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_heap_to_array", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int HeapToArray(IntPtr h, [Out] double[] tokens, int cap);

    // ── Map-like (RedBlackTree / BPlusTree) ────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_map_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long MapCreate(int typeCode);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void MapFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_set_key_cmp", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void MapSetKeyCmp(long h, IntPtr cmp, IntPtr ctx);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void MapClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_find", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapFind(long h, double keyToken, out double outKey, out double outVal);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_set", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapSet(long h, double keyToken, double valToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_remove", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapRemove(long h, double keyToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_min", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapMin(long h, out double outKey, out double outVal);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_max", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapMax(long h, out double outKey, out double outVal);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_pairs", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapPairs(long h, [Out] double[] keys, [Out] double[] vals, int cap);

    [DllImport(Lib, EntryPoint = "gmb_colf_map_check_bptree_order", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int MapCheckBptreeOrder(int order);

    // ── Cache ──────────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_cache_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long CacheCreate(int capacity);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void CacheFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_set_capacity", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void CacheSetCapacity(long h, int capacity);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_set_ttl_ticks", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void CacheSetTtlTicks(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key,
        double valToken, int hasTtl, long ttlTicks);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_get", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CacheGet(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key,
        out double valToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_contains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CacheContains(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_remove", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CacheRemove(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string key);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void CacheClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_cleanup", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void CacheCleanup(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int CacheCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_cache_keys", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeCacheKeys(long h, out int outLen);

    internal static string[] CacheKeys(long h)
    {
        var ptr = NativeCacheKeys(h, out var n);
        return TakeStrings(ptr, n);
    }

    // ── Timeline ───────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long TimelineCreate();

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void TimelineFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void TimelineClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_add", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineAdd(long h, long key, double valToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_get", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineGet(long h, long key, out double valToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_contains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineContains(long h, long key);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_remove", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineRemove(long h, long key);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_min", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineMin(long h, out long key, out double valToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_max", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelineMax(long h, out long key, out double valToken);

    [DllImport(Lib, EntryPoint = "gmb_colf_timeline_pairs", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int TimelinePairs(long h, long lo, long hi,
        [Out] long[] keys, [Out] double[] vals, int cap);

    // ── OrderedSet ─────────────────────────────────────────────────────────
    [DllImport(Lib, EntryPoint = "gmb_colf_set_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long SetCreate();

    [DllImport(Lib, EntryPoint = "gmb_colf_set_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_set_clear", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void SetClear(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_set_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SetCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_set_add", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SetAdd(long h, double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_set_contains", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SetContains(long h, double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_set_remove", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SetRemove(long h, double token);

    [DllImport(Lib, EntryPoint = "gmb_colf_set_tokens", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int SetTokens(long h, [Out] double[] tokens, int cap);

    // ── Graph ──────────────────────────────────────────────────────────────
    [StructLayout(LayoutKind.Sequential)]
    internal struct GraphNamed
    {
        public IntPtr Node;
        public double Value;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct GraphEdge
    {
        public IntPtr From;
        public IntPtr To;
        public double Weight;
    }

    [StructLayout(LayoutKind.Sequential)]
    internal struct GraphComp
    {
        public IntPtr Node;
        public int Component;
    }

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_create", CallingConvention = CallingConvention.Cdecl)]
    internal static extern long GraphCreate();

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_free", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void GraphFree(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_node_count", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphNodeCount(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_add_node", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphAddNode(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_add_edge", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphAddEdge(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to, double weight);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_remove_node", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphRemoveNode(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_remove_edge", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphRemoveEdge(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_has_node", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphHasNode(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_has_edge", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphHasEdge(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_get_edge_weight", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphGetEdgeWeight(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to, out double weight);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_get_indegree", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphGetInDegree(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_get_outdegree", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphGetOutDegree(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_get_degree", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphGetDegree(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_nodes", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphNodes(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_bfs", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphBfs(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string start, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_dfs", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphDfs(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string start, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_shortest_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphShortestPath(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_dijkstra_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphDijkstraPath(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_find_path", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphFindPath(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string strategy, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_astar", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphAStar(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string from,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string to,
        IntPtr heur, IntPtr ctx, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_neighbors", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphNeighbors(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string node, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_dijkstra", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphDijkstra(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string start, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_pagerank", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphPageRank(long h, double damping, int iterations, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_bellman", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphBellman(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string start, out int hasNegCycle, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_connected_components", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphConnectedComponents(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_components_sorted", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphComponentsSorted(long h, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_scc", CallingConvention = CallingConvention.Cdecl)]
    internal static extern IntPtr NativeGraphScc(long h, out int outCount);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_toposort", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphToposort(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_has_cycle", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphHasCycle(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_is_bipartite", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphIsBipartite(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_closeness", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GraphCloseness(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_betweenness", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphBetweenness(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_diameter", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GraphDiameter(long h);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_eccentricity", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GraphEccentricity(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_clustering", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GraphClustering(long h, [MarshalAs(UnmanagedType.LPUTF8Str)] string node);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_edges", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphEdges(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_mst", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphMst(long h, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_maxflow", CallingConvention = CallingConvention.Cdecl)]
    internal static extern double GraphMaxFlow(long h,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string source,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string sink);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_louvain", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr NativeGraphLouvain(long h, double resolution, out int outLen);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_floyd", CallingConvention = CallingConvention.Cdecl)]
    internal static extern int GraphFloyd(long h, [Out] double[]? outBuf, int cap);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_free_named", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void GraphFreeNamed(IntPtr arr, int n);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_free_comps", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void GraphFreeComps(IntPtr arr, int n);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_free_edges", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void GraphFreeEdges(IntPtr arr, int n);

    [DllImport(Lib, EntryPoint = "gmb_colf_graph_free_scc", CallingConvention = CallingConvention.Cdecl)]
    internal static extern void GraphFreeScc(IntPtr arr, int count);

    [DllImport(Lib, EntryPoint = "gmb_colf_error_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern IntPtr p_error_text(int kind, int a, int b,
        [MarshalAs(UnmanagedType.LPUTF8Str)] string? s);
    [DllImport(Lib, EntryPoint = "gmb_colf_free_text", CallingConvention = CallingConvention.Cdecl)]
    private static extern void p_free_text(IntPtr p);

    internal static string ErrorText(int kind, int a = 0, int b = 0, string? s = null)
    {
        var p = p_error_text(kind, a, b, s);
        if (p == IntPtr.Zero) return string.Empty;
        try { return Marshal.PtrToStringUTF8(p) ?? string.Empty; }
        finally { p_free_text(p); }
    }

    internal static IntPtr GraphNodesPtr(long h, out int n) => NativeGraphNodes(h, out n);
    internal static IntPtr GraphBfsPtr(long h, string start, out int n) => NativeGraphBfs(h, start, out n);
    internal static IntPtr GraphDfsPtr(long h, string start, out int n) => NativeGraphDfs(h, start, out n);
    internal static IntPtr GraphShortestPtr(long h, string from, string to, out int n)
        => NativeGraphShortestPath(h, from, to, out n);
    internal static IntPtr GraphDijkstraPathPtr(long h, string from, string to, out int n)
        => NativeGraphDijkstraPath(h, from, to, out n);
    internal static IntPtr GraphFindPathPtr(long h, string from, string to, string strategy, out int n)
        => NativeGraphFindPath(h, from, to, strategy, out n);
    internal static IntPtr GraphAStarPtr(long h, string from, string to, IntPtr heur, IntPtr ctx, out int n)
        => NativeGraphAStar(h, from, to, heur, ctx, out n);
    internal static IntPtr GraphNeighborsPtr(long h, string node, out int n)
        => NativeGraphNeighbors(h, node, out n);
    internal static IntPtr GraphDijkstraPtr(long h, string start, out int n)
        => NativeGraphDijkstra(h, start, out n);
    internal static IntPtr GraphPageRankPtr(long h, double damping, int iterations, out int n)
        => NativeGraphPageRank(h, damping, iterations, out n);
    internal static IntPtr GraphBellmanPtr(long h, string start, out int hasNeg, out int n)
        => NativeGraphBellman(h, start, out hasNeg, out n);
    internal static IntPtr GraphComponentsPtr(long h, out int n)
        => NativeGraphConnectedComponents(h, out n);
    internal static IntPtr GraphComponentsSortedPtr(long h, out int n)
        => NativeGraphComponentsSorted(h, out n);
    internal static IntPtr GraphToposortPtr(long h, out int n)
        => NativeGraphToposort(h, out n);
    internal static IntPtr GraphBetweennessPtr(long h, out int n)
        => NativeGraphBetweenness(h, out n);
    internal static IntPtr GraphEdgesPtr(long h, out int n)
        => NativeGraphEdges(h, out n);
    internal static IntPtr GraphMstPtr(long h, out int n)
        => NativeGraphMst(h, out n);
    internal static IntPtr GraphLouvainPtr(long h, double resolution, out int n)
        => NativeGraphLouvain(h, resolution, out n);

    internal static string[] TakeStrings(IntPtr arr, int n)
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
