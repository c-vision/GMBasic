// FILE: Basic.Databases.Speed.Database.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

using System.Collections.Concurrent;
using System.Collections.Immutable;
using Basic.SPEED;

namespace Basic.Databases.Speed;

/// <summary>
/// Definisce la firma per un callback in grado di valutare un'espressione in formato stringa
/// all'interno di un contesto di riga specifico. Questo disaccoppia il motore
/// di query dall'implementazione specifica dell'Executor.
/// </summary>
/// <param name="expressionString">La stringa dell'espressione da valutare.</param>
/// <param name="rowContext">Il dizionario di dati che rappresenta la riga corrente, con chiavi qualificate da alias.</param>
/// <returns>Il risultato della valutazione.</returns>
public delegate object? ExpressionEvaluator(string expressionString, Dictionary<string, object?> rowContext);

/// <summary>
/// Mantiene lo stato del cursore di navigazione per una singola tabella, inclusa la posizione
/// corrente, lo stato BOF/EOF e l'indice attivo per l'ordinamento.
/// </summary>
internal class TableCursor
{
    /// <summary>
    /// L'ID della tabella a cui questo cursore si riferisce.
    /// </summary>
    public int TableId { get; }

    /// <summary>
    /// La chiave dell'indice attivo su cui è attualmente posizionato il cursore.
    /// Se l'ordine è sulla chiave primaria, questo valore coincide con <see cref="CurrentPrimaryKey"/>.
    /// </summary>
    public byte[]? CurrentIndexKey { get; private set; }

    /// <summary>
    /// La chiave primaria del record a cui punta il cursore. Questo valore identifica
    /// univocamente il record nella tabella principale, indipendentemente dall'ordine attivo.
    /// </summary>
    public byte[]? CurrentPrimaryKey { get; private set; }

    /// <summary>
    /// Il nome dell'indice attualmente utilizzato per la navigazione (l'ordine attivo).
    /// </summary>
    public string ActiveIndexName { get; set; }

    /// <summary>
    /// Il nome della chiave primaria della tabella: è l'ordine di default del cursore.
    /// </summary>
    public string PrimaryKeyName { get; }

    /// <summary>
    /// Flag che indica se il cursore è posizionato prima del primo record logico.
    /// </summary>
    public bool Bof { get; set; }

    /// <summary>
    /// Flag che indica se il cursore è posizionato dopo l'ultimo record logico.
    /// </summary>
    public bool Eof { get; set; }

    /// <summary>
    /// Inizializza una nuova istanza della classe <see cref="TableCursor"/>.
    /// </summary>
    /// <param name="tableId">L'ID della tabella associata a questo cursore.</param>
    /// <param name="primaryKeyName">Il nome della chiave primaria, usata come ordine di default.</param>
    public TableCursor(int tableId, string primaryKeyName)
    {
        TableId = tableId;
        PrimaryKeyName = primaryKeyName;
        ActiveIndexName = primaryKeyName;
        ClearPosition();
    }

    /// <summary>
    /// Imposta la posizione corrente del cursore, aggiornando sia la chiave dell'indice attivo
    /// sia la chiave primaria del record corrispondente. Resetta i flag BOF/EOF.
    /// </summary>
    /// <param name="currentIndexKey">La chiave dall'indice attivo.</param>
    /// <param name="primaryKey">La chiave primaria del record a cui puntare.</param>
    public void SetPosition(byte[] currentIndexKey, byte[] primaryKey)
    {
        CurrentIndexKey = currentIndexKey;
        CurrentPrimaryKey = primaryKey;
        Bof = false;
        Eof = false;
    }

    /// <summary>
    /// Invalida la posizione del cursore, impostando le chiavi a null.
    /// </summary>
    public void ClearPosition()
    {
        CurrentIndexKey = null;
        CurrentPrimaryKey = null;
    }
}

/// <summary>
/// Classe principale che orchestra il motore di database LSM-Tree "Speed".
/// Gestisce le operazioni di scrittura (Set/Delete), lettura (Get), le transazioni, l'esecuzione di query complesse,
/// e i processi in background come il flush delle Memtable e la compattazione.
/// </summary>
public partial class Database : IDisposable
{
    #region Constants and Fields

    /// <summary>
    /// La soglia (numero di file) che, una volta raggiunta nel Livello 0, innesca
    /// un'operazione di compattazione in background. Conservata per compatibilità:
    /// la compattazione la esegue il motore C.
    /// </summary>
    public const int CompactLevel0Threshold = 4;

    /// <summary>
    /// Il percorso completo della directory radice del database Speed.
    /// </summary>
    internal string DatabasePath { get; }

    /// <summary>
    /// Vista in SOLA LETTURA del <c>manifest.json</c> scritto dal motore C: schema dei campi,
    /// indici secondari, file SST. Viene ricaricata dopo ogni modifica di schema (creazione
    /// tabella/indice), perché il manifest è di proprietà del motore C.
    /// </summary>
    internal Manifest Manifest { get; private set; }

    /// <summary>Handle di <c>gmb_db_speed_open</c> (libgmb_db). Memtable, WAL, SST, cursori e
    /// lock vivono SOLO nel motore C: è lo STESSO motore che usano VM/C e C99Native, una sola
    /// istanza per processo (§0bis), quindi comandi e funzioni FFI vedono lo stesso stato.</summary>
    private long _h;

    /// <summary>Valutatori opzionali per chiavi d'indice complesse (per tabella). Il calcolo
    /// della chiave avviene nel C; il registro resta per compatibilità dell'API.</summary>
    private readonly ConcurrentDictionary<int, ExpressionEvaluator> _indexKeyEvaluators = new();

    /// <summary>Specchio gestito del cursore C per tabella (chiave/EOF/BOF riletti dal motore).</summary>
    private readonly ConcurrentDictionary<int, TableCursor> _cursors = new();

    /// <summary>Modalità di durabilità richiesta (il valore effettivo lo tiene il motore C).</summary>
    public SpeedDurabilityMode DurabilityMode { get; set; } = SpeedDurabilityMode.Full;

    /// <summary>True fra <see cref="BeginGroupCommit"/> e <see cref="EndGroupCommit"/>.</summary>
    public bool IsGroupCommitActive { get; private set; }

    #endregion

    /// <summary>
    /// Apre (o crea) un database SPEED tramite il motore C <c>gmb_db_speed_open</c>.
    /// </summary>
    /// <param name="path">Il percorso della directory radice del database.</param>
    /// <param name="crossProcessLock">
    /// Conservato per compatibilità dell'API: il lock esclusivo cross-process (file
    /// <c>.speed.lock</c>, ref-count per percorso) lo gestisce il MOTORE C dentro
    /// <c>Database_Open</c>, quindi più handle nello stesso processo convivono.
    /// </param>
    public Database(string path, bool crossProcessLock = true)
    {
        DatabasePath = path;
        _ = crossProcessLock; /* lock: motore C (SpeedDatabaseLock_Acquire, ref-count per path) */
        Directory.CreateDirectory(DatabasePath);

        _h = NativeSpeed.Open(DatabasePath);
        if (_h < 0)
            throw new InvalidOperationException($"SPEED: apertura del database '{DatabasePath}' fallita.");

        Manifest = Manifest.Load(DatabasePath);
        NativeSpeed.SetDurability(_h, DurabilityMode == SpeedDurabilityMode.Full);
    }

    /// <summary>True se l'handle del motore C è aperto.</summary>
    internal bool IsOpen => _h > 0;

    /// <summary>
    /// Riallinea lo stato "corrente" del motore C a questa operazione: il database
    /// (con due database aperti, es. MioDb + AltroDb, le FFI devono guardare quello su
    /// cui si sta lavorando) e la TABELLA. La tabella corrente è ciò che le funzioni FFI
    /// usano quando l'alias non arriva: `SPEED.EOF(T)` è dichiarata in `speed.inc` con un
    /// parametro STRING, quindi su IL/PCode l'identificatore `T` viene valutato come
    /// variabile (stringa vuota) e `ofx_speed_eof` ricade su `gmb_db_speed_curtable`.
    /// Senza questo aggiornamento, dopo un secondo `SPEED USE` la "tabella corrente"
    /// restava l'altra e `SPEED.EOF(Cl)` leggeva il cursore sbagliato.
    /// </summary>
    private void Touch(int tableId = 0)
    {
        if (_h <= 0) return;
        NativeSpeed.MakeCurrent(_h);
        if (tableId > 0) NativeSpeed.Use(_h, tableId);
    }

    /// <summary>Handle nativo del motore C (per i servizi che devono chiamarlo direttamente).</summary>
    internal long Handle => _h;

    #region Query Execution Engine

    /// <summary>
    /// Esegue un piano di query complesso, orchestrando le fasi di join, filtro, raggruppamento,
    /// aggregazione e ordinamento, e restituisce il set di risultati finale.
    /// </summary>
    /// <param name="plan">L'oggetto QueryPlan che descrive la query da eseguire.</param>
    /// <param name="evaluator">Il callback all'Executor per la valutazione delle espressioni.</param>
    /// <returns>Una lista di dizionari, dove ogni dizionario rappresenta una riga del risultato finale.</returns>
    public List<Dictionary<string, object?>> ExecuteQuery(QueryPlan plan, ExpressionEvaluator evaluator)
    {
        var (sourceRows, whereAppliedByIndex) = ExecuteJoinPhase(plan, evaluator);
        var filteredRows = whereAppliedByIndex
            ? sourceRows
            : ExecuteWherePhase(sourceRows, plan, evaluator);
        var groupedRows = ExecuteGroupByAndHavingPhase(filteredRows.ToList(), plan, evaluator);
        var orderedRows = ExecuteOrderByPhase(groupedRows, plan, evaluator);
        return ExecuteProjectionPhase(orderedRows, plan, evaluator);
    }

    /// <summary>
    /// Esegue la fase di acquisizione dei dati sorgente, gestendo sia la scansione di una singola tabella
    /// sia un'operazione di JOIN tra due tabelle. Implementa un "Nested Loop Join" indicizzato,
    /// che itera sulla tabella esterna ("sinistra") e, per ogni riga, esegue una ricerca per chiave (SEEK)
    /// sulla tabella interna ("destra"), garantendo performance efficienti.
    /// </summary>
    /// <param name="plan">Il piano di query contenente le definizioni delle sorgenti e del join.</param>
    /// <param name="evaluator">Il delegato fornito dall'Executor per valutare la condizione di join.</param>
    /// <returns>
    /// Un <see cref="IEnumerable{T}"/> di dizionari. Ogni dizionario rappresenta una riga combinata
    /// risultante dal join (o una riga singola se non c'è join), con i nomi dei campi già qualificati
    /// con i rispettivi alias di tabella (es. "Clienti.ID", "Ordini.Importo").
    /// </returns>
    /// <exception cref="InvalidOperationException">
    /// Lanciata se la tabella o l'indice specificato nella clausola JOIN non vengono trovati nel manifest.
    /// </exception>
    private (IEnumerable<Dictionary<string, object?>> Rows, bool WhereAppliedByIndex) ExecuteJoinPhase(
        QueryPlan plan,
        ExpressionEvaluator evaluator)
    {
        IEnumerable<Dictionary<string, object?>> leftSource;
        var whereAppliedByIndex = false;

        if (plan.JoinClause is null)
        {
            var indexed = TryExecuteIndexedEqualitySource(plan);
            if (indexed is not null)
            {
                leftSource = indexed;
                whereAppliedByIndex = true;
            }
            else
            {
                leftSource = ExecuteSourcePhase(plan.FromSource.TableName);
            }
        }
        else
        {
            leftSource = TryExecuteIndexedEqualitySource(plan) ?? ExecuteSourcePhase(plan.FromSource.TableName);
        }

        if (plan.JoinClause == null)
        {
            return (QualifyRows(leftSource, plan.FromSource.Alias), whereAppliedByIndex);
        }

        if (!Manifest.TryGetTable(plan.JoinClause.RightSource.TableName, out var rightTableMeta) ||
            rightTableMeta is null)
            throw new InvalidOperationException(
                $"Tabella per il JOIN '{plan.JoinClause.RightSource.TableName}' non trovata.");

        Basic.Databases.Speed.Config.SpeedIndexDefinition? indexToUse = null;
        try { indexToUse = QueryOptimizer.ResolveJoinIndex(rightTableMeta, Manifest, plan.JoinClause.RightIndexName); }
        catch (InvalidOperationException) { indexToUse = null; }

        var joinedRows = new List<Dictionary<string, object?>>();
        if (indexToUse is not null)
        {
            var (scanSourceTableId, isIndex) = GetScanSource(rightTableMeta.Id, indexToUse.Name);
            foreach (var leftRow in leftSource)
            {
                var qualifiedLeftRow = QualifyRow(leftRow, plan.FromSource.Alias);
                var rightKeyObject = evaluator(plan.JoinClause.LeftKeyExpressionString, qualifiedLeftRow);
                var rightKeyToSeek = SpeedMarshaller.ToBytes(rightKeyObject, indexToUse.DataType, rightTableMeta.Schema);
                var foundValueBytes = Get(scanSourceTableId, rightKeyToSeek);
                if (foundValueBytes != null)
                {
                    var primaryKeyBytes = isIndex ? foundValueBytes : rightKeyToSeek;
                    var rightRowBytes = Get(rightTableMeta.Id, primaryKeyBytes);
                    if (rightRowBytes != null)
                    {
                        // Usa l'overload corretto di FromBytes che accetta solo lo schema.
                        if (SpeedMarshaller.FromBytes(rightRowBytes, rightTableMeta.Schema) is
                            Dictionary<string, object?> udtDict)
                        {
                            var rightRow = QualifyRow(udtDict, plan.JoinClause.RightSource.Alias);
                            joinedRows.Add(qualifiedLeftRow.Concat(rightRow).ToDictionary(kvp => kvp.Key, kvp => kvp.Value,
                                StringComparer.OrdinalIgnoreCase));
                        }
                    }
                }
            }
        }
        else
        {
            // Nessun INDICE sul campo di join (es. `JOIN ... ON A.id = B.id_cliente` dove B è
            // indicizzata su un altro campo): nested-loop con SCAN completo della tabella
            // destra. Prima ResolveJoinIndex lanciava → la query ritornava 0 righe (bug
            // speed/select: PCode/VM-C fanno lo scan, IL no).
            var rightRows = new List<Dictionary<string, object?>>();
            foreach (var rr in ExecuteSourcePhase(plan.JoinClause.RightSource.TableName))
                rightRows.Add(QualifyRow(rr, plan.JoinClause.RightSource.Alias));
            var rightFieldExpr = plan.JoinClause.RightSource.Alias + "." + plan.JoinClause.RightIndexName;
            foreach (var leftRow in leftSource)
            {
                var qualifiedLeftRow = QualifyRow(leftRow, plan.FromSource.Alias);
                var leftKey = evaluator(plan.JoinClause.LeftKeyExpressionString, qualifiedLeftRow);
                foreach (var rightRow in rightRows)
                {
                    var rightKey = evaluator(rightFieldExpr, rightRow);
                    if (!JoinKeysEqual(leftKey, rightKey)) continue;
                    joinedRows.Add(qualifiedLeftRow.Concat(rightRow).ToDictionary(kvp => kvp.Key, kvp => kvp.Value,
                        StringComparer.OrdinalIgnoreCase));
                }
            }
        }

        return (joinedRows, false);
    }

    /// <summary>Confronto chiave di JOIN: numerici per valore (long/int/double), altrimenti
    /// Equals (stringhe). Null non combacia mai.</summary>
    private static bool JoinKeysEqual(object? a, object? b)
    {
        if (a is null || b is null) return false;
        if (a is IConvertible && b is IConvertible && IsNumeric(a) && IsNumeric(b))
            return Convert.ToDouble(a, System.Globalization.CultureInfo.InvariantCulture)
                .Equals(Convert.ToDouble(b, System.Globalization.CultureInfo.InvariantCulture));
        return a.Equals(b);
    }
    private static bool IsNumeric(object o) =>
        o is sbyte or byte or short or ushort or int or uint or long or ulong or float or double or decimal;
    private IEnumerable<Dictionary<string, object?>> QualifyRows(
        IEnumerable<Dictionary<string, object?>> rows,
        string alias)
    {
        foreach (var row in rows)
            yield return QualifyRow(row, alias);
    }

    /// <summary>
    /// Esegue la scansione di una singola tabella sorgente, fungendo da produttore di righe
    /// per le fasi successive della pipeline di query. Recupera i metadati della tabella,
    /// itera su tutti i suoi record (usando il metodo <see cref="Scan"/>) e deserializza
    /// ogni record dal suo formato binario a un dizionario chiave-valore.
    /// </summary>
    /// <param name="tableName">Il nome della tabella da scansionare, come specificato nella clausola FROM.</param>
    /// <returns>
    /// Un <see cref="IEnumerable{T}"/> di dizionari, dove ogni dizionario rappresenta
    /// un record completo della tabella. Le chiavi del dizionario sono i nomi dei campi
    /// e i valori sono i dati deserializzati.
    /// </returns>
    /// <exception cref="InvalidOperationException">
    /// Lanciata se la tabella con il nome specificato non viene trovata nel manifest del database.
    /// </exception>
    private IEnumerable<Dictionary<string, object?>> ExecuteSourcePhase(string tableName)
    {
        if (!Manifest.TryGetTable(tableName, out var tableMeta) || tableMeta is null)
            throw new InvalidOperationException($"Tabella sorgente '{tableName}' non trovata.");

        foreach (var kvp in Scan(tableMeta.Id))
        {
            if (kvp.Value != null)
            {
                // Usa l'overload corretto di FromBytes che accetta solo lo schema.
                if (SpeedMarshaller.FromBytes(kvp.Value, tableMeta.Schema) is Dictionary<string, object?> udtDict)
                    yield return udtDict;
            }
        }
    }

    /// <summary>
    /// When WHERE is top-level AND of equalities on indexed fields, seek via the optimizer-chosen index
    /// instead of scanning the main table. ponytail: AND-only; OR/range/functions fall back to scan.
    /// </summary>
    private IEnumerable<Dictionary<string, object?>>? TryExecuteIndexedEqualitySource(QueryPlan plan)
    {
        if (plan.JoinClause is not null) return null;

        var equalities = QueryOptimizer.TryParseCompoundAndEqualities(plan.WhereClauseString, plan.FromSource.Alias);
        if (equalities is null || equalities.Count == 0) return null;

        if (!Manifest.TryGetTable(plan.FromSource.TableName, out var tableMeta) || tableMeta is null)
            return null;

        var predicates = equalities
            .Select(e => new QueryOptimizer.EqualityPredicate(e.FieldName, e.TableAlias))
            .ToList();

        var accessPlan = QueryOptimizer.SelectBestIndex(
            tableMeta,
            Manifest,
            predicates,
            predicates[0].FieldName);
        if (accessPlan is null) return null;

        var indexDef = QueryOptimizer.GetIndexDefinition(tableMeta.Schema, accessPlan.IndexName);
        if (indexDef is null) return null;

        var seekPredicate = equalities.First(e =>
            QueryOptimizer.PredicateMatchesIndex(e.FieldName, indexDef));

        var literalValue = QueryOptimizer.CoerceLiteral(seekPredicate.RawValue, indexDef.DataType);
        if (literalValue is null) return null;

        var seekKey = SpeedMarshaller.ToBytes(literalValue, indexDef.DataType, tableMeta.Schema);
        var (scanSourceTableId, isIndex) = GetScanSource(tableMeta.Id, accessPlan.IndexName);
        var foundValue = Get(scanSourceTableId, seekKey);
        if (foundValue is null) return [];

        var primaryKeyBytes = isIndex ? foundValue : seekKey;
        var rowBytes = Get(tableMeta.Id, primaryKeyBytes);
        if (rowBytes is null) return [];

        if (SpeedMarshaller.FromBytes(rowBytes, tableMeta.Schema) is not Dictionary<string, object?> row)
            return [];

        if (!QueryOptimizer.RowMatchesEqualities(row, tableMeta.Schema, equalities))
            return [];

        return [row];
    }

    /// <summary>
    /// Applica la clausola WHERE a un set di righe.
    /// </summary>
    private IEnumerable<Dictionary<string, object?>> ExecuteWherePhase(IEnumerable<Dictionary<string, object?>> rows,
        QueryPlan plan, ExpressionEvaluator evaluator)
    {
        // Controlla se la stringa 'WhereClauseString' è nulla o vuota.
        if (string.IsNullOrEmpty(plan.WhereClauseString))
        {
            return rows;
        }

        // Passa la stringa 'WhereClauseString' direttamente all'evaluator.
        return rows.Where(row => IsTrue(evaluator(plan.WhereClauseString, row)));
    }

    /// <summary>
    /// Esegue le fasi di raggruppamento (`GROUP BY`), aggregazione (es. `SUM`, `COUNT`) e
    /// filtro post-aggregazione (`HAVING`) su un set di dati pre-filtrato.
    /// Se non è presente una clausola `GROUP BY`, restituisce semplicemente le righe in input.
    /// </summary>
    /// <param name="rows">La lista delle righe (già filtrate dalla clausola `WHERE`) da processare.
    /// Questa lista viene materializzata in memoria per permettere il raggruppamento.</param>
    /// <param name="plan">Il piano di query contenente le definizioni per `GROUP BY`, `HAVING` e le proiezioni.</param>
    /// <param name="evaluator">Il delegato per valutare le espressioni di raggruppamento e le condizioni di `HAVING`.</param>
    /// <returns>
    /// Una nuova lista di dizionari, dove ogni dizionario rappresenta una singola riga aggregata.
    /// Le chiavi del dizionario sono gli alias definiti nella clausola `SELECT` (sia per i campi di
    /// raggruppamento sia per i risultati delle funzioni di aggregazione).
    /// </returns>
    private List<Dictionary<string, object?>> ExecuteGroupByAndHavingPhase(List<Dictionary<string, object?>> rows,
        QueryPlan plan, ExpressionEvaluator evaluator)
    {
        if (plan.GroupByClauseStrings == null || !plan.GroupByClauseStrings.Value.Any())
        {
            var hasAggregates = plan.Projections.Any(p => p.ExpressionString.Contains('('));
            if (!hasAggregates) return rows;
            var singleGroupRow = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
            foreach (var proj in plan.Projections)
            {
                var values = rows.Select(row => evaluator(proj.ExpressionString, row)).ToList();
                singleGroupRow[proj.Alias] = Aggregate(values, proj.ExpressionString);
            }

            return [singleGroupRow];
        }

        var groups =
            new Dictionary<ImmutableArray<object?>, List<Dictionary<string, object?>>>(
                ImmutableArrayEqualityComparer<object?>.Instance);
        foreach (var row in rows)
        {
            var key = plan.GroupByClauseStrings.Value.Select(expr => evaluator(expr, row)).ToImmutableArray();
            if (!groups.TryGetValue(key, out var groupRows))
            {
                groupRows = [];
                groups[key] = groupRows;
            }

            groupRows.Add(row);
        }

        var aggregatedRows = new List<Dictionary<string, object?>>();
        foreach (var group in groups)
        {
            var aggregatedRow = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
            foreach (var proj in plan.Projections)
            {
                if (proj.ExpressionString.Contains('('))
                {
                    var values = group.Value.Select(row => evaluator(proj.ExpressionString, row)).ToList();
                    aggregatedRow[proj.Alias] = Aggregate(values, proj.ExpressionString);
                }
                else
                {
                    aggregatedRow[proj.Alias] = evaluator(proj.ExpressionString, group.Value.First());
                }
            }

            if (!string.IsNullOrEmpty(plan.HavingClauseString) &&
                !IsTrue(evaluator(plan.HavingClauseString, aggregatedRow))) continue;
            aggregatedRows.Add(aggregatedRow);
        }

        return aggregatedRows;
    }

    /// <summary>
    /// Ordina un set di righe in memoria in base alle colonne e alle direzioni specificate
    /// nella clausola `ORDER BY` del piano di query. Se non è specificato alcun ordinamento,
    /// restituisce la lista di righe originale.
    /// </summary>
    /// <param name="rows">La lista di righe da ordinare (tipicamente il risultato della fase di raggruppamento o di filtro).</param>
    /// <param name="plan">Il piano di query da cui ottenere le definizioni di ordinamento.</param>
    /// <param name="evaluator">Il delegato per valutare le espressioni di ordinamento su ogni riga,
    /// trasformandole in valori comparabili.</param>
    /// <returns>
    /// Una nuova lista di dizionari contenente le righe ordinate secondo le specifiche.
    /// L'ordinamento è stabile e supporta più colonne con direzioni miste (ASC/DESC).
    /// </returns>
    private List<Dictionary<string, object?>> ExecuteOrderByPhase(List<Dictionary<string, object?>> rows,
        QueryPlan plan, ExpressionEvaluator evaluator)
    {
        if (plan.OrderByClauses == null || !plan.OrderByClauses.Value.Any()) return rows;

        IOrderedEnumerable<Dictionary<string, object?>>? orderedRows = null;
        for (var i = 0; i < plan.OrderByClauses.Value.Length; i++)
        {
            var orderBy = plan.OrderByClauses.Value[i];
            var keySelector = (Dictionary<string, object?> row) =>
                evaluator(orderBy.ExpressionString, row) as IComparable;
            if (i == 0)
            {
                orderedRows = orderBy.Descending ? rows.OrderByDescending(keySelector) : rows.OrderBy(keySelector);
            }
            else
            {
                orderedRows = orderBy.Descending
                    ? orderedRows!.ThenByDescending(keySelector)
                    : orderedRows!.ThenBy(keySelector);
            }
        }

        return orderedRows?.ToList() ?? rows;
    }

    /// <summary>
    /// Esegue la fase finale della pipeline di query, trasformando il set di dati intermedi
    /// nel formato di output finale definito dalla clausola `SELECT`. Per ogni riga in input,
    /// calcola il valore di ogni espressione nella lista di proiezione e lo assegna al
    /// campo con l'alias corrispondente nella riga di risultato.
    /// </summary>
    /// <param name="rows">L'enumerabile di righe processate (filtrate, raggruppate, ordinate) da proiettare.</param>
    /// <param name="plan">Il piano di query da cui ottenere la lista delle proiezioni (campi e alias).</param>
    /// <param name="evaluator">Il delegato per calcolare il valore di ogni espressione di proiezione.</param>
    /// <returns>
    /// La lista finale di dizionari, dove ogni dizionario rappresenta una riga completa
    /// del risultato della query, pronta per essere restituita all'Executor. Se la query
    /// includeva un `GROUP BY`, questo metodo si occupa principalmente di assicurare che
    /// le colonne abbiano gli alias corretti, dato che i valori sono già stati calcolati.
    /// </returns>
    private List<Dictionary<string, object?>> ExecuteProjectionPhase(IEnumerable<Dictionary<string, object?>> rows,
        QueryPlan plan, ExpressionEvaluator evaluator)
    {
        if (plan.GroupByClauseStrings != null && plan.GroupByClauseStrings.Value.Any()) return rows.ToList();

        var finalResults = new List<Dictionary<string, object?>>();
        foreach (var row in rows)
        {
            var projectedRow = new Dictionary<string, object?>(StringComparer.OrdinalIgnoreCase);
            foreach (var projection in plan.Projections)
            {
                projectedRow[projection.Alias] = evaluator(projection.ExpressionString, row);
            }

            finalResults.Add(projectedRow);
        }

        return finalResults;
    }

    #endregion

    #region Public API (CRUD, cursori, transazioni)

    /// <summary>Chiude l'handle del motore C e rilascia il lock cross-process.</summary>
    public void Dispose()
    {
        if (_h > 0)
        {
            try { NativeSpeed.Close(_h); } catch { }
            _h = 0;
        }
    }

    /// <summary>Forza fsync (durabilità) su tutti i WAL attivi del motore C.</summary>
    public void FlushDurability()
    {
        if (_h > 0) NativeSpeed.FlushDurability(_h);
    }

    /// <summary>Differisce fsync come bulk-load; <see cref="EndGroupCommit"/> chiude il gruppo.</summary>
    public void BeginGroupCommit()
    {
        if (_h > 0) NativeSpeed.BeginGroupCommit(_h);
        IsGroupCommitActive = true;
    }

    /// <summary>Termina la sessione group-commit (fsync unico se la durabilità è Full).</summary>
    public void EndGroupCommit()
    {
        if (_h > 0) NativeSpeed.EndGroupCommit(_h);
        IsGroupCommitActive = false;
    }

    /// <summary>SPEED non espone transazioni utente nel motore C: BEGIN/ROLLBACK non hanno
    /// effetto, COMMIT equivale al flush della durabilità. Restano per compatibilità dell'API
    /// usata da <see cref="RefreshView"/>.</summary>
    public void BeginTransaction() { }
    public void Commit() => FlushDurability();
    public void Rollback() { }

    /// <summary>Scrittura in blocco (group-commit unico) di più coppie chiave→valore.</summary>
    public void SetMany(int tableId, IReadOnlyList<KeyValuePair<byte[], byte[]>> entries)
    {
        if (_h <= 0 || entries.Count == 0) return;
        BeginGroupCommit();
        try
        {
            foreach (var entry in entries) NativeSpeed.Set(_h, tableId, entry.Key, entry.Value);
        }
        finally { EndGroupCommit(); }
    }

    /// <summary>Scrive (o sostituisce) una coppia chiave→valore.</summary>
    public void Set(int tableId, byte[] key, byte[] value)
    {
        if (_h <= 0) throw new InvalidOperationException("SPEED: database non aperto.");
        Touch(tableId);
        NativeSpeed.Set(_h, tableId, key, value);
    }

    /// <summary>Rimuove fisicamente una coppia chiave→valore.</summary>
    public void Delete(int tableId, byte[] key)
    {
        if (_h > 0) NativeSpeed.Delete(_h, tableId, key);
    }

    /// <summary>Legge il valore associato a una chiave (null se assente).</summary>
    public byte[]? Get(int tableId, byte[] key) => _h > 0 ? NativeSpeed.Get(_h, tableId, key) : null;

    /// <summary>
    /// Snapshot (non distruttivo, indipendente dai cursori) di tutte le coppie vive della
    /// tabella. Gli intervalli <paramref name="startKey"/>/<paramref name="endKey"/> sono
    /// applicati qui (inclusivo/esclusivo) perché il motore C espone la scansione completa.
    /// </summary>
    public IEnumerable<KeyValuePair<byte[], byte[]?>> Scan(int tableId, byte[]? startKey = null, byte[]? endKey = null)
    {
        if (_h <= 0) yield break;
        foreach (var (k, v) in NativeSpeed.Scan(_h, tableId))
        {
            if (startKey is not null && k.AsSpan().SequenceCompareTo(startKey) < 0) continue;
            if (endKey is not null && k.AsSpan().SequenceCompareTo(endKey) >= 0) continue;
            yield return new KeyValuePair<byte[], byte[]?>(k, v);
        }
    }

    /// <summary>
    /// Trova-o-crea una tabella con lo schema dato. La creazione (manifest + directory) la
    /// esegue il motore C; lo schema memorizzato è quello del manifest riletto.
    /// </summary>
    public TableMetadata CreateTable(Config.SpeedSchema schema)
    {
        if (_h <= 0) throw new InvalidOperationException("SPEED: database non aperto.");
        var fieldsCsv = string.Join(",", schema.Fields.Select(f => $"{f.Name}:{NativeSpeed.TypeName(f.DataType)}:{f.Length}"));
        var id = NativeSpeed.CreateTable(_h, schema.TypeName, fieldsCsv);
        if (id <= 0)
            throw new InvalidOperationException($"SPEED: creazione della tabella '{schema.TypeName}' fallita.");
        ReloadManifest();
        if (!Manifest.TryGetTable(id, out var meta) || meta is null)
            throw new InvalidOperationException($"SPEED: tabella '{schema.TypeName}' assente dal manifest dopo la creazione.");
        return meta;
    }

    /// <summary>Registra un valutatore per chiavi d'indice complesse (compatibilità API: il
    /// calcolo della chiave avviene nel motore C).</summary>
    public void SetIndexKeyEvaluator(int mainTableId, ExpressionEvaluator evaluator)
    {
        ArgumentNullException.ThrowIfNull(evaluator);
        _indexKeyEvaluators[mainTableId] = evaluator;
    }

    /// <summary>Rilegge il manifest scritto dal motore C (dopo una modifica di schema).</summary>
    private void ReloadManifest() => Manifest = Manifest.Load(DatabasePath);

    #endregion

    #region Schema Modification (Index & View Management)

    /// <summary>Rimuove un indice secondario (definizione + tabella-indice).</summary>
    public void DropIndex(int mainTableId, string indexName)
    {
        if (_h <= 0) return;
        NativeSpeed.DropIndex(_h, mainTableId, indexName);
        ReloadManifest();
    }

    /// <summary>Rimuove una vista materializzata (la sua tabella fisica).</summary>
    public void DropView(string viewName)
    {
        if (_h <= 0) return;
        NativeSpeed.DropView(_h, viewName);
        ReloadManifest();
    }

    /// <summary>
    /// Ripopola una vista: riesegue il piano e riscrive la tabella fisica con lo stesso schema.
    /// </summary>
    public void RefreshView(string viewName, QueryPlan plan, ExpressionEvaluator evaluator)
    {
        if (!Manifest.TryGetTable(viewName, out var viewMeta) || viewMeta is null)
            throw new InvalidOperationException($"Vista '{viewName}' non trovata.");

        var originalSchema = viewMeta.Schema;
        DropView(viewName);
        var newMeta = CreateTable(originalSchema);
        var newRows = ExecuteQuery(plan, evaluator);

        BeginGroupCommit();
        try
        {
            foreach (var row in newRows)
            {
                var pkField = newMeta.Schema.PrimaryKey;
                if (!row.TryGetValue(pkField.Name, out var pkValue))
                    throw new InvalidOperationException(
                        $"La query per la vista '{viewName}' non produce un valore per la sua chiave primaria '{pkField.Name}'.");
                var keyBytes = SpeedMarshaller.ToBytes(pkValue, pkField.DataType, newMeta.Schema);
                var valueBytes = SpeedMarshaller.ToBytes(row, newMeta.Schema);
                Set(newMeta.Id, keyBytes, valueBytes);
            }
        }
        finally { EndGroupCommit(); }
    }

    #endregion

    #region Navigazione e Cursori

    /// <summary>Imposta l'indice attivo per la navigazione su una tabella.</summary>
    public bool SetOrder(int tableId, string indexName)
    {
        if (_h <= 0) return false;
        Touch(tableId);
        var cursor = GetCursor(tableId);
        cursor.ActiveIndexName = string.IsNullOrEmpty(indexName) ? cursor.PrimaryKeyName : indexName;
        return NativeSpeed.SetOrder(_h, tableId, indexName) == 0;
    }

    /// <summary>Posiziona il cursore sul primo record, secondo l'ordine attivo.</summary>
    public bool GoTop(int tableId)
    {
        if (_h <= 0) return false;
        Touch(tableId);
        return NativeSpeed.GoTop(_h, tableId) == 0;
    }

    /// <summary>Posiziona il cursore sull'ultimo record, secondo l'ordine attivo.</summary>
    public bool GoBottom(int tableId)
    {
        if (_h <= 0) return false;
        Touch(tableId);
        return NativeSpeed.GoBottom(_h, tableId) == 0;
    }

    /// <summary>Muove il cursore di <paramref name="recordCount"/> posizioni (negativo = indietro).</summary>
    public bool Skip(int tableId, int recordCount = 1)
    {
        if (_h <= 0 || recordCount == 0) return false;
        Touch(tableId);
        return NativeSpeed.Skip(_h, tableId, recordCount) == 0;
    }

    /// <summary>Imposta (o rimuove, con espressione vuota) il filtro di navigazione: il
    /// predicato è valutato dal MOTORE C durante GO/SKIP, quindi è lo stesso su tutte le
    /// gambe (prima IL/PCode filtravano nel driver gestito e VM/C/C99 nel C).</summary>
    public void SetFilter(string? filterExpression, int tableId = 0)
    {
        if (_h <= 0) return;
        Touch(tableId);
        NativeSpeed.SetFilter(_h, filterExpression);
    }

    /// <summary>True se il cursore della tabella è oltre l'ultimo record (stato del MOTORE C).</summary>
    public bool Eof(int tableId)
    {
        if (_h <= 0) return true;
        Touch(tableId);
        return NativeSpeed.Eof(_h, tableId) != 0;
    }

    /// <summary>True se il cursore della tabella è prima del primo record (stato del MOTORE C).</summary>
    public bool Bof(int tableId)
    {
        if (_h <= 0) return true;
        Touch(tableId);
        return NativeSpeed.Bof(_h, tableId) != 0;
    }

    /// <summary>Record alla posizione corrente del cursore (null se nessuna posizione valida).</summary>
    public byte[]? GetCurrent(int tableId)
    {
        if (_h <= 0) return null;
        Touch(tableId);
        return NativeSpeed.GetCurrent(_h, tableId);
    }

    /// <summary>Cerca un record per chiave (primaria o dell'indice attivo) e vi posiziona il cursore.</summary>
    public bool Seek(int tableId, byte[] keyToSeek, string? indexName)
    {
        if (_h <= 0 || keyToSeek.Length == 0) return false;
        Touch(tableId);
        var cursor = GetCursor(tableId);
        var target = string.IsNullOrEmpty(indexName) ? cursor.ActiveIndexName : indexName;
        return NativeSpeed.Seek(_h, tableId, keyToSeek, target) == 0;
    }

    #endregion

    #region Metodi Helper per Query

    /// <summary>
    /// Determina se un valore rappresenta la verità secondo la logica del linguaggio BASIC (booleano true o numero diverso da zero).
    /// </summary>
    /// <param name="value">Il valore da controllare.</param>
    /// <returns>True se il valore è "truthy", altrimenti False.</returns>
    private bool IsTrue(object? value) => value switch
    {
        bool b => b,
        int i => i != 0,
        long l => l != 0,
        double d => d != 0.0,
        decimal m => m != 0.0m,
        _ => false
    };

    /// <summary>
    /// Prepara una riga di dati per la valutazione qualificando ogni nome di campo con l'alias della sua tabella.
    /// </summary>
    /// <param name="row">Il dizionario che rappresenta la riga.</param>
    /// <param name="alias">L'alias della tabella da anteporre ai nomi dei campi.</param>
    /// <returns>Un nuovo dizionario con le chiavi qualificate (es. "ID" -> "Clienti.ID").</returns>
    private Dictionary<string, object?> QualifyRow(Dictionary<string, object?> row, string alias)
    {
        return row.ToDictionary(kvp => $"{alias}.{kvp.Key}", kvp => kvp.Value, StringComparer.OrdinalIgnoreCase);
    }

    /// <summary>
    /// Calcola una funzione di aggregazione su una lista di valori.
    /// </summary>
    /// <param name="values">La lista di valori su cui calcolare l'aggregazione.</param>
    /// <param name="expression">La stringa dell'espressione di aggregazione (es. "SUM(Importo)").</param>
    /// <returns>Il risultato dell'aggregazione.</returns>
    private object? Aggregate(List<object?> values, string expression)
    {
        var funcName = expression[..expression.IndexOf('(')].Trim().ToUpperInvariant();
        var numericValues = values.Where(v => v != null).Select(v =>
        {
            try
            {
                return Convert.ToDecimal(v);
            }
            catch
            {
                return (decimal?)null;
            }
        }).Where(v => v.HasValue).ToList();

        return funcName switch
        {
            "COUNT" => (long)values.Count,
            "SUM" => numericValues.Sum(v => v.GetValueOrDefault()),
            "AVG" => numericValues.Count != 0 ? numericValues.Average(v => v.GetValueOrDefault()) : 0m,
            "MIN" => values.Min(),
            "MAX" => values.Max(),
            _ => null
        };
    }

    #endregion

    #region Metodi Helper

    /// <summary>
    /// Restituisce il cursore (specchio gestito) di una tabella, rileggendo dal motore C
    /// posizione corrente, EOF e BOF: il cursore vero vive nel C.
    /// </summary>
    internal TableCursor GetCursor(int tableId)
    {
        var cursor = _cursors.GetOrAdd(tableId, id =>
        {
            var pkName = Manifest.TryGetTable(id, out var meta) && meta is not null
                ? meta.Schema.PrimaryKey.Name
                : "ID";
            return new TableCursor(id, pkName);
        });
        RefreshCursor(cursor);
        return cursor;
    }

    /// <summary>Rilegge dal motore C lo stato del cursore (chiavi, EOF, BOF).</summary>
    private void RefreshCursor(TableCursor cursor)
    {
        if (_h <= 0) return;
        var primaryKey = NativeSpeed.GetCurrentKey(_h, cursor.TableId);
        if (primaryKey is null || primaryKey.Length == 0) cursor.ClearPosition();
        else cursor.SetPosition(NativeSpeed.GetCurrentIndexKey(_h, cursor.TableId) ?? primaryKey, primaryKey);
        cursor.Bof = NativeSpeed.Bof(_h, cursor.TableId) != 0;
        cursor.Eof = NativeSpeed.Eof(_h, cursor.TableId) != 0;
    }

    /// <summary>
    /// Determina quale tabella scansionare (dati principale o tabella-indice) in base
    /// all'indice attivo. I nomi delle tabelle-indice sono quelli del manifest del motore C.
    /// </summary>
    private (int tableId, bool isIndex) GetScanSource(int mainTableId, string indexName)
    {
        if (!Manifest.TryGetTable(mainTableId, out var mainTableMeta) || mainTableMeta is null)
            throw new InvalidOperationException($"Tabella con ID {mainTableId} non trovata.");
        if (indexName.Equals(mainTableMeta.Schema.PrimaryKey.Name, StringComparison.OrdinalIgnoreCase))
            return (mainTableId, false);

        var indexTableName = QueryOptimizer.GetIndexTableName(mainTableMeta.Name, indexName);
        if (Manifest.TryGetTable(indexTableName, out var indexTableMeta) && indexTableMeta is not null)
            return (indexTableMeta.Id, true);

        throw new InvalidOperationException($"Indice '{indexName}' non trovato per la tabella '{mainTableMeta.Name}'.");
    }

    #endregion
}
