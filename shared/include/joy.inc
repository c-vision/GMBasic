' joy.inc — namespace JOY: letture del joystick via FFI (motore C condiviso, sopra SDL).
'
' PERCHÉ. `JOY.PORTS/AVAILABLE/NAME/MASK` erano builtin; il motore è UNO
' (`gmb_joy_*` del runtime C condiviso). Qui sono un modulo FFI con gli stessi
' valori sulle 4 gambe (§0bis). Lo stato è hardware, nessun oggetto managed.
'
' Uso: IMPORT JOY

NAMESPACE JOY

PUBLIC DECLARE FUNCTION PORTS LIB "gmb_bsp" ALIAS "ofx_joy_ports" () AS LONG

DECLARE FUNCTION SXF_JOY_AVAILABLE LIB "gmb_bsp" ALIAS "ofx_joy_available" (port AS LONG) AS LONG
PUBLIC FUNCTION AVAILABLE(port AS LONG) AS BIT
    RETURN SXF_JOY_AVAILABLE(port) <> 0
END FUNCTION

DECLARE FUNCTION SXF_JOY_NAME LIB "gmb_bsp" ALIAS "ofx_joy_name" (port AS LONG) AS STRING
PUBLIC FUNCTION NAME(port AS LONG) AS STRING
    RETURN SXF_JOY_NAME(port)
END FUNCTION

DECLARE FUNCTION SXF_JOY_MASK LIB "gmb_bsp" ALIAS "ofx_joy_mask" (port AS LONG) AS LONG
PUBLIC FUNCTION MASK(port AS LONG) AS LONG
    RETURN SXF_JOY_MASK(port)
END FUNCTION
