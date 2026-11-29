' obj2gmbscene.bas — convertitore OBJ → documento `gmb-3d` v1 `kind:"mesh"` (Piano-Motore-3D, P8).
'
' PERCHÉ ESISTE. Il formato ha UN solo schema (specifica §12.1): `kind:"sectors"` (i mondi del
' gioco, caricati da `WORLD LOAD`) e `kind:"mesh"` (le geometrie, che il runtime non carica ancora:
' è il gap dichiarato `SCENE LOAD obj|glb` del piano). Questo tool produce i documenti mesh da un
' OBJ testuale, così l'asset non si scrive a mano e la geometria ha una fonte sola.
'
' COSA LEGGE (subset OBJ documentato): `v x y z`, `vt u v`, facce `f` nelle forme `v`, `v/vt`,
' `v//vn`, `v/vt/vn`, con indici positivi o negativi (relativi), poligoni con più di tre vertici
' (triangolazione a VENTAGLIO), gruppi `o`/`g`/`usemtl` (un oggetto per gruppo). Ignorati: normali
' `vn` (il loader le ricava), materiali `.mtl`, curve, superfici, punti, linee.
'
' COSA SCRIVE. Geometria in forma PIATTA, indici estraibili uno a uno:
'
'   { "format": "gmb-3d", "version": 1, "kind": "mesh", "generator": "obj2gmbscene",
'     "counts": { "objects": 1, "vertices": 24, "triangles": 12, "polygons": 6 },
'     "objects": [ { "name": "cube", "color": [200,200,210],
'                    "vertexStart": 0, "vertexCount": 24, "triStart": 0, "triCount": 12 } ],
'     "vertices": [ x,y,z,u,v, … ],      ' 5 numeri per vertice, UV 0 se l'angolo non ha `vt`
'     "tris": [ a,b,c, … ] }             ' 3 indici 0-based per triangolo
'
' Un vertice è un ANGOLO UNICO (v/vt): due facce che condividono la posizione ma non la UV hanno
' due vertici — è la semantica OBJ, non una scelta.
'
' NOTA DI IMPLEMENTAZIONE: in questo runtime `REDIM` AZZERA l'array (verificato: 42 → 0), quindi
' gli array si dimensionano UNA volta con il conteggio della prima passata e poi si riempiono.
'
' `--check FILE` rilegge un documento mesh e ne verifica la coerenza: busta (format/version/kind),
' `counts` uguali alla lunghezza REALE degli array piatti, indici dentro `0..vertices-1`. Usa lo
' stesso `JSON.PARSE` del runtime: un solo validatore della forma mesh, e `check_3d_assets.sh` lo
' chiama per ogni `.gmbscene` di tipo mesh.
'
' Uso (percorsi RELATIVI alla cartella del programma: il runner fa `cd` lì, quindi da una shell
' nel repo si passa `"$(pwd)/…"`, oppure un percorso assoluto):
'   tools/sh/gmb_c99native_run.sh tools/basic/obj2gmbscene.bas conv -- "$(pwd)/in.obj" ["$(pwd)/out.gmbscene"] [--quiet]
'   tools/sh/gmb_c99native_run.sh tools/basic/obj2gmbscene.bas chk  -- --check "$(pwd)/file.gmbscene" [--quiet]
'   tools/sh/gmb_c99native_run.sh tools/basic/obj2gmbscene.bas self -- --selftest
'
' Exit: 0 = fatto/valido · 1 = OBJ o documento non valido (il perché su stdout) · 2 = uso.
IMPORT IO

' ── input OBJ: posizioni e UV, indice 0-based ───────────────────────────────────────────────
DIM g_npos AS LONG
DIM g_px(1) AS DOUBLE
DIM g_py(1) AS DOUBLE
DIM g_pz(1) AS DOUBLE
DIM g_nuv AS LONG
DIM g_tu(1) AS DOUBLE
DIM g_tv(1) AS DOUBLE

' ── uscita: vertici unici (angoli v/vt), triangoli piatti, oggetti ─────────────────────────
DIM g_nv AS LONG
DIM g_vx(1) AS DOUBLE
DIM g_vy(1) AS DOUBLE
DIM g_vz(1) AS DOUBLE
DIM g_vu(1) AS DOUBLE
DIM g_vv(1) AS DOUBLE
DIM g_nt AS LONG
DIM g_tri(1) AS LONG
DIM g_nobj AS LONG
DIM g_oname(1) AS STRING
DIM g_otri0(1) AS LONG
DIM g_otrin(1) AS LONG
DIM g_npoly AS LONG

' ── tabella hash aperta: chiave "vi/ti" → indice del vertice unico ─────────────────────────
DIM g_hkey(1) AS STRING
DIM g_hval(1) AS LONG
DIM g_hsize AS LONG

DIM g_quiet AS LONG
DIM g_err AS STRING

SUB Fail(msg AS STRING)
  IF LEN(g_err) = 0 THEN g_err = msg
END SUB

FUNCTION TrimS(s AS STRING) AS STRING
  DIM a AS LONG, b AS LONG
  a = 1 : b = LEN(s)
  DO WHILE a <= b
    IF MID$(s, a, 1) <> " " AND MID$(s, a, 1) <> CHR$(9) THEN EXIT DO
    a = a + 1
  LOOP
  DO WHILE b >= a
    IF MID$(s, b, 1) <> " " AND MID$(s, b, 1) <> CHR$(9) THEN EXIT DO
    b = b - 1
  LOOP
  IF b < a THEN RETURN ""
  RETURN MID$(s, a, b - a + 1)
END FUNCTION

FUNCTION NumS(x AS DOUBLE) AS STRING
  DIM s AS STRING
  s = LTRIM$(STR$(x))
  IF s = "-0" THEN s = "0"
  RETURN s
END FUNCTION

' `"` non si scrive "" dentro una stringa in questo runtime: il JSON si compone con CHR$(34).
FUNCTION Q(s AS STRING) AS STRING
  RETURN CHR$(34) + s + CHR$(34)
END FUNCTION

' Stringa JSON da un testo arbitrario (nome di un gruppo OBJ): virgolette e backslash escapati.
FUNCTION JStr(s AS STRING) AS STRING
  DIM i AS LONG, out AS STRING, ch AS STRING
  out = ""
  FOR i = 1 TO LEN(s)
    ch = MID$(s, i, 1)
    IF ch = CHR$(34) THEN
      out = out + CHR$(92) + CHR$(34)
    ELSEIF ch = CHR$(92) THEN
      out = out + CHR$(92) + CHR$(92)
    ELSEIF ASC(ch) < 32 THEN
      out = out + " "
    ELSE
      out = out + ch
    END IF
  NEXT i
  RETURN Q(out)
END FUNCTION

' Hash deterministico ed ESATTO in double: (h*31 + c) mod 1048573 (primo).
FUNCTION Hash32(s AS STRING) AS LONG
  DIM i AS LONG, h AS DOUBLE
  h = 7
  FOR i = 1 TO LEN(s)
    h = h * 31# + ASC(MID$(s, i, 1))
    h = h - INT(h / 1048573#) * 1048573#
  NEXT i
  RETURN INT(h)
END FUNCTION

SUB HashInit(n AS LONG)
  DIM i AS LONG, cap AS LONG
  cap = 1024
  DO WHILE cap < n * 2
    cap = cap * 2
  LOOP
  g_hsize = cap
  REDIM g_hkey(cap - 1)
  REDIM g_hval(cap - 1)
  FOR i = 0 TO cap - 1
    g_hkey(i) = ""
    g_hval(i) = -1
  NEXT i
END SUB

FUNCTION HashGet(key AS STRING) AS LONG
  DIM p AS LONG, guard AS LONG
  p = Hash32(key)
  IF p >= g_hsize THEN p = g_hsize - 1
  FOR guard = 0 TO g_hsize - 1
    IF g_hkey(p) = "" THEN RETURN -1
    IF g_hkey(p) = key THEN RETURN g_hval(p)
    p = p + 1
    IF p >= g_hsize THEN p = 0
  NEXT guard
  RETURN -1
END FUNCTION

SUB HashSet(key AS STRING, v AS LONG)
  DIM p AS LONG, guard AS LONG
  p = Hash32(key)
  IF p >= g_hsize THEN p = g_hsize - 1
  FOR guard = 0 TO g_hsize - 1
    IF g_hkey(p) = "" THEN
      g_hkey(p) = key
      g_hval(p) = v
      EXIT SUB
    END IF
    IF g_hkey(p) = key THEN
      g_hval(p) = v
      EXIT SUB
    END IF
    p = p + 1
    IF p >= g_hsize THEN p = 0
  NEXT guard
  Fail("tabella hash piena: mesh troppo densa per " + LTRIM$(STR$(g_hsize)) + " slot")
END SUB

' Indice OBJ (1-based, negativo = relativo alla fine) → 0-based; -1 se fuori range.
FUNCTION ObjIdx(raw AS LONG, total AS LONG) AS LONG
  DIM r AS LONG
  IF raw > 0 THEN
    r = raw - 1
  ELSEIF raw < 0 THEN
    r = total + raw
  ELSE
    RETURN -1
  END IF
  IF r < 0 OR r >= total THEN RETURN -1
  RETURN r
END FUNCTION

' Un angolo (posizione, eventuale UV) → indice del vertice unico, creandolo se serve.
FUNCTION VertexOf(vi AS LONG, ti AS LONG) AS LONG
  DIM key AS STRING, k AS LONG, n AS LONG
  key = LTRIM$(STR$(vi)) + "/" + LTRIM$(STR$(ti))
  k = HashGet(key)
  IF k >= 0 THEN RETURN k
  n = g_nv
  g_vx(n) = g_px(vi) : g_vy(n) = g_py(vi) : g_vz(n) = g_pz(vi)
  IF ti >= 0 THEN
    g_vu(n) = g_tu(ti) : g_vv(n) = g_tv(ti)
  ELSE
    g_vu(n) = 0 : g_vv(n) = 0
  END IF
  g_nv = n + 1
  HashSet(key, n)
  RETURN n
END FUNCTION

SUB AddTri(a AS LONG, b AS LONG, c AS LONG)
  DIM n AS LONG
  n = g_nt
  g_tri(n * 3) = a
  g_tri(n * 3 + 1) = b
  g_tri(n * 3 + 2) = c
  g_nt = n + 1
END SUB

SUB NewObject(name AS STRING)
  DIM n AS LONG
  n = g_nobj
  IF LEN(name) = 0 THEN name = "group" + LTRIM$(STR$(n + 1))
  g_oname(n) = name
  g_otri0(n) = g_nt
  g_otrin(n) = 0
  g_nobj = n + 1
END SUB

SUB CloseObject()
  IF g_nobj > 0 THEN g_otrin(g_nobj - 1) = g_nt - g_otri0(g_nobj - 1)
END SUB

' `v` / `vt` (le normali si ignorano per scelta, vedi testa)
SUB ParsePos(rest AS STRING)
  DIM f$() AS STRING, n AS LONG
  f$ = SPLIT(TrimS(rest), " ")
  n = g_npos
  IF UBOUND(f$) >= 0 THEN g_px(n) = VAL(f$(0))
  IF UBOUND(f$) >= 1 THEN g_py(n) = VAL(f$(1))
  IF UBOUND(f$) >= 2 THEN g_pz(n) = VAL(f$(2))
  g_npos = n + 1
END SUB

SUB ParseUV(rest AS STRING)
  DIM f$() AS STRING, n AS LONG
  f$ = SPLIT(TrimS(rest), " ")
  n = g_nuv
  IF UBOUND(f$) >= 0 THEN g_tu(n) = VAL(f$(0))
  IF UBOUND(f$) >= 1 THEN g_tv(n) = VAL(f$(1))
  g_nuv = n + 1
END SUB

' Una faccia `f`: angoli → vertici unici, poi triangolazione a ventaglio.
SUB Face(rest AS STRING)
  DIM parts$() AS STRING, i AS LONG, n AS LONG
  DIM idx(8192) AS LONG
  DIM tok AS STRING, vraw AS LONG, traw AS LONG, v AS LONG, slash AS LONG
  parts$ = SPLIT(TrimS(rest), " ")
  n = 0
  FOR i = 0 TO UBOUND(parts$)
    tok = TrimS(parts$(i))
    IF LEN(tok) > 0 THEN
      IF n >= 8192 THEN
        Fail("faccia con più di 8192 vertici")
        EXIT SUB
      END IF
      slash = INSTR(tok, "/")
      traw = 0
      IF slash > 0 THEN
        vraw = VAL(LEFT$(tok, slash - 1))
        tok = MID$(tok, slash + 1)
        slash = INSTR(tok, "/")
        IF slash > 0 THEN tok = LEFT$(tok, slash - 1)
        IF LEN(TrimS(tok)) > 0 THEN traw = VAL(TrimS(tok))
      ELSE
        vraw = VAL(tok)
      END IF
      v = ObjIdx(vraw, g_npos)
      IF v < 0 THEN
        Fail("faccia con indice di posizione fuori range: " + LTRIM$(STR$(vraw)))
        EXIT SUB
      END IF
      IF traw = 0 THEN
        idx(n) = VertexOf(v, -1)
      ELSE
        traw = ObjIdx(traw, g_nuv)
        IF traw < 0 THEN
          Fail("faccia con indice di UV fuori range")
          EXIT SUB
        END IF
        idx(n) = VertexOf(v, traw)
      END IF
      IF idx(n) < 0 OR LEN(g_err) > 0 THEN EXIT SUB
      n = n + 1
    END IF
  NEXT i
  IF n < 3 THEN
    Fail("faccia con meno di 3 vertici")
    EXIT SUB
  END IF
  g_npoly = g_npoly + 1
  FOR i = 1 TO n - 2
    AddTri(idx(0), idx(i), idx(i + 1))
  NEXT i
END SUB

' ── Emissione del documento ────────────────────────────────────────────────────────────────
FUNCTION BuildDoc() AS STRING
  DIM doc AS STRING, i AS LONG, j AS LONG, t AS LONG, c AS LONG
  DIM pal(7) AS STRING
  pal(0) = "[200,200,210]" : pal(1) = "[210,170,120]" : pal(2) = "[120,190,150]"
  pal(3) = "[150,160,220]" : pal(4) = "[220,150,170]" : pal(5) = "[190,190,120]"
  pal(6) = "[140,200,210]" : pal(7) = "[200,140,110]"

  doc = "{" + Q("format") + ":" + Q("gmb-3d")
  doc = doc + "," + Q("version") + ":1," + Q("kind") + ":" + Q("mesh") + "," + CHR$(10)
  doc = doc + "  " + Q("generator") + ":" + Q("obj2gmbscene") + "," + CHR$(10)
  doc = doc + "  " + Q("counts") + ": { " + Q("objects") + ":" + LTRIM$(STR$(g_nobj))
  doc = doc + ", " + Q("vertices") + ":" + LTRIM$(STR$(g_nv))
  doc = doc + ", " + Q("triangles") + ":" + LTRIM$(STR$(g_nt))
  doc = doc + ", " + Q("polygons") + ":" + LTRIM$(STR$(g_npoly)) + " }," + CHR$(10)
  doc = doc + "  " + Q("objects") + ": [" + CHR$(10)
  FOR j = 0 TO g_nobj - 1
    c = j - INT(j / 8) * 8
    doc = doc + "    { " + Q("name") + ":" + JStr(g_oname(j)) + ", " + Q("color") + ":" + pal(c)
    doc = doc + ", " + Q("vertexStart") + ":0, " + Q("vertexCount") + ":" + LTRIM$(STR$(g_nv))
    doc = doc + ", " + Q("triStart") + ":" + LTRIM$(STR$(g_otri0(j)))
    doc = doc + ", " + Q("triCount") + ":" + LTRIM$(STR$(g_otrin(j))) + " }"
    IF j < g_nobj - 1 THEN doc = doc + ","
    doc = doc + CHR$(10)
  NEXT j
  doc = doc + "  ]," + CHR$(10)
  doc = doc + "  " + Q("vertices") + ": ["
  FOR i = 0 TO g_nv - 1
    IF i > 0 THEN doc = doc + ", "
    doc = doc + NumS(g_vx(i)) + "," + NumS(g_vy(i)) + "," + NumS(g_vz(i))
    doc = doc + "," + NumS(g_vu(i)) + "," + NumS(g_vv(i))
  NEXT i
  doc = doc + "]," + CHR$(10)
  doc = doc + "  " + Q("tris") + ": ["
  FOR t = 0 TO g_nt - 1
    IF t > 0 THEN doc = doc + ", "
    doc = doc + LTRIM$(STR$(g_tri(t * 3))) + "," + LTRIM$(STR$(g_tri(t * 3 + 1)))
    doc = doc + "," + LTRIM$(STR$(g_tri(t * 3 + 2)))
  NEXT t
  doc = doc + "]" + CHR$(10) + "}" + CHR$(10)
  RETURN doc
END FUNCTION

' Quanti angoli ha una faccia `f` (solo conteggio, passata 1).
FUNCTION FaceCorners(rest AS STRING) AS LONG
  DIM parts$() AS STRING, i AS LONG, n AS LONG
  parts$ = SPLIT(TrimS(rest), " ")
  n = 0
  FOR i = 0 TO UBOUND(parts$)
    IF LEN(TrimS(parts$(i))) > 0 THEN n = n + 1
  NEXT i
  RETURN n
END FUNCTION

' ── Conversione ────────────────────────────────────────────────────────────────────────────
FUNCTION Convert(srcPath AS STRING, outPath AS STRING) AS INTEGER
  DIM txt AS STRING, lines$() AS STRING
  DIM i AS LONG, p AS LONG, npos AS LONG, nuv AS LONG, ncor AS LONG, ntri AS LONG, nobj AS LONG
  DIM i2 AS LONG
  DIM ln AS STRING, word AS STRING, rest AS STRING
  DIM doc AS STRING, h AS LONG

  IF NOT FILEEXISTS(srcPath) THEN
    PRINT "obj2gmbscene: ERR input assente: "; srcPath; " (cwd: "; IO.CWD(); ")"
    RETURN 1
  END IF
  txt = IO.READFILE(srcPath)
  IF LEN(txt) = 0 THEN
    PRINT "obj2gmbscene: ERR input vuoto: "; srcPath
    RETURN 1
  END IF
  lines$ = SPLIT(txt, CHR$(10))

  ' ── passata 1: conteggi (gli array si dimensionano UNA volta sola, vedi nota in testa) ──
  npos = 0 : nuv = 0 : ncor = 0 : ntri = 0 : nobj = 1
  FOR i = 0 TO UBOUND(lines$)
    ln = TrimS(lines$(i))
    IF LEN(ln) > 0 AND LEFT$(ln, 1) <> "#" THEN
      p = INSTR(ln, " ")
      IF p = 0 THEN
        word = ln : rest = ""
      ELSE
        word = LEFT$(ln, p - 1) : rest = TrimS(MID$(ln, p + 1))
      END IF
      IF word = "v" THEN
        npos = npos + 1
      ELSEIF word = "vt" THEN
        nuv = nuv + 1
      ELSEIF word = "f" THEN
        i2 = FaceCorners(rest)
        IF i2 >= 3 THEN
          ncor = ncor + i2
          ntri = ntri + (i2 - 2)
        END IF
      ELSEIF word = "o" OR word = "g" OR word = "usemtl" THEN
        nobj = nobj + 1
      END IF
    END IF
  NEXT i
  IF npos = 0 THEN
    PRINT "obj2gmbscene: ERR nessun vertice `v` in "; srcPath
    RETURN 1
  END IF
  IF ntri = 0 THEN
    PRINT "obj2gmbscene: ERR nessuna faccia triangolabile in "; srcPath
    RETURN 1
  END IF
  IF nuv = 0 THEN nuv = 1

  g_npos = 0 : g_nuv = 0 : g_nv = 0 : g_nt = 0 : g_nobj = 0 : g_npoly = 0
  REDIM g_px(npos - 1) : REDIM g_py(npos - 1) : REDIM g_pz(npos - 1)
  REDIM g_tu(nuv - 1) : REDIM g_tv(nuv - 1)
  REDIM g_vx(ncor - 1) : REDIM g_vy(ncor - 1) : REDIM g_vz(ncor - 1)
  REDIM g_vu(ncor - 1) : REDIM g_vv(ncor - 1)
  REDIM g_tri(ntri * 3 - 1)
  REDIM g_oname(nobj - 1) : REDIM g_otri0(nobj - 1) : REDIM g_otrin(nobj - 1)
  HashInit(ncor + 64)
  NewObject("default")

  FOR i = 0 TO UBOUND(lines$)
    ln = TrimS(lines$(i))
    IF LEN(ln) > 0 AND LEFT$(ln, 1) <> "#" THEN
      p = INSTR(ln, " ")
      IF p = 0 THEN
        word = ln : rest = ""
      ELSE
        word = LEFT$(ln, p - 1) : rest = TrimS(MID$(ln, p + 1))
      END IF
      IF word = "v" THEN
        ParsePos(rest)
      ELSEIF word = "vt" THEN
        ParseUV(rest)
      ELSEIF word = "f" THEN
        Face(rest)
        IF g_nobj > 0 THEN g_otrin(g_nobj - 1) = g_nt - g_otri0(g_nobj - 1)
      ELSEIF word = "o" OR word = "g" OR word = "usemtl" THEN
        IF LEN(g_err) > 0 THEN EXIT FOR
        ' Un gruppo dichiarato PRIMA di qualunque faccia rinomina l'oggetto corrente (è il caso
        ' `o nome` seguito da `usemtl nome`: un solo oggetto, non due); dopo delle facce ne apre
        ' uno nuovo.
        IF g_nt > g_otri0(g_nobj - 1) THEN
          CloseObject()
          NewObject(rest)
          g_otrin(g_nobj - 1) = 0
        ELSEIF LEN(TrimS(rest)) > 0 THEN
          g_oname(g_nobj - 1) = TrimS(rest)
        END IF
      END IF
      IF LEN(g_err) > 0 THEN EXIT FOR
    END IF
  NEXT i
  CloseObject()

  IF LEN(g_err) > 0 THEN
    PRINT "obj2gmbscene: ERR "; g_err
    RETURN 1
  END IF
  IF g_nv = 0 OR g_nt = 0 THEN
    PRINT "obj2gmbscene: ERR geometria vuota (vertici="; g_nv; " triangoli="; g_nt; ")"
    RETURN 1
  END IF

  doc = BuildDoc()
  h = IO.FCREATE(outPath)
  IF h = 0 THEN
    PRINT "obj2gmbscene: ERR non riesco a scrivere "; outPath
    RETURN 1
  END IF
  IO.FWRITE(h, doc)
  IO.FCLOSE(h)

  IF g_quiet = 0 THEN
    PRINT "obj2gmbscene: "; srcPath; " -> "; outPath
    PRINT "  oggetti="; g_nobj; " vertici="; g_nv; " triangoli="; g_nt; " poligoni="; g_npoly
  END IF
  RETURN 0
END FUNCTION

' ── --check: busta + coerenza counts ↔ array piatti ──────────────────────────────────────
FUNCTION CheckDoc(path AS STRING) AS INTEGER
  DIM txt AS STRING, doc AS JSON
  DIM vq AS LONG, tq AS LONG, oq AS LONG, i AS LONG, n AS LONG, bad AS LONG
  DIM kind AS STRING

  IF NOT FILEEXISTS(path) THEN
    PRINT "obj2gmbscene: ERR documento assente: "; path; " (cwd: "; IO.CWD(); ")"
    RETURN 1
  END IF
  txt = IO.READFILE(path)
  IF LEN(txt) = 0 THEN
    PRINT "obj2gmbscene: ERR documento vuoto: "; path
    RETURN 1
  END IF
  doc = JSON.PARSE(txt)
  IF JSON.EXTRACT(doc, "format") <> "gmb-3d" THEN
    PRINT "obj2gmbscene: ERR "; path; ": format atteso " + Q("gmb-3d")
    RETURN 1
  END IF
  IF JSON.EXTRACT(doc, "version") <> "1" THEN
    PRINT "obj2gmbscene: ERR "; path; ": version attesa 1, trovata "; JSON.EXTRACT(doc, "version")
    RETURN 1
  END IF
  kind = JSON.EXTRACT(doc, "kind")
  IF kind <> "mesh" THEN
    PRINT "obj2gmbscene: ERR "; path; ": kind atteso " + Q("mesh") + ", trovato " + Q(kind)
    RETURN 1
  END IF
  vq = VAL(JSON.EXTRACT(doc.counts, "vertices"))
  tq = VAL(JSON.EXTRACT(doc.counts, "triangles"))
  oq = VAL(JSON.EXTRACT(doc.counts, "objects"))
  IF vq <= 0 OR tq <= 0 OR oq <= 0 THEN
    PRINT "obj2gmbscene: ERR "; path; ": counts mancanti o non positivi"
    RETURN 1
  END IF
  IF LEN(JSON.EXTRACT(doc, "vertices[" + LTRIM$(STR$(vq * 5 - 1)) + "]")) = 0 THEN
    PRINT "obj2gmbscene: ERR "; path; ": counts.vertices="; vq; " ma l'array è più corto"
    RETURN 1
  END IF
  IF LEN(JSON.EXTRACT(doc, "vertices[" + LTRIM$(STR$(vq * 5)) + "]")) > 0 THEN
    PRINT "obj2gmbscene: ERR "; path; ": array vertices più lungo dei "; vq; " vertici dichiarati"
    RETURN 1
  END IF
  IF LEN(JSON.EXTRACT(doc, "tris[" + LTRIM$(STR$(tq * 3 - 1)) + "]")) = 0 THEN
    PRINT "obj2gmbscene: ERR "; path; ": counts.triangles="; tq; " ma l'array tris è più corto"
    RETURN 1
  END IF
  IF LEN(JSON.EXTRACT(doc, "objects[" + LTRIM$(STR$(oq - 1)) + "].triStart")) = 0 THEN
    PRINT "obj2gmbscene: ERR "; path; ": counts.objects="; oq; " ma l'array objects è più corto"
    RETURN 1
  END IF
  bad = 0
  FOR i = 0 TO tq * 3 - 1
    n = VAL(JSON.EXTRACT(doc, "tris[" + LTRIM$(STR$(i)) + "]"))
    IF n < 0 OR n >= vq THEN bad = bad + 1
  NEXT i
  IF bad > 0 THEN
    PRINT "obj2gmbscene: ERR "; path; ": "; bad; " indici di triangolo fuori da 0.."; vq - 1
    RETURN 1
  END IF
  IF g_quiet = 0 THEN
    PRINT "obj2gmbscene: "; path; " ok (oggetti="; oq; " vertici="; vq; " triangoli="; tq; ")"
  END IF
  RETURN 0
END FUNCTION

' ── --selftest: un OBJ scritto qui, convertito e riletto (nessun file esterno) ────────────
FUNCTION SelfTest() AS INTEGER
  DIM tmpDir AS STRING, objPath AS STRING, outPath AS STRING
  DIM obj AS STRING, h AS LONG, rc AS INTEGER
  tmpDir = IO.GETTEMPDIR()
  IF RIGHT$(tmpDir, 1) = "/" THEN tmpDir = LEFT$(tmpDir, LEN(tmpDir) - 1)
  objPath = tmpDir + "/obj2gmbscene_selftest.obj"
  outPath = tmpDir + "/obj2gmbscene_selftest.gmbscene"
  obj = "# un quad in un solo `f`: 4 vertici, 1 poligono, 2 triangoli" + CHR$(10)
  obj = obj + "v 0 0 0" + CHR$(10) + "v 1 0 0" + CHR$(10)
  obj = obj + "v 1 0 1" + CHR$(10) + "v 0 0 1" + CHR$(10)
  obj = obj + "vt 0 0" + CHR$(10) + "vt 1 0" + CHR$(10)
  obj = obj + "vt 1 1" + CHR$(10) + "vt 0 1" + CHR$(10)
  obj = obj + "f 1/1 2/2 3/3 4/4" + CHR$(10)
  h = IO.FCREATE(objPath)
  IO.FWRITE(h, obj)
  IO.FCLOSE(h)
  rc = Convert(objPath, outPath)
  IF rc <> 0 THEN RETURN rc
  IF g_nv <> 4 OR g_nt <> 2 OR g_npoly <> 1 THEN
    PRINT "obj2gmbscene: ERR selftest: attesi 4 vertici / 2 triangoli / 1 poligono, letti "
    PRINT "  "; g_nv; "/"; g_nt; "/"; g_npoly
    RETURN 1
  END IF
  rc = CheckDoc(outPath)
  IF rc <> 0 THEN RETURN rc
  PRINT "obj2gmbscene: selftest ok (4 vertici, 2 triangoli da 1 quad, --check verde)"
  RETURN 0
END FUNCTION

' ── main ──────────────────────────────────────────────────────────────────────────────────
FUNCTION Main() AS INTEGER
  DIM i AS LONG, arg AS STRING, srcPath AS STRING, outPath AS STRING
  DIM mode AS STRING, chk AS STRING

  i = 0
  DO WHILE i < COMMANDCOUNT()
    i = i + 1
    arg = COMMAND$(i)
    IF arg = "--quiet" THEN
      g_quiet = -1
    ELSEIF arg = "--selftest" THEN
      mode = "self"
    ELSEIF arg = "--check" THEN
      mode = "check"
      IF i < COMMANDCOUNT() THEN
        i = i + 1
        chk = COMMAND$(i)
      END IF
    ELSEIF LEFT$(arg, 1) = "-" THEN
      PRINT "obj2gmbscene: opzione non riconosciuta: "; arg
      RETURN 2
    ELSEIF LEN(srcPath) = 0 THEN
      srcPath = arg
    ELSEIF LEN(outPath) = 0 THEN
      outPath = arg
    END IF
  LOOP

  IF mode = "self" THEN RETURN SelfTest()
  IF mode = "check" THEN
    IF LEN(chk) = 0 THEN
      PRINT "obj2gmbscene: --check richiede un file"
      RETURN 2
    END IF
    RETURN CheckDoc(chk)
  END IF
  IF LEN(srcPath) = 0 THEN
    PRINT "uso: obj2gmbscene <in.obj> [out.gmbscene] [--quiet] | --check <file> | --selftest"
    RETURN 2
  END IF
  IF LEN(outPath) = 0 THEN
    outPath = srcPath
    i = LEN(outPath)
    DO WHILE i > 1
      IF MID$(outPath, i, 1) = "." THEN
        outPath = LEFT$(outPath, i - 1)
        EXIT DO
      END IF
      i = i - 1
    LOOP
    outPath = outPath + ".gmbscene"
  END IF
  RETURN Convert(srcPath, outPath)
END FUNCTION
