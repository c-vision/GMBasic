// FILE: Basic.ISAM.IsamOfflineToolkit

using System.Collections.Immutable;
using System.Runtime.InteropServices;
using System.Text.Json;
using Basic.Databases;
using Basic.ISAM;

namespace Basic.Tools.Isam;

/// <summary>
/// Offline read helpers for ISAM tooling (CLI, REPL, tests) without the BASIC interpreter.
/// Schema is always loaded from the embedded ISCH block in the file.
/// </summary>
public static class IsamOfflineToolkit
{
    public const int PageSize = 4096;

    /// <summary>
    /// Replays WAL entries into the main ISAM file (same as engine startup recovery).
    /// </summary>
    /// <param name="filePath">Path to the .isdb file.</param>
    public static void RecoverWal(string filePath)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        var rc = NativeIsam.OfflineRecoverWal(filePath);
        if (rc != 0)
            throw new InvalidOperationException($"ISAM WAL recover fallito (gmb_db rc={rc}): {filePath}");
    }

    /// <summary>
    /// Repairs a corrupt ISAM file offline: WAL recover, header prep, manifest refresh, index rebuild.
    /// Delegato al motore C (`IsamOfflineToolkit_Repair`: prepare + open + reindex).
    /// </summary>
    /// <param name="filePath">Path to the .isdb file.</param>
    /// <param name="evaluator">Key expression evaluator for index operations.</param>
    public static void Repair(string filePath, KeyExpressionEvaluatorCallback evaluator)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        ArgumentNullException.ThrowIfNull(evaluator);   // compatibilità API: le chiavi le valuta il C
        if (!File.Exists(filePath))
            throw new FileNotFoundException("ISAM file not found.", filePath);
        var rc = NativeIsam.OfflineRepair(filePath);
        if (rc != 0)
            throw new InvalidOperationException($"ISAM repair fallito (gmb_db rc={rc}): {filePath}");
    }

    /// <summary>
    /// Reads header, schema, and file size without opening a full engine.
    /// </summary>
    /// <param name="filePath">Path to the .isdb file.</param>
    /// <returns>Header + schema snapshot.</returns>
    public static IsamFileSnapshot ReadSnapshot(string filePath)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        if (!File.Exists(filePath))
        {
            throw new FileNotFoundException("ISAM file not found.", filePath);
        }

        using var stream = new FileStream(filePath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        var header = ReadHeader(stream);
        ValidateMagic(header);

        // Schema dal motore C (IsamOfflineToolkit_SchemaJson): un solo parser dell'ISCH.
        var schema = ParseSchemaJson(NativeIsam.SchemaJson(filePath));

        return new IsamFileSnapshot(
            filePath,
            header,
            schema,
            stream.Length);
    }

    /// <summary>
    /// Opens the file with the C engine (the same as IL/PCode/VM-C/C99) using the schema from
    /// disk and a synthetic UDT for record I/O.
    /// </summary>
    /// <param name="filePath">Path to the .isdb file.</param>
    /// <returns>Opened engine; caller must dispose.</returns>
    public static NativeIsamEngine OpenEngine(string filePath)
    {
        var snapshot = ReadSnapshot(filePath);
        var udt = BuildMinimalUdt(snapshot.Schema);
        return NativeIsamEngine.OpenExisting(filePath, snapshot.Schema, udt);
    }

    /// <summary>
    /// Replays a <c>.repl</c> sidecar log onto a secondary ISAM file.
    /// </summary>
    /// <param name="replLogPath">Path to the replication log.</param>
    /// <param name="targetIsdbPath">Path to the secondary .isdb file.</param>
    /// <param name="evaluator">Key expression evaluator for index operations.</param>
    /// <returns>Number of log lines applied.</returns>
    public static int ApplyReplicationLog(
        string replLogPath,
        string targetIsdbPath,
        KeyExpressionEvaluatorCallback evaluator)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(replLogPath);
        ArgumentException.ThrowIfNullOrWhiteSpace(targetIsdbPath);
        ArgumentNullException.ThrowIfNull(evaluator);   // compatibilità API
        using var engine = OpenEngine(targetIsdbPath);
        return engine.ApplyReplication(replLogPath);
    }

    public static int FollowReplicationLog(
        string replLogPath,
        string targetIsdbPath,
        KeyExpressionEvaluatorCallback evaluator,
        string? checkpointPath = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(replLogPath);
        ArgumentException.ThrowIfNullOrWhiteSpace(targetIsdbPath);
        ArgumentNullException.ThrowIfNull(evaluator);   // compatibilità API
        using var engine = OpenEngine(targetIsdbPath);
        return engine.FollowReplication(replLogPath, checkpointPath);
    }

    /// <summary>
    /// Ships pending <c>.repl</c> lines to a TCP receiver (primary side) — C
    /// <c>ReplicationTcpShipper_ShipOnce</c> (ACK/offset/checkpoint identici al mittente managed).
    /// </summary>
    public static int ShipReplicationTcp(
        string replLogPath,
        string host,
        int port,
        string? shipCheckpointPath = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(replLogPath);
        ArgumentException.ThrowIfNullOrWhiteSpace(host);
        if (port is <= 0 or > 65535)
            throw new ArgumentOutOfRangeException(nameof(port), port, "Port must be 1-65535.");
        if (!File.Exists(replLogPath))
            throw new FileNotFoundException("Replication log not found.", replLogPath);

        var shipped = NativeIsam.ReplicationShipOnce(replLogPath, host, port, shipCheckpointPath);
        if (shipped < 0)
            throw new InvalidOperationException($"Replication ship fallito (gmb_db rc={shipped}): {replLogPath}");
        return shipped;
    }

    /// <summary>
    /// Listens once on <paramref name="port"/> and applies received replication lines to a secondary ISAM file.
    /// </summary>
    public static int ReceiveReplicationTcp(
        int port,
        string targetIsdbPath,
        KeyExpressionEvaluatorCallback evaluator,
        string? checkpointPath = null)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(targetIsdbPath);
        ArgumentNullException.ThrowIfNull(evaluator);   // compatibilità API
        using var engine = OpenEngine(targetIsdbPath);
        // Ricezione + apply nel motore C (gmb_db_isam_replication_recv): il checkpoint è
        // gestito dal motore; il parametro resta per compatibilità.
        _ = checkpointPath;
        return engine.ReplicationRecvTcp(port, checkpointPath);
    }

    /// <summary>
    /// Builds a minimal <see cref="UserDefinedType"/> from an on-disk schema (field names + CLR types only).
    /// </summary>
    /// <param name="schema">On-disk ISAM schema.</param>
    /// <returns>Runtime UDT for record I/O.</returns>
    public static UserDefinedType BuildMinimalUdt(Config.IsamSchema schema)
    {
        ArgumentNullException.ThrowIfNull(schema);
        var fields = new List<TypeField>(schema.Fields.Count);
        var nextId = 3000;
        foreach (var field in schema.Fields)
        {
            fields.Add(new TypeField(
                nextId++,
                Token(field.Name),
                field.DataType,
                ImmutableArray<Expr>.Empty,
                null));
        }

        var typeToken = Token(schema.TypeName);
        return new UserDefinedType(nextId++, typeToken, [..fields], SymbolFlags.None)
        {
            OriginalName = typeToken,
        };
    }

    /// <summary>
    /// Reads one B+ page (4096 bytes) and checksum metadata.
    /// </summary>
    /// <param name="filePath">Path to the .isdb file.</param>
    /// <param name="pageNumber">Zero-based page index.</param>
    /// <returns>Page bytes and checksum validation result.</returns>
    public static IsamPageInspection InspectPage(string filePath, int pageNumber)
    {
        ArgumentException.ThrowIfNullOrWhiteSpace(filePath);
        if (pageNumber < 0)
        {
            throw new ArgumentOutOfRangeException(nameof(pageNumber));
        }

        var offset = (long)pageNumber * PageSize;
        var page = new byte[PageSize];
        using var stream = new FileStream(filePath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite);
        if (offset + PageSize > stream.Length)
        {
            throw new ArgumentOutOfRangeException(
                nameof(pageNumber),
                $"Page {pageNumber} at offset {offset} extends past file length {stream.Length}.");
        }

        stream.Seek(offset, SeekOrigin.Begin);
        stream.ReadExactly(page, 0, PageSize);

        var checksumOk = NativeIsam.PageChecksumTryValidate(page, out var storedChecksum) == 1;
        return new IsamPageInspection(pageNumber, offset, page, storedChecksum, checksumOk);
    }

    /// <summary>
    /// Serializes schema metadata to JSON for CLI export.
    /// </summary>
    /// <param name="schema">ISAM schema.</param>
    /// <returns>Indented JSON.</returns>
    public static string SchemaToJson(Config.IsamSchema schema)
    {
        ArgumentNullException.ThrowIfNull(schema);
        var payload = new
        {
            schema.TypeName,
            PrimaryKey = IndexToJson(schema.PrimaryKey),
            SecondaryKeys = schema.SecondaryKeys.Select(IndexToJson).ToArray(),
            Fields = schema.Fields.Select(f => new
            {
                f.Name,
                Type = f.DataType.GetType().Name,
                f.Length,
            }).ToArray(),
        };

        return JsonSerializer.Serialize(payload, new JsonSerializerOptions { WriteIndented = true });
    }

    private static object IndexToJson(Config.IndexDefinition index) => new
    {
        index.Name,
        index.KeyExpression,
        index.KeyLength,
        index.IsUnique,
        index.IsUnsafe,
    };

    private static Config.FileHeader ReadHeader(Stream stream)
    {
        stream.Seek(0, SeekOrigin.Begin);
        var headerSize = Marshal.SizeOf<Config.FileHeader>();
        var buffer = new byte[headerSize];
        stream.ReadExactly(buffer, 0, buffer.Length);
        using var ms = new MemoryStream(buffer);
        return MarshalHelper.ReadStructure<Config.FileHeader>(ms);
    }

    private static void ValidateMagic(Config.FileHeader header)
    {
        for (var i = 0; i < Config.MagicBytes.Length; i++)
        {
            if (header.Magic[i] != Config.MagicBytes[i])
            {
                throw new InvalidDataException("Not a valid ISAM file.");
            }
        }
    }

    private static Config.IsamSchema ParseSchemaJson(string json)
    {
        using var doc = System.Text.Json.JsonDocument.Parse(json);
        var root = doc.RootElement;
        var typeName = root.TryGetProperty("typeName", out var tn) ? tn.GetString() ?? "" : "";
        var primaryKey = ParseIndex(root.GetProperty("primaryKey"));
        var secondary = new List<Config.IndexDefinition>();
        if (root.TryGetProperty("secondaryKeys", out var secs)
            && secs.ValueKind == System.Text.Json.JsonValueKind.Array)
        {
            foreach (var s in secs.EnumerateArray())
                secondary.Add(ParseIndex(s));
        }

        var fields = new List<Config.IsamFieldSchema>();
        foreach (var f in root.GetProperty("fields").EnumerateArray())
        {
            var name = f.TryGetProperty("name", out var n) ? n.GetString() ?? "" : "";
            var typeCode = f.TryGetProperty("type", out var t) ? t.GetString() ?? "StringType" : "StringType";
            var length = f.TryGetProperty("length", out var l) ? l.GetInt32() : 0;
            fields.Add(new Config.IsamFieldSchema(name, CreateDataType(typeCode, length), length));
        }

        return new Config.IsamSchema(typeName, fields, primaryKey, secondary);
    }

    private static Config.IndexDefinition ParseIndex(System.Text.Json.JsonElement e) => new(
        e.TryGetProperty("name", out var n) ? n.GetString() ?? "" : "",
        e.TryGetProperty("keyExpression", out var ke) ? ke.GetString() ?? "" : "",
        e.TryGetProperty("keyLength", out var kl) ? kl.GetInt32() : 0,
        e.TryGetProperty("isUnique", out var iu) && iu.GetBoolean(),
        e.TryGetProperty("isUnsafe", out var iuf) && iuf.GetBoolean(),
        e.TryGetProperty("partialPredicate", out var pp) && !string.IsNullOrWhiteSpace(pp.GetString())
            ? pp.GetString()
            : null);

    private static DataType CreateDataType(string typeCode, int length) => typeCode switch
    {
        nameof(StringType) => new StringType(length > 0 ? length : null),
        nameof(JsonType) => new JsonType(),
        nameof(BitType) => new BitType(),
        nameof(ByteType) => new ByteType(),
        nameof(SByteType) => new SByteType(),
        nameof(IntegerType) => new IntegerType(),
        nameof(UIntegerType) => new UIntegerType(),
        nameof(LongType) => new LongType(),
        nameof(ULongType) => new ULongType(),
        nameof(QuadType) => new QuadType(),
        nameof(UQuadType) => new UQuadType(),
        nameof(SingleType) => new SingleType(),
        nameof(DoubleType) => new DoubleType(),
        nameof(CurrencyType) => new CurrencyType(),
        nameof(DateType) => new DateType(),
        nameof(TimeType) => new TimeType(),
        nameof(TimeSpanType) => new TimeSpanType(),
        nameof(DateTimeType) => new DateTimeType(),
        _ => new StringType(length > 0 ? length : null),
    };

    private static Token Token(string lexeme) =>
        new(TokenKind.Identifier, lexeme, null, new SourcePosition(0, 1, 1));
}

/// <summary>Header + schema snapshot for offline tooling.</summary>
public sealed record IsamFileSnapshot(
    string FilePath,
    Config.FileHeader Header,
    Config.IsamSchema Schema,
    long FileSize);

/// <summary>Single B+ page inspection result.</summary>
public sealed record IsamPageInspection(
    int PageNumber,
    long Offset,
    byte[] PageBytes,
    uint StoredChecksum,
    bool ChecksumValid);
