' EXPECT: white7= 16777215|col= 16744448|face= 65344|amb= 2631720|hdiff= 1|toned= 11184810|tonered= 11141120|tonebg= 1779518|off= 16777215|hoff= 1|keep= 16711680|neutral= 16777215
' scene_light_color — `SCENE LIGHT dx, dy, dz, livello [, r, g, b]` (M-LIGHT-COLOR)
' e tonemap Reinhard con esposizione 2 tramite l'opzione `scene.tone` (M-TONE).
'
' Aritmetica intera, nessuna texture e tinta bianca: il pixel È la luce.
'   1. white7=: 7 argomenti con colore bianco (255,255,255) → la direzionale di
'      sempre, bianco pieno 0xFFFFFF = 16777215;
'   2. col=: colore (255,128,0) su faccia rivolta alla luce → 0xFF8000 = 16744448
'      (la direzionale colorata si applica per canale: ambiente 40 → colore);
'   3. face=: con normali di vertice e colore (0,255,64) → luce per pixel
'      0x00FF40 = 65344;
'   4. amb=: faccia di taglio con colore (0,0,255) → solo ambiente neutro 40 →
'      0x282828 = 2631720;
'   5. hdiff=: `AI SET OPTION "scene.tone", "1"` cambia l'hash del frame
'      rispetto a tonemap spento;
'   6. toned=: bianco 255 sotto Reinhard esposto 2: (1022*255+255)/(510+1020) =
'      170 = 0xAA → 0xAAAAAA = 11184810;
'   7. tonered=: colore (255,0,0) con tonemap → 0xAA0000 = 11141120;
'   8. tonebg=: pixel di fondo 0x0F1729 con tonemap → 0x1B273E = 1779518;
'   9. off=: voce svuotata → bianco 16777215; hoff=: l'hash torna uguale a
'      quello di h0 (il tonemap spento non lascia tracce);
'  10. keep=: la luce colorata è stato del materiale e sopravvive a SCENE RESET:
'      cubo/quad di nuovo dichiarato, senza LIGHT, → rosso 0xFF0000 = 16711680;
'  11. neutral=: un `SCENE LIGHT` a 4 argomenti riporta il colore a bianco.
IMPORT AI WITH ALIAS
IMPORT SCENE

SUB BuildFace(withNrm)
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255
  IF withNrm THEN
    SCENE VERTEX -1, -1, 0, 0, 1, 0, 0, -1
    SCENE VERTEX  1, -1, 0, 1, 1, 0, 0, -1
    SCENE VERTEX  1,  1, 0, 1, 0, 0, 0, -1
    SCENE VERTEX -1,  1, 0, 0, 0, 0, 0, -1
  ELSE
    SCENE VERTEX -1, -1, 0, 0, 1
    SCENE VERTEX  1, -1, 0, 1, 1
    SCENE VERTEX  1,  1, 0, 1, 0
    SCENE VERTEX -1,  1, 0, 0, 0
  END IF
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
END SUB

SUB Main()
  DIM white7 AS LONG
  DIM col AS LONG
  DIM face AS LONG
  DIM amb AS LONG
  DIM hdiff AS LONG
  DIM toned AS LONG
  DIM tonered AS LONG
  DIM tonebg AS LONG
  DIM offp AS LONG
  DIM hoff AS LONG
  DIM keep AS LONG
  DIM neutral AS LONG
  DIM h0 AS LONG
  DIM h1 AS LONG
  DIM h2 AS LONG

  AI SET OPTION "scene.tone", ""

  ' 1) colore bianco esplicito: stesso risultato della direzionale a 4 argomenti
  BuildFace(0)
  SCENE LIGHT 0, 0, -1, 255, 255, 255, 255
  SCENE RENDER
  white7 = SCENE.PIXEL(8, 8)

  ' 2) colore (255,128,0) su faccia rivolta alla luce
  BuildFace(0)
  SCENE LIGHT 0, 0, -1, 255, 255, 128, 0
  SCENE RENDER
  col = SCENE.PIXEL(8, 8)

  ' 3) normali di vertice: colore per pixel (0,255,64)
  BuildFace(1)
  SCENE LIGHT 0, 0, -1, 255, 0, 255, 64
  SCENE RENDER
  face = SCENE.PIXEL(8, 8)

  ' 4) faccia di taglio: solo ambiente neutro 40
  BuildFace(0)
  SCENE LIGHT 0, 1, 0, 255, 0, 0, 255
  SCENE RENDER
  amb = SCENE.PIXEL(8, 8)

  ' 5-9) tonemap: spento → acceso → spento
  AI SET OPTION "scene.tone", ""
  BuildFace(0)
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  h0 = SCENE.HASH()

  AI SET OPTION "scene.tone", "1"
  BuildFace(0)
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  h1 = SCENE.HASH()
  toned = SCENE.PIXEL(8, 8)
  tonebg = SCENE.PIXEL(0, 0)
  IF h1 <> h0 THEN hdiff = 1 ELSE hdiff = 0

  BuildFace(0)
  SCENE LIGHT 0, 0, -1, 255, 255, 0, 0
  SCENE RENDER
  tonered = SCENE.PIXEL(8, 8)

  AI SET OPTION "scene.tone", ""
  BuildFace(0)
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  offp = SCENE.PIXEL(8, 8)
  h2 = SCENE.HASH()
  IF h2 = h0 THEN hoff = 1 ELSE hoff = 0

  ' 10) la luce colorata sopravvive a RESET (stato del materiale, come LIGHT)
  SCENE LIGHT 0, 0, -1, 255, 255, 0, 0
  BuildFace(0)
  SCENE RENDER
  keep = SCENE.PIXEL(8, 8)

  ' 11) la forma a 4 argomenti riporta il colore a bianco
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  neutral = SCENE.PIXEL(8, 8)

  PRINT "white7="; white7
  PRINT "col="; col
  PRINT "face="; face
  PRINT "amb="; amb
  PRINT "hdiff="; hdiff
  PRINT "toned="; toned
  PRINT "tonered="; tonered
  PRINT "tonebg="; tonebg
  PRINT "off="; offp
  PRINT "hoff="; hoff
  PRINT "keep="; keep
  PRINT "neutral="; neutral
END SUB
