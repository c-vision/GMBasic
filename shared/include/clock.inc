' clock.inc — namespace CLOCK (tempo a passo fisso): letture via FFI.
'
' PERCHÉ. Lo stato dell'orologio vive SOLO nel runtime C (`gmb_clock.h`, facciata
' `gmb_clock_frame_*`). Prima le 4 letture erano builtin: IL/PCode passavano da
' `CommonLib.ClockNative` (P/Invoke), VM/C e C99Native chiamavano direttamente il C.
' Qui diventano un modulo FFI con UNA sola implementazione per le 4 gambe (§0bis).
'
' I COMANDI `CLOCK PAUSE/RESUME/SCALE/FPS` restano builtin (dispatcher nel parser):
' non ritornano valori (§1).
'
' IMPORT CLOCK resta obbligatorio (namespace non implicito, come WORLD/SCENE/TORCH).
'
' Uso: IMPORT CLOCK

NAMESPACE CLOCK

' Durata di UN passo di simulazione, in secondi (= 1 / FPS).
PUBLIC DECLARE FUNCTION DT LIB "gmb_bsp" ALIAS "ofx_clock_dt" () AS DOUBLE
' Parte di passo rimasta nella coda, 0..1 (per interpolare il disegno).
PUBLIC DECLARE FUNCTION ALPHA LIB "gmb_bsp" ALIAS "ofx_clock_alpha" () AS DOUBLE
' Passi di simulazione al secondo (frequenza nominale del passo fisso).
PUBLIC DECLARE FUNCTION FPS LIB "gmb_bsp" ALIAS "ofx_clock_fps" () AS DOUBLE
' Moltiplicatore del tempo reale in ingresso (1 = normale).
PUBLIC DECLARE FUNCTION SCALE LIB "gmb_bsp" ALIAS "ofx_clock_scale" () AS DOUBLE
