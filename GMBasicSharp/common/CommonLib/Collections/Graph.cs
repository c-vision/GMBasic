// FILE: Interpreter.Gpm.Collections.Graph.cs
// Graph<TNode> — wrapper managed del grafo condiviso C (`gmb_graph_*`, `gmb_graph_alg.c`).
// Tutti gli algoritmi (BFS/DFS/Dijkstra/PageRank/Louvain/SCC/MST/MaxFlow/... ) vivono
// nel runtime C; qui restano l'API pubblica CommonLib e la mappa TNode↔id stringa.

using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.ExceptionServices;
using System.Runtime.InteropServices;

namespace CommonLib.Collections;

public class Graph<TNode> where TNode : notnull
{
    private sealed class HeuristicState : IGraphHeuristicState
    {
        private readonly Dictionary<string, TNode> _idToNode;
        private readonly Func<TNode, TNode, double> _heuristic;
        public Exception? Error { get; set; }

        public HeuristicState(Dictionary<string, TNode> idToNode, Func<TNode, TNode, double> heuristic)
        {
            _idToNode = idToNode;
            _heuristic = heuristic;
        }

        public double Heuristic(string node, string target)
            => _heuristic(_idToNode[node], _idToNode[target]);
    }

    private readonly long _handle;
    private readonly Dictionary<TNode, string> _nodeToId = new();
    private readonly Dictionary<string, TNode> _idToNode = new();
    private long _nextId = 1;

    public int NodeCount => _handle == 0 ? 0 : CollectionsNative.GraphNodeCount(_handle);

    public Graph()
    {
        _handle = CollectionsNative.GraphCreate();
        if (_handle < 0)
            throw new InvalidOperationException("Graph: il runtime C non ha allocato il grafo.");
    }

    ~Graph()
    {
        if (_handle != 0) CollectionsNative.GraphFree(_handle);
    }

    public bool AddNode(TNode node)
    {
        if (_nodeToId.ContainsKey(node)) return false;
        var id = "n" + _nextId++;
        if (CollectionsNative.GraphAddNode(_handle, id) == 0) return false;
        _nodeToId[node] = id;
        _idToNode[id] = node;
        return true;
    }

    public void AddEdge(TNode from, TNode to, double weight)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid))
            throw new ArgumentException("Entrambi i nodi devono esistere nel grafo per poter aggiungere un arco.");
        CollectionsNative.GraphAddEdge(_handle, fid, tid, weight);
    }

    public bool RemoveNode(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return false;
        if (CollectionsNative.GraphRemoveNode(_handle, id) == 0) return false;
        _nodeToId.Remove(node);
        _idToNode.Remove(id);
        return true;
    }

    public bool RemoveEdge(TNode from, TNode to)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid)) return false;
        return CollectionsNative.GraphRemoveEdge(_handle, fid, tid) != 0;
    }

    public bool HasNode(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return false;
        return CollectionsNative.GraphHasNode(_handle, id) != 0;
    }

    public bool HasEdge(TNode from, TNode to)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid)) return false;
        return CollectionsNative.GraphHasEdge(_handle, fid, tid) != 0;
    }

    public bool TryGetEdgeWeight(TNode from, TNode to, out double weight)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid))
        {
            weight = 0;
            return false;
        }
        return CollectionsNative.GraphGetEdgeWeight(_handle, fid, tid, out weight) != 0;
    }

    public int GetInDegree(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return -1;
        return CollectionsNative.GraphGetInDegree(_handle, id);
    }

    public IEnumerable<TNode> Nodes => GetNodes();

    private List<TNode> GetNodes()
    {
        var ptr = CollectionsNative.GraphNodesPtr(_handle, out var n);
        return DecodePath(ptr, n);
    }

    public IEnumerable<KeyValuePair<TNode, double>> GetNeighbors(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id))
            return Enumerable.Empty<KeyValuePair<TNode, double>>();
        var ptr = CollectionsNative.GraphNeighborsPtr(_handle, id, out var n);
        var raw = ReadNamed(ptr, n);
        var result = new List<KeyValuePair<TNode, double>>(raw.Count);
        foreach (var (nid, w) in raw)
            if (_idToNode.TryGetValue(nid, out var nd)) result.Add(new KeyValuePair<TNode, double>(nd, w));
        return result;
    }

    public IEnumerable<TNode> Bfs(TNode startNode)
    {
        if (!_nodeToId.TryGetValue(startNode, out var id)) return [];
        var ptr = CollectionsNative.GraphBfsPtr(_handle, id, out var n);
        return DecodePath(ptr, n);
    }

    public IEnumerable<TNode> Dfs(TNode startNode)
    {
        if (!_nodeToId.TryGetValue(startNode, out var id)) return [];
        var ptr = CollectionsNative.GraphDfsPtr(_handle, id, out var n);
        return DecodePath(ptr, n);
    }

    public Dictionary<TNode, double> Dijkstra(TNode startNode)
    {
        if (!_nodeToId.TryGetValue(startNode, out var startId))
            throw new ArgumentException("Il nodo di partenza non esiste nel grafo.");
        var result = new Dictionary<TNode, double>();
        foreach (var node in GetNodes()) result[node] = double.PositiveInfinity;
        var ptr = CollectionsNative.GraphDijkstraPtr(_handle, startId, out var n);
        var raw = ReadNamed(ptr, n);
        foreach (var (nid, dist) in raw)
            if (_idToNode.TryGetValue(nid, out var node)) result[node] = dist;
        return result;
    }

    public int GetOutDegree(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return -1;
        return CollectionsNative.GraphGetOutDegree(_handle, id);
    }

    public int GetDegree(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return -1;
        return CollectionsNative.GraphGetDegree(_handle, id);
    }

    public List<TNode> ShortestPath(TNode from, TNode to)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid)) return [];
        var ptr = CollectionsNative.GraphShortestPtr(_handle, fid, tid, out var n);
        return DecodePath(ptr, n);
    }

    public List<TNode> DijkstraPath(TNode from, TNode to)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid)) return [];
        var ptr = CollectionsNative.GraphDijkstraPathPtr(_handle, fid, tid, out var n);
        return DecodePath(ptr, n);
    }

    public (Dictionary<TNode, double> Distances, bool HasNegativeCycle) BellmanFord(TNode start)
    {
        var dist = new Dictionary<TNode, double>();
        foreach (var node in GetNodes()) dist[node] = double.PositiveInfinity;
        if (!_nodeToId.TryGetValue(start, out var sid)) return (dist, false);
        var ptr = CollectionsNative.GraphBellmanPtr(_handle, sid, out var neg, out var n);
        var raw = ReadNamed(ptr, n);
        foreach (var (nid, d) in raw)
            if (_idToNode.TryGetValue(nid, out var node)) dist[node] = d;
        return (dist, neg != 0);
    }

    public Dictionary<TNode, Dictionary<TNode, double>> FloydWarshall()
    {
        var nodes = GetNodes();
        var n = nodes.Count;
        var result = new Dictionary<TNode, Dictionary<TNode, double>>();
        if (n == 0) return result;
        var matrix = new double[n * n];
        if (CollectionsNative.GraphFloyd(_handle, matrix, matrix.Length) < 0)
            throw new InvalidOperationException("Graph.FloydWarshall: kernel C non disponibile.");
        for (var i = 0; i < n; i++)
        {
            var row = new Dictionary<TNode, double>(n);
            for (var j = 0; j < n; j++) row[nodes[j]] = matrix[i * n + j];
            result[nodes[i]] = row;
        }
        return result;
    }

    public List<TNode> FindPath(TNode from, TNode to, string strategy)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid)) return [];
        var s = (strategy ?? "").ToLowerInvariant();
        var ptr = CollectionsNative.GraphFindPathPtr(_handle, fid, tid, s, out var n);
        return DecodePath(ptr, n);
    }

    public List<TNode> AStar(TNode from, TNode to, Func<TNode, TNode, double>? heuristic = null)
    {
        if (!_nodeToId.TryGetValue(from, out var fid) || !_nodeToId.TryGetValue(to, out var tid)) return [];
        if (heuristic is null)
        {
            var ptr = CollectionsNative.GraphAStarPtr(_handle, fid, tid, IntPtr.Zero, IntPtr.Zero, out var n);
            return DecodePath(ptr, n);
        }
        var state = new HeuristicState(_idToNode, heuristic);
        var ctx = GCHandle.Alloc(state);
        try
        {
            var ptr = CollectionsNative.GraphAStarPtr(_handle, fid, tid,
                NativeCallbacks.GraphHeuristicPointer, GCHandle.ToIntPtr(ctx), out var n);
            if (state.Error is { } ex)
            {
                state.Error = null;
                ExceptionDispatchInfo.Capture(ex).Throw();
            }
            return DecodePath(ptr, n);
        }
        finally { ctx.Free(); }
    }

    public List<List<TNode>> ConnectedComponents()
    {
        var ptr = CollectionsNative.GraphComponentsSortedPtr(_handle, out var count);
        var result = new List<List<TNode>>();
        if (ptr == IntPtr.Zero || count <= 0)
        {
            if (ptr != IntPtr.Zero) CollectionsNative.GraphFreeScc(ptr, count > 0 ? count : 0);
            return result;
        }
        try
        {
            for (var i = 0; i < count; i++)
            {
                var inner = Marshal.ReadIntPtr(ptr, i * IntPtr.Size);
                var comp = new List<TNode>();
                if (inner != IntPtr.Zero)
                {
                    for (var j = 0; ; j++)
                    {
                        var sp = Marshal.ReadIntPtr(inner, j * IntPtr.Size);
                        if (sp == IntPtr.Zero) break;
                        var id = Marshal.PtrToStringUTF8(sp) ?? "";
                        if (_idToNode.TryGetValue(id, out var node)) comp.Add(node);
                    }
                }
                result.Add(comp);
            }
        }
        finally { CollectionsNative.GraphFreeScc(ptr, count); }
        return result;
    }

    public List<List<TNode>> StronglyConnectedComponents()
    {
        var arr = CollectionsNative.NativeGraphScc(_handle, out var count);

        var result = new List<List<TNode>>();
        if (arr == IntPtr.Zero || count <= 0) return result;
        try
        {
            for (var i = 0; i < count; i++)
            {
                var inner = Marshal.ReadIntPtr(arr, i * IntPtr.Size);
                var comp = new List<TNode>();
                for (var j = 0; ; j++)
                {
                    var sp = Marshal.ReadIntPtr(inner, j * IntPtr.Size);
                    if (sp == IntPtr.Zero) break;
                    var id = Marshal.PtrToStringUTF8(sp) ?? "";
                    if (_idToNode.TryGetValue(id, out var node)) comp.Add(node);
                }
                result.Add(comp);
            }
        }
        finally { CollectionsNative.GraphFreeScc(arr, count); }
        return result;
    }

    public bool HasCycle() => CollectionsNative.GraphHasCycle(_handle) != 0;

    public List<TNode>? TopologicalSort()
    {
        if (NodeCount == 0) return [];
        var ptr = CollectionsNative.GraphToposortPtr(_handle, out var n);
        if (ptr == IntPtr.Zero) return null;
        return DecodePath(ptr, n);
    }

    public bool IsBipartite() => NodeCount == 0 || CollectionsNative.GraphIsBipartite(_handle) != 0;

    public double ClosenessCentrality(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return 0;
        return CollectionsNative.GraphCloseness(_handle, id);
    }

    public Dictionary<TNode, double> BetweennessCentrality()
    {
        var ptr = CollectionsNative.GraphBetweennessPtr(_handle, out var n);
        var raw = ReadNamed(ptr, n);
        var result = new Dictionary<TNode, double>();
        foreach (var (id, val) in raw)
            if (_idToNode.TryGetValue(id, out var node)) result[node] = val;
        return result;
    }

    public List<(TNode Node, double Rank)> PageRank(double damping = 0.85, int iterations = 100)
    {
        var ptr = CollectionsNative.GraphPageRankPtr(_handle, damping, iterations, out var n);
        var raw = ReadNamed(ptr, n);
        var result = new List<(TNode Node, double Rank)>(raw.Count);
        foreach (var (id, rank) in raw)
            if (_idToNode.TryGetValue(id, out var node)) result.Add((node, rank));
        return result;
    }

    public double Diameter() => CollectionsNative.GraphDiameter(_handle);

    public double Eccentricity(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return -1;
        return CollectionsNative.GraphEccentricity(_handle, id);
    }

    public double ClusteringCoefficient(TNode node)
    {
        if (!_nodeToId.TryGetValue(node, out var id)) return 0;
        return CollectionsNative.GraphClustering(_handle, id);
    }

    public List<(TNode From, TNode To, double Weight)> MinimumSpanningTree()
    {
        var ptr = CollectionsNative.GraphMstPtr(_handle, out var n);
        return ReadEdges(ptr, n);
    }

    public List<(TNode From, TNode To, double Weight)> AllEdges()
    {
        var ptr = CollectionsNative.GraphEdgesPtr(_handle, out var n);
        return ReadEdges(ptr, n);
    }

    public double MaxFlow(TNode source, TNode sink)
    {
        if (!_nodeToId.TryGetValue(source, out var sid) || !_nodeToId.TryGetValue(sink, out var tid)) return -1.0;
        return CollectionsNative.GraphMaxFlow(_handle, sid, tid);
    }

    public Dictionary<TNode, int> Louvain(double resolution = 1.0)
    {
        var ptr = CollectionsNative.GraphLouvainPtr(_handle, resolution, out var n);
        var raw = ReadComps(ptr, n);
        var result = new Dictionary<TNode, int>();
        foreach (var (id, comp) in raw)
            if (_idToNode.TryGetValue(id, out var node)) result[node] = comp;
        return result;
    }

    private List<TNode> DecodePath(IntPtr ptr, int n)
    {
        var ids = CollectionsNative.TakeStrings(ptr, n);
        var result = new List<TNode>(ids.Length);
        foreach (var id in ids)
            if (_idToNode.TryGetValue(id, out var node)) result.Add(node);
        return result;
    }

    private static List<(string Id, double Value)> ReadNamed(IntPtr ptr, int n)
    {
        var result = new List<(string, double)>();
        if (ptr == IntPtr.Zero || n <= 0)
        {
            if (ptr != IntPtr.Zero) CollectionsNative.GraphFreeNamed(ptr, n);
            return result;
        }
        try
        {
            var size = Marshal.SizeOf<CollectionsNative.GraphNamed>();
            for (var i = 0; i < n; i++)
            {
                var st = Marshal.PtrToStructure<CollectionsNative.GraphNamed>(ptr + i * size);
                result.Add((Marshal.PtrToStringUTF8(st.Node) ?? "", st.Value));
            }
        }
        finally { CollectionsNative.GraphFreeNamed(ptr, n); }
        return result;
    }

    private static List<(string Id, int Component)> ReadComps(IntPtr ptr, int n)
    {
        var result = new List<(string, int)>();
        if (ptr == IntPtr.Zero || n <= 0)
        {
            if (ptr != IntPtr.Zero) CollectionsNative.GraphFreeComps(ptr, n);
            return result;
        }
        try
        {
            var size = Marshal.SizeOf<CollectionsNative.GraphComp>();
            for (var i = 0; i < n; i++)
            {
                var st = Marshal.PtrToStructure<CollectionsNative.GraphComp>(ptr + i * size);
                result.Add((Marshal.PtrToStringUTF8(st.Node) ?? "", st.Component));
            }
        }
        finally { CollectionsNative.GraphFreeComps(ptr, n); }
        return result;
    }

    private List<(TNode From, TNode To, double Weight)> ReadEdges(IntPtr ptr, int n)
    {
        var result = new List<(TNode, TNode, double)>();
        if (ptr == IntPtr.Zero || n <= 0)
        {
            if (ptr != IntPtr.Zero) CollectionsNative.GraphFreeEdges(ptr, n);
            return result;
        }
        try
        {
            var size = Marshal.SizeOf<CollectionsNative.GraphEdge>();
            for (var i = 0; i < n; i++)
            {
                var st = Marshal.PtrToStructure<CollectionsNative.GraphEdge>(ptr + i * size);
                var fromId = Marshal.PtrToStringUTF8(st.From) ?? "";
                var toId = Marshal.PtrToStringUTF8(st.To) ?? "";
                if (_idToNode.TryGetValue(fromId, out var from) &&
                    _idToNode.TryGetValue(toId, out var to))
                    result.Add((from, to, st.Weight));
            }
        }
        finally { CollectionsNative.GraphFreeEdges(ptr, n); }
        return result;
    }
}
