// FILE: Basic.Databases.Speed.SpeedQueryPlan
// ReSharper disable once CheckNamespace

/* Piano di query SPEED nel formato del MOTORE C (`gmb_speed_query.c`).
 *
 * PERCHÉ. Fino al 2026-12-01 IL e PCode avevano due motori di query propri
 * (`Database.ExecuteQuery` con `QueryPlan`, e il mini-motore di
 * `PCodeProcessor.SpeedQuery.cs`), mentre VM/C e C99Native usavano
 * `gmb_db_speed_select` sul piano JSON. Tre implementazioni della stessa cosa.
 * Ora il piano si costruisce QUI, in un solo posto, e lo esegue sempre il motore
 * C: una sola semantica per le quattro gambe.
 *
 * Formato (vedi `gmb_speed_query.c`):
 *   { "from":"Alias", "join":"Alias", "joinCond":"A.x = B.y",
 *     "where":"...", "having":"...", "star":false,
 *     "groupBy":["expr", ...],
 *     "orderBy":["expr", ...],            // prefisso '~' = DESC
 *     "selE":["expr", ...], "selA":["alias", ...] }
 */
using System.Text;

namespace Basic.Databases.Speed;

/// <summary>Costruzione del piano di query SPEED per il motore C.</summary>
public static class SpeedQueryPlan
{
    /// <summary>Accumula le clausole e produce il JSON accettato da <c>gmb_db_speed_select</c>.</summary>
    public sealed class Builder
    {
        public string From { get; set; } = "";
        public string Join { get; set; } = "";
        public string JoinCondition { get; set; } = "";
        public string Where { get; set; } = "";
        public string Having { get; set; } = "";
        public bool Star { get; set; }
        public List<string> GroupBy { get; } = [];
        public List<string> OrderBy { get; } = [];
        public List<string> SelectExpressions { get; } = [];
        public List<string> SelectAliases { get; } = [];

        /// <summary>Aggiunge una proiezione: espressione e nome della colonna risultante.</summary>
        public Builder Select(string expression, string alias)
        {
            SelectExpressions.Add(expression);
            SelectAliases.Add(alias);
            return this;
        }

        /// <summary>Aggiunge un termine di ORDER BY (<paramref name="descending"/> = '~expr').</summary>
        public Builder Order(string expression, bool descending)
        {
            OrderBy.Add((descending ? "~" : "") + expression);
            return this;
        }

        public Builder Group(string expression)
        {
            GroupBy.Add(expression);
            return this;
        }

        /// <summary>JSON del piano (ordine delle chiavi stabile, così è confrontabile nei log).</summary>
        public string ToJson()
        {
            var sb = new StringBuilder(256);
            sb.Append('{');
            AppendString(sb, "from", From, false);
            AppendString(sb, "join", Join, true);
            AppendString(sb, "joinCond", JoinCondition, true);
            AppendString(sb, "where", Where, true);
            AppendString(sb, "having", Having, true);
            sb.Append(",\"star\":").Append(Star ? "true" : "false");
            AppendArray(sb, "groupBy", GroupBy);
            AppendArray(sb, "orderBy", OrderBy);
            AppendArray(sb, "selE", SelectExpressions);
            AppendArray(sb, "selA", SelectAliases);
            sb.Append('}');
            return sb.ToString();
        }

        private static void AppendString(StringBuilder sb, string key, string value, bool comma)
        {
            if (comma) sb.Append(',');
            sb.Append('"').Append(key).Append("\":").Append(Quote(value));
        }

        private static void AppendArray(StringBuilder sb, string key, List<string> values)
        {
            sb.Append(",\"").Append(key).Append("\":[");
            for (var i = 0; i < values.Count; i++)
            {
                if (i > 0) sb.Append(',');
                sb.Append(Quote(values[i]));
            }
            sb.Append(']');
        }

        private static string Quote(string value) => System.Text.Json.JsonSerializer.Serialize(value ?? "");
    }
}
