' MiniTest WRITE # — BYTE del file sul pipeline 100% C (`gmbchunk` + `gmb_vm_host`).
'
' PERCHE'. `WRITE #` e `PRINT #` condividono l'handler della VM (`gmb_fo_16`), ma la forma
' WRITE # porta i valori NUDI: niente tag di tipo. Il difetto misurato era che il compilatore C
' emetteva la syscall 16 anche per WRITE #: il file usciva `alfa,beta 1.5`, senza virgolette e
' senza virgole, e `INPUT #` non lo rileggeva. I valori 0 e 1, se la VM li leggesse come tag,
' sparirebbero dai dati.
' I byte sono DICHIARATI nella riga `' CHUNK-BYTES: <path> <byte> ...`, letta da
' `tools/sh/check_chunk_printfile.sh` (compila con `gmbchunk`, esegue con `gmb_vm_host`,
' confronta con `od`).
'
' EXPECT: back=alfa,beta/ 1.5|wrq= 16:  34  97  108  102  97  44  98  101  116  97  34  44  49  46  53  10|wrs= 8:  34  120  34  44  34  121  34  10|wrz= 12:  70  65  76  83  69  44  34  122  34  44  49  10|wro= 7:  34  115  111  108  111  34  10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_q.txt 34 97 108 102 97 44 98 101 116 97 34 44 49 46 53 10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_s.txt 34 120 34 44 34 121 34 10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_z.txt 70 65 76 83 69 44 34 122 34 44 49 10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_o.txt 34 115 111 108 111 34 10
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
  KILL "/tmp/gmb_mt_wfchunk_q.txt"
  KILL "/tmp/gmb_mt_wfchunk_s.txt"
  KILL "/tmp/gmb_mt_wfchunk_z.txt"
  KILL "/tmp/gmb_mt_wfchunk_o.txt"
  ON ERROR GOTO 0

  DIM P AS STRING
  DIM s AS STRING
  DIM n AS INTEGER

  ' virgola DENTRO la stringa: resta nei dati, la stringa intera e' quotata
  P = "/tmp/gmb_mt_wfchunk_q.txt"
  OPEN P FOR OUTPUT AS #1
  WRITE #1, "alfa,beta", 1.5
  CLOSE #1

  ' due stringhe: ognuna quotata, separate da una virgola
  P = "/tmp/gmb_mt_wfchunk_s.txt"
  OPEN P FOR OUTPUT AS #1
  WRITE #1, "x", "y"
  CLOSE #1

  ' 0 e 1 sono DATI, non tag di tipo: nessuna virgola spuria. Il writer condiviso rende lo 0
  ' come FALSE (parità C99Native, gmb_csv_double) e l'1 come 1.
  P = "/tmp/gmb_mt_wfchunk_z.txt"
  OPEN P FOR OUTPUT AS #1
  WRITE #1, 0, "z", 1
  CLOSE #1

  ' un solo argomento: riga quotata + LF
  P = "/tmp/gmb_mt_wfchunk_o.txt"
  OPEN P FOR OUTPUT AS #1
  WRITE #1, "solo"
  CLOSE #1

  ' rilettura: un file scritto da WRITE # si rilegge con INPUT # (campi CSV quotati)
  OPEN "/tmp/gmb_mt_wfchunk_q.txt" FOR INPUT AS #2
  INPUT #2, s$, n
  PRINT "back="; s$; "/"; n
  CLOSE #2

  DumpBytes("/tmp/gmb_mt_wfchunk_q.txt", "wrq")
  DumpBytes("/tmp/gmb_mt_wfchunk_s.txt", "wrs")
  DumpBytes("/tmp/gmb_mt_wfchunk_z.txt", "wrz")
  DumpBytes("/tmp/gmb_mt_wfchunk_o.txt", "wro")

  KILL "/tmp/gmb_mt_wfchunk_q.txt"
  KILL "/tmp/gmb_mt_wfchunk_s.txt"
  KILL "/tmp/gmb_mt_wfchunk_z.txt"
  KILL "/tmp/gmb_mt_wfchunk_o.txt"
END SUB
