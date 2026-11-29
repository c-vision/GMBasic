// FILE: Interpreter.Parser.Stmt.Memory.cs
// POKE — memoria VIRTUALE del programma (64 KB, native/gmb_runtime_c/src/gmb_peek.c), la stessa
// area letta da PEEK(addr). Il comando è registrato per NOME (nessun TokenKind nuovo nel registry
// generato: nessun drift) e `POKE = …` resta un'assegnazione, perché il dispatcher valuta
// IsImplicitAssignment prima del NamedCommandRegistry.
//
// La semantica NON vive qui: il nodo porta indirizzo e valore, il runtime delle gambe chiama
// gmb_poke (ponte P/Invoke in Basic.Runtime.NativePeek), unica sede della regola "byte 0..255,
// fuori area = errore".

namespace Basic;

public sealed partial class Parser
{
    /// <summary>
    /// `POKE indirizzo, valore` — scrive un byte nella memoria virtuale del programma.
    /// </summary>
    public static Stmt ParsePokeStatement(Parser parser, string? expectedNamespace)
    {
        var pokeToken = parser.Peek();
        parser.Advance(); // POKE

        var address = parser.ParseExpression();
        if (!parser.Match(TokenKind.Comma))
            throw CreateError(parser.Peek(), "POKE: atteso ',' fra l'indirizzo e il valore.");
        var value = parser.ParseExpression();

        return new MemoryPokeStmt(address, value, pokeToken);
    }
}
