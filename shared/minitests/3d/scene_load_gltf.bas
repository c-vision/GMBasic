' EXPECT: binv= 4|bint= 2|binc= 15856113|datav= 4|datat= 2|datac= 15856113|flat= 15987699|tex= 16711680|texd= 2|multil= 16515072|multir= 253|multid= 4|mixv= 8|mixt= 4|mixl= 16515072|mixr= 8355839|appv= 32|appt= 16|appl= 16515072|appr= 253
' ASSET-REFS: scene_load_gltf_bin.gltf, scene_load_gltf_data.gltf, scene_load_gltf_tex.gltf, scene_load_gltf_flat.gltf, scene_load_gltf_multi.gltf, scene_load_gltf_mixed.gltf, scene_load_gltf_bin.bin, scene_alpha.png, scene_red.png, scene_blue.png
' scene_load_gltf — SCENE LOAD con glTF 2.0: buffer .bin affiancato e data:,
' NORMAL, primitive mode 5/6 e baseColorTexture PNG.
'
' Le fixture sono minime (un quad, 4 vertici, 2 triangoli) e hanno lo stesso
' layout di 136 byte: POSITION (48 B), NORMAL (48 B), TEXCOORD_0 (32 B),
' indici uint16 (8 B). Cambiano solo i 4 indici: 3,2,0,1 per la strip e
' 0,3,2,1 per il fan. Il quad è lo stesso di scene_normals.bas, così i pixel
' con la lampada sono confrontabili con il percorso flat di quel test.
'
'   1. scene_load_gltf_bin.gltf + .bin: NORMAL, mode 5 (strip).
'      binc deve dare il centro illuminato 15856113, non l'ambiente.
'   2. scene_load_gltf_data.gltf: stesso buffer in data: base64, mode 6 (fan).
'      datac = binc: il percorso del buffer non cambia la geometria.
'   3. scene_load_gltf_flat.gltf: stessa geometria SENZA NORMAL.
'      flat = 15987699 (il centro del percorso flat di scene_normals): la
'      differenza con binc dimostra che la NORMAL del glTF è usata davvero.
'   4. scene_load_gltf_tex.gltf: materiale con baseColorTexture su
'      scene_alpha.png (8x8, centro rosso opaco): tex = 16711680 e drawn = 2.
'   5. scene_load_gltf_multi.gltf: DUE materiali con due PNG diversi (rosso e
'      blu) su due quad affiancati. Un solo SCENE LOAD, un solo oggetto: il
'      quad a sinistra esce rosso e quello a destra blu, cioè i due slot del
'      banco sono agganciati per materiale e non solo il primo (difetto di
'      prima: tutta la mesh prendeva la prima baseColorTexture).
'   6. scene_load_gltf_mixed.gltf: materiale 0 testurizzato (rosso) e materiale 1
'      a sola tinta (baseColorFactor blu) — il modello MISTO: l'immagine va nel
'      suo slot per triangolo, la tinta dei materiali senza texture finisce nella
'      palette 16x1 che resta la texture dell'oggetto. Sono 2 slot, non 1.
'   7. LOAD su un oggetto NON vuoto: un box (24 vertici, 12 triangoli) e poi il
'      modello a due materiali nella stessa `SCENE OBJECT`. I triangoli del file
'      si ribasano sui vertici già presenti (32/16 e non 8/16): senza lo
'      spostamento le facce del modello finiscono sulla geometria del box.
IMPORT SCENE

SUB Main()
  ' 1) .gltf con buffer esterno, NORMAL e strip (mode 5).
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255, 0, 40
  SCENE LOAD "scene_load_gltf_bin.gltf"
  PRINT "binv="; SCENE.VERTS()
  PRINT "bint="; SCENE.TRIS()
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LAMP 0, 0, 0, -2, 10, 255
  SCENE RENDER
  PRINT "binc="; SCENE.PIXEL(8, 8)

  ' 2) stesso buffer in data: base64, fan (mode 6).
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255, 0, 40
  SCENE LOAD "scene_load_gltf_data.gltf"
  PRINT "datav="; SCENE.VERTS()
  PRINT "datat="; SCENE.TRIS()
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LAMP 0, 0, 0, -2, 10, 255
  SCENE RENDER
  PRINT "datac="; SCENE.PIXEL(8, 8)

  ' 3) senza NORMAL: il percorso flat resta quello di P4.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255, 0, 40
  SCENE LOAD "scene_load_gltf_flat.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LAMP 0, 0, 0, -2, 10, 255
  SCENE RENDER
  PRINT "flat="; SCENE.PIXEL(8, 8)

  ' 4) texture: il quad bianco prende il rosso dal PNG del materiale.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_tex.gltf"
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE RENDER
  PRINT "tex="; SCENE.PIXEL(8, 8)
  PRINT "texd="; SCENE.DRAWN()

  ' 5) due materiali testurizzati: un oggetto, due slot, due colori a schermo.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_multi.gltf"
  SCENE CAMERA 0, 0, -12, 0, 0
  SCENE RENDER
  PRINT "multil="; SCENE.PIXEL(20, 32)
  PRINT "multir="; SCENE.PIXEL(44, 32)
  PRINT "multid="; SCENE.DRAWN()

  ' 6) modello misto: immagine per triangolo + palette per il materiale a tinta.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "scene_load_gltf_mixed.gltf"
  PRINT "mixv="; SCENE.VERTS()
  PRINT "mixt="; SCENE.TRIS()
  SCENE CAMERA 0, 0, -12, 0, 0
  SCENE RENDER
  PRINT "mixl="; SCENE.PIXEL(20, 32)
  PRINT "mixr="; SCENE.PIXEL(44, 32)

  ' 7) LOAD che si accoda a un oggetto non vuoto: indici ribasati.
  SCENE RESET
  SCENE VIEW 64, 64, 60
  SCENE OBJECT 255, 255, 255
  SCENE BOX -0.5, -0.5, 0, 0.5, 0.5, 1
  SCENE LOAD "scene_load_gltf_multi.gltf"
  PRINT "appv="; SCENE.VERTS()
  PRINT "appt="; SCENE.TRIS()
  SCENE CAMERA 0, 0, -12, 0, 0
  SCENE RENDER
  PRINT "appl="; SCENE.PIXEL(20, 32)
  PRINT "appr="; SCENE.PIXEL(44, 32)
END SUB
