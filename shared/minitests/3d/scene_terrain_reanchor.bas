' EXPECT: inwin= 0|moved= 1|coherent= 1|tex= 1|moved2= 2|coherent2= 1|offx= 1|offn= 2|reset= 0|render= 1|lineanch= 1|linex= 1|linetiles= 1
' P11.2 — `SCENE TERRAIN REANCHOR km` e `SCENE.TERRAINANCHORS()`.
'
' L'origine ENU ha una FINESTRA: quando la camera si allontana più di `km`
' dall'ancora, l'origine si sposta sul punto della vista e i tile si
' ricostruiscono una volta. Il campo è 3×3 nodi su 4°×2° (≈340×220 km), camera
' alta 500 m, vista larga 500 km: nessun pixel, solo quote e contatori.
'
'   * inwin  = 0: a 50 km con finestra 100 km non si riancora;
'   * moved  = 1: a 150 km sì, e il contatore dice 1;
'   * coherent = 1: dopo il riancoraggio la quota del punto sotto la camera,
'     letta a (0, 0) nel frame NUOVO, è quella letta prima a (150 km, 0) nel
'     frame VECCHIO, a meno di 1 m — è la prova che l'inversa ENU→geodetico usa
'     il frame nuovo;
'   * tex = 1: l'immagine del terreno (P11.1b) resta la stessa — è geografica,
'     quindi il riancoraggio non la tocca;
'   * moved2 = 2: un SECONDO attraversamento della finestra (120 km verso ovest,
'     cioè di nuovo dentro il campo) porta il contatore a 2;
'   * coherent2 = 1: e anche il secondo punto ha la stessa quota di prima del
'     riancoraggio, a meno di 1 m — il meccanismo vale per ogni attraversamento,
'     non solo per il primo;
'   * offx = 1 e offn = 1: con `REANCHOR 0` la camera resta dove l'ha messa il
'     programma (x = 250000) e il contatore non cresce: nessun riancoraggio;
'   * reset = 0: `SCENE TERRAIN RESET` riporta il contatore a zero;
'   * render = 1: il riancoraggio arriva anche da `SCENE RENDER`, che chiama
'     l'aggiornamento della selezione — il programma non ha scritto un UPDATE;
'   * lineanch = 1: con una `SCENE LINE` in scena il riancoraggio NON scatta
'     (la coda non si taglia: il contatore resta fermo); linex = 1: la camera
'     resta dove l'ha messa il programma (x = 150000), non viene riletta nel
'     frame nuovo; linetiles = 1: l'UPDATE costruisce comunque il terreno nel
'     frame vecchio (il blocco non impedisce il primo aggiornamento).
'
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  DIM s0 AS LONG
  DIM zref AS DOUBLE
  DIM n0 AS LONG
  DIM linetiles AS LONG

  SCENE RESET
  SCENE VIEW 64, 64, 60, 500000
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 3, 10, 39, 14, 41
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 100 + i * 50 + j * 30
    NEXT i
  NEXT j
  SCENE TERRAIN REANCHOR 100
  SCENE TERRAIN IMAGE "terrain_drape_halves.png"
  s0 = SCENE.TERRAINTEX()

  ' 1) Dentro la finestra: l'origine non si muove.
  SCENE CAMERA 50000, 500, 0, 0, -80
  SCENE TERRAIN UPDATE
  PRINT "inwin="; SCENE.TERRAINANCHORS()

  ' 2) Fuori finestra: l'origine va sul punto della vista, una volta sola.
  zref = SCENE.TERRAINZENU(150000, 0)
  SCENE CAMERA 150000, 500, 0, 0, -80
  SCENE TERRAIN UPDATE
  PRINT "moved="; SCENE.TERRAINANCHORS()
  PRINT "coherent="; ABS(ABS(SCENE.TERRAINZENU(0, 0) - zref) < 1)
  PRINT "tex="; ABS(SCENE.TERRAINTEX() = s0)

  ' 2b) Secondo attraversamento: 120 km verso ovest (di nuovo dentro il campo),
  '     quindi un secondo riancoraggio e una seconda quota da confrontare.
  zref = SCENE.TERRAINZENU(-120000, 0)
  SCENE CAMERA -120000, 500, 0, 0, -80
  SCENE TERRAIN UPDATE
  PRINT "moved2="; SCENE.TERRAINANCHORS()
  PRINT "coherent2="; ABS(ABS(SCENE.TERRAINZENU(0, 0) - zref) < 1)

  ' 3) Finestra spenta: la camera resta dove la mette il programma.
  SCENE TERRAIN REANCHOR 0
  SCENE CAMERA 250000, 500, 0, 0, -80
  SCENE TERRAIN UPDATE
  PRINT "offx="; ABS(SCENE.X() = 250000)
  PRINT "offn="; SCENE.TERRAINANCHORS()

  ' 4) Il campo nuovo riporta il contatore a zero.
  SCENE TERRAIN RESET
  PRINT "reset="; SCENE.TERRAINANCHORS()

  ' 5) Anche RENDER lo fa: chiama l'aggiornamento della selezione, quindi
  '    l'origine si sposta senza un UPDATE scritto dal programma.
  SCENE TERRAIN GRID 3, 10, 39, 14, 41
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 100 + i * 50 + j * 30
    NEXT i
  NEXT j
  SCENE TERRAIN REANCHOR 100
  SCENE CAMERA 120000, 500, 0, 0, -80
  SCENE RENDER
  PRINT "render="; SCENE.TERRAINANCHORS()

  ' 6) Con una SCENE LINE la coda della scena non si taglia: il riancoraggio
  '    resta bloccato (contatore fermo, camera non riletta) ma l'UPDATE
  '    costruisce il terreno nel frame vecchio.
  SCENE RESET
  SCENE VIEW 64, 64, 60, 500000
  SCENE TERRAIN RESET
  SCENE TERRAIN GRID 3, 10, 39, 14, 41
  FOR j = 0 TO 2
    FOR i = 0 TO 2
      SCENE TERRAIN NODE i, j, 100 + i * 50 + j * 30
    NEXT i
  NEXT j
  SCENE TERRAIN REANCHOR 100
  SCENE OBJECT 255, 0, 0
  SCENE LINE 0, 0, 0, 100, 100, 100
  n0 = SCENE.TERRAINANCHORS()
  SCENE CAMERA 150000, 500, 0, 0, -80
  SCENE TERRAIN UPDATE
  PRINT "lineanch="; ABS(SCENE.TERRAINANCHORS() = n0)
  PRINT "linex="; ABS(SCENE.X() = 150000)
  linetiles = 0
  IF SCENE.TERRAINTILES() > 0 THEN linetiles = 1
  PRINT "linetiles="; linetiles
END SUB
