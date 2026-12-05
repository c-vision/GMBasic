' asr.inc — namespace ASR: speech-to-text via FFI (motore nativo C gmb_asr_cmd).
'
' PERCHÉ. `ASR.RECOGNIZE(model$, wav$[, outPath$])` era un builtin: IL/PCode
' passavano da `LlmModelNative.AsrTranscribeOrNull` (P/Invoke), VM/C e C99Native
' dal C. Qui è un modulo FFI (`libgmb_bsp`, shim `ofx_asr_recognize`) con UNA
' sola implementazione (C) per le 4 gambe (§0bis). L'engine è stateless.
'
' Errore: il fallimento del motore è distinto dalla trascrizione vuota tramite
' un flag BYREF e il wrapper solleva ERR 5 catturabile (stesso contratto del
' builtin managed: ON ERROR / TRY).
'
' Uso: IMPORT ASR

NAMESPACE ASR

DECLARE FUNCTION SXF_ASR_RECOGNIZE LIB "gmb_bsp" ALIAS "ofx_asr_recognize" (model AS STRING, wav AS STRING, outPath AS STRING, BYREF err AS LONG) AS STRING

PUBLIC FUNCTION RECOGNIZE(model AS STRING, wav AS STRING, OPTIONAL outPath AS STRING = "") AS STRING
    DIM err AS LONG
    DIM result AS STRING = SXF_ASR_RECOGNIZE(model, wav, outPath, err)
    IF err <> 0 THEN ERROR 5, "ASR.RECOGNIZE: trascrizione fallita"
    RETURN result
END FUNCTION
