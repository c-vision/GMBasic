// StdLib/StdLib.Convert.cs
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Convert — namespace 'CONVERT'
 * 31 funzioni FFI in convert.inc | 4 comandi | 0 tipi | 0 costanti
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
            // Tutte le 31 funzioni sono FFI in shared/include/convert.inc: la conversione
            // documentale (ToMd/ToHtml/ToText/Batch/Web/Formats, API a handle PDF,
            // Extract/ExtractEngine) usa gmb_doc_c, il Markdown AST
            // (PARSE/HEADINGS/LINKS/MDIMAGES/TABLES/CODEBLOCKS/QUERY/TREE/RENDERHTML/
            // RENDERTEXT/VALIDATE/STRIP/FORMAT) usa gmb_md.c con ponte JSON.
            // Nessuna procedura CONVERT resta registrata come builtin.
        };
        RegisterBuiltinNamespace(ns, procedures, new Dictionary<string, DataType>());
        RegisterCommand(TokenKind.ConvDoc, "CONVERT", ns, Parser.ParseConvertStatement);
        RegisterCommand(TokenKind.CvtBatch, "CONVBAT", ns, Parser.ParseConvertBatchStatement);
        RegisterCommand(TokenKind.WebToMd, "WEB2MD", ns, Parser.ParseWebToMdStatement);
    }
}
