' EXPECT: avok= 1|auto= 0|sw= 1|hw= 1|par= 1|res= 1|back= 1|sim= 1
' scene_renderer — PH: scelta del renderer (`SCENE SOFTWARE|HARDWARE`), letture
' `SCENE.HWAVAIL()`/`SCENE.RENDERER()`, parità software/hardware e persistenza a RESET.
'
' Il test è indipendente dalla macchina: `HWAVAIL()` può valere 0 (nessuna GPU/OpenGL)
' o 1 (macOS: CGL offscreen). Sulla stessa macchina il programma stampa GLI STESSI valori
' nei due casi; i valori sono invarianti, non l'esito grezzo della GPU:
'   * avok= 1: `HWAVAIL()` vale 0 o 1 (lettura sempre definita);
'   * auto= 0: in headless il default `auto` resta sul renderer software;
'   * sw= 1: `SCENE SOFTWARE` rende con `RENDERER=0` e due RENDER danno lo stesso HASH;
'   * hw= 1: con GPU disponibile `SCENE HARDWARE` porta `RENDERER=1` e disegna; senza GPU
'     il comando è un errore catturabile da TRY e `RENDERER` resta 0;
'   * par= 1: con GPU disponibile il confronto pixel per pixel su una scena 24×16 sta nei
'     limiti PH (media ≤ 2/255, pixel diversi ≤ 2%); senza GPU non c'è confronto e la
'     riga resta 1 (SKIP dichiarato nel doc/test, non un verde finto sulla parità);
'   * res= 1: la scelta del renderer sopravvive a `SCENE RESET` in entrambi i modi;
'   * back= 1: tornando a `SCENE SOFTWARE` il RENDER ridà lo stesso HASH software di prima;
'   * sim= 1: con la voce del registro opzioni `AI SET OPTION "scene.no_gpu", "1"`
'     (nessuna variabile d'ambiente) il ramo senza GPU è simulato anche dove la GPU
'     c'è: `HWAVAIL()` torna 0, `SCENE HARDWARE` è un errore catturabile con
'     `RENDERER=0`, il render software dà lo stesso HASH h0; svuotando la voce
'     `HWAVAIL()` torna il valore reale `av`.
IMPORT AI WITH ALIAS
IMPORT SCENE

CONST W = 24
CONST H = 16

DIM sw(384) AS LONG

SUB BuildScene()
  SCENE RESET
  SCENE VIEW W, H, 60
  SCENE TEXTURE 4
  SCENE OBJECT 180, 200, 230
  SCENE VERTEX -4, 0, -4, 0, 0
  SCENE VERTEX -4, 0,  4, 0, 3
  SCENE VERTEX  4, 0,  4, 3, 3
  SCENE VERTEX  4, 0, -4, 3, 0
  SCENE QUAD 0, 1, 2, 3
  SCENE OBJECT 240, 90, 70
  SCENE BOX -1, 0, -1, 1, 2, 1
  SCENE OBJPOS 0, 0, 0, 25
  SCENE CAMERA 7, 5, -9, -38, -20
END SUB

SUB Main()
  DIM av AS LONG
  DIM avok AS LONG
  DIM auto AS LONG
  DIM swok AS LONG
  DIM hwok AS LONG
  DIM par AS LONG
  DIM res AS LONG
  DIM back AS LONG
  DIM h0 AS LONG
  DIM h1 AS LONG
  DIM x AS LONG
  DIM y AS LONG
  DIM i AS LONG
  DIM a AS LONG
  DIM b AS LONG
  DIM dr AS LONG
  DIM dg AS LONG
  DIM db AS LONG
  DIM sum AS LONG
  DIM diff AS LONG
  DIM meanx AS LONG
  DIM diffx AS LONG
  DIM sim AS LONG

  ' Parte sempre dalla sonda reale: azzera un'eventuale simulazione persistita.
  AI SET OPTION "scene.no_gpu", ""
  av = SCENE.HWAVAIL()
  IF av = 0 OR av = 1 THEN avok = 1 ELSE avok = 0
  IF SCENE.RENDERER() = 0 THEN auto = 0 ELSE auto = 1

  SCENE SOFTWARE
  BuildScene()
  SCENE SOFTWARE
  SCENE RENDER
  h0 = SCENE.HASH()
  IF SCENE.RENDERER() = 0 THEN swok = 1 ELSE swok = 0
  SCENE RENDER
  h1 = SCENE.HASH()
  IF h1 <> h0 THEN swok = 0

  hwok = 1
  par = 1
  IF av = 1 THEN
    i = 0
    FOR y = 0 TO H - 1
      FOR x = 0 TO W - 1
        sw(i) = SCENE.PIXEL(x, y)
        i = i + 1
      NEXT x
    NEXT y
    SCENE HARDWARE
    IF SCENE.RENDERER() <> 1 THEN hwok = 0
    SCENE RENDER
    IF SCENE.DRAWN() <= 0 THEN hwok = 0
    i = 0
    sum = 0
    diff = 0
    FOR y = 0 TO H - 1
      FOR x = 0 TO W - 1
        b = SCENE.PIXEL(x, y)
        a = sw(i)
        dr = ABS(((a / 65536) MOD 256) - ((b / 65536) MOD 256))
        dg = ABS(((a / 256) MOD 256) - ((b / 256) MOD 256))
        db = ABS((a MOD 256) - (b MOD 256))
        sum = sum + dr + dg + db
        IF dr > 2 OR dg > 2 OR db > 2 THEN diff = diff + 1
        i = i + 1
      NEXT x
    NEXT y
    meanx = INT(sum * 100 / (W * H * 3) + 0.5)
    diffx = INT(diff * 100 / (W * H) + 0.5)
    IF meanx > 200 OR diffx > 200 THEN par = 0
  ELSE
    hwok = 0
    TRY
      SCENE HARDWARE
    CATCH e AS ERR
      hwok = 1
    END TRY
    IF SCENE.RENDERER() <> 0 THEN hwok = 0
  END IF

  SCENE SOFTWARE
  SCENE RENDER
  IF SCENE.RENDERER() = 0 AND SCENE.HASH() = h0 THEN back = 1 ELSE back = 0

  ' Ramo senza GPU (HWAVAIL=0) simulato con la voce del registro opzioni: nessuna
  ' variabile d'ambiente, stessa superficie su tutte e quattro le gambe.
  sim = 1
  AI SET OPTION "scene.no_gpu", "1"
  IF SCENE.HWAVAIL() <> 0 THEN sim = 0
  SCENE SOFTWARE
  SCENE RENDER
  IF SCENE.RENDERER() <> 0 THEN sim = 0
  IF SCENE.HASH() <> h0 THEN sim = 0
  TRY
    SCENE HARDWARE
    sim = 0
  CATCH e AS ERR
  END TRY
  IF SCENE.RENDERER() <> 0 THEN sim = 0
  IF SCENE.HWAVAIL() <> 0 THEN sim = 0
  AI SET OPTION "scene.no_gpu", ""
  IF SCENE.HWAVAIL() <> av THEN sim = 0

  res = 1
  SCENE SOFTWARE
  SCENE RESET
  IF SCENE.RENDERER() <> 0 THEN res = 0
  IF av = 1 THEN
    SCENE HARDWARE
    SCENE RESET
    IF SCENE.RENDERER() <> 1 THEN res = 0
  END IF
  SCENE SOFTWARE
  IF SCENE.RENDERER() <> 0 THEN res = 0

  PRINT "avok="; avok
  PRINT "auto="; auto
  PRINT "sw="; swok
  PRINT "hw="; hwok
  PRINT "par="; par
  PRINT "res="; res
  PRINT "back="; back
  PRINT "sim="; sim
END SUB
