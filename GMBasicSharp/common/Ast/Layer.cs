// FILE: Interpreter.Ast.Layer.cs
// ReSharper disable NotAccessedPositionalProperty.Global
// ReSharper disable InconsistentNaming

namespace Basic;

/// <summary>
/// Comando <c>LAYER</c>: i cinque layer indicizzati del riferimento (P7 blocco 8).
/// Ogni layer è un bitmap di INDICI con palette propria, priorità e un solo ponte
/// verso lo schermo (<c>LAYER BLIT</c> compone nella pagina attiva). Il motore è UNO,
/// nel runtime C condiviso (<c>gmb_layers_*</c>): le quattro gambe lo chiamano, non lo copiano.
///
/// <code>
/// LAYER CREATE kind, w, h INTO id    LAYER FREE id
/// LAYER PRIORITY id, p               LAYER CLEAR id, indice
/// LAYER SET id, x, y, indice         LAYER GET id, x, y INTO indice
/// LAYER BLIT                         LAYER PALETTE id, indice, rgb
/// </code>
///
/// differenza dichiarata rispetto a CANVAS: GET legge l'INDICE di palette, non il
/// colore impaccato, perché un layer è una superficie indicizzata.
/// </summary>
public sealed record LayerStmt(string Sub, ImmutableArray<Expr> Args, Target? Into, Token Token)
    : Stmt(Token.Position)
{
    public override string ToString() => $"LAYER {Sub} {string.Join(", ", Args)}";
    public override AstNode DeepClone() => new LayerStmt(Sub,
        [.. Args.Select(a => (Expr)a.DeepClone())],
        (Target?)Into?.DeepClone(), (Token)Token.DeepClone());
}
