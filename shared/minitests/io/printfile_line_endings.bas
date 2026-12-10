' MiniTest PRINT # — separatori e fine riga: gli STESSI byte sulle quattro gambe.
'
' Divergenza corretta (2026-12-10). Lo stesso `PRINT #` scriveva un file di lunghezza
' diversa su IL, PCode, VM/C e C99Native (es. 12, 13 o 14 byte). La causa NON era il
' byte di fine riga (sempre un solo LF, 10, su tutte le gambe) ma la gestione dei
' separatori:
'   - PCode e VM/C scrivevano il carattere LETTERALE del separatore (';' = 59, ',' = 44)
'     dentro il file; IL e C99Native no;
'   - PCode aggiungeva il padding di colonna del PRINT a console (" 42 " invece di "42");
'   - con un separatore FINALE (`PRINT #n, x;`) IL non chiudeva la riga (print_hold),
'     le altre tre gambe sì.
' Regola canonica (print_hold del frontend C e PRINT a console), ora unica su 4 gambe:
'   `;` fra argomenti = nessun byte;
'   `,` fra argomenti = la ZONA DI STAMPA di 14 colonne, riempita di SPAZI fino alla
'       colonna successiva (NON un byte TAB: `PRINT #` scrive il testo come appare a
'       video, vedi shared/samples/Files/FilesIO.bas — la virgola di PRINT è una zona,
'       non un TAB);
'   separatore FINALE (`;` o `,`) = nessun byte e NESSUNA nuova riga,
'   altrimenti la riga chiude con un LF (10); i numeri non hanno padding.
' Il segnale del separatore viaggia FUORI dai dati (tag di tipo nel bytecode PCode/VM-C,
' chiamata dedicata su IL): un vero CHR$(1) scritto dal programma resta il byte 1 nel
' file, NON diventa una zona di spazi.
' Il test scrive il file e rilegge i BYTE GREZZI (FOR BINARY + GET #), non il testo:
' solo i byte dicono se le gambe sono davvero identiche.
' EXPECT: one= 3:  65  66  10|semi= 3:  65  66  10|comma= 16:  65  32  32  32  32  32  32  32  32  32  32  32  32  32  66  10|z14= 30:  65  66  67  68  69  70  71  72  73  74  75  76  77  78  32  32  32  32  32  32  32  32  32  32  32  32  32  32  66  10|wrap= 30:  65  66  67  68  69  70  71  72  73  74  75  76  77  78  79  32  32  32  32  32  32  32  32  32  32  32  32  32  67  10|chr1= 4:  65  1  66  10|chr1sep= 16:  65  32  32  32  32  32  32  32  32  32  32  32  32  32  1  10|t_semi= 1:  88|t_comma= 1:  88|num= 3:  52  50  10|hold= 16:  65  66  67  32  32  32  32  32  32  32  32  32  32  32  68  10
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
  DIM P AS STRING = "/tmp/gmb_mt_printfile_eol.txt"
  ON ERROR RESUME NEXT
  KILL P
  ON ERROR GOTO 0

  ' una riga semplice: testo + LF
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "AB"
  CLOSE #1
  DumpBytes(P, "one")

  ' separatore ';' fra argomenti: nessun byte in mezzo
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "A"; "B"
  CLOSE #1
  DumpBytes(P, "semi")

  ' separatore ',' fra argomenti: SPAZI fino alla zona di 14 colonne ("A" = 1 → 13 spazi)
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "A", "B"
  CLOSE #1
  DumpBytes(P, "comma")

  ' già a fine zona (14 caratteri): una zona intera di 14 spazi
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "ABCDEFGHIJKLMN", "B"
  CLOSE #1
  DumpBytes(P, "z14")

  ' oltre la zona (15 caratteri): si allinea alla zona successiva (13 spazi)
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "ABCDEFGHIJKLMNO", "C"
  CLOSE #1
  DumpBytes(P, "wrap")

  ' un VERO CHR$(1) nei dati: resta il byte 1 nel file (non è un separatore)
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "A" + CHR$(1) + "B"
  CLOSE #1
  DumpBytes(P, "chr1")

  ' separatore ',' e poi un CHR$(1): 13 spazi di zona, poi il byte 1 nei dati
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "A", CHR$(1)
  CLOSE #1
  DumpBytes(P, "chr1sep")

  ' ';' FINALE: la riga NON si chiude (print_hold)
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "X";
  CLOSE #1
  DumpBytes(P, "t_semi")

  ' ',' FINALE: come ';', nessun byte e nessuna nuova riga
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "X",
  CLOSE #1
  DumpBytes(P, "t_comma")

  ' numero: niente padding di colonna nel file
  OPEN P FOR OUTPUT AS #1
  PRINT #1, 42
  CLOSE #1
  DumpBytes(P, "num")

  ' print_hold: la colonna continua sulla stessa riga fra due PRINT # (2+1 = 3 → 11 spazi)
  OPEN P FOR OUTPUT AS #1
  PRINT #1, "AB";
  PRINT #1, "C", "D"
  CLOSE #1
  DumpBytes(P, "hold")

  KILL P
END SUB
