' MiniTest 3D: SCENE LINE — segmento 3D con profondità (P8/M-LINE).
'
' L'invariante è che un segmento sia GEOMETRIA della scena, non un overlay: i suoi
' pixel portano l'id dell'oggetto (SCENE PICK) e cadono nella tinta dell'oggetto.
' Si controllano anche le cose che distinguono LINE da SCENE DEBUG:
'   * la forma a 7 argomenti non cambia l'oggetto corrente: la verticale
'     dichiarata dopo, senza `o`, resta dell'oggetto 2 (id_v= 2);
'   * la forma esplicita colpisce l'oggetto NOMINATO anche quando il corrente è
'     un altro e anche se quell'oggetto ha già ricevuto un segmento seguito da
'     segmenti di altri oggetti; le geometrie sono DIVERSE, così un run sbagliato
'     si vede (fase 2: riga 22 rossa con id 1, verticale verde con id 2);
'   * un segmento DIETRO un solido non compare dove il solido lo copre e resta
'     visibile fuori: è dichiarato DOPO l'occlusore, quindi al centro decide il
'     depth test, non l'ordine (fase 3);
'   * un segmento APPENA dietro un solido, a profondità quasi uguale, resta nascosto:
'     è il bias relativo del kernel (d*1.02+0.02, tolleranza anti z-fight per un
'     filo su una faccia coplanare) che decide, non l'assenza del depth test
'     (fase 4: al centro vince il solido, fuori dal solido il segmento c'è);
'   * un segmento DIETRO la camera è scartato dal clip, senza errori e senza pixel.
' EXPECT: id_h= 1|id_v= 2|col_h= 16711680|pixels= 114|tris= 0  verts= 0|ord_id= 1|ord_col= 16711680|ord_vert= 2|ord_px= 76|occ_id= 1|occ_col= 255|occ_vis= 2|occ_vcol= 16711680|near_id= 1|near_col= 255|near_vis= 2|near_vcol= 16711680
' pixels = 38 per segmento × 3 segmenti visibili (il quarto è dietro la camera).
IMPORT SCENE

SUB Main()
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE PICK on

  ' Orizzonte rosso sull'oggetto 1 (corrente).
  SCENE OBJECT 255, 0, 0
  SCENE LINE -1, 0, 0, 1, 0, 0

  ' Oggetto 2 verde: la prossima linea esplicita va all'OGGETTO 1, non a questo
  ' (x=0.5, così non coincide con la verticale dell'oggetto 2 dichiarata dopo).
  SCENE OBJECT 0, 255, 0
  SCENE LINE 1, 0.5, -1, 0, 0.5, 1, 0

  ' Verticale sull'oggetto CORRENTE (2): se la forma esplicita avesse cambiato il
  ' corrente, questa sarebbe finita sull'oggetto 1 (id 1 al posto di 2).
  SCENE LINE 0, -1, 0, 0, 1, 0

  ' Dietro la camera: il clip la scarta, nessun errore e nessun pixel.
  SCENE LINE 0, 0, -10, 1, 1, -10

  SCENE RENDER

  PRINT "id_h="; SCENE.PICK(20, 32)
  PRINT "id_v="; SCENE.PICK(32, 20)
  PRINT "col_h="; SCENE.PIXEL(20, 32)
  PRINT "pixels="; SCENE.PIXELS()
  PRINT "tris="; SCENE.TRIS(); " verts="; SCENE.VERTS()

  ' Forma esplicita `SCENE LINE o, ...`: colpisce l'oggetto NOMINATO anche quando
  ' il corrente è un altro. Qui il segmento dell'oggetto 1 arriva DOPO uno già
  ' accodato all'oggetto 2, con geometria DIVERSA (verticale in x=0 per l'oggetto
  ' 2, orizzontale a y=+0.5 per l'oggetto 1): se il run dell'oggetto 1 puntasse al
  ' segmento dell'oggetto 2 la riga 22 resterebbe sfondo e la verticale sarebbe
  ' rossa con id 1. PICK resta acceso: sopravvive a RESET.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE OBJECT 255, 0, 0
  SCENE OBJECT 0, 255, 0
  SCENE LINE 0, -1, 0, 0, 1, 0
  SCENE LINE 1, -1, 0.5, 0, 1, 0.5, 0
  SCENE RENDER

  PRINT "ord_id="; SCENE.PICK(20, 22)
  PRINT "ord_col="; SCENE.PIXEL(20, 22)
  PRINT "ord_vert="; SCENE.PICK(32, 20)
  PRINT "ord_px="; SCENE.PIXELS()

  ' Occlusione: quad blu a z=-1 (distanza 2), più stretto del segmento rosso a
  ' z=0 (distanza 3) e dichiarato PRIMA. Al centro vince il quad; fuori dal quad
  ' il segmento resta rosso con id 2. Il clip lo lascia passare e la linea è
  ' l'ultima dichiarata: se mancasse il depth test vincerebbe lei, non il quad.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE OBJECT 0, 0, 255
  SCENE VERTEX -0.5, -1, -1, 0, 1
  SCENE VERTEX  0.5, -1, -1, 1, 1
  SCENE VERTEX  0.5,  1, -1, 1, 0
  SCENE VERTEX -0.5,  1, -1, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE OBJECT 255, 0, 0
  SCENE LINE -1.5, 0, 0, 1.5, 0, 0
  SCENE RENDER

  PRINT "occ_id="; SCENE.PICK(32, 32)
  PRINT "occ_col="; SCENE.PIXEL(32, 32)
  PRINT "occ_vis="; SCENE.PICK(8, 32)
  PRINT "occ_vcol="; SCENE.PIXEL(8, 32)

  ' Profondità quasi uguale: il quad è a z=1 (distanza 4.0) e il segmento a
  ' z=1.15 (distanza 4.15), quindi il filo sta APPENA dietro il solido. Il kernel
  ' accetta un pixel della linea solo se non è più lontano di 4.0*1.02+0.02 =
  ' 4.10: 4.15 è fuori, al centro vince il quad. Se il bias fosse largo quanto lo
  ' scarto il centro sarebbe rosso con id 2; il segmento è dichiarato DOPO
  ' l'occlusore ed esce dai lati del quad (colonna 16: rosso con id 2), quindi a
  ' nasconderlo al centro è il confronto di profondità, non il clip né l'ordine.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE OBJECT 0, 0, 255
  SCENE VERTEX -0.5, -1, 1, 0, 1
  SCENE VERTEX  0.5, -1, 1, 1, 1
  SCENE VERTEX  0.5,  1, 1, 1, 0
  SCENE VERTEX -0.5,  1, 1, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE OBJECT 255, 0, 0
  SCENE LINE -1.5, 0, 1.15, 1.5, 0, 1.15
  SCENE RENDER

  PRINT "near_id="; SCENE.PICK(32, 32)
  PRINT "near_col="; SCENE.PIXEL(32, 32)
  PRINT "near_vis="; SCENE.PICK(16, 32)
  PRINT "near_vcol="; SCENE.PIXEL(16, 32)

  ' Errore catturabile, non un no-op silenzioso: senza oggetto corrente il verbo
  ' rifiuta, quindi BAD-line non compare (TRY su tutte le gambe).
  SCENE RESET
  TRY
    SCENE LINE 0, 0, 0, 1, 1, 1
    PRINT "BAD-line"
  CATCH e AS ERR
  END TRY
END SUB
