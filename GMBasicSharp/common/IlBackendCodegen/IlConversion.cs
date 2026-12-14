// FILE: Basic.IlBackend.IlConversion.cs

using System.Reflection;
using System.Reflection.Emit;

namespace Basic.IlBackend;

/// <summary>
/// Classifica la famiglia di una conversione di tipo generata dal backend IL.
/// Modellata su <c>ConversionKind</c> del MacroCompiler di XSharp (vedi nota
/// Obsidian <c>IlBackend-Patterns-from-XSharp.md</c>) — ma calata sui tipi di
/// questo backend, senza importare Roslyn né la semantica <c>__Usual</c>.
/// </summary>
public enum IlConversionKind
{
    /// <summary>Stesso tipo CLR: nessuna istruzione.</summary>
    Identity,

    /// <summary>Widening numerico senza perdita (byte→int, single→double): opcode <c>Conv.X</c>.</summary>
    NumericWiden,

    /// <summary>Narrowing/arrotondamento numerico via <c>System.Convert.ToXxx</c> (mai troncare).</summary>
    NumericConvert,

    /// <summary>Versione stringa locale-invariante (<see cref="StringHelpers"/> / <c>Convert.ToString</c>).</summary>
    ToString,

    /// <summary>Value type → reference type (<c>Box</c>).</summary>
    Box,

    /// <summary>Reference type → value type (<c>Unbox_Any</c>).</summary>
    UnboxNative,

    /// <summary>Cast tra reference type (<c>Castclass</c>).</summary>
    CastReference
}

/// <summary>
/// Centralizza la conversione/coerzione di tipo nel backend IL, così che i punti
/// dispersi di <c>Conv_I4/Conv_R8/Convert.ToXxx</c> e <c>EmitConvertToString</c> di
/// <see cref="IlProgramCompiler"/> abbiano un'unica implementazione (vedi
/// <c>IlProgramCompiler.EmitInt32Arg</c>, <c>EmitNumericConversionCall</c>,
/// <c>EmitConvertToString</c>).
///
/// Regole di progettazione:
/// - le conversioni numeriche **implicite** da floating verso Int32/Int16/Int64 troncano
///   verso zero con l'opcode <c>conv.*</c>, come i cast C di C99/VM-C e il P-Code; Byte e
///   SByte saturano e poi troncano (<c>Math.Clamp</c> + <c>conv.u1/i1</c>). Le conversioni
///   **esplicite** CLNG/CINT restano half-to-even: chiamano direttamente
///   <c>Convert.ToXxx</c> in <c>EmitNumericConversionCall</c>, non questi rami conv;
/// - **eccezione: l'ASSEGNAZIONE a una variabile intera** (<c>roundToInteger</c>) arrotonda
///   half-to-even con <c>Convert.ToXxx</c>, canone dell'emitter C99 (<c>gmb_round_bankers</c>)
///   e di <c>Convert.To*</c> allo store: `DIM i AS INTEGER : k = 3.5 : i = k` → 4. Il flag
///   non si propaga agli argomenti dei builtin, che restano troncanti;
/// - le **widening** usano solo opcode <c>Conv.X</c> (nessuna perdita);
/// - le stringhe passano da <see cref="StringHelpers"/> per la locale invariante;
/// - ogni caso non coperto lancia esplicito, mai fallback a <c>object</c>.
/// </summary>
public static class IlConversion
{
    /// <summary>Contesto dell ultima istruzione emessa (riga:colonna e tipo), per diagnosi.</summary>
    public static string CurrentStatement = "";
    /// <summary>True se il <see cref="DataType"/> è un numerico scalare del backend.</summary>
    public static bool IsNumeric(DataType t) =>
        t is DoubleType or SingleType or LongType or ULongType or QuadType or UQuadType
            or IntegerType or UIntegerType or ByteType or SByteType or CurrencyType or BitType;

    /// <summary>
    /// Emette la conversione da un valore di tipo BASIC <paramref name="from"/> (il cui
    /// CLR sullo stack è <paramref name="fromClr"/>) al tipo CLR <paramref name="toClr"/>.
    /// Nessuna istruzione quando i due tipi CLR coincidono. Non supporta la conversione
    /// di un valore <see cref="object"/> già boxe: usa <see cref="EmitConvertBoxed"/>.
    /// </summary>
    public static void EmitConvert(
        ILGenerator il, IlTypeContext types, DataType from, Type fromClr, Type toClr,
        bool roundToInteger = false)
    {
        if (fromClr == toClr) return; // Identity

        if (IsNumeric(from))
        {
            EmitNumeric(il, types, fromClr, toClr, roundToInteger);
            return;
        }
        if (from is StringType)
        {
            // Stringa → stringa CLR: nessuna istruzione. Stringa → NUMERICO (es.
            // argomento stringa a builtin con parametro double): IlRuntime.ToDouble
            // fa il parse invariant (prima: nessuna istruzione → string sullo stack
            // dove serve double = InvalidProgramException a runtime).
            if (toClr == typeof(double))
            {
                il.Emit(OpCodes.Call, types.IlRuntimeToDoubleMethod);
                return;
            }
            if (toClr == typeof(float) || toClr == typeof(int) || toClr == typeof(uint)
                || toClr == typeof(long) || toClr == typeof(ulong) || toClr == typeof(short)
                || toClr == typeof(ushort) || toClr == typeof(byte) || toClr == typeof(sbyte)
                // decimal (CURRENCY: CCUR("12.5")): senza questo caso non si emetteva NULLA e
                // restava una stringa sullo stack dove serve un decimal → InvalidProgramException
                // ("Common Language Runtime detected an invalid program").
                || toClr == typeof(decimal))
            {
                il.Emit(OpCodes.Call, types.IlRuntimeToDoubleMethod);
                EmitNumeric(il, types, typeof(double), toClr);
                return;
            }
            return;
        }

        // DateTime → double (OA date, es. DATEDIFF/assegnazioni date): Convert.ToDouble
        // lancia InvalidCast — serve ToOADate(). Un `call`/`callvirt` diretto al metodo
        // d'istanza DateTime.ToOADate su un VALUETYPE TEMPORANEO è illegale nel verifier
        // ("Callvirt on a value type method" / "expected address") → delega al runtime
        // helper IlRuntime.ToOADate(DateTime) (call statica, compilata dal C#).
        if (fromClr == typeof(DateTime) && toClr == typeof(double))
        {
            il.Emit(OpCodes.Call, types.IlRuntimeToOADateMethod);
            return;
        }
        // TimeSpan → double in GIORNI (canone: `d1 - d2` con 10 giorni di scarto → 10, come
        // PCode/VM-C/C99). Passa dal wrapper statico IlRuntime.TimeSpanToDays: `call
        // TimeSpan::get_TotalDays` su un valuetype temporaneo (unbox.any) non è chiamabile
        // direttamente (SIGSEGV nel JIT), e TotalSeconds dava 864000 per lo stesso caso.
        if (fromClr == typeof(System.TimeSpan) && toClr == typeof(double))
        {
            il.Emit(OpCodes.Call, types.IlRuntimeTimeSpanToDaysMethod);
            return;
        }
        // Entrambi value type (es. lo stesso UDT struct) ma fromClr != toClr per identity:
        // capita quando toClr arriva da TypeBuilder.GetMethod(closedType, openMethod) — il
        // ponte richiesto per risolvere metodi su una collezione generica chiusa il cui
        // argomento è un TypeBuilder ancora in costruzione (vedi ResolveNativeCollectionMethod)
        // — il Type restituito per il parametro bridged non è mai `==` al Type ottenuto
        // altrove via DataTypeMapper per lo STESSO UDT, pur rappresentando lo stesso value
        // type. Boxare qui (il ramo sotto, prima di questo controllo) sarebbe sbagliato: il
        // parametro SUL TIPO CHIUSO REALE (es. List<Person>.Add(Person)) vuole il value type
        // diretto sullo stack, non un riferimento boxed — bug scoperto con
        // `customers.Add(c1)` su una LIST OF Person (UDT), InvalidProgramException a runtime.
        // Il type checker BASIC (Linker) garantisce già la compatibilità dell'argomento prima
        // di arrivare qui: se sono entrambi value type non-numerici/stringa, sono già lo
        // stesso struct — nessuna conversione IL necessaria.
        if (fromClr.IsValueType && toClr.IsValueType) return;

        // Non numerico: boxing/unboxing/cast per value-vs-reference.
        // Da object (variabile con tipo RIDEFINITO, es. S/S$): il boxed può essere di un
        // tipo diverso dal target (SINGLE, STRING, ...) — Unbox_Any diretto lancerebbe.
        // IlRuntime.ToDouble(object) gestisce qualunque boxed/stringa numerica.
        /* ANY (object) → DateTime: il boxed è GIÀ un DateTime (`DIM x AS ANY : x = CTOD(...)`)
         * o un numero. Va gestito PRIMA del ramo generico object→valueType qui sotto, che fa
         * ToDouble(object) + EmitNumeric: su un box DateTime lancia "Invalid cast from
         * 'DateTime' to 'Double'" (probe d8: DTOS(x) con x ANY). */
        if (fromClr == typeof(object) && toClr == types.DateTime)
        {
            il.Emit(OpCodes.Call, types.IlRuntimeToDateTimeMethod);
            return;
        }
        if (fromClr == typeof(object) && toClr.IsValueType && toClr != typeof(object))
        {
            if (toClr == typeof(double))
            {
                il.Emit(OpCodes.Call, types.IlRuntimeToDoubleMethod);
                return;
            }
            // Altri numerici: ToDouble poi conversione
            il.Emit(OpCodes.Call, types.IlRuntimeToDoubleMethod);
            EmitNumeric(il, types, typeof(double), toClr);
            return;
        }
        if (!fromClr.IsValueType && toClr.IsValueType) { il.Emit(OpCodes.Unbox_Any, toClr); return; }
        if (fromClr.IsValueType) { il.Emit(OpCodes.Box, fromClr); return; }
        il.Emit(OpCodes.Castclass, toClr);
    }

    /// <summary>
    /// Emette la conversione tra due tipi numerici. **Widening** → opcode <c>Conv.X</c>;
    /// **floating → Int32/Int16/Int64** → <c>conv.i4/i2/i8</c>, che TRONCA verso zero come i
    /// cast C delle gambe native e come il P-Code; Byte/SByte saturano e poi troncano
    /// (<c>Math.Clamp</c> + <c>conv.u1/i1</c>). CLNG/CINT espliciti arrotondano half-to-even
    /// con una chiamata diretta a <c>Convert.ToXxx</c> (vedi <c>EmitNumericConversionCall</c>),
    /// non con questi rami.
    /// </summary>
    private static void EmitNumeric(ILGenerator il, IlTypeContext types, Type fromClr, Type toClr, bool roundToInteger = false)
    {
        // Identity (es. Int16→Int16 da una coerce ridondante su un literal già convertito):
        // nessuna istruzione. Prima Int16→Int16 cadeva in ToInt16Method(short) che NON ha un
        // case per short -> risolveva a Convert.ToInt16(double) con un Int16 nativo sullo stack
        // = stack type mismatch -> InvalidProgramException (ConstStructuralCanary/MATCH con
        // FUNCTION AS INTEGER).
        if (fromClr == toClr) return;
        // bool → numerico (es. il RETURN di un confronto `(n MOD 2) = 0` in una FUNCTION
        // AS INTEGER): il bool è un int32 0/1 — Convert.ToX(bool) non esiste e ToInt16(F8)
        // con un I4 sullo stack era IL invalido ("Expected F8, but got I4"). conv diretto.
        if (fromClr == typeof(bool))
        {
            if (toClr == typeof(bool)) return;
            /* bool → object (contenitori ANY: List<object>.Add(TRUE) / Dictionary<...,object>):
             * va BOXATO come bool (il runtime lo rende BIT -1/0, come lo scalare `x AS ANY`).
             * Senza, si finiva in ConvertOpcode(object) → "nessun opcode di conversione per
             * 'Object'". Il box è il bool CLR grezzo: NON si applica il Neg dei target
             * numerici (il formatter rende già -1). */
            if (toClr == typeof(object)) { il.Emit(OpCodes.Box, typeof(bool)); return; }
            // BASIC: il valore numerico di true è -1 (parità PCode/VM/C/C99). Un bool CLR è
            // un I4 0/1: `neg` → 0/-1 (il letterale resta 1 nel mondo CLR), poi conversione
            // al target. NON si usa `* -1`: la piega `x * 1 → x` di ILOptim inglobava il
            // `ldc.i4.m1` del consumatore e il `mul` si perdeva (`(a IS 5) * 2` = 2 su IL,
            // -2 sulle altre gambe; `PRINT` di un confronto dava "true").
            il.Emit(OpCodes.Neg);
            // decimal (CURRENCY: CCUR(TRUE)) non ha opcode Conv: ConvertOpcode lanciava
            // "nessun opcode di conversione per 'Decimal'" e CCUR(TRUE) non compilava.
            // Stessa via degli integrali (ramo toClr == Decimal): conv.r8 + Convert.ToDecimal(double).
            if (toClr == typeof(decimal))
            {
                il.Emit(OpCodes.Conv_R8);
                il.Emit(OpCodes.Call, types.ConvertToDecimalDouble);
                return;
            }
            il.Emit(ConvertOpcode(toClr));
            return;
        }
        if (Widens(fromClr, toClr))
        {
            il.Emit(ConvertOpcode(toClr));
            return;
        }

        if (toClr == types.Int32)
        {
            // Da integrale: conv.i4 unchecked (nessuna perdita se <= Int32, altrimenti
            // tronca i bit come il cast (int), semantica P-Code/Executor) — comportamento
            // pregresso di EmitInt32Arg. Da floating TRONCA con conv.i4, come il cast
            // (int)d di C99/VM-C e il P-Code: Convert.ToInt32(double) arrotondava
            // half-to-even (AFILL con start 1.9 partiva da 2 su IL contro 1 sulle gambe
            // C/PCode). Un Single viene prima allargato a double (conv.r8).
            if (IsIntegral(fromClr)) il.Emit(OpCodes.Conv_I4);
            else if (fromClr == typeof(decimal))
            {
                il.Emit(OpCodes.Call, types.ConvertToInt32Decimal);
            }
            else
            {
                if (fromClr == typeof(float)) il.Emit(OpCodes.Conv_R8);
                // ASSEGNAZIONE a un intero (roundToInteger): le altre 3 gambe arrotondano
                // half-to-even come CINT (3.5→4, 2.5→2), coerente con la piega dei letterali
                // fatta dal Linker. Gli argomenti dei builtin restano col troncamento (false).
                if (roundToInteger) il.Emit(OpCodes.Call, types.ConvertToInt32Double);
                else il.Emit(OpCodes.Conv_I4);
            }
            return;
        }
        if (toClr == types.Int64)
        {
            if (fromClr == typeof(decimal))
            {
                il.Emit(OpCodes.Call, types.ConvertToInt64Decimal);
                return;
            }
            if (roundToInteger)
            {
                // Vedi il ramo Int32: assegnazione a INTEGER/LONG/QUAD → half-to-even.
                if (fromClr == typeof(float)) il.Emit(OpCodes.Conv_R8);
                il.Emit(OpCodes.Call, types.ConvertToInt64Double);
                return;
            }
            // Floating → Int64: TRONCAMENTO verso zero, come C99/VM-C ((int64_t)d) e
            // PCode ((long)d). Convert.ToInt64(double) arrotondava half-to-even: un
            // argomento Int64 come SCENE OBJECT r,g,b con 200.9 diventava 201 (IL) contro
            // 200 (le altre gambe). Gli integrali arrivano già da Widens→conv.i8.
            if (fromClr == typeof(float)) il.Emit(OpCodes.Conv_R8);
            il.Emit(OpCodes.Conv_I8);
            return;
        }
        // Interi SENZA SEGNO (2026-11-06): il dialetto non li usava nelle conversioni, ma i
        // campi struct FFI con larghezza dichiarata UINTEGER/ULONG/UQUAD ne hanno bisogno.
        // Doppio → intero unsigned: conv.r8 poi conv.u8/u4/u2 (tronca verso zero).
        if (toClr == typeof(ulong))
        {
            if (fromClr == typeof(decimal)) il.Emit(OpCodes.Call, types.ConvertToDoubleDecimal);
            else if (fromClr != typeof(double)) il.Emit(OpCodes.Conv_R8);
            if (roundToInteger) il.Emit(OpCodes.Call, types.ConvertToUInt64Double);
            else il.Emit(OpCodes.Conv_U8);
            return;
        }
        if (toClr == typeof(uint))
        {
            if (fromClr == typeof(decimal)) il.Emit(OpCodes.Call, types.ConvertToDoubleDecimal);
            else if (fromClr != typeof(double)) il.Emit(OpCodes.Conv_R8);
            il.Emit(OpCodes.Conv_U4);
            return;
        }
        if (toClr == typeof(ushort))
        {
            if (fromClr == typeof(decimal)) il.Emit(OpCodes.Call, types.ConvertToDoubleDecimal);
            else if (fromClr != typeof(double)) il.Emit(OpCodes.Conv_R8);
            il.Emit(OpCodes.Conv_U2);
            return;
        }
        if (toClr == types.Int16)
        {
            // Da integrale: conv.i2 UNCHECKED (wraparound, semantica P-Code/Executor che
            // tronca) — Convert.ToInt16(long) checked lancia OverflowException per valori
            // fuori range (es. `ExTimer(slot) = TI()` con TI() int64 grande su un
            // int16[]). Da floating: conv.i2 TRONCA come il cast (short)d di PCode e il
            // cast C delle gambe native; Convert.ToInt16 arrotondava half-to-even
            // (DATESERIAL(2024, m, 1) con m=3.9 dava aprile su IL e marzo altrove).
            // Da decimal resta Convert (semantica decimale, non cast floating).
            if (IsIntegral(fromClr)) il.Emit(OpCodes.Conv_I2);
            else if (fromClr == typeof(decimal))
            {
                il.Emit(OpCodes.Call, types.ConvertToInt16Decimal);
            }
            else
            {
                if (fromClr == typeof(float)) il.Emit(OpCodes.Conv_R8);
                // Assegnazione a SHORT: half-to-even come gli altri interi (gli argomenti
                // dei builtin restano col troncamento, vedi sopra DATESERIAL).
                if (roundToInteger) il.Emit(OpCodes.Call, types.ConvertToInt16Double);
                else il.Emit(OpCodes.Conv_I2);
            }
            return;
        }
        // Byte/SByte NON passano da Convert (che lancerebbe fuori range): clamp + conv
        // unsigned/signed troncano la frazione verso zero, come gmb_cbyte e PCode. Restano
        // qui per documentare che l'allineamento "implicito tronca" vale già anche per loro.
        if (toClr == types.Byte)
        {
            // Clamp a [0,255] poi Conv_U1 — parità PCodeVM (Math.Clamp) e C99 (gmb_cbyte).
            // Conv_U1 puro MODULA (CByte(300)=44, CByte(-5)=251) e Convert.ToByte LANCIA
            // (OverflowException su 256). Il clamp satura: CByte(300)=255, CByte(-5)=0.
            // Conv_U1 dopo il clamp tronca la frazione verso zero (CByte(1.9)=1, come VM).
            if (fromClr != typeof(double))
                il.Emit(OpCodes.Conv_R8);
            il.Emit(OpCodes.Ldc_R8, 0.0);
            il.Emit(OpCodes.Ldc_R8, 255.0);
            il.Emit(OpCodes.Call, typeof(Math).GetMethod(nameof(Math.Clamp), [typeof(double), typeof(double), typeof(double)])!);
            il.Emit(OpCodes.Conv_U1);
            return;
        }
        if (toClr == types.SByte)
        {
            // Specchio del ramo Byte (2026-11-07): clamp a [-128,127] poi Conv_I1.
            // Prima ogni conversione Double→SBYTE lanciava "non supportata" — una
            // `DIM s(2) AS SBYTE : s(0) = -1` non compilava su IL (MiniTest FFI
            // array di SBYTE). Saturazione coerente con CByte.
            if (fromClr != typeof(double))
                il.Emit(OpCodes.Conv_R8);
            il.Emit(OpCodes.Ldc_R8, -128.0);
            il.Emit(OpCodes.Ldc_R8, 127.0);
            il.Emit(OpCodes.Call, typeof(Math).GetMethod(nameof(Math.Clamp), [typeof(double), typeof(double), typeof(double)])!);
            il.Emit(OpCodes.Conv_I1);
            return;
        }
        if (toClr == types.Double)
        {
            if (fromClr == typeof(decimal))
            {
                il.Emit(OpCodes.Call, types.ConvertToDoubleDecimal);
            }
            else if (fromClr == typeof(DateTime))
            {
                il.Emit(OpCodes.Call, types.IlRuntimeToOADateMethod);
            }
            else if (fromClr == typeof(ulong))
            {
                // UInt64 → double NON SEGNATO (C: (double)u): Conv_R8 reinterpreta i valori
                // sopra 2^63 come negativi (parità con VM/C e C99).
                il.Emit(OpCodes.Conv_R_Un);
            }
            else
            {
                il.Emit(ConvertOpcode(typeof(double)));
            }
            return;
        }
        if (toClr == types.Single)
        {
            if (fromClr == typeof(decimal))
            {
                // decimal → double → float
                il.Emit(OpCodes.Call, types.ConvertToDoubleDecimal);
                il.Emit(OpCodes.Conv_R4);
            }
            else
            {
                il.Emit(ConvertOpcode(typeof(float)));
            }
            return;
        }
        if (toClr == types.Decimal)
        {
            // Narrowing/arrotondamento verso decimal via Convert.ToDecimal
            if (fromClr == typeof(double))
            {
                il.Emit(OpCodes.Call, types.ConvertToDecimalDouble);
            }
            else if (fromClr == typeof(float))
            {
                // float → double → decimal
                il.Emit(OpCodes.Conv_R8);
                il.Emit(OpCodes.Call, types.ConvertToDecimalDouble);
            }
            else if (IsIntegral(fromClr))
            {
                // Integral → decimal via widening (conv.r8) + Convert.ToDecimal(double)
                il.Emit(OpCodes.Conv_R8);
                il.Emit(OpCodes.Call, types.ConvertToDecimalDouble);
            }
            return;
        }
        if (toClr == types.DateTime)
        {
            /* (object→DateTime gestito sopra, prima del ramo generico object→valueType.) */
            if (fromClr == typeof(double))
            {
                // Convert.ToDateTime(double) lancia InvalidCast su .NET Core → FromOADate.
                il.Emit(OpCodes.Call, types.IlRuntimeFromOADateMethod);
            }
            else if (fromClr == typeof(long))
            {
                // long ticks → DateTime via constructor
                var ctor = typeof(DateTime).GetConstructor([typeof(long)])!;
                il.Emit(OpCodes.Newobj, ctor);
            }
            return;
        }
        if (toClr == typeof(object))
        {
            // Numerico → object: box (es. lst.Add(10) con lst AS LIST → List<object>).
            il.Emit(OpCodes.Box, fromClr == typeof(decimal) ? typeof(decimal) : fromClr);
            return;
        }
        if (toClr == typeof(bool))
        {
            // Numerico → bool: conv a double poi IlRuntime.ToBool (0 = false, ≠0 = true).
            // Una call semplice (non una sequenza di Ceq) evita bug di ILOptim sui
            // confronti float (BinaryInst "Invalid operand types").
            if (fromClr == typeof(float)) il.Emit(OpCodes.Conv_R8);
            else if (fromClr == typeof(decimal)) il.Emit(OpCodes.Call, types.ConvertToDoubleDecimal);
            else if (fromClr != typeof(double)) il.Emit(ConvertOpcode(typeof(double)));
            il.Emit(OpCodes.Call, types.IlRuntimeToBoolMethod);
            return;
        }
        throw new NotSupportedException(
            $"Backend IL: conversione numerica da {fromClr.Name} a {toClr.Name} non supportata"
            + (string.IsNullOrEmpty(CurrentStatement) ? "" : $" @ {CurrentStatement}") + ".");
    }

    /// <summary>Vero se <c>from → to</c> è un widening numerico senza perdita (byte→int, float→double, ...).</summary>
    private static bool Widens(Type from, Type to)
    {
        if (to == typeof(double) && from == typeof(float)) return true;
        if (to == typeof(long) && IsIntegral(from)) return true;
        if (to == typeof(ulong) && (from == typeof(uint) || from == typeof(ushort) || from == typeof(byte))) return true;
        if (to == typeof(float) && IsSignedWidth(from)) return true;
        if (to == typeof(int) && (from == typeof(short) || from == typeof(byte) || from == typeof(sbyte))) return true;
        if (to == typeof(uint) && (from == typeof(ushort) || from == typeof(byte))) return true;
        return false;
    }

    private static bool IsIntegral(Type t) =>
        t == typeof(int) || t == typeof(long) || t == typeof(short) || t == typeof(byte) ||
        t == typeof(sbyte) || t == typeof(uint) || t == typeof(ushort) || t == typeof(ulong);

    private static bool IsSignedWidth(Type t) => t == typeof(sbyte) || t == typeof(byte);

    private static OpCode ConvertOpcode(Type t)
    {
        if (t == typeof(int)) return OpCodes.Conv_I4;
        if (t == typeof(long)) return OpCodes.Conv_I8;
        if (t == typeof(float)) return OpCodes.Conv_R4;
        if (t == typeof(double)) return OpCodes.Conv_R8;
        if (t == typeof(ulong)) return OpCodes.Conv_U8;
        if (t == typeof(uint)) return OpCodes.Conv_U4;
        if (t == typeof(short)) return OpCodes.Conv_I2;
        if (t == typeof(ushort)) return OpCodes.Conv_U2;
        if (t == typeof(byte)) return OpCodes.Conv_U1;
        if (t == typeof(sbyte)) return OpCodes.Conv_I1;
        throw new NotSupportedException($"Backend IL: nessun opcode di conversione per '{t.Name}'.");
    }

    /// <summary>Emette la conversione a <see cref="string"/> di un valore sullo stack — locale-invariant.</summary>
    public static void EmitToString(ILGenerator il, IlTypeContext types, DataType from)
    {
        if (from is StringType) return; // già stringa, nessuna conversione

        var method = from switch
        {
            DoubleType => StringHelpersDoubleToInvariantStringMethod,
            SingleType => StringHelpersSingleToInvariantStringMethod,
            LongType or QuadType => types.ConvertToStringInt64,
            UQuadType => types.ConvertToStringUInt64,
            // INTEGER = 64 bit in questo dialetto (vedi DataTypeMapper): la conversione a
            // stringa deve corrispondere al TIPO CLR del valore sullo stack, altrimenti
            // Convert.ToString(short) su un long è IL invalido.
            IntegerType => types.ConvertToStringInt64,
            UIntegerType => types.ConvertToStringUInt64,
            ByteType => types.ConvertToStringByte,
            SByteType => types.ConvertToStringSByte,
            BitType => types.ConvertToStringBoolean,
            ULongType => types.ConvertToStringUInt64,
            CurrencyType => StringHelpersDecimalToInvariantStringMethod,
            DateType or TimeType or DateTimeType => types.ConvertToStringDateTime,
            // JSON: tipo statico sempre object (DataTypeMapper, JsonType → System.Object — un
            // valore JSON è dinamico, forma nota solo a runtime), quindi la conversione non può
            // scegliersi qui a compile-time come per gli scalari — delega a IlRuntime, dispatch
            // sul tipo REALE del valore boxed.
            // JSON/ANY/tipi dinamici: tipo statico sempre object (DataTypeMapper → Object) —
            // la conversione delega a IlRuntime, dispatch sul tipo REALE del valore boxed.
            Basic.JsonType or AnyType or HttpRequestType or HttpResponseType or HttpOptionsType
                or HttpHeadersType or HttpConfigType or HttpPostedDataType or SqlResultSetType
                or WebSocketType or NullableType or UnresolvedQualifiedType or ArrayType or TypeParameter or NilType => IlRuntimeJsonValueToStringMethod,
            // Collezioni (LIST/DICT/HASHSET/QUEUE/STACK/...): PRINT diretto di una lista
            // lanciava "tipo 'ListType' non mappato" — rappresentazione "[a, b, c]"/"{k: v}".
            ListType or DictType or SortedDictType or HashSetType or QueueType or StackType
                or LinkedListType or StringBuilderType or ChannelType or WaitGroupType or RedBlackTreeType
                or TreeType or AVLTreeType or BinaryIndexedTreeType or TrieType or BPlusTreeType
                or GraphType or HashRingType or SparseSetType or BinaryHeapType or BagType
                or CacheType or TimelineType or RingBufferType or TupleType
                or MutexType or RwMutexType or OnceType or AtomicType or PoolType or CondType or ConcurrentMapType => IlRuntimeCollectionToStringMethod,
            _ => throw new NotSupportedIlDataTypeException(from)
        };
        il.Emit(OpCodes.Call, method);
    }

    private static readonly MethodInfo StringHelpersDoubleToInvariantStringMethod =
        typeof(StringHelpers).GetMethod(nameof(StringHelpers.DoubleToInvariantString), [typeof(double)])!;
    private static readonly MethodInfo StringHelpersSingleToInvariantStringMethod =
        typeof(StringHelpers).GetMethod(nameof(StringHelpers.SingleToInvariantString), [typeof(float)])!;
    private static readonly MethodInfo StringHelpersDecimalToInvariantStringMethod =
        typeof(StringHelpers).GetMethod(nameof(StringHelpers.DecimalToInvariantString), [typeof(decimal)])!;
    private static readonly MethodInfo IlRuntimeJsonValueToStringMethod =
        typeof(IlRuntime).GetMethod(nameof(IlRuntime.JsonValueToString))!;
    private static readonly MethodInfo IlRuntimeCollectionToStringMethod =
        typeof(IlRuntime).GetMethod(nameof(IlRuntime.CollectionToString))!;
}
