' agent_run.inc — namespace AGENT (loop Brain→Azione CUA) via FFI.
'
' NB: il file non si chiama `agent.inc` perché esiste già `Agent.inc` (NAMESPACE AGENTS,
' proxy OOP degli agenti). L'IMPORT risolve per NAMESPACE dichiarato, non per nome file,
' quindi `IMPORT AGENT` trova questo.
'
' Il loop è il runtime C condiviso (gmb_agent_runtime/gmb_agent_loop.c:
' gmb_agent_run_goal), esposto da `libgmb_bsp` tramite `ofx_agent_run`. Dal 2026-11-29
' il canone è il loop C anche su IL/PCode.
'
' Uso: IMPORT AGENT
'
' RUN(goal [, max_steps]) -> STRING (log del loop)
'   goal vuoto             -> "AGENT.RUN: goal mancante"
'   senza brain registrato -> "brain non disponibile: ..." (errore esplicito)
'   max_steps default 8, minimo 1.

NAMESPACE AGENT

DECLARE FUNCTION SXF_RUN LIB "gmb_bsp" ALIAS "ofx_agent_run" (goal AS STRING, max_steps AS DOUBLE) AS STRING

PUBLIC FUNCTION RUN(goal AS STRING, OPTIONAL max_steps AS DOUBLE = 8) AS STRING
    RETURN SXF_RUN(goal, max_steps)
END FUNCTION
