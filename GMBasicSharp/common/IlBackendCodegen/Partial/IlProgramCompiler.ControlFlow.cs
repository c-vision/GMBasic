// FILE: IlBackend/Partial/IlProgramCompiler.ControlFlow.cs
// PARTIAL — dominio CONTROL FLOW (case/try-catch/throw/error/for/next/foreach/
// branch/jump/matrix/vector/ternary).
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

/// <summary>Partial del transpiler IL: dominio CONTROL FLOW.</summary>
public sealed partial class IlProgramCompiler
{

    /// <summary>
    /// Vero se il test <c>CASE</c> va valutato come CONDIZIONE sul selettore-flag di
    /// <c>SELECT CASE TRUE</c> (`-1`/`0`):
    /// <list type="bullet">
    /// <item><c>CASE &lt;espressione&gt;</c> (valore, pattern, <c>CASE x = 7</c>): la
    /// condizione è l'espressione;</item>
    /// </list>
    /// <c>CASE IS &lt;tipo&gt;</c> è invece un test sul SOGGETTO (il suo tipo runtime, come
    /// nel MATCH): non una condizione sul flag.
    /// </summary>
    private static bool IsTrueSelectorTest(CaseTest test, LocalBuilder valueLocal) =>
        valueLocal.LocalType == typeof(int) && test is not CaseTypePattern;

    /// <summary>
    /// Emette il test di UNA clausola <c>CASE</c>: lascia sullo stack un valore -1/0 (canone
    /// booleano BASIC) che il chiamante consuma con <c>Brtrue</c>.
    /// </summary>
    /// <param name="valueLocal">local del selettore (double/string/object/int32 flag).</param>
    /// <param name="isString">il selettore è una STRINGA (confronti testuali).</param>
    /// <param name="selectIsDate">il selettore è una DATA (local <c>DateTime</c>): gli
    /// operandi dei test di VALORE vengono portati a data, altrimenti i confronti
    /// <c>clt/cgt/ceq</c> tra <c>DateTime</c> e <c>double</c> sono IL NON VALIDO.</param>
    private void EmitCaseTestMatches(CaseTest test, LocalBuilder valueLocal, bool isString,
        bool selectIsDate = false)
    {
        /* Selettore BOOLEANO (`SELECT CASE TRUE`): il soggetto è la condizione, non un
         * valore da confrontare. Canonico per le 4 gambe: il caso vale se il test è VERO
         * (`CASE 0`, `CASE 1`, `CASE (1 = 2)` NON scattano; `CASE -1`, `CASE 3 = 3`,
         * `CASE IS > 5` sì). `CASE x = 7` (CaseComparison) è già il confronto completo. */
        if (IsTrueSelectorTest(test, valueLocal))
        {
            EmitSelectConditionTest(test, valueLocal);
            return;
        }
        switch (test)
        {
            case CaseValue cv:
                if (selectIsDate)
                {
                    EmitCaseSelectorAsValue(valueLocal);
                    if (TryEmitCaseBitOperand(cv.Value)) break;
                    EmitCaseOperandAsSelectValue(cv.Value, true, false);
                    EmitComparisonOnStackValues(TokenKind.Equal, false);
                    break;
                }
                _il.Emit(OpCodes.Ldloc, valueLocal);
                if (TryEmitCaseBitOperand(cv.Value)) break;
                EmitCaseOperandAsSelectValue(cv.Value, selectIsDate, isString);
                EmitComparisonOnStackValues(TokenKind.Equal, isString);
                break;

            case CaseRange cr:
            {
                var failLabel = _il.DefineLabel();
                var doneLabel = _il.DefineLabel();
                /* Selettore DATA: lo STACK deve avere `[selettore][operando]` — `clt/cgt/[xor]`
                 * di EmitComparison valutano `sinistra OP destra` con la SINISTRA in cima
                 * (come EmitBinaryExpression, che spinge prima la destra). */
                if (selectIsDate)
                {
                    EmitCaseSelectorAsValue(valueLocal);
                    EmitCaseOperandAsSelectValue(cr.Start, true, false);
                    EmitComparisonOnStackValues(TokenKind.GreaterEqual, false);
                    _il.Emit(OpCodes.Brfalse, failLabel);
                    EmitCaseSelectorAsValue(valueLocal);
                    EmitCaseOperandAsSelectValue(cr.End, true, false);
                    EmitComparisonOnStackValues(TokenKind.LessEqual, false);
                    _il.Emit(OpCodes.Br, doneLabel);
                    _il.MarkLabel(failLabel);
                    _il.Emit(OpCodes.Ldc_I4_0);
                    _il.MarkLabel(doneLabel);
                    break;
                }
                _il.Emit(OpCodes.Ldloc, valueLocal);
                EmitExpression(cr.Start);
                EmitComparisonOnStackValues(TokenKind.GreaterEqual, isString);
                _il.Emit(OpCodes.Brfalse, failLabel);
                _il.Emit(OpCodes.Ldloc, valueLocal);
                EmitExpression(cr.End);
                EmitComparisonOnStackValues(TokenKind.LessEqual, isString);
                _il.Emit(OpCodes.Br, doneLabel);
                _il.MarkLabel(failLabel);
                _il.Emit(OpCodes.Ldc_I4_0);
                _il.MarkLabel(doneLabel);
                break;
            }

            case CaseComparison cc:
                if (selectIsDate)
                {
                    EmitCaseSelectorAsValue(valueLocal);
                    EmitCaseOperandAsSelectValue(cc.Value, true, false);
                    EmitComparisonOnStackValues(cc.Operator.Kind, false);
                    break;
                }
                _il.Emit(OpCodes.Ldloc, valueLocal);
                EmitExpression(cc.Value);
                EmitComparisonOnStackValues(cc.Operator.Kind, isString);
                break;

            case CaseTypePattern ctp:
                EmitMatchTypeTest(ctp.TargetType, valueLocal);
                break;

            case CaseValuePattern cvp:
                // Il binding della cattura è gestito dal chiamante (MATCH); qui serve solo
                // il test di uguaglianza col valore del pattern.
                _il.Emit(OpCodes.Ldloc, valueLocal);
                EmitCaseValueOperand(cvp.PatternValue);
                EmitComparisonOnStackValues(TokenKind.Equal, isString);
                break;

            default:
                throw new NotSupportedException($"Backend IL: test CASE '{test.GetType().Name}' non ancora supportato.");
        }
    }

    /// <summary>
    /// Test di un <c>CASE</c> di <c>SELECT CASE TRUE</c>: il caso vale se la CONDIZIONE è
    /// vera (<c>!= 0</c>), come nelle 4 gambe. Il flag -1 del selettore non entra nel test:
    /// <list type="bullet">
    /// <item><c>CASE &lt;espr&gt;</c> (<c>CASE x</c>, <c>CASE (3 = 3)</c>) e <c>CASE x = 7</c>
    /// (parser: <see cref="CaseComparison"/> con <c>=</c>): verità dell'espressione;</item>
    /// <item><c>CASE IS &gt; x</c> / <c>CASE lo TO hi</c>: verità dei confronti sul FLAG
    /// (1/0 ≠ 0, il selettore è vero);</item>
    /// <item><c>CASE IS &lt;tipo&gt;</c>: il test di tipo sul SOGGETTO.</item>
    /// </list>
    /// </summary>
    private static Expr UnwrapGrouping(Expr e) => e is GroupingExpr g ? UnwrapGrouping(g.Expression) : e;

    /// <summary>
    /// Valore di un <c>CASE</c> da confrontare col selettore. Un'ESPRESSIONE calcolata
    /// (<c>CASE x &gt; 1</c>) non è un valore ma una condizione: il CLR la produce come
    /// <c>bool</c>, che confrontato col locale double sarebbe IL di tipo misto (ILOptim
    /// "typeL == typeR"). La sua VERITÀ (0/1) è invece un valore confrontabile: un selettore
    /// double 0/1 la eguaglia, e un selettore non numerico non può eguagliarla.
    /// </summary>
    private void EmitCaseValueOperand(Expr value)
    {
        EmitExpression(value);
        if (UnwrapGrouping(value) is BinaryExpr) EmitSelectResultTruth();
    }

    /// <summary>
    /// Converte sullo stack il valore di un operando <c>CASE</c> nella forma confrontabile
    /// col SELETTORE del <c>SELECT CASE</c> (canone: confronto reale col selettore).
    /// <list type="bullet">
    /// <item>selettore DATA (local <c>DateTime</c>): il valore diventa data
    /// (<see cref="IlRuntime.ToDateTime"/>, OADate/seriali e testo ISO compresi);</item>
    /// <item>operando DINAMICO su selettore numerico: <see cref="IlRuntime.ToDouble"/> (un
    /// testo non numerico vale 0), così un <c>CASE 0 TO 10</c> resta un confronto numerico;</item>
    /// <item>altrimenti: il valore così com'è (stesso tipo CLR del locale).</item>
    /// </list>
    /// </summary>
    private void EmitCaseOperandAsSelectValue(Expr value, bool selectIsDate, bool selectIsString)
    {
        if (selectIsDate)
        {
            /* Il confronto avviene su OADate (double): `clt/cgt/ceq` su System.DateTime non
             * sono accettati dal verificatore in tutti i casi (InvalidProgramException sul
             * `CASE 1` di un selettore DATA). Stesso canone del binario `=`/`>`/… che usa
             * `IlRuntime.ToOADate` su entrambi gli operandi. */
            EmitObjectBoxedArgument(value);
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToDateTime), typeof(object)));
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToOADate), typeof(DateTime)));
            return;
        }
        if (selectIsString) { EmitExpression(value); return; }
        var t = NormalizeInferredType(InferType(value));
        /* Un'ESPRESSIONE calcolata ha come TIPO la sua verità, non il tipo del valore: un
         * `conv.r8` sul `bool`/canone che lascia davvero è IL doppio (probe p_b8: `cgt; neg;
         * conv.r8; conv.i8;`). I KIND del selettore e dell'operando si confrontano sul VALORE:
         * la verità 1/0 è già un value confrontabile e convergente sul merge. */
        if (!(selectIsDate || selectIsString) && UnwrapGrouping(value) is BinaryExpr)
        {
            EmitSelectTrueOperand(UnwrapGrouping(value));
            return;
        }
        if (IlConversion.IsNumeric(t) || t is BitType)
        {
            EmitExpression(value);
            var clr = DataTypeMapper.Map(t, _types, _classTypes);
            if (clr != _types.Double) IlConversion.EmitConvert(_il, _types, t, clr, _types.Double);
            return;
        }
        EmitExpression(value);
    }

    /// <summary>Spinge il SELETTORE del <c>SELECT CASE</c> come OADate (double) quando il
    /// selettore è una data: è la forma su cui si confrontano i `CASE` (vedi
    /// <see cref="EmitCaseOperandAsSelectValue"/>).</summary>
    private void EmitCaseSelectorAsValue(LocalBuilder valueLocal)
    {
        _il.Emit(OpCodes.Ldloc, valueLocal);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToOADate), typeof(DateTime)));
    }

    /// <summary>
    /// Lato di <c>CASE lo TO hi</c> sul selettore di <c>SELECT CASE TRUE</c>, lasciato come
    /// VALORE double (è ciò che si confronta con lo zero del range) e non come test di verità:
    /// <list type="bullet">
    /// <item>numero/variabile numerica: convertito a double;</item>
    /// <item>ANY o testo: <c>IlRuntime.ToDouble</c> (il testo non numerico vale 0);</item>
    /// <item>espressione calcolata (<c>CASE (1 = 1) TO ...</c>): il CLR la produce come
    /// <c>bool</c>: la sua verità 0/1.</item>
    /// </list>
    /// </summary>
    private void EmitSelectRangeSide(Expr side)
    {
        var inner = UnwrapGrouping(side);
        if (inner is BinaryExpr) { EmitSelectTrueOperand(inner); return; }
        EmitExpression(side);
        var type = NormalizeInferredType(InferType(inner));
        if (type is ByteType or SByteType or BitType or IntegerType or UIntegerType
            or LongType or ULongType or QuadType or UQuadType or DoubleType or SingleType
            or CurrencyType)
        {
            var clr = DataTypeMapper.Map(type, _types, _classTypes);
            if (clr != _types.Double) IlConversion.EmitConvert(_il, _types, type, clr, _types.Double);
            return;
        }
        /* ANY / testo / altro valore boxato: lo zero del valore (un testo non numerico vale 0).
         * Il chiamante paga la conversione solo quando serve. */
        EmitObjectBoxedArgument(inner);
        _il.Emit(OpCodes.Call, _types.IlRuntimeToDoubleMethod);
    }

    private void EmitSelectConditionTest(CaseTest test, LocalBuilder flagLocal)
    {
        /* Il parser avvolge in parentesi il test (`CASE (1 = 2)` → GroupingExpr): la forma
         * interna è quella da emettere, altrimenti InferType del raggruppamento decide il
         * tipo sbagliato e la verità esce 0 (→ UnwrapGrouping). `CASE IS <tipo>` non arriva
         * qui: è il test di tipo sul soggetto (vedi IsTrueSelectorTest). */
        switch (test)
        {
            case CaseValue cv:
                EmitSelectTrueOperand(UnwrapGrouping(cv.Value));
                break;

            case CaseValuePattern cvp:
                EmitSelectTrueOperand(UnwrapGrouping(cvp.PatternValue));
                break;

            case CaseComparison { Operator.Kind: TokenKind.Equal } eqTest:
                EmitSelectTrueOperand(UnwrapGrouping(eqTest.Value));
                break;

            case CaseComparison cc:
            {
                /* `CASE IS > x` (e altri operatori): il selettore è il flag vero; il confronto
                 * `-1 > x` è la condizione, e il caso vale se il confronto è VERO. Il flag va
                 * portato nel formato double prima del confronto (int32 vs double = IL
                 * invalido: ILOptim "typeL == typeR"). */
                _il.Emit(OpCodes.Ldc_I4_M1);
                _il.Emit(OpCodes.Conv_R8);
                EmitDoubleArgument(cc.Value);
                EmitComparison(cc.Operator.Kind, floatSides: true);
                break;
            }

            case CaseRange cr:
            {
                /* Il flag del selettore è VERO: il caso vale se il flag cade in [lo, hi].
                 * I lati del range sono VALORI (variabile, confronto, ANY): si spingono sullo
                 * stack NEL LORO TIPO e si confrontano col flag -1 dello stesso tipo. Un
                 * `EmitSelectApprox` (test di verità) non è un valore e lascerebbe lo stack
                 * vuoto al confronto. */
                var flagTrueVal = _il.DefineLabel();
                var flagDone = _il.DefineLabel();
                EmitSelectRangeSide(cr.Start);
                _il.Emit(OpCodes.Ldc_I4_M1);
                _il.Emit(OpCodes.Conv_R8);
                EmitComparison(TokenKind.LessEqual, floatSides: true);        // lo <= -1
                _il.Emit(OpCodes.Brfalse, flagDone);
                EmitSelectRangeSide(cr.End);
                _il.Emit(OpCodes.Ldc_I4_M1);
                _il.Emit(OpCodes.Conv_R8);
                EmitComparison(TokenKind.GreaterEqual, floatSides: true);     // hi >= -1
                _il.Emit(OpCodes.Brfalse, flagDone);
                _il.Emit(OpCodes.Ldc_I4_M1);
                _il.Emit(OpCodes.Br, flagTrueVal);
                _il.MarkLabel(flagDone);
                _il.Emit(OpCodes.Ldc_I4_0);
                _il.MarkLabel(flagTrueVal);
                break;
            }

            case CaseTypePattern:
                /* Il selettore di `SELECT CASE TRUE` è un flag, non un valore tipizzato:
                 * `CASE IS <tipo>` vale come il flag (vero = -1). */
                _il.Emit(OpCodes.Ldloc, flagLocal);
                break;

            default:
                throw new NotSupportedException(
                    $"Backend IL: test CASE '{test.GetType().Name}' non supportato su SELECT CASE TRUE.");
        }
    }

    /// <summary>
    /// Operando di un test nel dominio del FLAG di <c>SELECT CASE TRUE</c> (vedi
    /// <see cref="EmitSelectStatement"/>): porta sullo stack la VERITÀ della condizione —
    /// <c>1</c> se vera, <c>0</c> se falsa — per qualunque tipo (numero, stringa, ANY,
    /// confronto, <c>IS</c>). È il canone delle altre gambe: <c>CASE 0</c> e
    /// <c>CASE (1 = 2)</c> non scattano, <c>CASE -1</c>, <c>CASE (3 = 3)</c> e
    /// <c>CASE x IS INTEGER</c> (x numerico) sì.
    /// </summary>
    private void EmitSelectTrueOperand(Expr value)
    {
        var inner = value is GroupingExpr grp ? grp.Expression : value;
        /* Costante NOTA (`CASE 0`): la verità si decide a compile time — nessun valore da
         * valutare. Un `conv.r8` su un valore già double (`a = 7`) era un `ceq` double/double
         * VALIDO solo per caso; qui la forma è esplicita. */
        if (TryEmitConstantTruth(inner)) return;
        /* TEST di tipo (`x IS STRING`, …): dentro un `CASE` il valore è una VERITÀ. Un solo
         * emettitore, <see cref="EmitTrueCondValue"/>: decide sul KIND del VALORE
         * (`IsStringKindRuntime`/`IsNumericKindRuntime`, senza `box` del tipo statico — su un
         * `DIM a AS ANY` il tipo dedotto è TEXT e il `box Double` produceva IL non valido,
         * probe mt4/mt7/mt8). PRIMA del ramo dei confronti: `IS` è un `BinaryExpr` e
         * il filtro `not TokenKind.Is` lo lasciava a questo emettitore — con due produttori
         * della stessa verità qualunque correzione restava inefficace.
         * Il flag del selettore è 0/-1: un `bool` (verità di un KIND) basta a `Brtrue`. */
        if (inner is BinaryExpr { Op.Kind: TokenKind.Is } isTypeBinary)
        {
            EmitTrueCondValue(isTypeBinary, isTypeTest: true);
            return;
        }
        /* CONFRONTI e combinazioni logiche (AND/OR): il valore sullo stack è già la VERITÀ
         * dell'istruzione CLR che lo produce (`ceq`/`clt`/`cgt`, `and`/`or`), idonea a
         * `Brtrue` — nessuna normalizzazione. Un `ceq` su `bool`, che il tipico sorgente
         * scriverebbe come `(a == b) == 0/1`, sarebbe però riscritto dal pass SimplifyInsts
         * di ILOptim (`((x op y) == 0)` → `x !op y`) e il ternario verità/falso non verrebbe
         * più valutato: la semantica sarebbe quella dell'IL NON ottimizzato. */
        if (inner is BinaryExpr binary)
        {
            EmitExpression(binary);
            /* `AND`/`OR` lasciano il canone -1/0 in DOUBLE (`conv.r8` dei due rami): il test va
             * fatto come `!= 0` con uno zero double (`ceq; ldc.i4.0; ceq`), MAI con `cgt.un`
             * (-1.0 non è > 0.0 e il caso non scattava; `cgt.un` è corretto solo per l'int32,
             * dove il confronto è unsigned). Il confronto double/int è IL rifiutato da ILOptim
             * ("typeL == typeR") — `SELECT CASE TRUE` con `CASE a > 0 AND a < 2`, probe p_b8. */
            if (binary.Op.Kind is TokenKind.And or TokenKind.Or)
            {
                _il.Emit(OpCodes.Ldc_I4_0);
                _il.Emit(OpCodes.Conv_R8);
                _il.Emit(OpCodes.Ceq);
                _il.Emit(OpCodes.Ldc_I4_0);
                _il.Emit(OpCodes.Ceq);
            }
            return;
        }
        /* BIT, BOOLEANO o TEST di un valore ANY (`CASE b` con `b AS BIT`, `CASE x IS INTEGER`,
         * `CASE <espressione ANY>`): la verità va chiesta al `IlRuntime.ToTruthy(object)`, come
         * per i numeri. NON a `EmitSelectApproxByType`: per un bool finito in un object quel
         * ramo emetteva `conv.u1` su un RIFERIMENTO (InvalidProgram) e per un test di tipo
         * `conv.r8` su un bool (confronto bool/double = ILOptim "typeL == typeR", probe sp6).
         * Il testo resta sul ramo APPROX della verità testuale ("" → falso). */
        if (NonTestTextValue(inner))
        {
            /* BIT o NULL: int32/bool già sullo stack; si boxa (il runtime accetta null). Il
             * test di tipo non arriva qui (ramo `IS` sopra). */
            EmitExpression(inner);
            var truthClr = DataTypeMapper.Map(NormalizeInferredType(InferType(inner)), _types, _classTypes);
            if (truthClr.IsValueType) _il.Emit(OpCodes.Box, truthClr);
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToTruthy), typeof(object)));
            return;
        }
        if (NormalizeInferredType(InferType(inner)) is not StringType)
        {
            /* Verità 1/0 di qualunque valore boxato (anche `-1` del canone BIT) — valore
             * numerico, non più il flag di confronto. Il `box` è OBBLIGATORIO: senza, il
             * riferimento restava sullo stack e il JIT rifiutava il metodo. */
            EmitExpression(inner);
            if (DataTypeMapper.Map(NormalizeInferredType(InferType(inner)), _types, _classTypes) is { } vt && vt.IsValueType)
                _il.Emit(OpCodes.Box, vt);
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToTruthy), typeof(object)));
            return;
        }
        EmitExpression(value);
        /* Verità TESTUALE, canone UNICO delle 4 gambe (`PCodeTruthy`, C99Native
         * `gmb_val_is_true_textual`): "" e NIL sono FALSI, "FALSE" è falso, un testo NON
         * numerico è VERO (solo lo zero numerico è falso). Prima `ToDouble` riduceva "x" a 0
         * → su IL `CASE "x"` NON scattava mentre PCode/VM-C/C99Native dicevano vero. */
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToTruthy), typeof(object)));
        return;
    }

    /// <summary>
    /// VERITÀ di un valore (<c>CASE &lt;espressione&gt;</c> in <c>SELECT/MATCH TRUE</c> e
    /// condizione di un <c>IF</c>) secondo il canone comune delle 4 gambe: confronto/test di
    /// tipo → la loro verità (bool CLR); valore di tipo noto → verità boxata
    /// <see cref="IlRuntime.ToTruthy"/>, che per una STRINGA segue
    /// <see cref="IlRuntime.ToTruthyTextual"/> ("" → falso, "x" → vero).
    /// </summary>
    private void EmitTruthOperand(Expr value)
    {
        var inner = UnwrapGrouping(value);
        /* La VERITÀ di un test di tipo è un valore: per un `IS <tipo>` il KIND del valore
         * boxato (mai un `box` col tipo statico a euristica, probe mt4/mt7). */
        if (inner is BinaryExpr { Op.Kind: TokenKind.Is })
        {
            EmitTrueCondValue(inner, isTypeTest: true);
            return;
        }
        if (inner is BinaryExpr) { EmitExpression(inner); return; }
        EmitExpression(inner);
        var clr = DataTypeMapper.Map(NormalizeInferredType(InferType(inner)), _types, _classTypes);
        if (clr.IsValueType) _il.Emit(OpCodes.Box, clr);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToTruthy), typeof(object)));
    }

    /// <summary>
    /// Verità di un valore usato come CONDIZIONE di un <c>CASE</c>
    /// (<c>SELECT CASE TRUE : CASE &lt;cond&gt;</c>, <c>MATCH TRUE</c>) come VALORE CLR puro
    /// <c>1/0</c> (non il canone -1/0): il caso scatta se è <c>1</c>.
    /// <para>
    /// Ogni forma è decisa sul VALORE boxato e non sul tipo statico dell'espressione:
    /// <list type="bullet">
    /// <item><c>x IS &lt;tipo&gt;</c> / <c>x IS NOTHING</c>: i KIND del runtime
    /// (<c>IsStringKind</c>/<c>IsNumericKind</c>/<c>IsNilKind</c>, gli stessi di
    /// <c>CASE IS &lt;tipo&gt;</c> e delle altre gambe). Prima si passava dal tipo CLR del
    /// soggetto: un <c>DIM a AS ANY</c> poteva emettere <c>box Double</c> su una stringa
    /// (IL non valido, probe mt4/mt7);</item>
    /// <item>confronto/logica: la verità CLR già prodotta dall'operatore;</item>
    /// <item>qualunque altro valore: <see cref="IlRuntime.IsTruthyKind"/>, il canone comune
    /// (testo <c>""</c>/<c>"False"</c> falso, testo non numerico vero).</item>
    /// </list>
    /// </para>
    /// </summary>
    private void EmitTrueCondValue(Expr value, bool isTypeTest = false)
    {
        var inner = UnwrapGrouping(value);
        if (inner is BinaryExpr { Op.Kind: TokenKind.Is } isBinary)
        {
            /* `IS` con lato destro NON-tipo (canone §3.2: `a IS 5`, `a IS (c + 3)`): il
             * risultato è la VERITÀ del DESTRO, non un test di tipo. Senza questo ramo il
             * fallback `new NilType()` rispondeva "a è NIL" (`CASE a IS 5` in
             * `SELECT CASE TRUE`). */
            if (IsNonTypeIs(isBinary))
            {
                EmitTrueCondValue(isBinary.Right);
                return;
            }
            /* Il valore resta un `object` (lo stack può contenere il local del soggetto,
             * già object per un ANY): un `box <tipo statico>` era IL non valido quando
             * il tipo dedotto non era quello reale (probe mt4/mt7: `box Double` su una
             * stringa). I KIND leggono il valore com'è. */
            EmitExpression(isBinary.Left);
            var target = NormalizeInferredType(isBinary.Right is TypeExpr te ? te.Type : new NilType());
            if (target is NilType)
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsNilKindRuntime), typeof(object)));
            else if (target is StringType)
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsStringKindRuntime), typeof(object)));
            else if (IlConversion.IsNumeric(target))
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsNumericKindRuntime), typeof(object)));
            else
            {
                /* CLASS/collezioni: test di ISTANZA sul valore (vale sia per object che per un
                 * riferimento tipizzato). */
                _il.Emit(OpCodes.Isinst, DataTypeMapper.Map(target, _types, _classTypes));
                _il.Emit(OpCodes.Ldnull);
                _il.Emit(OpCodes.Cgt_Un);
            }
        }
        else
        {
            /* OGNI valore (comprese le BinaryExpr: `a IS (c + 3)`) ha la verità boxata
             * (canone testuale compreso). Prima le BinaryExpr finivano su un ramo
             * "la verità CLR è già il risultato dell'operatore", che per `c + 3` non esiste:
             * `a IS (c + 3)` restava `true` invece di -1 su IL. */
            EmitExpression(inner);
            var truthClr = DataTypeMapper.Map(NormalizeInferredType(InferType(inner)), _types, _classTypes);
            if (truthClr.IsValueType) _il.Emit(OpCodes.Box, truthClr);
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ToTruthy), typeof(object)));
        }
        /* VERITÀ come valore CLR puro (1/0, zero = falso). Sullo stack c'è un int32 o un
         * bool: `ldc.i4.0; cgt.un` è nello stesso tipo (niente `conv.i4`/double, che ILOptim
         * ripiegava in un confronto INT/NInt, probe is_mt/mt4). */
        _il.Emit(OpCodes.Ldc_I4_0);
        _il.Emit(OpCodes.Cgt_Un);
        _il.Emit(OpCodes.Conv_I4);
    }

    /// <summary>
    /// Vero se il valore <paramref name="value"/> va giudicato con
    /// <see cref="IlRuntime.ToTruthy(object)"/> (verità di un valore BOXATO) e non con i rami
    /// numerico/testuale di <see cref="EmitSelectTrueOperand"/>: BIT/booleano (il bool CLR non
    /// è un double e finito in un object romperebbe l'IL), NULL, test di tipo (<c>IS</c>,
    /// <c>IS NOTHING</c>, che il CLR produce come <c>bool</c>) e qualunque valore la cui verità
    /// è già l'esito di un'operazione CLR.
    /// </summary>
    private bool NonTestTextValue(Expr value)
    {
        /* Il raggruppamento è trasparente: `CASE (a IS STRING)` è il test `a IS STRING`. */
        if (value is GroupingExpr g) return NonTestTextValue(g.Expression);
        var t = NormalizeInferredType(InferType(value));
        if (t is BitType or NilType) return true;
        var clr = DataTypeMapper.Map(t, _types, _classTypes);
        return clr == typeof(bool);
    }

    /// <summary>
    /// Se <paramref name="value"/> è una costante nota (letterale numerico/booleano, anche
    /// dentro parentesi), lascia sullo stack la sua VERITÀ <c>1</c>/<c>0</c> e ritorna vero.
    /// Il letterale <c>NumberExpr</c> di un confronto booleano vale -1/0 (canone BASIC); un
    /// numero nudo la propria verità (<c>≠ 0</c>).
    /// </summary>
    private bool TryEmitConstantTruth(Expr value)
    {
        switch (value)
        {
            case GroupingExpr g:
                return TryEmitConstantTruth(g.Expression);
            case BooleanExpr b:
                _il.Emit(b.Value ? OpCodes.Ldc_I4_1 : OpCodes.Ldc_I4_0);
                return true;
            case NumberExpr n:
                _il.Emit(n.Value != 0.0 ? OpCodes.Ldc_I4_1 : OpCodes.Ldc_I4_0);
                return true;
            case StringExpr s:
                _il.Emit(s.Value.Length > 0 ? OpCodes.Ldc_I4_1 : OpCodes.Ldc_I4_0);
                return true;
            default:
                return false;
        }
    }

    /// <summary>
    /// Vero se <paramref name="value"/> è un'espressione di soli letterali (anche dentro
    /// parentesi): il suo valore è noto a compile time, quindi non è un selettore dinamico
    /// da confrontare a runtime.
    /// </summary>
    private static bool IsLiteralExpression(Expr value) => value switch
    {
        NumberExpr or StringExpr or NilExpr => true,
        /* `TRUE`/`FALSE` in un CONFRONTO (`CASE TRUE`, `SELECT CASE TRUE : CASE a = TRUE`)
         * sono una condizione, non un valore noto a compile time: il selettore va valutato
         * a runtime come le altre gambe. Solo un `TRUE` NURO come caso è la verità 1. */
        BooleanExpr => false,
        GroupingExpr g => IsLiteralExpression(g.Expression),
        _ => false
    };

    /// <summary>
    /// Letterale per i CASI di <c>SELECT CASE</c>: come <see cref="IsLiteralExpression"/> ma
    /// il BIT letterale (<c>CASE TRUE</c>) è un valore noto.
    /// </summary>
    private static bool IsCaseLiteralExpression(Expr value) => value switch
    {
        BooleanExpr => true,
        GroupingExpr g => IsCaseLiteralExpression(g.Expression),
        _ => IsLiteralExpression(value)
    };

    /// <summary>
    /// Il caso di un <c>SELECT CASE &lt;valore&gt;</c> che RAPPRESENTA un BIT
    /// (<c>CASE a = TRUE</c>): è già una CONDIZIONE completa, non <c>a == BIT</c>. Emette
    /// la condizione una volta sola e la riporta alla verità 1/0 (l'uguaglianza col selettore
    /// la fa il chiamante). Ritorna falso per le altre forme.
    /// </summary>
    private bool TryEmitCaseBitOperand(Expr value)
    {
        if (value is not BinaryExpr { Op: { Kind: TokenKind.Equal } }) return false;
        EmitExpression(value);
        EmitSelectResultTruth();
        return true;
    }

    /// <summary>
    /// Stima il tipo CLR di un valore DINAMICO pre-compilato (IlRuntime.DynamicEquals e simili
    /// restituiscono double <c>-1.0/0.0</c>): serve a normalizzare la verità con un confronto
    /// nello STESSO tipo. Solo le costanti hanno un tipo noto; tutto il resto è double.
    /// </summary>
    private static DataType DynamicValueType(Expr value) => value switch
    {
        GroupingExpr g => DynamicValueType(g.Expression),
        BooleanExpr => new BitType(),
        _ => new DoubleType()
    };
    /// <summary>
    /// Come <see cref="EmitSelectTrueOperand"/> ma per un valore GIÀ valutato e lasciato
    /// sullo stack (usato dai confronti/range dei test CASE TRUE): il valore è immediato,
    /// la verità dipende dal tipo inferito.
    /// </summary>
    private void EmitSelectApprox(Expr value) =>
        EmitSelectApproxByType(NormalizeInferredType(InferType(value)));

    private void EmitSelectApproxOf(Expr value) =>
        EmitSelectApproxByType(NormalizeInferredType(InferType(value)));

    /// <summary>
    /// Porta il valore lasciato sullo stack nella VERITÀ booleana del canone
    /// (<c>1</c> = vero, <c>0</c> = falso): unico punto di normalizzazione dei test
    /// <c>CASE</c> dei selettori booleani (<see cref="EmitCaseTestMatches"/>). Un unico
    /// predicato <c>valore ≠ 0</c> copre tutte le forme che le gambe producono — bool/int32
    /// <c>1/0</c>, int32 <c>-1/0</c>, double <c>-1.0/0</c> dei confronti dinamici. Il
    /// confronto va fatto nel TIPO CLR reale del valore sullo stack: un <c>ceq</c> fra
    /// int32 e double è IL di tipo misto (ILOptim "typeL == typeR" → InvalidProgram).
    /// </summary>
    private void EmitSelectApproxByType(DataType type)
    {
        var normalized = NormalizeInferredType(type);
        var clr = DataTypeMapper.Map(normalized, _types, _classTypes);
        /* Un valore NON ancora sullo stack nasce `ldc.i4.0` = StackType.NInt: il confronto
         * `valore != 0` va fatto con un `0` dello stesso tipo (`conv.i8` → 0 int64). La
         * conversione a double è solo per i valori che arrivano come double. */
        if (clr == typeof(bool))
        {
            /* bool CLR 1/0 già: verità = 1/0 così com'è (niente `conv.r8`). */
            return;
        }
        if (clr != typeof(int) && clr != typeof(long))
        {
            /* Il valore può arrivare come double (confronti, numeri) o boxed (ANY): porta la
             * verità nel tipo CLR REALE — un `ceq` fra int32 e double è IL di tipo misto. */
            IlConversion.EmitConvert(_il, _types, normalized, clr, _types.Double);
        }
        if (clr == typeof(double))
        {
            _il.Emit(OpCodes.Ldc_I4_0);
            _il.Emit(OpCodes.Conv_R8);
            _il.Emit(OpCodes.Cgt_Un);
            _il.Emit(OpCodes.Conv_I4);      // bool 1/0 → int32 (verità del canone)
            return;
        }
        /* `valore != 0` in UN confronto (`cgt.un` con 0): la candena `ceq 0; xor 1` verrebbe
         * riscritta dal pass SimplifyInsts di ILOptim (`(x op 0) == 0` → `x op 0`, `== 1` →
         * `x op 0`) e la normalizzazione sparirebbe — la semantica deve essere quella del
         * binario finale, non dell'IL non ottimizzato. */
        _il.Emit(OpCodes.Ldc_I4_0);
        if (clr is { } t && t != typeof(int))
        {
            /* Zero nel TIPO del valore (un `ldc.i4.0` è StackType.NInt): un locale int è
             * già int32 e il confronto `cgt.un` con NInt è ammesso da ILOptim. */
            if (t == typeof(bool)) _il.Emit(OpCodes.Conv_U1);
            else if (t == typeof(long)) _il.Emit(OpCodes.Conv_I8);
            else if (t == typeof(short)) _il.Emit(OpCodes.Conv_I2);
            else if (t == typeof(byte) || t == typeof(sbyte)) _il.Emit(OpCodes.Conv_U1);
        }
        _il.Emit(OpCodes.Cgt_Un);
        _il.Emit(OpCodes.Conv_I4);      // bool 1/0 → int32 (verità del canone)
    }

    /// <summary>
    /// Riduce a verità 1/0 un test <c>CASE</c> già emesso (è un <c>bool</c> CLR o un int32
    /// <c>-1/0</c>): <c>conv.i4</c> + <c>cgt.un 0</c>. Un <c>ceq 0; xor 1</c> verrebbe
    /// riscritto dal pass SimplifyInsts di ILOptim (<c>(x op 0) == 0</c> → <c>x op 0</c>,
    /// <c>== 1</c> → <c>x op 0</c>): la semantica deve essere quella del binario finale.
    /// </summary>
    private void EmitSelectResultTruth()
    {
        /* Il test arriva come bool CLR (sottotipo bool, int32 sullo stack) o come int32 -1/0:
         * il confronto `!= 0` è fatto con un zero int32 (già lo stesso tipo). */
        _il.Emit(OpCodes.Ldc_I4_0);
        _il.Emit(OpCodes.Cgt_Un);
        _il.Emit(OpCodes.Conv_I4);
    }

    private void EmitMatchTypeTest(DataType targetType, LocalBuilder valueLocal)
    {
        EmitMatchTypeTestRaw(targetType, valueLocal);
        /* I rami di <see cref="EmitMatchTypeTestRaw"/> lasciano già il canone -1/0
         * (costanti `ldc.i4.m1/0`, oppure `IsNumericKind` … `neg`): nessuna
         * normalizzazione ulteriore — un `ceq 0; neg` sarebbe SEMPRE falso (e
         * riscritto da SimplifyInsts di ILOptim). */
    }

    private void EmitMatchTypeTestRaw(DataType targetType, LocalBuilder valueLocal)
    {
        var target = NormalizeInferredType(targetType);
        /* `CASE IS <tipo>` sul selettore-flag di `SELECT CASE TRUE`: il soggetto è il flag
         * `-1`, che è NUMERICO — esattamente come il selettore `SELECT CASE 3` (double).
         * Semantica unica delle 4 gambe: IL risponde qui `flag != 0`, PCode emette
         * `OP_IS_TYPE` (1 = numerico), C99Native/VM/C `IS_TYPE_NUM` su un numerico. */
        if (valueLocal.LocalType == typeof(int))
        {
            // flag ≠ 0 → vero (-1 in tutte le rappresentazioni int32), 0 → falso. La
            // normalizzazione `!= 0` (cgt.un 0) resta UNA sola: con `ceq; ceq; mul` il pass
            // SimplifyInsts di ILOptim la riscriveva e `CASE IS <tipo>` sul flag diventava
            // "sempre vero" — 4 divergenze da PCode/C99Native (probe sp8/sp16).
            _il.Emit(OpCodes.Ldloc, valueLocal);
            _il.Emit(OpCodes.Ldc_I4_0);
            _il.Emit(OpCodes.Cgt_Un);      /* flag != 0 → int32 1/0 */
            _il.Emit(OpCodes.Conv_I4);
            /* Canone BASIC: vero = -1. Il `ceq 0` che c'era qui INVERTIVA il test
             * (`CASE IS INTEGER` su MATCH TRUE → sempre falso). */
            _il.Emit(OpCodes.Neg);
            return;
        }
        var localClr = valueLocal.LocalType;
        var subjectIsString = localClr == typeof(string);
        var subjectIsNumeric = localClr == typeof(double) || localClr == typeof(float)
            || localClr == typeof(decimal) || localClr == typeof(int) || localClr == typeof(uint)
            || localClr == typeof(long) || localClr == typeof(ulong) || localClr == typeof(short)
            || localClr == typeof(ushort) || localClr == typeof(byte) || localClr == typeof(sbyte)
            || localClr == typeof(bool);
        var targetClr = DataTypeMapper.Map(target, _types, _classTypes);

        if (target is NilType)
        {
            EmitMatchNilTest(valueLocal);
            return;
        }

        /* Local VALUE TYPE (es. `DateTime` del selettore DATA di EmitValueSelectChain)
         * verso un test di KIND `object`: va BOXATO. Senza, il test numerico seguente
         * (`CASE IS INTEGER` dopo `CASE IS DATE`) passava un DateTime dove il metodo
         * attende object → InvalidProgramException (probe sdy). */
        void EmitSubjectAsObject()
        {
            _il.Emit(OpCodes.Ldloc, valueLocal);
            if (localClr.IsValueType) _il.Emit(OpCodes.Box, localClr);
        }

        if (target is StringType)
        {
            if (subjectIsString) { _il.Emit(OpCodes.Ldc_I4_M1); return; }
            if (subjectIsNumeric) { _il.Emit(OpCodes.Ldc_I4_0); return; }
            EmitSubjectAsObject();
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsStringKind), typeof(object)));
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.Negate)));
            return;
        }

        if (IlConversion.IsNumeric(target))
        {
            if (subjectIsNumeric) { _il.Emit(OpCodes.Ldc_I4_M1); return; }
            if (subjectIsString) { _il.Emit(OpCodes.Ldc_I4_0); return; }
            EmitSubjectAsObject();
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsMatchNumericKind), typeof(object)));
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.Negate)));
            return;
        }

        /* `CASE IS DATE` / `CASE IS DATETIME`: KIND data/ora. Su un soggetto di tipo data è
         * vero per costruzione — MA solo se VALORIZZATA (seriale OADate ≥ 1): un DATE mai
         * assegnato è lo zero del suo tipo, né data né numero (canone §3.1.1, come il local
         * object di IL `IsDateKind` e C99Native `seriale >= 1 ? -1 : 0`). Su un dinamico si
         * controlla il valore (DateTime boxato o testo ISO-8601 di SQLite — lo stesso
         * fallback di PCode e C99Native). */
        if (target is DateType or DateTimeType)
        {
            if (localClr == typeof(DateTime))
            {
                _il.Emit(OpCodes.Ldloc, valueLocal);
                _il.Emit(OpCodes.Box, typeof(DateTime));
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsDateKind), typeof(object)));
                _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.Negate)));
                return;
            }
            if (subjectIsString || subjectIsNumeric) { _il.Emit(OpCodes.Ldc_I4_0); return; }
            EmitSubjectAsObject();
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.IsDateKind), typeof(object)));
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.Negate)));
            return;
        }

        if (!targetClr.IsValueType)
        {
            if (subjectIsString || subjectIsNumeric) { _il.Emit(OpCodes.Ldc_I4_0); return; }
            EmitSubjectAsObject();
            _il.Emit(OpCodes.Isinst, targetClr);
            _il.Emit(OpCodes.Ldnull);
            _il.Emit(OpCodes.Cgt_Un);
            _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.Negate)));
            return;
        }

        throw new NotSupportedException(
            $"Backend IL: CASE IS <tipo> supporta solo tipi numerici, STRING, NIL/NOTHING e CLASS; trovato '{targetType}'.");
    }

    // ============================================================================
    // TRY/CATCH/FINALLY, THROW, ERROR — vedi TODO Obsidian, Filone B, B7
    // ============================================================================
    //
    // Ogni THROW/ERROR BASIC si incapsula in un UNICO tipo CLR (Basic.BasicException —
    // .NET richiede comunque un vero Exception per `throw`/`catch` nativi, e una CLASS
    // utente come "ValidationError" in ExceptionsCustom.bas non deriva mai da Exception).
    // Un'istanza CLASS lanciata finisce in BasicException.UserExceptionInstance; un codice
    // numerico (THROW 999 / ERROR 999) diventa direttamente l'ErrorCode.
    //
    // TRY/CATCH/FINALLY usa i blocchi IL nativi (BeginExceptionBlock/BeginCatchBlock/
    // BeginFinallyBlock/EndExceptionBlock) — un vantaggio netto di questo backend rispetto
    // al p-code Compiler, che deve reimplementare a mano push/pop di un gestore
    // (OP_PUSH_TRY/OP_POP_TRY). Cattura SEMPRE il singolo tipo BasicException: il dispatch
    // per CatchClause (per tipo di CLASS utente O per il pseudo-tipo ERR, più un eventuale
    // filtro WHEN) avviene TUTTO dentro quell'UNICO blocco catch — mai più `catch` IL con
    // tipi diversi, perché la "specificità" di una CatchClause (es. CATCH ex AS
    // ValidationError) non è il tipo CLR catturato ma il tipo RUNTIME di
    // BasicException.UserExceptionInstance, un dettaglio interno non esprimibile come
    // filtro di tipo CLR diretto.
    //
    // ON ERROR GOTO/RESUME/RESUME NEXT restano esplicitamente NON supportati (cade nel
    // `default` di EmitStatement): un gestore d'errore non strutturato, per-procedura, con
    // ripresa a un punto arbitrario del codice, non ha un mapping naturale su try/catch
    // strutturato — richiederebbe un meccanismo del tutto diverso (installazione di un
    // handler globale + tracciamento del punto di ripresa), fuori scope qui.

    /// <summary>
    /// TRY/CATCH/FINALLY — vedi il commento della sezione sopra per il design generale.
    /// </summary>
    private void EmitTryCatchStatement(TryCatchStmt stmt)
    {
        if (_dispatchedTryEntryLabels.TryGetValue(stmt, out var gosubEntryLabel))
            _il.MarkLabel(gosubEntryLabel);
        var endLabel = _il.BeginExceptionBlock();
        EmitTryGosubContinuationJumps(stmt);

        // Vedi il commento su _activeTryScopes: un GOTO dentro stmt.TryBody il cui
        // target non è tra queste etichette/righe deve uscire dal try con Leave, non Br
        // diretto. Solo il corpo del TRY conta (non CATCH/FINALLY sono gestiti sotto con
        // uno scope dedicato).
        var labelsInTry = new HashSet<string>();
        var linesInTry = new HashSet<int>();
        foreach (var s in stmt.TryBody)
        {
            if (s is LabelStmt ls) labelsInTry.Add(ls.Label.Lexeme);
            linesInTry.Add(s.Position.Line);
        }
        _activeTryScopes.Push((labelsInTry, linesInTry));
        try
        {
            foreach (var s in stmt.TryBody) EmitStatement(s);
        }
        finally
        {
            _activeTryScopes.Pop();
        }
        _il.Emit(OpCodes.Leave, endLabel);

        // UN SOLO catch, di tipo Exception: BasicException (il tipo canonico dei THROW/ERROR
        // BASIC) e qualunque eccezione CLR nativa passano da qui. Il dispatch delle CatchClause
        // avviene DENTRO il catch — così il FINALLY (blocco finally IL, emesso dopo) esegue
        // DOPO il corpo del CATCH, come sulle altre gambe. Prima il dispatch stava dopo
        // EndExceptionBlock: il FINALLY girava PRIMA del CATCH (divergenza con PCode/VM-C/C99).
        var caughtLocal = _il.DeclareLocal(_types.BasicExceptionType);
        if (stmt.CatchClauses.Length == 0)
        {
            /* TRY … FINALLY senza CATCH: nessun dispatch. Un unico catch cattura SOLO per
             * lasciare eseguire il FINALLY e poi ripropaga (semantica corretta: il FINALLY
             * attraversa l'errore). Struttura "catch che rilancia fuori dalla regione":
             * l'ottimizzatore ILOpt non sa ricostruire un `throw` DENTRO try/finally
             * (NullReferenceException in ILGenerator), con questa forma resta ottimizzabile. */
            _il.BeginCatchBlock(_types.ExceptionType);
            var clr0 = _il.DeclareLocal(_types.ExceptionType);
            _il.Emit(OpCodes.Stloc, clr0);
            var notBasic0 = _il.DefineLabel();
            var wrapDone0 = _il.DefineLabel();
            _il.Emit(OpCodes.Ldloc, clr0);
            _il.Emit(OpCodes.Isinst, _types.BasicExceptionType);
            _il.Emit(OpCodes.Brfalse, notBasic0);
            _il.Emit(OpCodes.Ldloc, clr0);
            _il.Emit(OpCodes.Castclass, _types.BasicExceptionType);
            _il.Emit(OpCodes.Stloc, caughtLocal);
            _il.Emit(OpCodes.Br, wrapDone0);
            _il.MarkLabel(notBasic0);
            _il.Emit(OpCodes.Ldloc, clr0);
            _il.Emit(OpCodes.Ldc_I4, stmt.Position.FileId);
            _il.Emit(OpCodes.Ldc_I4, stmt.Position.Line);
            _il.Emit(OpCodes.Ldc_I4, stmt.Position.Column);
            _il.Emit(OpCodes.Newobj, _types.SourcePositionConstructor);
            _il.Emit(OpCodes.Call, _types.BasicExceptionFromClrExceptionMethod);
            _il.Emit(OpCodes.Stloc, caughtLocal);
            _il.MarkLabel(wrapDone0);
            _il.Emit(OpCodes.Leave, endLabel);

            if (stmt.Finally is not null)
            {
                _il.BeginFinallyBlock();
                foreach (var fs in stmt.Finally.Body) EmitStatement(fs);
            }
            _il.EndExceptionBlock();

            var nothing0 = _il.DefineLabel();
            _il.Emit(OpCodes.Ldloc, caughtLocal);
            _il.Emit(OpCodes.Brfalse, nothing0);
            _il.Emit(OpCodes.Ldloc, caughtLocal);
            _il.Emit(OpCodes.Throw);
            _il.MarkLabel(nothing0);
            return;
        }

        _il.BeginCatchBlock(_types.ExceptionType);
        var clrCaughtLocal = _il.DeclareLocal(_types.ExceptionType);
        _il.Emit(OpCodes.Stloc, clrCaughtLocal);
        // STACK TRACE: la catena va fotografata QUI (i frame delle procedure attraversate
        // dall'errore sono ancora contati) e poi riportata al frame della procedura corrente.
        EmitTraceSnapshotRestore();

        // Se l'eccezione è GIÀ una BasicException usala AS-IS (non rimappare il codice:
        // `ex.Number` deve restare quello originale); altrimenti avvolgila con
        // FromClrException (IndexOutOfRangeException/FileNotFoundException/... non passano
        // mai da un THROW BASIC).
        var notBasicLabel = _il.DefineLabel();
        var wrapDoneLabel = _il.DefineLabel();
        _il.Emit(OpCodes.Ldloc, clrCaughtLocal);
        _il.Emit(OpCodes.Isinst, _types.BasicExceptionType);
        _il.Emit(OpCodes.Brfalse, notBasicLabel);
        _il.Emit(OpCodes.Ldloc, clrCaughtLocal);
        _il.Emit(OpCodes.Castclass, _types.BasicExceptionType);
        _il.Emit(OpCodes.Stloc, caughtLocal);
        _il.Emit(OpCodes.Br, wrapDoneLabel);
        _il.MarkLabel(notBasicLabel);
        _il.Emit(OpCodes.Ldloc, clrCaughtLocal);
        _il.Emit(OpCodes.Ldc_I4, stmt.Position.FileId);
        _il.Emit(OpCodes.Ldc_I4, stmt.Position.Line);
        _il.Emit(OpCodes.Ldc_I4, stmt.Position.Column);
        _il.Emit(OpCodes.Newobj, _types.SourcePositionConstructor);
        _il.Emit(OpCodes.Call, _types.BasicExceptionFromClrExceptionMethod);
        _il.Emit(OpCodes.Stloc, caughtLocal);
        _il.MarkLabel(wrapDoneLabel);

        // ERR (pseudo-globale) va popolata anche quando l'errore arriva a un TRY/CATCH e non
        // a un handler ON ERROR: sulle altre gambe (C99Native/VM-C/PCode) ERR è scritta al
        // momento del raise, quindi `ERR.Number`/`ERR.StackTrace` sono leggibili anche dentro
        // un CATCH. Senza questo, sul backend IL `ERR.Number` dopo un CATCH era
        // NullReferenceException (divergenza pre-esistente, scoperta implementando
        // ERR.StackTrace).
        EmitCaptureErrorIntoGlobalErr(caughtLocal);

        // Corpi dei CATCH dentro la regione protetta: un GOTO/RETURN che ne esce deve usare
        // Leave (Br diretto attraverso il confine della protected region è IL invalido).
        var catchLabels = new HashSet<string>();
        var catchLines = new HashSet<int>();
        foreach (var clause in stmt.CatchClauses)
            foreach (var s in clause.Body)
            {
                if (s is LabelStmt ls) catchLabels.Add(ls.Label.Lexeme);
                catchLines.Add(s.Position.Line);
            }
        _activeTryScopes.Push((catchLabels, catchLines));
        try
        {
            foreach (var catchClause in stmt.CatchClauses)
            {
                var nextClauseLabel = _il.DefineLabel();

                if (catchClause.Variable is not null)
                {
                    var variableType = _program.Symbols.GetSymbol(catchClause.Variable.SymbolId).DataType;
                    if (variableType is ErrType)
                    {
                        EmitBuildErrInstance(caughtLocal, _currentLineLocal, stmt.Position.Line);
                        _il.Emit(OpCodes.Stloc, GetOrDeclareLocal(catchClause.Variable.SymbolId));
                    }
                    else if (variableType is ClassType classType)
                    {
                        // Stloc in un local dedicato invece di Dup+Brfalse: Dup+Brfalse
                        // lascia un valore residuo sullo stack di valutazione sul ramo
                        // "salta a nextClauseLabel" (Brfalse consuma SEMPRE una sola delle
                        // due copie, indipendentemente dal salto) — un vero stack-imbalance
                        // a un punto di merge (Br) raggiunto anche da un ramo WhenCondition
                        // pulito (0 residui) → InvalidProgramException al load. Stloc+Ldloc
                        // (+Ldloc) pulisce lo stack su ENTRAMBI i rami.
                        var classTypeClr = DataTypeMapper.Map(classType, _types, _classTypes);
                        var isMatchLocal = _il.DeclareLocal(classTypeClr);
                        _il.Emit(OpCodes.Ldloc, caughtLocal);
                        _il.Emit(OpCodes.Callvirt, _types.BasicExceptionUserExceptionInstanceGetter);
                        _il.Emit(OpCodes.Isinst, classTypeClr);
                        _il.Emit(OpCodes.Stloc, isMatchLocal);
                        _il.Emit(OpCodes.Ldloc, isMatchLocal);
                        _il.Emit(OpCodes.Brfalse, nextClauseLabel);
                        _il.Emit(OpCodes.Ldloc, isMatchLocal);
                        _il.Emit(OpCodes.Stloc, GetOrDeclareLocal(catchClause.Variable.SymbolId));
                    }
                    else
                    {
                        throw new NotSupportedException($"Backend IL: CATCH con variabile di tipo '{variableType.GetType().Name}' non ancora supportato (solo ERR o una CLASS utente).");
                    }
                }

                if (catchClause.WhenCondition is not null)
                {
                    EmitExpression(catchClause.WhenCondition);
                    _il.Emit(OpCodes.Brfalse, nextClauseLabel);
                }

                foreach (var s in catchClause.Body) EmitStatement(s);
                // Leave: uscita dalla protected region; il FINALLY (se presente) esegue qui.
                _il.Emit(OpCodes.Leave, endLabel);

                _il.MarkLabel(nextClauseLabel);
            }
        }
        finally
        {
            _activeTryScopes.Pop();
        }

        // Nessuna CatchClause ha gestito l'eccezione: ripropaga l'eccezione catturata.
        // Ldloc+Throw (non `rethrow`): il generatore IL dell'ottimizzatore ILOpt non
        // supporta `rethrow` dentro un catch con FINALLY (NullReferenceException in
        // ILOptim.CodeGen.Cil.ILGenerator → fallback non ottimizzato). Il costo è la
        // perdita dello stack trace originale solo in questo caso limite.
        _il.Emit(OpCodes.Ldloc, caughtLocal);
        _il.Emit(OpCodes.Throw);

        if (stmt.Finally is not null)
        {
            _il.BeginFinallyBlock();
            foreach (var s in stmt.Finally.Body) EmitStatement(s);
        }

        _il.EndExceptionBlock();
    }

    /// <summary>
    /// Costruisce (SENZA lanciarla) una BasicException — nucleo condiviso da THROW/ERROR.
    /// <paramref name="emitErrorCode"/> deve lasciare un int32 sullo stack (il valore
    /// ErrorCode); <paramref name="emitMessage"/>, se non null, deve lasciare una string
    /// (altrimenti viene passato null). Posizione: le 3 componenti di
    /// <paramref name="position"/> sono note a compile-time (dal Token dello statement),
    /// quindi vengono incorporate come costanti — mai calcolate a runtime.
    /// SourceLine/innerException: sempre null in questo backend (nessuna estrazione del
    /// testo sorgente originale né incapsulamento di un'eccezione CLR precedente in questo
    /// MVP).
    /// </summary>
    private void EmitNewBasicException(Action emitErrorCode, SourcePosition position, Action? emitMessage)
    {
        emitErrorCode();
        _il.Emit(OpCodes.Ldc_I4, position.FileId);
        _il.Emit(OpCodes.Ldc_I4, position.Line);
        _il.Emit(OpCodes.Ldc_I4, position.Column);
        _il.Emit(OpCodes.Newobj, _types.SourcePositionConstructor);
        if (emitMessage is not null) emitMessage(); else _il.Emit(OpCodes.Ldnull);
        _il.Emit(OpCodes.Ldnull);
        _il.Emit(OpCodes.Ldnull);
        _il.Emit(OpCodes.Newobj, _types.BasicExceptionConstructor);
    }

    /// <summary>
    /// Popola il simbolo globale ERR (StdLib.System.cs, ErrType) con un ErrInstance costruito
    /// dall'eccezione appena catturata — chiamato dal ramo ON ERROR GOTO/RESUME NEXT del catch
    /// per-riga, che a differenza di CATCH ex AS ERR non lega mai l'eccezione a una variabile
    /// propria. Senza questo, ERR.Number/ERR.Description letti dentro l'handler leggono il
    /// local mai inizializzato del simbolo ERR (null) → NullReferenceException. No-op se il
    /// simbolo globale ERR non è nello scope (non dovrebbe mai accadere: registrato da StdLib
    /// per ogni programma). Porting identico da GMBasic (vedi IL-OnError-Loop-Bug.md).
    /// </summary>
    private void EmitCaptureErrorIntoGlobalErr(LocalBuilder caughtExceptionLocal)
    {
        var errSymbolId = _program.Symbols.FindSymbolsByName("ERR").FirstOrDefault(s => s.DataType is ErrType)?.Id;
        if (errSymbolId is null) return;
        EmitStoreVariable(errSymbolId.Value, () => EmitBuildErrInstance(caughtExceptionLocal, _currentLineLocal, 0));
    }

    /// <summary>
    /// Costruisce un Basic.ErrInstance (a cosa si lega CATCH ex AS ERR) dai dettagli della
    /// BasicException catturata — LineNumber/SourceLineText/StackTrace non sono
    /// popolati con precisione in questo MVP (il testo sorgente originale della riga non è
    /// disponibile qui a compile-time in una forma comoda), solo Number/Description, gli
    /// unici due campi effettivamente usati negli esempi di questo dialetto
    /// (ExceptionsTryIfSelect.bas/ExceptionsCustom.bas: sempre e solo ex.Number/ex.Description).
    /// </summary>
    private void EmitBuildErrInstance(LocalBuilder caughtExceptionLocal, LocalBuilder? lineLocal, int fallbackLine)
    {
        _il.Emit(OpCodes.Ldloc, caughtExceptionLocal);
        _il.Emit(OpCodes.Callvirt, _types.BasicExceptionCodeGetter);
        _il.Emit(OpCodes.Ldloc, caughtExceptionLocal);
        _il.Emit(OpCodes.Callvirt, _types.ExceptionMessageGetter);
        // LineNumber: la riga portata dall'eccezione se nota (è la riga del punto che ha
        // fallito, ANCHE in una procedura chiamata: il chiamante non deve riportare il proprio
        // call-site), altrimenti la riga dello statement in esecuzione (local aggiornato da
        // EmitStatement), altrimenti la costante di fallback. Il tutto in IlRuntime.ErrLineOf.
        _il.Emit(OpCodes.Ldloc, caughtExceptionLocal);
        if (lineLocal is not null) _il.Emit(OpCodes.Ldloc, lineLocal);
        else _il.Emit(OpCodes.Ldc_I4, fallbackLine);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ErrLineOf), _types.BasicExceptionType, typeof(int)));
        // SourceLineText: testo della STESSA riga, dal blob registrato all'avvio
        // (IlRuntime.RegisterSourceText). Prima era sempre "": ora parità con C99Native/VM-C/PCode.
        _il.Emit(OpCodes.Ldloc, caughtExceptionLocal);
        if (lineLocal is not null) _il.Emit(OpCodes.Ldloc, lineLocal);
        else _il.Emit(OpCodes.Ldc_I4, fallbackLine);
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ErrLineOf), _types.BasicExceptionType, typeof(int)));
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ErrSourceLineText), typeof(int)));
        /* StackTrace: catena BASIC fotografata all'ingresso del CATCH (IlRuntime.TraceSnapshot),
         * parità con C99Native/VM-C/PCode. */
        _il.Emit(OpCodes.Call, RuntimeMethod(nameof(IlRuntime.ErrTrace)));
        _il.Emit(OpCodes.Newobj, _types.ErrInstanceConstructor);
    }

    /// <summary>
    /// THROW &lt;espressione&gt;: un'istanza CLASS utente si incapsula in
    /// BasicException.UserExceptionInstance (ErrorCode.UserDefined); un codice numerico
    /// diventa direttamente l'ErrorCode. Ogni altro tipo lancia esplicito — vedi il
    /// commento di sezione sopra per il perché di questo scope.
    /// </summary>
    private void EmitThrowStatement(ThrowStmt stmt)
    {
        var valueType = InferType(stmt.Value);
        var position = stmt.Token.Position;

        if (valueType is ClassType)
        {
            EmitNewBasicException(() => _il.Emit(OpCodes.Ldc_I4, (int)ErrorCode.UserDefined), position, null);
            var exLocal = _il.DeclareLocal(_types.BasicExceptionType);
            _il.Emit(OpCodes.Stloc, exLocal);
            _il.Emit(OpCodes.Ldloc, exLocal);
            EmitExpression(stmt.Value);
            _il.Emit(OpCodes.Callvirt, _types.BasicExceptionUserExceptionInstanceSetter);
            _il.Emit(OpCodes.Ldloc, exLocal);
            _il.Emit(OpCodes.Throw);
            return;
        }

        if (valueType is DoubleType or LongType)
        {
            EmitNewBasicException(() => EmitInt32Arg(stmt.Value), position, null);
            _il.Emit(OpCodes.Throw);
            return;
        }

        throw new NotSupportedException($"Backend IL: THROW di un valore di tipo '{valueType.GetType().Name}' non ancora supportato (solo un'istanza CLASS o un codice di errore numerico Double/Long).");
    }

    /// <summary>ERROR codice[, descrizione]: stesso nucleo di THROW con un codice numerico, con un messaggio opzionale.</summary>
    private void EmitErrorStatement(ErrorStmt stmt)
    {
        var position = stmt.Token.Position;
        Action? emitMessage = stmt.Description is not null ? () => EmitExpression(stmt.Description) : null;
        EmitNewBasicException(() => EmitInt32Arg(stmt.ErrorCode), position, emitMessage);
        // `throw` è valido anche dentro una regione protetta (a differenza di `ret`): prima si
        // faceva Leave verso un punto di throw FUORI dal try, con il risultato che un
        // `ERROR n` dentro un TRY **non era catturabile dal CATCH** di quello stesso TRY
        // (bug: `TRY : ERROR 11 : CATCH e AS ERR : …` terminava il programma su IL, mentre
        // PCode/VM-C/C99 lo catturavano — la divergenza impediva anche di verificare
        // ERR.Number/Description nel CATCH). Il throw diretto lascia al CLR la scelta del
        // catch: TRY/CATCH nativo, altrimenti il dispatch ON ERROR del chunk, altrimenti
        // errore fatale.
        _il.Emit(OpCodes.Throw);
    }

    /// <summary>
    /// FOR: valuta Start/End/Step UNA SOLA VOLTA (semantica BASIC standard — End/Step
    /// non vanno rivalutati ad ogni iterazione, anche se le espressioni originali
    /// referenziano variabili che cambiano durante il ciclo). End e Step finiscono
    /// in locali IL dedicati, associati alla variabile contatore per lexeme in
    /// _forLoopState, cosi' ForCheckAndJumpStmt/NextStmt (più avanti nello stream,
    /// senza SymbolId proprio — solo un Token grezzo) possono ritrovarli.
    /// </summary>
    private void EmitForStatement(ForStmt stmt)
    {
        var counterSymbolId = stmt.Variable.SymbolId;
        // Stepper GPM: FOR sequenziali sullo stesso lexeme (SpritesExamples: tre `FOR I`)
        // hanno SymbolId DIVERSI — ogni EnterLoopStmt registra un simbolo nuovo. Il
        // prologo (PreDeclareForTemps) e ForCheck/Next tengono SOLO il primo. Se Start
        // finisce nel locale del ForStmt corrente, il secondo FOR non azzera il
        // contatore che ForCheck legge (resta End+1) → il corpo non gira mai. In
        // SpritesExamples: 150 LOAD su SprID(0..149), poi SET POSITION saltato → un
        // solo blob a (0,0).
        if (_gpmStepperMode
            && !_parameters.ContainsKey(counterSymbolId)
            && _forLoopState.TryGetValue(stmt.Variable.NameCleaned.Lexeme, out var sharedCounter)
            && sharedCounter.SymbolId != counterSymbolId)
        {
            counterSymbolId = sharedCounter.SymbolId;
        }
        // Contatore FOR ATTIVO: push qui (dopo l'eventuale remap stepper), pop al suo
        // ExitLoopStmt. Guida il reindirizzamento per NOME di EmitLoadVariable: un nome che
        // coincide con un contatore FOR va caricato dal local del contatore SOLO se il FOR è
        // ancora aperto, non per tutta la procedura (bug LoopsBasics TEST 27).
        _activeForCounters.Push(counterSymbolId);
        // Contatore PARAMETRO di procedura (es. FOR i = ... con i parametro): nessun
        // LocalBuilder — percorso Ldarg/Starg (GetOrDeclareLocal lanciava esplicito).
        var counterIsParam = _parameters.ContainsKey(counterSymbolId);
        if (counterIsParam)
        {
            EmitStoreVariable(counterSymbolId, () =>
            {
                EmitExpression(stmt.Start);
                EmitCoerceToCounterType(counterSymbolId);
            });
        }
        else
        {
            var counterLocal = GetOrDeclareLocal(counterSymbolId);
            EmitExpression(stmt.Start);
            EmitCoerceToCounterType(counterSymbolId);
            _il.Emit(OpCodes.Stloc, counterLocal);
        }

        // Stepper mode (§15): end/step sono GIÀ pre-dichiarati dal prologo (PreDeclareForTemps)
        // e vivono nel frame — qui li valorizzo SOLO, senza ridichiararli (altrimenti il
        // ForCheckAndJumpStmt/NextStmt lancerebbe ResolveForLoopState su LocalBuilder diversi).
        if (_gpmStepperMode && _forLoopState.TryGetValue(stmt.Variable.NameCleaned.Lexeme, out var predeclared))
        {
            EmitExpression(stmt.End);
            _il.Emit(OpCodes.Conv_R8);
            _il.Emit(OpCodes.Stloc, predeclared.EndLocal);
            if (stmt.Step is not null) EmitExpression(stmt.Step);
            else _il.Emit(OpCodes.Ldc_R8, 1.0);
            _il.Emit(OpCodes.Conv_R8);
            _il.Emit(OpCodes.Stloc, predeclared.StepLocal);
            return;
        }

        var endLocal = _il.DeclareLocal(_types.Double);
        EmitExpression(stmt.End);
        _il.Emit(OpCodes.Conv_R8);
        _il.Emit(OpCodes.Stloc, endLocal);

        var stepLocal = _il.DeclareLocal(_types.Double);
        if (stmt.Step is not null) EmitExpression(stmt.Step);
        else _il.Emit(OpCodes.Ldc_R8, 1.0);
        _il.Emit(OpCodes.Conv_R8);
        _il.Emit(OpCodes.Stloc, stepLocal);

        _forLoopState[stmt.Variable.NameCleaned.Lexeme] = (stmt.Variable.SymbolId, endLocal, stepLocal);
    }

    /// <summary>
    /// Continua il ciclo se (Step >= 0 AND Counter &lt;= End) OR (Step &lt; 0 AND Counter >= End),
    /// altrimenti salta a ExitLabel — semantica FOR standard che supporta anche STEP negativo.
    /// </summary>
    private void EmitForCheckAndJumpStatement(ForCheckAndJumpStmt stmt)
    {
        var state = ResolveForLoopState(stmt.Variable);
        var counterSymbolId = state.SymbolId;
        var counterIsParam = _parameters.ContainsKey(counterSymbolId);

        var stepNegativeLabel = _il.DefineLabel();
        var checkDoneLabel = _il.DefineLabel();

        // Store exit label for EXIT FOR
        var exitLabel = ResolveNamedLabel(stmt.ExitLabel);
        _loopExitLabels[stmt.Variable.Lexeme] = exitLabel;
        _loopExitLabels[stmt.ExitLabel.Lexeme] = exitLabel;

        _il.Emit(OpCodes.Ldloc, state.StepLocal);
        _il.Emit(OpCodes.Ldc_R8, 0.0);
        _il.Emit(OpCodes.Clt);
        _il.Emit(OpCodes.Brtrue, stepNegativeLabel);

        // Step >= 0: esci se Counter > End.
        if (counterIsParam) EmitLoadCounterAsDouble(counterSymbolId);
        else EmitLoadCounterAsDouble(GetOrDeclareLocal(counterSymbolId));
        _il.Emit(OpCodes.Ldloc, state.EndLocal);
        _il.Emit(OpCodes.Cgt);
        EmitBranch(stmt.ExitLabel, OpCodes.Brtrue);
        _il.Emit(OpCodes.Br, checkDoneLabel);

        // Step < 0: esci se Counter < End.
        _il.MarkLabel(stepNegativeLabel);
        if (counterIsParam) EmitLoadCounterAsDouble(counterSymbolId);
        else EmitLoadCounterAsDouble(GetOrDeclareLocal(counterSymbolId));
        _il.Emit(OpCodes.Ldloc, state.EndLocal);
        _il.Emit(OpCodes.Clt);
        EmitBranch(stmt.ExitLabel, OpCodes.Brtrue);

        _il.MarkLabel(checkDoneLabel);
    }

    private void EmitNextStatement(NextStmt stmt)
    {
        var state = ResolveForLoopState(stmt.Variable);
        var counterSymbolId = state.SymbolId;
        var counterIsParam = _parameters.ContainsKey(counterSymbolId);

        if (counterIsParam)
        {
            EmitStoreVariable(counterSymbolId, () =>
            {
                // valore corrente → double → + step → coerce al tipo dichiarato (Starg).
                EmitLoadVariable(counterSymbolId);
                var ct = NormalizeInferredType(_program.Symbols.GetSymbol(counterSymbolId).DataType);
                var cClr = DataTypeMapper.Map(ct, _types, _classTypes);
                if (cClr == typeof(Int16) || cClr == typeof(Int32) || cClr == typeof(Int64) || cClr == typeof(float))
                    _il.Emit(OpCodes.Conv_R8);
                _il.Emit(OpCodes.Ldloc, state.StepLocal);
                _il.Emit(OpCodes.Add);
                EmitCoerceToCounterType(counterSymbolId);
            });
        }
        else
        {
            var counterLocal = GetOrDeclareLocal(counterSymbolId);
            EmitLoadCounterAsDouble(counterLocal);
            _il.Emit(OpCodes.Ldloc, state.StepLocal);
            _il.Emit(OpCodes.Add);
            EmitStoreDoubleToCounter(counterLocal);
        }
    }

    private void EmitLoadCounterAsDouble(int symbolId)
    {
        EmitLoadVariable(symbolId);
        var t = NormalizeInferredType(_program.Symbols.GetSymbol(symbolId).DataType);
        var clr = DataTypeMapper.Map(t, _types, _classTypes);
        if (clr == typeof(Int16) || clr == typeof(Int32) || clr == typeof(Int64) || clr == typeof(float))
            _il.Emit(OpCodes.Conv_R8);
    }

    private void EmitLoadCounterAsDouble(LocalBuilder counterLocal)
    {
        _il.Emit(OpCodes.Ldloc, counterLocal);
        var localType = counterLocal.LocalType;
        if (localType == typeof(Int16) || localType == typeof(short))
            _il.Emit(OpCodes.Conv_R8);
        else if (localType == typeof(Int32) || localType == typeof(int))
            _il.Emit(OpCodes.Conv_R8);
        else if (localType == typeof(Int64) || localType == typeof(long))
            _il.Emit(OpCodes.Conv_R8);
        else if (localType == typeof(float) || localType == typeof(Single))
            _il.Emit(OpCodes.Conv_R8);
    }

    private void EmitStoreDoubleToCounter(LocalBuilder counterLocal)
    {
        var localType = counterLocal.LocalType;
        if (localType == typeof(Int16) || localType == typeof(short))
            _il.Emit(OpCodes.Conv_I2);
        else if (localType == typeof(Int32) || localType == typeof(int))
            _il.Emit(OpCodes.Conv_I4);
        else if (localType == typeof(Int64) || localType == typeof(long))
            _il.Emit(OpCodes.Conv_I8);
        else if (localType == typeof(float) || localType == typeof(Single))
            _il.Emit(OpCodes.Conv_R4);
        _il.Emit(OpCodes.Stloc, counterLocal);
    }

    private void EmitCoerceToCounterType(int symbolId)
    {
        var type = NormalizeInferredType(_program.Symbols.GetSymbol(symbolId).DataType);
        var clrType = DataTypeMapper.Map(type, _types, _classTypes);
        if (clrType == typeof(Int16)) _il.Emit(OpCodes.Conv_I2);
        else if (clrType == typeof(Int32)) _il.Emit(OpCodes.Conv_I4);
        else if (clrType == typeof(Int64)) _il.Emit(OpCodes.Conv_I8);
        else if (clrType == typeof(float)) _il.Emit(OpCodes.Conv_R4);
        // Contatore double/non tipizzato: Conv_R8 SEMPRE. Su un valore già double e' un
        // no-op; su un intero (variabile LONG, elemento di array LONG, ...) converte i bit
        // — senza, l'Int64 restava grezzo in un local Double e FOR partiva da 0
        // (bug 2026-12-10: FOR i = L1 TO 3 con L1 AS LONG = 2 faceva 4 giri).
        else _il.Emit(OpCodes.Conv_R8);
    }

    private (int SymbolId, LocalBuilder EndLocal, LocalBuilder StepLocal) ResolveForLoopState(Token variable)
    {
        if (_forLoopState.TryGetValue(variable.Lexeme, out var state)) return state;
        throw new InvalidOperationException(
            $"Backend IL: nessun FOR attivo per la variabile '{variable.Lexeme}' (ForCheckAndJumpStmt/NextStmt senza ForStmt corrispondente).");
    }

    /// <summary>
    /// FOR EACH: copertura attuale SOLO un array locale/globale RANK 1 DIMensionato
    /// direttamente (una <see cref="VariableExpr"/> tracciata in <see cref="_arrays"/> —
    /// non un campo di classe/UDT, non un array multi-dimensionale, non un'espressione
    /// generica come un valore di ritorno di funzione) e UNA sola variabile di iterazione
    /// (l'elemento — il caso a due variabili, chiave/valore su una collezione
    /// dizionario-like, non è modellato in questo backend, che non ha alcuna nozione
    /// nativa di Dictionary come tipo CLR qui, a differenza del p-code Compiler che tratta
    /// ogni collezione come indicizzabile via LBOUND/UBOUND dinamici).
    ///
    /// Il contatore (un vero int32 CIL, mai il tipo scalare dell'elemento) parte dal LOWER
    /// BOUND dell'array — stessa semantica del p-code Compiler (Compiler.Others.cs,
    /// VisitForEachInitStatement, LBOUND non 0) — cosi' un array 1-based/N-based itera
    /// correttamente sui suoi indici reali, esattamente come EmitArrayAccess/
    /// EmitArrayElementAssignment già fanno per l'indicizzazione esplicita.
    /// </summary>
    private void EmitForEachInitStatement(ForEachInitStmt stmt)
    {
        // Matrice con N>=3 variabili (FOR EACH a, b, c IN m(3,3)): la riga viene destrutturata
        // in elementi (vedi EmitForEachAdvanceAndAssignStatement, ramo matrice). Non-matrice
        // con 3+ variabili resta non supportato.

        // Resolve the array: VariableExpr (DIM arr AS Type) or FunctionExpr with 0 args
        // (array reference like `Persone()` in FOR EACH)
        ArrayInfo? arrayInfo = null;
        var collExpr = stmt.CollectionExpr;
        if (collExpr is VariableExpr ve)
            _arrays.TryGetValue(ve.SymbolId, out arrayInfo);
        else if (collExpr is FunctionExpr { Args.Length: 0 } fe)
        {
            // `Numeri()` or `Persone()` — lookup by name
            foreach (var sym in _program.Symbols.FindSymbolsByName(fe.OriginalToken.Lexeme))
                if (_arrays.TryGetValue(sym.Id, out arrayInfo))
                    break;
        }

        // Fast path invariato: array CLR 1D reale, UNA sola variabile di iterazione (accesso
        // diretto Ldelem, niente normalizzazione dinamica — vedi EmitForEachAdvanceAndAssignStatement).
        if (arrayInfo != null && arrayInfo.Rank == 1 && stmt.Variables.Length == 1)
        {
            var iteratorSymbolId = ResolveForEachIteratorSymbolId(stmt.Variables[0], stmt.ScopeId);
            // UpdateSymbolType: il Linker registra la variabile di iterazione con InferredType
            // (→ Double), mai il vero tipo elemento dell'array — vedi il commento esteso su
            // _forEachListState. Un array STRING con la variabile ancora tipata Double produce
            // codegen (PRINT, conversioni, ecc.) errato più avanti nel corpo del loop
            // (InvalidProgramException a runtime, bug pre-esistente anche su questo fast path,
            // dimostrato con `FOR EACH s IN stringArray()`).
            _program.Symbols.UpdateSymbolType(iteratorSymbolId, arrayInfo.ElementDataType);
            var counterLocal = _il.DeclareLocal(_types.Int32);
            EmitArrayLower(arrayInfo, 0);
            _il.Emit(OpCodes.Stloc, counterLocal);
            _forEachState[stmt.Variables[0].Lexeme] = (arrayInfo, counterLocal, iteratorSymbolId);
            // Un nome di variabile riusato per un loop di forma DIVERSA più avanti nello stesso
            // scope (es. `FOR EACH n IN nums()` poi, più avanti, `FOR EACH n IN RANGE(1,5)`)
            // lascerebbe altrimenti una entry STALE nell'altro dizionario — EmitForEachAdvanceAndAssignStatement
            // controlla _forEachState PRIMA di _forEachListState, quindi la vecchia entry array
            // vincerebbe sempre per nome, con un exit-check basato su bound OBSOLETI (0
            // iterazioni, silenziosamente) invece del vero stato RANGE appena inizializzato —
            // bug scoperto con la sezione "9. RANGE(1,5)" di ForEachComprehensive.bas (la
            // variabile "n" era già stata usata per un FOR EACH su array in sezione 1a).
            _forEachListState.Remove(stmt.Variables[0].Lexeme);
            return;
        }

        // Percorso generico: LIST/DICT/JSON/STRING/RANGE/REVERSE, o un array a DUE variabili
        // (indice+valore, non coperto dal fast path sopra) — la collezione sorgente viene
        // normalizzata UNA volta (object dinamico → List<object?>/List<Tuple<...>>) tramite
        // IlRuntime.ForEachValues/ForEachEntries, poi iterata per indice come un array (vedi
        // _forEachListState).
        var isEntries = stmt.Variables.Length > 1;
        EmitForEachCollectionAsObject(collExpr, arrayInfo);
        _il.Emit(OpCodes.Call, isEntries ? IlForEachEntriesMethod : IlForEachValuesMethod);

        var listLocal = _il.DeclareLocal(isEntries
            ? typeof(List<Tuple<object?, object?>>)
            : typeof(List<object?>));
        _il.Emit(OpCodes.Stloc, listLocal);

        var ctrLocal = _il.DeclareLocal(_types.Int32);
        _il.Emit(OpCodes.Ldc_I4_0);
        _il.Emit(OpCodes.Stloc, ctrLocal);

        var iterSymId = ResolveForEachIteratorSymbolId(stmt.Variables[0], stmt.ScopeId);
        int? valueIterSymId = isEntries ? ResolveForEachIteratorSymbolId(stmt.Variables[1], stmt.ScopeId) : null;
        var (keyOrElemType, valueType) = InferForEachElementTypes(collExpr, arrayInfo, isEntries);
        // UpdateSymbolType, non solo un local dichiarato col tipo giusto: InferType(VariableExpr)
        // per ogni USO successivo della variabile (es. l'argomento di PRINT) legge SEMPRE
        // symbol.DataType per decidere quale conversione emettere — su un DICT OF STRING,DOUBLE,
        // `PRINT item` (item=chiave STRING) sceglieva la conversione Double→stringa e chiamava
        // StringHelpers.DoubleToInvariantString su un riferimento string reale: IL invalido,
        // mai un errore a compile-time (InvalidProgramException solo al lancio del programma
        // nativo compilato). UpdateSymbolType corregge la fonte una volta per tutte.
        _program.Symbols.UpdateSymbolType(iterSymId, keyOrElemType);
        if (isEntries) _program.Symbols.UpdateSymbolType(valueIterSymId!.Value, valueType!);
        // Matrice con 3+ variabili (destructuring della riga): ogni variabile è un ELEMENTO
        // (arrayInfo.ElementDataType), NON (indice, valore) come per isEntries generico —
        // UpdateSymbolType altrimenti le tipa Double e il ramo 3+ produce IL invalido
        // (unbox Int16 → stloc su local Double).
        if (arrayInfo is { Rank: > 1 } && stmt.Variables.Length >= 3)
            foreach (var feVar in stmt.Variables)
            {
                var feVarSym = ResolveForEachIteratorSymbolId(feVar, stmt.ScopeId);
                _program.Symbols.UpdateSymbolType(feVarSym, arrayInfo.ElementDataType);
            }
        // Matrice: la variabile che riceve la RIGA (array 1D) a runtime — la [0] con 1 variabile
        // (FOR EACH row IN m), la [1] con 2 variabili (FOR EACH i, row IN m) — va registrata in
        // _arrays (con un local che riceverà la riga a ogni iterazione) altrimenti `row(0)`
        // dentro il loop fallisce con "non DIMensionato". MAI per 3+ variabili (destructuring:
        // le variabili sono ELEMENTI, non array — registrarle in _arrays farebbe Stloc di un
        // Int16 su un local Int16[] → InvalidProgram).
        if (arrayInfo is { Rank: > 1 } && stmt.Variables.Length <= 2)
        {
            // Il symbol della variabile di iterazione (scope loop) può essere DIVERSO dal symbol
            // che il BODY usa (es. `DIM row(1)` + `FOR EACH i, row IN m`: il body row(0) usa il
            // symbol DIM con ArrayType, la registrazione userebbe il symbol loop InferredType →
            // "il simbolo 'row' non è un array" nel body). Preferisci un symbol con lo stesso
            // nome già tipato ArrayType (la DIM) se esiste — è quello che il body risolve.
            var rowVarSymId = isEntries ? (valueIterSymId ?? iterSymId) : iterSymId;
            var elemClrType = DataTypeMapper.Map(NormalizeInferredType(arrayInfo.ElementDataType), _types, _classTypes);
            var rowLocal = _il.DeclareLocal(elemClrType.MakeArrayType());
            _arrays[rowVarSymId] = new ArrayInfo(rowLocal, elemClrType.MakeArrayType(), arrayInfo.ElementDataType, 1, [0]);
            // 2 variabili su matrice: anche la riga (Item2) va assegnata al local array nel ramo
            // isEntries — registriamo il local per l'uso sotto (via _forEachListState.ElementClrType
            // non basta: il ramo isEntries standard assegna Item2 unboxato). Per ora il ramo
            // isEntries a 2 variabili resta con la semantica (indice, riga) — la riga come array
            // è coperta dal ramo !isEntries a 1 variabile e dal ramo 3+.
        }
        var keyOrElemClrType = DataTypeMapper.Map(NormalizeInferredType(keyOrElemType), _types, _classTypes);
        var valueClrType = isEntries ? DataTypeMapper.Map(NormalizeInferredType(valueType!), _types, _classTypes) : null;
        var feElemClr = arrayInfo is { Rank: > 1 } ? DataTypeMapper.Map(NormalizeInferredType(arrayInfo.ElementDataType), _types, _classTypes) : (Type?)null;
        _forEachListState[stmt.Variables[0].Lexeme] = (listLocal, ctrLocal, iterSymId, valueIterSymId, keyOrElemClrType, valueClrType, stmt.Variables.Length, feElemClr);
        // Simmetrico alla pulizia nel fast path array sopra — un nome riusato prima per il
        // percorso generico e poi per un vero array non deve lasciare una entry stale qui.
        // BUG REALE trovato 2026-09-07 ("dict-pairs FAIL" in ForEachJsonEdgeCases.bas, IL):
        // puliva SOLO stmt.Variables[0] (qui "k" in `FOR EACH k, v IN d`) — MAI
        // stmt.Variables[1] ("v"). Se un FOR EACH precedente nella stessa SUB aveva usato
        // "v" come UNICA variabile su un vero array (es. `FOR EACH v IN r`, fast path
        // _forEachState), quella entry stale restava — InferVariableType (TypeSystem.cs)
        // consulta _forEachState per NOME prima del symbol table, quindi ogni uso
        // successivo di "v" dentro il loop generico (qui `vs = vs + v`) veniva letto dal
        // meccanismo SBAGLIATO (array fast path invece di dict-value generico): risultato
        // un double spazzatura (bit denormalizzati, es. 6.6E-314) invece della somma reale.
        // Pulizia estesa a TUTTE le variabili del FOR EACH, non solo la prima.
        foreach (var v in stmt.Variables) _forEachState.Remove(v.Lexeme);
    }

    /// <summary>
    /// Spinge sullo stack la collezione sorgente di un FOR EACH generico come <c>object</c>,
    /// pronta per IlRuntime.ForEachValues/ForEachEntries — con due scorciatoie dedicate per
    /// RANGE/REVERSE (mai variabili tracciate, vanno riconosciute per forma sintattica
    /// dell'espressione, non per SymbolId):
    /// - RANGE(start,end[,step]) chiama direttamente IlRuntime.RangeBuiltin, senza passare da
    ///   un tipo CLR "RANGE" che non esiste.
    /// - REVERSE(x) con x non-stringa chiama IlRuntime.ReverseGeneric (REVERSE su STRING resta
    ///   il percorso dedicato esistente, EmitStringUnaryBuiltinCall, usato per l'uso normale
    ///   come espressione — qui serve solo per l'uso come collezione FOR EACH).
    /// </summary>
    private void EmitForEachCollectionAsObject(Expr collExpr, ArrayInfo? arrayInfo)
    {
        if (arrayInfo != null)
        {
            // Array reale (T[]) — reference type, nessun box necessario.
            _il.Emit(OpCodes.Ldloc, arrayInfo.Local);
            return;
        }
        if (collExpr is BuiltinFunctionCallExpr { Name.Kind: TokenKind.Range } rangeExpr)
        {
            // Il parametro "values" di RANGE (StdLib.Math.cs) è ParamArray: il Linker
            // impacchetta gli argomenti del call site in un unico ArrayLiteralExpr sintetico
            // (Linker.Rewrites.Expressions.cs) — rangeExpr.Args è quindi {ArrayLiteralExpr},
            // non {start, end, [step]} diretti (stesso bug già trovato e corretto lato p-code
            // VM, vedi PCodeProcessor.Builtins.cs case RANGE).
            // Robusto a wrapping ANNIDATO (osservato con RANGE dentro un FOR EACH annidato:
            // {ArrayLiteralExpr{ArrayLiteralExpr{...}}}), non solo a un singolo livello — stesso
            // principio del fix analogo lato p-code VM (unwrap in loop, non un solo if).
            var rangeArgs = rangeExpr.Args;
            while (rangeArgs is [ArrayLiteralExpr rangeArrLit]) rangeArgs = rangeArrLit.Elements;
            EmitDoubleArgument(rangeArgs[0]);
            EmitDoubleArgument(rangeArgs[1]);
            if (rangeArgs.Length >= 3) EmitDoubleArgument(rangeArgs[2]);
            else _il.Emit(OpCodes.Ldc_R8, 1.0);
            _il.Emit(OpCodes.Call, IlRangeBuiltinMethod);
            return;
        }
        if (collExpr is BuiltinFunctionCallExpr { Name.Kind: TokenKind.Reverse, Args.Length: 1 } reverseExpr &&
            InferType(reverseExpr.Args[0]) is not StringType)
        {
            EmitExpression(reverseExpr.Args[0]);
            var argClrType = DataTypeMapper.Map(NormalizeInferredType(InferType(reverseExpr.Args[0])), _types, _classTypes);
            if (argClrType.IsValueType) _il.Emit(OpCodes.Box, argClrType);
            _il.Emit(OpCodes.Call, IlReverseGenericMethod);
            return;
        }
        EmitExpression(collExpr);
        var clrType = DataTypeMapper.Map(NormalizeInferredType(InferType(collExpr)), _types, _classTypes);
        if (clrType.IsValueType) _il.Emit(OpCodes.Box, clrType);
    }

    /// <summary>
    /// Determina il tipo (elemento singolo, o chiave+valore per un ciclo a due variabili) di
    /// una collezione FOR EACH guardando la sua FORMA REALE — mai il DataType (sempre
    /// InferredType) che il Linker assegna alle variabili di iterazione stesse (vedi il
    /// commento su <see cref="_forEachListState"/>). RANGE/REVERSE non hanno un ArrayType/
    /// ListType proprio (sono BuiltinFunctionCallExpr) quindi vanno riconosciuti per forma
    /// sintattica, stessa logica di EmitForEachCollectionAsObject.
    /// </summary>
    private (DataType KeyOrElement, DataType? Value) InferForEachElementTypes(Expr collExpr, ArrayInfo? arrayInfo, bool isEntries)
    {
        if (arrayInfo != null)
        {
            var elemType = arrayInfo.ElementDataType;
            // Matrice (Rank>1) con UNA variabile: il valore di iterazione è la RIGA (array 1D) —
            // la variabile va tipata come ArrayType(elem), non come elemento singolo, altrimenti
            // `row(0)` dentro il loop fallisce con "il simbolo 'row' non è un array".
            if (arrayInfo.Rank > 1 && !isEntries)
                return (new ArrayType(elemType), null);
            // Matrice 2-var (FOR EACH i, row IN m): la VALUE (riga) è un array 1D — tipala come
            // ArrayType(elem), non elemType (altrimenti row(0) nel body fallisce con "il
            // simbolo 'row' non è un array": il body usa il symbol del loop tipato elemType).
            if (arrayInfo.Rank > 1 && isEntries)
                return (new DoubleType(), new ArrayType(elemType));
            return isEntries ? (new DoubleType(), elemType) : (elemType, null);
        }
        if (collExpr is BuiltinFunctionCallExpr { Name.Kind: TokenKind.Range })
            return isEntries ? (new DoubleType(), new DoubleType()) : (new DoubleType(), null);
        if (collExpr is BuiltinFunctionCallExpr { Name.Kind: TokenKind.Reverse, Args.Length: 1 } reverseExpr &&
            InferType(reverseExpr.Args[0]) is not StringType)
            return InferForEachElementTypes(reverseExpr.Args[0], null, isEntries);

        var collType = NormalizeInferredType(InferType(collExpr));
        return collType switch
        {
            ListType lt => isEntries ? (new DoubleType(), lt.ElementType) : (lt.ElementType, null),
            // FOR EACH a UNA variabile su DICT lega alla ENTRY intera (.Key/.Value via campo
            // dinamico), mai al solo valore — vedi il commento esteso in IlRuntime.ForEachValues.
            // JsonType è il "resta object" già usato per JSON: stessa infrastruttura di campo
            // dinamico (EmitFieldAccess/InferFieldAccessType via JsonFieldGet) riusata qui.
            DictType dt => isEntries ? (dt.KeyType, dt.ValueType) : (new Basic.JsonType(), null),
            HashSetType hs => isEntries ? (new DoubleType(), hs.ElementType) : (hs.ElementType, null),
            LinkedListType ll => isEntries ? (new DoubleType(), ll.ElementType) : (ll.ElementType, null),
            StringType => isEntries ? (new DoubleType(), new StringType()) : (new StringType(), null),
            // JSON (e qualunque altro tipo dinamico non riconosciuto): nessuna conversione,
            // resta object — vedi EmitUnboxObjectToType. JsonType è l'unico DataType già
            // mappato a System.Object in DataTypeMapper (AnyType non è mappato affatto).
            _ => isEntries ? (new Basic.JsonType(), new Basic.JsonType()) : (new Basic.JsonType(), null)
        };
    }

    /// <summary>
    /// Controllo di uscita (contatore oltre l'UPPER BOUND reale dell'array — LowerBound +
    /// Length - 1, mai un valore fisso) e assegnazione dell'elemento corrente alla
    /// variabile di iterazione, poi incremento del contatore — stesso schema logico di
    /// EmitForCheckAndJumpStatement + EmitNextStatement per FOR, ma qui in un unico Stmt
    /// (ForEachAdvanceAndAssignStmt combina entrambi i passi, a differenza di FOR che li
    /// tiene separati). L'assegnazione passa da <see cref="EmitStoreVariable(int, Action)"/>
    /// (non l'overload Expr) perché il valore viene da un Ldelem sull'array sorgente, non
    /// da un'espressione utente.
    /// </summary>
    private void EmitForEachAdvanceAndAssignStatement(ForEachAdvanceAndAssignStmt stmt)
    {
        if (_forEachState.TryGetValue(stmt.Variables[0].Lexeme, out var state))
        {
            // Bug corretto (2026-08-31, audit generator expressions): un Ldloc diretto su
            // state.Array.Local assume che l'array viva IN QUEL local — vero per un array
            // locale, MA FALSO per un array STATIC/GLOBALE (es. `DIM nums() = {...}` a
            // livello di modulo): quel local non viene MAI scritto per un array del
            // genere (l'autorità è il bag globale, LoadGlobal/StoreGlobal — vedi
            // ArrayInfo.LoadRef, già usato correttamente da EmitArrayRefFromInfo altrove,
            // es. EmitLoadVariable/EmitArrayElementAssignment) — restava quindi al suo
            // valore di default (0), letto poi come riferimento array via un cast non
            // verificabile a runtime (NullReferenceException: `FOR EACH n IN nums()` con
            // nums globale). EmitArrayRefFromInfo rispetta ArrayInfo.LoadRef quando
            // presente, altrimenti fa lo stesso Ldloc di prima — nessuna regressione per
            // gli array realmente locali.
            _il.Emit(OpCodes.Ldloc, state.CounterLocal);
            EmitArrayRefFromInfo(state.Array);
            _il.Emit(OpCodes.Ldlen);
            _il.Emit(OpCodes.Conv_I4);
            EmitArrayLower(state.Array, 0);
            _il.Emit(OpCodes.Ldc_I4_1);
            _il.Emit(OpCodes.Sub);
            _il.Emit(OpCodes.Add); // upperBound = LowerBound - 1 + Length
            _il.Emit(OpCodes.Cgt); // counter > upperBound?
            EmitBranch(stmt.ExitLabel, OpCodes.Brtrue);

            EmitStoreVariable(state.IteratorSymbolId, () =>
            {
                EmitArrayRefFromInfo(state.Array);
                _il.Emit(OpCodes.Ldloc, state.CounterLocal);
                if ((state.Array.LowerLocals is { Length: > 0 }) || state.Array.LowerBounds[0] != 0)
                {
                    EmitArrayLower(state.Array, 0);
                    _il.Emit(OpCodes.Sub);
                }
                EmitArrayElementLoad(state.Array.ElementDataType);
            });

            _il.Emit(OpCodes.Ldloc, state.CounterLocal);
            _il.Emit(OpCodes.Ldc_I4_1);
            _il.Emit(OpCodes.Add);
            _il.Emit(OpCodes.Stloc, state.CounterLocal);
            return;
        }

        if (_forEachListState.TryGetValue(stmt.Variables[0].Lexeme, out var listState))
        {
            var feVarCount = listState.VarCount;
            var isEntries = listState.ValueIteratorSymbolId.HasValue;

            // Exit check: counter < list.Count ? continua : esci (Clt+Brfalse, equivalente a un
            // Bge diretto che IL non offre come singolo opcode booleano).
            _il.Emit(OpCodes.Ldloc, listState.CounterLocal);
            _il.Emit(OpCodes.Ldloc, listState.ListLocal);
            _il.Emit(OpCodes.Callvirt, isEntries ? ForEachEntriesListCountGetter : ForEachValuesListCountGetter);
            _il.Emit(OpCodes.Clt);
            EmitBranch(stmt.ExitLabel, OpCodes.Brfalse);

            if (feVarCount >= 3)
            {
                // Matrice con 3+ variabili (FOR EACH a, b, c IN m(3,3)): la riga (array 1D) è
                // in Item2 del Tuple (ForEachEntries) — destrutturala in N elementi:
                // a = riga[0], b = riga[1], c = riga[2]. Le variabili sono state tipate come
                // ElementDataType (UpdateSymbolType nell'init) e NON sono in _arrays (la
                // registrazione riga è solo per 1-2 var) — EmitStoreVariable le tratta come
                // local normali. Ogni variabile: carica entryLocal→Item2 (riga)→GetValue(mi)
                // →unbox al tipo elemento.
                var entryLocal = _il.DeclareLocal(typeof(Tuple<object?, object?>));
                _il.Emit(OpCodes.Ldloc, listState.ListLocal);
                _il.Emit(OpCodes.Ldloc, listState.CounterLocal);
                _il.Emit(OpCodes.Callvirt, ForEachEntriesListItemGetter);
                _il.Emit(OpCodes.Stloc, entryLocal);
                var feElemClrType = listState.ElementClrType ?? listState.KeyOrElementClrType;
                for (var mi = 0; mi < feVarCount; mi++)
                {
                    var vSymId = ResolveForEachIteratorSymbolId(stmt.Variables[mi], stmt.ScopeId);
                    EmitStoreVariable(vSymId, () =>
                    {
                        _il.Emit(OpCodes.Ldloc, entryLocal);
                        _il.Emit(OpCodes.Callvirt, TupleItem2Getter);
                        _il.Emit(OpCodes.Ldc_I4, mi);
                        _il.Emit(OpCodes.Call, _types.IlRuntimeArrayElementAtMethod);
                        // Valore null (destructuring parziale, N>colonne): per un target
                        // value-type serve il default (0), non Unbox_Any su null (NRE).
                        if (feElemClrType != typeof(object))
                        {
                            if (feElemClrType.IsValueType)
                            {
                                var notNull = _il.DefineLabel();
                                var done = _il.DefineLabel();
                                _il.Emit(OpCodes.Dup);
                                _il.Emit(OpCodes.Brtrue_S, notNull);
                                _il.Emit(OpCodes.Pop);
                                EmitDefaultValue(_program.Symbols.GetSymbol(vSymId).DataType ?? new DoubleType());
                                _il.Emit(OpCodes.Br_S, done);
                                _il.MarkLabel(notNull);
                                _il.Emit(OpCodes.Unbox_Any, feElemClrType);
                                _il.MarkLabel(done);
                            }
                            else
                                _il.Emit(OpCodes.Castclass, feElemClrType);
                        }
                    });
                }
            }
            else if (!isEntries && _arrays.TryGetValue(listState.IteratorSymbolId, out var feRowInfo) && feRowInfo.Rank == 1 && feRowInfo.Local is { } feRowLocal)
            {
                // Matrice con UNA variabile (FOR EACH row IN m): assegna la RIGA (array 1D,
                // da List<object?> come object) al local array registrato in _arrays.
                // EmitStoreVariable per un symbol in _arrays fa `emitValue() + Stloc local`:
                // qui emitValue pusha la riga e la CASTCLASS al tipo CLR del local array
                // (mai un stloc manuale — sarebbe uno store doppio → IL invalido).
                EmitStoreVariable(listState.IteratorSymbolId, () =>
                {
                    _il.Emit(OpCodes.Ldloc, listState.ListLocal);
                    _il.Emit(OpCodes.Ldloc, listState.CounterLocal);
                    _il.Emit(OpCodes.Callvirt, ForEachValuesListItemGetter);
                    _il.Emit(OpCodes.Castclass, feRowLocal.LocalType);
                });
            }
            else if (!isEntries)
            {
                EmitStoreVariable(listState.IteratorSymbolId, () =>
                {
                    _il.Emit(OpCodes.Ldloc, listState.ListLocal);
                    _il.Emit(OpCodes.Ldloc, listState.CounterLocal);
                    _il.Emit(OpCodes.Callvirt, ForEachValuesListItemGetter);
                    // Castclass/Unbox al tipo REALE della variabile (es. word$ AS STRING su
                    // un Trie boxed: KeyOrElementClrType è object, ma il local è string —
                    // senza castclass, callvirt ToUpperInvariant su un object = IL invalido
                    // con ILOptim). Unbox_Any/castclass sono no-op innocui se coincidono.
                    var iterSymbolType = _program.Symbols.GetSymbol(listState.IteratorSymbolId).DataType;
                    var iterClr = DataTypeMapper.Map(NormalizeInferredType(iterSymbolType), _types, _classTypes);
                    EmitUnboxObjectToType(iterClr);
                });
            }
            else
            {
                // Tuple<object?,object?> è un REFERENCE TYPE: l'Item getter restituisce il
                // riferimento, .Item1/.Item2 si leggono con un Callvirt diretto sul local — stesso
                // identico pattern del ramo a una variabile sopra, nessun local/indirizzo
                // aggiuntivo necessario (a differenza di un value type come KeyValuePair, che
                // avrebbe richiesto Ldloca+Call su un temporaneo per ogni accesso a proprietà).
                var entryLocal = _il.DeclareLocal(typeof(Tuple<object?, object?>));
                _il.Emit(OpCodes.Ldloc, listState.ListLocal);
                _il.Emit(OpCodes.Ldloc, listState.CounterLocal);
                _il.Emit(OpCodes.Callvirt, ForEachEntriesListItemGetter);
                _il.Emit(OpCodes.Stloc, entryLocal);

                EmitStoreVariable(listState.IteratorSymbolId, () =>
                {
                    _il.Emit(OpCodes.Ldloc, entryLocal);
                    _il.Emit(OpCodes.Callvirt, TupleItem1Getter);
                    EmitUnboxObjectToType(listState.KeyOrElementClrType);
                });

                var valueSymbolId = listState.ValueIteratorSymbolId!.Value;
                EmitStoreVariable(valueSymbolId, () =>
                {
                    _il.Emit(OpCodes.Ldloc, entryLocal);
                    _il.Emit(OpCodes.Callvirt, TupleItem2Getter);
                    // Matrice a 2 variabili (FOR EACH i, row IN m): Item2 è la RIGA (array 1D) —
                    // assegnala al local array registrato in _arrays (castclass), non unboxarla.
                    if (_arrays.TryGetValue(valueSymbolId, out var feRow2) && feRow2.Rank == 1 && feRow2.Local is { } feRow2Local)
                        _il.Emit(OpCodes.Castclass, feRow2Local.LocalType);
                    else
                        EmitUnboxObjectToType(listState.ValueClrType!);
                });
            }

            _il.Emit(OpCodes.Ldloc, listState.CounterLocal);
            _il.Emit(OpCodes.Ldc_I4_1);
            _il.Emit(OpCodes.Add);
            _il.Emit(OpCodes.Stloc, listState.CounterLocal);
            return;
        }

        throw new InvalidOperationException(
            $"Backend IL: nessun FOR EACH attivo per la variabile '{stmt.Variables[0].Lexeme}' (ForEachAdvanceAndAssignStmt senza ForEachInitStmt corrispondente).");
    }

    /// <summary>
    /// Converte un <c>object</c> dinamico (già in cima allo stack, tipicamente da
    /// List&lt;object?&gt;/Tuple estratti da IlRuntime.ForEachValues/ForEachEntries) al tipo
    /// CLR concreto della variabile di destinazione — Unbox_Any per i value type (double,
    /// bool, UDT struct...), Castclass per i reference type diversi da object stesso (string,
    /// List&lt;T&gt;...), nessuna conversione se il target è già <c>object</c> (es. una
    /// variabile JSON). Stesso pattern già usato da EmitReceiveStatement per il valore
    /// dinamico di un canale (IslandRuntime.Receive restituisce anch'esso object?).
    /// </summary>
    private void EmitUnboxObjectToType(Type clrType)
    {
        if (clrType != typeof(object) && clrType.IsValueType)
            _il.Emit(OpCodes.Unbox_Any, clrType);
        else if (clrType != typeof(object))
            _il.Emit(OpCodes.Castclass, clrType);
    }

    /// <summary>
    /// Risolve il SymbolId di una variabile di iterazione FOR EACH: il nodo AST porta solo
    /// un Token grezzo (mai un SymbolId proprio, a differenza di un parametro/DIM — vedi
    /// Ast/Loops.cs) perché il Linker la registra per NOME nello scope del loop
    /// (Linker.Binding.cs, case ForEachInitStmt) invece di riscrivere il nodo. Cerca quindi
    /// tra tutti i simboli con quel nome quello il cui ScopeId coincide con quello del loop
    /// (stampato su ogni Stmt dal binder — vedi <c>scopedStmt</c> in Linker.Binding.cs).
    /// </summary>
    private int ResolveForEachIteratorSymbolId(Token variableToken, int scopeId)
    {
        var match = _program.Symbols.FindSymbolsByName(variableToken.Lexeme).FirstOrDefault(s => s.ScopeId == scopeId);
        // Il token può portare il suffisso ($, %, ...) ma il Linker registra il symbol col
        // nome SENZA suffisso (es. item$ → item): fallback sul nome pulito.
        if (match is null && variableToken.Lexeme.Length > 0 && "\u0024%&#!".Contains(variableToken.Lexeme[^1]))
        {
            var cleanName = variableToken.Lexeme[..^1];
            match = _program.Symbols.FindSymbolsByName(cleanName).FirstOrDefault(s => s.ScopeId == scopeId);
        }
        if (match is null)
            throw new NotSupportedException($"Backend IL: impossibile risolvere il simbolo della variabile di iterazione FOR EACH '{variableToken.Lexeme}' (scope {scopeId}).");
        return match.Id;
    }

    private void EmitConditionalJumpStatement(ConditionalJumpStmt stmt)
    {
        EmitConditionBool(stmt.Condition);
        EmitBranch(stmt.InitialTargetLabel, stmt.JumpWhenTrue ? OpCodes.Brtrue : OpCodes.Brfalse);
    }

}
