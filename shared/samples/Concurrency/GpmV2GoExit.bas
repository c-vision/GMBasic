' FILE: Concurrency/GpmV2GoExit.bas
' EXPECT: TRY|FINALLY
' =================================================================================================
'       G3 (parità Go runtime.Goexit): GO EXIT attraversa i FINALLY sotto la GPM v2
' =================================================================================================
'
' GO EXIT termina il task MA attraversa il FINALLY (sospendibile, con SLEEP). Dopo il FINALLY
' il task esce: "DOPO" NON deve comparire.
'
' L'`EXPECT` è consumato dal gate wasm (`tools/sh/wasm_gate.sh` → `wasm_gate_samples.txt`):
' è l'unico posto dove GO EXIT + FINALLY si può verificare in automatico, perché sulla gamba
' nativa classica (senza `--profile core`) questo programma entra in livelock — difetto
' PRE-ESISTENTE, riprodotto su `main` senza le modifiche F7 (vedi piano §5.5, limite dichiarato).
'
' Output atteso:
'   TRY
'   FINALLY

SUB Main()
  TRY
    PRINT "TRY"
    GO EXIT
  FINALLY
    SLEEP 5
    PRINT "FINALLY"
  END TRY
  PRINT "DOPO"
END SUB
