' Arkanoid3D.bas — un Arkanoid in 3D: ciclo di gioco completo sul motore SCENE.
'
' Non è una vetrina di comandi: è un'applicazione. Ogni frame fa, nell'ordine,
' il ciclo che un gioco chiede davvero:
'
'   1. INPUT        — pad (JOY.MASK) o autopilota deterministico (`LIVE`);
'   2. FISICA       — palla in 2D sul piano (x, y) con 2 sotto-passi, rimbalzi su
'                     muri, racchetta e mattoni (rettangolo espanso dal raggio),
'                     vite, punteggio, vittoria/sconfitta;
'   3. MONDO        — la stessa geometria dichiarata UNA volta, mossa con OBJPOS e
'                     spenta con OBJSHOW: niente ricostruzione per frame;
'   4. RENDER       — SCENE CAMERA + SCENE RENDER;
'   5. PRESENT      — il target 3D nella pagina 2D (SCENE PRESENT);
'   6. HUD          — testo e barre 2D SOPRA il 3D, sulla stessa pagina (DRAW TEXT);
'   7. SAVE         — i frame chiave in PNG, per guardare la partita senza finestra.
'
' Geometria: 45 mattoni (9x5) + pavimento + due pareti + fondo + racchetta + palla.
' Tutto è un oggetto SCENE (id 1..n in ordine di dichiarazione): i mattoni si
' spengono con `SCENE OBJSHOW o, off`, racchetta e palla si spostano con
' `SCENE OBJPOS o, x, y, z, yaw` — la collisione è in BASIC, il motore disegna.
'
' Per giocarci davvero: `LIVE = 1` e `SCREEN 12, 1280, 720, 32` al posto del
' canvas (il resto è identico; l'input legge JOY.MASK(0): bit 4 sinistra, 8
' destra, 16 lancia). Con `LIVE = 0` gioca l'autopilota: stesso codice, stessa
' fisica, percorso deterministico su tutte e quattro le gambe.
'
' `LAYOUT = 1` gira in 9:16 (1080x1920) con la vista 3D al centro e l'HUD sopra
' e sotto: è lo stesso gioco, cambia solo il rettangolo della vista. `REC = 1`
' salva OGNI frame numerato, per montare un video, e scrive gli eventi dei colpi
' (frame + tipo + riga) in EVLOG$: sono i tempi veri per sincronizzare l'audio.
'
' Uscita: /tmp/arkanoid3d/f<frame>.png più il riepilogo a video.
'   tools/sh/gmb_c99native_run.sh Samples3D/Arkanoid3D.bas

IMPORT SCENE
IMPORT GRAPHICS
IMPORT CONVERSIONS

SUB Main()
  OUTDIR$ = "/tmp/arkanoid3d/f"
  LIVE = 0                  ' 1 = pad vero (finestra), 0 = autopilota
  REC = 0                   ' 1 = salva OGNI frame numerato in RECDIR$ (per il video)
  RECDIR$ = "/tmp/arkanoid3d/v/frames/f"
  ' Con REC = 1 il gioco scrive anche gli EVENTI (frame + tipo): servono a
  ' sincronizzare l'audio del video sui colpi veri, non a occhio.
  EVLOG$ = "/tmp/arkanoid3d/v/events.txt"

  ' ── formato della pagina ─────────────────────────────────────────────────
  ' LAYOUT 0 = 16:9 orizzontale, HUD sovrapposto in alto;
  ' LAYOUT 1 = 9:16 verticale, vista 3D al centro e HUD sopra e sotto.
  ' La vista 3D è un RETTANGOLO nella pagina (`SCENE VIEW x, y, w, h, fov`),
  ' quindi il formato non tocca né la fisica né la scena: cambia la finestra.
  LAYOUT = 0
  IF LAYOUT = 1 THEN
    PW = 1080
    PH = 1920
    RVX = 0
    RVY = 300
    RVW = 1080
    RVH = 1320
    FOV = 62
    BARW = 700
    MBBW = 900
    BARH = 80
    SCX = 60
    SCY = 200
    MBX = 90
    MBY = 1640
    LVX = 1010
    LVY = 200
    LVS = 56
    LVG = 80
  ELSE
    PW = 1280
    PH = 720
    RVX = 0
    RVY = 0
    RVW = 1280
    RVH = 720
    FOV = 55
    BARW = 520
    MBBW = 520
    BARH = 14
    SCX = 10
    SCY = 30
    MBX = 10
    MBY = 52
    LVX = 1050
    LVY = 12
    LVS = 14
    LVG = 22
  END IF

  ' ── piano di gioco (unità mondo) ───────────────────────────────────────────
  XMAX = 12.8               ' pareti laterali
  YTOP = 15.2               ' soffitto
  R = 0.45                  ' raggio della palla
  BW = 1.3                  ' mezzo mattone (larghezza)
  BH = 0.5                  ' mezzo mattone (altezza)
  ZB = 19.5                 ' quota dei mattoni
  ZP = 18.0                 ' quota della racchetta
  ZA = 18.6                 ' quota della palla (davanti ai mattoni)
  HALFP = 3.0               ' mezza racchetta
  YP = 1.8                  ' quota della racchetta
  NB = 45                   ' mattoni: 9 colonne x 5 righe
  SPR = 0.72                ' velocità della palla (unità per frame)

  ' ── pagina 2D e target 3D ─────────────────────────────────────────────────
  CANVAS NEW PW, PH INTO page
  CANVAS USE page
  IF REC = 1 THEN OPEN EVLOG$ FOR OUTPUT AS #7
  FONT "font.ttf", 16          ' retro/legacy: il runtime usa il font di sistema
  SCENE RESET
  SCENE VIEW RVX, RVY, RVW, RVH, FOV
  ' Luce quasi frontale (dal lato camera): le facce dei mattoni guardano verso di
  ' noi, con una luce dall'alto resterebbero nere.
  SCENE LIGHT 0.15, 0.45, -1.0, 240

  ' ── mondo: dichiarato una volta sola, poi solo OBJPOS/OBJSHOW ────────────
  ' id 1: pavimento; 2-3: pareti; 4: fondo; 5..49: mattoni; 50: racchetta; 51: palla
  SCENE OBJECT 70, 78, 104
  SCENE BOX -14, -0.6, -16, 14, 0, 24
  SCENE OBJECT 84, 96, 128
  SCENE BOX -14.6, 0, -16, -14, 16, 24
  SCENE OBJECT 84, 96, 128
  SCENE BOX 14, 0, -16, 14.6, 16, 24
  SCENE OBJECT 54, 62, 86
  SCENE BOX -14, 0, 24, 14, 16, 24.6

  ' Colore per riga: l'engine non ha un vettore di colori, e lo stato dei mattoni
  ' NON vive in un array BASIC ma nell'engine stesso (`SCENE.OBJON(o)`): spento con
  ' OBJSHOW, l'oggetto ricorda di essere spento. Meno stato duplicato, meno errori.
  FOR row = 0 TO 4
    ' ATTENZIONE ai nomi: BASIC è CASE-INSENSITIVE, quindi `r` sarebbe il raggio
    ' R della palla (qui valeva 66 e ogni mattone si credeva in collisione).
    IF row = 0 THEN
      kr = 226 : kg = 62 : kb = 66
    END IF
    IF row = 1 THEN
      kr = 236 : kg = 138 : kb = 44
    END IF
    IF row = 2 THEN
      kr = 228 : kg = 206 : kb = 62
    END IF
    IF row = 3 THEN
      kr = 72 : kg = 200 : kb = 112
    END IF
    IF row = 4 THEN
      kr = 66 : kg = 178 : kb = 226
    END IF
    FOR col = 0 TO 8
      SCENE OBJECT kr, kg, kb
      SCENE BOX -BW, -BH, -0.3, BW, BH, 0.3
      SCENE OBJPOS (col - 4) * 3.0, 8.6 + (4 - row) * 1.5, ZB, 0
    NEXT col
  NEXT row

  ' racchetta (50) e palla (51): geometria locale, posizione con OBJPOS
  SCENE OBJECT 240, 244, 250
  SCENE BOX -HALFP, -0.35, -0.5, HALFP, 0.35, 0.5
  SCENE OBJECT 252, 226, 120
  SCENE BOX -R, -R, -R, R, R, R

  ' ── stato della partita ───────────────────────────────────────────────────
  px = 0.0
  bx = 0.0
  by = 3.2
  vx = 0.42
  vy = 0.55
  score = 0
  lives = 3
  bricks_left = NB
  over = 0
  won = 0
  NF = 3000
  frame_end = NF
  first_over = -1

  FOR fr = 0 TO NF - 1
    ' ── 1. input ────────────────────────────────────────────────────────────
    IF LIVE = 1 THEN
      m = JOY.MASK(0)
      IF (m MOD 8) >= 4 THEN px = px - 1.1
      IF ((m \ 8) MOD 2) = 1 THEN px = px + 1.1
    ELSE
      ' Autopilota: sceglie il mattone ancora vivo più vicino in orizzontale e
      ' colpisce la palla di lato, così il rimbalzo la manda verso quella colonna.
      ' (Stessa fisica del gioco: cambia solo chi muove la racchetta.)
      tx = bx
      bestd = 1000.0
      FOR i = 0 TO NB - 1
        IF SCENE.OBJON(5 + i) = 1 THEN
          cx = (i MOD 9 - 4) * 3.0
          IF ABS(cx - bx) < bestd THEN
            bestd = ABS(cx - bx)
            tx = cx
          END IF
        END IF
      NEXT i
      aim = bx - (tx - bx) * 0.6
      IF aim > bx + 2.2 THEN aim = bx + 2.2
      IF aim < bx - 2.2 THEN aim = bx - 2.2
      d = aim - px
      IF d > 0.85 THEN d = 0.85
      IF d < -0.85 THEN d = -0.85
      px = px + d
    END IF
    IF px > XMAX - HALFP THEN px = XMAX - HALFP
    IF px < -XMAX + HALFP THEN px = -XMAX + HALFP

    ' ── 2. fisica: 2 sotto-passi (una palla da 0.7/frame su mattoni da 1 è
    '        ancora dentro il rettangolo, ma il margine evita i tunnel) ───────
    IF over = 0 THEN
      FOR st = 1 TO 2
        bx = bx + vx / 2.0
        by = by + vy / 2.0

        ' pareti e soffitto
        IF bx < -XMAX + R THEN
          bx = -XMAX + R
          vx = ABS(vx)
          IF REC = 1 THEN PRINT #7, "w " + CSTR(fr)
        END IF
        IF bx > XMAX - R THEN
          bx = XMAX - R
          vx = -ABS(vx)
          IF REC = 1 THEN PRINT #7, "w " + CSTR(fr)
        END IF
        IF by > YTOP - R THEN
          by = YTOP - R
          vy = -ABS(vy)
          IF REC = 1 THEN PRINT #7, "w " + CSTR(fr)
        END IF

        ' mattoni: rettangolo espanso dal raggio, si sfonda sull'asse con la
        ' penetrazione minore (il caso classico: entra dal lato corto)
        hit = 0
        FOR i = 0 TO NB - 1
          IF SCENE.OBJON(5 + i) = 1 AND hit = 0 THEN
            cx = (i MOD 9 - 4) * 3.0
            cy = 8.6 + (4 - (i \ 9)) * 1.5
            ox = (BW + R) - ABS(bx - cx)
            oy = (BH + R) - ABS(by - cy)
            IF ox > 0 AND oy > 0 THEN
              IF ox < oy THEN
                vx = -vx
                IF bx < cx THEN
                  bx = cx - (BW + R)
                ELSE
                  bx = cx + (BW + R)
                END IF
              ELSE
                vy = -vy
                IF by < cy THEN
                  by = cy - (BH + R)
                ELSE
                  by = cy + (BH + R)
                END IF
              END IF
              bricks_left = bricks_left - 1
              score = score + 50 + (4 - (i \ 9)) * 25
              SCENE OBJSHOW 5 + i, off
              IF REC = 1 THEN PRINT #7, "b " + CSTR(fr) + " " + CSTR(i \ 9)
              hit = 1
            END IF
          END IF
        NEXT i

        ' racchetta: rimbalzo solo se la palla scende; l'angolo dipende dal punto
        ' di contatto, la velocità viene rinormalizzata a SPR
        IF vy < 0 AND by - R < YP + 0.35 AND by > YP - 1.2 THEN
          IF ABS(bx - px) < HALFP + R THEN
            by = YP + 0.35 + R
            vx = (bx - px) / HALFP * SPR * 0.8
            vy = SPR
            IF REC = 1 THEN PRINT #7, "p " + CSTR(fr)
            sp = SQR(vx * vx + vy * vy)
            IF sp > 0 THEN
              vx = vx * SPR / sp
              vy = vy * SPR / sp
            END IF
          END IF
        END IF

        ' palla persa
        IF by < 0.0 THEN
          lives = lives - 1
          IF REC = 1 THEN PRINT #7, "l " + CSTR(fr)
          IF lives <= 0 THEN
            over = 1
            lives = 0
          ELSE
            bx = px
            by = 3.2
            vx = 0.42
            vy = 0.55
          END IF
        END IF
      NEXT st

      IF bricks_left = 0 THEN
        won = 1
        over = 1
        IF REC = 1 THEN PRINT #7, "e " + CSTR(fr)
      END IF
    END IF

    ' ── 3. mondo: solo posizioni, la geometria non si ricostruisce ──────────
    SCENE OBJPOS 50, px, YP, ZP, 0
    SCENE OBJPOS 51, bx, by, ZA, 0

    ' ── 4. render: camera che segue appena la racchetta (parallasse) ────────
    SCENE CAMERA px * 0.35, 12.0, -9.0, 0, -5
    SCENE RENDER

    ' ── 5. present: target 3D → pagina 2D corrente ─────────────────────────
    SCENE PRESENT

    ' ── 6. HUD 2D sopra il 3D ───────────────────────────────────────────────
    ' Il testo (DRAW TEXT) c'è, ma in headless il renderer del font non è
    ' disponibile: l'HUD porta le stesse informazioni in FORMA (barre e tacche),
    ' così i frame salvati si leggono anche senza finestra. Le coordinate
    ' vengono dal LAYOUT, così l'orizzontale e il verticale usano lo stesso codice.
    IF LAYOUT = 0 THEN
      LINE (0, 0)-(PW - 1, 24), 1, BF            ' striscia HUD
      LINE (0, 24)-(PW - 1, 24), 7
    ELSE
      ' La vista 3D copre solo il suo rettangolo: le due bande vanno riempite a
      ' mano, altrimenti restano nere (la pagina nasce nera).
      LINE (0, 0)-(PW - 1, RVY - 3), 0, BF
      LINE (0, RVY + RVH + 2)-(PW - 1, PH), 0, BF
      LINE (RVX, RVY - 2)-(RVX + RVW - 1, RVY - 2), 8 ' cornice della vista 3D
      LINE (RVX, RVY + RVH + 1)-(RVX + RVW - 1, RVY + RVH + 1), 8
    END IF
    LINE (SCX, SCY)-(SCX + BARW, SCY + BARH), 8, BF          ' fondo punteggio
    LINE (SCX, SCY)-(SCX + BARW * score / 4500, SCY + BARH), 14, BF
    LINE (MBX, MBY)-(MBX + MBBW, MBY + BARH), 8, BF          ' fondo mattoni
    LINE (MBX, MBY)-(MBX + MBBW * bricks_left / NB, MBY + BARH), 10, BF
    DRAW TEXT "ARKANOID 3D", SCX, SCY - 22
    DRAW TEXT "PUNTI " + CSTR(score), SCX, SCY - 22
    DRAW TEXT "MATTONI " + CSTR(bricks_left), MBX, MBY - 22
    FOR lv = 0 TO lives - 1                    ' vite: quadratini pieni
      LINE (LVX - lv * LVG, LVY)-(LVX - lv * LVG + LVS, LVY + LVS), 12, BF
    NEXT lv
    CX = RVX + RVW \ 2
    CY = RVY + RVH \ 2
    IF over = 1 THEN
      IF won = 1 THEN
        LINE (CX - 170, CY - 34)-(CX + 170, CY + 34), 2, BF
      ELSE
        LINE (CX - 170, CY - 34)-(CX + 170, CY + 34), 4, BF
      END IF
      LINE (CX - 170, CY - 34)-(CX + 170, CY + 34), 15, B
      IF won = 1 THEN
        DRAW TEXT "VINTO!  PUNTI " + CSTR(score), CX - 96, CY - 8
      ELSE
        DRAW TEXT "GAME OVER  PUNTI " + CSTR(score), CX - 120, CY - 8
      END IF
    END IF

    ' Nome a QUATTRO cifre costruito dalle cifre: CSTR mette uno spazio davanti ai
    ' numeri positivi (" 999") e in ordine alfabetico spaccherebbe la sequenza.
    ns$ = CHR$(48 + fr \ 1000) + CHR$(48 + ((fr \ 100) MOD 10)) + CHR$(48 + ((fr \ 10) MOD 10)) + CHR$(48 + (fr MOD 10))

    ' ── 7. frame chiave in PNG (senza finestra: si guarda la partita dopo) ──
    IF fr = 0 OR fr = 45 OR fr = 120 OR fr = 240 OR fr = 400 OR fr = 600 THEN
      CANVAS SAVE page, OUTDIR$ + ns$ + ".png"
    END IF
    ' Registrazione: OGNI frame numerato (l'encoder dei frame li mangia in fila).
    IF REC = 1 THEN
      CANVAS SAVE page, RECDIR$ + ns$ + ".png"
    END IF

    IF over = 1 THEN
      IF first_over < 0 THEN
        first_over = fr
        frame_end = fr
      END IF
      ' Il banner resta in scena ~0,8 s: su un frame solo, in un clip, non si vede.
      IF fr - first_over >= 60 THEN
        CANVAS SAVE page, OUTDIR$ + "final.png"
        EXIT FOR
      END IF
    END IF
  NEXT fr

  IF REC = 1 THEN CLOSE #7
  PRINT "frame giocati: "; frame_end
  PRINT "punti: "; score; "  mattoni rimasti: "; bricks_left; "  vite: "; lives
  PRINT "vinto: "; won; "  palla: x="; bx; " y="; by; " vx="; vx; " vy="; vy
  PRINT "disegnati: "; SCENE.DRAWN(); "  scartati: "; SCENE.CULLED(); "  pixel: "; SCENE.PIXELS()
  PRINT "hash ultimo frame: "; SCENE.HASH()
  PRINT "frame in "; OUTDIR$
END SUB
