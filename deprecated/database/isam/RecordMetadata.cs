// FILE: Basic.ISAM.RecordMetadata
using System.Runtime.InteropServices;

namespace Basic.ISAM;

/// <summary>
/// Metadati prepesi a ogni versione di un record (layout fisso su disco): stato
/// (attivo/cancellato), versione (concorrenza ottimistica), transazione che l'ha creata,
/// offset della versione precedente (catena undo/MVCC). Resta come utility di formato:
/// usata da <see cref="SchemaManager"/> per il calcolo di RECSIZE e dagli strumenti offline.
/// </summary>
[StructLayout(LayoutKind.Sequential, Pack = 1)]
public struct RecordMetadata
{
    public byte Status;
    public long Version;
    public long TransactionId;
    public long PreviousVersionOffset;
}
