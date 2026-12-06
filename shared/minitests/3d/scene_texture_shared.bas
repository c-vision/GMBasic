' MiniTest 3D: banco texture CONDIVISO fra caricamenti (P8/TEX-SHARE).
' L'invariante è: il SECONDO `SCENE LOAD` della stessa immagine non consuma slot
' (misura `d2` = TEXSLOTS prima − dopo = 0) e la geometria si somma lo stesso
' (8 vertici = due copie del quad).
' Solo il secondo caricamento è misurato: il banco non si svuota con `SCENE RESET`
' e sull'IL vive per tutta la sessione host, quindi anche il PRIMO caricamento può
' trovare l'immagine già in banco. Il costo del primo caricamento lo prova
' `3d/scene_load_gltf.bas`, che conta gli slot occupati.
' EXPECT: d2= 0|verts= 8
' ASSET-REFS: scene_load_gltf_tex.gltf, scene_alpha.png, scene_load_gltf_bin.bin
IMPORT SCENE

SUB Main()
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255

  ' 1 immagine (scene_alpha.png): un solo slot, come prima della condivisione.
  SCENE LOAD "scene_load_gltf_tex.gltf"

  ' Stessa immagine, secondo caricamento: NESSUNO slot nuovo (chiave = file canonico).
  f1 = SCENE.TEXSLOTS()
  SCENE LOAD "scene_load_gltf_tex.gltf"
  f2 = SCENE.TEXSLOTS()

  PRINT "d2="; f1 - f2
  PRINT "verts="; SCENE.VERTS()
END SUB
