' EXPECT: up_px= 6316128|side_px= 1118481|flat_px= 6316128|grad_l= 2434341|grad_c= 5197647|grad_r= 6184542
' scene_light_pixel — `SCENE LIGHT` PER PIXEL sulle mesh con normali di vertice (M-LIGHT-D).
'
' Perché un test a parte. `SCENE LIGHT` è nato per faccia: la normale del triangolo si
' calcola sulle posizioni MONDO e la luce è costante su tutta la faccia. Con una griglia
' (terreno) o una superficie con normali dolci questo dà gradini visibili: ogni triangolo
' ha il suo tono e il rilievo si legge solo a chiazze. Quando la mesh dichiara le
' NORMALI DI VERTICE (`SCENE VERTEX x, y, z, u, v, nx, ny, nz`) la direzionale passa
' al kernel e si applica per PIXEL sulla normale interpolata: stessa formula, nessun
' gradino. Le mesh SENZA normali restano esattamente sul percorso per faccia.
'
' Le quattro misure, su un quad che riempie il target (texture uniforme 1 cella,
' tinta bianca, pixel del centro):
'   up_px    normali (0,1,0) rivolte alla luce (0,1,0,255) → faccia piena (0x606060);
'   side_px  normali (0,0,1) di taglio alla stessa luce → solo ambiente (0x111111 = 18%
'            del livello, il fondo che tiene leggibili i versanti in ombra);
'   flat_px  lo STESSO quad dichiarato SENZA normali → per faccia, col sole davanti alla
'            faccia: stesso valore di up_px (il percorso vecchio non cambia);
'   grad_*   un quad con due vertici di taglio e due rivolti alla luce: la normale si
'            interpola, quindi i tre campioni crescono da un estremo all'altro
'            (2434341 < 5197647 < 6184542) e il CENTRO sta in mezzo — è la prova che
'            l'ombra è continua, non a facce.
IMPORT SCENE

SUB Main()
  ' ── 1. normali di vertice: la direzionale si legge per pixel ───────────────
  SCENE RESET
  SCENE VIEW 16, 16, 60
  ' Texture UNIFORME (una cella): il colore del texel non entra nel confronto.
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1, 0, 1, 0
  SCENE VERTEX  2, -2, 0, 1, 1, 0, 1, 0
  SCENE VERTEX  2,  2, 0, 1, 0, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0, 0, 1, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 1, 0, 255
  SCENE RENDER
  PRINT "up_px="; SCENE.PIXEL(8, 8)

  ' Stessa geometria, normali di TAGLIO: la faccia guarda la camera, non la luce.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1, 0, 0, 1
  SCENE VERTEX  2,  2, 0, 1, 0, 0, 0, 1
  SCENE VERTEX -2,  2, 0, 0, 0, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE RENDER
  PRINT "side_px="; SCENE.PIXEL(8, 8)

  ' ── 2. senza normali resta il percorso per faccia (byte di prima) ─────────
  ' Stesse impostazioni del caso 1 (texture uniforme, tinta bianca): cambia solo la mesh.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  ' Il quad guarda la camera (normale di faccia -z): il sole arriva da lì.
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  PRINT "flat_px="; SCENE.PIXEL(8, 8)

  ' ── 3. normale interpolata: l'ombra è continua, non a facce ───────────────
  ' A sinistra due vertici rivolti alla luce, a destra due di taglio: il centro
  ' legge la media delle normali, quindi un valore FRA i due estremi.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1, 0, 1, 0
  SCENE VERTEX  2, -2, 0, 1, 1, 0, 0, 1
  SCENE VERTEX  2,  2, 0, 1, 0, 0, 0, 1
  SCENE VERTEX -2,  2, 0, 0, 0, 0, 1, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 1, 0, 255
  SCENE RENDER
  PRINT "grad_l="; SCENE.PIXEL(2, 8)
  PRINT "grad_c="; SCENE.PIXEL(8, 8)
  PRINT "grad_r="; SCENE.PIXEL(13, 8)
END SUB
