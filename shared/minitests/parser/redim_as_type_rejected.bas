' MiniTest: `REDIM <array>(n) AS <tipo>` NON e' sintassi valida (2026-12-16).
' Il tipo degli elementi di un array si fissa al DIM; il REDIM cambia solo le dimensioni
' (forma canonica `REDIM a(n)`). IL/PCode/VM-C rifiutano `REDIM a(n) AS T` al parse con
' "Token 'AS' inatteso all'inizio di un'istruzione"; C99Native lo inghiottiva (catch-all
' fino a fine riga in gmb_p_parse_redim) e accettava in silenzio. Ora rifiuta anche lui,
' con lo stesso errore: il sorgente non compila su nessuna delle 4 gambe.
' EXPECT: COMPILE ERROR: Token 'AS' inatteso all'inizio di un'istruzione.
SUB Main()
  DIM a(2)
  a(0) = 1
  REDIM a(5) AS STRING
  PRINT a(0)
END SUB
