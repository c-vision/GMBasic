// StdLib/StdLib.VectorDb.cs
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: VectorDb — namespace 'VECTORDB'
 * 11 funzioni | 0 comandi | 0 tipi | 0 costanti
 *
 * FUNZIONI (28):
 *   Count
 *   Embed
 *   EnsureCollection
 *   GenTest
 *   IndexMeta
 *   IndexText
 *   ListCollections
 *   LoadDocuments
 *   PurgeDeprecated
 *   RemoveSource
 *   Search
    ==== GMB-STDLIB-AUDIT-END ==== */

using System.Collections.Immutable;

namespace Basic;

/// <summary>
/// Namespace VECTORDB — database vettoriale autonoma su SQLite.
/// Modulo DATABASE a sé stante (come DBF/ISAM/SPEED/SQL): gli AI lo USANO,
/// non lo sostituiscono. Funzioni qualificate con parentesi; i comandi sono
/// legacy a spazio (Parser.Stmt.VectorDb.cs).
/// </summary>
public sealed partial class StdLib
{
    private void CreateVectorDbNamespace()
    {
        const string ns = "VECTORDB";
        var pub = SymbolFlags.IsPublic;
        var procedures = new ProcedureDefinition[]
        {
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorEmbed, "Embed"), [P("text", false), P("dimensions", true)], new ArrayType(new SingleType()), TokenKind.AiVectorEmbed, ExecutionKind: NativeExecutionKind.Pure),
            // EnsureCollection/RemoveSource ritornano DOUBLE sui 4 backend (-1.0 = errore):
            // erano dichiarati LongType/IntegerType, quindi un `DIM e = VECTORDB.ENSURECOLLECTION(...)`
            // creava un locale INTEGER e lo stloc di un double in int64 produceva valori
            // spazzatura nel percorso IL NON ottimizzato (-4.6e18 invece di -1: ILOptim mascherava
            // il difetto). Firme runtime: IlRuntime.AiVectorEnsureCollection → double,
            // IlRuntime.AiVectorRemoveSource → double; PCode/VM/C/C99 identici.
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorEnsureCollection, "EnsureCollection"), [P("db", false), P("coll", false), P("dims", true), P("format", true)], new DoubleType(), TokenKind.AiVectorEnsureCollection, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorIndexText, "IndexText"), [P("db", false), P("coll", false), P("docId", false), P("text", false)], new LongType(), TokenKind.AiVectorIndexText, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorIndexMeta, "IndexMeta"), [P("db", false), P("coll", false), P("docId", false), P("text", false), P("meta", true)], new LongType(), TokenKind.AiVectorIndexMeta, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorRemoveSource, "RemoveSource"), [P("db", false), P("coll", false), P("sourceId", false)], new DoubleType(), TokenKind.AiVectorRemoveSource, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorPurgeDeprecated, "PurgeDeprecated"), [P("db", false), P("coll", false)], new DoubleType(), TokenKind.AiVectorPurgeDeprecated, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorCountEmbeddings, "Count"), [P("db", false), P("coll", false)], new LongType(), TokenKind.AiVectorCountEmbeddings, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorSearch, "Search"), [P("db", false), P("coll", false), P("query", false), P("topK", false), P("hybrid", true), P("filter", true), P("reranker", true), P("minEvidence", true), P("explain", true)], new StringType(), TokenKind.AiVectorSearch, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorListCollections, "ListCollections"), [P("db", false)], new StringType(), TokenKind.AiVectorListCollections, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorLoadDocuments, "LoadDocuments"), [P("db", false), P("coll", false), P("path", false), P("pattern", true), P("loader", true)], new IntegerType(), TokenKind.AiVectorLoadDocuments, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.AiVectorGenTest, "GenTest"), [P("collection", false), P("n", false), P("types", false)], new StringType(), TokenKind.AiVectorGenTest, ExecutionKind: NativeExecutionKind.Pure),
        };
        RegisterBuiltinNamespace(ns, procedures, new Dictionary<string, DataType>());
    }
}
