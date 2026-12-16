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
        Assert.Throws<ArgumentException>(() =>
            new CommonLib.Collections.HyperLogLog(14).Merge(new CommonLib.Collections.HyperLogLog(10)));
    }

    [Fact]
    public void Trie_Uses_C_Kernel()
    {
        var t = new CommonLib.Collections.Trie();
        Assert.True(t.Add("car"));
        Assert.False(t.Add("car"));
        Assert.False(t.Add(""));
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
        Assert.False(t.StartsWith("ca"));
        Assert.Empty(t.Words);
    }

    [Fact]
    public void SparseSet_Uses_C_Kernel()
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => new CommonLib.Collections.SparseSet(-1, 10));
        Assert.Throws<ArgumentOutOfRangeException>(() => new CommonLib.Collections.SparseSet(10, -1));

        var s = new CommonLib.Collections.SparseSet(1000, 3);
        Assert.Equal(0, s.Count);
        Assert.Equal(3, s.Capacity);
        s.Add(100); s.Add(500); s.Add(999);
        s.Add(500);
        Assert.Equal(3, s.Count);
        Assert.True(s.HasItem(500));
        Assert.False(s.HasItem(501));
        Assert.Throws<InvalidOperationException>(() => s.Add(1001));
        Assert.Throws<InvalidOperationException>(() => s.Add(1));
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
        bit.Update(1, 10.0);
        Assert.Equal(19.0, bit.QueryRange(1, 3));
        Assert.Equal(0.0, bit.Query(-1));
        Assert.Equal(0.0, bit.Query(5));
        Assert.Equal(0.0, bit.QueryRange(3, 1));
        var empty = new CommonLib.Collections.BinaryIndexedTree<double>([]);
        Assert.Equal(0, empty.Count);
        Assert.Equal(0.0, empty.Query(0));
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
        Assert.Throws<ArgumentException>(() => ring.RemoveNode("s4"));
        Assert.Throws<InvalidOperationException>(() =>
            new CommonLib.Collections.ConsistentHash<string>([], 100).GetNode("x"));
    }

    [Fact]
    public void CircularQueue_Uses_C_Kernel()
    {
        Assert.Throws<ArgumentException>(() => new CommonLib.Collections.CircularQueue<int>(0));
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
        Assert.Throws<InvalidOperationException>(() => q.Dequeue());
        Assert.Throws<InvalidOperationException>(() => q.Peek());

        var nullable = new CommonLib.Collections.CircularQueue<object?>(2);
        nullable.Enqueue(null);
        Assert.Null(nullable.Peek());
        Assert.Single(nullable);
    }
}
