' HereBeDragons.bas — scena ispirata a kosua20/herebedragons nel motore SCENE.
' Prato texturizzato (terrain-grass.png), cielo al tramonto (sky-sunset.png), drago,
' scimmia e macchina fotografica su treppiede caricati da glTF (SCENE LOAD: materiali,
' normali, texture per oggetto).
' La macchina fotografica (`models/antique-camera/`) è il modello che mostra le TEXTURE
' MULTIPLE: due materiali con due PNG diversi (corpo e treppiede) nello STESSO oggetto,
' quindi due slot del banco e un cambio di texture a metà mesh. Drago, scimmia e mount
' sono asset RICHIESTI e versionati (models/README.md, gate degli asset): se mancano o
' non si caricano, il sample si ferma con l'errore del motore, senza personaggi di
' riserva.
' ASSET-REFS: allow-missing sky-sunset.png, terrain-grass.png
' I modelli: dragon-evolved.glb — Quaternius (CC0); capuchin.glb — Poly by Google
' (CC BY 3.0); antique-camera — UX3D via Khronos glTF Sample Assets (CC0 1.0, texture
' ridotte a 512 e nodi a scala 0.30: la demo è a scala 36 unità).
' Le texture-foto sono locali e opzionali: se mancano, il sample usa i fallback versionati
' sky-fallback.png/grass-fallback.png, quindi un clone pulito ha comunque cielo e prato.
' Loop e frame hero in `bin/` (l'uscita del runner, gitignored): `SCENE SAVE` non crea
' cartelle, e la copertina `HereBeDragons.png` (gitignored) non viene riscritta: l'hero
' esce separato in `bin/here_be_dragons_hero.png`.
' Rigenerazione completa: `bash shared/samples/3d/HereBeDragons.sh`.

IMPORT SCENE

SUB Main ()
  SCENE SMOOTH ON
  SCENE AA OFF
  SCENE TWOSIDED ON

  NF = 360
  HERO = 90

  ' La scena si costruisce UNA volta: RESET azzererebbe il banco texture e i GLB
  ' verrebbero riletti/decodificati a ogni frame (e dopo 8 slot resterebbero senza).
  SCENE VIEW 640, 360, 52
  ' Le due texture-foto (sky-sunset/terrain-grass) sono locali e non versionate
  ' (provenienza non dichiarata): se mancano si usano i fallback versionati
  ' sky-fallback.png/grass-fallback.png, così un clone pulito mostra lo stesso
  ' tramonto e lo stesso prato. I due fallback sono asset RICHIESTI: il gate degli
  ' asset li controlla, e se mancassero il sample si ferma con l'errore del motore
  ' invece di disegnare in silenzio un fondo nero e una scacchiera.
  TRY
    SCENE TEXTURE 2, "sky-sunset.png"
  CATCH e AS ERR
    PRINT "sky-sunset.png assente: uso il gradiente di fallback"
    SCENE TEXTURE 2, "sky-fallback.png"
  END TRY
  SCENE SKY 2, 0

  TRY
    SCENE TEXTURE 1, "terrain-grass.png"
  CATCH e AS ERR
    PRINT "terrain-grass.png assente: uso il prato di fallback"
    SCENE TEXTURE 1, "grass-fallback.png"
  END TRY
  SCENE LAMP 0, 0, 9, 0, 26, 24

  ' prato: un quad grande, la texture si ripete 12 volte (UV 0..12)
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -18, 0, -18, 0, 12
  SCENE VERTEX -18, 0, 18, 0, 0
  SCENE VERTEX 18, 0, 18, 12, 0
  SCENE VERTEX 18, 0, -18, 12, 12
  SCENE QUAD 0, 1, 2, 3

  ' Drago e scimmia da glTF: materiali nel file (palette o PNG), normali per vertice e
  ' texture PER OGGETTO, così il prato tiene la sua. Senza TRY di proposito: un modello
  ' mancante o rotto è un errore esplicito del motore, non una scena diversa in silenzio.
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "models/dragon-evolved.glb"
  SCENE OBJPOS -3.5, 3.0, 6.5, 10

  SCENE OBJECT 255, 255, 255
  SCENE LOAD "models/capuchin.glb"
  SCENE OBJPOS 5.5, 0, 1.5, -25

  ' Macchina fotografica su treppiede: DUE materiali testurizzati (corpo e treppiede su
  ' PNG distinti) in UN oggetto — è il caso che il supporto multi-texture serve a
  ' mostrare, non solo a testare. Un solo SCENE LOAD: i due materiali restano nello
  ' stesso oggetto e cambiano texture per triangolo.
  SCENE OBJECT 255, 255, 255
  SCENE LOAD "models/antique-camera/antique-camera.gltf"
  SCENE OBJPOS 2.0, 0, 6.0, 0

  FOR fr = 0 TO NF - 1
    arc = fr * 360.0 / NF * 3.14159265358979 / 180.0
    ang = fr * 360.0 / NF

    ' sole 3/4 alto: ruota con l'orbita, così ogni lato ha gradiente
    SCENE LIGHT COS(arc + 0.55) * 0.62, 0.78, SIN(arc + 0.55) * 0.62, 245
    SCENE CAMERA COS(arc) * 19, 6.0, SIN(arc) * 19, 270 - ang, -6
    SCENE RENDER
    SCENE SAVE "bin/here_be_dragons_f" + TRIM(CSTR(fr)) + ".png"

    ' L'hero si ricalcola con SSAA 2x: il video resta veloce, la copertina pulita.
    IF fr = HERO THEN
      SCENE AA ON
      SCENE RENDER
      SCENE SAVE "bin/here_be_dragons_hero.png"
      SCENE AA OFF
    END IF
  NEXT fr

  PRINT "frame totali: "; NF; "  hero: frame " + CSTR(HERO)
  PRINT "vertici="; SCENE.VERTS(); "  triangoli="; SCENE.TRIS(); "  hash="; SCENE.HASH()
END SUB
