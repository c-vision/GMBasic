' SCENE LOAD — geometria da file (piano 3D, P8/M-MESH).
'
' Lo stesso cubo in due formati diversi: `models/cube.obj` (il sorgente d'autore) e
' `models/cube.gmbscene` (il documento `gmb-3d` kind:"mesh" che ne ricava
' `tools/basic/obj2gmbscene.bas`). Il primo si carica nell'oggetto 1, il secondo
' nell'oggetto 2 con il secondo argomento — cioè senza spostare l'oggetto corrente,
' che resta il 2 e riceve i due vertici finali.
'
' ASSET-REFS: allow-missing non_esiste.obj   (caso negativo: il file non c'è di proposito)
' La scena si disegna senza finestra: RENDER lavora nel target e si leggono i conteggi
' e l'hash del frame, quindi il risultato è identico su C99Native, IL, PCode e VM/C.
IMPORT SCENE

SUB Main()
  SCENE RESET
  SCENE VIEW 160, 120, 60

  ' Oggetto 1: il cubo dall'OBJ (20 vertici d'angolo, 12 triangoli), spostato a sinistra.
  SCENE OBJECT 200, 60, 60
  SCENE LOAD "models/cube.obj"
  SCENE OBJPOS -1.5, 0, 0, 0

  ' Oggetto 2: lo stesso cubo dal documento gmb-3d. Il LOAD qui NON ha secondo
  ' argomento: la geometria va nell'oggetto corrente (il 2), come i VERTEX dopo.
  SCENE OBJECT 60, 120, 220
  SCENE LOAD "models/cube.gmbscene"
  SCENE OBJPOS 1.5, 0, 0, 0
  SCENE VERTEX -1, -1, 2, 0, 0
  SCENE VERTEX 1, -1, 2, 1, 0

  PRINT "v="; SCENE.VERTS()
  PRINT "t="; SCENE.TRIS()

  ' Un file che non c'e' e' un errore catturabile: la scena resta intatta.
  TRY
    SCENE LOAD "models/non_esiste.obj"
  CATCH e AS ERR
    PRINT "err= 1"
  END TRY
  PRINT "keep= "; SCENE.VERTS(); "/"; SCENE.TRIS()

  ' Camera frontale sul lato +z: i due cubi sono affiancati e si vedono entrambi.
  SCENE CAMERA 0, 0, 8, 180, 0
  SCENE LIGHT 0.3, -1, 0.6, 100
  SCENE RENDER
  PRINT "drawn= "; SCENE.DRAWN()
  PRINT "hash= "; SCENE.HASH()
END SUB
