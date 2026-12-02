// FILE: Basic.IlBackend.PCode.PCodeProcessor.SpeedQuery.cs
//
// Ponte del PCodeVM verso il MOTORE SPEED C (`gmb_db_speed_*`, libgmb_db): qui restano
// solo le parti che il PCodeVM deve conoscere (alias→driver, campo chiave, simboli dei
// campi, relazioni). QUERY e FILTRO non hanno più un motore gestito:
//  - `SPEED SELECT` costruisce il piano con `Basic.Databases.Speed.SpeedQueryPlan` e lo
//    esegue con `gmb_db_speed_select` (lo stesso che usano IL, VM/C e C99Native);
//  - `SPEED SET FILTER` passa il predicato al motore C (`SpeedDriver.SetFilter`).
// Prima esistevano QUI un valutatore di espressioni, un aggregatore e un nested-loop join
// propri: tre implementazioni della stessa query (questo file, Database.ExecuteQuery e
// gmb_speed_query.c) con risultati che divergevano al primo caso non coperto dai test.

using Basic.Databases.Speed;

namespace Basic.IlBackend.PCode;

internal sealed partial class PCodeProcessor
{
    // tableId → (nome campo chiave, tableId figlio): sincronizzazione del cursore figlio.
    private readonly Dictionary<int, (string KeyField, int ChildTableId)> _speedRelations = new();

    // nome vista → definizione (statement SELECT + tabella FROM) per REFRESH VIEW.
    private readonly Dictionary<string, (SpeedSelectStmt Stmt, int FromTableId)> _speedViews =
        new(StringComparer.OrdinalIgnoreCase);

    /// <summary>Trova il driver SPEED registrato per un tableId (per risalire dall'alias).</summary>
    private Basic.Databases.Rdd.SpeedDriver? SpeedFindDriverByTableId(int tableId)
    {
        for (int a = 1; a <= Basic.Databases.Rdd.DataSession.MaxWorkareas; a++)
        {
            if (_dataSession.GetWorkArea(a)?.Driver is Basic.Databases.Rdd.SpeedDriver sd && sd._tableId == tableId)
                return sd;
        }
        return null;
    }

    /// <summary>Riposiziona il cursore del FIGLIO sulla chiave del padre (SET RELATION).</summary>
    private void SpeedSyncChildRelation(Basic.Databases.Rdd.SpeedDriver parentSd)
    {
        if (!_speedRelations.TryGetValue(parentSd._tableId, out var rel)) return;
        var childSd = SpeedFindDriverByTableId(rel.ChildTableId);
        if (childSd?._db == null) return;
        var bytes = parentSd._db!.GetCurrent(parentSd._tableId);
        if (bytes == null) return;
        var row = SpeedRecordJson.FromBytes(bytes);
        if (!row.TryGetValue(rel.KeyField, out var keyVal)) return;
        try { childSd._db.Seek(childSd._tableId, SpeedRecordJson.KeyBytes(keyVal), null); } catch { }
    }

    /// <summary>Nome del campo chiave (clausola `INDEXED BY`) dell'area SPEED.</summary>
    private string? SpeedResolvePkField(Basic.Databases.Rdd.SpeedDriver sd)
    {
        if (!string.IsNullOrEmpty(sd.PrimaryKeyField)) return sd.PrimaryKeyField;
        for (int a = 1; a <= Basic.Databases.Rdd.DataSession.MaxWorkareas; a++)
        {
            var wa = _dataSession.GetWorkArea(a);
            if (wa?.Driver is Basic.Databases.Rdd.SpeedDriver s && s._tableId == sd._tableId
                && wa.Meta.TryGetValue("PkField", out var pk) && pk is string pks && pks.Length > 0)
                return pks;
        }
        return null;
    }

    /// <summary>Campi (nome, SymbolId) della UDT legata all'area SPEED: mappa i nomi del
    /// record JSON sui membri che il bytecode PCode legge (`OP_LOAD_MEMBER`).</summary>
    private List<(string Name, int SymbolId)>? SpeedResolveFieldSymbols(Basic.Databases.Rdd.SpeedDriver sd)
    {
        for (int a = 1; a <= Basic.Databases.Rdd.DataSession.MaxWorkareas; a++)
        {
            var wa = _dataSession.GetWorkArea(a);
            if (wa?.Driver is Basic.Databases.Rdd.SpeedDriver s && s._tableId == sd._tableId
                && wa.Meta.TryGetValue("FieldSymbols", out var fs)
                && fs is List<(string Name, int SymbolId)> list && list.Count > 0)
                return list;
        }
        return null;
    }

    /// <summary>
    /// Avvolge le righe del risultato per il bytecode: un dizionario per riga con
    /// `__class__` (mappa SymbolId→nome campo) e i valori per nome, così `rec.Campo`
    /// dopo `SPEED SELECT ... INTO` risolve con i SymbolId REALI del compilatore.
    /// </summary>
    private List<Dictionary<string, object?>> SpeedWrapRowsForUdt(
        List<Dictionary<string, object?>> rows, List<(string Name, int SymbolId)> fieldSymbols)
    {
        var fieldNames = new Dictionary<int, string>();
        foreach (var (name, symId) in fieldSymbols) fieldNames[symId] = name;
        var classInfo = new Dictionary<string, object?> { ["FieldNames"] = fieldNames };

        var wrappedRows = new List<Dictionary<string, object?>>(rows.Count);
        foreach (var row in rows)
        {
            var wrapped = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase) { ["__class__"] = classInfo };
            foreach (var (name, _) in fieldSymbols)
                wrapped[name] = row.TryGetValue(name, out var v) ? v : null;
            wrappedRows.Add(wrapped);
        }
        return wrappedRows;
    }

    /// <summary>
    /// Costruisce il piano del MOTORE C (`gmb_db_speed_select`) da uno statement SELECT:
    /// espressioni come testo qualificato (`Alias.Campo`, `SUM(...)`), `SELECT *` espanso
    /// sui campi di destinazione, ORDER BY con `~` per il discendente.
    /// </summary>
    private static SpeedQueryPlan.Builder SpeedBuildPlan(SpeedSelectStmt stmt,
        IReadOnlyList<(string Name, int SymbolId)> destFields)
    {
        var fromAlias = stmt.From?.TableAlias.Lexeme ?? "";
        var plan = new SpeedQueryPlan.Builder
        {
            From = fromAlias,
            Where = stmt.Where is null ? "" : ExprPlain.FromQualified(stmt.Where),
            Having = stmt.Having is null ? "" : ExprPlain.FromQualified(stmt.Having),
        };
        if (stmt.Join is not null)
        {
            plan.Join = stmt.Join.TableAlias.Lexeme;
            plan.JoinCondition = ExprPlain.FromQualified(stmt.Join.Condition);
        }
        if (stmt.GroupBy is { } gb)
            foreach (var g in gb) plan.Group(ExprPlain.FromQualified(g));
        if (stmt.OrderBy is { } ob)
            foreach (var o in ob) plan.Order(ExprPlain.FromQualified(o.Expression), o.Descending);

        if (stmt.SelectFields is { } sf)
        {
            foreach (var f in sf)
            {
                if (f.Expression is StringExpr { Value: "*" })
                {
                    foreach (var (name, _) in destFields) plan.Select($"{fromAlias}.{name}", name);
                    continue;
                }
                var text = ExprPlain.FromQualified(f.Expression);
                plan.Select(text, f.Alias?.Lexeme ?? SpeedPlainName(f.Expression));
            }
        }
        return plan;
    }

    /// <summary>
    /// Esegue la SELECT interna di una VISTA sul motore C e restituisce le righe risultato.
    /// Usato da `SPEED CREATE VIEW` e `SPEED REFRESH VIEW` (stessa query, ricalcolata).
    /// </summary>
    private List<Dictionary<string, object?>> SpeedRunViewQuery(SpeedSelectStmt stmt,
        Basic.Databases.Rdd.SpeedDriver fromSd)
    {
        var rows = new List<Dictionary<string, object?>>();
        var db = fromSd._db;
        if (db == null || stmt.From == null) return rows;
        var destFields = SpeedResolveFieldSymbols(fromSd) ?? [];
        try { rows = db.SelectJson(SpeedBuildPlan(stmt, destFields).ToJson()); }
        catch { }
        return rows;
    }

    /// <summary>Nome "nudo" del campo da un argomento (AST o stringa): chiave d'indice e
    /// campo di relazione.</summary>
    private static string? SpeedPlainFieldName(object? exprOrString) => exprOrString switch
    {
        string s => s,
        VariableExpr v => v.NameCleaned.Lexeme,
        FieldAccessExpr f => f.Field.Lexeme,
        Expr e => SpeedPlainName(e),
        _ => null,
    };

    /// <summary>Nome "nudo" di un'espressione usato come alias implicito di colonna.</summary>
    private static string SpeedPlainName(Expr? expr) => expr switch
    {
        VariableExpr v => v.NameCleaned.Lexeme,
        FieldAccessExpr f => f.Field.Lexeme,
        _ => (expr?.ToString() ?? "").Replace("#", "").Trim(),
    };
}
