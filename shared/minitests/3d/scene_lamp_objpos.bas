' EXPECT: lamp_at_world= 4802889|lamp_at_mesh= 2631720
' scene_lamp_objpos — la luce per pixel legge la posizione MONDO del vertice:
' OBJPOS sposta l'oggetto e la lampada lo trova dove sta, non all'origine del
' suo mesh.
'
' Il quad è dichiarato all'origine e poi spostato a z=5 con OBJPOS; le due scene
' differiscono SOLO per dove sta la lampada puntiforme (raggio 1, quantità 255,
' base 40). Il pixel (8,8) del quad spostato vede il punto mondo
' (-0.616,-0.616,5), a 0.87 dalla lampada che sta al centro dell'oggetto:
' falloff lineare f = 1 - 0.87 = 0.13 → 40 + 255*0.13 = 73 = 0x494949.
'   1. lamp_at_world: lampada a (0,0,5), dove OBJPOS ha messo l'oggetto → 73.
'   2. lamp_at_mesh: lampada a (0,0,0), dove stanno i VERTICI del mesh: nel
'      mondo l'oggetto è a z=5, quindi resta all'ambiente → 40 = 0x282828.
' Con la lettura delle sole coordinate del mesh i due numeri si scambiano
' (la luce accende la scena 2 e spegne la 1): è questa coppia, non un valore
' isolato, a distinguere il comportamento giusto da quello sbagliato.
IMPORT SCENE

SUB Main()
  ' ── 1. lampada dove sta l'oggetto (z=5): lo accende ──────────────────────
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255, 0, 40
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE OBJPOS 0, 0, 5, 0
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LAMP 0, 0, 0, 5, 1, 255
  SCENE RENDER
  PRINT "lamp_at_world="; SCENE.PIXEL(8, 8)

  ' ── 2. lampada all'origine del mesh: l'oggetto è lontano, resta al buio ──
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255, 0, 40
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE OBJPOS 0, 0, 5, 0
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LAMP 0, 0, 0, 0, 1, 255
  SCENE RENDER
  PRINT "lamp_at_mesh="; SCENE.PIXEL(8, 8)
END SUB
