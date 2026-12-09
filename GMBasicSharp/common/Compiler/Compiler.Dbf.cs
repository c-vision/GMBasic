// FILE: Interpreter.Compiler.Compiler.Dbf.cs

// ReSharper disable UseUtf8StringLiteral



namespace Compiler;

/// <summary>
/// Contiene i metodi di visita per tutte le istruzioni che interagiscono
/// con il motore di database DBF.
/// </summary>
public sealed partial class Compiler
{
    // Nota: È necessario definire questo enum, preferibilmente in un file condiviso.
    public enum DbfScopeType
    {
        For,
        While,
        Next,
        All,
        Record,
        Rest
    }
    
    // --- Comandi di Gestione e Apertura ---

    /// <summary>
    /// Compila un'istruzione DBF USE.
    /// </summary>
    private void VisitDbfListStatement(DbfListStmt stmt)
    {
        // Campi (CSV di nomi nudi), destinazione (file o ""), flag stampa.
        var fields = stmt.Fields is null ? "" : string.Join(",", stmt.Fields.FieldExpressions.Select(DbfBareFieldName));
        EmitConstant(fields);
        EmitDbfPath(stmt.Destination);
        EmitConstant(stmt.ToPrint);
        // FOR/WHILE (anche `FN(rec) => ...`): testo + TIPO (1=For, salta; 2=While, si ferma).
        Expr? listCond = stmt.Scope switch
        {
            DbfForClause lf => lf.Condition,
            DbfWhileClause lw => lw.Condition,
            _ => null
        };
        int listKind = stmt.Scope is DbfWhileClause ? 2 : (stmt.Scope is DbfForClause ? 1 : 0);
        if (listCond is LambdaExpr lx && lx.ExpressionBody is not null) listCond = lx.ExpressionBody;
        EmitConstant((double)listKind);
        EmitConstant(listCond is null ? "" : ExprPlain.From(listCond));
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_LIST); EmitByte((byte)5);
    }

    private void VisitDbfCreateViewStatement(DbfCreateViewStmt stmt)
    {
        // Vista = snapshot del file DBF corrente, registrata per nome.
        EmitConstant(stmt.ViewNameToken.Lexeme);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_CREATE_VIEW); EmitByte((byte)1);
    }

    private void VisitDbfAggregateStatement(DbfAggregateStmt stmt)
    {
        // Chiave (nome campo nudo), file destinazione (senza virgolette), aggregazioni
        // "SUM(Amt) AS Totale,..." estratte dall'ArrayLiteralExpr di StringExpr.
        EmitConstant(DbfBareFieldName(stmt.KeyExpression));
        EmitDbfPath(stmt.FileName);
        var aggs = stmt.AggregationsExpr is ArrayLiteralExpr ar
            ? string.Join(",", ar.Elements.OfType<StringExpr>().Select(s => s.Value))
            : (stmt.AggregationsExpr is null ? "" : ExprPlain.From(stmt.AggregationsExpr));
        EmitConstant(aggs);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_AGGREGATE); EmitByte((byte)3);
    }

    private void VisitDbfReportStatement(DbfReportStmt stmt)
    {
        /* Con FOR/WHILE il REPORT deve filtrare i record: il suo output (tutti i campi per
         * record) coincide con LIST senza FIELDS, quindi si riusa quel comando con lo
         * scope (kind+testo). Senza scope resta gmb_db_dbf_report. */
        Expr? rcond = stmt.Scope switch
        {
            DbfForClause rf => rf.Condition,
            DbfWhileClause rw => rw.Condition,
            _ => null
        };
        if (rcond is not null)
        {
            int rkind = stmt.Scope is DbfWhileClause ? 2 : 1;
            if (rcond is LambdaExpr rlx && rlx.ExpressionBody is not null) rcond = rlx.ExpressionBody;
            EmitConstant("");
            EmitDbfPath(stmt.Destination);
            EmitConstant(stmt.ToPrint);
            EmitConstant((double)rkind);
            EmitConstant(ExprPlain.From(rcond));
            EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_LIST); EmitByte((byte)5);
            return;
        }
        // Form file, destinazione (file o ""), flag stampa (espressioni a runtime).
        EmitDbfPath(stmt.FormFile);
        EmitDbfPath(stmt.Destination);
        EmitConstant(stmt.ToPrint);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_REPORT); EmitByte((byte)3);
    }

    private void VisitDbfUseStatement(DbfUseStmt stmt)
    {
        VisitExpression(stmt.FileName); // Percorso del file (stringa)
        EmitConstant((double)(byte)stmt.Locking); // Locking mode (byte)
        EmitConstant(stmt.IsUnsafe); // IsUnsafe (boolean)
        
        // IndexPaths: push paths first, then count (so count is on top for handler to pop first)
        foreach (var indexPath in stmt.IndexPaths)
        {
            VisitExpression(indexPath);
        }
        EmitConstant((double)stmt.IndexPaths.Length);

        // Alias
        if (stmt.OriginalAliasToken is not null) EmitConstant(stmt.OriginalAliasToken.Lexeme);
        else EmitByte((byte)OpCode.OP_PUSH_NIL);
        
        if (stmt.TypeSymbolId > 0)
        {
            // Passa l'ID e la stringa (per la diagnostica)
            EmitConstant((double)stmt.TypeSymbolId);
            EmitConstant(stmt.OriginalTypeName!.Lexeme);
        }
        else
        {
            // Se non c'è AS TypeName, passa NIL per ID e NIL per nome.
            EmitByte((byte)OpCode.OP_PUSH_NIL);
            EmitByte((byte)OpCode.OP_PUSH_NIL);
        }

        // Nome campo + SymbolId per ogni campo dell'UDT: la VM/C ora riceve (nome, lunghezza,
        // isString, typeCode) — lo STESSO formato di DBF CREATE TABLE — così può CREARE il
        // file quando `USE ... AS Tipo` lo trova assente (semantica documentata, parità
        // IL/C99). Prima pushava (nome, symbolId): il marshaller VM li SCARTAVA (teneva solo
        // path/iarg) e il file mancante restava un open fallito silenzioso (g_last_dbf=0 →
        // DBF.SELECTED()=0, LASTREC=0, GET vuoto: tutta la gamba VM/C del sample Clipper
        // divergente). I symbolId non erano usati da nessun consumatore.
        var fieldCount = 0;
        if (stmt.TypeSymbolId > 0 && stmt.OriginalTypeName is not null)
            fieldCount = EmitUdtFieldMetadata(stmt.OriginalTypeName.Lexeme, includeSymbolId: true);
        EmitConstant((double)fieldCount);

        // 9 argomenti totali (FileName, Locking, IsUnsafe, IndexPaths (count + paths), Alias,
        // TypeSymbolId, OriginalTypeName, FieldCount + tuple Nome/Len/IsString/TypeCode)
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_USE); EmitByte((byte)((8 + stmt.IndexPaths.Length + fieldCount * 5)));
    }

    /// <summary>
    /// Compila un'istruzione DBF CREATE.
    /// </summary>
    private void VisitDbfCreateStatement(DbfCreateStmt stmt)
    {
        VisitExpression(stmt.FileName);
        EmitConstant(stmt.TypeNameToken.Lexeme);

        // Metadati campi dal TYPE (nome, lunghezza, isString, typeCode) — vedi
        // EmitUdtFieldMetadata (condiviso con DBF USE ... AS Tipo).
        var fieldCount = EmitUdtFieldMetadata(stmt.TypeNameToken.Lexeme);
        EmitConstant((double)fieldCount);

        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_CREATE_TABLE); EmitByte((byte)((2 + fieldCount * 4 + 1)));
    }

    /// <summary>
    /// Emette i metadati dei campi di un TYPE come tuple (nome, lunghezza, isString,
    /// typeCode) e ritorna il numero di campi. Formato CONDIVISO da `DBF CREATE TABLE` e
    /// `DBF USE ... AS Tipo`: la VM/C li usa sia per creare lo schema sia per CREARE il file
    /// quando `USE ... AS Tipo` lo trova assente (create-if-missing, parità IL/C99).
    /// Il typeCode è quello già decodificato lato VM (senza, ogni campo non-stringa diventava
    /// Numeric con decimals=0: CURRENCY 12.34 scritto come "12").
    /// </summary>
    private int EmitUdtFieldMetadata(string typeName, bool includeSymbolId = false)
    {
        if (_ctx == null) return 0;
        var udt = _ctx.GetAllUserDefinedTypes().FirstOrDefault(u =>
            u.Name.Lexeme.Equals(typeName, StringComparison.OrdinalIgnoreCase));
        if (udt == null) return 0;
        foreach (var f in udt.Fields)
        {
            EmitConstant(f.Name.Lexeme);
            // USE ... AS Tipo: la PCodeVM usa il symbolId per il wrapper __class__/FieldNames
            // che OP_LOAD_MEMBER richiede per rec.Campo (DBF GET <var>). CREATE non lo usa.
            if (includeSymbolId) EmitConstant((double)f.SymbolId);
            var len = (f.DataType as StringType)?.FixedLength ?? 0;
            var isString = f.DataType is StringType;
            EmitConstant((double)len);
            EmitConstant(isString);
            EmitConstant(TypeCodeOf(f.DataType));
        }
        return udt.Fields.Length;
    }

    private static string TypeCodeOf(object dataType) => dataType switch
    {
        LongType => "LONG",
        IntegerType => "INTEGER",
        DoubleType => "DOUBLE",
        CurrencyType => "CURRENCY",
        BitType => "BIT",
        ByteType => "BYTE",
        SByteType => "SBYTE",
        SingleType => "SINGLE",
        ULongType => "ULONG",
        UIntegerType => "UINTEGER",
        QuadType => "QUAD",
        UQuadType => "UQUAD",
        DateType => "DATE",
        TimeType => "TIME",
        DateTimeType => "DATETIME",
        TimeSpanType => "TIMESPAN",
        JsonType => "JSON",
        _ => "STRING"
    };

    /// <summary>
    /// Compila un'istruzione DBF SELECT (work area).
    /// L'argomento può essere un numero o una stringa (alias), quindi viene visitato come espressione.
    /// </summary>
    private void VisitDbfSelectWorkAreaStatement(DbfSelectWorkAreaStmt stmt)
    {
        VisitExpression(stmt.WorkArea);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SELECT); EmitByte((byte)1);
    }
    
    /// <summary>
    /// Compila un'istruzione DBF CLOSE DATABASES.
    /// </summary>
    private void VisitDbfCloseDatabasesStatement(DbfCloseStmt stmt)
    {
        // DBF CLOSE DATABASES (WorkAreas vuoto) = chiudi TUTTO; DBF CLOSE <alias>[, ...] = chiudi
        // SOLO l'area corrente (il parser risolve le aree; CLOSE_CURRENT chiude g_last_dbf).
        // Prima QUALSIASI DBF CLOSE emetteva CLOSE_DATABASES → `DBF CLOSE Temp` chiudeva anche
        // l'area principale e il comando successivo sull'area corrente falliva (VM-C/PCode).
        if (stmt.WorkAreas.IsEmpty)
        {
            // CLOSE DATABASES/ALL → tutte; CLOSE nudo → solo la corrente.
            EmitByte((byte)OpCode.OP_SYSCALL);
            EmitSysCall(stmt.All ? SysCall.DBF_CLOSE_DATABASES : SysCall.DBF_CLOSE_CURRENT);
            EmitByte((byte)0);
        }
        else
        {
            // DBF CLOSE <alias|area>[, ...]: chiude SOLO le aree indicate. Prima emetteva
            // sempre DBF_CLOSE_CURRENT → `DBF CLOSE B` dopo `DBF SELECT A` chiudeva A.
            // L'argomento è un alias (identificatore/stringa) o un numero d'area; la
            // syscall risolve l'uno o l'altro e ignora un'area non aperta.
            foreach (var wa in stmt.WorkAreas)
            {
                // Un identificatore nudo è il NOME dell'alias (non una variabile), come per
                // DBF SELECT/USE: `DBF CLOSE B` → stringa "B". Un numero resta l'area.
                if (wa is VariableExpr cv)
                    VisitExpression(new StringExpr(cv.NameCleaned.Lexeme, cv.NameCleaned));
                else
                    VisitExpression(wa);
                EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_CLOSE_AREA); EmitByte((byte)1);
            }
        }
    }

    // --- Comandi di Navigazione ---

    /// <summary>
    /// Compila un'istruzione DBF GO (TOP, BOTTOM, o numero di record).
    /// </summary>
    private void VisitDbfGoStatement(DbfGoStmt stmt)
    {
        // Visita l'espressione di destinazione. Questo spingerà sullo stack
        // il valore del numero di record, o il valore di una variabile che
        // contiene "TOP" o "BOTTOM".
        VisitExpression(stmt.Destination);
        
        // Emette la SysCall. L'Executor ora riceverà un valore (numerico o stringa)
        // dallo stack e dovrà interpretarlo per decidere se andare a TOP, BOTTOM
        // o a un numero di record specifico.
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GO); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SKIP.
    /// </summary>
    private void VisitDbfSkipStatement(DbfSkipStmt stmt)
    {
        if (stmt.RecordCount is not null) VisitExpression(stmt.RecordCount);
        else EmitByte((byte)OpCode.OP_PUSH_NIL); // Default SKIP 1
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SKIP); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SEEK.
    /// </summary>
    /// <summary>`FIND <key>`: alias di SEEK (stessa syscall/parametri).</summary>
    private void VisitDbfFindStatement(DbfFindStmt stmt)
    {
        VisitExpression(stmt.Value);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SEEK); EmitByte((byte)1);
    }

    private void VisitDbfSeekStatement(DbfSeekStmt stmt)
    {
        VisitExpression(stmt.Value);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SEEK); EmitByte((byte)1);
    }

    /// <summary>`DBF LOCATE FOR <cond>`: la condizione viaggia come TESTO ed e' valutata
    /// per-record dal motore (stessa meccanica del FOR di DELETE/REPLACE/COPY).</summary>
    private void VisitDbfLocateStatement(DbfLocateStmt stmt)
    {
        /* LOCATE [<scope>] FOR <cond> [WHILE <cond>]: cond, tipo scope (0=ALL 1=NEXT
         * 2=REST 3=RECORD), conteggio (NEXT/RECORD), testo WHILE. CONTINUE poi ignora
         * scope e WHILE (solo il FOR resta attivo), come in CA-Clipper. */
        var cond = stmt.Scope.Condition;
        if (cond is LambdaExpr lx && lx.ExpressionBody is not null) cond = lx.ExpressionBody;
        EmitConstant(ExprPlain.From(cond));
        int kind = stmt.Range switch
        {
            DbfNextClause => 1,
            DbfRestClause => 2,
            DbfRecordClause => 3,
            _ => 0
        };
        EmitConstant((double)kind);
        if (stmt.Range is DbfNextClause nc) VisitExpression(nc.Count);
        else if (stmt.Range is DbfRecordClause rc) VisitExpression(rc.RecordNumber);
        else EmitConstant(0.0);
        if (stmt.WhileCondition is { } w)
        {
            var wc = w.Condition;
            if (wc is LambdaExpr wlx && wlx.ExpressionBody is not null) wc = wlx.ExpressionBody;
            EmitConstant(ExprPlain.From(wc));
        }
        else EmitConstant("");
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_LOCATE); EmitByte((byte)4);
    }

    /// <summary>`DBF CONTINUE`: riprende la scansione dell'ultimo LOCATE.</summary>
    private void VisitDbfContinueStatement(DbfContinueStmt stmt)
    {
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_CONTINUE); EmitByte((byte)0);
    }

    // --- Comandi di Ricerca e Modifica ---

    /// <summary>
    /// Compila un'istruzione GET per file DBF.
    /// Gestisce sia `GET variabile` (che spinge un valore sullo stack per l'assegnazione)
    /// sia `GET` (che popola il buffer di record interno a runtime).
    /// </summary>
    private void VisitDbfGetRecordStatement(DbfGetRecordStmt stmt)
    {
        if (stmt.Destination != null)
        {
            /* Destinazione UDT TIPIZZATA (`DIM g AS Row : DBF GET g`): i campi sono membri
             * veri dell'istanza, non chiavi di un dict, quindi assegnare il dict alla variabile
             * lasciava l'oggetto a zero (campi vuoti su PCode, mentre IL copia i valori
             * nell'istanza). Qui si riempie l'istanza con DBF_FILL_UDT: src = dict del record,
             * dest = istanza corrente (con `__class__.FieldNames` per symbolId). */
            var dstIsUdt = stmt.Destination is VariableTarget
                && InferExpressionTypeFromTarget(stmt.Destination) is UserDefinedType;
            if (dstIsUdt)
            {
                EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GET_RECORD); EmitByte((byte)0);
                LoadVariable(stmt.Destination);
                EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_FILL_UDT); EmitByte((byte)2);
                return;
            }
            // --- Caso 1: GET <variabile> ---
            // Emette una syscall che legge il record e lo spinge sullo stack della VM.
            EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GET_RECORD); EmitByte((byte)0);
            // Emette il codice per assegnare il valore in cima allo stack alla variabile di destinazione.
            AssignVariable(stmt.Destination, isLet: false);
        }
        else
        {
            // --- Caso 2: GET (senza argomenti, stile Clipper) ---
            // Emette una syscall diversa che legge il record e lo memorizza
            // in un buffer interno del runtime, senza modificare lo stack della VM.
            //EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GET_BUFFER); EmitByte((byte)0);
        }
    }

    /// <summary>
    /// Compila un'istruzione DBF REPLACE.
    /// Ora che `REPLACE` usa `Assignment`, il Target viene compilato in modo da generare
    /// un riferimento (es. a un campo late-bound) che la VM userà per l'assegnazione.
    /// </summary>
    /// <summary>Una singola REPLACE sul record CORRENTE (coppie + count + scope Current).</summary>
    private void EmitDbfReplaceOne(DbfReplaceStmt stmt)
    {
        foreach (var assignment in stmt.Replacements)
        {
            // FieldTarget (campo risolto via CurrentUdtScopeId, es. `DBF USE ... AS Type`):
            // usare .ToString() emetteva la rappresentazione debug del record
            // ("_dbRecord#-2.Codice#3000") invece del nome campo — la VM (SysCall.DBF_REPLACE)
            // fa un match esatto per nome, quindi il REPLACE diventava un no-op silenzioso.
            if (assignment.Target is VariableTarget vt)
                EmitConstant(vt.NameCleaned.Lexeme);
            else if (assignment.Target is FieldTarget ft)
                EmitConstant(ft.OriginalToken.Lexeme);
            else if (assignment.Target is MacroTarget mt && mt.Expression is MacroExpr mExpr)
                // MacroTarget (&cCampo): il NOME campo è il valore a runtime dell'espressione
                // interna della macro (es. cCampo = "CampoA" → campo "CampoA"). NON passare da
                // OP_EVAL_MACRO (ricompilerebbe "CampoA" come codice → NIL): si valuta l'interno.
                VisitExpression(mExpr.Expression);
            else
                EmitConstant(assignment.Target?.ToString() ?? "");
            var _prevDbfValMode = _dbfReplaceValueMode;
            _dbfReplaceValueMode = true;
            try { VisitExpression(assignment.Value); }
            finally { _dbfReplaceValueMode = _prevDbfValMode; }
        }
        EmitConstant((double)stmt.Replacements.Length);

        /* Sempre scope CURRENT: questa e' la REPLACE di UN record. Lo scope del comando
         * (ALL/NEXT/REST/RECORD/FOR/WHILE) e' il loop emesso dal chiamante; ripassarlo qui
         * rifarebbe lo scope completo con il valore gia' calcolato (bug: REPLACE ALL con
         * `N + 1` scriveva lo stesso N su tutti). */
        var scopeArgCount = CompileScopeClause(null);

        // Argomenti totali per la syscall: scope + count + N coppie (nome, valore)
        var totalArgs = (byte)(scopeArgCount + 1 + (stmt.Replacements.Length * 2));
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_REPLACE); EmitByte((byte)(totalArgs));
    }

    /// <summary>
    /// `DBF REPLACE ... [scope]`: con uno scope il VALORE va rivalutato PER OGNI RECORD
    /// (`REPLACE ALL Saldo WITH Saldo + 1`), come in Clipper. Prima le espressioni erano
    /// valutate UNA volta (sul record corrente) e il valore scritto su tutti: con il cursore
    /// a fine file ogni record diventava 0. Con uno scope si emette quindi un loop esplicito
    /// che richiama la REPLACE a scope Current; NEXT usa un contatore in un globale sintetico.
    /// </summary>
    private void VisitDbfReplaceStatement(DbfReplaceStmt stmt)
    {
        if (stmt.Scope is null)
        {
            EmitDbfReplaceOne(stmt);
            return;
        }
        Expr? cond = stmt.Scope switch
        {
            DbfForClause f => f.Condition,
            DbfWhileClause w => w.Condition,
            _ => null
        };
        if (cond is LambdaExpr lx && lx.ExpressionBody is not null) cond = lx.ExpressionBody;
        var isWhile = stmt.Scope is DbfWhileClause;

        int counterGlobal = -1;
        switch (stmt.Scope)
        {
            case DbfAllClause:
            case DbfForClause:
            case DbfWhileClause:
                EmitConstant("TOP");
                EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GO); EmitByte((byte)1);
                EmitByte((byte)OpCode.OP_POP);
                break;
            case DbfRestClause:
                break;   /* dal record corrente */
            case DbfRecordClause rc:
                VisitExpression(rc.RecordNumber);
                EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GO); EmitByte((byte)1);
                EmitByte((byte)OpCode.OP_POP);
                break;
            case DbfNextClause nc:
            {
                VisitExpression(nc.Count);
                var nm = "__dbf_replace_n_" + stmt.Token.Position.Line + "_" + _chunk.Code.Count;
                /* Globale SINTETICO (contatore del NEXT): DefineGlobal lo registra in
                 * _globals/_globalInfos; TryResolveOrRegisterGlobal qui NON basta (risolve
                 * solo nomi già noti e lasciava indice -1 = Gbl[65535], loop senza limite). */
                counterGlobal = DefineGlobal(nm, new DoubleType());
                EmitByte((byte)OpCode.OP_STORE_GLOBAL); EmitShort((ushort)counterGlobal);
                break;
            }
        }

        var loopStart = _chunk.Code.Count;
        EmitByte((byte)OpCode.OP_CALL_BUILTIN); EmitShort((ushort)BuiltInFunction.EOFFUNC); EmitByte((byte)0);
        var jExit = EmitJump((byte)OpCode.OP_JUMP_IF_TRUE);
        var jExitCounter = -1;
        if (counterGlobal >= 0)
        {
            EmitByte((byte)OpCode.OP_LOAD_GLOBAL); EmitShort((ushort)counterGlobal);
            EmitConstant(0.0);
            EmitByte((byte)OpCode.OP_CMP_LTE);
            jExitCounter = EmitJump((byte)OpCode.OP_JUMP_IF_TRUE);
        }
        var jCondFalse = -1;
        if (cond is not null)
        {
            var prevScope = _dbfScopeCondMode;
            _dbfScopeCondMode = true;
            try { VisitExpression(cond); }
            finally { _dbfScopeCondMode = prevScope; }
            jCondFalse = EmitJump((byte)OpCode.OP_JUMP_IF_FALSE);
        }

        EmitDbfReplaceOne(stmt);

        if (stmt.Scope is not DbfRecordClause)
        {
            var stepLabel = _chunk.Code.Count;
            if (counterGlobal >= 0)
            {
                EmitByte((byte)OpCode.OP_LOAD_GLOBAL); EmitShort((ushort)counterGlobal);
                EmitConstant(1.0);
                EmitByte((byte)OpCode.OP_SUBTRACT);
                EmitByte((byte)OpCode.OP_STORE_GLOBAL); EmitShort((ushort)counterGlobal);
            }
            EmitConstant(1.0);
            EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SKIP); EmitByte((byte)1);
            EmitByte((byte)OpCode.OP_POP);
            if (jCondFalse >= 0 && !isWhile) PatchJump(jCondFalse, stepLabel);
            EmitLoop(loopStart);
        }
        PatchJump(jExit);
        if (jExitCounter >= 0) PatchJump(jExitCounter);
        if (jCondFalse >= 0 && isWhile) PatchJump(jCondFalse);
    }

    /// <summary>
    /// Compila un'istruzione DBF APPEND BLANK.
    /// </summary>
    private void VisitDbfAppendBlankStatement(DbfAppendBlankStmt stmt)
    {
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_APPEND_BLANK); EmitByte((byte)0);
    }

    /// <summary>
    /// Compila un'istruzione DBF APPEND RECORD.
    /// </summary>
    private void VisitDbfAppendRecordStatement(DbfAppendRecordStmt stmt)
    {
        VisitExpression(stmt.Source);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_APPEND_RECORD); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF APPEND FROM.
    /// </summary>
    private void VisitDbfAppendFromStatement(DbfAppendFromStmt stmt)
    {
        VisitExpression(stmt.FileName); // Nome del file sorgente
        EmitConstant(stmt.Scope is not null); // Flag hasScope

        /* FOR/WHILE (anche `FN(rec) => ...`): testo della condizione + TIPO
         * (1=For, salta; 2=While, si ferma al primo record che non soddisfa). */
        Expr? appCond = stmt.Scope switch
        {
            DbfForClause af => af.Condition,
            DbfWhileClause aw => aw.Condition,
            _ => null
        };
        int appKind = stmt.Scope is DbfWhileClause ? 2 : (stmt.Scope is DbfForClause ? 1 : 0);
        if (appCond is LambdaExpr appLx && appLx.ExpressionBody is not null) appCond = appLx.ExpressionBody;
        if (appCond is not null) EmitConstant(ExprPlain.From(appCond));
        else EmitByte((byte)OpCode.OP_PUSH_NIL);
        EmitConstant((double)appKind);

        /* FIELDS: lista di NOMI da copiare (testo, eval per nome nel motore C). */
        if (stmt.Fields is { FieldExpressions.Length: > 0 } afFields)
            EmitConstant(string.Join(",", afFields.FieldExpressions.Select(f => ExprPlain.From(f))));
        else
            EmitByte((byte)OpCode.OP_PUSH_NIL);
        /* Formato della sorgente: 0=DBF, 1=SDF, 2=DELIMITED (delimitatore + quoting). */
        EmitConstant((double)(int)stmt.Format);
        EmitConstant((double)stmt.Delimiter);
        EmitConstant(stmt.Quoted);
        EmitDbfRangeArgs(stmt.Range);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_APPEND_FROM); EmitByte((byte)10); // + rangeKind, rangeCount
    }

    /// <summary>
    /// Compila un'istruzione DBF DELETE.
    /// </summary>
    private void VisitDbfDeleteStatement(DbfDeleteStmt stmt)
    {
        /* Scope SEMPRE come argomenti (non loop esplicito nel bytecode): il loop esplicito
         * valutava la condizione con il lettore-campi del bytecode (PCode/VM-C) e perdeva
         * WHILE/NEXT/REST; ora ogni gamba gestisce lo scope nel proprio handler. */
        var scopeArgCount = CompileScopeClause(stmt.Scope);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_DELETE); EmitByte((byte)(scopeArgCount));
    }

    private bool EmitDbfScopedLoop(DbfScopeClause? scope, SysCall op)
    {
        Expr? cond = null;
        var isWhile = false;
        if (scope is DbfForClause f) cond = f.Condition;
        else if (scope is DbfWhileClause w) { cond = w.Condition; isWhile = true; }
        if (cond is null) return false;
        // FOR FN(rec) => <espressione>: il parametro è solo un marker, il corpo usa i
        // campi nudi dell'area corrente → si compila direttamente l'espressione.
        if (cond is LambdaExpr lx)
        {
            if (lx.ExpressionBody is null) return false;
            cond = lx.ExpressionBody;
        }

        if (!isWhile)
        {
            EmitConstant("TOP");
            EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_GO); EmitByte((byte)1);
            EmitByte((byte)OpCode.OP_POP);
        }
        var loopStart = _chunk.Code.Count;
        EmitByte((byte)OpCode.OP_CALL_BUILTIN); EmitShort((ushort)BuiltInFunction.EOFFUNC); EmitByte((byte)0);
        var jExit = EmitJump((byte)OpCode.OP_JUMP_IF_TRUE);
        {
            // In una clausola FOR/WHILE di un comando DBF ogni nome nudo è un CAMPO
            // dell'area corrente: il Linker non riscrive il nodo bare-field qui
            // (ID resta VariableExpr#-1) → lo si emette name-based come i campi nudi.
            var prevScope = _dbfScopeCondMode;
            _dbfScopeCondMode = true;
            try { VisitExpression(cond); }
            finally { _dbfScopeCondMode = prevScope; }
        }
        var jCondFalse = EmitJump((byte)OpCode.OP_JUMP_IF_FALSE);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(op); EmitByte((byte)0);
        EmitByte((byte)OpCode.OP_POP);
        if (!isWhile) PatchJump(jCondFalse);
        EmitConstant(1.0);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SKIP); EmitByte((byte)1);
        EmitByte((byte)OpCode.OP_POP);
        EmitLoop(loopStart);
        PatchJump(jExit);
        if (isWhile) PatchJump(jCondFalse);
        return true;
    }

    /// <summary>
    /// Compila un'istruzione DBF RECALL.
    /// </summary>
    private void VisitDbfRecallStatement(DbfRecallStmt stmt)
    {
        var scopeArgCount = CompileScopeClause(stmt.Scope);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_RECALL); EmitByte((byte)(scopeArgCount));
    }

    /// <summary>
    /// Compila un'istruzione DBF PACK.
    /// </summary>
    private void VisitDbfPackStatement(DbfPackStmt stmt)
    {
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_PACK); EmitByte((byte)0);
    }

    /// <summary>
    /// Compila un'istruzione DBF ZAP.
    /// </summary>
    private void VisitDbfZapStatement(DbfZapStmt stmt)
    {
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_ZAP); EmitByte((byte)0);
    }

    /// <summary>
    /// Compila un'istruzione DBF REINDEX.
    /// </summary>
    private void VisitDbfReindexStatement(DbfReindexStmt stmt)
    {
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_REINDEX); EmitByte((byte)0);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET ORDER.
    /// L'argomento può essere un nome di indice (stringa) o un numero.
    /// </summary>
    private void VisitDbfSetOrderStatement(DbfSetOrderStmt stmt)
    {
        VisitExpression(stmt.Value);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_ORDER); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET RELATION.
    /// </summary>
    /// <summary>`SET RELATION OFF INTO <figlio>`: rimuove la sola relazione indicata.</summary>
    private void VisitDbfClearRelationStatement(DbfClearRelationStmt stmt)
    {
        EmitConstant(stmt.ChildAlias.Lexeme);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_CLEAR_RELATION); EmitByte((byte)1);
    }

    private void VisitDbfSetRelationStatement(DbfSetRelationStmt stmt)
    {
        if (stmt.KeyExpression is not null)
        {
            var keyName = ExprPlain.RelationKeyName(stmt.KeyExpression);
            if (keyName != null) EmitConstant(keyName);
            // Espressione composta: si passa il TESTO (ri-parsabile, senza i marcatori di
            // simbolo `#-N` che il valutatore P-Code/C non riconosce), non il VALORE: il
            // runtime la rivaluta a ogni navigazione del padre (KeyExpressionPCodeHook).
            else EmitConstant(System.Text.RegularExpressions.Regex.Replace(
                ExprPlain.From(stmt.KeyExpression), @"#-?\d+", ""));
        }
        else EmitByte((byte)OpCode.OP_PUSH_NIL);
        
        // L'alias del figlio è un letterale, non una variabile.
        if (stmt.ChildAlias is not null) EmitConstant(stmt.ChildAlias.Lexeme);
        else EmitByte((byte)OpCode.OP_PUSH_NIL);
        
        /* ADDITIVE: 0 (default Clipper) sostituisce le relazioni uscenti dal padre. */
        EmitConstant(stmt.Additive);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_RELATION); EmitByte((byte)3);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET DELETED ON/OFF.
    /// </summary>
    private void VisitDbfSetDeletedStatement(DbfSetDeletedStmt stmt)
    {
        EmitConstant(stmt.State.Kind == TokenKind.On);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_DELETED); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila `DBF SET NEAR|SOFTSEEK ON|OFF`: flag del motore (1 argomento numerico).
    /// </summary>
    private void VisitDbfSetNearStatement(DbfSetNearStmt stmt)
    {
        EmitConstant(stmt.State.Kind == TokenKind.On);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_NEAR); EmitByte((byte)1);
    }

    /// <summary>`SET INDEX TO <lista>`: ogni path e' un argomento; il primo chiude gli indici
    /// esistenti (closeFirst), gli altri si aggiungono. Senza lista chiude tutto.</summary>
    private void VisitDbfSetIndexStatement(DbfSetIndexStmt stmt)
    {
        if (stmt.IndexPaths.Length == 0)
        {
            EmitConstant("");
            EmitConstant(true);
            EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_INDEX); EmitByte((byte)2);
            return;
        }
        for (var i = 0; i < stmt.IndexPaths.Length; i++)
        {
            VisitExpression(stmt.IndexPaths[i]);
            EmitConstant(i == 0);
            EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_INDEX); EmitByte((byte)2);
        }
    }

    /// <summary>SET UNIQUE ON|OFF: flag dell'area consumato dal prossimo INDEX ON (indice UNIQUE).</summary>
    private void VisitDbfSetUniqueStatement(DbfSetUniqueStmt stmt)
    {
        EmitConstant(stmt.State.Kind == TokenKind.On);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_UNIQUE); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET EXACT ON/OFF.
    /// </summary>
    private void VisitDbfSetExactStatement(DbfSetExactStmt stmt)
    {
        EmitConstant(stmt.State.Kind == TokenKind.On);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_EXACT); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET FILTER.
    /// </summary>
    private void VisitDbfSetFilterStatement(DbfSetFilterStmt stmt)
    {
        EmitConstant(stmt.Condition is not null); // Flag hasCondition
        if (stmt.Condition is MacroExpr macroFilter)
        {
            // Espansione macro UNA volta a setup (parità Clipper/ISAM): il VALORE
            // dell'interno è il testo del filtro (es. &cCond con cCond="A > 1").
            // MAI OP_EVAL_MACRO qui (eseguirebbe il testo come codice invece di
            // installarlo — dava sempre 0 record).
            VisitExpression(macroFilter.Expression);
        }
        else if (stmt.Condition is not null)
        {
            // Condizione serializzata a STRINGA (ExprPlain.From): valutata per-record da
            // RuntimeExpressionEvaluator contro il dict del record (come filtro ISAM stringa e
            // backend IL). Un code-block non funziona — i nomi campo nudi vengono compilati
            // come variabili globali, non come letture dal record corrente.
            EmitConstant(ExprPlain.From(stmt.Condition));
        }
        else
        {
            EmitByte((byte)OpCode.OP_PUSH_NIL); // NIL se nessun filtro
        }
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_FILTER); EmitByte((byte)2); // 2 argomenti
    }

    /// <summary>
    /// Compila un'istruzione DBF INDEX ON.
    /// </summary>
    private void VisitDbfIndexOnStatement(DbfIndexOnStmt stmt)
    {
        // KeyExpression as code block
        var keyExprCodeRef = CompileExpressionToCodeBlock(stmt.KeyExpression);
        EmitBytes((byte)OpCode.OP_PUSH_CODE_REF);
        EmitShort(keyExprCodeRef);
        
        // Key expression as string (for SYSCALL handler to create index)
        EmitConstant(stmt.KeyExpression.ToString());
        
        // FileName (indice)
        VisitExpression(stmt.FileName);

        // TAG (indice compound): 4° argomento, NIL se assente. Il handler P-Code (e quello
        // VM/C) lo legge come ultimo push; i chunk a 3 argomenti restano validi.
        if (stmt.TagName is not null) VisitExpression(stmt.TagName);
        else EmitByte((byte)OpCode.OP_PUSH_NIL);

        /* FOR <cond>: 5° argomento (indice parziale). NIL se assente: i chunk a 4
         * argomenti restano validi. */
        if (stmt.Condition is not null)
        {
            var cond = stmt.Condition;
            if (cond is LambdaExpr lx && lx.ExpressionBody is not null) cond = lx.ExpressionBody;
            EmitConstant(ExprPlain.From(cond));
        }
        else EmitByte((byte)OpCode.OP_PUSH_NIL);

        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_INDEX_ON); EmitByte((byte)5); // 5 argomenti
    }

    /// <summary>
    /// Compila un'istruzione DBF COPY TO.
    /// </summary>
    private void VisitDbfCopyToStatement(DbfCopyToStmt stmt)
    {
        VisitExpression(stmt.FileName); // File di destinazione
        EmitConstant(stmt.Scope is not null); // Flag hasScope

        /* FOR/WHILE: testo + TIPO (1=For salta, 2=While si ferma). */
        Expr? ctCond = stmt.Scope switch
        {
            DbfForClause cf => cf.Condition,
            DbfWhileClause cw => cw.Condition,
            _ => null
        };
        int ctKind = stmt.Scope is DbfWhileClause ? 2 : (stmt.Scope is DbfForClause ? 1 : 0);
        if (ctCond is LambdaExpr ctLx && ctLx.ExpressionBody is not null) ctCond = ctLx.ExpressionBody;
        if (ctCond is not null) EmitConstant(ExprPlain.From(ctCond));
        else EmitByte((byte)OpCode.OP_PUSH_NIL); // NIL se nessuno scope
        EmitConstant((double)ctKind);
        
        /* FIELDS: proiezione dello schema di uscita (lista di nomi, testo). */
        if (stmt.Fields is { FieldExpressions.Length: > 0 } ctFields)
            EmitConstant(string.Join(",", ctFields.FieldExpressions.Select(f => ExprPlain.From(f))));
        else
            EmitByte((byte)OpCode.OP_PUSH_NIL);
        /* Formato della destinazione: 0=DBF, 1=SDF, 2=DELIMITED (delimitatore + quoting). */
        EmitConstant((double)(int)stmt.Format);
        EmitConstant((double)stmt.Delimiter);
        EmitConstant(stmt.Quoted);
        EmitDbfRangeArgs(stmt.Range);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_COPY_TO); EmitByte((byte)10); // + rangeKind, rangeCount
    }

    /// <summary>
    /// Compila un'istruzione DBF JOIN WITH.
    /// </summary>
    private void VisitDbfJoinWithStatement(DbfJoinWithStmt stmt)
    {
        EmitConstant(stmt.OriginalAliasToken.Lexeme); // Alias della tabella secondaria
        VisitExpression(stmt.FileName); // File di destinazione
        // `FOR FN(cli, mov) => Clienti.ID = Movimenti.ID`: il testo del filtro è il CORPO
        // della lambda (i parametri sono solo marker). Senza unwrap arrivava il ToString
        // dell'AST ("(Lambda(...) => ...)") e il JOIN produceva 0 righe.
        var jCondExpr = stmt.Condition.Condition is LambdaExpr jl && jl.ExpressionBody is not null
            ? jl.ExpressionBody : stmt.Condition.Condition;
        EmitConstant(ExprPlain.FromQualified(jCondExpr));
        
        // Fields (se presenti)
        if (stmt.Fields is not null)
        {
            EmitConstant((double)stmt.Fields.FieldExpressions.Length);
            foreach (var fieldExpr in stmt.Fields.FieldExpressions)
            {
                /* NOME qualificato del campo (testo), non un code-block: il JOIN C compone
                 * la proiezione dallo schema e ha bisogno del NOME ("A.ID"/"B.NOME"). */
                EmitConstant(ExprPlain.FromQualified(fieldExpr));
            }
        }
        else
        {
            EmitConstant(0.0); // Nessun campo specifico
        }
        
        // ArgCount: alias(1), fileName(1), conditionRef(1), fields_count(1), field_refs(N)
        var totalArgs = 4 + (stmt.Fields?.FieldExpressions.Length ?? 0);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_JOIN_WITH); EmitByte((byte)(totalArgs));
    }

    /// <summary>
    /// Compila un'istruzione DBF SORT TO.
    /// </summary>
    private void VisitDbfSortStatement(DbfSortStmt stmt)
    {
        VisitExpression(stmt.FileName); // File di destinazione
        
        // Campi di ordinamento
        EmitConstant((double)stmt.SortFields.Length);
        foreach (var field in stmt.SortFields)
        {
            EmitConstant(field.OriginalToken.Lexeme);
            EmitConstant(field.Descending);
        }

        EmitConstant(stmt.Scope is not null); // Flag hasScope
        Expr? sCond = stmt.Scope switch
        {
            DbfForClause sf => sf.Condition,
            DbfWhileClause sw => sw.Condition,
            _ => null
        };
        int sKind = stmt.Scope is DbfWhileClause ? 2 : (stmt.Scope is DbfForClause ? 1 : 0);
        if (sCond is LambdaExpr sLx && sLx.ExpressionBody is not null) sCond = sLx.ExpressionBody;
        if (sCond is not null) EmitConstant(ExprPlain.From(sCond));
        else EmitByte((byte)OpCode.OP_PUSH_NIL); // NIL se nessun scope
        EmitConstant((double)sKind);
        EmitDbfRangeArgs(stmt.Range);

        // ArgCount: fileName, num_fields, [field, desc]..., has_scope, scope_cond_ref,
        // scope_kind, range_kind, range_count = 7 + 2*fields.
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SORT); EmitByte((byte)((7 + stmt.SortFields.Length * 2))); 
    }

    /// <summary>
    /// Compila un'istruzione DBF UPDATE ON.
    /// </summary>
    private void VisitDbfUpdateStatement(DbfUpdateStmt stmt)
    {
        // Chiave come NOME CAMPO (non valore): il runtime di UPDATE ON deve sapere quale
        // campo confrontare tra destinazione e sorgente (`ON ID`).
        EmitConstant(DbfBareFieldName(stmt.KeyExpression));
        EmitConstant(stmt.OriginalAliasToken.Lexeme); // Alias della tabella sorgente

        // Replacements: (Campo, Valore) — il VALORE è serializzato a STRINGA
        // (ExprPlain.From): il motore C lo valuta per-record con l'evaluator di
        // espressioni (gmb_expr_eval_filter_ex). Un code-ref non sarebbe valutabile lato C.
        EmitConstant((double)stmt.Replacements.Length);
        foreach (var repl in stmt.Replacements)
        {
            EmitConstant(repl.NameCleaned.Lexeme);
            EmitConstant(ExprPlain.FromQualified(repl.Value));
        }

        // ArgCount: keyExpr, alias, num_replacements, [field, value]...
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_UPDATE); EmitByte((byte)((3 + stmt.Replacements.Length * 2)));
    }

    /// <summary>
    /// Compila un'istruzione DBF TOTAL ON.
    /// </summary>
        private void VisitDbfTotalOnStatement(DbfTotalOnStmt stmt)
    {
        // Come DBF SET FILTER, chiave e campi sono serializzati a STRINGA (nome campo nudo
        // per il motore C gmb_db_dbf_total_on; il C# p-code li scarta comunque). Un code-ref
        // non è estraibile dal marshaller VM/C.
        EmitConstant(DbfBareFieldName(stmt.KeyExpression));

        // File di destinazione
        VisitExpression(stmt.FileName);

        // Campi (se presenti): CSV di nomi campo nudi separati da virgola.
        if (stmt.Fields is not null)
        {
            EmitConstant(string.Join(",", stmt.Fields.FieldExpressions.Select(DbfBareFieldName)));
        }
        else
        {
            EmitConstant(""); // Nessun campo specifico (il motore scrive solo la chiave)
        }

        // Scope (se presente) — FOR filtra, WHILE termina al primo record che non soddisfa.
        EmitConstant(stmt.Scope is not null); // Flag hasScope
        Expr? tCond = stmt.Scope switch
        {
            DbfForClause tf => tf.Condition,
            DbfWhileClause tw => tw.Condition,
            _ => null
        };
        int tKind = stmt.Scope is DbfWhileClause ? 2 : (stmt.Scope is DbfForClause ? 1 : 0);
        if (tCond is LambdaExpr tLx && tLx.ExpressionBody is not null) tCond = tLx.ExpressionBody;
        if (tCond is not null) EmitConstant(ExprPlain.From(tCond));
        else EmitByte((byte)OpCode.OP_PUSH_NIL); // NIL se nessuno scope
        EmitConstant((double)tKind);
        EmitDbfRangeArgs(stmt.Range);

        // ArgCount: key(1), file(1), sums(1), has_scope(1), cond(1), kind(1), range_kind(1), range_count(1)
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_TOTAL_ON); EmitByte((byte)8);
    }

    /// <summary>
    /// `SUM/AVERAGE &lt;expr&gt; TO &lt;var&gt;` e `COUNT TO &lt;var&gt;`: per OGNI target emette
    /// la syscall di accumulazione (espressione come TESTO, valutata per-record dal motore C)
    /// e assegna il double risultante alla variabile. Scope FOR/WHILE e range Clipper
    /// viaggiano come argomenti; il motore li applica (stessa semantica di TOTAL/COPY).
    /// </summary>
    private void VisitDbfAccumulateStatement(DbfAccumulateStmt stmt)
    {
        Expr? forCond = stmt.Scope is DbfForClause fc ? fc.Condition : null;
        Expr? whileCond = stmt.Scope is DbfWhileClause wc ? wc.Condition : null;
        if (forCond is LambdaExpr lx && lx.ExpressionBody is not null) forCond = lx.ExpressionBody;
        if (whileCond is LambdaExpr lw && lw.ExpressionBody is not null) whileCond = lw.ExpressionBody;

        for (var i = 0; i < stmt.Targets.Length; i++)
        {
            var exprText = stmt.Kind == DbfAccumulateKind.Count
                ? ""
                : (ExprPlain.From(stmt.Expressions[i]) ?? "").Trim();

            EmitConstant(exprText);
            EmitConstant((double)(int)stmt.Kind);
            if (forCond is not null) EmitConstant(ExprPlain.From(forCond)); else EmitByte((byte)OpCode.OP_PUSH_NIL);
            if (whileCond is not null) EmitConstant(ExprPlain.From(whileCond)); else EmitByte((byte)OpCode.OP_PUSH_NIL);
            EmitDbfRangeArgs(stmt.Range);
            EmitByte((byte)OpCode.OP_SYSCALL);
            EmitSysCall(SysCall.DBF_AGGREGATE_EXPR);
            EmitByte((byte)6);

            /* Il risultato è sullo stack: assegnazione come una `var = expr` (DUP + store). */
            EmitByte((byte)OpCode.OP_DUP);
            if (stmt.Targets[i] is VariableExpr tv)
                AssignVariable(new VariableTarget(tv.SymbolId, tv.NameSuffixed, tv.NameCleaned), false);
            EmitByte((byte)OpCode.OP_POP);
        }
    }

    /// <summary>Stringa PIANA da un'espressione (letterale stringa senza virgolette).</summary>
    /// <summary>Path di un comando DBF (LIST/REPORT/AGGREGATE): letterale → costante;
    /// espressione/variabile/macro → VALORE a runtime (prima si passava il NOME della
    /// variabile: `REPORT ... TO fileVar` scriveva su un file chiamato "fileVar").</summary>
    private void EmitDbfPath(Expr? e)
    {
        if (e is null) EmitConstant("");
        else if (e is StringExpr se) EmitConstant(se.Value ?? "");
        else VisitExpression(e);
    }

    private static string DbfExprString(Expr e) => e switch
    {
        StringExpr se => se.Value,
        _ => (ExprPlain.From(e) ?? "").Trim('"'),
    };

    /// <summary>Nome campo nudo da un'espressione chiave/somma di TOTAL ON/UPDATE:
    /// FieldAccessExpr → nome campo; VariableExpr → nome variabile; altrimenti testo plain.</summary>
    private static string DbfBareFieldName(Expr e) => e switch
    {
        FieldAccessExpr fa => fa.Field.Lexeme,
        VariableExpr ve => ve.NameCleaned.Lexeme,
        _ => ExprPlain.From(e),
    };

    /// <summary>
    /// Compila un'istruzione DBF COPY STRUCTURE TO.
    /// </summary>
    private void VisitDbfCopyStructureStatement(DbfCopyStructureStmt stmt)
    {
        VisitExpression(stmt.FileName); // File di destinazione
        EmitByte((byte)OpCode.OP_SYSCALL);
        EmitSysCall(stmt.Extended ? SysCall.DBF_COPY_STRUCTURE_EXTENDED : SysCall.DBF_COPY_STRUCTURE);
        EmitByte((byte)1);
    }

    /// <summary>`CREATE &lt;file&gt; FROM &lt;struttura estesa&gt;`: crea dallo schema
    /// descritto dai record (FIELD_NAME/TYPE/LEN/DEC) e apre il file, come CREATE FROM TYPE.</summary>
    private void VisitDbfCreateFromStatement(DbfCreateFromStmt stmt)
    {
        VisitExpression(stmt.FileName);
        VisitExpression(stmt.StructureFile);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_CREATE_FROM); EmitByte((byte)2);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET DEFAULT.
    /// </summary>
    private void VisitDbfSetDefaultStatement(DbfSetDefaultStmt stmt)
    {
        VisitExpression(stmt.Path);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_DEFAULT); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET PATH.
    /// </summary>
    private void VisitDbfSetPathStatement(DbfSetPathStmt stmt)
    {
        VisitExpression(stmt.PathList);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_PATH); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET EXCLUSIVE.
    /// </summary>
    private void VisitDbfSetExclusiveStatement(DbfSetExclusiveStmt stmt)
    {
        EmitConstant(stmt.State.Kind == TokenKind.On);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_EXCLUSIVE); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF SET SCHEMA STRICT.
    /// </summary>
    private void VisitDbfSetSchemaStatement(DbfSetSchemaStmt stmt)
    {
        EmitConstant(stmt.State.Kind == TokenKind.On);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_SET_SCHEMA); EmitByte((byte)1);
    }

    /// <summary>
    /// Compila un'istruzione DBF VALIDATE.
    /// </summary>
    private void VisitDbfValidateStatement(DbfValidateStmt stmt)
    {
        if (stmt.Area is not null) VisitExpression(stmt.Area);
        else EmitByte((byte)OpCode.OP_PUSH_NIL);
        EmitByte((byte)OpCode.OP_SYSCALL); EmitSysCall(SysCall.DBF_VALIDATE); EmitByte((byte)1);
    }
    
        /// <summary>Tipo di SCOPE di comando su file (0=ALL 1=NEXT 2=REST 3=RECORD).</summary>
    private static int DbfRangeKind(DbfScopeClause? range) => range switch
    {
        DbfNextClause => 1,
        DbfRestClause => 2,
        DbfRecordClause => 3,
        _ => 0
    };

    /// <summary>Emette (tipo, conteggio) dello scope di comando; conteggio 0 se assente.</summary>
    private void EmitDbfRangeArgs(DbfScopeClause? range)
    {
        EmitConstant((double)DbfRangeKind(range));
        if (range is DbfNextClause n) VisitExpression(n.Count);
        else if (range is DbfRecordClause r) VisitExpression(r.RecordNumber);
        else EmitConstant(0.0);
    }

        /// <summary>
    /// Compila una clausola di scope (FOR/WHILE/NEXT/ALL) per i comandi DBF.
    /// Restituisce il numero di argomenti pushati sulla stack.
    /// </summary>
    private byte CompileScopeClause(DbfScopeClause? scope)
    {
        if (scope == null)
        {
            EmitConstant(false); // hasScope
            EmitByte((byte)OpCode.OP_PUSH_NIL); // scopeType
            EmitByte((byte)OpCode.OP_PUSH_NIL); // arg1 (es. count)
            EmitByte((byte)OpCode.OP_PUSH_NIL); // arg2 (es. condition)
            return 4;
        }

        EmitConstant(true); // hasScope
        
        switch (scope)
        {
            case DbfNextClause next:
                EmitConstant((double)DbfScopeType.Next);
                VisitExpression(next.Count);
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg2 non usato
                break;
            case DbfForClause forClause:
                EmitConstant((double)DbfScopeType.For);
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg1 non usato
                CompileScopeCondition(forClause.Condition);
                break;
            case DbfWhileClause whileClause:
                EmitConstant((double)DbfScopeType.While);
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg1 non usato
                CompileScopeCondition(whileClause.Condition);
                break;
            case DbfRecordClause recordClause:
                EmitConstant((double)DbfScopeType.Record);
                VisitExpression(recordClause.RecordNumber);
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg2 non usato
                break;
            case DbfRestClause:
                EmitConstant((double)DbfScopeType.Rest);
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg1 non usato
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg2 non usato
                break;
            case DbfAllClause:
                EmitConstant((double)DbfScopeType.All);
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg1 non usato
                EmitByte((byte)OpCode.OP_PUSH_NIL); // arg2 non usato
                break;
            default:
                throw new NotImplementedException($"DBF scope type '{scope.GetType().Name}' not implemented.");
        }
        
        return 4;
    }

    /// <summary>Compila la CONDIZIONE di una clausola di scope FOR/WHILE (arg2).
    /// Il testo (ExprPlain.From) viene valutato PER-RECORD da RuntimeExpressionEvaluator
    /// contro il record corrente — i nomi campo nudi funzionano (stesso meccanismo di
    /// SET FILTER). Un codeblock NON funziona per i campi nudi (compilati come variabili
    /// globali → sempre false). Solo le condizioni MACRO (&c) restano codeblock legacy:
    /// il loro VALORE runtime è il testo, valutato a setup dal loop manuale.</summary>
    private void CompileScopeCondition(Expr condition)
    {
        if (condition is MacroExpr)
        {
            var conditionRef = CompileExpressionToCodeBlock(condition);
            EmitBytes((byte)OpCode.OP_PUSH_CODE_REF, (byte)(conditionRef >> 8), (byte)conditionRef);
            return;
        }
        EmitConstant(ExprPlain.From(condition) ?? "");
    }

}
