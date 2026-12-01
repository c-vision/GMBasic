// FILE: Interpreter.Ast.TextScreen.cs
// ReSharper disable NotAccessedPositionalProperty.Global
// ReSharper disable InconsistentNaming

namespace Basic;

/// <summary>
/// Comando <c>TEXTSCREEN</c>: lo schermo di TESTO 80×25 a celle del riferimento (P7 blocco 4).
/// Il modello è UNO, nel runtime C condiviso (<c>gmb_gfx_textscreen_*</c>): le quattro gambe
/// chiamano lo stesso motore, non lo copiano.
///
/// <code>
/// TEXTSCREEN ON                    TEXTSCREEN OFF
/// TEXTSCREEN CLEAR                 TEXTSCREEN PEN fg, bg
/// TEXTSCREEN LOCATE col, row       TEXTSCREEN WRITE testo$
/// TEXTSCREEN SCROLL righe          TEXTSCREEN RENDER
/// </code>
///
/// Il disegno è ESPLICITO (<c>RENDER</c>): chi compone sceglie l'ordine con sprite e layer.
/// </summary>
public sealed record TextScreenStmt(string Sub, ImmutableArray<Expr> Args, Token Token)
    : Stmt(Token.Position)
{
    public override string ToString() => $"TEXTSCREEN {Sub} {string.Join(", ", Args)}";
    public override AstNode DeepClone() => new TextScreenStmt(Sub,
        [.. Args.Select(a => (Expr)a.DeepClone())], (Token)Token.DeepClone());
}
