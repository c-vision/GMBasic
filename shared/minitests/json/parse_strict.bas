' MiniTest JSON.PARSE — superficie di LINGUAGGIO: validi e invalidi su 4 gambe.
' Perché esiste: il bug "JSON.PARSE accetta l'invalido" è tornato più volte perché ogni
' gamba aveva la SUA strada (VM/C: parse leniente per gli scalari + checked per gli oggetti;
' C99: emitter proprio; IL: System.Text.Json). Qui si fissa il contratto su tutte.
' La sonda NON usa ERR (IL lo tiene appiccicoso, PCode lo lascia vuoto): handler per etichetta
' + contatori, l'unica forma affidabile.
' EXPECT: v3=[1,2]|v1=1|v2=7|v4="abc"|ok= 4 |raised= 4 |missed= 0
IMPORT JSON

TYPE TProbe
  ok AS LONG
  raised AS LONG
  missed AS LONG
END TYPE

DIM g_p AS TProbe

SUB ProvaInvalido(s AS STRING)
  DIM d AS JSON
  ON ERROR GOTO H
  d = JSON.PARSE(s)
  g_p.missed = g_p.missed + 1
  GOTO D
H:
  g_p.raised = g_p.raised + 1
D:
  ON ERROR GOTO 0
END SUB

SUB Main()
  DIM s AS STRING
  DIM d AS JSON

  s = "[1,2]"
  d = JSON.PARSE(s)
  IF JSON.STRINGIFY(d) = "[1,2]" THEN g_p.ok = g_p.ok + 1
  PRINT "v3="; JSON.STRINGIFY(d); "|";

  CALL ProvaInvalido("{" + CHR(34) + "a" + CHR(34) + ":}")
  CALL ProvaInvalido("[1,2,")
  CALL ProvaInvalido(CHR(34) + "x")
  CALL ProvaInvalido("01")

  d = JSON.PARSE("1")
  IF JSON.STRINGIFY(d) = "1" THEN g_p.ok = g_p.ok + 1
  PRINT "v1="; JSON.STRINGIFY(d); "|";
  d = JSON.PARSE("7")
  IF JSON.STRINGIFY(d) = "7" THEN g_p.ok = g_p.ok + 1
  PRINT "v2="; JSON.STRINGIFY(d); "|";
  d = JSON.PARSE(CHR(34) + "abc" + CHR(34))
  IF JSON.STRINGIFY(d) = CHR(34) + "abc" + CHR(34) THEN g_p.ok = g_p.ok + 1
  PRINT "v4="; JSON.STRINGIFY(d); "|";

  PRINT "ok="; g_p.ok; "|raised="; g_p.raised; "|missed="; g_p.missed
END SUB
