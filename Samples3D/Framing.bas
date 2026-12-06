' Framing.bas — la spaziatura giusta si vede in prospettiva (idea RogCAD).
'
' Il "framing" di RogCAD (FRAMINGSTMXYZ / FRAMINGAXYZXYZ8) è un generatore:
' dati DUE punti 3D e un numero N, produce N+1 posizioni interpolate lungo il
' segmento che li unisce. Serviva a piantare una fila di montanti o di listelli
' a passo regolare senza calcolare a mano ogni quota.
'
' Qui il generatore è in BASIC (due righe di interpolazione lineare) e ogni
' posizione diventa un asse con SCENE VERTEX + SCENE QUAD: quattro vertici per
' montante, disegnati nel punto interpolato. Non è un esempio su `SCENE LINE`
' (quello è Wireframe.bas): qui la geometria è una mesh, come i montanti veri.
'
' Cosa mostra:
'   * il passo è COSTANTE nel mondo: due punti consecutivi distano sempre lo
'     stesso numero di unità, da vicino a lontano;
'   * sullo schermo il passo si COMPRIME con la profondità: i montanti vicini
'     distano decine di pixel, gli ultimi pochi — è la divisione prospettica
'     (x/w, y/w), non una scala applicata al disegno. Se il passo sullo schermo
'     restasse uguale, la proiezione sarebbe ortografica o sbagliata;
'   * la fila corre anche di lato (X cambia insieme a Z), quindi dimostra che
'     l'interpolazione è fra due punti 3D qualsiasi, non su un solo asse.
'
' Gira identico su C99Native, IL, PCode e VM/C: nessun asset, nessuna texture.
IMPORT SCENE

SUB Main()
  N = 12                 ' numero di INTERVALLI: gli assi sono N + 1
  H = 1.4                ' altezza del montante (y = altezza, convenzione SCENE)
  DW = 0.07              ' semilarghezza: senza spessore un montante non si vede

  SCENE VIEW 200, 140, 55
  SCENE CAMERA 0, 2.4, -7, 0, -6
  SCENE TWOSIDED on      ' i montanti si guardano da davanti e da dietro

  ' Pavimento: un solo quad, serve a leggere la profondità.
  SCENE OBJECT 30, 40, 70
  SCENE VERTEX -6, 0, 0, 0, 0
  SCENE VERTEX  6, 0, 0, 1, 0
  SCENE VERTEX  6, 0, 40, 1, 1
  SCENE VERTEX -6, 0, 40, 0, 1
  SCENE QUAD 0, 3, 2, 1

  ' I DUE PUNTI 3D del framing: vicino a sinistra, lontano a destra.
  X0 = -2.5
  Z0 = 2.0
  X1 = 2.5
  Z1 = 34.0

  FOR i = 0 TO N
    t = i * 1.0 / N

    ' Interpolazione lineare fra i due punti (il generatore di RogCAD).
    px = X0 + (X1 - X0) * t
    pz = Z0 + (Z1 - Z0) * t

    ' Tinta che scorre col passo: rende visibile quale montante è quale.
    ' Divisione INTERA: la tinta è un intero 0..255 e un argomento intero non
    ' passa da alcuna conversione double→long (nessun arrotondamento di mezzo).
    k = (i * 150) \ N
    SCENE OBJECT 90 + k, 120, 200 - k

    ' Un montante = 4 vertici + 1 quad, nel punto interpolato.
    SCENE VERTEX px - DW, 0, pz, 0, 1
    SCENE VERTEX px - DW, H, pz, 0, 0
    SCENE VERTEX px + DW, H, pz, 1, 0
    SCENE VERTEX px + DW, 0, pz, 1, 1
    SCENE QUAD 0, 1, 2, 3
  NEXT i

  ' Un traverso in cima, dagli stessi due punti: chiude la fila e mostra che
  ' l'interpolazione vale per qualunque coppia di quote, non solo per terra.
  SCENE OBJECT 220, 220, 220
  SCENE VERTEX X0 - DW, H, Z0, 0, 0
  SCENE VERTEX X1 - DW, H, Z1, 1, 0
  SCENE VERTEX X1 + DW, H, Z1, 1, 1
  SCENE VERTEX X0 + DW, H, Z0, 0, 1
  SCENE QUAD 0, 1, 2, 3

  SCENE RENDER

  PRINT "assi="; N + 1
  PRINT "verts="; SCENE.VERTS(); " tris="; SCENE.TRIS()
  PRINT "pixels="; SCENE.PIXELS()
  PRINT "hash="; SCENE.HASH()
END SUB
