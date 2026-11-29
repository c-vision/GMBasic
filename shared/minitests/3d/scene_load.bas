' EXPECT: objv= 7|objt= 3|gsv= 4|gst= 2|keepv= 4|keepv2= 2|objsv= 28|objsv2= 30|drawn= 2
' ASSET-REFS: scene_load.obj, scene_load.gmbscene   (fixture accanto al test: forma
' controllata dal gate `tools/sh/check_3d_assets.sh`, che le legge in %REF)
' ASSET-REFS: allow-missing non_esiste_mai.obj   (caso negativo: il load DEVE fallire
' e la scena restare intatta, come per TEXTURE in scene_texture_file.bas)
' P8 — SCENE LOAD "file" [, o]: geometria da modello.
'
' Il comando aggiunge la geometria del file all'oggetto CORRENTE (quello di
' `SCENE OBJECT`) oppure all'oggetto indicato come secondo argomento. Formati
' scelti dal contenuto: qui si provano l'OBJ (un vertice per ANGOLO di faccia:
' il quad dà 4, il triangolo con indici negativi 3) e il documento `gmb-3d`
' kind:"mesh" — lo stesso che scrive `tools/basic/obj2gmbscene.bas`.
'
' Verificato anche l'ATOMICITÀ: un percorso inesistente è un errore catturabile
' e non tocca la scena (keepv/keepv2 restano i conteggi di prima), e il LOAD con
' `o` esplicito non sposta l'oggetto corrente (objsv/objsv2: il BOX dell'oggetto
' 1 più i 2 vertici dichiarati dopo nell'oggetto 2).
IMPORT SCENE

SUB Main()
  ' 1) OBJ: quad (4 angoli) + triangolo (3) = 7 vertici, 3 triangoli.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE OBJECT 200, 200, 200
  SCENE LOAD "scene_load.obj"
  PRINT "objv="; SCENE.VERTS()
  PRINT "objt="; SCENE.TRIS()

  ' 2) documento gmb-3d kind:"mesh": 4 vertici, 2 triangoli.
  SCENE RESET
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load.gmbscene"
  PRINT "gsv="; SCENE.VERTS()
  PRINT "gst="; SCENE.TRIS()

  ' 3) load atomico: il file che non c'è è un errore (catturato) e i conteggi
  '    restano quelli di prima, non un +0 silenzioso e non una scena a metà.
  TRY
    SCENE LOAD "non_esiste_mai.obj"
    PRINT "BAD-load"
  CATCH e AS ERR
  END TRY
  PRINT "keepv="; SCENE.VERTS()
  PRINT "keepv2="; SCENE.TRIS()

  ' 4) oggetto esplicito: BOX nell'oggetto 1 (24 vertici), poi LOAD nell'oggetto 1
  '    e due VERTEX nell'oggetto 2 (corrente, che NON deve essere cambiato).
  SCENE RESET
  SCENE OBJECT 100, 100, 100
  SCENE BOX -1, -1, -1, 1, 1, 1
  SCENE OBJECT 200, 100, 50
  SCENE LOAD "scene_load.gmbscene", 1
  PRINT "objsv="; SCENE.VERTS()
  SCENE VERTEX 0, 0, 0, 0, 0
  SCENE VERTEX 1, 0, 0, 0, 0
  PRINT "objsv2="; SCENE.VERTS()

  ' 5) la geometria caricata si disegna: un quad caricato da file e reso.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE OBJECT 255, 0, 0
  SCENE LOAD "scene_load.gmbscene"
  ' Camera sul lato +z con lo sguardo verso -z: il quad è frontale (winding
  ' antiorario visto da lì), quindi il RENDER lo disegna davvero.
  SCENE CAMERA 0, 0, 4, 180, 0
  SCENE RENDER
  PRINT "drawn="; SCENE.DRAWN()
END SUB
