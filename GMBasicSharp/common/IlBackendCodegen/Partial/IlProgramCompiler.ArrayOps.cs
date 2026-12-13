// FILE: IlBackend/Partial/IlProgramCompiler.ArrayOps.cs
// PARTIAL — dominio ARRAY OPERATIONS (A-* statement, array helpers, indici).
// Migrato da IlProgramCompiler.cs (2026-08-25 — protocollo 3-step).

using System.Collections.Immutable;
using System.Linq;
using System.Reflection;
using System.Reflection.Emit;
using System.Reflection.Metadata;
using System.Reflection.Metadata.Ecma335;
using System.Reflection.PortableExecutable;
using Basic.IlBackend.Gpm;
using Basic.Runtime.Gpm;
using Basic;

namespace Basic.IlBackend;

/// <summary>Partial del transpiler IL: dominio ARRAY OPERATIONS.</summary>
public sealed partial class IlProgramCompiler
{


    /// <summary>
    /// AADD(array, valore): Array.Resize (stesso metodo generico aperto usato da REDIM
    /// PRESERVE) muta il locale IN PLACE via ref, copiando già il contenuto esistente — non
    /// serve un Array.Copy manuale come per AINS/ADEL, che invece spostano un blocco a un
    /// offset diverso da zero.
    /// </summary>

    /// <summary>
    /// AINS(array, posizione): alloca un nuovo array di lunghezza+1, copia [0,posizione) e
    /// [posizione, oldLen) con Array.Copy(Array,int,Array,int,int) shiftando il secondo
    /// blocco di +1, lasciando lo slot a `posizione` al default CLR (Newarr azzera già tutto
    /// — mai scritto esplicitamente, stessa semantica "elemento vuoto" dell'Interpreter).
    /// </summary>

    /// <summary>ADEL(array, posizione): speculare a AINS — nuovo array di lunghezza-1, il blocco dopo la posizione si sposta indietro di 1.</summary>

    /// <summary>
    /// AFILL(array, valore [, start] [, count]): mutazione IN PLACE (mai una riassegnazione
    /// di riferimento, quindi nessun writeback BYREF necessario — il chiamante vede già la
    /// mutazione attraverso il riferimento condiviso). Il valore è valutato UNA SOLA VOLTA
    /// prima del loop, mai ri-eseguito per ogni elemento (importante se l'espressione ha
    /// effetti collaterali).
    /// </summary>

    /// <summary>
    /// ACOPY(sorgente, destinazione [, sorgStart] [, count] [, destStart]): un blocco di
    /// elementi copiato via Array.Copy(Array,int,Array,int,int) — mai una riassegnazione di
    /// riferimento (la destinazione resta lo stesso array, muta in place), quindi nessun
    /// writeback BYREF necessario. Count di default: il minimo tra lo spazio restante nella
    /// sorgente e nella destinazione dai rispettivi start (calcolato via branch, non
    /// Math.Min, per evitare un'altra dipendenza BCL cross-"mondo").
    /// </summary>

    /// <summary>
    /// Tipo di ritorno di una lambda letterale o variabile FUNCTION-pointer passata come
    /// callback — mai InferType(Expr) direttamente su una LambdaExpr (non gestita, lancia).
    /// Condiviso da AMAP e ASORT (compareFunction).
    /// </summary>
    private DataType GetCallbackReturnType(Expr arg) => arg switch
    {
        LambdaExpr le => le.ReturnType,
        FunctionReferenceExpr fr => _program.Symbols.GetSymbol(fr.SymbolId).DeclarationNode is FunctionDefinition frDef
            ? frDef.ReturnType
            : throw new NotSupportedException("Backend IL: riferimento a funzione non risolvibile come callback."),
        VariableExpr v when _program.Symbols.GetSymbol(v.SymbolId).DataType is FunctionPointerType fpt => fpt.ReturnType,
        _ => throw new NotSupportedException("Backend IL: atteso una lambda letterale o una variabile FUNCTION-pointer come callback.")
    };

    /// <summary>Arità (numero di parametri) di una lambda letterale o variabile FUNCTION-pointer — usato da AEVAL per scegliere tra Action&lt;T&gt; (1 parametro) e Action&lt;T,Long&gt; (2, con indice).</summary>
    private int GetCallbackArity(Expr arg) => arg switch
    {
        LambdaExpr le => le.Parameters.Length,
        FunctionReferenceExpr fr2 => _program.Symbols.GetSymbol(fr2.SymbolId).DeclarationNode is FunctionDefinition frDef2
            ? frDef2.Parameters.Length
            : throw new NotSupportedException("Backend IL: riferimento a funzione non risolvibile come callback."),
        VariableExpr v when _program.Symbols.GetSymbol(v.SymbolId).DataType is FunctionPointerType fpt => fpt.ParameterTypes.Length,
        _ => throw new NotSupportedException("Backend IL: atteso una lambda letterale o una variabile FUNCTION-pointer come callback.")
    };

    /// <summary>
    /// ASORT(array [, compareFunction] [, order$]): in-place, mai una riassegnazione di
    /// riferimento — nessun writeback BYREF necessario. order$ è valutato a RUNTIME (non
    /// richiede una costante compile-time: "D" letterale o una variabile stringa vanno
    /// bene ugualmente) e confrontato con "D" per il flag descending; la presenza o assenza
    /// di CompareFunction invece è nota a compile-time (decide quale overload chiamare).
    /// </summary>

    /// <summary>ASHUFFLE array: mescola l'array originale in place (Fisher-Yates).</summary>

    /// <summary>Spinge un bool: true se order$ (se presente) vale "D" (Descending), false altrimenti (anche se assente).</summary>

    /// <summary>
    /// AEVAL(array, azione): itera invocando una SUB/lambda per ogni elemento — 1 parametro
    /// (solo il valore) o 2 (valore + indice Long 0-based), scelto in base all'arità
    /// dichiarata del callback (nota a compile-time), stesso dualismo dell'Interpreter
    /// (Closure.Procedure.Parameters.Length == 2).
    /// </summary>

    /// <summary>
    /// Valuta un'espressione come intero costante NOTO A COMPILE-TIME quando possibile
    /// (usato per il LOWER BOUND di DIM/REDIM, che resta sempre compile-time — vedi
    /// EmitArrayDeclaration/EmitAxisLength). Copertura: letterali numerici, CLNG(...)
    /// inserito implicitamente dal Linker (vedi EmitClngCall), e negazione unaria.
    /// </summary>


    /// <summary>
    /// Emette sullo stack IL la LUNGHEZZA di un asse di DIM/REDIM (per Newarr/il
    /// costruttore dell'array rettangolare/Array.Resize, che vogliono tutti un int32
    /// sullo stack, costante o no). Se il limite superiore è noto a compile-time (caso
    /// comune: letterale/CLNG/negazione) spinge una costante come prima — nessun cambio
    /// di IL generato per il caso già supportato. Altrimenti valuta l'espressione a
    /// RUNTIME (es. <c>DIM A(N)</c> con N variabile dopo un INPUT/calcolo) e calcola
    /// length = CInt(upperBoundExpr) - lowerBound + 1 con aritmetica IL. Il lowerBound è
    /// sempre l'intero compile-time già risolto (mai un'espressione qui).
    /// </summary>


    /// <summary>
    /// Carica sullo stack il riferimento all'array e, per ciascun asse, l'indice
    /// (shiftato del limite inferiore se diverso da 0 — vedi EmitArrayDeclaration).
    /// Condiviso da lettura (Ldelem/Get) e scrittura (Stelem/Set): entrambe vogliono
    /// [array, idx0, ..., idxN-1] sullo stack prima dell'operazione finale.
    /// </summary>

    /// <summary>Carica il riferimento all'array: dal LoadRef (array STATIC nel bag) oppure
    /// dal local registrato in <see cref="ArrayInfo"/>.</summary>

    /// <summary>
    /// Come sopra, ma prende un delegato per caricare il riferimento all'array invece di
    /// un LocalBuilder fisso — serve per i campi array di classe (Ldfld su un'istanza
    /// invece di Ldloc su un locale, vedi TryEmitFieldArrayIndexedAccess/
    /// EmitFieldArrayIndexedAssignment), senza duplicare la logica di shift degli indici.
    /// </summary>


    /// <summary>
    /// Variante dell'assegnazione a elemento array in cui il valore arriva da una
    /// sorgente runtime (READ, in futuro INPUT) anziché da una Expr. Gli indici vengono
    /// valutati una sola volta e restano sotto il valore sullo stack, nell'ordine esatto
    /// richiesto da stelem/Array.Set.
    /// </summary>

    /// <summary>
    /// Coppia (ldelem, stelem) per array RANK 1 per ciascun tipo elemento
    /// supportato — accesso diretto, elementi unboxed, nessuna indirezione.
    /// Array rank N usano invece i metodi Get/Set dell'array rettangolare
    /// (anch'essi senza boxing per il tipo elemento reale).
    /// </summary>
    /// <summary>
    /// Emette il singolo `ldelem` giusto per rank 1. I tipi scalari noti hanno un opcode
    /// specializzato dedicato (niente token di tipo, il più veloce possibile); STRING/
    /// CLASS/INTERFACE (tutti reference type CLR) condividono `Ldelem_Ref` — un riferimento
    /// è un riferimento, nessun token di tipo necessario per caricarlo. Ogni altro tipo
    /// (in pratica: un UDT, un VALUE TYPE la cui dimensione non è fissa/nota a priori come
    /// per i primitivi elencati) usa la forma GENERICA `ldelem &lt;token&gt;`, l'unica che
    /// IL offre per un value type arbitrario in un array — scoperto testando gli array di
    /// UDT, mai esercitato prima (nessun array di CLASS/UDT testato in precedenza).
    /// </summary>

    /// <summary>Simmetrico a EmitArrayElementLoad, per `stelem` — vedi lì per il perché del case `default`.</summary>

    /// <summary>
    /// Un DICT top-level (es. <c>result("chiave")</c>) usa la STESSA sintassi a parentesi
    /// di un array (ArrayAccessExpr/ArrayElementTarget) — il Linker non li distingue per
    /// tipo di nodo, solo il DataType del simbolo li discrimina. Instrada verso l'indexer
    /// CLR (Dictionary&lt;TKey,TValue&gt;.Item), riusando la stessa infrastruttura già
    /// esistente per l'indicizzazione di collezioni via IndexedAccessExpr (vedi
    /// TryEmitNativeCollectionIndexedAccess/Assignment) — qui applicata a un simbolo
    /// semplice invece che a un'espressione Base.
    /// </summary>


    private void EmitExpressionStatement(ExpressionStmt stmt)
    {
        var resultType = InferType(stmt.Expression);
        EmitExpression(stmt.Expression);
        // Metodo dinamico (CollectionInvoke — istanza HTTP/AnyType/collezione boxed):
        // il runtime ritorna object ma come STATEMENT è void-like — pop SEMPRE
        // (InferType ora dà AnyType, che NON farebbe scattare il pop sotto).
        if (resultType is not VoidType
            || stmt.Expression is MethodCallExpr mcDyn && mcDyn.ResolvedDefinition is null && IsDynamicDispatchInstance(mcDyn.Instance))
            _il.Emit(OpCodes.Pop);
    }

    private bool IsDynamicDispatchInstance(Expr instance)
    {
        return NormalizeInferredType(InferType(instance)) is AnyType or HttpRequestType or HttpResponseType
            or HttpOptionsType or HttpHeadersType or HttpConfigType or HttpPostedDataType
            or WebSocketType or SqlResultSetType or FetchResultType or CookieJarType
            or TreeType or AVLTreeType or RedBlackTreeType or BinaryIndexedTreeType or TrieType
            or BPlusTreeType or GraphType or HashRingType or SparseSetType or BinaryHeapType
            or BagType or CacheType or TimelineType or RingBufferType;
    }

    /// <summary>
    /// Emette una CONDIZIONE come valore booleano int32 valido per brtrue/brfalse.
    /// Il valore su cui si salta deve essere int32 (o reference): un `double` boxato
    /// restante sullo stack dà IL invalido che il JIT a volte tollera nei metodi corti ma
    /// rifiuta nei metodi grandi (es. `IF ISAM.FOUND(x) THEN` — DbfFound/IsamFound
    /// ritornano double -1/0; Proc_601 di DbIsamFullTests esplodeva proprio qui).
    /// Una condizione numerica viene normalizzata a int32: 0 → false, != 0 → true.
    /// </summary>
    /// <summary>`IlGpmRuntime.IsTruthy(object)`: verità BASIC su un valore riferimento
    /// (null→falso, stringa vuota→falso, bool → -1/0, altrimenti numero ≠ 0).</summary>
    private static readonly MethodInfo TruthyMethod =
        typeof(IlGpmRuntime).GetMethod(nameof(IlGpmRuntime.IsTruthy))!;

    /// <summary>True se il valore emesso per il simbolo è un RIFERIMENTO (local/param object
    /// boxato) e non un value type grezzo: decide se una condizione va normalizzata via
    /// <c>IlRuntime.ToDouble</c> invece di essere testata con <c>brtrue/brfalse</c>.</summary>
    private bool EmittedValueIsObject(int symbolId)
        => (_locals.TryGetValue(symbolId, out var local) && local.LocalType == _types.Object)
           || (_parameters.TryGetValue(symbolId, out var param) && param.IsBox);

    /// <summary>Converte il valore sullo stack (int32/bool/int64, può essere anche un
    /// riferimento boxato) in un BOOL CLR 1/0 — la forma che `brtrue`/`brfalse` e `ceq`
    /// pretendono. Serve a chi confronta il risultato di un test con un locale int32 (il
    /// flag di `SELECT CASE TRUE`): `ceq` fra int32 e bool è IL di tipo misto e ILOptim lo
    /// rifiuta ("typeL == typeR" → InvalidProgram).</summary>
    private void EmitStackValueToClrBool()
    {
        /* `x != 0` → bool CLR: `x == 0` dà 0 se vero / 1 se falso; `ldc.i4.1 / xor` lo
         * porta a 1 se vero / 0 se falso (il `neg` darebbe -1 per vero, che come bool resta
         * comodo solo se il consumatore usa `brtrue`; qui serve 1/0 perché il valore può
         * essere combinato). */
        _il.Emit(OpCodes.Ldc_I4_0);
        _il.Emit(OpCodes.Ceq);
        _il.Emit(OpCodes.Ldc_I4_1);
        _il.Emit(OpCodes.Xor);
    }

    private void EmitConditionBool(Expr condition)
    {
        EmitExpression(condition);
        var condType = NormalizeInferredType(InferType(condition));

        // Condizioni su un valore RIFERIMENTO: la verità va decisa dal VALORE, mai dalla
        // presenza del riferimento. Vale per stringhe (`IF s$ THEN`: "" è FALSO), per i valori
        // DINAMICI (ANY/JSON) e per un BIT finito in uno storage OBJECT (variabile con tipo
        // "ridefinito": `DIM d AS INTEGER` poi assegnata da un builtin BIT come
        // IO.DIREXISTS/FILEEXISTS → bool boxato). Prima `brfalse` testava il riferimento —
        // sempre non-null, quindi sempre VERO: `IF s$ THEN` con "" entrava nel ramo THEN e
        // `IF d THEN` con d = 0 pure (bug app DigUp: indice a 0 file su IL). Semantica
        // allineata a PCode/C99Native via `IlGpmRuntime.IsTruthy` (null→falso, stringa vuota
        // →falso, bool → -1/0, altrimenti numero ≠ 0).
        if (condType is StringType or AnyType or Basic.JsonType
            || (condType is BitType && condition is VariableExpr bitVar && EmittedValueIsObject(bitVar.SymbolId)))
        {
            _il.Emit(OpCodes.Call, TruthyMethod);
            return;
        }
        if (condType is not StringType and not Basic.JsonType and not AnyType
            and not BitType
            and not UnresolvedQualifiedType)
        {
            var clr = DataTypeMapper.Map(condType, _types, _classTypes);
            if (clr == typeof(double) || clr == typeof(float) || clr == typeof(int) || clr == typeof(long)
                || clr == typeof(short) || clr == typeof(byte) || clr == typeof(decimal)
                /* DATA/ORA (`IF r THEN`, `WHILE d`): la verità è il SERIALE ≠ 0 (una DATE
                 * vuota è il seriale 0 = falso, come PCode/VM-C/C99). Senza, il valore
                 * DateTime restava grezzo sullo stack davanti al `brfalse` e ILOptim
                 * rifiutava l'import ("Const.CreateZero: Specified method is not supported",
                 * probe `IF r THEN`). */
                || clr == typeof(DateTime) || clr == typeof(System.TimeSpan))
            {
                // double → int32: value != 0. (0.0 = false, != 0 = true)
                IlConversion.EmitConvert(_il, _types, condType, clr, _types.Double);
                _il.Emit(OpCodes.Ldc_R8, 0.0);
                _il.Emit(OpCodes.Ceq);
                _il.Emit(OpCodes.Ldc_I4_0);
                _il.Emit(OpCodes.Ceq);
            }
        }
    }

    private void EmitIfStatement(IfStmt stmt)
    {
        var endLabel = _il.DefineLabel();
        foreach (var clause in stmt.IfClauses)
        {
            var nextClauseLabel = _il.DefineLabel();
            EmitConditionBool(clause.Condition);
            _il.Emit(OpCodes.Brfalse, nextClauseLabel);
            foreach (var s in clause.Statements) EmitStatement(s);
            _il.Emit(OpCodes.Br, endLabel);
            _il.MarkLabel(nextClauseLabel);
        }

        if (stmt.ElseClause is not null)
            foreach (var s in stmt.ElseClause.Statements) EmitStatement(s);

        _il.MarkLabel(endLabel);
    }

    /// <summary>
    /// SELECT CASE: l'espressione viene valutata UNA SOLA VOLTA (stesso motivo di
    /// FOR Start/End/Step — evita side-effect ripetuti e rivalutazioni costose) e salvata
    /// in un locale temporaneo; ogni CaseClause può avere PIÙ test (es. "CASE 1, 2, 3" —
    /// <see cref="CaseClause.Tests"/>), OR-ati tra loro: se UNO qualsiasi combacia si salta
    /// al corpo. Nessun fall-through tra clausole (ogni corpo termina con un salto alla
    /// fine dello statement) — stessa semantica del p-code Compiler
    /// (Compiler.ControlFlow.cs, VisitSelectStatement).
    /// </summary>
    /// <remarks>
    /// Due regimi, decisi dal tipo del selettore:
    /// <list type="bullet">
    /// <item><c>SELECT CASE TRUE</c> (selettore costante vero): ogni <c>CASE</c> è una
    /// CONDIZIONE e scatta se è vera (<c>!= 0</c>) — vedi
    /// <see cref="EmitSelectConditionTest"/>;</item>
    /// <item>qualsiasi altro selettore: i test sono confronti col VALORE del selettore
    /// (uguaglianza, intervallo, <c>IS</c>), vedi <see cref="EmitCaseTestMatches"/>.</item>
    /// </list>
    /// </remarks>
    /// <summary>
    /// Vero se il test <c>CASE</c> di <c>SELECT CASE TRUE</c> lascia sullo stack un <c>bool</c>
    /// CLR PURO (già 1/0): confronto (<c>CASE x = 7</c>, <c>CASE IS &gt; x</c>) o test di tipo.
    /// Per questi la normalizzazione <c>!= 0</c> non serve e produrrebbe un <c>ceq</c> bool/int32
    /// (IL di tipo misto). Le altre forme (verità 1/0 già normalizzate) passano da
    /// <see cref="EmitStackValueToClrBool"/>.
    /// </summary>
    private static bool EndsWithPlainBool(CaseTest test) => test switch
    {
        /* `CASE IS <tipo>` su un selettore NON-flags (`EmitMatchTypeTestRaw`) lascia il canone
         * -1/0; sul selettore-flag di `SELECT/MATCH TRUE` è invece una CONDIZIONE 1/0
         * (`EmitSelectConditionTest`) che `Brtrue` accetta — lo sa `EmitStackValueToClrBool`
         * dai Kind dei campi. */
        CaseComparison { Operator.Kind: not TokenKind.Equal } => true,
        CaseValue cv => EndsWithPlainBoolExpr(cv.Value),
        CaseValuePattern cvp => EndsWithPlainBoolExpr(cvp.PatternValue),
        CaseTypePattern => true,
        /* `CASE lo TO hi` lascia già la verità del range (bool CLR, o `ldc.i4.0` nel ramo
         * "fuori intervallo"): una normalizzazione in più sarebbe un `ceq` bool/int32. */
        CaseRange => true,
        _ => false
    };
    /// <summary>
    /// Forma dell'espressione del lato destro di un <c>CASE lo TO hi</c>: le sue foglie
    /// possono essere espressioni CALCOLATE (e quindi bool CLR), non solo numeri.
    /// </summary>
    private static bool CaseRangeSideIsExpression(Expr side) => UnwrapGrouping(side) switch
    {
        BinaryExpr => true,
        _ => false
    };

    /// <summary>Vero se un VALUE di <c>CASE</c> contiene almeno un lato CALCOLATO.</summary>
    private static bool CaseValueHasExpression(Expr value) => value switch
    {
        GroupingExpr g => CaseValueHasExpression(g.Expression),
        BinaryExpr => true,
        _ => false
    };

    /// <summary>Vero se l'espressione, una volta tolte le parentesi, è un CONFRONTO (bool CLR).</summary>
    private static bool EndsWithPlainBoolExpr(Expr value) => value switch
    {
        GroupingExpr g => EndsWithPlainBoolExpr(g.Expression),
        BinaryExpr => true,
        _ => false
    };

    /// <summary>
    /// Vero se il test lascia già sullo stack la VERITÀ nel tipo di `Brtrue` (bool o 1/0
    /// int32 — per un salto condizionale sono la stessa cosa), così che non serva una
    /// seconda normalizzazione: su un valore COSTANTE un ulteriore `ceq 0` verrebbe
    /// ripiegato e, in coppia con il `ceq` del test, ripulito da SimplifyInsts nel senso
    /// sbagliato. Le forme che lasciano un VALORE (BIT, numero, testo) no.
    /// </summary>
    private static bool EndsWithCanonicalTruth(CaseTest test) => test switch
    {
        CaseComparison => true,
        CaseTypePattern => true,
        CaseValue cv => CaseValueHasExpression(cv.Value) && EndsWithPlainBoolExpr(cv.Value),
        CaseValuePattern cvp => CaseValueHasExpression(cvp.PatternValue) && EndsWithPlainBoolExpr(cvp.PatternValue),
        /* `CASE lo TO hi` TERMINA con la verità del range (`brfalse`/`ldc.i4.0`), ma i suoi LATI
         * possono essere espressioni calcolate che lasciano un bool CLR: lì la forma finale non è
         * int32 e un `Brtrue` diretto è valido solo per il tipo che lascia `EmitCaseTestMatches` —
         * un ramo bool e un ramo `ldc.i4.0` sul merge di `CASE a > 0 AND a < 2` davano
         * "Inconsistent evaluation stack between basic blocks" (ILOptim, probe p_b8). Si
         * normalizza, così tutti i rami del test convergono sul canone -1/0. */
        CaseRange cr => !CaseRangeSideIsExpression(cr.Start) && !CaseRangeSideIsExpression(cr.End),
        _ => false
    };

    /// <summary>
    /// Catena dei CASE per un selettore BOOLEANO (<c>SELECT CASE TRUE</c>): ogni test è una
    /// CONDIZIONE (<see cref="EmitSelectConditionTest"/>); il corpo scatta se è vera. Le forme
    /// che finiscono in un <c>bool</c> CLR puro vanno a <c>Brtrue</c> dirette, le verità
    /// 1/0 già normalizzate passano da <see cref="EmitStackValueToClrBool"/>.
    /// </summary>
    private void EmitFlagCaseChain(SelectStmt stmt, LocalBuilder flagLocal)
    {
        var endFlag = _il.DefineLabel();
        foreach (var caseClause in stmt.CaseClauses)
        {
            var bodyFlag = _il.DefineLabel();
            var nextFlag = _il.DefineLabel();
            foreach (var test in caseClause.Tests)
            {
                EmitCaseTestMatches(test, flagLocal, false);
                /* Un `CASE lo TO hi` con LATI calcolati lascia un bool CLR nei rami veri e un
                 * `ldc.i4.0` (NInt) nel ramo "fuori range": sul merge di `Brtrue` i tipi non
                 * coincidono (ILOptim "Inconsistent evaluation stack"). La verità 1/0 rende i
                 * rami omogenei int32; per le forme già int32/bool puri non cambia nulla. */
                if (!EndsWithCanonicalTruth(test) || test is CaseRange)
                    EmitSelectResultTruth();
                _il.Emit(OpCodes.Brtrue, bodyFlag);
            }
            _il.Emit(OpCodes.Br, nextFlag);
            _il.MarkLabel(bodyFlag);
            foreach (var s in caseClause.Statements) EmitStatement(s);
            _il.Emit(OpCodes.Br, endFlag);
            _il.MarkLabel(nextFlag);
        }
        if (stmt.ElseClause is not null)
            foreach (var s in stmt.ElseClause.Statements) EmitStatement(s);
        _il.MarkLabel(endFlag);
    }

    /// <summary>
    /// Catena dei CASE per un selettore DINAMICO (<c>SELECT CASE &lt;ANY&gt;</c>): il test è
    /// l'uguaglianza di VALORE (<c>IlRuntime.DynamicEquals</c>, come MATCH e l'operatore `=`),
    /// mai `ceq` su un riferimento. Intervalli: lo &lt;= sel &lt;= hi sullo stesso confronto.
    /// </summary>
    private void EmitDynamicSelectChain(SelectStmt stmt, LocalBuilder anyLocal)
    {
        var endLabel = _il.DefineLabel();
        foreach (var caseClause in stmt.CaseClauses)
        {
            var bodyLabel = _il.DefineLabel();
            var nextClauseLabel = _il.DefineLabel();
            foreach (var test in caseClause.Tests)
            {
                switch (test)
                {
                    case CaseValue cv:
                        EmitDynamicEqualsTest(anyLocal, cv.Value);
                        break;
                    case CaseComparison { Operator.Kind: TokenKind.NotEqual } cc:
                        EmitDynamicEqualsTest(anyLocal, cc.Value);
                        _il.Emit(OpCodes.Ldc_I4_1);
                        _il.Emit(OpCodes.Xor);      // -1/0 → 0/-1 (disuguaglianza)
                        break;
                    case CaseValuePattern cvp:
                        EmitDynamicEqualsTest(anyLocal, cvp.PatternValue);
                        break;
                    case CaseTypePattern { VariableName: null, WhenCondition: null } ctp:
                        /* `CASE IS <tipo>` su un selettore ANY: test di KIND sul valore boxato
                         * (stesso nucleo del MATCH, EmitMatchTypeTestRaw), non un confronto col
                         * locale object. Con `AS var`/`WHEN` il binding/cattura non esiste in
                         * SELECT CASE: errore esplicito, mai un esito silenzioso. */
                        EmitMatchTypeTest(ctp.TargetType, anyLocal);
                        /* Il nucleo del MATCH lascia già il canone -1/0; una normalizzazione
                         * `!= 0` qui (ToCanonicalTruth) lo riscriveva in ILOptim. */
                        break;
                    case CaseTypePattern:
                        throw new NotSupportedException(
                            "Backend IL: `CASE IS <tipo> AS var / WHEN cond` non è supportato su un selettore ANY (usare MATCH).");
                    case CaseRange cr:
                    {
                        /* lo <= sel && sel <= hi su un selettore ANY: due confronti numerici
                         * sul valore boxato (nullo → NIL), combinati in UN predicato -1/0.
                         * Niente normalizzazioni `ToCanonicalTruth`/label: ILOptim le
                         * ripiegava in un confronto di tipo misto (probe sp25/sp34). */
                        EmitDynamicRangeMatchTest(cr, anyLocal);
                        break;
                    }
                    default:
                        throw new NotSupportedException(
                            $"Backend IL: test CASE '{test.GetType().Name}' non supportato su un selettore ANY.");
                }
                _il.Emit(OpCodes.Brtrue, bodyLabel);
            }
            _il.Emit(OpCodes.Br, nextClauseLabel);
            _il.MarkLabel(bodyLabel);
            foreach (var s in caseClause.Statements) EmitStatement(s);
            _il.Emit(OpCodes.Br, endLabel);
            _il.MarkLabel(nextClauseLabel);
        }
        if (stmt.ElseClause is not null)
            foreach (var s in stmt.ElseClause.Statements) EmitStatement(s);
        _il.MarkLabel(endLabel);
    }

    /// <summary>
    /// Local che rappresenta il SOGGETTO di un test di tipo in <c>MATCH TRUE</c>: valuta
    /// l'espressione della condizione in un local del suo stesso tipo CLR, così
    /// <see cref="EmitMatchTypeTest"/> lavora su un valore REALE (stringa/numerico/object)
    /// e non sul local del flag.
    /// </summary>
    private LocalBuilder EmitConditionSubjectLocal(Expr subject)
    {
        var type = NormalizeInferredType(InferType(subject));
        /* Il tipo CLR che l'EMISSIONE lascia davvero sullo stack: per un ANY/JSON è `object`
         * (l'espressione lo boxa), per un testo `string` anche quando il binder (InferredType)
         * vede un valore numerico iniziale. Prima il mapper sull'InferredType dava `double`
         * e il testo finiva in un local double → `IsStringKind` mai vero.
         * `InferType` non basta per un `DIM a AS ANY`: normalizza il tipo del simbolo (TEXT
         * di default) e il local diventava `double` con una stringa sopra → `box Double` su un
         * riferimento (probe mt4/mt7: IL non valido, ramo sbagliato). Si guarda anche il
         * simbolo, come in `EmitIsTypeExpression`. */
        var isDynamic = type is AnyType or Basic.JsonType or InferredType
            || subject is VariableExpr { SymbolId: >= 0 } dynVar
               && _program.Symbols.GetSymbol(dynVar.SymbolId).DataType is AnyType or Basic.JsonType or InferredType;
        var clr = isDynamic
            ? typeof(object)
            : type switch
            {
                StringType => typeof(string),
                _ => DataTypeMapper.Map(type, _types, _classTypes)
            };
        var local = _il.DeclareLocal(clr);
        if (isDynamic) EmitObjectBoxedArgument(subject);
        else EmitExpression(subject);
        _il.Emit(OpCodes.Stloc, local);
        return local;
    }

    /// <summary>Uguaglianza dinamica soggetto/valore, ridotta alla verità -1/0 (Brtrue-ready).</summary>
    private void EmitDynamicEqualsTest(LocalBuilder subject, Expr value)
    {
        _il.Emit(OpCodes.Ldloc, subject);
        EmitObjectBoxedArgument(value);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.DynamicEquals), typeof(object), typeof(object)));
        /* `DynamicEquals` ritorna un DOUBLE -1/0. Passarlo a `ToTruthy(object)` era IL
         * INVALIDO (un double sul posto di un riferimento: InvalidProgramException nei
         * metodi abbastanza grandi da farlo validare al JIT, es. un `SELECT CASE <ANY>` con
         * un caso di valore). La conversione `conv.i4` preserva -1/0: è già il canone. */
        _il.Emit(OpCodes.Conv_I4);
    }

    /// <summary>
    /// <c>CASE lo TO hi</c> del MATCH su un soggetto DINAMICO: <c>lo &lt;= sel &amp;&amp; sel &lt;= hi</c>
    /// sul valore boxato (due <see cref="EmitDynamicRangeTest"/>), ridotte a UN predicato
    /// <c>-1/0</c> consumabile da <c>Brfalse</c>/<c>Brtrue</c>. Entrambe le verità escono già
    /// nello stesso tipo CLR (int32 di <c>conv.i4</c>), quindi il <c>&amp;&amp;</c> è un
    /// <c>and</c> senza normalizzazioni di tipo.
    /// </summary>
    private void EmitDynamicRangeMatchTest(CaseRange range, LocalBuilder subject)
    {
        EmitDynamicRangeTest(subject, range.Start, TokenKind.GreaterEqual);
        EmitDynamicRangeTest(subject, range.End, TokenKind.LessEqual);
        _il.Emit(OpCodes.And);
    }

    /// <summary>Confronto numerico dinamico (valore boxato) con un limite, verità -1/0.</summary>
    private void EmitDynamicRangeTest(LocalBuilder subject, Expr limit, TokenKind op)
    {
        _il.Emit(OpCodes.Ldloc, subject);
        _il.Emit(OpCodes.Call, _types.IlRuntimeToDoubleMethod);
        EmitDoubleArgument(limit);
        EmitComparison(op, floatSides: true);
        /* `EmitComparison` lascia un BOOL CLR: `conv.i4` porta 1/0 a int32 (il vecchio
         * `ToTruthy(object)` era IL invalido per lo stesso motivo di DynamicEquals). */
        _il.Emit(OpCodes.Conv_I4);
    }

    /// <summary>
    /// Vero se il selettore di <c>SELECT CASE</c> è un VALORE letterale (numero/stringa/BIT,
    /// anche dentro parentesi) e TUTTI i casi sono letterali: il selettore è noto a compile
    /// time e il confronto avviene sul valore (niente <c>DynamicEquals</c> su un object). Un
    /// caso CALCOLATO (<c>CASE (1 = 2)</c>) non lo rende dinamico: è una condizione.
    /// </summary>
    private static bool IsConstantSelector(SelectStmt stmt)
    {
        if (!IsLiteralExpression(stmt.Expression)) return false;
        foreach (var clause in stmt.CaseClauses)
            foreach (var test in clause.Tests)
                switch (test)
                {
                    case CaseValue cv when IsCaseLiteralExpression(cv.Value): break;
                    case CaseValuePattern cvp when IsCaseLiteralExpression(cvp.PatternValue): break;
                    case CaseRange cr when IsCaseLiteralExpression(cr.Start) && IsCaseLiteralExpression(cr.End): break;
                    case CaseComparison cc when IsCaseLiteralExpression(cc.Value): break;
                    default: return false;
                }
        return true;
    }

    private void EmitSelectStatement(SelectStmt stmt)
    {
        /* SELECT CASE su STRINGA: il locale del selettore è `string`, NON `double` — un
         * `conv.r8` su un riferimento è IL NON VALIDO (InvalidProgramException al primo
         * ingresso nella procedura). Numerico: il locale resta double come sempre. */
        var selectType = NormalizeInferredType(InferType(stmt.Expression));
        var isString = selectType is StringType;
        /* `SELECT CASE TRUE` (canone `SELECT CASE TRUE : CASE <condizione>`): il selettore è
         * il FLAG booleano vero. Lo si conserva come int32 (non `conv.r8`) e ogni test `CASE`
         * è una CONDIZIONE che vale se vera (`!= 0`), come nelle altre gambe: `CASE 0` e
         * `CASE (1 = 2)` NON scattano, `CASE -1`, `CASE (3 = 3)` e `CASE x IS INTEGER` (x
         * numerico) sì. Vedi EmitSelectConditionTest.
         *
         * `SELECT CASE <espressione>` DINAMICA (ANY/JSON) con casi non costanti: il selettore
         * è un `object`; il test è l'UGUAGLIANZA DI VALORE (IlRuntime.DynamicEquals, come
         * MATCH e l'operatore `=`), mai `ceq` sui riferimenti.
         *
         * `SELECT CASE <costante>` (es. `SELECT CASE 7 : CASE 7`): il selettore è noto a
         * compile time e si confronta col VALORE, non come flag. */
        var isTrueSelector = stmt.Expression is BooleanExpr { Value: true };
        var isAnySelector = !isString && selectType is AnyType or Basic.JsonType or InferredType
            && !IsConstantSelector(stmt);
        if (isAnySelector)
        {
            EmitExpression(stmt.Expression);
            var anyLocal = _il.DeclareLocal(typeof(object));
            _il.Emit(OpCodes.Stloc, anyLocal);
            EmitDynamicSelectChain(stmt, anyLocal);
            return;
        }
        if (isTrueSelector)
        {
            var flagLocal = _il.DeclareLocal(typeof(int));
            _il.Emit(OpCodes.Ldc_I4_M1);
            _il.Emit(OpCodes.Stloc, flagLocal);
            EmitFlagCaseChain(stmt, flagLocal);
            return;
        }
        /* Selettore DETERMINATO ma NON booleano (`SELECT CASE a` con `a = "x"`/`a = 3`,
         * oppure `SELECT CASE <espressione>`): il selettore è un VALORE e i casi si
         * confrontano con quello, senza ridurlo a zero ("x" → 0 avrebbe fatto scattare
         * `CASE 0`). */
        if (!IsSelectorCondition(stmt))
        {
            EmitValueSelectChain(stmt, isString, selectType);
            return;
        }
        /* Selettore che è una CONDIZIONE (`SELECT CASE a = 1`, `SELECT CASE b`, ...), canone
         * comune alle 4 gambe: il caso scatta se il test è VERO, come `SELECT CASE TRUE`. */
        EmitLocalValueSelectChain(_il.DeclareLocal(typeof(int)), stmt);
    }

    /// <summary>
    /// Vero se l'espressione di <c>SELECT CASE</c> è una CONDIZIONE (confronto, test di
    /// tipo <c>IS</c>, BIT/BOOLEAN o valore dinamico ANY/JSON): in quel caso ogni
    /// <c>CASE</c> è un test di verità — è il canone che PCode/VM-C/C99Native applicano
    /// sempre. Un valore statico (numero, testo, DATA, ...) resta un selettore di VALORE.
    /// </summary>
    private bool IsSelectorCondition(SelectStmt stmt)
    {
        var inner = UnwrapGrouping(stmt.Expression);
        if (inner is BinaryExpr) return true;
        var t = NormalizeInferredType(InferType(inner));
        return t is BitType or AnyType or Basic.JsonType or InferredType;
    }

    /// <summary>
    /// Catena dei CASE di un selettore-condizione che NON è il flag letterale TRUE: il
    /// selettore viene valutato una volta (BIT → canone -1/0, confronto → bool) e ogni test
    /// è una CONDIZIONE che vale se vera. Un <c>CASE &lt;costante&gt;</c> con selettore vero
    /// scatta (canone: `CASE -1`/`CASE 1` sì, `CASE 0` no).
    /// </summary>
    private void EmitLocalValueSelectChain(LocalBuilder flagLocal, SelectStmt stmt)
    {
        _il.Emit(OpCodes.Ldc_I4_M1);
        _il.Emit(OpCodes.Stloc, flagLocal);
        /* Il selettore-condizione è valutato UNA volta (canone: "SELECT CASE x : CASE 1"
         * non riusa x per il caso, che è comunque un test sulla sola costante); per un BIT
         * vale -1, per un confronto è una verità già normalizzata che "Brtrue" accetta. */
        EmitTruthOperand(stmt.Expression);
        _il.Emit(OpCodes.Pop);
        EmitFlagCaseChain(stmt, flagLocal);
    }

    /// <summary>
    /// Catena dei CASE su un selettore di VALORE (stringa, DATA o double): il selettore è
    /// valutato una volta e ogni test lo confronta davvero (uguaglianza, intervallo,
    /// comparazione) — canone delle 4 gambe su un selettore statico.
    ///
    /// DATA/DATETIME: il locale è <c>DateTime</c>, NON <c>double</c>. Un <c>conv.r8</c> sul
    /// seriale OADate faceva perdere il KIND: con un locale double ogni <c>CASE IS &lt;tipo&gt;</c>
    /// leggeva <c>subjectIsNumeric</c> (<c>EmitMatchTypeTestRaw</c>) e <c>CASE IS DATE</c> dava 0
    /// anche su una data valorizzata — PCode/VM/C/C99Native rispondevano "date" (probe sdy).
    /// Il locale DateTime conserva il KIND e il canone è quello già scritto lì: local
    /// <c>DateTime</c> → <c>IS DATE</c> vero per costruzione, numerico/stringa falsi; i
    /// confronti di valore passano da <c>EmitCaseValueOperand</c>, che per una data emette
    /// <c>DateTime</c> (stessa conversione delle altre operazioni miste data/numero).
    /// </summary>
    private void EmitValueSelectChain(SelectStmt stmt, bool isString, DataType? selectType = null)
    {
        var isDate = selectType is DateType or DateTimeType;
        var selectLocal = _il.DeclareLocal(
            isString ? typeof(string) : isDate ? typeof(DateTime) : typeof(double));
        EmitExpression(stmt.Expression);
        if (!isString && !isDate) _il.Emit(OpCodes.Conv_R8);
        _il.Emit(OpCodes.Stloc, selectLocal);
        var endLabel = _il.DefineLabel();
        foreach (var caseClause in stmt.CaseClauses)
        {
            var bodyLabel = _il.DefineLabel();
            var nextClauseLabel = _il.DefineLabel();
            foreach (var test in caseClause.Tests)
            {
                EmitCaseTestMatches(test, selectLocal, isString, isDate);
                _il.Emit(OpCodes.Brtrue, bodyLabel);
            }
            _il.Emit(OpCodes.Br, nextClauseLabel);

            _il.MarkLabel(bodyLabel);
            foreach (var s in caseClause.Statements) EmitStatement(s);
            _il.Emit(OpCodes.Br, endLabel);

            _il.MarkLabel(nextClauseLabel);
        }

        if (stmt.ElseClause is not null)
            foreach (var s in stmt.ElseClause.Statements) EmitStatement(s);

        _il.MarkLabel(endLabel);
    }

    /// <summary>
    /// MATCH...END MATCH: stessa struttura logica di SELECT CASE (espressione valutata
    /// una sola volta, nessun fall-through), ma UN solo test per clausola (mai una lista
    /// OR-ata) con più forme possibili — vedi <see cref="MatchCaseClause"/>. Copertura:
    /// valore semplice, intervallo, comparazione (stesso nucleo di SELECT CASE,
    /// <see cref="EmitCaseTestMatches"/>), <c>CASE IS NOTHING/NIL</c>, <c>CASE IS Tipo</c>,
    /// <c>CASE valore AS var</c>, <c>CASE IS Tipo AS var</c>, i filtri <c>WHEN</c> e
    /// <c>CASE _</c> (wildcard, sempre vero). La cattura è un local del backend con lo
    /// STESSO tipo CLR del soggetto (double/string/object): un local object con un double
    /// sopra sarebbe IL non valido nei confronti del WHEN/corpo.
    /// </summary>
    private void EmitMatchStatement(MatchStmt stmt)
    {
        /* `MATCH TRUE`: come `SELECT CASE TRUE`, ogni CASE è una CONDIZIONE da valutare
         * (non un valore da confrontare con 1) — canone comune alle 4 gambe: `CASE a IS
         * STRING` scatta se il test di tipo è vero, `CASE 0`/`CASE (1 = 2)` non scattano.
         * Il soggetto è il flag -1, come in SELECT, così il test passa dal percorso
         * condiviso `EmitCaseTestMatches`. */
        var isTrueSelector = stmt.Expression is BooleanExpr { Value: true };
        var matchType = NormalizeInferredType(InferType(stmt.Expression));
        var isString = matchType is StringType;
        /* Soggetto DATA (`MATCH d` con `d AS DATE`): il local è `DateTime` e i test di
         * VALORE/INTERVALLO/confronto vanno emessi in forma OADate su entrambi gli operandi
         * (`EmitCaseTestMatches` con `selectIsDate`): un `clt`/`cgt`/`ceq` fra `DateTime` è
         * IL NON VALIDO (InvalidProgramException sul `CASE lo TO hi` di un MATCH — probe
         * sdrAO). Stesso canone del SELECT CASE. */
        var isDate = !isTrueSelector && matchType is DateType or DateTimeType;
        /* Soggetto DINAMICO: ANY/JSON/INFERITO, oppure un tipo che il mapper porta a `object`
         * (il binder ha visto solo l'assegnazione iniziale, es. `a = "x"` → string, mentre
         * il valore può cambiare). Registrato PRIMA della normalizzazione numerica, che per
         * questi soggetti non si applica (il `=` dinamico lavora sul valore boxato). */
        var initialClr = DataTypeMapper.Map(matchType, _types, _classTypes);
        var isDynamicSubject = !isTrueSelector && !isString
            && (matchType is AnyType or Basic.JsonType or InferredType
                || (!initialClr.IsValueType && initialClr != _types.String));
        /* `MATCH TRUE`: il soggetto è la COSTANTE vera, non un valore da valutare né da
         * lasciare sullo stack (il canone -1 è il solo selettore). Emetterlo lasciava un
         * double mai consumato → stack sbilanciato a fine metodo = InvalidProgram nel
         * percorso in-process (CompileToAssembly, senza ILOptim a ripulire). */
        if (!isTrueSelector)
        {
            EmitExpression(stmt.Expression);
            // Normalizza il subject del MATCH a double se NUMERICO: i CASE (es. literal 4)
            // sono valutati come double, quindi un subject Int16 (es. FUNCTION AS INTEGER)
            // confrontato via ceq con un double = IL invalido (ceq richiede operandi dello
            // stesso tipo) — ConstStructuralCanary/CanaryMatchTuple.
            if (matchType is not StringType && !isDynamicSubject
                && DataTypeMapper.Map(matchType, _types, _classTypes) != _types.Double
                && IlConversion.IsNumeric(matchType))
            {
                _il.Emit(OpCodes.Conv_R8);
                matchType = new DoubleType();
            }
        }
        var matchLocal = isTrueSelector
            ? _il.DeclareLocal(typeof(int))
            : isDynamicSubject
            ? _il.DeclareLocal(typeof(object))
            : _il.DeclareLocal(DataTypeMapper.Map(matchType, _types, _classTypes));
        if (isTrueSelector)
        {
            /* Il selettore di `MATCH TRUE` è il canone BASIC del vero (-1), come in
             * `SELECT CASE TRUE` (vedi EmitSelectConditionTest). */
            _il.Emit(OpCodes.Ldc_I4_M1);
            _il.Emit(OpCodes.Stloc, matchLocal);
        }
        /* Soggetto DINAMICO (`MATCH a` con `a AS ANY`): il local deve essere `object` — il
         * MATCH legge il VALORE con l'uguaglianza dinamica (IlRuntime.DynamicEquals, lo
         * stesso `=` delle altre gambe), quindi il tipo viene FORZATO a object. Prima
         * restava il tipo inferito (spesso int32/Bit, perché il binder vede solo l'assegnazione
         * inizialmente nota): il `CASE <range>` finiva in un `clt` double contro un
         * riferimento (ILOptim: "typeL == typeR") e `CASE 7` con a = 7 non corrispondeva. */
        else if (isDynamicSubject)
        {
            /* Il TIPO CLR del valore sullo stack è quello di `initialClr` (il mapper del tipo
             * INFERITO, non della normalizzazione numerica): è quello che va boxato. Prima si
             * leggeva il tipo del local appena dichiarato (object → nessun box) e il DOUBLE
             * restava grezzo, mentre il local si aspettava un riferimento. */
            if (initialClr.IsValueType && !initialClr.IsGenericParameter) _il.Emit(OpCodes.Box, initialClr);
            _il.Emit(OpCodes.Stloc, matchLocal);
        }
        else _il.Emit(OpCodes.Stloc, matchLocal);
        /* Soggetto DINAMICO (`MATCH a` con `a AS ANY`): il local è `object` e l'uguaglianza
         * non è `ceq` sul riferimento ma sul VALORE (IlRuntime.DynamicEquals, lo stesso
         * dell'operatore `=` dinamico e delle altre gambe), altrimenti `CASE 7` con a = 7
         * (double boxato) non corrisponde mai. */

        var endLabel = _il.DefineLabel();
        foreach (var mc in stmt.Cases)
        {
            /* `CASE ELSE` (parser: WildcardToken = il token CASE) e `CASE _` sono il ramo di
             * DEFAULT: nessun test, il corpo scatta se nessuna clausola precedente ha matchato.
             * Prima `CASE ELSE` diventava una variabile e il test finiva in un accesso DBF. */
            var isWildcard = mc.WildcardToken is not null && mc.WildcardToken.Kind != TokenKind.Empty;
            if (isWildcard)
            {
                foreach (var s in mc.Statements) EmitStatement(s);
                _il.Emit(OpCodes.Br, endLabel);
                continue;
            }

            var nextCaseLabel = _il.DefineLabel();
            /* `MATCH TRUE`: ogni clausola è una CONDIZIONE (EmitCaseTestMatches sceglie il
             * percorso del selettore-flag, che è il local int32 -1); `CASE IS <tipo>`
             * resta il test di tipo sul soggetto, come in SELECT CASE TRUE. */
            var trueTest = isTrueSelector
                ? mc.ParsedTest
                    ?? (CaseTest?)mc.ValueTest ?? (CaseTest?)mc.ValuePattern
                    ?? (CaseTest?)mc.RangeTest ?? (CaseTest?)mc.ComparisonTest
                    ?? mc.TypePattern
                : null;
            if (trueTest is not null)
            {
                /* Il soggetto è DENTRO la condizione (`CASE a IS STRING`): il test va emesso
                 * sulla sua espressione, MAI sul local del flag -1 (che renderebbe ogni
                 * `CASE <cond>` una costante vera). `EmitSelectConditionTest` (lo stesso
                 * emettitore di `SELECT CASE TRUE`) lascia la verità canone -1/0. Per il
                 * tipo `CASE expr IS <tipo>` la condizione `IS` NON è nel `ParsedTest` del
                 * parser (espone solo il tipo): il soggetto è la `ValueTest` della clausola. */
                var typeSubject = mc.ValueTest?.Value ?? mc.ValuePattern?.PatternValue;
                if (trueTest is CaseTypePattern trueTypePattern && typeSubject is not null)
                    EmitMatchTypeTest(trueTypePattern.TargetType, EmitConditionSubjectLocal(typeSubject));
                /* `a IS <tipo>` (senza CASE): il parser espone `ComparisonTest` = `IS <tipo>`,
                 * non un caso di confronto col selettore. Il test è quello di TIPO
                 * sull'operando sinistro, mai `EmitSelectConditionTest` (che qui passa da
                 * `CaseComparison cc` e confronterebbe `-1` con un TIPO → verità dell'oggetto). */
                // Riparazione di compilabilità: `CaseComparison` espone (Operator, Value), non
                // (Left, Right) — il valore del test È il tipo a destra dell'`IS`, e il soggetto
                // è l'espressione della clausola (typeSubject), come nel ramo CaseTypePattern qui sopra.
                else if (mc.ComparisonTest is { Value: TypeExpr or NilExpr } isComparison
                         && typeSubject is not null)
                    EmitMatchTypeTest(
                        NormalizeInferredType(isComparison.Value is TypeExpr te2 ? te2.Type : new NilType()),
                        EmitConditionSubjectLocal(typeSubject));
                else
                    EmitSelectConditionTest(trueTest, matchLocal);
            }
            else if (mc.NullPattern is not null) EmitMatchNilTest(matchLocal);
            else if (mc.TypePattern is not null) EmitMatchTypeTest(mc.TypePattern.TargetType, matchLocal);
            /* Soggetto DINAMICO: ogni pattern di VALORE/INTERVALLO passa dall'uguaglianza e dal
             * confronto dinamico (IlRuntime.DynamicEquals / ToDouble sul valore boxato), MAI da
             * `EmitCaseTestMatches` col local `object` — quell'emissione confronta sul locale
             * (un `ldloc` object contro un `ldc.r8` = IL di tipo misto: ILOptim "typeL == typeR"
             * su `MATCH a` con `a AS ANY` + `CASE 1 TO 2`, probe sp25/sp34/sp35). */
            else if (mc.ValueTest is not null && isDynamicSubject) EmitMatchDynamicEquals(mc.ValueTest.Value, matchLocal);
            else if (mc.ValuePattern is not null && isDynamicSubject) EmitMatchDynamicEquals(mc.ValuePattern.PatternValue, matchLocal);
            else if (mc.ValueTest is not null) EmitCaseTestMatches(mc.ValueTest, matchLocal, isString, isDate);
            /* `CASE <valore> AS var [WHEN ...]` con soggetto NON dinamico (es. MATCH "x":
             * il ValuePattern non era coperto e la codegen lanciava "senza alcun pattern").
             * L'uguaglianza col valore è quella di CaseValue; il binding/WHEN è gestito
             * sotto, come per il soggetto dinamico. */
            else if (mc.ValuePattern is not null) EmitCaseTestMatches(mc.ValuePattern, matchLocal, isString, isDate);
            else if (mc.RangeTest is not null && isDynamicSubject) EmitDynamicRangeMatchTest(mc.RangeTest, matchLocal);
            else if (mc.RangeTest is not null) EmitCaseTestMatches(mc.RangeTest, matchLocal, isString, isDate);
            else if (mc.ComparisonTest is not null) EmitCaseTestMatches(mc.ComparisonTest, matchLocal, isString, isDate);
            else throw new NotSupportedException("Backend IL: clausola CASE del MATCH senza alcun pattern riconosciuto.");

            /* `EmitCaseTestMatches` (e i test di tipo/NIL) lasciano il canone BASIC -1/0 —
             * un INT32, che `Brfalse` NON accetta (solo bool/oggetto): il JIT rifiutava
             * l'intero metodo (InvalidProgramException) con un MATCH su un soggetto ANY
             * (`MATCH a` con `a AS ANY` + `CASE 8`/`CASE IS STRING`). Si riduce a
             * `!= 0` con `EmitSelectResultTruth`, come fanno SELECT CASE e i confronti. */
            /* La verità di un confronto/test di tipo è già nel tipo di `Brfalse`: una
             * normalizzazione `!= 0` la riscriverebbe (SimplifyInsts di ILOptim). Le
             * altre forme (canone -1/0, valori) vanno ridotte a `!= 0`. */
            var finishedTest = isTrueSelector
                ? trueTest
                : mc.ParsedTest
                    ?? (CaseTest?)mc.ValueTest ?? (CaseTest?)mc.ValuePattern
                    ?? (CaseTest?)mc.RangeTest ?? (CaseTest?)mc.ComparisonTest
                    ?? mc.TypePattern;
            if (finishedTest is null || !EndsWithCanonicalTruth(finishedTest))
                EmitSelectResultTruth();
            _il.Emit(OpCodes.Brfalse, nextCaseLabel);

            // Il binding avviene PRIMA del WHEN (che può usare la variabile catturata) e
            // del corpo. Il valore catturato è sempre il soggetto: per un pattern di
            // valore il test ha già verificato l'uguaglianza, per un pattern di tipo è
            // il valore stesso che ha superato il type-check.
            EmitMatchBinding(mc, matchLocal, matchType);

            var when = mc.ValuePattern?.WhenCondition ?? mc.TypePattern?.WhenCondition;
            if (when is not null)
            {
                EmitConditionBool(when);
                _il.Emit(OpCodes.Brfalse, nextCaseLabel);
            }

            foreach (var s in mc.Statements) EmitStatement(s);
            _il.Emit(OpCodes.Br, endLabel);

            _il.MarkLabel(nextCaseLabel);
        }

        _il.MarkLabel(endLabel);
    }

    /// <summary>
    /// Test <c>CASE IS NOTHING</c> / <c>CASE IS NIL</c> sul local del soggetto MATCH.
    /// Il significato di NIL dipende dalla rappresentazione:
    /// - stringa/riferimento: <c>null</c>;
    /// - numerico: NaN (sentinel di "niente" del runtime C99 e delle letture safe) —
    ///   <c>x == x</c> è falso solo per NaN, quindi il test è <c>NOT(x == x)</c>;
    /// - altri value type: mai NIL.
    /// </summary>
    /// <summary>
    /// Test di uguaglianza per un soggetto DINAMICO del MATCH (<c>a AS ANY</c>): confronto
    /// di VALORE con <c>IlRuntime.DynamicEquals</c> (double <c>-1.0</c> = uguale), poi
    /// ridotto alla verità 1/0 richiesta da <c>Brfalse</c> del flusso MATCH
    /// (<c>IlRuntime.ToTruthy</c>: <c>-1.0 ≠ 0</c> → 1, <c>0.0</c> → 0).
    /// </summary>
    private void EmitMatchDynamicEquals(Expr value, LocalBuilder valueLocal)
    {
        _il.Emit(OpCodes.Ldloc, valueLocal);
        EmitObjectBoxedArgument(value);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.DynamicEquals), typeof(object), typeof(object)));
        /* `DynamicEquals` ritorna un DOUBLE -1/0, non un oggetto: `ToTruthy(object)` era IL
         * INVALIDO (InvalidProgramException su `MATCH a` con `a AS ANY` e un caso di valore).
         * `conv.i4` lascia il canone -1/0 consumabile da Brfalse/Brtrue. */
        _il.Emit(OpCodes.Conv_I4);
    }

    private void EmitMatchNilTest(LocalBuilder valueLocal)
    {
        var clr = valueLocal.LocalType;
        /* Soggetto TY_VAL (ANY/object, es. `MATCH anyVar`): NIL è il riferimento nullo, il
         * ramo numerico qui sotto sarebbe `ceq` su un riferimento (IL invalido → ILOptim
         * "typeL == typeR"): prima di questo caso `MATCH a` con `a AS ANY` e `CASE IS
         * NOTHING` non compilava. */
        if (clr == typeof(object))
        {
            _il.Emit(OpCodes.Ldloc, valueLocal);
            _il.Emit(OpCodes.Ldnull);
            _il.Emit(OpCodes.Ceq);
            _il.Emit(OpCodes.Neg);          // canone -1/0: `true` (bool 1) → -1
            return;
        }
        if (clr == typeof(double) || clr == typeof(float) || clr == typeof(decimal)
            || clr == typeof(int) || clr == typeof(uint) || clr == typeof(long) || clr == typeof(ulong)
            || clr == typeof(short) || clr == typeof(ushort) || clr == typeof(byte) || clr == typeof(sbyte)
            || clr == typeof(bool))
        {
            _il.Emit(OpCodes.Ldloc, valueLocal);
            _il.Emit(OpCodes.Ldloc, valueLocal);
            _il.Emit(OpCodes.Ceq);          // 0 per NaN, 1 altrimenti
            _il.Emit(OpCodes.Ldc_I4_0);
            _il.Emit(OpCodes.Ceq);          // inverte: 1 per NaN
            _il.Emit(OpCodes.Neg);          // 1 → -1 (canone booleano BASIC)
            return;
        }
        if (clr == typeof(string) || !clr.IsValueType)
        {
            _il.Emit(OpCodes.Ldloc, valueLocal);
            _il.Emit(OpCodes.Ldnull);
            _il.Emit(OpCodes.Ceq);
            _il.Emit(OpCodes.Neg);          // canone -1/0: `true` (bool 1) → -1
            return;
        }
        _il.Emit(OpCodes.Ldc_I4_0);
    }

    /// <summary>
    /// Cattura della variabile del MATCH (<c>CASE valore AS v</c> / <c>CASE IS Tipo AS v</c>):
    /// scrive il soggetto nel local del simbolo registrato dal binder. Il local è creato
    /// qui con lo STESSO tipo CLR del soggetto; se il binder non ha potuto inferire un tipo
    /// concreto (simbolo <see cref="InferredType"/>), il tipo del simbolo viene raffinato a
    /// quello del soggetto, così il WHEN e il corpo emettono operazioni coerenti.
    /// </summary>
    private void EmitMatchBinding(MatchCaseClause clause, LocalBuilder matchLocal, DataType matchType)
    {
        var nameToken = clause.TypePattern?.VariableName ?? clause.ValuePattern?.VariableName;
        if (nameToken is null) return;

        var symbolId = ResolveMatchCaptureSymbolId(clause, nameToken);
        if (symbolId < 0)
            throw new NotSupportedException(
                $"Backend IL: variabile di cattura '{nameToken.Lexeme}' del MATCH non risolta dal binder.");

        if (_program.Symbols.GetSymbol(symbolId).DataType is InferredType)
            _program.Symbols.UpdateSymbolType(symbolId, matchType);

        if (!_locals.TryGetValue(symbolId, out var bindLocal))
        {
            bindLocal = _il.DeclareLocal(matchLocal.LocalType);
            _locals[symbolId] = bindLocal;
            _localByName[nameToken.Lexeme.ToUpperInvariant()] = bindLocal;
        }

        _il.Emit(OpCodes.Ldloc, matchLocal);
        _il.Emit(OpCodes.Stloc, bindLocal);
    }

    private int ResolveMatchCaptureSymbolId(MatchCaseClause clause, Token nameToken)
    {
        if (clause.ScopeId >= 0)
        {
            var scope = _program.Symbols.GetScope(clause.ScopeId);
            if (scope.SymbolsByName.TryGetValue(nameToken.Lexeme, out var ids) && ids.Count > 0)
                return ids[^1];
        }
        var candidates = _program.Symbols.FindSymbolsByName(nameToken.Lexeme);
        // Preferisci un simbolo LOCALE dello scope della clausola, poi un locale qualsiasi.
        var local = candidates.FirstOrDefault(s => s.ScopeId == clause.ScopeId)
                    ?? candidates.FirstOrDefault(s => s.Flags.HasFlag(SymbolFlags.IsLocal));
        return local?.Id ?? -1;
    }

    /// <summary>
    /// Nucleo condiviso da SELECT CASE (una lista di test OR-ati per clausola) e MATCH (un
    /// solo test per clausola): lascia un BOOLEANO (0/1) sullo stack che indica se
    /// <paramref name="valueLocal"/> soddisfa <paramref name="test"/> — mai un branch
    /// diretto, cosi' il chiamante decide da sé come combinarlo (Brtrue per un singolo OR
    /// in SELECT CASE, Brfalse per l'unico test di una clausola MATCH).
    /// <see cref="CaseTypePattern"/>/<see cref="CaseValuePattern"/> non supportati qui
    /// (nessun binding di variabile in questo backend) — lanciano esplicito, il chiamante
    /// MATCH li intercetta comunque prima con un controllo dedicato per un messaggio più
    /// chiaro; SELECT CASE non li produce mai (non fanno parte della sua grammatica).
    /// </summary>
}
