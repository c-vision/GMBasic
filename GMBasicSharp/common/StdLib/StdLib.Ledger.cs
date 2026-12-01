// FILE: Interpreter.StdLib.Ledger.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Ledger — namespace 'LEDGER'
 * 1 builtin (OPEN) + 16 FFI in ledger.inc | 0 comandi | 1 tipi | 0 costanti
 *
 * FUNZIONI (17):
 *   ACCOUNTS
 *   ADD
 *   BALANCE
 *   BOF
 *   COUNT
 *   EDIT
 *   EOF
 *   FOUND
 *   GET
 *   IMPORT
 *   LASTREC
 *   OPEN
 *   PLOT
 *   RECNO
 *   REGISTER
 *   VALIDATE
 *   VARIANCE
 * TIPI (1):
 *   LEDGERENTRY
    ==== GMB-STDLIB-AUDIT-END ==== */


using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- LEDGER NAMESPACE ---
    // ========================================================================

    /// <summary>
    /// Crea e registra tutte le definizioni per il namespace 'LEDGER'.
    /// VERSIONE DEFINITIVA: Ripristina la doppia registrazione per supportare
    /// sia la sintassi a comando (`LEDGER.GET(h, var)`) sia quella a funzione (`var = LEDGER.GET(h)`).
    /// </summary>
    private void CreateLedgerNamespace()
    {
        const string namespaceName = "LEDGER";
        var publicFuncFlag = SymbolFlags.IsPublic | SymbolFlags.IsFunction;
        var noFlags = SymbolFlags.None;
        var optionalFlag = SymbolFlags.IsOptional;

        // --- 1. I comandi LEDGER sono SOLO legacy (sintassi spazio: LEDGER OPEN, LEDGER ADD).
        // Non esiste sintassi qualificata per i comandi LEDGER; le funzioni (che restituiscono
        // valore) restano qualificate con parentesi — vedi procedures qui sotto.
        // Le registrazioni qualificate per nome (registro qualificato) sono state RIMOSSE:
        // il dispatch passa da ParseLedgerStatement (TokenKind).

        // --- 2. Definisce il tipo built-in LEDGERENTRY (legacy DIM/GET INTO) ---
        var ledgerEntryFields = ImmutableArray.CreateBuilder<TypeField>();
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "TransactionId"), new LongType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Date"), new DateType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Status"), new StringType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Description"), new StringType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Account"), new StringType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Amount"), new CurrencyType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Comment"), new StringType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "AmountIsExplicit"), new BitType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "Currency"), new StringType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "ExchangeRate"), new CurrencyType(), [], null));
        ledgerEntryFields.Add(new TypeField(-1, T(TokenKind.Identifier, "BaseAmount"), new CurrencyType(), [], null));

        var ledgerEntryUdt = new UserDefinedType(
            -1,
            T(TokenKind.Identifier, "LEDGERENTRY"),
            ledgerEntryFields.ToImmutable(),
            SymbolFlags.IsPublic | SymbolFlags.IsStruct);

        var types = new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase)
        {
            { "LEDGERENTRY", ledgerEntryUdt }
        }.ToImmutableDictionary(StringComparer.OrdinalIgnoreCase);

        // --- 3. Definisce le FUNZIONI NATIVE per la sintassi a espressione ---
        // Queste definizioni permettono di usare i comandi sul lato destro di un'assegnazione.
        // 16 funzioni FFI in shared/include/ledger.inc (libgmb_db, ofx_ledger_*).
        // OPEN resta per ora builtin: popola `_ledgerHandles` usato dai COMANDI
        // (LEDGER ADD/EDIT/...) che ricevono un handle numerico. La sua migrazione
        // richiede il refactor dei comandi a handle esplicito (prossimo passo).
        var procedures = new ProcedureDefinition[]
        {
            new NativeProcedureDefinition(-1, publicFuncFlag, T(TokenKind.Open, "OPEN"),
                [new Parameter(-1, T(TokenKind.Identifier, "filePath"), new StringType(), noFlags, null, false)],
                new IntegerType(), TokenKind.Open),
        };
        RegisterBuiltinNamespace(namespaceName, procedures, types);
    }
}