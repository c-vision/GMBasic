' HereBeDragons.bas — scena ispirata a kosua20/herebedragons nel motore SCENE.
' Prato texturizzato (terrain-grass.png), cielo al tramonto (sky-sunset.png), modelli OBJ
' (models/dragon.obj, models/monkey.obj) caricati con SCENE LOAD, SSAA 2x (SCENE AA).
' Loop in work/frames/, frame hero in HereBeDragons.png.
' Rigenerazione completa: `bash Samples3D/HereBeDragons.sh`.

IMPORT SCENE

SUB DrawDragon (ox AS DOUBLE, oz AS DOUBLE, yaw AS DOUBLE)
  SCENE OBJECT 130, 200, 185
  SCENE LOAD "models/dragon.obj"
  SCENE OBJPOS ox, 0, oz, yaw
END SUB

SUB DrawMonkey (ox AS DOUBLE, oz AS DOUBLE, yaw AS DOUBLE)
  SCENE OBJECT 240, 180, 120
  SCENE LOAD "models/monkey.obj"
  SCENE OBJPOS ox, 0, oz, yaw
END SUB

SUB Main()
  SCENE SMOOTH ON
  SCENE AA ON

  NF = 360
  HERO = 90

  FOR fr = 0 TO NF - 1
    arc = fr * 360.0 / NF * 3.14159265358979 / 180.0
    ang = fr * 360.0 / NF

    SCENE RESET
    ' RESET riporta il fov a 60: VIEW nel loop tiene il 52 dichiarato
    SCENE VIEW 640, 360, 52
    ' il cielo si riapplica ogni frame (RESET lo spegne); la texture corrente poi torna al prato
    SCENE TEXTURE 2, "sky-sunset.png"
    SCENE SKY 2, 0
    SCENE TEXTURE 1, "terrain-grass.png"
    ' sole 3/4 alto: le facce verso la camera restano chiare ma con gradiente
    SCENE LIGHT COS(arc + 0.55) * 0.62, 0.78, SIN(arc + 0.55) * 0.62, 245
    ' riempimento morbido al centro: le ombre non vanno a nero
    SCENE LAMP 0, 0, 9, 0, 24, 16

    ' prato: un quad grande, la texture si ripete 12 volte (UV 0..12)
    SCENE OBJECT 255, 255, 255
    SCENE VERTEX -18, 0, -18, 0, 12
    SCENE VERTEX -18, 0,  18, 0, 0
    SCENE VERTEX  18, 0,  18, 12, 0
    SCENE VERTEX  18, 0, -18, 12, 12
    SCENE QUAD 0, 1, 2, 3

    CALL DrawDragon(-3, 0, 22)
    CALL DrawMonkey(6, 3, -114)

    SCENE CAMERA COS(arc) * 19, 6.0, SIN(arc) * 19, 270 - ang, -6
    SCENE RENDER

    SCENE SAVE "work/frames/f" + TRIM(CSTR(fr)) + ".png"
    IF fr = HERO THEN SCENE SAVE "HereBeDragons.png"
  NEXT fr

  PRINT "frame totali: "; NF; "  hero: frame " + CSTR(HERO)
  PRINT "vertici="; SCENE.VERTS(); "  triangoli="; SCENE.TRIS(); "  hash="; SCENE.HASH()
END SUB