// FILE: Interpreter.Ast.FormDecl.cs
// ReSharper disable NotAccessedPositionalProperty.Global
// ReSharper disable InconsistentNaming

namespace Basic;

/// <summary>
/// Comando <c>FORMDECL</c>: una descrizione YAML diventa i controlli del form
/// esistente (P7 blocco 7, UI dichiarativa). Non è un secondo modello di widget:
/// il motore è UNO, <c>gmb_form_decl_*</c> del runtime C condiviso, e le quattro
/// gambe lo chiamano invece di copiarlo (§0bis).
///
/// <code>
/// FORMDECL LOAD yaml$             ' valida TUTTA la descrizione, poi registra i controlli
/// FORMDECL SET nome$, valore      ' scrive il double legato al widget
/// FORMDECL PUT nome$, testo$      ' scrive il testo del campo (troncato a 127 byte)
/// FORMDECL CLEAR                  ' azzera il form e dimentica la descrizione
/// </code>
///
/// Le letture sono funzioni del namespace <c>FORMDECL</c>: COUNT(), NAME(i),
/// TYPE(i), HANDLE(nome$), FIND(nome$), VALUE(nome$), TEXT(nome$).
/// </summary>
public sealed record FormDeclStmt(string Sub, ImmutableArray<Expr> Args, Token Token)
    : Stmt(Token.Position)
{
    public override string ToString() => $"FORMDECL {Sub} {string.Join(", ", Args)}";
    public override AstNode DeepClone() => new FormDeclStmt(Sub,
        [.. Args.Select(a => (Expr)a.DeepClone())], (Token)Token.DeepClone());
}
