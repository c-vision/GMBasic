' EXPECT: f0= 2360617477  c= 16777215  k= 988969  e6= 988969  e7= 16777215|f1= 1301435053  c= 16777215  k= 395537  e6= 857124  e7= 15329769|f2= 3812651173  c= 16777215  k= 988969  e6= 3620429  e7= 14145755|f3= 4035557838  c= 16777215  k= 395537  e6= 3291205  e7= 12961481|keep= 1301435053  kc= 395537|err= 2  eh= 1301435053|fz= 2360617477  c= 16777215  k= 988969  e6= 988969  e7= 16777215
' scene_fx — `SCENE FX 0..3` (M-FX): post-effect sul frame (vignette, FXAA-lite).
'
' Un quad bianco x -2..2, y -2..2 nel piano z=0 davanti a un fondo scuro
' (0x0F1729 = 988969) in un target 32x32; camera 0,0,-6, fov 60.
' I bordi del quad cadono fra i pixel 6 e 7 (riga 16).
'
' Proprietà verificate (deterministiche):
'   1. f0: spento — centro bianco 16777215, angolo (0,0) = fondo 988969,
'      lato sinistro dell'edge (6,16) = 988969, lato destro (7,16) = 16777215;
'   2. f1: vignette — centro invariato, angolo 395537 (fondo × 105/255), edge
'      e7 = 15329769 (bianco × il fattore del punto), hash diverso da f0;
'   3. f2: FXAA-lite — aree piatte invariate (angolo = 988969), i due pixel
'      dell'edge diventano 3620429 e 14145755 (media 5 punti), hash diverso;
'   4. f3: entrambi — prima vignette, poi FXAA (edge 3291205 / 12961481);
'   5. lo stato sopravvive a SCENE RESET (keep/kc = f1) e resta dopo un modo
'      errato 4 (errore catturabile, eh = keep);
'   6. FX 0 riporta hash e pixel esattamente a f0.
IMPORT SCENE

SUB Build()
  SCENE RESET
  SCENE VIEW 32, 32, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 0
  SCENE VERTEX  2, -2, 0, 1, 0
  SCENE VERTEX  2,  2, 0, 1, 1
  SCENE VERTEX -2,  2, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -6, 0, 0
END SUB

SUB Dump(tag AS STRING)
  PRINT tag; SCENE.HASH(); " c="; SCENE.PIXEL(16, 16); " k="; SCENE.PIXEL(0, 0);
  PRINT " e6="; SCENE.PIXEL(6, 16); " e7="; SCENE.PIXEL(7, 16)
END SUB

SUB Main()
  DIM r AS INTEGER

  SCENE FX 0
  Build()
  SCENE RENDER
  Dump("f0=")

  SCENE FX 1
  Build()
  SCENE RENDER
  Dump("f1=")

  SCENE FX 2
  Build()
  SCENE RENDER
  Dump("f2=")

  SCENE FX 3
  Build()
  SCENE RENDER
  Dump("f3=")

  ' lo stato vive nel modulo 3D: Build() chiama SCENE RESET e FX resta 1
  SCENE FX 1
  Build()
  SCENE RENDER
  PRINT "keep="; SCENE.HASH(); " kc="; SCENE.PIXEL(0, 0)

  ' modo fuori 0..3: errore catturabile, modalità invariata (1)
  r = 0
  TRY
    SCENE FX 4
    r = 1
  CATCH
    r = 2
  END TRY
  SCENE RENDER
  PRINT "err="; r; " eh="; SCENE.HASH()

  SCENE FX 0
  Build()
  SCENE RENDER
  Dump("fz=")
END SUB
