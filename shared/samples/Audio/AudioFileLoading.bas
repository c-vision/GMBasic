' ==============================================================================
' Sample: SOUND LOAD / SOUND PLAY — riproduzione di un file WAV
' ==============================================================================
' Carica e riproduce un WAV PCM, con volume e controllo della riproduzione.
'
' Comandi usati (tutti e tre i sottocomandi file della superficie audio):
'   SOUND LOAD "file.wav" AS #handle     — carica un WAV (handle 0 = non caricato)
'   SOUND PLAY #handle                   — riproduce sul primo canale libero
'   SOUND PLAY #handle, 0, 1             — canale 0, una ripetizione in più
'   SOUND VOLUME 50                      — volume master (0-100)
'   SOUND VOLUME 75, 0                   — volume del canale 0
'   SOUND PAUSE / SOUND RESUME / SOUND STOP
'
' Il file è `shared/samples/include/media/sample16.wav` (22050 Hz, stereo, 16 bit): la
' fixture piccola e già versionata del repo, quindi il sample gira ovunque senza
' scaricare nulla.
'
' Uscita: l'esito del caricamento dipende dal backend — sulle gambe C il WAV si
' decodifica sempre (niente device necessario), sul gestito serve il mixer:
'   caricato= si
'   riproduzione completata
' ==============================================================================

SOUND LOAD "../include/media/sample16.wav" AS #sfx
IF sfx >= 1 THEN
  PRINT "caricato= si"
ELSE
  PRINT "caricato= no (mixer non disponibile su questa gamba)"
END IF

' Volume al 70%, poi riproduzione sul primo canale libero.
SOUND VOLUME 70
PRINT "Riproduco il file..."
SOUND PLAY #sfx

' Canale esplicito e ripetizione: canale 0, ancora una volta.
SOUND PLAY #sfx, 0, 1
SOUND VOLUME 75, 0

' Controllo della riproduzione.
SOUND PAUSE
SOUND RESUME
SOUND STOP

PRINT "riproduzione completata"
