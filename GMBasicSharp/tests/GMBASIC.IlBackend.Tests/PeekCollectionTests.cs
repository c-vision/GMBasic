// FILE: Basic.IlBackend.PeekCollectionTests.cs
// `PEEK(x)` a UN argomento è la forma di MEMORIA (`gmb_peek`): l'argomento è un INDIRIZZO
// numerico 0..65535, e il risultato è un byte. Una collezione non ha un indirizzo, quindi
// `PEEK(lista)` è un errore di COMPILAZIONE — una sola decisione nel Linker (IL/PCode/VM-C) e lo
// stesso testo in `bf_peek` per il C99Native. Prima ogni gamba faceva una cosa diversa (IL il
// primo elemento, PCode un puntatore, VM/C vuoto, C99 non compilava). Per l'elemento si usa il
// metodo della collezione: `<collezione>.Peek`.
using Xunit;

namespace Basic.IlBackend.Tests;

public sealed class PeekCollectionTests
{
    private static void AssertPeekCollectionRejected(string source)
    {
        var ex = Assert.Throws<BasicException>(() =>
            Basic.Orchestrator.CompileFromString(source, "peek_collection.bas", null, verbose: false));
        Assert.Contains("PEEK", ex.Message);
        Assert.Contains("indirizzo numerico", ex.Message);
        Assert.Contains(".Peek", ex.Message);
    }

    [Fact]
    public void ListPeek_IsRejected() => AssertPeekCollectionRejected("""
        SUB Main()
          DIM l AS LIST
          l.Add(10)
          PRINT PEEK(l)
        END SUB
        """);

    [Fact]
    public void DictPeek_IsRejected() => AssertPeekCollectionRejected("""
        SUB Main()
          DIM d AS DICT
          d("a") = 1
          PRINT PEEK(d)
        END SUB
        """);

    [Fact]
    public void StackPeek_IsRejected() => AssertPeekCollectionRejected("""
        SUB Main()
          DIM s AS STACK
          s.Push(10)
          PRINT PEEK(s)
        END SUB
        """);

    [Fact]
    public void NumericPeek_StillCompiles()
    {
        var program = Basic.Orchestrator.CompileFromString("""
            SUB Main()
              POKE 10, 7
              PRINT PEEK(10)
            END SUB
            """, "peek_numeric.bas", null, verbose: false);
        Assert.NotNull(program.MainModule);
    }
}
