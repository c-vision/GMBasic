// FILE: Basic.ISAM.Constants.cs
namespace Basic.ISAM;

// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace
// ReSharper disable CollectionNeverQueried.Global

/// <summary>
/// Contiene le enumerazioni e le strutture dati <b>logiche</b> dello schema ISAM usate dal
/// runtime per parlare col motore. Il layout fisico del file <c>.isdb</c> (magic, header,
/// byte di stato dei record, dimensione dei nodi) vive solo nel C
/// (<c>native/gmb_db_c/include/gmb_db_port.h</c>): qui non se ne tiene più una copia managed.
/// </summary>
public static class Config
{
    #region Enumerations
    
    /// <summary>
    /// Definisce le direzioni per il movimento del cursore all'interno del file ISAM.
    /// Utilizzato dai comandi GO e SKIP.
    /// </summary>
    public enum CursorMoveOperation
    {
        Top,
        Bottom,
        Next,
        Previous,
    }

    #endregion

    #region Schema Structures (Logical)

    /// <summary>
    /// Rappresenta la definizione logica di un singolo campo all'interno dello schema ISAM.
    /// Questa struttura verrà serializzata e salvata nel blocco schema del file.
    /// </summary>
    [Serializable]
    public record IsamFieldSchema(
        string Name,
        DataType DataType,
        int Length // Per le stringhe a lunghezza fissa, altrimenti 0
    );

    /// <summary>
    /// Rappresenta la definizione logica e le proprietà di un singolo indice.
    /// </summary>
    [Serializable]
    public record IndexDefinition(
            
        // Il nome univoco dell'indice, tipicamente corrisponde al nome del campo primario.
        string Name,
            
        // L'espressione di chiave che definisce come viene calcolato il valore dell'indice.
        // Viene memorizzata come stringa per garantire la stabilità del formato del file.
        // Built-in engine-side: campo semplice, UPPER(c), JSON_VALUE(c,'$.p'), COMPOSITE(a,b).
        string KeyExpression,

        // La lunghezza fissa in byte della chiave binaria dell'indice.
        int KeyLength,

        // Se true, l'indice non ammette valori di chiave duplicati.
        bool IsUnique,
        
        // Se true, l'espressione di chiave richiede il valutatore GPM completo (unsafe).
        // Se false (default), viene usato il valutatore interno, veloce e sicuro.
        bool IsUnsafe,

        // Predicato opzionale per indice parziale (es. "Score > 0"). Null = tutti i record.
        string? PartialPredicate = null
    );

    /// <summary>
    /// Rappresenta la definizione logica completa dello schema di un file ISAM.
    /// Contiene la struttura del `TYPE` e la definizione degli indici.
    /// </summary>
    [Serializable]
    public record IsamSchema(
        string TypeName,
        List<IsamFieldSchema> Fields,
        IndexDefinition PrimaryKey,
        List<IndexDefinition> SecondaryKeys
    );

    #endregion
}