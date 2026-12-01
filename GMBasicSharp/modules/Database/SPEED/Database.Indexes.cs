// FILE: Basic.Databases.Speed.Database.Indexes.cs
// ReSharper disable once CheckNamespace

/* Indici secondari e validazione di integrità del database SPEED.
 *
 * TUTTO il lavoro lo fa il motore C (`gmb_db_speed_create_index`,
 * `gmb_db_speed_validate` in libgmb_db): la tabella-indice, il popolamento dai
 * record esistenti, il mantenimento su PUT/DELETE e il controllo di integrità
 * vivono lì, così IL/PCode, VM/C e C99Native usano UNA sola implementazione
 * (§0bis). Questa parte dell'API resta come ponte.
 */
namespace Basic.Databases.Speed;

public partial class Database
{
    /// <summary>
    /// Crea un indice secondario su una tabella, popolandolo dai record esistenti.
    /// Ritorna i metadati della tabella-indice letti dal manifest.
    /// </summary>
    public TableMetadata CreateSecondaryIndex(int mainTableId, Config.SpeedIndexDefinition indexDef,
                                              ExpressionEvaluator? evaluator = null)
    {
        if (_h <= 0) throw new InvalidOperationException("SPEED: database non aperto.");
        if (evaluator is not null) _indexKeyEvaluators[mainTableId] = evaluator;
        var indexTableId = NativeSpeed.CreateIndex(_h, mainTableId, indexDef.Name,
                                                   indexDef.KeyExpression, indexDef.KeyLength);
        if (indexTableId <= 0)
            throw new InvalidOperationException($"SPEED: creazione dell'indice '{indexDef.Name}' fallita.");
        ReloadManifest();
        return Manifest.TryGetTable(indexTableId, out var meta) && meta is not null
            ? meta
            : throw new InvalidOperationException($"SPEED: tabella-indice '{indexDef.Name}' assente dal manifest.");
    }

    /// <summary>Verifica di integrità completa del database.</summary>
    public (bool IsValid, string Message) ValidateIntegrity() => ValidateWith(NativeSpeed.Validate);

    /// <summary>Verifica di integrità completa (stesso percorso: il motore C esegue sempre il
    /// controllo completo; il flag "quick" resta informativo).</summary>
    public (bool IsValid, string Message) ValidateIntegrityFull() => ValidateIntegrity();

    /// <summary>Verifica di integrità rapida (il motore C esegue sempre il controllo completo).</summary>
    public (bool IsValid, string Message) ValidateIntegrityQuick() => ValidateIntegrity();

    private (bool IsValid, string Message) ValidateWith(Func<long, (int Rc, string Message)> validate)
    {
        if (_h <= 0) return (false, "SPEED: database non aperto.");
        try
        {
            var (rc, message) = validate(_h);
            return (rc == 0, message);
        }
        catch (Exception ex) { return (false, ex.Message); }
    }
}
