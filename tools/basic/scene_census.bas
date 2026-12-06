' scene_census.bas — censimento della superficie `SCENE` realmente agganciata (P8).
'
' Non ha una lista scritta a mano: la superficie attesa si legge dalle DUE sedi canoniche
'   1. i verbi (comandi) da `gmb_p_scene_verb_tk` in gmb_parser_stmt_domain.c — l'unico punto
'      in cui il lessema diventa TokenKind (regola §12: a valle si dispatcha per TokenKind);
'   2. le letture dal contratto FFI `shared/include/scene.inc` (namespace SCENE): dal
'      2026-11-29 le letture 3D non sono più in `stdlib_tokens.csv` (sono dichiarazioni
'      `DECLARE FUNCTION ... ALIAS`), quindi il CSV non è più la loro sede canonica.
' Per ogni voce riporta come arriva fino in fondo (colonne TK/EMIT/VMC/RT/MINI/SAMP/GUIDE):
'   TK     gmb_tokenkind.h + gmb_ns_lookup.h / gmb_fn_lookup.h
'                                il TokenKind esiste ED è prodotto da un lookup generato
'   EMIT   gmb_c99_emit_3d.c       l'emitter C99 tratta quel TokenKind (gamba C99Native)
'   VMC    gmb_builtin_codes.h + gmb_builtin.c  nome→codice + implementazione della VM/C
' EMIT/VMC contano solo se la catena è RAGGIUNGIBILE, non se il caso esiste nel sorgente:
' serve un lookup generato che produca il TokenKind (`{ "SCENE", "PIXELS", GMB_TOK_ScenePixels }`
' in gmb_ns_lookup.h, oppure la grafia nuda in gmb_fn_lookup.h) e, per VMC, anche la riga
' nome→codice in gmb_builtin_codes.h che `cc_builtin_code_gen` consulta: un `case`
' nell'emitter o un `gmb_bf_scene_*` nel sorgente senza lookup restano irraggiungibili.
' Esempio: PIXELS ha l'enum e il `case`, ma i lookup SCENE non hanno righe — la gamba
' reale è l'import FFI, non il dispatch per TokenKind.
' Le letture senza TokenKind sono solo-FFI: mostrano TK/EMIT/VMC=ffi e si verificano su
' RT (ALIAS presente nella facciata), MINI, SAMP, GUIDE; le gambe builtin non si
' pretendono, perché per loro non esistono. Una lettura con TokenKind dichiarato ma
' nessun lookup che lo produce è `TK=inerte` (stesso trattamento): l'enum non prova un
' dispatch, la superficie è l'FFI e la si verifica su RT/MINI/SAMP/GUIDE.
'   CS     Parser.Stmt.Scene.cs   il ponte C# del COMANDO lo conosce. Le letture sono FFI
'                                 (namespace vuoto: la superficie è l'IMPORT di scene.inc),
'                                 quindi non c'è un check CS per lettura: restano EMIT/RT/MINI.
'   RT     gmb_3d*.c               la facciata runtime ha la funzione gmb_scene_* (ALIAS di scene.inc)
'   MINI   shared/minitests/3d     un MiniTest lo usa davvero
'   SAMP   Samples3D               un sample lo usa davvero
'   GUIDE  Guide/utente/SCENE-Guida-Utente.md   la guida lo documenta
' e riporta anche il drift inverso: TokenKind `Scene*` che nessuna superficie raggiunge,
' syscall `GMB_SC_SCENE_*` che nessun verbo produce.
'
' Exit 0 = nessuna lacuna NUOVA. Exit 1 = c'è almeno una lacuna non in baseline (una gamba
' mancante in una voce nuova, un comando nuovo senza MiniTest, un drift nuovo). Le lacune
' preesistenti sono in `SetupBaseline`: così il gate resta verde finché non si aggiunge
' qualcosa, invece di essere rosso sempre. Le lacune di sample/guida sono WARN: si stampano,
' non bloccano (una lettura può essere documentata in una riga e non avere un sample).
' Exit 2 = sorgente canonica assente o illeggibile (non si censura il nulla).
'
' `--no-baseline` ignora la baseline (diagnosi: rivede tutte le lacune, exit 1).
'
' Uso: tools/sh/gmb_c99native_run.sh ../tools/basic/scene_census.bas census [--quiet] [--no-baseline]
IMPORT IO
IMPORT GREP

DIM g_root AS STRING

' ---- sorgenti, già in MAIUSCOLO (il confronto è case-insensitive in origine) ----
DIM s_tk AS STRING
DIM s_parser AS STRING
DIM s_emit AS STRING
DIM s_sys AS STRING
DIM s_vmcore AS STRING
DIM s_vmbf AS STRING
DIM s_csparse AS STRING
DIM s_rt AS STRING
DIM s_inc AS STRING
DIM s_nslk AS STRING
DIM s_fnlk AS STRING
DIM s_bfc AS STRING

' ---- superficie attesa ----
DIM g_cmdv(128) AS STRING
DIM g_cmdtk(128) AS STRING
DIM g_ncmd AS LONG
DIM g_rdv(128) AS STRING
DIM g_rdtk(128) AS STRING
DIM g_rdrt(128) AS STRING
DIM g_rdlive(128) AS INTEGER
DIM g_nrd AS LONG
DIM g_ninert AS LONG

' ---- corpus per MINI / SAMP / GUIDE (righe, una volta sola) ----
DIM g_mini(30000) AS STRING
DIM g_nmini AS LONG
DIM g_samp(4000) AS STRING
DIM g_nsamp AS LONG
DIM g_guide(8000) AS STRING
DIM g_nguide AS LONG

' ---- esito ----
DIM g_fail AS LONG
DIM g_warn AS LONG
DIM g_quiet AS LONG
DIM g_miss(400) AS STRING
DIM g_nmiss AS LONG
DIM g_hit AS LONG

' ---- baseline delle lacune preesistenti (chiave stabile, non il testo del messaggio) ----
DIM g_base(160) AS STRING
DIM g_baseused(160) AS LONG
DIM g_nbase AS LONG
DIM g_basehit AS LONG
DIM g_nobase AS LONG
DIM g_lastgap AS LONG

' ============================ helper di testo ============================

FUNCTION IsWord(c AS STRING) AS INTEGER
  IF c >= "A" AND c <= "Z" THEN RETURN -1
  IF c >= "a" AND c <= "z" THEN RETURN -1
  IF c >= "0" AND c <= "9" THEN RETURN -1
  IF c = "_" THEN RETURN -1
  RETURN 0
END FUNCTION

' LOWER fatto a mano: il linguaggio non garantisce LOWER$ sulla gamba nativa.
FUNCTION Low(s AS STRING) AS STRING
  DIM i AS LONG, c AS STRING, o AS STRING
  o = ""
  FOR i = 1 TO LEN(s)
    c = MID$(s, i, 1)
    IF c >= "A" AND c <= "Z" THEN c = CHR$(ASC(c) + 32)
    o = o + c
  NEXT i
  RETURN o
END FUNCTION

' Presenza di un token con confini di parola: `gmb_scene_zone` NON combacia con
' `gmb_scene_zone_at` (l'underscore è carattere di parola), che è esattamente il
' distinguo che serve fra la facciata di un verbo e la sua variante.
FUNCTION HasWord(txt AS STRING, tok AS STRING) AS INTEGER
  DIM p AS LONG, u AS STRING, t AS STRING
  u = UPPER(txt) : t = UPPER(tok)
  IF LEN(t) = 0 OR LEN(u) = 0 THEN RETURN 0
  p = 1
  DO WHILE p <= LEN(u)
    p = INSTR(p, u, t)
    IF p = 0 THEN EXIT DO
    IF (p = 1 OR IsWord(MID$(u, p - 1, 1)) = 0) AND (p + LEN(t) > LEN(u) OR IsWord(MID$(u, p + LEN(t), 1)) = 0) THEN RETURN -1
    p = p + LEN(t)
  LOOP
  RETURN 0
END FUNCTION

FUNCTION SkipSp(line AS STRING, p AS LONG) AS LONG
  DO WHILE p <= LEN(line)
    IF MID$(line, p, 1) <> " " AND MID$(line, p, 1) <> CHR$(9) THEN EXIT DO
    p = p + 1
  LOOP
  RETURN p
END FUNCTION

' sequenza di due parole a b (spazi arbitrari, confini di parola) sulla singola riga
FUNCTION CountSeq(line AS STRING, a AS STRING, b AS STRING) AS LONG
  DIM p AS LONG, q AS LONG, la AS LONG, lb AS LONG, n AS LONG
  la = LEN(a) : lb = LEN(b) : n = 0 : p = 1
  DO WHILE p <= LEN(line)
    p = INSTR(p, line, a)
    IF p = 0 THEN EXIT DO
    IF (p = 1 OR IsWord(MID$(line, p - 1, 1)) = 0) AND (p + la > LEN(line) OR IsWord(MID$(line, p + la, 1)) = 0) THEN
      q = SkipSp(line, p + la)
      IF q <= LEN(line) AND q + lb - 1 <= LEN(line) THEN
        IF MID$(line, q, lb) = b THEN
          IF q + lb > LEN(line) OR IsWord(MID$(line, q + lb, 1)) = 0 THEN n = n + 1
        END IF
      END IF
    END IF
    p = p + la
  LOOP
  RETURN n
END FUNCTION

FUNCTION Pad(s AS STRING, w AS LONG) AS STRING
  IF LEN(s) >= w THEN RETURN LEFT$(s, w)
  RETURN s + SPACE$(w - LEN(s))
END FUNCTION

' prima parola (lettere/cifre/underscore) della stringa: serve per togliere il `\r` di un
' CSV e il codice numerico che segue un nome in un #define.
FUNCTION FirstWord(s AS STRING) AS STRING
  DIM i AS LONG, c AS STRING, o AS STRING
  o = ""
  FOR i = 1 TO LEN(s)
    c = MID$(s, i, 1)
    IF IsWord(c) = 0 THEN EXIT FOR
    o = o + c
  NEXT i
  RETURN o
END FUNCTION

FUNCTION F(b AS INTEGER) AS STRING
  IF b <> 0 THEN RETURN "ok"
  RETURN "--"
END FUNCTION

' ============================ caricamento ============================

SUB LoadLines(txt AS STRING, which AS LONG)
  DIM l$() AS STRING, i AS LONG
  l$ = SPLIT(txt, CHR$(10))
  FOR i = 0 TO UBOUND(l$)
    IF which = 0 AND g_nmini < 30000 THEN
      g_nmini = g_nmini + 1 : g_mini(g_nmini) = l$(i)
    ELSEIF which = 1 AND g_nsamp < 4000 THEN
      g_nsamp = g_nsamp + 1 : g_samp(g_nsamp) = l$(i)
    ELSEIF which = 2 AND g_nguide < 8000 THEN
      g_nguide = g_nguide + 1 : g_guide(g_nguide) = l$(i)
    END IF
  NEXT i
END SUB

FUNCTION LoadFile(path AS STRING) AS STRING
  DIM t AS STRING
  IF NOT FILEEXISTS(path) THEN RETURN ""
  t = IO.READFILE(path)
  RETURN UPPER(t)
END FUNCTION

' concatena i sorgenti di una cartella che CITANO un marcatore: il censimento non
' elenca a mano i file, così un nuovo gmb_3d_*.c entra da solo.
FUNCTION LoadDir(rel AS STRING, marker AS STRING) AS STRING
  DIM dir AS STRING, files$() AS STRING, i AS LONG, t AS STRING, one AS STRING
  dir = g_root + "/" + rel
  t = ""
  IF NOT DIREXISTS(dir) THEN RETURN ""
  files$ = GREP.FILES(marker, dir)
  FOR i = 0 TO UBOUND(files$)
    one = files$(i)
    IF UPPER(RIGHT$(one, 2)) = ".H" OR UPPER(RIGHT$(one, 2)) = ".C" THEN
      t = t + CHR$(10) + UPPER(IO.READFILE(one))
    END IF
  NEXT i
  RETURN t
END FUNCTION

' Sorgenti .bas di una cartella che CITANO SCENE, concatenati (rel dalla radice repo).
FUNCTION LoadBasDir(rel AS STRING) AS STRING
  DIM dir AS STRING, files$() AS STRING, i AS LONG, t AS STRING
  dir = g_root + "/" + rel
  t = ""
  IF NOT DIREXISTS(dir) THEN RETURN ""
  files$ = GREP.FILES("SCENE", dir)
  FOR i = 0 TO UBOUND(files$)
    IF RIGHT$(UPPER(files$(i)), 4) = ".BAS" THEN t = t + UPPER(IO.READFILE(files$(i))) + CHR$(10)
  NEXT i
  RETURN t
END FUNCTION

FUNCTION Corpus()
  ' I sample del motore stanno in DUE sedi: la canonica condivisa e Samples3D.
  LoadLines(LoadBasDir("shared/minitests/3d"), 0)
  LoadLines(LoadBasDir("shared/samples/3d") + LoadBasDir("Samples3D"), 1)
  RETURN 0
END FUNCTION

' ============================ superficie attesa ============================

' `{ "RESET",   GMB_TOK_SceneReset  },`  →  verbo + TokenKind
SUB ParseMapLine(ln AS STRING)
  DIM p AS LONG, q AS LONG, k AS LONG, e AS LONG, c AS STRING, qq AS STRING, pos AS LONG
  qq = CHR$(34)
  pos = 1
  DO WHILE pos <= LEN(ln)
    p = INSTR(pos, ln, "{ " + qq)
    IF p = 0 THEN EXIT DO
    q = INSTR(p + 3, ln, qq)
    IF q = 0 THEN EXIT DO
    k = INSTR(q, ln, "GMB_TOK_Scene")
    IF k = 0 THEN EXIT DO
    e = k
    DO WHILE e <= LEN(ln)
      c = MID$(ln, e, 1)
      IF IsWord(c) = 0 THEN EXIT DO
      e = e + 1
    LOOP
    IF e - k >= 15 THEN
      IF g_ncmd < 128 THEN
        g_ncmd = g_ncmd + 1
        g_cmdv(g_ncmd) = MID$(ln, p + 3, q - (p + 3))
        g_cmdtk(g_ncmd) = MID$(ln, k, e - k)
      END IF
    END IF
    pos = e
    IF pos <= k THEN pos = k + 1
  LOOP
  g_hit = g_ncmd
END SUB

' TokenKind `GMB_TOK_Scene<Xxx>` il cui suffisso, in maiuscolo, è il nome della lettura:
' CEILAT→SceneCeilAt, ZONETAG→SceneZoneTag, OBJYAW→SceneObjYaw.
FUNCTION SceneTok(nm AS STRING) AS STRING
  DIM l$() AS STRING, i AS LONG, ln AS STRING, tk AS STRING
  l$ = SPLIT(s_tk, CHR$(10))
  FOR i = 0 TO UBOUND(l$)
    ln = LTRIM$(l$(i))
    ' Le sorgenti sono caricate in MAIUSCOLO: il prefisso va confrontato così.
    IF UPPER(LEFT$(ln, 13)) = "GMB_TOK_SCENE" THEN
      tk = FirstWord(ln)
      IF LEN(tk) > 13 AND UPPER(MID$(tk, 14)) = nm THEN RETURN tk
    END IF
  NEXT i
  RETURN ""
END FUNCTION

' riga di scene.inc:
' PUBLIC DECLARE FUNCTION CEILAT LIB "gmb_3d" ALIAS "gmb_scene_ceil_at" (x AS DOUBLE, ...) AS DOUBLE
SUB ParseReadIncLine(ln AS STRING)
  DIM p AS LONG, q AS LONG, nm AS STRING, al AS STRING, tk AS STRING
  p = INSTR(ln, "PUBLIC DECLARE FUNCTION ")
  IF p = 0 THEN EXIT SUB
  nm = FirstWord(MID$(ln, p + 24))
  IF nm = "" THEN EXIT SUB
  ' ALIAS "gmb_scene_ceil_at": il nome C fra le due virgolette.
  p = INSTR(ln, "ALIAS " + CHR$(34))
  IF p = 0 THEN EXIT SUB
  p = p + 7
  q = INSTR(p, ln, CHR$(34))
  IF q = 0 THEN EXIT SUB
  al = MID$(ln, p, q - p)
  IF LEN(al) = 0 THEN EXIT SUB
  tk = SceneTok(nm)
  IF g_nrd >= 128 THEN EXIT SUB
  g_nrd = g_nrd + 1
  g_rdv(g_nrd) = nm
  ' La superficie è la DECLARE con il suo ALIAS; se e quando la catena builtin è
  ' raggiungibile lo decide RdRow incrociando i lookup generati, non la presenza del TK.
  g_rdtk(g_nrd) = tk
  g_rdrt(g_nrd) = al
END SUB

SUB LoadSurface()
  DIM l$() AS STRING, i AS LONG
  l$ = SPLIT(s_parser, CHR$(10))
  FOR i = 0 TO UBOUND(l$)
    ParseMapLine(l$(i))
  NEXT i
  l$ = SPLIT(s_inc, CHR$(10))
  FOR i = 0 TO UBOUND(l$)
    ParseReadIncLine(l$(i))
  NEXT i
END SUB

' ============================ nomi nelle singole gambe ============================

' facciata runtime di un COMANDO (una sola eccezione: TEXTURE non ha gmb_scene_texture)
FUNCTION RtCmd(v AS STRING) AS STRING
  IF v = "TEXTURE" THEN RETURN "gmb_scene_texture_file"
  RETURN "gmb_scene_" + Low(v)
END FUNCTION

' builtin VM/C di una LETTURA (CEILAT si chiama `ceiling` da prima di SCENE)
FUNCTION VmcRead(nm AS STRING) AS STRING
  IF nm = "CEILAT" THEN RETURN "gmb_bf_scene_ceiling"
  RETURN "gmb_bf_scene_" + Low(nm)
END FUNCTION

' ============================ esito ============================

' Chiavi della baseline: `<tipo>:<voce>:<gamba>`. Il testo del messaggio può cambiare senza
' rompere la baseline; la chiave no. Una voce che non è più una lacuna resta nella lista e
' viene segnalata come "baseline da aggiornare" (WARN, non fallisce).
SUB Base(k AS STRING)
  IF g_nbase < 160 THEN
    g_nbase = g_nbase + 1
    g_base(g_nbase) = k
  END IF
END SUB

SUB SetupBaseline()
  ' Comandi del tavolo dei verbi con gambe o MiniTest ancora mancanti.
  CALL Base("cmd:OBJSHOW:rt")
  CALL Base("cmd:OBJLIGHT:rt")
  CALL Base("cmd:POS:vmc")
  CALL Base("cmd:POS:rt")
  CALL Base("cmd:POS:mini")
  CALL Base("cmd:POS:guide")
  CALL Base("cmd:TEX:vmc")
  CALL Base("cmd:TEX:rt")
  CALL Base("cmd:TEX:mini")
  CALL Base("cmd:TEX:guide")
  CALL Base("cmd:OFF:vmc")
  CALL Base("cmd:OFF:rt")
  CALL Base("cmd:OFF:mini")
  CALL Base("cmd:OFF:guide")
  CALL Base("cmd:TRANS:vmc")
  CALL Base("cmd:TRANS:rt")
  CALL Base("cmd:TRANS:mini")
  CALL Base("cmd:TRANS:guide")
  ' Le letture non hanno voci: quelle senza TokenKind (o con un TokenKind che nessun
  ' lookup generato produce) sono solo-FFI e si verificano su RT/MINI/SAMP/GUIDE, non
  ' sulle gambe builtin (che per loro non sono raggiungibili).
  ' Syscall che sono varianti di forma (oggetto esplicito, slot, thing_*), senza un verbo
  ' separato nel tavolo del parser: il drift è atteso.
  CALL Base("sys:LOAD_OBJ")
  CALL Base("sys:OBJPOS_O")
  CALL Base("sys:TEXTURE_SLOT")
  CALL Base("sys:TEXTURE_SLOT_FILE")
  CALL Base("sys:OBJECT_SEL")
  CALL Base("sys:OBJECT_FLAGS_SEL")
  CALL Base("sys:VERTEX_O")
  CALL Base("sys:VERTEX_NO")
  CALL Base("sys:BOX_O")
  CALL Base("sys:THING_POS")
  CALL Base("sys:THING_TEX")
  CALL Base("sys:THING_OFF")
  CALL Base("sys:THING_LIGHT")
  CALL Base("sys:THING_TRANS")
  CALL Base("sys:THING_MOVE")
  CALL Base("sys:VIEW_AT")
END SUB

FUNCTION Baselined(k AS STRING) AS LONG
  DIM i AS LONG
  FOR i = 1 TO g_nbase
    IF g_base(i) = k THEN
      g_baseused(i) = -1
      RETURN i
    END IF
  NEXT i
  RETURN 0
END FUNCTION

' Registra una lacuna. Se la chiave è in baseline la sopprime (e la marca come usata):
' g_lastgap resta 0 e il chiamante NON incrementa g_fail. g_lastgap = -1 per una lacuna nuova.
SUB Miss(k AS STRING, what AS STRING)
  IF g_nobase = 0 THEN
    IF Baselined(k) > 0 THEN
      g_basehit = g_basehit + 1
      g_lastgap = 0
      EXIT SUB
    END IF
  END IF
  g_lastgap = -1
  IF g_nmiss < 400 THEN
    g_nmiss = g_nmiss + 1
    g_miss(g_nmiss) = what
  END IF
END SUB

' cercare nei corpus: righe di commento (`'`) escluse — un comando citato in un commento
' non è un uso, e il censimento deve dire "nessun test lo usa", non "il test lo nomina".
FUNCTION InCorpus(which AS LONG, a AS STRING, b AS STRING, patt AS STRING) AS INTEGER
  DIM i AS LONG, n AS LONG, s AS STRING
  IF which = 0 THEN n = g_nmini
  IF which = 1 THEN n = g_nsamp
  IF which = 2 THEN n = g_nguide
  FOR i = 1 TO n
    IF which = 0 THEN s = g_mini(i)
    IF which = 1 THEN s = g_samp(i)
    IF which = 2 THEN s = g_guide(i)
    IF LEFT$(LTRIM$(s), 1) <> "'" THEN
      IF LEN(patt) > 0 THEN
        IF INSTR(s, patt) > 0 THEN RETURN -1
      ELSE
        IF CountSeq(s, a, b) > 0 THEN RETURN -1
      END IF
    END IF
  NEXT i
  RETURN 0
END FUNCTION

SUB CmdRow(i AS LONG)
  DIM v AS STRING, tk AS STRING
  DIM b_tk AS INTEGER, b_emit AS INTEGER, b_sys AS INTEGER, b_vm AS INTEGER
  DIM b_cs AS INTEGER, b_rt AS INTEGER, b_mini AS INTEGER, b_samp AS INTEGER, b_gu AS INTEGER
  DIM rowfail AS INTEGER
  DIM qq AS STRING
  qq = CHR$(34)
  v = g_cmdv(i) : tk = g_cmdtk(i)
  b_tk = HasWord(s_tk, tk)
  b_emit = HasWord(s_emit, tk)
  b_sys = HasWord(s_sys, "GMB_SC_SCENE_" + v)
  b_vm = HasWord(s_vmcore, "GMB_SC_SCENE_" + v)
  b_cs = HasWord(s_csparse, qq + v + qq)
  b_rt = HasWord(s_rt, RtCmd(v))
  b_mini = InCorpus(0, "SCENE", v, "")
  b_samp = InCorpus(1, "SCENE", v, "")
  b_gu = InCorpus(2, "SCENE", v, "")

  IF g_quiet = 0 THEN
    PRINT "  "; Pad(v, 11); " TK="; F(b_tk); " EMIT="; F(b_emit); " VMC="; F(b_sys AND b_vm); " CS="; F(b_cs); " RT="; F(b_rt); " MINI="; F(b_mini); " SAMP="; F(b_samp); " GUIDE="; F(b_gu)
  END IF

  rowfail = 0
  IF b_emit = 0 THEN
    CALL Miss("cmd:" + v + ":emit", "comando " + v + ": emitter C99 non lo tratta (" + tk + ")")
    IF g_lastgap THEN rowfail = -1
  END IF
  IF b_sys = 0 OR b_vm = 0 THEN
    CALL Miss("cmd:" + v + ":vmc", "comando " + v + ": VM/C non lo tratta (GMB_SC_SCENE_" + v + ")")
    IF g_lastgap THEN rowfail = -1
  END IF
  IF b_cs = 0 THEN
    CALL Miss("cmd:" + v + ":cs", "comando " + v + ": il ponte C# non lo conosce")
    IF g_lastgap THEN rowfail = -1
  END IF
  IF b_rt = 0 THEN
    CALL Miss("cmd:" + v + ":rt", "comando " + v + ": facciata runtime assente (" + RtCmd(v) + ")")
    IF g_lastgap THEN rowfail = -1
  END IF
  IF b_mini = 0 THEN
    CALL Miss("cmd:" + v + ":mini", "comando " + v + ": nessun MiniTest lo usa")
    IF g_lastgap THEN rowfail = -1
  END IF
  IF b_gu = 0 THEN CALL Miss("cmd:" + v + ":guide", "comando " + v + ": guida utente non lo documenta")
  IF rowfail THEN g_fail = g_fail + 1
  IF b_gu = 0 OR b_samp = 0 THEN g_warn = g_warn + 1
END SUB

SUB RdRow(i AS LONG)
  DIM nm AS STRING, tk AS STRING
  DIM b_tkdecl AS INTEGER, b_lk AS INTEGER, b_emit AS INTEGER, b_bfc AS INTEGER, b_vm AS INTEGER
  DIM b_rt AS INTEGER, b_mini AS INTEGER, b_samp AS INTEGER, b_gu AS INTEGER
  DIM rowfail AS INTEGER
  DIM qq AS STRING
  qq = CHR$(34)
  nm = g_rdv(i) : tk = g_rdtk(i)

  ' Raggiungibilità della catena builtin: il TokenKind deve essere PRODOTTO da un lookup
  ' generato (ns per `SCENE.<nome>`, fn per la grafia nuda). Un enum che nessun lookup
  ' produce non è un dispatch: la lettura resta una lettura FFI, come quelle senza TK.
  b_tkdecl = 0 : b_lk = 0
  IF LEN(tk) > 0 THEN
    b_tkdecl = HasWord(s_tk, tk)
    IF HasWord(s_nslk, tk) THEN b_lk = -1
    IF b_lk = 0 AND HasWord(s_fnlk, tk) THEN b_lk = -1
  END IF
  g_rdlive(i) = 0
  IF b_tkdecl AND b_lk THEN g_rdlive(i) = -1

  IF g_rdlive(i) THEN
    ' catena builtin viva: EMIT/VMC si misurano sul serio, non sulla presenza del caso.
    b_emit = HasWord(s_emit, tk)
    ' nome→codice per `cc_builtin_code_gen` (chiave qualificata `SCENE.<nome>`, o nuda).
    b_bfc = HasWord(s_bfc, qq + "SCENE." + nm + qq)
    IF b_bfc = 0 THEN b_bfc = HasWord(s_bfc, qq + nm + qq)
    b_vm = 0
    IF b_bfc AND HasWord(s_vmbf, VmcRead(nm)) THEN b_vm = -1
  ELSE
    ' sola-FFI: TK/EMIT/VMC non si applicano, la superficie è la DECLARE+ALIAS.
    b_emit = 0 : b_vm = 0
    IF b_tkdecl THEN g_ninert = g_ninert + 1
  END IF

  b_rt = HasWord(s_rt, g_rdrt(i))
  b_mini = InCorpus(0, "", "", "SCENE." + nm + "(")
  b_samp = InCorpus(1, "", "", "SCENE." + nm + "(")
  b_gu = InCorpus(2, "", "", "SCENE." + nm)
  ' la guida raggruppa le letture affini: `SCENE.SHOTX()` / `SHOTY()` / `SHOTZ()`.
  ' Un nome in forma di chiamata fra backtick è documentato anche senza il prefisso SCENE.
  IF b_gu = 0 THEN b_gu = InCorpus(2, "", "", "`" + nm + "(")

  IF g_quiet = 0 THEN
    IF g_rdlive(i) = 0 THEN
      IF b_tkdecl THEN
        PRINT "  "; Pad(nm, 11); " TK=inerte EMIT=-- VMC=-- RT="; F(b_rt); " MINI="; F(b_mini); " SAMP="; F(b_samp); " GUIDE="; F(b_gu)
      ELSE
        PRINT "  "; Pad(nm, 11); " TK=ffi EMIT=ffi VMC=ffi RT="; F(b_rt); " MINI="; F(b_mini); " SAMP="; F(b_samp); " GUIDE="; F(b_gu)
      END IF
    ELSE
      PRINT "  "; Pad(nm, 11); " TK="; F(b_tkdecl); " EMIT="; F(b_emit); " VMC="; F(b_vm); " RT="; F(b_rt); " MINI="; F(b_mini); " SAMP="; F(b_samp); " GUIDE="; F(b_gu)
    END IF
  END IF

  rowfail = 0
  IF g_rdlive(i) THEN
    IF b_emit = 0 THEN
      CALL Miss("read:" + nm + ":emit", "lettura " + nm + ": il lookup generato produce " + tk + " ma l'emitter C99 non ha il caso")
      IF g_lastgap THEN rowfail = -1
    END IF
    IF b_vm = 0 THEN
      CALL Miss("read:" + nm + ":vmc", "lettura " + nm + ": la VM/C non la raggiunge (" + VmcRead(nm) + " senza nome→codice in gmb_builtin_codes.h o senza implementazione)")
      IF g_lastgap THEN rowfail = -1
    END IF
  END IF
  IF b_rt = 0 THEN
    CALL Miss("read:" + nm + ":rt", "lettura " + nm + ": facciata runtime assente (" + g_rdrt(i) + ")")
    IF g_lastgap THEN rowfail = -1
  END IF
  IF b_gu = 0 THEN CALL Miss("read:" + nm + ":guide", "lettura " + nm + ": guida utente non la documenta")
  IF rowfail THEN g_fail = g_fail + 1
  IF b_mini = 0 OR b_samp = 0 OR b_gu = 0 THEN g_warn = g_warn + 1
END SUB

' TokenKind `Scene*` che nessuna delle due superfici raggiunge: o è un residuo, o è
' una superficie nuova dimenticata nel tavolo dei verbi (che è il caso che P8 deve vedere).
' Qui «raggiunge» = un verbo del tavolo lo produce, o una lettura di scene.inc lo dichiara:
' è un censimento delle DICHIARAZIONI. Se la catena builtin è davvero viva lo misura
' RdRow con i lookup generati; un TokenKind inerte resta coperto qui.
SUB DriftTokens()
  DIM l$() AS STRING, i AS LONG, j AS LONG, ln AS STRING, nm AS STRING, s AS STRING, found AS LONG
  l$ = SPLIT(s_tk, CHR$(10))
  FOR i = 0 TO UBOUND(l$)
    ln = LTRIM$(l$(i))
    IF LEFT$(ln, 12) = "GMB_TOK_Scen" THEN
      nm = ""
      DO WHILE LEN(nm) < LEN(ln)
        s = MID$(ln, LEN(nm) + 1, 1)
        IF IsWord(s) = 0 THEN EXIT DO
        nm = nm + s
      LOOP
      IF nm <> "GMB_TOK_Scene" THEN
        found = 0
        FOR j = 1 TO g_ncmd
          IF g_cmdtk(j) = nm THEN found = 1
        NEXT j
        FOR j = 1 TO g_nrd
          IF g_rdtk(j) = nm THEN found = 1
        NEXT j
        IF found = 0 THEN
          CALL Miss("drift:tk:" + nm, "TokenKind " + nm + " dichiarato ma nessun verbo/lettura lo raggiunge")
          IF g_lastgap THEN g_fail = g_fail + 1
        END IF
      END IF
    END IF
  NEXT i
END SUB

' syscall SCENE_* che nessun verbo produce: le varianti di forma sono attese, le altre no.
SUB DriftSyscalls()
  DIM l$() AS STRING, i AS LONG, ln AS STRING, nm AS STRING, s AS STRING, found AS LONG, j AS LONG
  l$ = SPLIT(s_sys, CHR$(10))
  FOR i = 0 TO UBOUND(l$)
    ln = LTRIM$(l$(i))
    IF LEFT$(ln, 11) = "#DEFINE GMB" THEN
      IF INSTR(ln, "GMB_SC_SCENE_") > 0 THEN
        nm = FirstWord(MID$(ln, INSTR(ln, "GMB_SC_SCENE_") + 13))
        DO WHILE LEN(nm) > 0
          s = RIGHT$(nm, 1)
          IF s = " " OR s = CHR$(13) OR s = CHR$(9) THEN
            nm = LEFT$(nm, LEN(nm) - 1)
          ELSE
            EXIT DO
          END IF
        LOOP
        found = 0
        FOR j = 1 TO g_ncmd
          IF g_cmdv(j) = nm THEN found = 1
        NEXT j
        ' varianti di forma: stesso verbo, argomenti diversi (trecce esplicite)
        IF nm = "LAMP_SPOT" OR nm = "OBJECT_FLAGS" OR nm = "VERTEX_N" OR nm = "POSEBONE_TRS" OR nm = "ANIM_TRS" THEN found = 1
        ' P8/M-LINE: LINE_O è la forma con l'oggetto esplicito dello stesso verbo LINE.
        IF nm = "LINE_O" THEN found = 1
        IF nm = "ZONE" THEN found = 1
        IF nm = "PLAYER" THEN found = 1
        IF nm = "MOVE" THEN found = 1
        IF nm = "TURN" THEN found = 1
        IF nm = "LIFT" THEN found = 1
        IF found = 0 THEN
          CALL Miss("sys:" + nm, "syscall GMB_SC_SCENE_" + nm + " senza verbo nel tavolo del parser")
          IF g_lastgap THEN g_fail = g_fail + 1
        END IF
      END IF
    END IF
  NEXT i
END SUB

' ============================ main ============================

FUNCTION Main() AS INTEGER
  DIM i AS LONG, arg AS STRING, up AS LONG
  DIM repo AS STRING, p AS STRING, stale AS LONG

  repo = IO.CWD()
  FOR up = 1 TO 8
    IF DIREXISTS(repo + "/GMBasicSharp/common") AND DIREXISTS(repo + "/GMBasic/native") THEN EXIT FOR
    p = IO.PARENTDIR(repo)
    IF p = repo OR LEN(p) = 0 THEN EXIT FOR
    repo = p
  NEXT up
  IF NOT DIREXISTS(repo + "/GMBasicSharp/common") THEN
    PRINT "ERRORE: root del monorepo non trovata (cercata risalendo da "; IO.CWD(); ")"
    RETURN 2
  END IF
  g_root = repo

  i = 0
  DO WHILE i < COMMANDCOUNT()
    i = i + 1
    arg = COMMAND$(i)
    IF arg = "--quiet" THEN g_quiet = -1
    IF arg = "--no-baseline" THEN g_nobase = -1
  LOOP

  s_tk = LoadFile(g_root + "/GMBasic/native/gmb_compiler_c/frontend/include/gmb_tokenkind.h")
  s_parser = LoadFile(g_root + "/GMBasic/native/gmb_compiler_c/frontend/src/parser/gmb_parser_stmt_domain.c")
  s_emit = LoadFile(g_root + "/GMBasic/native/gmb_c99native/src/gmb_c99_emit_3d.c")
  s_sys = LoadFile(g_root + "/GMBasic/native/gmb_vm_c/gmb_syscall_codes.h")
  s_vmcore = LoadFile(g_root + "/GMBasic/native/gmb_vm_c/gmb_vm_core.c")
  s_vmbf = LoadFile(g_root + "/GMBasic/native/gmb_vm_c/gmb_builtin.c")
  s_csparse = LoadFile(g_root + "/GMBasicSharp/common/Parser/Parser.Stmt.Scene.cs")
  s_inc = LoadFile(g_root + "/shared/include/scene.inc")
  s_nslk = LoadFile(g_root + "/GMBasic/native/gmb_compiler_c/frontend/include/gmb_ns_lookup.h")
  s_fnlk = LoadFile(g_root + "/GMBasic/native/gmb_compiler_c/frontend/include/gmb_fn_lookup.h")
  s_bfc = LoadFile(g_root + "/GMBasic/native/gmb_bytecode/include/gmb_builtin_codes.h")
  s_rt = LoadDir("GMBasic/native/gmb_runtime_c/src", "gmb_scene_")

  IF LEN(s_parser) = 0 THEN
    PRINT "ERRORE: tavolo dei verbi SCENE non trovato (gmb_parser_stmt_domain.c)"
    RETURN 2
  END IF
  IF LEN(s_inc) = 0 THEN
    PRINT "ERRORE: contratto FFI delle letture non trovato (shared/include/scene.inc)"
    RETURN 2
  END IF
  IF LEN(s_tk) = 0 OR LEN(s_emit) = 0 OR LEN(s_sys) = 0 OR LEN(s_vmcore) = 0 THEN
    PRINT "ERRORE: manca una sorgente canonica (tokenkind/emitter/syscall/VM-C)"
    RETURN 2
  END IF
  ' Senza i lookup generati non si può dire se la catena builtin è raggiungibile: un
  ' `case` nell'emitter non prova che un programma ci arrivi. Meglio exit 2 che un check
  ' simbolico. Rigenerarli: tools/registry-export --all.
  IF LEN(s_nslk) = 0 OR LEN(s_fnlk) = 0 OR LEN(s_bfc) = 0 THEN
    PRINT "ERRORE: manca un lookup generato (gmb_ns_lookup.h / gmb_fn_lookup.h / gmb_builtin_codes.h)"
    RETURN 2
  END IF

  LoadSurface()
  CALL SetupBaseline()
  Corpus()
  s_guide = LoadFile(g_root + "/Guide/utente/SCENE-Guida-Utente.md")
  LoadLines(s_guide, 2)

  IF g_quiet = 0 THEN
    PRINT "# Censimento superficie SCENE  (root="; g_root; ")"
    PRINT "Comandi attesi (tavolo verbi): "; g_ncmd; " | letture attese (FFI scene.inc): "; g_nrd
    PRINT ""
    PRINT "## Comandi"
  END IF
  FOR i = 1 TO g_ncmd
    CmdRow(i)
  NEXT i
  IF g_quiet = 0 THEN
    PRINT ""
    PRINT "## Letture"
  END IF
  FOR i = 1 TO g_nrd
    RdRow(i)
  NEXT i
  IF g_quiet = 0 AND g_ninert > 0 THEN
    PRINT "  (TK=inerte: "; g_ninert; " letture con l'enum dichiarato ma nessun lookup generato che lo produca — la gamba reale è l'FFI)"
  END IF

  DriftTokens()
  DriftSyscalls()

  IF g_quiet = 0 OR g_nmiss > 0 THEN
    PRINT ""
    PRINT "## Lacune nuove ("; g_nmiss; ")"
    IF g_nmiss = 0 THEN PRINT "  nessuna"
    FOR i = 1 TO g_nmiss
      PRINT "  - "; g_miss(i)
    NEXT i
  END IF
  IF g_quiet = 0 THEN
    PRINT "  (soppresse dalla baseline: "; g_basehit; ")"
  END IF

  PRINT ""
  PRINT "SCENE-CENSUS comandi="; g_ncmd; " letture="; g_nrd; " inerte="; g_ninert; " lacune="; g_nmiss; " baseline="; g_basehit; " warn="; g_warn; " exit="; IIF(g_fail > 0, 1, 0)
  IF g_quiet = 0 AND g_nobase = 0 THEN
    ' Voci di baseline che non sono più lacune: vanno tolte dalla lista (solo informativo).
    stale = 0
    FOR i = 1 TO g_nbase
      IF g_baseused(i) = 0 THEN stale = stale + 1
    NEXT i
    IF stale > 0 THEN PRINT "  baseline da aggiornare: "; stale; " voce/i non più in lacuna"
  END IF
  IF g_fail > 0 THEN RETURN 1
  RETURN 0
END FUNCTION
