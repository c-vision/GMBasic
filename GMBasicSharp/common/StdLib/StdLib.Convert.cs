// StdLib/StdLib.Convert.cs
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Convert — namespace 'CONVERT'
 * 13 funzioni (AST) + 18 FFI in convert.inc | 4 comandi | 0 tipi | 0 costanti
 *
 * FUNZIONI (31):
 *   Batch
 *   Close
 *   CodeBlocks
 *   Extract
 *   ExtractEngine
 *   Format
 *   Formats
 *   Headings
 *   Html
 *   Images
 *   Links
 *   Markdown
 *   MdImages
 *   Metadata
 *   Open
 *   PageCount
 *   Parse
 *   Query
 *   Render
 *   RenderHtml
 *   RenderText
 *   Search
 *   Strip
 *   Tables
 *   Text
 *   ToHtml
 *   ToMd
 *   ToText
 *   Tree
 *   Validate
 *   Web
 * COMANDI (4):
 *   CONVBAT
 *   EXTRACT
 *   RENDER
 *   WEB2MD
    ==== GMB-STDLIB-AUDIT-END ==== */

using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    private void CreateConvertNamespace()
    {
        const string ns = "CONVERT";
        var pub = SymbolFlags.IsPublic;
        var procedures = new ProcedureDefinition[]
        {
            // Conversione documentale (ToMd/ToHtml/ToText/Batch/Web/Formats, API a handle
            // PDF, Extract/ExtractEngine) → FFI in shared/include/convert.inc (libgmb_bsp,
            // motore gmb_doc_c). Restano builtin le funzioni Markdown AST (sotto).
            // Fase 5 — Markdown AST.
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdParse, "Parse"), [P("text", false)], new JsonType(), TokenKind.MdParse, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdHeadings, "Headings"), [P("doc", false), P("level", true)], new ListType(new JsonType()), TokenKind.MdHeadings, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdLinks, "Links"), [P("doc", false)], new ListType(new JsonType()), TokenKind.MdLinks, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdImages, "MdImages"), [P("doc", false)], new ListType(new JsonType()), TokenKind.MdImages, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdTables, "Tables"), [P("doc", false)], new ListType(new JsonType()), TokenKind.MdTables, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdCodeBlocks, "CodeBlocks"), [P("doc", false)], new ListType(new JsonType()), TokenKind.MdCodeBlocks, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdTree, "Tree"), [P("doc", false)], new StringType(), TokenKind.MdTree, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdToHtml, "RenderHtml"), [P("doc", false)], new StringType(), TokenKind.MdToHtml, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdToText, "RenderText"), [P("doc", false)], new StringType(), TokenKind.MdToText, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdValidate, "Validate"), [P("text", false)], new StringType(), TokenKind.MdValidate, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdQuery, "Query"), [P("doc", false), P("selector", false)], new ListType(new JsonType()), TokenKind.MdQuery, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdStrip, "Strip"), [P("text", false)], new StringType(), TokenKind.MdStrip, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, pub, T(TokenKind.MdFormat, "Format"), [P("doc", false)], new StringType(), TokenKind.MdFormat, ExecutionKind: NativeExecutionKind.Pure),
        };
        RegisterBuiltinNamespace(ns, procedures, new Dictionary<string, DataType>());
        RegisterCommand(TokenKind.ConvDoc, "CONVERT", ns, Parser.ParseConvertStatement);
        RegisterCommand(TokenKind.CvtBatch, "CONVBAT", ns, Parser.ParseConvertBatchStatement);
        RegisterCommand(TokenKind.WebToMd, "WEB2MD", ns, Parser.ParseWebToMdStatement);
    }
}
