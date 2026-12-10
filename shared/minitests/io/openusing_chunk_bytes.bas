' MiniTest OPEN e USING — BYTE del file sul pipeline 100% C (`gmbchunk` + `gmb_vm_host`).
'
' PERCHE'. La modalità di `OPEN ... FOR <modo>` viene dal TokenKind e deve arrivare alla VM:
' con la modalità sbagliata APPEND tronca il file e INPUT lo azzera. La forma
' `USING F = OPEN(path, MODE) ... END USING` prima non aveva codegen ("costrutto non ancora
' compilabile"): il corpo non scriveva niente. Entrambi i difetti erano invisibili, perche'
' nessun gate guardava i byte del file.
' I byte sono DICHIARATI nella riga `' CHUNK-BYTES: <path> <byte> ...`, letta da
' `tools/sh/check_chunk_printfile.sh`.
'
' EXPECT: open= 12:  82  73  71  65  49  10  82  73  71  65  50  10|using= 6:  85  49  10  85  50  10|usingw= 8:  34  97  44  98  34  44  49  10
' CHUNK-BYTES: /tmp/gmb_mt_ou_open.txt 82 73 71 65 49 10 82 73 71 65 50 10
' CHUNK-BYTES: /tmp/gmb_mt_ou_using.txt 85 49 10 85 50 10
' CHUNK-BYTES: /tmp/gmb_mt_ou_usingw.txt 34 97 44 98 34 44 49 10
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
  KILL "/tmp/gmb_mt_ou_open.txt"
  KILL "/tmp/gmb_mt_ou_using.txt"
  KILL "/tmp/gmb_mt_ou_usingw.txt"
  ON ERROR GOTO 0

  DIM P AS STRING

  ' OPEN FOR OUTPUT: crea il file e scrive la prima riga
  P = "/tmp/gmb_mt_ou_open.txt"
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "RIGA1"
  CLOSE #1

  ' OPEN FOR APPEND: aggiunge in coda, NON tronca (modalita' letta dal TokenKind)
  OPEN P FOR APPEND AS #1
  PRINT #1, "RIGA2"
  CLOSE #1

  ' OPEN FOR INPUT: sola lettura, il file resta com'e'
  OPEN P FOR INPUT AS #1
  CLOSE #1

  ' USING con OUTPUT, poi APPEND: due blocchi in sequenza sullo stesso file
  USING f = OPEN("/tmp/gmb_mt_ou_using.txt", OUTPUT)
    PRINT #f, "U1"
  END USING
  USING f = OPEN("/tmp/gmb_mt_ou_using.txt", APPEND)
    PRINT #f, "U2"
  END USING

  ' USING con INPUT: sola lettura, il file resta com'e' (la modalita' viene dal TokenKind).
  ' La lettura dagli handle e' coperta da io/writefile_chunk_bytes.bas (INPUT # dopo WRITE #).
  USING f = OPEN("/tmp/gmb_mt_ou_using.txt", INPUT)
  END USING

  ' USING con WRITE #: stessa tabella handle, syscall WRITE_FILE (19)
  USING g = OPEN("/tmp/gmb_mt_ou_usingw.txt", OUTPUT)
    WRITE #g, "a,b", 1
  END USING

  DumpBytes("/tmp/gmb_mt_ou_open.txt", "open")
  DumpBytes("/tmp/gmb_mt_ou_using.txt", "using")
  DumpBytes("/tmp/gmb_mt_ou_usingw.txt", "usingw")

  KILL "/tmp/gmb_mt_ou_open.txt"
  KILL "/tmp/gmb_mt_ou_using.txt"
  KILL "/tmp/gmb_mt_ou_usingw.txt"
END SUB
