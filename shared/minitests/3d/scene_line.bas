' MiniTest 3D: SCENE LINE — segmento 3D con profondità (P8/M-LINE).
'
' L'invariante è che un segmento sia GEOMETRIA della scena, non un overlay: i suoi
' pixel passano dal depth test, portano l'id dell'oggetto (SCENE PICK) e cadono
' nella tinta dell'oggetto. Si controllano anche le cose che distinguono LINE
' da SCENE DEBUG:
'   * la forma a 7 argomenti scrive nell'oggetto indicato senza cambiare il
'     corrente (la riga verticale, dichiarata dopo, resta dell'oggetto 2);
'   * la forma esplicita colpisce l'oggetto NOMINATO anche quando il corrente è
'     un altro (seconda fase: corrente verde, segmento all'oggetto 1 rosso);
'   * un segmento DIETRO la camera è scartato dal clip, senza errori e senza pixel.
' EXPECT: id_h= 1|id_v= 2|col_h= 16711680|pixels= 152|tris= 0  verts= 0|o_id= 1|o_col= 16711680
IMPORT SCENE

SUB Main()
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE PICK on

  ' Orizzonte rosso sull'oggetto 1 (corrente).
  SCENE OBJECT 255, 0, 0
  SCENE LINE -1, 0, 0, 1, 0, 0

  ' Oggetto 2 verde: la prossima linea esplicita va all'OGGETTO 1, non a questo.
  SCENE OBJECT 0, 255, 0
  SCENE LINE 1, 0, -1, 0, 0, 1, 0

  ' Verticale sull'oggetto CORRENTE (2): se la forma esplicita avesse cambiato il
  ' corrente, questa sarebbe finita sull'oggetto 1.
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
  ' il corrente è un altro. Scena minima e separata, così l'invariante è isolata:
  ' oggetto 1 rosso, oggetto 2 verde e CORRENTE; il segmento va all'oggetto 1.
  ' Se `o` fosse ignorato (o sbagliato) il pixel sarebbe verde con id 2.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE PICK on
  SCENE OBJECT 255, 0, 0
  SCENE OBJECT 0, 255, 0
  SCENE LINE 1, -1, 0.5, 0, 1, 0.5, 0
  SCENE RENDER

  PRINT "o_id="; SCENE.PICK(20, 22)
  PRINT "o_col="; SCENE.PIXEL(20, 22)

  ' Errore catturabile, non un no-op silenzioso: senza oggetto corrente il verbo
  ' rifiuta con il messaggio canonico del runtime (TRY/ON ERROR su tutte le gambe).
  SCENE RESET
  TRY
    SCENE LINE 0, 0, 0, 1, 1, 1
    PRINT "BAD-line"
  CATCH e AS ERR
  END TRY
END SUB
