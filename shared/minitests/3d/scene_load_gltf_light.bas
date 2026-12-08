' EXPECT: full= 6316128|amb= 1118481|side= 1118481|flat= 6316128|skew= 2763306
' ASSET-REFS: scene_load_gltf_bin.gltf, scene_load_gltf_bin.bin, scene_load_gltf_side.gltf, scene_load_gltf_side.bin, scene_load_gltf_flat.gltf, scene_load_gltf_scale.gltf, scene_load_gltf_scale.bin
' scene_load_gltf_light — un glTF con NORMAL porta `SCENE LIGHT` PER PIXEL (M-LIGHT-D).
'
' Il loader glTF (`gmb_3d_mesh_io.c`) legge l'attributo `NORMAL`, lo trasforma con la
' matrice del nodo e lo passa a `gmb_scene_vertex_n`: la mesh che ne esce dichiara le
' normali di vertice, quindi la direzionale la applica il kernel per pixel e non la
' tabella per faccia. Questo test lo blinda con quattro misure sullo stesso quad
' (4 vertici, 2 triangoli), tutte a texture uniforme 1 cella (0x606060) e tinta bianca:
'
'   full  scene_load_gltf_bin.gltf (NORMAL = 0,0,-1) e sole da -z: le normali guardano
'         la luce → faccia piena;
'   amb   stesso file, sole da +y: le normali sono di taglio → resta il fondo del
'         percorso per pixel (18%, non il 40/255 della tabella per faccia);
'   side  scene_load_gltf_side.gltf: geometria IDENTICA (piatta, guarda -z) ma NORMAL
'         dichiarate = 1,0,0. Col sole da -z vince la normale del FILE, non quella
'         geometrica: se il loader ignorasse NORMAL questo caso darebbe `full`;
'   flat  scene_load_gltf_flat.gltf (senza NORMAL): resta il percorso per faccia di
'         sempre, e col sole di fronte dà ancora la faccia piena — i due percorsi non
'         si sommano e le mesh senza normali non cambiano;
'   skew  scene_load_gltf_scale.gltf: stesso quad con NORMAL oblique (0.707, 0, -0.707)
'         e nodo con SCALA NON UNIFORME [3, 1, 1], sole da +x. La normale va portata in
'         scena con la TRASPOSTA INVERSA della 3x3 (non con la 3x3, che la piegherebbe
'         verso l'asse allungato): N = (0.316, 0, -0.949), N·L = 0.316, luce
'         112 = 255 * (0.18 + 0.82 * 0.316) e pixel 42. Con la 3x3 pura N sarebbe
'         (0.973, 0, -0.229), N·L = 0.973 e il pixel salirebbe a 91: è la differenza
'         che questo caso blocca (misurata rimettendo la 3x3: 5987163 invece di
'         2763306).
'
' Le fixture sono minime e condivise con `scene_load_gltf.bas` (stesso layout di 136
' byte: POSITION, NORMAL, TEXCOORD_0, indici uint16); `side` è la copia del `.bin`
' con le dodici `float` delle normali messe a 1,0,0.
IMPORT SCENE

SUB Main()
  ' 1) NORMAL verso la luce: faccia piena.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_bin.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  PRINT "full="; SCENE.PIXEL(8, 8)

  ' 2) Stesse normali, sole di taglio: fondo per pixel (18%), non 40/255.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_bin.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 1, 0, 255
  SCENE RENDER
  PRINT "amb="; SCENE.PIXEL(8, 8)

  ' 3) Geometria piatta verso -z, NORMAL del file verso +x: decide la normale del file.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_side.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  PRINT "side="; SCENE.PIXEL(8, 8)

  ' 4) Senza NORMAL resta il percorso per faccia.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_flat.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  PRINT "flat="; SCENE.PIXEL(8, 8)

  ' 5) Scala NON uniforme: la normale si trasforma con la trasposta inversa.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_scale.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 1, 0, 0, 255
  SCENE RENDER
  PRINT "skew="; SCENE.PIXEL(8, 8)
END SUB
