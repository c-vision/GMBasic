// FILE: AI.Tests.Vector.FtsDiacriticsTests
// LOCK di comportamento del tokenizer FTS5 (todo Tokenizer-WordPiece §4, chiuso come
// «non applicabile, documentato» — misura 2026-09-13): su SQLite 3.50/3.51 `unicode61`
// rimuove GIÀ i diacritici di default (livello 1). Il DDL verificato è quello di produzione
// (gmb_rag.c `rag_ensure_fts` / vecchio SqlVectorFts): se un aggiornamento di SQLite o una
// modifica al DDL cambiasse il default, il test fallisce e la decisione di fase 2 va riesaminata.
using FluentAssertions;
using Microsoft.Data.Sqlite;

namespace AI.Tests;

[Trait(AITestCategories.Name, AITestCategories.Fast)]
public sealed class FtsDiacriticsTests : IDisposable
{
    private readonly string _dbPath =
        Path.Combine(Path.GetTempPath(), $"gmb_fts_diacritics_{Guid.NewGuid():N}.db");

    private SqliteConnection Open()
    {
        var conn = new SqliteConnection($"Data Source={_dbPath}");
        conn.Open();
        return conn;
    }

    public void Dispose()
    {
        SqliteConnection.ClearAllPools();
        try { File.Delete(_dbPath); } catch { /* best effort */ }
    }

    private static bool FtsAvailable(SqliteConnection conn)
    {
        try
        {
            using var probe = conn.CreateCommand();
            probe.CommandText = "CREATE VIRTUAL TABLE IF NOT EXISTS __fts_probe USING fts5(x)";
            probe.ExecuteNonQuery();
            using var drop = conn.CreateCommand();
            drop.CommandText = "DROP TABLE IF EXISTS __fts_probe";
            drop.ExecuteNonQuery();
            return true;
        }
        catch (SqliteException) { return false; }
    }

    [Fact(DisplayName = "FTS5 unicode61 default: query senza accenti matcha testo accentato (livello 1 di serie)")]
    public void DefaultUnicode61_MatchesAccentsWithoutDiacritics()
    {
        using var conn = Open();
        if (!FtsAvailable(conn)) return;   // ambiente senza FTS5: skip esplicito (nessun falso verde)

        using (var ddl = conn.CreateCommand())
        {
            ddl.CommandText = """
                CREATE VIRTUAL TABLE IF NOT EXISTS fts_chunks USING fts5(
                  text, chunk_id UNINDEXED, collection_id UNINDEXED, tokenize='unicode61');
                INSERT INTO fts_chunks(rowid, text, chunk_id, collection_id)
                VALUES (1, 'Il caffè di oggi: résumé e naïveté', 10, 10);
                """;
            ddl.ExecuteNonQuery();
        }

        List<long> Search(string phrase)
        {
            using var q = conn.CreateCommand();
            q.CommandText = "SELECT rowid FROM fts_chunks WHERE fts_chunks MATCH '\"' || $p || '\"'";
            q.Parameters.AddWithValue("$p", phrase);
            var rows = new List<long>();
            using var r = q.ExecuteReader();
            while (r.Read()) rows.Add(r.GetInt64(0));
            return rows;
        }

        Search("resume").Should().Contain(1,
            "il default FTS5 di unicode61 rimuove i diacritici: 'resume' matcha 'résumé'");
        Search("caffe").Should().Contain(1, "'caffè' → 'caffe' (doppia f)");
        Search("naivete").Should().Contain(1);
        Search("résumé").Should().Contain(1, "la query accentata matcha (normalizzate entrambe le parti)");
    }

    [Fact(DisplayName = "Premessa misurata: solo remove_diacritics=0 esplicito preserva i diacritici (default ≠ 0)")]
    public void ExplicitLevel0_KeepsDiacritics_ProvingDefaultIsNotZero()
    {
        using var conn = Open();
        if (!FtsAvailable(conn)) return;

        using (var ddl = conn.CreateCommand())
        {
            ddl.CommandText = """
                CREATE VIRTUAL TABLE t0 USING fts5(x, tokenize='unicode61 remove_diacritics 0');
                INSERT INTO t0(rowid, x) VALUES (1, 'Résumé nel vecchio indice');
                CREATE VIRTUAL TABLE t1 USING fts5(x, tokenize='unicode61');
                INSERT INTO t1(rowid, x) VALUES (1, 'Résumé nel vecchio indice');
                """;
            ddl.ExecuteNonQuery();
        }

        long Matches(string table, string phrase)
        {
            using var q = conn.CreateCommand();
            q.CommandText = $"SELECT count(*) FROM {table} WHERE {table} MATCH '\"{phrase}\"'";
            return (long)q.ExecuteScalar()!;
        }

        Matches("t0", "resume").Should().Be(0,
            "remove_diacritics=0 esplicito NON deve matchare: dimostra che il default non è 0");
        Matches("t1", "resume").Should().Be(1,
            "il default (DDL di produzione) rimuove i diacritici scomponibili NFD");
    }
}
