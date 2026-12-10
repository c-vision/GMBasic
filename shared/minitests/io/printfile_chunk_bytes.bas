' MiniTest PRINT # — BYTE del file sul pipeline 100% C (`gmbchunk` + `gmb_vm_host`).
'
' Il caso gemello `io/printfile_line_endings.bas` verifica le quattro gambe normali
' (IL, PCode, VM/C, C99Native) e rilegge i byte con `GET #`. Quel `GET #` non esiste
' ancora nel compilatore C (`gmbchunk`): là il test si fermerebbe prima della verifica.
' Questo file isola i byte di `PRINT #` su file SEPARATI e li DICHIARA nella riga
' `' CHUNK-BYTES: <path> <byte> ...`, letta da `tools/sh/check_chunk_printfile.sh`
' (che compila con `gmbchunk`, esegue con `gmb_vm_host` e confronta con `od`).
' Così una divergenza della pipeline C (`OPEN` no-op, `PRINT #` con un handle JSON,
' separatori ignorati, chunk con versione vecchia) diventa un gate ROSSO, non un silenzio.
'
' EXPECT: one= 3:  65  66  10|comma= 16:  65  32  32  32  32  32  32  32  32  32  32  32  32  32  66  10|chr1= 4:  65  1  66  10|hold= 16:  65  66  67  32  32  32  32  32  32  32  32  32  32  32  68  10|num= 3:  52  50  10
' CHUNK-BYTES: /tmp/gmb_mt_pfchunk_one.txt 65 66 10
' CHUNK-BYTES: /tmp/gmb_mt_pfchunk_comma.txt 65 32 32 32 32 32 32 32 32 32 32 32 32 32 66 10
' CHUNK-BYTES: /tmp/gmb_mt_pfchunk_chr1.txt 65 1 66 10
' CHUNK-BYTES: /tmp/gmb_mt_pfchunk_hold.txt 65 66 67 32 32 32 32 32 32 32 32 32 32 32 68 10
' CHUNK-BYTES: /tmp/gmb_mt_pfchunk_num.txt 52 50 10
IMPORT IO

' Stampa "<tag>= <lunghezza>: <byte 0> <byte 1> ..." del file appena scritto.
SUB DumpBytes(P AS STRING, tag AS STRING)
  DIM h AS INTEGER
  OPEN P FOR BINARY AS #9
  DIM N AS INTEGER
  N = IO.LOF(9)
  DIM B(80) AS BYTE
  GET #9, , B
  DIM i AS INTEGER
  DIM line AS STRING
  line = tag + "=" + STR$(N) + ":"
  FOR i = 0 TO N - 1
    line = line + CHR$(32) + STR$(B(i))
  NEXT i
  PRINT line
  CLOSE #9
END SUB

SUB Main()
  ON ERROR RESUME NEXT
  KILL "/tmp/gmb_mt_pfchunk_one.txt"
  KILL "/tmp/gmb_mt_pfchunk_comma.txt"
  KILL "/tmp/gmb_mt_pfchunk_chr1.txt"
  KILL "/tmp/gmb_mt_pfchunk_hold.txt"
  KILL "/tmp/gmb_mt_pfchunk_num.txt"
  ON ERROR GOTO 0

  DIM P AS STRING

  ' una riga semplice: testo + LF
  P = "/tmp/gmb_mt_pfchunk_one.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "AB"
  CLOSE #1

  ' ',' fra argomenti: SPAZI fino alla zona di 14 colonne ("A" = 1 → 13 spazi)
  P = "/tmp/gmb_mt_pfchunk_comma.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "A", "B"
  CLOSE #1

  ' un VERO CHR$(1) nei dati: resta il byte 1 nel file (il tag di tipo sta FUORI dai dati)
  P = "/tmp/gmb_mt_pfchunk_chr1.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "A" + CHR$(1) + "B"
  CLOSE #1

  ' print_hold: ';' finale = nessun a capo, e la riga continua sulla stessa colonna
  P = "/tmp/gmb_mt_pfchunk_hold.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "AB";
  PRINT #1, "C", "D"
  CLOSE #1

  ' numero: niente padding di colonna nel file
  P = "/tmp/gmb_mt_pfchunk_num.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, 42
  CLOSE #1

  ' Dump per le quattro gambe normali (sul pipeline C `GET #` non esiste ancora:
  ' lì i byte li controlla tools/sh/check_chunk_printfile.sh).
  DumpBytes("/tmp/gmb_mt_pfchunk_one.txt", "one")
  DumpBytes("/tmp/gmb_mt_pfchunk_comma.txt", "comma")
  DumpBytes("/tmp/gmb_mt_pfchunk_chr1.txt", "chr1")
  DumpBytes("/tmp/gmb_mt_pfchunk_hold.txt", "hold")
  DumpBytes("/tmp/gmb_mt_pfchunk_num.txt", "num")

  KILL "/tmp/gmb_mt_pfchunk_one.txt"
  KILL "/tmp/gmb_mt_pfchunk_comma.txt"
  KILL "/tmp/gmb_mt_pfchunk_chr1.txt"
  KILL "/tmp/gmb_mt_pfchunk_hold.txt"
  KILL "/tmp/gmb_mt_pfchunk_num.txt"
END SUB
