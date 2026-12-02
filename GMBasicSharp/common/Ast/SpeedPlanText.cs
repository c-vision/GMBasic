// FILE: Basic.SpeedPlanText
//
// Piano di query SPEED nel formato del MOTORE C (`native/gmb_db_c/src/speed/gmb_speed_query.c`).
//
// UNICA definizione del formato: la usano
//  - `Basic.Databases.Speed.SpeedQueryPlan.Builder` (IL: dal piano JSON del compilatore,
//    PCode: dall'AST),
//  - `Compiler.Speed.cs` (PCode/VM-C: `SPEED CREATE VIEW` spedisce il piano già pronto),
//  - e quindi il motore C, che è l'unico che esegue la query su tutte le gambe.
//
// Formato:
//   { "from":"Alias", "join":"Alias", "joinCond":"A.x = B.y",
//     "where":"...", "having":"...", "star":false,
//     "groupBy":["expr", ...],
//     "orderBy":["expr", ...],            // prefisso '~' = DESC
//     "selE":["expr", ...], "selA":["alias", ...] }
namespace Basic;

/// <summary>Serializzazione del piano di query SPEED (formato del motore C).</summary>
public static class SpeedPlanText
{
    /// <summary>JSON del piano dalle clausole già in forma testuale.</summary>
    public static string Build(
        string from, string join, string joinCondition, string where, string having,
        IReadOnlyList<string> groupBy, IReadOnlyList<string> orderBy, bool star,
        IReadOnlyList<string> selectExpressions, IReadOnlyList<string> selectAliases)
    {
        var sb = new System.Text.StringBuilder(256);
        sb.Append('{');
        AppendString(sb, "from", from, false);
        AppendString(sb, "join", join, true);
        AppendString(sb, "joinCond", joinCondition, true);
        AppendString(sb, "where", where, true);
        AppendString(sb, "having", having, true);
        sb.Append(",\"star\":").Append(star ? "true" : "false");
        AppendArray(sb, "groupBy", groupBy);
        AppendArray(sb, "orderBy", orderBy);
        AppendArray(sb, "selE", selectExpressions);
        AppendArray(sb, "selA", selectAliases);
        sb.Append('}');
        return sb.ToString();
    }

    /// <summary>
    /// Piano da uno statement `SPEED SELECT ... [INTO ... OF Tipo] FROM ...`: le espressioni
    /// diventano testo qualificato (`Alias.Campo`), `SELECT *` si espande sui nomi dei campi
    /// di destinazione (se noti) e ORDER BY porta il prefisso `~` per il discendente.
    /// </summary>
    public static string FromSelectStmt(SpeedSelectStmt stmt, IReadOnlyList<string>? destFields = null)
    {
        var fromAlias = stmt.From?.TableAlias.Lexeme ?? "";
        var selE = new List<string>();
        var selA = new List<string>();
        if (stmt.SelectFields is { } fields)
        {
            foreach (var f in fields)
            {
                if (f.Expression is StringExpr { Value: "*" })
                {
                    foreach (var name in destFields ?? [])
                    {
                        selE.Add($"{fromAlias}.{name}");
                        selA.Add(name);
                    }
                    continue;
                }
                var text = ExprPlain.FromQualified(f.Expression);
                selE.Add(text);
                selA.Add(f.Alias?.Lexeme ?? PlainName(f.Expression));
            }
        }

        var groupBy = new List<string>();
        if (stmt.GroupBy is { } gb)
            foreach (var g in gb) groupBy.Add(ExprPlain.FromQualified(g));
        var orderBy = new List<string>();
        if (stmt.OrderBy is { } ob)
            foreach (var o in ob) orderBy.Add((o.Descending ? "~" : "") + ExprPlain.FromQualified(o.Expression));

        return Build(
            fromAlias,
            stmt.Join?.TableAlias.Lexeme ?? "",
            stmt.Join is null ? "" : ExprPlain.FromQualified(stmt.Join.Condition),
            stmt.Where is null ? "" : ExprPlain.FromQualified(stmt.Where),
            stmt.Having is null ? "" : ExprPlain.FromQualified(stmt.Having),
            groupBy, orderBy, star: false, selE, selA);
    }

    /// <summary>Nome "nudo" di un'espressione, usato come alias implicito di colonna.</summary>
    public static string PlainName(Expr? expr) => expr switch
    {
        VariableExpr v => v.NameCleaned.Lexeme,
        FieldAccessExpr f => f.Field.Lexeme,
        _ => (expr?.ToString() ?? "").Replace("#", "").Trim(),
    };

    private static void AppendString(System.Text.StringBuilder sb, string key, string value, bool comma)
    {
        if (comma) sb.Append(',');
        sb.Append('"').Append(key).Append("\":").Append(Quote(value));
    }

    private static void AppendArray(System.Text.StringBuilder sb, string key, IReadOnlyList<string> values)
    {
        sb.Append(",\"").Append(key).Append("\":[");
        for (var i = 0; i < values.Count; i++)
        {
            if (i > 0) sb.Append(',');
            sb.Append(Quote(values[i]));
        }
        sb.Append(']');
    }

    private static string Quote(string? value) => System.Text.Json.JsonSerializer.Serialize(value ?? "");
}
