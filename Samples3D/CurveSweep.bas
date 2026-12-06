' CurveSweep.bas — due archi + una striscia di quad = una scala a chiocciola.
'
' Idea presa dal generatore di curve di RogCAD (CXBAS: CURVPOINTS / CURVB* / CURVT*):
' una superficie a nastro si costruisce con DUE archi di riferimento e una striscia
' di quad che li unisce. Qui i due archi sono l'elica INTERNA (raggio r0) e quella
' ESTERNA (r1) della scala, campionate negli stessi N passi; la striscia sono N quad,
' ognuno con i due punti di un arco e i due del passo successivo.
'
' La rampa sale con l'angolo: y cresce insieme ad alfa, quindi i due archi sono
' eliche e la striscia è una scala a chiocciola. Il passo angolare è costante, quello
' verticale pure: il nastro è regolare, e in prospettiva i gradini lontani si
' comprimono da soli (nessuna scala applicata al disegno).
'
' Geometria: SOLO `SCENE VERTEX` + `SCENE QUAD` (una mesh, non `SCENE LINE`).
' Resa: `SCENE DEBUG 1`, il wireframe dei triangoli effettivamente rasterizzati —
' così si vedono anche le diagonali dei quad, cioè come il quad è stato diviso in
' due triangoli. Il secondo RENDER, con `SCENE DEBUG 0`, mostra che l'overlay non
' tocca i contatori: stessi DRAWN/PIXELS, hash diverso (l'overlay non scrive la
' profondità né i pixel del frame normale).
IMPORT SCENE

SUB Main()
  N = 20                   ' passi: ogni arco ha N+1 punti, la striscia N quad
  A0 = 0.0                 ' angolo di partenza (gradi)
  A1 = 450.0               ' 1 giro e un quarto
  R0 = 0.9                 ' arco interno
  R1 = 2.7                 ' arco esterno
  Y0 = 0.0                 ' quota di partenza
  Y1 = 4.2                 ' quota di arrivo
  DEG = 0.0174532925199433 ' radianti per grado (PI / 180)

  SCENE VIEW 200, 140, 55
  SCENE CAMERA 0, 5.2, -8, 0, -18

  ' I due archi, campionati una volta sola: ax/ay/az = interno, bx/by/bz = esterno.
  DIM ax(N)
  DIM ay(N)
  DIM az(N)
  DIM bx(N)
  DIM bz(N)
  DIM by(N)

  FOR i = 0 TO N
    t = i * 1.0 / N
    alfa = A0 + (A1 - A0) * t
    rad = alfa * DEG
    y = Y0 + (Y1 - Y0) * t
    ax(i) = R0 * COS(rad)
    ay(i) = y
    az(i) = R0 * SIN(rad)
    bx(i) = R1 * COS(rad)
    by(i) = y
    bz(i) = R1 * SIN(rad)
  NEXT i

  ' Un solo oggetto: la scala. Tinta calda, luce piena.
  SCENE OBJECT 210, 170, 90

  ' La striscia: per ogni passo, i due punti dell'arco interno e i due dell'esterno.
  ' Winding ANTIORARIO visto da fuori (dall'alto): interno i → interno i+1 → esterno
  ' i+1 → esterno i dà normale +y, quindi il gradino resta visibile con il back-face
  ' cull attivo (l'ordine radiale, esterno prima, lo farebbe sparire).
  FOR i = 0 TO N - 1
    b = i * 4
    SCENE VERTEX ax(i), ay(i), az(i), 0, 0
    SCENE VERTEX ax(i + 1), ay(i + 1), az(i + 1), 0, 1
    SCENE VERTEX bx(i + 1), by(i + 1), bz(i + 1), 1, 1
    SCENE VERTEX bx(i), by(i), bz(i), 1, 0
    ' Indici ASSOLUTI nell'oggetto: b è il primo vertice di questo gradino.
    SCENE QUAD b, b + 1, b + 2, b + 3
  NEXT i

  ' Wireframe: i bordi dei triangoli disegnati (diagonali comprese).
  SCENE DEBUG 1
  SCENE RENDER
  h1 = SCENE.HASH()
  p1 = SCENE.PIXELS()
  d1 = SCENE.DRAWN()

  ' Frame normale: l'overlay è diagnostica, non geometria.
  SCENE DEBUG 0
  SCENE RENDER
  h0 = SCENE.HASH()
  p0 = SCENE.PIXELS()
  d0 = SCENE.DRAWN()

  PRINT "passi="; N
  PRINT "verts="; SCENE.VERTS(); " tris="; SCENE.TRIS()
  PRINT "wire: drawn="; d1; " pixels="; p1; " hash="; h1
  PRINT "opaco: drawn="; d0; " pixels="; p0; " hash="; h0
  PRINT "contatori uguali="; (d1 = d0) AND (p1 = p0); " hash diverso="; (h1 <> h0)
END SUB
