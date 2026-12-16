// FILE: Interpreter.Gpm.Collections.ConsistentHash.Core.cs
// ConsistentHash — wrapper managed del kernel condiviso C `gmb_hashring_*`
// (`gmb_collections_extra.c`): anello, repliche virtuali, MurmurHash2 e ricerca binaria
// vivono solo nel runtime C. Qui resta l'API pubblica CommonLib e la mappa nome→T.

using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace CommonLib.Collections;

public class ConsistentHash<T>
{
    private readonly long _handle;
    private readonly Dictionary<string, T> _nodes = new();

    public ConsistentHash(IEnumerable<T> nodes, int replicas)
    {
        _handle = CollectionsNative.HashRingCreate(replicas);
        if (_handle < 0)
            throw new System.InvalidOperationException("ConsistentHash: il runtime C non ha allocato l'anello.");
        foreach (var node in nodes) AddNode(node);
    }

    ~ConsistentHash()
    {
        if (_handle != 0) CollectionsNative.HashRingFree(_handle);
    }

    public void AddNode(T node)
    {
        var name = node!.ToString() ?? "";
        if (CollectionsNative.HashRingAddNode(_handle, name) < 0) return;
        _nodes[name] = node;
    }

    public T GetNode(string key)
    {
        var ptr = CollectionsNative.HashRingGetNode(_handle, key);
        if (ptr == IntPtr.Zero)
            throw new System.InvalidOperationException("L'anello di hashing non contiene nodi.");
        var name = Marshal.PtrToStringUTF8(ptr) ?? "";
        if (_nodes.TryGetValue(name, out var node)) return node;
        throw new System.InvalidOperationException($"L'anello di hashing non contiene il nodo '{name}'.");
    }

    public void RemoveNode(T node)
    {
        var name = node!.ToString() ?? "";
        if (CollectionsNative.HashRingRemoveNode(_handle, name) == 0)
            throw new System.ArgumentException(
                "Impossibile rimuovere un nodo che non è mai stato aggiunto.", nameof(node));
        _nodes.Remove(name);
    }
}
