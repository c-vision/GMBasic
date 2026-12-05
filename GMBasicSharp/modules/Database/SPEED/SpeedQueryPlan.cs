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

        /// <summary>JSON del piano (formato e ordine delle chiavi definiti in
        /// <see cref="Basic.SpeedPlanText"/>, unica implementazione).</summary>
        public string ToJson() => Basic.SpeedPlanText.Build(
            From, Join, JoinCondition, Where, Having, GroupBy, OrderBy, Star,
            SelectExpressions, SelectAliases);
    }
}
