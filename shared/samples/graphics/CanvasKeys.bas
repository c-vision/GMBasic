' CanvasKeys — la tastiera e il mouse arrivano al programma anche nel browser.
'
' Cosa dimostra. Nel profilo wasm (`--ui canvas`) il modulo esegue in modo SINCRONO
' dentro un Worker: un `postMessage` non arriverebbe finché la chiamata wasm non
' ritorna, quindi gli eventi del DOM non possono passare dal message loop. Passano da
' un anello su SharedArrayBuffer che il thread della pagina riempie e che il runtime
' drena in `INKEY` (e `WAITKEY`/`ON KEY`) e al confine di frame (`DOEVENTS`), dove
' aggiorna anche lo stato letto da `MOUSE.X()`.
'
' Come si legge l'esito. Il programma riconosce UN tasto, `k` — quello che il gate
' inietta nel browser — e un movimento del mouse sopra il canvas. Ogni altro tasto
' viene drenato e ignorato: su PCode/VM-C il banco di test pre-inietta una sequenza
' scriptata (ESC/spazio) e senza questo filtro l'esito dipenderebbe dal banco, non
' dall'input canvas. Su nativo/testo non arriva nulla: `key= 0` e `mouse= 0`
' (baseline deterministica). Nel browser `browser_test.mjs --key k` (ed
' `--mouse`) produce un vero evento di tastiera e un vero movimento: `key= 107`
' e `mouse= 1`. Se l'input non arrivasse si vedrebbero gli stessi zeri del nativo,
' non numeri inventati.
'
' Il marker grafico è solo il segno che il ciclo sta girando (un punto che si sposta):
' il canale di presentazione resta separato dall'output del programma.
IMPORT GRAPHICS
IMPORT MOUSE

SCREEN 12
CLS 1

DIM i AS LONG
DIM k AS STRING
DIM gotKey AS LONG
DIM gotMouse AS LONG
gotKey = 0
gotMouse = 0
i = 0
k = ""
WHILE i < 60
  DOEVENTS
  PSET (10 + (i MOD 100) * 6, 240), 15
  INKEY k, 10
  IF k = "k" THEN gotKey = 1
  IF MOUSE.X() > 0 THEN gotMouse = 1
  i = i + 1
WEND

SCREEN 0
DIM code AS LONG
IF gotKey THEN code = 107 ELSE code = 0
PRINT "key="; code
PRINT "mouse="; gotMouse
PRINT "done"
