// FILE: tests/GMBASIC.IlBackend.Tests/CollectionsCBackedTests.cs
// Verifica le collezioni CommonLib non generiche portate sul runtime C via
// gmb_collections_flat: HyperLogLog (gmb_hll_*), Trie (gmb_coll_trie_*),
// SparseSet (gmb_sparseset_*).
using Xunit;

namespace Basic.IlBackend.Tests;

public class CollectionsCBackedTests
{
    [Fact]
    public void HyperLogLog_Uses_C_Kernel()
    {
        var h = new CommonLib.Collections.HyperLogLog();
        Assert.Equal(14, h.Precision());
        Assert.True(Math.Abs(h.Error() - 0.008125) <= 0.000001);
        Assert.Equal(0.0, h.Count());
        h.Add("a"); h.Add("b"); h.Add("a");
        Assert.Equal(2.0, h.Count());

        var hn = new CommonLib.Collections.HyperLogLog();
        hn.Add(1); hn.Add(1.0); hn.Add(2);
        Assert.Equal(2.0, hn.Count());

        var hs = new CommonLib.Collections.HyperLogLog();
        hs.Add(1); hs.Add("1");
        Assert.Equal(2.0, hs.Count());

        var blob = h.Serialize();
        var h2 = new CommonLib.Collections.HyperLogLog();
        h2.Load(blob);
        Assert.Equal(2.0, h2.Count());
        var shortLoad = Assert.Throws<ArgumentException>(() => h2.Load("bad"));
        Assert.StartsWith("HLL.Load: dati troppo corti o non validi.", shortLoad.Message);
        var hashLoad = Assert.Throws<ArgumentException>(() =>
            h2.Load("GMBHLL1" + (char)CommonLib.Collections.HyperLogLog.DefaultPrecision + (char)99 +
                   new string('\0', 1 << CommonLib.Collections.HyperLogLog.DefaultPrecision)));
        Assert.StartsWith("HLL.Load: hash id diverso (formato incompatibile).", hashLoad.Message);
        var precLoad = Assert.Throws<ArgumentException>(() =>
            h2.Load("GMBHLL1" + (char)10 + (char)1 +
                   new string('\0', 1 << CommonLib.Collections.HyperLogLog.DefaultPrecision)));
        Assert.StartsWith("HLL.Load: precisione 10 diversa da quella dello sketch (14).", precLoad.Message);
        h2.Clear();
        Assert.Equal(0.0, h2.Count());

        var big = new CommonLib.Collections.HyperLogLog();
        for (var i = 1; i <= 10000; i++) big.Add(i);
        Assert.Equal(9973.0, big.Count());

        var s1 = new CommonLib.Collections.HyperLogLog();
        var s2 = new CommonLib.Collections.HyperLogLog();
        for (var i = 1; i <= 5000; i++) s1.Add(i);
        for (var i = 5001; i <= 10000; i++) s2.Add(i);
        s1.Merge(s2);
        Assert.Equal(9973.0, s1.Count());
        Assert.True(CommonLib.Collections.HyperLogLog.HashBytes([1, 2, 3]) != 0);
        var mergeErr = Assert.Throws<ArgumentException>(() =>
            new CommonLib.Collections.HyperLogLog(14).Merge(new CommonLib.Collections.HyperLogLog(10)));
        Assert.StartsWith("HLL.Merge: precisioni diverse (14 vs 10). Servono sketch con lo stesso p.", mergeErr.Message);
    }

    [Fact]
    public void Trie_Uses_C_Kernel()
    {
        var t = new CommonLib.Collections.Trie();
        Assert.True(t.Add("car"));
        Assert.False(t.Add("car"));
        Assert.False(t.Add(""));
        Assert.False(t.Contains(""));
        Assert.False(t.Remove(""));
        Assert.True(t.StartsWith(""));
        t.Add("cat");
        t.Add("dog");
        Assert.Equal(3, t.Count);
        Assert.Equal(["car", "cat", "dog"], t.Words);
        Assert.True(t.Contains("car"));
        Assert.False(t.Contains("ca"));
        Assert.True(t.StartsWith("ca"));
        Assert.True(t.StartsWith("do"));
        Assert.False(t.StartsWith("zz"));
        t.Add("dot");
        Assert.True(t.StartsWith("dot"));
        Assert.Equal(["car", "cat"], t.FindAllWordsWithPrefix("ca").ToArray());
        Assert.Equal(["car", "cat", "dog", "dot"], t.GetAllWords().ToArray());
        Assert.True(t.Remove("dog"));
        Assert.False(t.Remove("dog"));
        Assert.Equal(3, t.Count);
        Assert.Equal(["car", "cat", "dot"], t.Words);

        var u = new CommonLib.Collections.Trie();
        Assert.True(u.Add("Café-1"));
        Assert.True(u.Add("café-1"));
        Assert.Equal(2, u.Count);
        Assert.True(u.Contains("Café-1"));
        Assert.False(u.Contains("CAFÉ-1"));
        Assert.Equal(["Café-1"], u.FindAllWordsWithPrefix("Ca").ToArray());

        t.Clear();
        Assert.Equal(0, t.Count);
        Assert.True(t.StartsWith(""));
        Assert.False(t.StartsWith("ca"));
        Assert.Empty(t.Words);
    }

    [Fact]
    public void SparseSet_Uses_C_Kernel()
    {
        var badMax = Assert.Throws<ArgumentOutOfRangeException>(() => new CommonLib.Collections.SparseSet(-1, 10));
        Assert.StartsWith("Il valore massimo non può essere negativo.", badMax.Message);
        var badCap = Assert.Throws<ArgumentOutOfRangeException>(() => new CommonLib.Collections.SparseSet(10, -1));
        Assert.StartsWith("La capacità non può essere negativa.", badCap.Message);

        var s = new CommonLib.Collections.SparseSet(1000, 3);
        Assert.Equal(0, s.Count);
        Assert.Equal(3, s.Capacity);
        s.Add(100); s.Add(500); s.Add(999);
        s.Add(500);
        Assert.Equal(3, s.Count);
        Assert.True(s.HasItem(500));
        Assert.False(s.HasItem(501));
        Assert.False(s.HasItem(-1));
        Assert.False(s.HasItem(1001));
        var outLow = Assert.Throws<InvalidOperationException>(() => s.Add(-1));
        Assert.StartsWith("Il valore -1 è fuori dall'intervallo consentito [0, 1000].", outLow.Message);
        Assert.Throws<InvalidOperationException>(() => s.Add(1001));
        var full = Assert.Throws<InvalidOperationException>(() => s.Add(1));
        Assert.StartsWith("Lo Sparse Set ha raggiunto la sua capacità massima.", full.Message);
        Assert.True(s.Remove(100));
        Assert.False(s.Remove(100));
        Assert.Equal(2, s.Count);
        Assert.Equal([999, 500], s.ToArray());
        Assert.Throws<InvalidOperationException>(() => s.Remove(-1));
        s.Clear();
        Assert.Equal(0, s.Count);
    }

    [Fact]
    public void BinaryIndexedTree_Uses_C_Kernel()
    {
        var bit = new CommonLib.Collections.BinaryIndexedTree<double>([1.0, 2.0, 3.0, 4.0, 5.0]);
        Assert.Equal(5, bit.Count);
        Assert.Equal(6.0, bit.Query(2));
        Assert.Equal(9.0, bit.QueryRange(1, 3));
        Assert.Equal(6.0, bit.QueryRange(0, 2));
        Assert.Equal(0.0, bit.QueryRange(0, 10));
        bit.Update(1, 10.0);
        bit.Update(-1, 999.0);
        bit.Update(5, 999.0);
        Assert.Equal(19.0, bit.QueryRange(1, 3));
        Assert.Equal(0.0, bit.Query(-1));
        Assert.Equal(0.0, bit.Query(5));
        Assert.Equal(0.0, bit.QueryRange(3, 1));
        var empty = new CommonLib.Collections.BinaryIndexedTree<double>([]);
        Assert.Equal(0, empty.Count);
        Assert.Equal(0.0, empty.Query(0));
        Assert.Equal(0.0, empty.QueryRange(0, 2));
    }

    [Fact]
    public void ConsistentHash_Uses_C_Kernel()
    {
        var ring = new CommonLib.Collections.ConsistentHash<string>(
            ["s1", "s2", "s3"], 100);
        Assert.Equal("s3", ring.GetNode("user:123"));
        ring.AddNode("s4");
        Assert.Equal("s3", ring.GetNode("user:123"));
        ring.RemoveNode("s4");
        Assert.Equal("s3", ring.GetNode("user:123"));
        var removeErr = Assert.Throws<ArgumentException>(() => ring.RemoveNode("s4"));
        Assert.StartsWith("Impossibile rimuovere un nodo che non è mai stato aggiunto.", removeErr.Message);
        var noNodes = Assert.Throws<InvalidOperationException>(() =>
            new CommonLib.Collections.ConsistentHash<string>([], 100).GetNode("x"));
        Assert.StartsWith("L'anello di hashing non contiene nodi.", noNodes.Message);
    }

    [Fact]
    public void CircularQueue_Uses_C_Kernel()
    {
        var qCap = Assert.Throws<ArgumentException>(() => new CommonLib.Collections.CircularQueue<int>(0));
        Assert.StartsWith("La capacità deve essere maggiore di 0.", qCap.Message);
        Assert.Throws<ArgumentException>(() => new CommonLib.Collections.CircularQueue<int>(-1));
        var q = new CommonLib.Collections.CircularQueue<string>(3);
        Assert.Equal(3, q.Capacity);
        Assert.Equal(0, q.Count);
        q.Enqueue("A"); q.Enqueue("B"); q.Enqueue("C");
        Assert.Equal(3, q.Count);
        Assert.Equal("A", q.Peek());
        q.Enqueue("D");
        Assert.Equal(["B", "C", "D"], q.ToArray());
        Assert.Equal("B", q.Dequeue());
        Assert.Equal(2, q.Count);
        Assert.Equal(["C", "D"], q.ToArray());
        q.Clear();
        Assert.Equal(0, q.Count);
        var qEmpty = Assert.Throws<InvalidOperationException>(() => q.Dequeue());
        Assert.StartsWith("La coda è vuota.", qEmpty.Message);
        Assert.Throws<InvalidOperationException>(() => q.Peek());

        var nullable = new CommonLib.Collections.CircularQueue<object?>(2);
        nullable.Enqueue(null);
        Assert.Null(nullable.Peek());
        Assert.Single(nullable);
    }

    [Fact]
    public void BinaryHeap_Uses_C_Kernel()
    {
        var min = new CommonLib.Collections.BinaryHeap<double>(Comparer<double>.Default);
        min.Add(30); min.Add(10); min.Add(20);
        Assert.Equal(3, min.Count);
        Assert.Equal(10.0, min.Peek());
        Assert.Equal([10.0, 30.0, 20.0], min.ToArray());
        Assert.Equal(10.0, min.Extract());
        Assert.Equal([20.0, 30.0], min.ToArray());
        Assert.Equal(20.0, min.Peek());
        var heapPeek = Assert.Throws<InvalidOperationException>(() => new CommonLib.Collections.BinaryHeap<double>(
            Comparer<double>.Default).Peek());
        Assert.StartsWith("L'heap è vuoto.", heapPeek.Message);
        Assert.Throws<InvalidOperationException>(() => new CommonLib.Collections.BinaryHeap<double>(
            Comparer<double>.Default).Extract());

        var max = new CommonLib.Collections.BinaryHeap<double>(
            Comparer<double>.Create((a, b) => b.CompareTo(a)));
        max.Add(1); max.Add(5); max.Add(3);
        Assert.Equal(5.0, max.Peek());
        Assert.Equal(5.0, max.Extract());
        Assert.Equal(3.0, max.Peek());

        var byLength = new CommonLib.Collections.BinaryHeap<string>(
            Comparer<string>.Create((a, b) => a.Length.CompareTo(b.Length)));
        byLength.Add("bbb"); byLength.Add("a"); byLength.Add("cc");
        Assert.Equal("a", byLength.Peek());
        byLength.Clear();
        Assert.Equal(0, byLength.Count);
    }

    [Fact]
    public void OrderedSet_Uses_C_Kernel()
    {
        var set = new CommonLib.Collections.OrderedSet();
        Assert.True(set.Add("b"));
        Assert.False(set.Add("b"));
        Assert.True(set.Add("a"));
        Assert.True(set.Add(null));
        Assert.True(set.Add(1));
        Assert.True(set.Add(1.0));
        Assert.Equal(5, set.Count);
        Assert.Equal(["b", "a", null, 1, 1.0], set.ToList());
        Assert.True(set.Contains("a"));
        Assert.True(set.Contains(null));
        Assert.False(set.Contains("z"));
        Assert.True(set.Remove("a"));
        Assert.False(set.Remove("a"));
        Assert.Equal(["b", null, 1, 1.0], set.ToList());
        set.Clear();
        Assert.Equal(0, set.Count);
        Assert.Empty(set.ToList());
    }

    [Fact]
    public void Timeline_Uses_C_Kernel()
    {
        var t = new CommonLib.Collections.Timeline<string>();
        var d1 = new DateTimeOffset(2023, 1, 10, 0, 0, 0, TimeSpan.FromHours(2));
        var d2 = new DateTimeOffset(2023, 1, 20, 0, 0, 0, TimeSpan.Zero);
        t.Add(d2, "B");
        t.Add(d1, "A");
        Assert.Equal(2, t.Count);
        Assert.True(t.Contains(d1));
        Assert.True(t.TryGetValue(d2, out var v2));
        Assert.Equal("B", v2);
        Assert.Equal("A", t.First().Value);
        Assert.Equal(d1, t.First().Key);
        Assert.Equal("B", t.Last().Value);
        t.Add(d1, "C");
        Assert.Equal(2, t.Count);
        Assert.Equal("C", t.First().Value);
        var range = t.GetRange(new DateTimeOffset(2023, 1, 1, 0, 0, 0, TimeSpan.Zero),
            new DateTimeOffset(2023, 1, 31, 0, 0, 0, TimeSpan.Zero)).ToList();
        Assert.Equal(2, range.Count);
        Assert.Equal("C", range[0].Value);
        Assert.Equal("B", range[1].Value);
        Assert.True(t.Remove(d1));
        Assert.False(t.Remove(d1));
        Assert.Equal(1, t.Count);
        t.Clear();
        Assert.Equal(0, t.Count);
        var timelineEmpty = Assert.Throws<InvalidOperationException>(() => t.First());
        Assert.StartsWith("La timeline è vuota.", timelineEmpty.Message);
    }

    [Fact]
    public void Cache_Uses_C_Kernel()
    {
        var c = new CommonLib.Collections.Cache<string, int>(capacity: 2);
        c.Set("k1", 1);
        c.Set("k2", 2);
        Assert.Equal(2, c.Count);
        c.Set("k3", 3);
        Assert.Equal(2, c.Count);
        Assert.False(c.TryGetValue("k1", out _));
        Assert.True(c.TryGetValue("k2", out var v2));
        Assert.Equal(2, v2);
        Assert.True(c.TryGetValue("k3", out var v3));
        Assert.Equal(3, v3);
        c.Set("expired", 9, TimeSpan.Zero);
        Assert.False(c.TryGetValue("expired", out _));
        Assert.False(c.Remove("k2"));
        Assert.True(c.Remove("k3"));
        Assert.False(c.TryGetValue("k3", out _));
        Assert.Empty(c.ToList());
        c.Dispose();
        c.Clear();
        Assert.Equal(0, c.Count);

        var c2 = new CommonLib.Collections.Cache<string, int>(capacity: 2);
        c2.Set("ttl", 7, TimeSpan.FromMilliseconds(30));
        Assert.True(c2.TryGetValue("ttl", out var tv));
        Assert.Equal(7, tv);
        System.Threading.Thread.Sleep(80);
        Assert.False(c2.TryGetValue("ttl", out _));
        c2.Dispose();
    }

    [Fact]
    public void RedBlackTree_Uses_C_Kernel()
    {
        var t = new CommonLib.Collections.RedBlackTree<int, string>();
        Assert.False(((CommonLib.Collections.IKeyValueIndexable)t).TryGetMin(out _, out _));
        t.Add(2, "due");
        t.Add(1, "uno");
        t.Add(3, "tre");
        t.Add(2, "DUE");
        Assert.Equal(3, t.Count);
        Assert.True(t.ContainsKey(2));
        Assert.True(t.TryGetValue(2, out var v));
        Assert.Equal("DUE", v);
        Assert.False(t.TryGetValue(9, out _));
        Assert.Equal([1, 2, 3], t.InOrderTraversal().Select(kv => kv.Key).ToArray());
        var kvi = (CommonLib.Collections.IKeyValueIndexable)t;
        Assert.True(kvi.TryGetMin(out var minKey, out var minVal));
        Assert.Equal(1, minKey);
        Assert.Equal("uno", minVal);
        Assert.True(kvi.TryGetMax(out var maxKey, out var maxVal));
        Assert.Equal(3, maxKey);
        Assert.Equal("tre", maxVal);
        Assert.True(t.Remove(2));
        Assert.False(t.Remove(2));
        Assert.Equal([1, 3], t.InOrderTraversal().Select(kv => kv.Key).ToArray());
        t.Clear();
        Assert.Equal(0, t.Count);
    }

    [Fact]
    public void BPlusTree_Uses_C_Kernel()
    {
        Assert.Throws<ArgumentException>(() => new CommonLib.Collections.BPlusTree<string, int>(2));
        var t = new CommonLib.Collections.BPlusTree<string, int>(3);
        t.Add("zulu", 30);
        t.Add("alpha", 10);
        t.Add("bravo", 20);
        t.Add("bravo", 25);
        Assert.Equal(3, t.Count);
        Assert.True(t.TryGetMin(out var minKey, out var minVal));
        Assert.Equal("alpha", minKey);
        Assert.Equal(10, minVal);
        Assert.True(t.TryGetMax(out var maxKey, out var maxVal));
        Assert.Equal("zulu", maxKey);
        Assert.Equal(30, maxVal);
        Assert.True(t.TryGetValue("bravo", out var bv));
        Assert.Equal(25, bv);
        Assert.Equal(["alpha", "bravo", "zulu"], t.Select(kv => kv.Key).ToArray());
        Assert.True(t.Delete("bravo"));
        Assert.False(t.Delete("bravo"));
        Assert.Equal(2, t.Count);
        t.Clear();
        Assert.Equal(0, t.Count);

        var ci = new CommonLib.Collections.BPlusTree<string, int>(3, StringComparer.OrdinalIgnoreCase);
        ci.Add("A", 1);
        ci.Add("a", 2);
        Assert.Equal(1, ci.Count);
        Assert.True(ci.TryGetValue("a", out var cv));
        Assert.Equal(2, cv);
        Assert.True(ci.TryGetMin(out var ck, out _));
        Assert.Equal("A", ck);
    }

    [Fact]
    public void Graph_Uses_C_Kernel_And_Heuristic()
    {
        var g = new CommonLib.Collections.Graph<string>();
        foreach (var n in new[] { "a", "b", "c", "d", "e" }) g.AddNode(n);
        g.AddEdge("a", "b", 1); g.AddEdge("a", "c", 2);
        g.AddEdge("b", "d", 3); g.AddEdge("c", "d", 1); g.AddEdge("d", "e", 2);
        Assert.Equal(["a", "b", "d", "e"], g.ShortestPath("a", "e"));
        Assert.Equal(["a", "c", "d", "e"], g.DijkstraPath("a", "e"));
        Assert.Equal(["a", "c", "d", "e"], g.AStar("a", "e", (_, _) => 0));
        Assert.Equal(5.0, g.FloydWarshall()["a"]["e"]);
        Assert.Equal(5.0, g.Diameter());
        Assert.Equal(3.0, g.Eccentricity("a"));
        Assert.True(g.HasCycle() is false);
        var dj = g.Dijkstra("a");
        Assert.Equal(0.0, dj["a"]);
        Assert.Equal(5.0, dj["e"]);
        var (bf, neg) = g.BellmanFord("a");
        Assert.False(neg);
        Assert.Equal(5.0, bf["e"]);
    }
}
