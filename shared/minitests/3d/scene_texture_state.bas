' EXPECT: save_noslot= 1|save_hash= 1|tex_save_noslot= 1|tex_save_hash= 1|reset_keep= 1
' P11.1a (seguito) — `SCENE SAVE` NON tocca la texture corrente.
'
' La divergenza annotata in P11.1a ("sulle gambe gestite il SAVE lascia l'immagine
' salvata come texture corrente") è stata misurata e NON esiste: `gmb_scene_save`
' chiama solo `gmb_3d_target_capture_png`, su tutte e quattro le gambe.
'
' TUTTE le misure sono RELATIVE (prima/dopo), mai assolute: il banco texture vive
' per PROCESSO e non si svuota con `SCENE RESET` (regola TEX-SHARE, serve a non
' ri-decodificare la stessa immagine). Nel gate di parità PCode, IL e VM/C girano
' nello stesso processo, IL dopo PCode: l'oracolo assoluto `slots_before= 8` era
' vero solo sulla gamba che gira per prima, e su IL dava 7. Una misura relativa
' vale in tutti e due i casi (banco vuoto o già occupato).
'
'   * save_noslot = 1: il SAVE non consuma slot (TEXSLOTS prima = dopo);
'   * save_hash = 1: una scena identica ricostruita dopo il SAVE ha lo stesso
'     frame, cioè il frame salvato non è diventato il materiale della scena;
'   * tex_save_noslot = 1: con una texture già dichiarata, un secondo SAVE non
'     cambia il numero di slot liberi;
'   * tex_save_hash = 1: e non cambia il frame, quindi non ha sostituito la
'     texture corrente con l'immagine salvata;
'   * reset_keep = 1: `SCENE RESET` azzera geometria e ambiente ma TIENE il banco
'     texture: la stessa scena ricostruita dopo il RESET ha lo stesso frame. È la
'     condivisione P8/TEX-SHARE, una scelta dichiarata, non un difetto del SAVE.
'
' Il PNG di prova se lo costruisce la scena: nessun asset esterno, nessuna
' dipendenza dal cwd; lo stesso file viene riscritto a ogni esecuzione.
IMPORT SCENE

SUB Main()
  DIM h0 AS LONG
  DIM s0 AS LONG
  DIM ht AS LONG
  DIM st AS LONG

  ' A) scena di riferimento SENZA dichiarare nessuna texture: quad bianco.
  SCENE RESET
  SCENE VIEW 8, 8, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -1, -1, 0, 0, 0
  SCENE VERTEX  1, -1, 0, 1, 0
  SCENE VERTEX  1,  1, 0, 1, 1
  SCENE VERTEX -1,  1, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -2, 0, 0
  SCENE RENDER
  h0 = SCENE.HASH()
  s0 = SCENE.TEXSLOTS()

  ' Il SAVE non deve legare nessuna immagine e non deve prendere slot.
  SCENE SAVE "scene_tex_state_a.png"
  PRINT "save_noslot="; ABS(SCENE.TEXSLOTS() = s0)

  ' Stessa scena ricostruita: se il SAVE avesse legato il frame come texture,
  ' il quad bianco apparirebbe col colore del frame e l'hash cambierebbe.
  SCENE RESET
  SCENE VIEW 8, 8, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -1, -1, 0, 0, 0
  SCENE VERTEX  1, -1, 0, 1, 0
  SCENE VERTEX  1,  1, 0, 1, 1
  SCENE VERTEX -1,  1, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -2, 0, 0
  SCENE RENDER
  PRINT "save_hash="; ABS(SCENE.HASH() = h0)

  ' B) texture dichiarata: ora il quadro di riferimento ha il materiale.
  SCENE TEXTURE "scene_tex_state_a.png"
  SCENE RENDER
  ht = SCENE.HASH()
  st = SCENE.TEXSLOTS()

  ' Un SAVE con una texture corrente non deve toccare né il banco né il frame.
  SCENE SAVE "scene_tex_state_b.png"
  PRINT "tex_save_noslot="; ABS(SCENE.TEXSLOTS() = st)
  SCENE RENDER
  PRINT "tex_save_hash="; ABS(SCENE.HASH() = ht)

  ' SCENE RESET tiene il banco texture: la stessa scena ricostruita è identica.
  SCENE RESET
  SCENE VIEW 8, 8, 60
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -1, -1, 0, 0, 0
  SCENE VERTEX  1, -1, 0, 1, 0
  SCENE VERTEX  1,  1, 0, 1, 1
  SCENE VERTEX -1,  1, 0, 0, 1
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -2, 0, 0
  SCENE RENDER
  PRINT "reset_keep="; ABS(SCENE.HASH() = ht)
END SUB
