// FILE: Interpreter.Gpm.Collections.Trie.Core.cs
// ReSharper disable CheckNamespace
// Trie — wrapper managed del kernel condiviso C typeCode 11 (`gmb_coll_trie_*` in
// `gmb_collections.c`): struttura a prefissi + lista companion in ordine di inserimento.
// L'API pubblica CommonLib resta invariata; l'implementazione è una sola (§0bis).

using System.Collections.Generic;

namespace CommonLib.Collections;

public class Trie
{
    private readonly long _handle;

    public Trie()
    {
        _handle = CollectionsNative.TrieCreate();
        if (_handle < 0)
            throw new System.InvalidOperationException("Trie: il runtime C non ha allocato la struttura.");
    }

    ~Trie()
    {
        if (_handle != 0) CollectionsNative.TrieFree(_handle);
    }

    /// <summary>Numero di stringhe uniche contenute nel Trie.</summary>
    public int Count => CollectionsNative.TrieCount(_handle);

    /// <summary>Parole nell'ordine di INSERIMENTO (autorità per FOR EACH/ToArray).</summary>
    public IReadOnlyList<string> Words => CollectionsNative.TrieWords(_handle);

    public bool Add(string word)
    {
        if (string.IsNullOrEmpty(word)) return false;
        return CollectionsNative.TrieAdd(_handle, word) != 0;
    }

    public bool Contains(string word)
    {
        if (string.IsNullOrEmpty(word)) return false;
        return CollectionsNative.TrieContains(_handle, word) != 0;
    }

    public bool Remove(string word)
    {
        if (string.IsNullOrEmpty(word)) return false;
        return CollectionsNative.TrieRemove(_handle, word) != 0;
    }

    public bool StartsWith(string prefix)
    {
        if (string.IsNullOrEmpty(prefix)) return true;
        return CollectionsNative.TrieStartsWith(_handle, prefix) != 0;
    }

    /// <summary>Tutte le stringhe contenute nel Trie (ordine DFS alfabetico).</summary>
    public IEnumerable<string> GetAllWords() => CollectionsNative.TrieFindAll(_handle, "");

    /// <summary>Tutte le parole che iniziano con il prefisso dato (ordine DFS alfabetico).</summary>
    public IEnumerable<string> FindAllWordsWithPrefix(string prefix)
    {
        return CollectionsNative.TrieFindAll(_handle, prefix ?? "");
    }

    public void Clear() => CollectionsNative.TrieClear(_handle);
}
