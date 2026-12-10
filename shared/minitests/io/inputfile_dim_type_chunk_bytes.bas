' MiniTest INPUT #/LINE INPUT # — TIPO DICHIARATO dal DIM (pipeline 100% C).
'
' PERCHE'. Su `gmbchunk` il tipo del target di INPUT #/LINE INPUT # veniva SOLO dal
' suffisso `$` del nome. Con `DIM raw AS STRING` il nome non ha il suffisso: la VM
' riceveva il hint "numerico", faceva VAL della riga e la variabile restava 0. C99Native
' legge la riga. Ora vince il tipo dichiarato dal DIM; il suffisso `$` resta il fallback
' per le variabili mai dichiarate (caso `t$` qui sotto).
' LINE INPUT # su un target numerico (caso 3): C99/C99Native passava &<double> a
' gmb_file_read_line e la variabile prendeva i campi della stringa (2.19E-314); ora la riga
' passa per VAL, come su gmbchunk.
' I byte dei file sono DICHIARATI nella riga `' CHUNK-BYTES: <path> <byte> ...`, letta da
' `tools/sh/check_chunk_printfile.sh` (compila con `gmbchunk`, esegue con `gmb_vm_host`,
' confronta con `od`).
'
' EXPECT: 1[riga uno]|2[seconda riga]|3[ 123 ]|4[suffisso]|5[beta][ 9 ]|txt= 35:  114  105  103  97  32  117  110  111  10  115  101  99  111  110  100  97  32  114  105  103  97  10  49  50  51  10  115  117  102  102  105  115  115  111  10|csv= 9:  34  98  101  116  97  34  44  57  10|out= 58:  49  91  114  105  103  97  32  117  110  111  93  10  50  91  115  101  99  111  110  100  97  32  114  105  103  97  93  10  51  91  49  50  51  93  10  52  91  115  117  102  102  105  115  115  111  93  10  53  91  98  101  116  97  93  91  57  93  10
' CHUNK-BYTES: /tmp/gmb_mt_dimtype_txt.txt 114 105 103 97 32 117 110 111 10 115 101 99 111 110 100 97 32 114 105 103 97 10 49 50 51 10 115 117 102 102 105 115 115 111 10
' CHUNK-BYTES: /tmp/gmb_mt_dimtype_csv.txt 34 98 101 116 97 34 44 57 10
' CHUNK-BYTES: /tmp/gmb_mt_dimtype_out.txt 49 91 114 105 103 97 32 117 110 111 93 10 50 91 115 101 99 111 110 100 97 32 114 105 103 97 93 10 51 91 49 50 51 93 10 52 91 115 117 102 102 105 115 115 111 93 10 53 91 98 101 116 97 93 91 57 93 10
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
  KILL "/tmp/gmb_mt_dimtype_txt.txt"
  KILL "/tmp/gmb_mt_dimtype_csv.txt"
  KILL "/tmp/gmb_mt_dimtype_out.txt"
  ON ERROR GOTO 0

  DIM P AS STRING
  DIM raw AS STRING
  DIM s AS STRING
  DIM n AS INTEGER
  DIM RES AS STRING
  ' senza "AS STRING": il tipo lo dà solo il suffisso `$` (fallback)
  DIM t$

  ' Le righe lette finiscono ANCHE in un file: il tipo sbagliato del target si vede
  ' dai byte del file (la variabile diventerebbe 0), non solo dalla console.
  RES = "/tmp/gmb_mt_dimtype_out.txt"
  ON ERROR RESUME NEXT
  KILL RES
  ON ERROR GOTO 0

  ' quattro righe di testo: tre lette con LINE INPUT #, una con la variabile `t$`
  ' dichiarata senza tipo (fallback del suffisso).
  P = "/tmp/gmb_mt_dimtype_txt.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "riga uno"
  PRINT #1, "seconda riga"
  PRINT #1, "123"
  PRINT #1, "suffisso"
  CLOSE #1

  OPEN P FOR INPUT AS #1
  OPEN RES FOR OUTPUT AS #3
  ' DIM raw AS STRING: senza il tipo dichiarato la riga finiva in VAL e diventava 0
  LINE INPUT #1, raw
  PRINT "1["; raw; "]"
  PRINT #3, "1["; raw; "]"
  LINE INPUT #1, raw
  PRINT "2["; raw; "]"
  PRINT #3, "2["; raw; "]"
  ' DIM n AS INTEGER e riga numerica, letta con LINE INPUT #: il target dichiarato
  ' numerico resta numerico (VAL della riga intera)
  LINE INPUT #1, n
  PRINT "3["; n; "]"
  PRINT #3, "3["; n; "]"
  ' DIM t$ (nessun AS): stringa per il suffisso
  LINE INPUT #1, t$
  PRINT "4["; t$; "]"
  PRINT #3, "4["; t$; "]"
  CLOSE #1

  ' INPUT # su un campo CSV quotato con target DIM ... AS STRING: senza il hint
  ' stringa la VM convertiva "beta" in 0.
  OPEN "/tmp/gmb_mt_dimtype_csv.txt" FOR OUTPUT AS #1
  WRITE #1, "beta", 9
  CLOSE #1
  OPEN "/tmp/gmb_mt_dimtype_csv.txt" FOR INPUT AS #1
  INPUT #1, s, n
  PRINT "5["; s; "]["; n; "]"
  PRINT #3, "5["; s; "]["; n; "]"
  CLOSE #1
  CLOSE #3

  DumpBytes("/tmp/gmb_mt_dimtype_txt.txt", "txt")
  DumpBytes("/tmp/gmb_mt_dimtype_csv.txt", "csv")
  DumpBytes("/tmp/gmb_mt_dimtype_out.txt", "out")

  KILL "/tmp/gmb_mt_dimtype_txt.txt"
  KILL "/tmp/gmb_mt_dimtype_csv.txt"
  KILL "/tmp/gmb_mt_dimtype_out.txt"
END SUB
