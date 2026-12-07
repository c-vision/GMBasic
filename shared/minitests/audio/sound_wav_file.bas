' EXPECT: wav ok
' sound_wav_file — SOUND LOAD/PLAY/VOLUME/PAUSE/RESUME/STOP non sono più un salto muto.
'
' Prima della fase 2 il parser nativo riduceva queste righe a REM: compilavano senza errore
' e senza fare nulla, e nessuna gamba C vedeva il file. Ora sono statement GMB_STMT_AUDIO
' (sottocomandi 4/5/6) emessi come chiamate al runtime audio condiviso, che decodifica il
' WAV PCM e lo suona col mixer software quando il device non c'è (wasm, harness headless).
'
' MUTO DI PROPOSITO: `SOUND VOLUME 0` prima del caricamento, così il test non produce
' suono su nessuna gamba (il device gestito apre il mixer anche in un runner headless).
' Quello che si verifica è che la sintassi completa — LOAD con handle, PLAY con canale e
' loop, VOLUME per canale, PAUSE/RESUME/STOP — arrivi al compilatore e che il programma
' arrivi in fondo su IL, PCode, VM/C e C99Native.
'
' Il file è una fixture PCM vera (16 kHz mono, con un chunk FLLR fra fmt e data: prova il
' cammino dei chunk, non un offset 44 fisso). La decodifica e il render del mixer sono
' verificati dal selfcheck C `gmb_audio_selfcheck` (§11) e dalla sonda wasm canvas.

SOUND VOLUME 0

SOUND LOAD "../../samples/Fixtures/audio/test_speech.wav" AS #wav
SOUND PLAY #wav
SOUND PLAY #wav, 0, 1
SOUND VOLUME 50, 0
SOUND PAUSE
SOUND RESUME
SOUND STOP

PRINT "wav ok"
