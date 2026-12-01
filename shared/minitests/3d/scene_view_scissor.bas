' EXPECT: dentro= 1090453504  fuori= 1073741994  bordo= 1090453504  oltre= 1073741994  clip= 1  fuori_pagina= 1073741994|fine
' scene_view_scissor — `SCENE VIEW x, y, w, h, fov`: il frame 3D dentro un sotto-rettangolo
' della pagina 2D, con scissor ai bordi (P3, §4.2: split-screen e pannelli 3D/HUD).
'
' La forma a tre argomenti (VIEW w, h, fov) resta identica: la copia di PRESENT parte
' dall'angolo in alto a sinistra. La forma a cinque aggiunge l'origine (x, y) nella pagina.
'
' Proprietà verificate, tutte headless e deterministiche:
'   1. dentro il pannello la pagina riceve il colore reso (rosso 0xFF0000, impacchettato
'      dalla pagina come 0x40000000|RGB);
'   2. fuori dal pannello la pagina resta quella di prima (CLEAR 1 → 0x40000AAA): PRESENT
'      scrive solo il rettangolo, non tocca il resto (HUD e sprite restano leggibili);
'   3. il bordo destro del pannello c'è e il pixel subito fuori no;
'   4. un pannello che sborda a destra e in basso viene TRONCATO ai bordi della pagina
'      (scissor), e l'ultimo pixel utile della pagina è comunque scritto;
'   5. un pannello interamente fuori pagina non scrive nulla e non è un errore.
IMPORT SCENE
IMPORT GRAPHICS

SUB Main()
  DIM v AS LONG
  DIM dentro AS LONG, fuori AS LONG, oltre AS LONG, bordo AS LONG, fp AS LONG

  CANVAS NEW 40, 30 INTO pg
  CANVAS USE pg

  ' ── 1. pannello 16x10 in (20, 12): tutto dentro la pagina ────────────────
  CANVAS CLEAR pg, 1
  CANVAS GET pg, 0, 0 INTO fuori
  SCENE RESET
  SCENE VIEW 20, 12, 16, 10, 60
  SCENE OBJECT 255, 0, 0
  SCENE VERTEX -3, -3, 0, 0, 1
  SCENE VERTEX  3, -3, 0, 1, 1
  SCENE VERTEX  3,  3, 0, 1, 0
  SCENE VERTEX -3,  3, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE RENDER
  SCENE PRESENT

  CANVAS GET pg, 21, 13 INTO dentro      ' primo pixel del pannello
  CANVAS GET pg, 5, 5 INTO v             ' fuori: resta lo sfondo
  CANVAS GET pg, 34, 13 INTO bordo       ' ultimo pixel del pannello (20+16-2)
  CANVAS GET pg, 36, 13 INTO oltre       ' subito a destra: sfondo

  ' ── 2. pannello che sborda: (30, 24) 16x10 su pagina 40x30 ──────────────
  '    resta visibile la parte 10x6; il resto è troncato, non riportato altrove.
  CANVAS CLEAR pg, 1
  SCENE VIEW 30, 24, 16, 10, 60
  SCENE RENDER
  SCENE PRESENT
  CANVAS GET pg, 39, 29 INTO v           ' ultimo pixel della pagina: scritto
  clip = 0
  IF v = dentro THEN clip = 1            ' stesso rosso del pannello (nessuno wrap)
  CANVAS GET pg, 5, 5 INTO v
  IF v <> fuori THEN clip = 0            ' fuori dal pannello resta lo sfondo

  ' ── 3. pannello interamente fuori pagina: nessuna scrittura ─────────────
  CANVAS CLEAR pg, 1
  SCENE VIEW 60, 40, 16, 10, 60
  SCENE RENDER
  SCENE PRESENT
  CANVAS GET pg, 20, 15 INTO fp

  PRINT "dentro="; dentro; " fuori="; fuori; " bordo="; bordo;
  PRINT " oltre="; oltre; " clip="; clip; " fuori_pagina="; fp
  PRINT "fine"

  IF dentro = fuori THEN
    PRINT "ERRORE: PRESENT non ha scritto il pannello (stesso valore dello sfondo)"
  END IF
  IF bordo <> dentro THEN
    PRINT "ERRORE: il bordo del pannello non e' quello reso"
  END IF
  IF oltre = dentro THEN
    PRINT "ERRORE: la copia sborda oltre il pannello (nessuno scissor)"
  END IF
  IF clip = 0 THEN
    PRINT "ERRORE: il pannello che sborda non e' stato troncato ai bordi della pagina"
  END IF
  IF fp <> fuori THEN
    PRINT "ERRORE: un pannello interamente fuori pagina ha scritto nella pagina"
  END IF
END SUB
