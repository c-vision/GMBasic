' EXPECT: far_off= 988969|far_drawn= 0|far_on= 255|far_back= 988969
' scene_view_far — `SCENE VIEW w, h, fov, far`: il far del tronco di vista si dichiara.
'
' Il quad blu è a z = 1500, la camera sull'origine: con il far storico di 300 la
' geometria è oltre il tronco e non entra nel frame; con `SCENE VIEW 16, 16, 60, 5000`
' torna a disegnarsi. La forma a tre argomenti resta 300 (nessun sample cambia).
' Il fondo del target è 0x0F1729 = 988969 (lo stesso dell'oracolo).
'
'   1. far_off: VIEW a tre argomenti → il quad è oltre 300, resta il fondo → 988969;
'   2. far_drawn: SCENE.DRAWN() = 0, niente è stato rasterizzato;
'   3. far_on: far 5000 → il quad copre il centro → 0x0000FF = 255;
'   4. far_back: di nuovo VIEW a tre argomenti → il far torna 300 e il quad sparisce.
IMPORT SCENE

SUB Main()
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 0, 0, 255
  SCENE VERTEX -200, -200, 1500, 0, 1
  SCENE VERTEX  200, -200, 1500, 1, 1
  SCENE VERTEX  200,  200, 1500, 1, 0
  SCENE VERTEX -200,  200, 1500, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, 0, 0, 0

  SCENE RENDER
  PRINT "far_off="; SCENE.PIXEL(8, 8)
  PRINT "far_drawn="; SCENE.DRAWN()

  SCENE VIEW 16, 16, 60, 5000
  SCENE RENDER
  PRINT "far_on="; SCENE.PIXEL(8, 8)

  SCENE VIEW 16, 16, 60
  SCENE RENDER
  PRINT "far_back="; SCENE.PIXEL(8, 8)
END SUB
