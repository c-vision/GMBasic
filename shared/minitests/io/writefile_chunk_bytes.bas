' MiniTest WRITE # — BYTE del file sul pipeline 100% C (`gmbchunk` + `gmb_vm_host`).
'
' WRITE # condivide l'handler di PRINT # (`gmb_fo_16`) ma porta i valori NUDI, senza tag di
' tipo. Il difetto era che il compilatore C usava la syscall 16 anche per WRITE #: il file
' usciva `alfa,beta 1.5`, senza virgolette e senza virgole. I byte attesi stanno nelle righe
' `' CHUNK-BYTES:` e li verifica `tools/sh/check_chunk_printfile.sh`.
'
' EXPECT: wrq= 16:  34  97  108  102  97  44  98  101  116  97  34  44  49  46  53  10|wrs= 8:  34  120  34  44  34  121  34  10|wrz= 12:  70  65  76  83  69  44  34  122  34  44  49  10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_q.txt 34 97 108 102 97 44 98 101 116 97 34 44 49 46 53 10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_s.txt 34 120 34 44 34 121 34 10
' CHUNK-BYTES: /tmp/gmb_mt_wfchunk_z.txt 70 65 76 83 69 44 34 122 34 44 49 10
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
  ON ERROR GOTO 0

  ' virgola DENTRO la stringa: resta nei dati, la stringa intera e' quotata
  OPEN "/tmp/gmb_mt_wfchunk_q.txt" FOR OUTPUT AS #1
  WRITE #1, "alfa,beta", 1.5
  CLOSE #1

  ' due stringhe: ognuna quotata, separate da una virgola
  OPEN "/tmp/gmb_mt_wfchunk_s.txt" FOR OUTPUT AS #1
  WRITE #1, "x", "y"
  CLOSE #1

  ' 0 e 1 sono DATI, non tag di tipo. Il writer condiviso rende lo 0 come FALSE
  ' (parità C99Native, gmb_csv_double) e l'1 come 1.
  OPEN "/tmp/gmb_mt_wfchunk_z.txt" FOR OUTPUT AS #1
  WRITE #1, 0, "z", 1
  CLOSE #1

  DumpBytes("/tmp/gmb_mt_wfchunk_q.txt", "wrq")
  DumpBytes("/tmp/gmb_mt_wfchunk_s.txt", "wrs")
  DumpBytes("/tmp/gmb_mt_wfchunk_z.txt", "wrz")

  KILL "/tmp/gmb_mt_wfchunk_q.txt"
  KILL "/tmp/gmb_mt_wfchunk_s.txt"
  KILL "/tmp/gmb_mt_wfchunk_z.txt"
END SUB
