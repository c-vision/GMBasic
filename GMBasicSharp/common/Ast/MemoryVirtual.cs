// FILE: Ast.MemoryVirtual.cs
// POKE indirizzo, valore — memoria VIRTUALE del programma (64 KB, gmb_peek.c nel runtime
// condiviso). È un'ISTRUZIONE perché scrive; la lettura è PEEK(addr), una funzione
// (TokenKind.Peek a un argomento numerico, dispatcher nel compiler).
namespace Basic;

/// <summary>
/// `POKE indirizzo, valore` — scrive un byte (mascherato 0..255) nella memoria virtuale del
/// programma. Indirizzo fuori area = errore runtime catturabile (mai una scrittura silenziosa).
/// </summary>
public sealed record MemoryPokeStmt(Expr Address, Expr Value, Token Token) : Stmt(Token.Position)
{
    public override string ToString() => $"POKE {Address}, {Value}";

    public override AstNode DeepClone()
        => new MemoryPokeStmt((Expr)Address.DeepClone(), (Expr)Value.DeepClone(), (Token)Token.DeepClone());
}
