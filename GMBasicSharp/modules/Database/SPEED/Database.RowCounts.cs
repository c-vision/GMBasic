// FILE: Basic.Databases.Speed.Database.RowCounts.cs
// ReSharper disable once CheckNamespace

/* Contatori di riga. Il conteggio (RowCount/RowCountTrusted) lo mantiene il
 * motore C nel manifest; la vista gestita è il manifest ricaricato. */
namespace Basic.Databases.Speed;

public partial class Database
{
    /// <summary>Ricarica i contatori di riga dal manifest del motore C.</summary>
    public void RebuildManifestRowCounts() => ReloadManifest();
}
