' HereBeDragons.bas — scena ispirata a kosua20/herebedragons nel motore SCENE.
' Prato texturizzato (terrain-grass.png), cielo al tramonto (sky-sunset.png), drago e
' scimmia caricati da glTF (SCENE LOAD: materiali, normali, texture per oggetto).
' Fallback: personaggi blocky (SCENE VERTEX/QUAD) se i modelli non ci sono; cielo e
' prato da sky-fallback.png / grass-fallback.png (gradiente e rumore generati per la
' demo, versionati) e, solo se mancano anche quelli, fondo neutro e scacchiera interna.
' ASSET-REFS: allow-missing sky-sunset.png, terrain-grass.png
' Modelli versionati in models/ (licenze e SHA-256 in models/README.md):
' dragon-evolved.glb — Quaternius (CC0); capuchin.glb — Poly by Google (CC BY 3.0).
' Le due texture-foto sono locali e opzionali: se mancano, il sample usa i fallback
' versionati, quindi un clone pulito non resta mai con fondo e prato neri.
' Loop in work/frames/, frame hero in HereBeDragons.png.
' Rigenerazione completa: `bash Samples3D/HereBeDragons.sh`.

IMPORT SCENE

' Un box con UV 0: i modelli non hanno UV, quindi puntano al texel bianco del prato
' e mostrano la tinta piena dell'oggetto. NV è il contatore di vertici dell'oggetto.
SUB BoxInto (BYREF NV AS LONG, x0 AS DOUBLE, y0 AS DOUBLE, z0 AS DOUBLE, x1 AS DOUBLE, y1 AS DOUBLE, z1 AS DOUBLE)
  ' +X
  SCENE VERTEX x1, y0, z0, 0, 0
  SCENE VERTEX x1, y1, z0, 0, 0
  SCENE VERTEX x1, y1, z1, 0, 0
  SCENE VERTEX x1, y0, z1, 0, 0
  SCENE QUAD NV, NV + 1, NV + 2, NV + 3
  ' -X
  SCENE VERTEX x0, y0, z1, 0, 0
  SCENE VERTEX x0, y1, z1, 0, 0
  SCENE VERTEX x0, y1, z0, 0, 0
  SCENE VERTEX x0, y0, z0, 0, 0
  SCENE QUAD NV + 4, NV + 5, NV + 6, NV + 7
  ' +Y
  SCENE VERTEX x0, y1, z0, 0, 0
  SCENE VERTEX x0, y1, z1, 0, 0
  SCENE VERTEX x1, y1, z1, 0, 0
  SCENE VERTEX x1, y1, z0, 0, 0
  SCENE QUAD NV + 8, NV + 9, NV + 10, NV + 11
  ' -Y
  SCENE VERTEX x0, y0, z1, 0, 0
  SCENE VERTEX x0, y0, z0, 0, 0
  SCENE VERTEX x1, y0, z0, 0, 0
  SCENE VERTEX x1, y0, z1, 0, 0
  SCENE QUAD NV + 12, NV + 13, NV + 14, NV + 15
  ' +Z
  SCENE VERTEX x0, y0, z1, 0, 0
  SCENE VERTEX x1, y0, z1, 0, 0
  SCENE VERTEX x1, y1, z1, 0, 0
  SCENE VERTEX x0, y1, z1, 0, 0
  SCENE QUAD NV + 16, NV + 17, NV + 18, NV + 19
  ' -Z
  SCENE VERTEX x1, y0, z0, 0, 0
  SCENE VERTEX x0, y0, z0, 0, 0
  SCENE VERTEX x0, y1, z0, 0, 0
  SCENE VERTEX x1, y1, z0, 0, 0
  SCENE QUAD NV + 20, NV + 21, NV + 22, NV + 23
  NV = NV + 24
END SUB

' Un quad arbitrario (membrana dell'ala); TWOSIDED ON lo rende visibile da entrambi i lati.
SUB WingInto (BYREF NV AS LONG, ax AS DOUBLE, ay AS DOUBLE, az AS DOUBLE, bx AS DOUBLE, by AS DOUBLE, bz AS DOUBLE, cx AS DOUBLE, cy AS DOUBLE, cz AS DOUBLE, dx AS DOUBLE, dy AS DOUBLE, dz AS DOUBLE)
  SCENE VERTEX ax, ay, az, 0, 0
  SCENE VERTEX bx, by, bz, 0, 0
  SCENE VERTEX cx, cy, cz, 0, 0
  SCENE VERTEX dx, dy, dz, 0, 0
  SCENE QUAD NV, NV + 1, NV + 2, NV + 3
  NV = NV + 4
END SUB

' Drago: corpo, collo, testa, coda e ali; zampe scure, corna/spuntoni avorio.
SUB DrawDragon (ox AS DOUBLE, oz AS DOUBLE, yaw AS DOUBLE)
  DIM NV AS LONG

  SCENE OBJECT 110, 190, 165
  NV = 0
  CALL BoxInto(NV, -1.6, 1.3, -2.4, 1.6, 3.2, 1.4)       ' corpo
  CALL BoxInto(NV, -0.75, 2.8, 1.0, 0.75, 4.4, 2.0)      ' collo
  CALL BoxInto(NV, -1.0, 4.2, 1.9, 1.0, 5.3, 3.5)        ' testa
  CALL BoxInto(NV, -0.7, 1.6, -3.6, 0.7, 2.6, -2.4)      ' coda 1
  CALL BoxInto(NV, -0.5, 1.9, -4.7, 0.5, 2.6, -3.6)      ' coda 2
  CALL BoxInto(NV, -0.3, 2.2, -5.6, 0.3, 2.6, -4.7)      ' coda 3
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 80, 150, 132
  NV = 0
  CALL BoxInto(NV, -1.5, 0.0, 0.4, -0.8, 1.4, 1.1)       ' zampa avanti sx
  CALL BoxInto(NV, 0.8, 0.0, 0.4, 1.5, 1.4, 1.1)         ' zampa avanti dx
  CALL BoxInto(NV, -1.5, 0.0, -1.9, -0.8, 1.4, -1.2)     ' zampa dietro sx
  CALL BoxInto(NV, 0.8, 0.0, -1.9, 1.5, 1.4, -1.2)       ' zampa dietro dx
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 245, 235, 195
  NV = 0
  CALL BoxInto(NV, -0.7, 5.3, 2.2, -0.45, 6.2, 2.5)      ' corno sx
  CALL BoxInto(NV, 0.45, 5.3, 2.2, 0.7, 6.2, 2.5)        ' corno dx
  CALL BoxInto(NV, -0.12, 3.2, -1.8, 0.12, 3.75, -1.4)   ' spuntone 1
  CALL BoxInto(NV, -0.12, 3.2, -0.9, 0.12, 3.75, -0.5)   ' spuntone 2
  CALL BoxInto(NV, -0.12, 3.2, 0.0, 0.12, 3.75, 0.4)     ' spuntone 3
  CALL BoxInto(NV, -0.15, 2.3, -6.3, 0.15, 2.7, -5.6)    ' punta della coda
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 25, 35, 45
  NV = 0
  CALL BoxInto(NV, -0.85, 4.75, 3.45, -0.55, 4.98, 3.58) ' occhio sx
  CALL BoxInto(NV, 0.55, 4.75, 3.45, 0.85, 4.98, 3.58)   ' occhio dx
  CALL BoxInto(NV, -0.3, 4.48, 4.35, -0.15, 4.62, 4.45)  ' narice sx
  CALL BoxInto(NV, 0.15, 4.48, 4.35, 0.3, 4.62, 4.45)    ' narice dx
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 165, 220, 195
  NV = 0
  CALL BoxInto(NV, -0.6, 4.32, 3.5, 0.6, 4.9, 4.4)       ' muso
  CALL BoxInto(NV, -1.2, 1.35, 1.35, 1.2, 2.5, 1.55)     ' pancia
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 85, 170, 200
  NV = 0
  ' ali quasi orizzontali: normale verso l'alto e stessa luce su entrambe
  CALL WingInto(NV, -1.6, 3.2, 0.8, -4.8, 4.4, -0.8, -4.6, 4.2, 1.4, -1.6, 3.1, 1.0)
  CALL WingInto(NV, 1.6, 3.2, 0.8, 1.6, 3.1, 1.0, 4.6, 4.2, 1.4, 4.8, 4.4, -0.8)
  SCENE OBJPOS ox, 0, oz, yaw
END SUB

' Scimmia: corpo, braccia, gambe, coda; testa/orecchie tan, muso e petto chiari.
SUB DrawMonkey (ox AS DOUBLE, oz AS DOUBLE, yaw AS DOUBLE)
  DIM NV AS LONG

  SCENE OBJECT 150, 105, 65
  NV = 0
  CALL BoxInto(NV, -0.85, 1.0, -0.9, 0.85, 3.0, 0.8)     ' corpo
  CALL BoxInto(NV, -1.2, 1.5, -0.1, -0.85, 2.9, 0.5)     ' braccio sx
  CALL BoxInto(NV, 0.85, 1.5, -0.1, 1.2, 2.9, 0.5)       ' braccio dx
  CALL BoxInto(NV, -0.65, 0.0, -0.2, -0.2, 1.1, 0.5)     ' gamba sx
  CALL BoxInto(NV, 0.2, 0.0, -0.2, 0.65, 1.1, 0.5)       ' gamba dx
  CALL BoxInto(NV, -0.15, 1.3, -1.9, 0.15, 1.7, -0.9)    ' coda 1
  CALL BoxInto(NV, -0.12, 1.7, -2.6, 0.12, 2.1, -1.9)    ' coda 2
  CALL BoxInto(NV, -0.1, 2.1, -3.2, 0.1, 2.5, -2.6)      ' coda 3
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 205, 170, 120
  NV = 0
  CALL BoxInto(NV, -0.95, 3.0, -0.7, 0.95, 4.4, 0.7)     ' testa
  CALL BoxInto(NV, -1.2, 3.65, -0.4, -0.95, 4.25, 0.3)   ' orecchio sx
  CALL BoxInto(NV, 0.95, 3.65, -0.4, 1.2, 4.25, 0.3)     ' orecchio dx
  CALL BoxInto(NV, -1.2, 1.2, -0.1, -0.85, 1.5, 0.5)     ' mano sx
  CALL BoxInto(NV, 0.85, 1.2, -0.1, 1.2, 1.5, 0.5)       ' mano dx
  CALL BoxInto(NV, -0.7, 0.0, -0.3, -0.15, 0.2, 0.7)     ' piede sx
  CALL BoxInto(NV, 0.15, 0.0, -0.3, 0.7, 0.2, 0.7)       ' piede dx
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 230, 200, 155
  NV = 0
  CALL BoxInto(NV, -0.55, 3.35, 0.7, 0.55, 4.05, 0.9)    ' viso
  CALL BoxInto(NV, -0.45, 3.3, 0.9, 0.45, 3.7, 1.2)      ' muso
  CALL BoxInto(NV, -0.6, 1.5, 0.8, 0.6, 2.8, 1.0)        ' petto
  SCENE OBJPOS ox, 0, oz, yaw

  SCENE OBJECT 25, 30, 35
  NV = 0
  CALL BoxInto(NV, -0.45, 3.75, 0.88, -0.2, 3.98, 0.95)  ' occhio sx
  CALL BoxInto(NV, 0.2, 3.75, 0.88, 0.45, 3.98, 0.95)    ' occhio dx
  CALL BoxInto(NV, -0.14, 3.43, 1.18, -0.05, 3.53, 1.23) ' narice sx
  CALL BoxInto(NV, 0.05, 3.43, 1.18, 0.14, 3.53, 1.23)   ' narice dx
  SCENE OBJPOS ox, 0, oz, yaw
END SUB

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
  ' tramonto e lo stesso prato invece di un fondo nero e di una scacchiera.
  SKYOK = 0
  TRY
    SCENE TEXTURE 2, "sky-sunset.png"
    SKYOK = 1
  CATCH e AS ERR
    PRINT "sky-sunset.png assente: provo il gradiente di fallback"
  END TRY
  IF SKYOK = 0 THEN
    TRY
      SCENE TEXTURE 2, "sky-fallback.png"
      SKYOK = 1
    CATCH e AS ERR
      PRINT "sky-fallback.png assente: fondo neutro"
    END TRY
  END IF
  IF SKYOK = 1 THEN
    SCENE SKY 2, 0
  END IF

  GRASSOK = 0
  TRY
    SCENE TEXTURE 1, "terrain-grass.png"
    GRASSOK = 1
  CATCH e AS ERR
    PRINT "terrain-grass.png assente: provo il prato di fallback"
  END TRY
  IF GRASSOK = 0 THEN
    TRY
      SCENE TEXTURE 1, "grass-fallback.png"
    CATCH e AS ERR
      SCENE TEXTURE 4
      PRINT "grass-fallback.png assente: prato con texture interna"
    END TRY
  END IF
  SCENE LAMP 0, 0, 9, 0, 26, 24

  ' prato: un quad grande, la texture si ripete 12 volte (UV 0..12)
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -18, 0, -18, 0, 12
  SCENE VERTEX -18, 0, 18, 0, 0
  SCENE VERTEX 18, 0, 18, 12, 0
  SCENE VERTEX 18, 0, -18, 12, 12
  SCENE QUAD 0, 1, 2, 3

  ' Drago e scimmia da glTF: materiali nel file (palette o PNG), normali per
  ' vertice e texture PER OGGETTO, così il prato tiene la sua. Se i due file
  ' vengono cancellati (non è il caso di un clone pulito: sono versionati) si
  ' torna ai personaggi blocky.
  TRY
    SCENE OBJECT 255, 255, 255
    SCENE LOAD "models/dragon-evolved.glb"
    SCENE OBJPOS -3.5, 3.0, 6.5, 10
  CATCH e AS ERR
    CALL DrawDragon(-2, 4.5, 10)
  END TRY

  TRY
    SCENE OBJECT 255, 255, 255
    SCENE LOAD "models/capuchin.glb"
    SCENE OBJPOS 5.5, 0, 1.5, -25
  CATCH e AS ERR
    CALL DrawMonkey(5.5, 1.5, -25)
  END TRY

  FOR fr = 0 TO NF - 1
    arc = fr * 360.0 / NF * 3.14159265358979 / 180.0
    ang = fr * 360.0 / NF

    ' sole 3/4 alto: ruota con l'orbita, così ogni lato ha gradiente
    SCENE LIGHT COS(arc + 0.55) * 0.62, 0.78, SIN(arc + 0.55) * 0.62, 245
    SCENE CAMERA COS(arc) * 19, 6.0, SIN(arc) * 19, 270 - ang, -6
    SCENE RENDER
    SCENE SAVE "work/frames/f" + TRIM(CSTR(fr)) + ".png"

    ' L'hero si ricalcola con SSAA 2x: il video resta veloce, la copertina pulita.
    IF fr = HERO THEN
      SCENE AA ON
      SCENE RENDER
      SCENE SAVE "HereBeDragons.png"
      SCENE AA OFF
    END IF
  NEXT fr

  PRINT "frame totali: "; NF; "  hero: frame " + CSTR(HERO)
  PRINT "vertici="; SCENE.VERTS(); "  triangoli="; SCENE.TRIS(); "  hash="; SCENE.HASH()
END SUB
