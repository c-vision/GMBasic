' AudioCanvas.bas — audio e grafica nello stesso ciclo di frame.
'
' Perché esiste. `AudioBasics.bas`/`AudioPlay.bas` provano la sintassi audio
' senza schermo; `camera_walk.bas` prova il 3D senza audio. Questo programma
' prova la COMPOSIZIONE: un `SOUND` dentro `TICK` mentre la pagina 2D viene
' aggiornata e presentata a ogni frame. È il caso d'uso del profilo wasm
' `--ui canvas` (F12 passo D del piano wasm): il motore a 8 voci rende il PCM
' ai confini di frame e la pagina lo consegna all'`AudioContext` del browser.
'
' La barra cresce di 8 px per frame e ogni 10 frame suona una nota della scala
' (DO-MI-SOL-DO-MI-SOL). Non usa input: l'esito è deterministico e uguale su
' tutte le gambe.
'
' Uscita (stdout, l'oracolo):
'   frames=  60
'   note=    6
'
' Uso:
'   tools/sh/gmb_c99native_run.sh ../shared/samples/Audio/AudioCanvas.bas
'   bash tools/sh/wasm_test_boot.sh --no-oracle "${TMPDIR:-/tmp}/wasm-audio" \
'        shared/samples/Audio/AudioCanvas.bas          # headless: audio muto (dichiarato)
'   bash tools/sh/wasm_test_boot.sh --ui canvas --no-oracle "${TMPDIR:-/tmp}/wasm-audio-c" \
'        shared/samples/Audio/AudioCanvas.bas          # canvas + import `gmbau`
'   node tools/sh/wasm_browser/browser_test.mjs --canvas --audio \
'        --url "http://127.0.0.1:8787/?wasm=prog.wasm" # browser vero, PCM contato
'
' Limiti dichiarati. Nel profilo wasm senza `--ui canvas` l'audio resta muto
' (nessun import `gmbau`, nessun device): è il profilo headless, non un difetto.
' Nel browser una nota parte al confine di frame successivo (≤ 1 frame di
' latenza); l'audio dei programmi senza ciclo di frame arriva all'uscita. Il
' `SOUND` col device nativo è bloccante (attende il tono), qui no: i frame non
' rallentano per l'audio.
'
' Gambe managed in headless: SOUND/PLAY richiedono SDL2_mixer, assente
' nell'harness (stessa ragione per cui `graphics/headless_nonblocking.bas` li
' esclude). La verifica dichiarata qui è nativo (SDL) e wasm (browser canvas).

IMPORT GRAPHICS

SUB Main()
  DIM i AS LONG, x AS LONG, n AS LONG
  SCREEN 12
  CLS
  TICK 60
    i = i + 1
    ' Una nota ogni 10 frame: la scala sale e riscende. `n` conta i SOUND davvero
    ' emessi (l'oracolo non è un numero scritto a mano) e l'incremento sta SUBITO
    ' dopo il SOUND: è il pattern che copre il bug VM/C risolto sull'assegnazione
    ' che segue un SOUND (MiniTest audio/sound_then_assign).
    IF (i MOD 10) = 0 THEN
      IF i = 10 THEN SOUND 262, 0.15, 35 : n = n + 1
      IF i = 20 THEN SOUND 330, 0.15, 35 : n = n + 1
      IF i = 30 THEN SOUND 392, 0.15, 35 : n = n + 1
      IF i = 40 THEN SOUND 523, 0.15, 35 : n = n + 1
      IF i = 50 THEN SOUND 392, 0.15, 35 : n = n + 1
      IF i = 60 THEN SOUND 330, 0.15, 35 : n = n + 1
    END IF
    ' La barra cresce con il frame: se il present si fermasse, si vedrebbe.
    x = i * 8
    LINE (10, 60)-(10 + x, 120), 3, "BF"
    LINE (10, 60)-(10, 120), 15
    LINE (10 + x, 60)-(10 + x, 120), 15
    IF i >= 60 THEN EXIT TICK
  END TICK
  SCREEN 0
  PRINT "frames= "; i
  PRINT "note= "; n
END SUB
