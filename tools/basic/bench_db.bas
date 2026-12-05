' Benchmark ISAM / SPEED su un carico identico a quello di DuckDB.
' Uso:  bench_db <righe> <lookup>
'   N righe: k = FORMAT(i,"000000000000"), v = i, cat = i MOD 100
' Orologio: TI() = millisecondi dalla mezzanotte (parità 4 gambe; TIMER non è
' nella superficie del linguaggio). Ogni blocco è cronometrato attorno all'API.
' Stampa righe "BENCH <op> <ms> [extra]" parserizzate da tools/sh/bench_db_vs_duckdb.sh.
' Gli artefatti (database) vivono in tools/basic/bin/bench (mai nella radice, §9).
IMPORT IO
IMPORT ISAM
IMPORT SPEED

TYPE Riga
  K AS STRING * 12
  V AS LONG
  CAT AS LONG
END TYPE

TYPE Somma
  S AS DOUBLE
END TYPE

TYPE Gruppo
  CAT AS LONG
  S AS DOUBLE
END TYPE

SUB Main()
  DIM n AS LONG = VAL(COMMAND(1))
  IF n <= 0 THEN n = 20000
  IF n > 2000000 THEN n = 2000000
  DIM lookups AS LONG = VAL(COMMAND(2))
  IF lookups <= 0 THEN lookups = 1000
  DIM W AS STRING = PROJECTFOLDER() + "/bin/bench"
  ON ERROR RESUME NEXT
  RMDIR W, TRUE
  ON ERROR GOTO 0
  MKDIR W

  DIM t0 AS LONG
  DIM r AS Riga
  DIM batch AS LIST OF Riga
  DIM nb AS LONG
  DIM done AS LONG
  DIM key AS STRING
  DIM hit AS LONG
  DIM tot AS DOUBLE

  PRINT "BENCH rows " + CONVERSIONS.CSTR(n) + " lookups " + CONVERSIONS.CSTR(lookups)

  ' ─── ISAM ────────────────────────────────────────────────────────────────────
  t0 = TI()
  ISAM OPEN W + "/bench.isdb" OF Riga ALIAS IZ INDEXED BY K
  FOR i = 1 TO n
    r.K = FORMAT(i, "000000000000")
    r.V = i
    r.CAT = i MOD 100
    ISAM APPEND IZ, r
  NEXT
  PRINT "BENCH isam_insert_ms " + CONVERSIONS.CSTR(TI() - t0)

  t0 = TI()
  tot = 0
  ISAM GO IZ, TOP
  WHILE NOT ISAM.EOF(IZ)
    ISAM GET IZ, r
    tot = tot + r.V
    ISAM SKIP IZ
  WEND
  PRINT "BENCH isam_scan_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + FORMAT(tot, "0")

  t0 = TI()
  hit = 0
  FOR i = 1 TO lookups
    key = FORMAT(((i * 7919) MOD n) + 1, "000000000000")
    ISAM SEEK IZ, key
    IF ISAM.FOUND() THEN hit = hit + 1
  NEXT
  PRINT "BENCH isam_lookup_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + CONVERSIONS.CSTR(hit)
  ISAM CLOSE IZ

  ' ─── ISAM bulk load (APPENDMANY, 500 record per chiamata) ──────────────────
  ' Stesso carico, ma col percorso a blocchi: 500 UDT in una LIST e UNA chiamata
  ' gmb_db_isam_append_many → Engine_AppendMany (bulk tree insert).
  t0 = TI()
  ISAM OPEN W + "/bench_bulk.isdb" OF Riga ALIAS BZ INDEXED BY K
  batch = NEW LIST OF Riga {}
  done = 0
  FOR i = 1 TO n
    ' `DIM` NEL corpo del ciclo: la LISTA conserva il RIFERIMENTO all'oggetto, quindi
    ' riusare una sola variabile dichiarata fuori dal ciclo riempirebbe il lotto con 500
    ' copie dello stesso record (chiavi duplicate → insert rifiutato).
    DIM rb AS Riga
    rb.K = FORMAT(i, "000000000000")
    rb.V = i
    rb.CAT = i MOD 100
    batch.Add(rb)
    IF batch.Count() >= 500 THEN
      nb = ISAM.APPENDMANY(BZ, batch)
      done = done + nb
      batch = NEW LIST OF Riga {}
    END IF
  NEXT
  IF batch.Count() > 0 THEN
    nb = ISAM.APPENDMANY(BZ, batch)
    done = done + nb
  END IF
  PRINT "BENCH isam_bulkload_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + CONVERSIONS.CSTR(done)
  ISAM CLOSE BZ

  ' ─── SPEED (stesso carico, record JSON) ─────────────────────────────────────
  ' (a) durabilità DEFAULT (Full: commit per operazione, caso peggiore)
  t0 = TI()
  SPEED OPEN W + "/bench_spd" ALIAS D
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY K
  FOR i = 1 TO n
    r.K = FORMAT(i, "000000000000")
    r.V = i
    r.CAT = i MOD 100
    SPEED PUT T, r
  NEXT
  DIM fl AS BIT
  fl = SPEED.FLUSHDURABILITY("D")
  PRINT "BENCH speed_insert_ms " + CONVERSIONS.CSTR(TI() - t0)
  SPEED CLOSE DATABASES

  ' (b) durabilità Buffered: il percorso di carico consigliato
  t0 = TI()
  SPEED OPEN W + "/bench_spd_buf" ALIAS D
  DIM dm AS STRING
  dm = SPEED.SETDURABILITY("Buffered")
  SPEED USE "T" FROM D OF Riga ALIAS T INDEXED BY K
  FOR i = 1 TO n
    r.K = FORMAT(i, "000000000000")
    r.V = i
    r.CAT = i MOD 100
    SPEED PUT T, r
  NEXT
  fl = SPEED.FLUSHDURABILITY("D")
  PRINT "BENCH speed_insert_buf_ms " + CONVERSIONS.CSTR(TI() - t0)

  DIM sm() AS Somma
  t0 = TI()
  SPEED SELECT SUM(T.V) AS S INTO sm() OF Somma FROM T
  PRINT "BENCH speed_sum_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + FORMAT(sm(0).S, "0")

  DIM gr() AS Gruppo
  t0 = TI()
  SPEED SELECT T.CAT AS CAT, SUM(T.V) AS S INTO gr() OF Gruppo FROM T GROUP BY T.CAT
  DIM ng AS LONG = 0
  IF UBOUND(gr) >= 0 THEN ng = UBOUND(gr) + 1
  PRINT "BENCH speed_group_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + CONVERSIONS.CSTR(ng)

  t0 = TI()
  hit = 0
  FOR i = 1 TO lookups
    key = FORMAT(((i * 7919) MOD n) + 1, "000000000000")
    SPEED SEEK T, key
    r.V = 0
    SPEED GET T, r
    IF r.V > 0 THEN hit = hit + 1
  NEXT
  PRINT "BENCH speed_lookup_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + CONVERSIONS.CSTR(hit)

  DIM sel() AS Riga
  t0 = TI()
  SPEED SELECT T.K, T.V INTO sel() OF Riga FROM T WHERE T.V > 0
  DIM ns AS LONG = 0
  IF UBOUND(sel) >= 0 THEN ns = UBOUND(sel) + 1
  PRINT "BENCH speed_select_ms " + CONVERSIONS.CSTR(TI() - t0) + " " + CONVERSIONS.CSTR(ns)

  SPEED CLOSE DATABASES
END SUB
