' MiniTest AUDIO: SOUND LOAD/PLAY su un WAV scrivibile dal programma stesso.
' EXPECT: riff= ok|size= 844|wav ok
' WASM PREOPEN: /tmp=/tmp
'
' PERCHÉ ESISTE. `sound_wav_file` legge una fixture con un percorso relativo al repo, che su
' wasm non esiste (il profilo vede solo i preopen): lì la fase 2 del WAV (decoder PCM + mixer
' software) non era coperta dal gate. Qui il file lo genera il programma (844 byte: header
' RIFF/WAVE 44 + 400 campioni 16-bit mono a 8000 Hz), quindi il test è **auto-contenuto** e gira
' identico su IL, PCode, VM/C, C99Native e wasm32-wasi.
'
' MUTO DI PROPOSITO: `SOUND VOLUME 0` prima del caricamento (il device gestito aprirebbe il mixer
' anche in un runner headless). L'oracolo verifica la scrittura binaria (PUT di un array BYTE),
' la dimensione del file e che l'intera superficie audio arrivi in fondo al programma su ogni
' gamba. La decodifica vera è verificata dal selfcheck C (`gmb_audio_selfcheck`), dalla sonda
' canvas e dal Chromium vero (3 blocchi / 3072 frame / peak 5562).

IMPORT IO

DIM W(843) AS BYTE
DIM I AS LONG
DIM V AS LONG
DIM LO AS LONG
DIM HI AS LONG
DIM P AS STRING
P = "/tmp/gmb_mt_wav_selfmade.wav"

ON ERROR RESUME NEXT
KILL P
ON ERROR GOTO 0

' ---- header RIFF/WAVE, 44 byte ----
W(0) = 82 : W(1) = 73 : W(2) = 70 : W(3) = 70          ' "RIFF"
W(4) = 68 : W(5) = 3 : W(6) = 0 : W(7) = 0             ' 836 = 36+800
W(8) = 87 : W(9) = 65 : W(10) = 86 : W(11) = 69        ' "WAVE"
W(12) = 102 : W(13) = 109 : W(14) = 116 : W(15) = 32   ' "fmt "
W(16) = 16 : W(17) = 0 : W(18) = 0 : W(19) = 0         ' 16
W(20) = 1 : W(21) = 0                                  ' PCM
W(22) = 1 : W(23) = 0                                  ' mono
W(24) = 64 : W(25) = 31 : W(26) = 0 : W(27) = 0        ' 8000 Hz
W(28) = 128 : W(29) = 62 : W(30) = 0 : W(31) = 0       ' 16000 byte/s
W(32) = 2 : W(33) = 0                                  ' block align
W(34) = 16 : W(35) = 0                                 ' 16 bit
W(36) = 100 : W(37) = 97 : W(38) = 116 : W(39) = 97    ' "data"
W(40) = 32 : W(41) = 3 : W(42) = 0 : W(43) = 0         ' 800

' ---- campioni: onda quadra 440 Hz (40 campioni per periodo) ----
' I due byte passano da variabili LONG: sulle gambe gestite il letterale 256 dentro
' un'espressione assegnata a un BYTE viene tipato BYTE e va in overflow al COMPILE
' (W(i) = V MOD 256 -> "il valore 256 non rientra in [0,255]").
' 2026-12-07: il linker è stato corretto (MiniTest types/byte_mod_literal.bas); i
' temporanei LONG restano perché sono comunque il modo più chiaro per esprimere i byte.
FOR I = 0 TO 399
  IF (I MOD 40) < 20 THEN V = 8000 ELSE V = -8000
  IF V < 0 THEN V = V + 65536
  LO = V MOD 256
  HI = (V \ 256) MOD 256
  W(44 + I * 2) = LO
  W(44 + I * 2 + 1) = HI
NEXT I

OPEN P FOR BINARY AS #1
PUT #1, , W
DIM H(3) AS BYTE
GET #1, 1, H
IF H(0) = 82 AND H(1) = 73 AND H(2) = 70 AND H(3) = 70 THEN
  PRINT "riff= ok"
ELSE
  PRINT "riff= no"
END IF
PRINT "size="; IO.LOF(1)
CLOSE #1

SOUND VOLUME 0
SOUND LOAD P AS #wav
SOUND PLAY #wav
SOUND PLAY #wav, 0, 1
SOUND VOLUME 50, 0
SOUND PAUSE
SOUND RESUME
SOUND STOP

PRINT "wav ok"

ON ERROR RESUME NEXT
KILL P
