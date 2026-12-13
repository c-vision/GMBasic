// FILE: Basic.AI.Rag.RagIndexService
// Helper di indicizzazione RAG rimasti nel managed runtime: enumerazione dei file
// indicizzabili del wiki (estensioni + esclusioni di servizio) e validazione del
// provider di embedding. La pipeline di build/update (diff/resume, embedding, prune)
// vive nel motore C e nei servizi Graph/Vector; qui non ne resta una copia.
using Basic.AI.Graph;
using Basic.SQLite.Vector;

namespace Basic.AI.Rag;

public static class RagIndexService
{
    /// <summary>Estensioni indicizzate dal build RAG (markdown + convertibili).</summary>
    public static readonly IReadOnlySet<string> SupportedExtensions = new HashSet<string>(
        [".md", ".markdown", ".txt", ".html", ".pdf", ".docx", ".xlsx", ".csv", ".pptx", ".epub", ".rtf", ".odt", ".json", ".xml", ".yaml"],
        StringComparer.OrdinalIgnoreCase);

    /// <summary>Valida che ci sia un provider embedding REALE attivo (mai il fixture 8-dim).</summary>
    public static void ValidateEmbeddingProvider()
    {
        var provider = EmbeddingProviderResolver.Default;
        if (provider is null)
            throw new InvalidOperationException(
                "Nessun provider di embedding attivo. Registrane uno reale, es.: AI REGISTER emb, %EMBEDDING, llamacpp, {\"modelPath\":\"...gguf\"} + AI PROVIDER ACTIVE %EMBEDDING, emb");
        // Il fixture è sempre NON usabile per RAG (vettori deterministici a bassa dim): il check
        // sul tipo è il discriminator affidabile, a prescindere dalle dimensioni dichiarate.
        if (provider.GetType().Name.Contains("Fixture", StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException(
                "Provider di embedding FIXTURE (deterministico) — NON usare per RAG. Registra un provider reale (llamacpp/mlx/ollama/openai) via PROVIDERS WIZARD o AI REGISTER.");
    }

    /// <summary>Conta i file .md (o estensioni supportate) del wiki.</summary>
    /// <summary>Cartelle e file di SERVIZIO mai indicizzati (config dell'editor, VCS, cache): non sono
    /// contenuto del vault e inquinano il retrieval (osservato 2026-09-16: il brain `airline` aveva fra i
    /// documenti `/.obsidian/app.json`, `graph.json`, …). Vale per QUALSIASI vault (fix generico).</summary>
    private static readonly string[] ExcludedSegments =
        [".obsidian", ".git", ".trash", "node_modules", ".idea", ".vscode", "__pycache__", ".next"];

    private static bool IsServicePath(string fullPath)
    {
        var name = Path.GetFileName(fullPath);
        if (name is ".DS_Store" or "Thumbs.db") return true;
        var norm = fullPath.Replace('\\', '/');
        foreach (var seg in ExcludedSegments)
            if (norm.Contains("/" + seg + "/", StringComparison.OrdinalIgnoreCase)) return true;
        return false;
    }

    public static IReadOnlyList<string> EnumerateFiles(string wikiDir)
    {
        var result = new List<string>();
        foreach (var f in Directory.GetFiles(wikiDir, "*.*", SearchOption.AllDirectories))
        {
            var ext = Path.GetExtension(f);
            if (!SupportedExtensions.Contains(ext)) continue;
            if (IsServicePath(f)) continue;      // config editor / VCS / cache: mai contenuto del vault
            result.Add(WikiLinkParser.Normalize(Path.GetRelativePath(wikiDir, f)));
        }
        result.Sort(StringComparer.Ordinal);
        return result;
    }
}
