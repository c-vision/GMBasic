' Framing.bas — la spaziatura corretta si vede solo in prospettiva.
'
' Un framing in stile RogCAD: dati DUE punti 3D e un numero N, si producono N+1
' posizioni a passo regolare lungo il segmento che li unisce, e in ognuna si pianta
' un montante. Serve a mettere una fila di listelli senza calcolare a mano ogni quota.
'
' Qui il generatore è interpolazione lineare (due righe) e ogni posizione diventa un
' montante con SCENE VERTEX + SCENE QUAD: quattro vertici, cioè una mesh. Per i
' segmenti c'è SCENE LINE (vedi Wireframe.bas).
'
' Cosa mostra:
'   * il passo è COSTANTE nel mondo: due montanti consecutivi distano sempre le
'     stesse unità, da vicino a lontano;
'   * sullo schermo il passo si COMPRIME con la profondità (divisione prospettica
'     x/w, y/w): i montanti vicini sono larghi decine di pixel, gli ultimi pochi.
'     Un passo uguale sullo schermo vorrebbe dire proiezione ortografica;
'   * la fila corre anche di lato (X cresce insieme a Z), quindi l'interpolazione è
'     fra due punti 3D qualsiasi, non lungo un solo asse.
IMPORT SCENE

SUB Main()
  N = 12                 ' intervalli: i montanti sono N + 1
  H = 1.4                ' altezza del montante (y = altezza)
  DW = 0.07              ' semilarghezza: senza spessore non si vede

  SCENE VIEW 200, 140, 55
  SCENE CAMERA 0, 2.4, -7, 0, -6

  ' Pavimento: serve a leggere la profondità sotto la fila.
  SCENE OBJECT 30, 40, 70
  SCENE VERTEX -6, 0, 0, 0, 0
  SCENE VERTEX 6, 0, 0, 1, 0
  SCENE VERTEX 6, 0, 40, 1, 1
  SCENE VERTEX -6, 0, 40, 0, 1
  SCENE QUAD 0, 3, 2, 1

  ' I DUE punti del framing: vicino a sinistra, lontano a destra.
  X0 = -2.5
  Z0 = 2.0
  X1 = 2.5
  Z1 = 34.0

  FOR i = 0 TO N
    t = i * 1.0 / N
    px = X0 + (X1 - X0) * t
    pz = Z0 + (Z1 - Z0) * t

    ' Tinta che scorre col passo: distingue un montante dall'altro.
    SCENE OBJECT 90 + i * 12, 120, 200 - i * 12

    ' Un montante = 4 vertici + 1 quad, nel punto interpolato.
    SCENE VERTEX px - DW, 0, pz, 0, 1
    SCENE VERTEX px - DW, H, pz, 0, 0
    SCENE VERTEX px + DW, H, pz, 1, 0
    SCENE VERTEX px + DW, 0, pz, 1, 1
    SCENE QUAD 0, 1, 2, 3
  NEXT i

  SCENE RENDER
  PRINT "assi="; N + 1; " pixels="; SCENE.PIXELS()
END SUB
