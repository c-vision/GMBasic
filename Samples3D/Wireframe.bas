' Wireframe.bas — `SCENE LINE`: il filo di ferro è GEOMETRIA, non un overlay.
'
' Prima di questo verbo l'unico wireframe era `SCENE DEBUG 1`: un overlay
' diagnostico che non scrive la profondità, non ha tinta e non si può posare su un
' oggetto. `SCENE LINE` è un segmento come VERTEX/QUAD è geometria: passa dal clip
' dei sei piani, dal depth test e dal buffer di id di SCENE PICK, e si trasforma
' con l'OBJPOS dell'oggetto che lo dichiara.
'
' Cosa mostra:
'   * un cubo pieno (SCENE BOX, tinta blu) con i suoi 12 spigoli come segmenti
'     gialli: i fili davanti coprono il cubo, quelli dietro restano nascosti dal
'     depth test — è la prova che LINE non è un overlay;
'   * la forma con l'oggetto esplicito (`SCENE LINE 2, …`) per aggiungere gli assi
'     senza cambiare l'oggetto corrente;
'   * 8 frame di rotazione: lo stesso cubo, gli stessi 12 spigoli, yaw diverso.
IMPORT SCENE

SUB Main()
  NF = 8
  SCENE VIEW 160, 120, 55
  total = 0
  last = 0

  FOR fr = 0 TO NF - 1
    ang = fr * 360.0 / NF

    SCENE RESET
    SCENE CAMERA 0, 0, -5.5, 0, -12

    ' Oggetto 1: il cubo pieno, orientato dal frame.
    SCENE OBJECT 40, 90, 200
    SCENE OBJPOS 0, 0, 0, ang
    SCENE BOX -1, -1, -1, 1, 1, 1

    ' Oggetto 2: gli spigoli. Tinta gialla e luce piena (255).
    SCENE OBJECT 255, 230, 90
    SCENE OBJPOS 0, 0, 0, ang

    ' Faccia y = -1 (4 spigoli).
    SCENE LINE -1, -1, -1, 1, -1, -1
    SCENE LINE 1, -1, -1, 1, -1, 1
    SCENE LINE 1, -1, 1, -1, -1, 1
    SCENE LINE -1, -1, 1, -1, -1, -1

    ' Faccia y = +1 (4 spigoli).
    SCENE LINE -1, 1, -1, 1, 1, -1
    SCENE LINE 1, 1, -1, 1, 1, 1
    SCENE LINE 1, 1, 1, -1, 1, 1
    SCENE LINE -1, 1, 1, -1, 1, -1

    ' I 4 montanti.
    SCENE LINE -1, -1, -1, -1, 1, -1
    SCENE LINE 1, -1, -1, 1, 1, -1
    SCENE LINE 1, -1, 1, 1, 1, 1
    SCENE LINE -1, -1, 1, -1, 1, 1

    ' Assi dell'oggetto 2 con la forma esplicita: il corrente resta l'oggetto 2,
    ' ma il primo argomento dice a chi appartengono i segmenti.
    SCENE LINE 2, 0, 0, 0, 0, 0, 2

    SCENE RENDER
    total = total + SCENE.PIXELS()
    last = SCENE.HASH()
  NEXT fr

  PRINT "frame="; NF
  PRINT "pixel totali="; total
  PRINT "ultimo hash="; last
  PRINT "tris ultimo frame="; SCENE.TRIS(); " verts="; SCENE.VERTS()
END SUB
