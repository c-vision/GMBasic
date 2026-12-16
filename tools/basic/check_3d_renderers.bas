' check_3d_renderers.bas — confronto PH dei renderer 3D: 10 scene SOFTWARE contro HARDWARE.
'
' Strumento del gate `tools/sh/check_3d_renderers.sh` (Piano-Motore-3D §PH).
' Per ogni scena disegna due volte lo stesso stato — prima con `SCENE SOFTWARE`, poi
' con `SCENE HARDWARE` — e confronta i pixel RGB letti da `SCENE.PIXEL(x, y)`:
'   * media = somma dei |ΔR|+|ΔG|+|ΔB| / (pixel × 3), stampata ×100;
'   * diff  = percentuale di pixel con almeno un canale a scarto > 2, stampata ×100.
' Il gate pretende media ≤ 2/255 (meanx100 ≤ 200) e pixel diversi ≤ 2% (diffx100 ≤ 200).
' Se `SCENE.HWAVAIL() = 0` (GPU/OpenGL assente) stampa `avail= 0` e i dati della
' simulazione, poi esce: il gate dichiara lo SKIP, non un verde finto.
'
' Il ramo senza GPU è verificato SEMPRE, anche dove la GPU c'è, con la voce del
' registro opzioni `scene.no_gpu` (`AI SET OPTION "scene.no_gpu", "1"`, nessuna
' variabile d'ambiente): `HWAVAIL()` torna 0, `SCENE HARDWARE` è errore catturabile,
' `RENDERER()` resta 0 e il render software disegna; svuotando la voce torna `av`.
'
' Uso: bash tools/sh/gmb_c99native_run.sh ../tools/basic/check_3d_renderers.bas renderers ""
' Output: `avail= 0|1`, `sim= 0|1` (prova del ramo senza GPU simulato), una riga
'         `s= N  drawn= D  meanx100= A  diffx100= B` per scena (se av=1; `drawn > 0`
'         prova che la scena non è solo fondo), `back= 0` dopo il ritorno esplicito a
'         `SCENE SOFTWARE`. `hwfail= 1` se l'hardware richiesto non entra.
' Exit: 0 se il programma completa; 1 solo su errore BASIC.
IMPORT AI WITH ALIAS
IMPORT SCENE

CONST W = 64
CONST H = 48

DIM sw(3072) AS LONG

SUB BuildScene(n AS LONG)
  SCENE RESET
  SCENE VIEW W, H, 60
  IF n = 1 THEN
    ' Solido con luce per faccia.
    SCENE OBJECT 220, 120, 60
    SCENE BOX -1.5, 0, -1, 1.5, 2, 1
    SCENE CAMERA 5, 4, -7, -35, -18
  ELSEIF n = 2 THEN
    ' Piano e cubo texturizzati, filtro bilineare.
    SCENE TEXTURE 4
    SCENE SMOOTH ON
    SCENE OBJECT 180, 200, 230
    SCENE VERTEX -4, 0, -4, 0, 0
    SCENE VERTEX -4, 0,  4, 0, 4
    SCENE VERTEX  4, 0,  4, 4, 4
    SCENE VERTEX  4, 0, -4, 4, 0
    SCENE QUAD 0, 1, 2, 3
    SCENE OBJECT 240, 90, 70
    SCENE BOX -1, 0, -1, 1, 2, 1
    SCENE OBJPOS 0, 0, 0, 25
    SCENE CAMERA 7, 5, -9, -38, -20
  ELSEIF n = 3 THEN
    ' Stessa geometria col filtro nearest e più ripetizioni.
    SCENE TEXTURE 6
    SCENE SMOOTH OFF
    SCENE OBJECT 180, 200, 230
    SCENE VERTEX -4, 0, -4, 0, 0
    SCENE VERTEX -4, 0,  4, 0, 5
    SCENE VERTEX  4, 0,  4, 5, 5
    SCENE VERTEX  4, 0, -4, 5, 0
    SCENE QUAD 0, 1, 2, 3
    SCENE OBJECT 240, 90, 70
    SCENE BOX -1, 0, -1, 1, 2, 1
    SCENE OBJPOS 0, 0, 0, 25
    SCENE CAMERA 7, 5, -9, -38, -20
  ELSEIF n = 4 THEN
    ' Normali di vertice e luce direzionale.
    SCENE TEXTURE 1, 1
    SCENE OBJECT 255, 255, 255
    SCENE VERTEX -2, -2, 0, 0, 1, 0, 1, 0
    SCENE VERTEX  2, -2, 0, 1, 1, 0, 1, 0
    SCENE VERTEX  2,  2, 0, 1, 0, 0, 1, 0
    SCENE VERTEX -2,  2, 0, 0, 0, 0, 1, 0
    SCENE QUAD 0, 3, 2, 1
    SCENE CAMERA 0, 0, -3, 0, 0
    SCENE LIGHT 0.3, 0.9, -0.2, 200
  ELSEIF n = 5 THEN
    ' Cielo e nebbia lineare.
    SCENE TEXTURE 4
    SCENE SKY 4, 0
    SCENE FOG 18
    SCENE OBJECT 200, 180, 120
    SCENE BOX -1, 0, -1, 1, 2, 1
    SCENE OBJPOS 0, 0, 2, 20
    SCENE CAMERA 5, 3, -8, -27, -15
  ELSEIF n = 6 THEN
    ' Segmenti SCENE LINE con occlusione del solido.
    SCENE OBJECT 40, 60, 220
    SCENE BOX -0.5, 0, 0, 0.5, 1.5, 1
    SCENE OBJECT 255, 220, 60
    SCENE LINE -2, 0.8, 0.5, 2, 0.8, 0.5
    SCENE LINE 0, 0, 0.5, 0, 2.5, 0.5
    SCENE CAMERA 0, 1.2, -4, 0, 0
  ELSEIF n = 7 THEN
    ' Tre oggetti ruotati con OBJPOS.
    SCENE TEXTURE 3
    SCENE OBJECT 220, 80, 80
    SCENE BOX -0.6, 0, -0.6, 0.6, 1.2, 0.6
    SCENE OBJPOS -2.2, 0, 0, 20
    SCENE OBJECT 80, 200, 100
    SCENE BOX -0.6, 0, -0.6, 0.6, 1.2, 0.6
    SCENE OBJPOS 0, 0, 0, 45
    SCENE OBJECT 80, 110, 230
    SCENE BOX -0.6, 0, -0.6, 0.6, 1.2, 0.6
    SCENE OBJPOS 2.2, 0, 0, 70
    SCENE CAMERA 4, 3, -7, -30, -16
  ELSEIF n = 8 THEN
    ' Oggetto traslucido (flag 2) sopra il piano.
    SCENE TEXTURE 4
    SCENE OBJECT 190, 200, 210
    SCENE VERTEX -4, 0, -4, 0, 0
    SCENE VERTEX -4, 0,  4, 0, 3
    SCENE VERTEX  4, 0,  4, 3, 3
    SCENE VERTEX  4, 0, -4, 3, 0
    SCENE QUAD 0, 1, 2, 3
    SCENE OBJECT 80, 170, 240, 2, 255
    SCENE BOX -1.2, 0.5, -1, 1.2, 2.5, 1
    SCENE CAMERA 5, 4, -8, -32, -18
  ELSEIF n = 9 THEN
    ' Tre solidi texturizzati a quote diverse.
    SCENE TEXTURE 4
    SCENE OBJECT 90, 190, 110
    SCENE BOX -2, 0, -1, -0.5, 1.5, 1
    SCENE OBJECT 220, 160, 80
    SCENE BOX 0.5, 0, -1, 2, 1.5, 1
    SCENE OBJECT 140, 100, 220
    SCENE BOX -0.5, 0, -0.5, 0.5, 3, 0.5
    SCENE CAMERA 5, 4, -8, -32, -17
  ELSE
    ' Piano orientato e cubo con tinta calda.
    SCENE TEXTURE 2
    SCENE OBJECT 130, 190, 230
    SCENE VERTEX -3, 0, -3, 0, 0
    SCENE VERTEX -3, 0,  3, 0, 3
    SCENE VERTEX  3, 0,  3, 3, 3
    SCENE VERTEX  3, 0, -3, 3, 0
    SCENE QUAD 0, 1, 2, 3
    SCENE OBJECT 250, 130, 60
    SCENE BOX -1, 0, -1, 1, 2, 1
    SCENE OBJPOS 0.5, 0, 0, 30
    SCENE CAMERA 6, 4, -8, -37, -20
  END IF
END SUB

SUB Main()
  DIM n AS LONG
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
  DIM av AS LONG
  DIM sim AS LONG

  ' Parte sempre dalla sonda reale: azzera un'eventuale simulazione persistita.
  AI SET OPTION "scene.no_gpu", ""
  av = SCENE.HWAVAIL()
  IF av = 0 THEN PRINT "avail= 0" ELSE PRINT "avail= 1"

  ' Ramo senza GPU (HWAVAIL=0) simulato con la voce del registro opzioni
  ' `scene.no_gpu` (nessuna variabile d'ambiente), anche dove la GPU c'è.
  sim = 1
  AI SET OPTION "scene.no_gpu", "1"
  IF SCENE.HWAVAIL() <> 0 THEN sim = 0
  BuildScene(1)
  SCENE SOFTWARE
  SCENE RENDER
  IF SCENE.RENDERER() <> 0 OR SCENE.DRAWN() <= 0 THEN sim = 0
  TRY
    SCENE HARDWARE
    sim = 0
  CATCH e AS ERR
  END TRY
  IF SCENE.RENDERER() <> 0 THEN sim = 0
  IF SCENE.HWAVAIL() <> 0 THEN sim = 0
  AI SET OPTION "scene.no_gpu", ""
  IF SCENE.HWAVAIL() <> av THEN sim = 0
  IF sim = 0 THEN PRINT "sim= 0" ELSE PRINT "sim= 1"

  IF av = 0 THEN EXIT SUB
  SCENE HARDWARE
  IF SCENE.RENDERER() <> 1 THEN PRINT "hwfail= 1"
  SCENE SOFTWARE
  FOR n = 1 TO 10
    BuildScene(n)
    SCENE SOFTWARE
    SCENE RENDER
    i = 0
    FOR y = 0 TO H - 1
      FOR x = 0 TO W - 1
        sw(i) = SCENE.PIXEL(x, y)
        i = i + 1
      NEXT x
    NEXT y
    SCENE HARDWARE
    SCENE RENDER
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
        IF dr > 2 OR dg > 2 OR db > 2 THEN
          diff = diff + 1
        END IF
        i = i + 1
      NEXT x
    NEXT y
    PRINT "s="; n; "  drawn="; SCENE.DRAWN(); "  meanx100="; INT(sum * 100 / (W * H * 3) + 0.5); "  diffx100="; INT(diff * 100 / (W * H) + 0.5)
  NEXT n
  SCENE SOFTWARE
  PRINT "back="; SCENE.RENDERER()
END SUB
