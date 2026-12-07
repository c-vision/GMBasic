' CurveSweep.bas — due archi e una striscia di quad: una scala a chiocciola.
'
' Una superficie a nastro si costruisce con DUE archi di riferimento e una striscia
' di quad che li unisce. Qui i due archi sono l'elica interna (R0) e quella esterna
' (R1), valutate negli stessi N+1 angoli; la striscia sono N quad, ognuno con i due
' punti di un angolo e i due dell'angolo successivo.
'
' La quota sale con l'angolo (y cresce insieme ad alfa), quindi i due archi sono
' eliche e la striscia è una scala a chiocciola: passo angolare e passo verticale
' costanti, e in prospettiva i gradini lontani si comprimono da soli.
'
' Geometria: solo SCENE VERTEX + SCENE QUAD (una mesh). Resa con SCENE DEBUG 1:
' il wireframe dei bordi dei triangoli che il rasterizzatore ha davvero disegnato,
' diagonali comprese.
IMPORT SCENE

SUB Main()
  N = 20                   ' passi: la striscia è di N quad
  A0 = 0.0                 ' angolo di partenza (gradi)
  A1 = 450.0               ' un giro e un quarto
  R0 = 0.9                 ' arco interno
  R1 = 2.7                 ' arco esterno
  Y0 = 0.0                 ' quota di partenza
  Y1 = 4.2                 ' quota di arrivo
  DEG = 0.0174532925199433 ' radianti per grado (PI / 180)

  SCENE VIEW 200, 140, 55
  SCENE CAMERA 0, 5.2, -8, 0, -18

  ' Un solo oggetto: la scala.
  SCENE OBJECT 210, 170, 90

  ' La striscia. Winding antiorario visto dall'alto (interno i → interno i+1 →
  ' esterno i+1 → esterno i): normale +y, così il gradino resta visibile con il
  ' back-face cull attivo.
  FOR i = 0 TO N - 1
    t0 = i * 1.0 / N
    t1 = (i + 1) * 1.0 / N
    rad0 = (A0 + (A1 - A0) * t0) * DEG
    rad1 = (A0 + (A1 - A0) * t1) * DEG
    ya = Y0 + (Y1 - Y0) * t0
    yb = Y0 + (Y1 - Y0) * t1

    b = i * 4               ' indici ASSOLUTI nell'oggetto: primo vertice del gradino
    SCENE VERTEX R0 * COS(rad0), ya, R0 * SIN(rad0), 0, 0
    SCENE VERTEX R0 * COS(rad1), yb, R0 * SIN(rad1), 0, 1
    SCENE VERTEX R1 * COS(rad1), yb, R1 * SIN(rad1), 1, 1
    SCENE VERTEX R1 * COS(rad0), ya, R1 * SIN(rad0), 1, 0
    SCENE QUAD b, b + 1, b + 2, b + 3
  NEXT i

  SCENE DEBUG 1
  SCENE RENDER

  PRINT "passi="; N
  PRINT "verts="; SCENE.VERTS(); " tris="; SCENE.TRIS()
  PRINT "drawn="; SCENE.DRAWN(); " pixels="; SCENE.PIXELS()
END SUB
