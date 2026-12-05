' Arkanoid3D.bas — un Arkanoid in 3D: ciclo di gioco completo sul motore SCENE.
'
' Non è una vetrina di comandi: è un'applicazione. Ogni frame fa, nell'ordine,
' il ciclo che un gioco chiede davvero:
'
'   1. INPUT   — pad (JOY.MASK) o autopilota deterministico (`LIVE`);
'   2. FISICA  — palla in 2D sul piano (x, y) con 2 sotto-passi, rimbalzi su
'                muri, racchetta e mattoni (rettangolo espanso dal raggio),
'                vite, punteggio, vittoria/sconfitta;
'   3. MONDO     — la stessa geometria dichiarata UNA volta, poi solo OBJPOS
'                    (racchetta, palla) e OBJSHOW: niente ricostruzione per frame;
'   4. RENDER  — SCENE CAMERA + SCENE RENDER;
'   5. PRESENT — il target 3D nella pagina 2D (SCENE PRESENT);
'   6. HUD     — barre e testo 2D SOPRA il 3D, sulla stessa pagina.
'
' Geometria: 45 mattoni (9x5, ognuno corpo + pannello frontale) + pavimento +
' pareti + fondo + racchetta col filo + palla + neon + strisce del pavimento.
' Tutto è un oggetto SCENE, in ordine di dichiarazione. I mattoni sono gia' in
' quota: la luce per pixel usa le coordinate del mesh, e un oggetto spostato con
' OBJPOS resterebbe illuminato come se fosse all'origine. Si spengono con
' `SCENE OBJSHOW o, off`; racchetta e palla si spostano con `SCENE OBJPOS o, x, y, z, yaw`
' — la collisione è in BASIC, il motore disegna.
'
' Per giocarci davvero: `LIVE = 1` e `SCREEN 12, 1280, 720, 32` al posto del
' canvas (l'input legge JOY.MASK(0): bit 4 = sinistra, bit 8 = destra). Con
' `LIVE = 0` gioca l'autopilota: stessa fisica, partita deterministica, così
' due versioni si confrontano con lo stesso `SCENE.HASH()`.
'
' Non scrive file: l'esito è il riepilogo a video.
'   tools/sh/gmb_c99native_run.sh Samples3D/Arkanoid3D.bas

IMPORT SCENE
IMPORT GRAPHICS
IMPORT CONVERSIONS

SUB Main()
  LIVE = 0                  ' 1 = pad vero (finestra), 0 = autopilota
  PW = 1280                 ' la vista 3D occupa la pagina: HUD sopra
  PH = 720

  ' ── piano di gioco (unità mondo) ───────────────────────────────────────────
  XMAX = 12.8               ' pareti laterali
  YTOP = 15.2               ' soffitto
  R = 0.45                  ' raggio della palla
  BW = 1.3                  ' mezzo mattone (larghezza)
  BH = 0.5                  ' mezzo mattone (altezza)
  ' Profondità: mattoni spessi, non lastre. Lo spessore crea i piani superiori e
  ' le facce laterali: è quello che distingue un muro da un poster. Le file
  ' stanno tutte alla stessa quota (sfalsarle le faceva scivolare di lato in
  ' prospettiva, e il mattone di bordo sembrava uscito dal campo).
  ZB = 18.8                 ' quota dei mattoni
  ZTH = 1.0                 ' mezzo spessore del mattone
  ZP = 18.0                 ' quota della racchetta
  ZA = 17.0                 ' quota della palla (davanti ai mattoni)
  HALFP = 3.0               ' mezza racchetta
  YP = 1.8                  ' quota della racchetta
  NB = 45                   ' mattoni: 9 colonne x 5 righe
  OB0 = 4                   ' primo id dei mattoni (ognuno ne occupa DUE)
  SPR = 0.72                ' velocità della palla (unità per frame)

  ' ── pagina 2D e target 3D ─────────────────────────────────────────────────
  CANVAS NEW PW, PH INTO page
  CANVAS USE page
  FONT "font.ttf", 16          ' retro/legacy: il runtime usa il font di sistema
  SCENE RESET
  ' FOV 45 e non 55: a 55 la vista arrivava a ~86° in orizzontale e i mattoni ai
  ' bordi si allargavano come in un grandangolo, sembrando di un'altra fila.
  SCENE VIEW PW, PH, 45
  ' Luce quasi frontale (la faccia dei mattoni guarda verso di noi) con un po' di
  ' alto: i colori restano saturi e i piani superiori si vedono lo stesso, perché
  ' la camera è sopra il campo. La componente x serve alle pareti laterali.
  SCENE LIGHT 0.35, 0.5, -1.0, 240

  ' ── mondo: dichiarato una volta sola, poi solo OBJPOS/OBJSHOW ────────────
  ' id 1: pavimento; 2: pareti laterali; 3: fondo; 4..93: mattoni (corpo pari,
  ' pannello dispari); 94: racchetta; 95: palla; 96: filo della racchetta;
  ' 97: neon; 98: strisce del pavimento.
  ' Un OBBIETTIVO per materiale: le due pareti sono la stessa tinta, quindi UN
  ' oggetto con due BOX (stessi pixel, un oggetto in meno).
  SCENE OBJECT 70, 78, 104
  SCENE BOX -14, -0.6, -16, 14, 0, 24
  ' Pareti alte 20 e non 16: la camera sta a 16 e con il muro più basso si
  ' vedeva il vuoto nero oltre il bordo. Colore chiaro perché le facce interne
  ' guardano di lato e la luce (quasi frontale) le lascia in penombra, con luce
  ' base 180 perché la lampada della palla le investe da vicino e su una base a
  ' 255 si bruciavano a bianco.
  SCENE OBJECT 150, 170, 215, 0, 180
  SCENE BOX -14.6, 0, -16, -14, 20, 24
  SCENE BOX 14, 0, -16, 14.6, 20, 24
  SCENE OBJECT 75, 85, 115
  SCENE BOX -14, 0, 24, 14, 20, 24.6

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
      cx = (col - 4) * 3.0
      cy = 8.6 + (4 - row) * 1.5
      ' Due oggetti per mattone: corpo e pannello chiaro sulla faccia frontale.
      ' È il pannello che fa leggere lo spessore: la sola tinta piatta, anche
      ' spessa, resta un rettangolo colorato.
      ' Geometria già alla quota definitiva, SENZA OBJPOS: la luce per pixel si
      ' valuta sulle coordinate del mesh, quindi un oggetto spostato con OBJPOS
      ' resta illuminato come se fosse all'origine e la lampada della palla lo
      ' ignora (misurato: 0 pixel cambiati spegnendo la lampada). Un BOX in quota
      ' invece si accende.  Luce base 180 e non 235: la lampada si somma alla base
      ' e si ferma a 255, quindi su un mattone già a 235 non aveva spazio.
      SCENE OBJECT kr, kg, kb, 0, 180
      SCENE BOX cx - BW, cy - BH, ZB - ZTH, cx + BW, cy + BH, ZB + ZTH
      ' stessa tinta, più chiara ma non slavata: aggiungere 140 a ogni canale
      ' desatura, moltiplicare no
      SCENE OBJECT kr * 0.75 + 60, kg * 0.75 + 60, kb * 0.75 + 60, 0, 225
      SCENE BOX cx - BW + 0.28, cy - BH + 0.20, ZB - ZTH - 0.16, cx + BW - 0.28, cy + BH - 0.20, ZB - ZTH - 0.04
    NEXT col
  NEXT row

  ' racchetta (94), palla (95) e filo luminoso della racchetta (96)
  SCENE OBJECT 240, 244, 250
  SCENE BOX -HALFP, -0.35, -0.5, HALFP, 0.35, 0.5
  SCENE OBJECT 255, 252, 220          ' flags 0 e luce 255 sono i default
  SCENE BOX -R, -R, -R, R, R, R
  ' filo sopra la racchetta: la stacca dal pavimento e disegna il punto di lancio
  SCENE OBJECT 140, 250, 255
  SCENE BOX -HALFP, 0.30, -0.55, HALFP, 0.44, 0.55

  ' neon del campo (97): due montanti fuori dalla colonna di bordo (i mattoni
  ' arrivano a x = ±13,3). Niente traverso: passando davanti alla prima fila la
  ' tagliava.
  SCENE OBJECT 70, 250, 255
  SCENE BOX -14.0, 1.0, 18.6, -13.7, 15.5, 19.0
  SCENE BOX 13.7, 1.0, 18.6, 14.0, 15.5, 19.0

  ' strisce sul pavimento (98): fuga prospettica
  SCENE OBJECT 40, 46, 64
  FOR k = 0 TO 8
    SCENE BOX (k - 4) * 3.0 - 0.12, 0.02, -16, (k - 4) * 3.0 + 0.12, 0.07, 24
  NEXT k

  ' ── stato della partita ───────────────────────────────────────────────────
  px = 0.0                  ' racchetta
  bx = 0.0                  ' palla
  by = 3.2
  vx = 0.42
  vy = 0.55
  score = 0
  lives = 3
  bricks_left = NB
  over = 0
  won = 0

  FOR fr = 0 TO 2999              ' tetto: la partita finisce prima, con EXIT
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
        IF SCENE.OBJON(OB0 + i * 2) = 1 THEN
          cx = (i MOD 9 - 4) * 3.0
          ad = ABS(cx - bx)
          IF ad < bestd THEN
            bestd = ad
            tx = cx
          END IF
        END IF
      NEXT i
      aim = bx - (tx - bx) * 0.6
      IF aim > bx + 2.2 THEN aim = bx + 2.2
      IF aim < bx - 2.2 THEN aim = bx - 2.2
      d = aim - px
      ' passo corto: la racchetta scivola invece di teletrasportare, e la camera
      ' (che la segue filtrata) non ha nulla da inseguire a scatti
      IF d > 0.55 THEN d = 0.55
      IF d < -0.55 THEN d = -0.55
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
        END IF
        IF bx > XMAX - R THEN
          bx = XMAX - R
          vx = -ABS(vx)
        END IF
        IF by > YTOP - R THEN
          by = YTOP - R
          vy = -ABS(vy)
        END IF

        ' mattoni: rettangolo espanso dal raggio, si sfonda sull'asse con la
        ' penetrazione minore (il caso classico: entra dal lato corto)
        hit = 0
        FOR i = 0 TO NB - 1
          IF SCENE.OBJON(OB0 + i * 2) = 1 AND hit = 0 THEN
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
              ' si spengono corpo e pannello: il mattone è UN oggetto logico
              SCENE OBJSHOW OB0 + i * 2, off
              SCENE OBJSHOW OB0 + i * 2 + 1, off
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
            ' rinormalizza a SPR (sp non può essere 0: vy = SPR > 0)
            sp = SQR(vx * vx + vy * vy)
            vx = vx * SPR / sp
            vy = vy * SPR / sp
          END IF
        END IF

        ' palla persa
        IF by < 0.0 THEN
          lives = lives - 1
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
      END IF
    END IF

    ' ── 3. mondo: solo posizioni, la geometria non si ricostruisce ──────────
    SCENE OBJPOS 94, px, YP, ZP, 0
    SCENE OBJPOS 96, px, YP, ZP, 0
    SCENE OBJPOS 95, bx, by, ZA, 0
    ' La palla è anche una lampada: le facce vicine si schiariscono e si spegne
    ' la sensazione di adesivo colorato incollato sul muro.
    ' Lampada corta e forte: raggio 5 e 220. Con l'attenuazione lineare a 0,8
    ' unità dai mattoni arriva quasi tutta, a 5 svanisce, e la parete di fondo
    ' (6 unità dietro) non la vede più.
    SCENE LAMP 0, bx, by, ZA - 1.2, 5.0, 220

    ' ── 4. render: camera fissa, alta, inclinata di 8° ──────────────────────
    ' Dall'alto si vedono i piani superiori dei mattoni e il pavimento: è lì che
    ' si legge la profondità; lo yaw di pochi gradi evita il muro "quadro".
    ' La camera NON insegue la racchetta: misurato, l'inseguimento filtrato dava
    ' 0,032 unità/frame di scostamento (escursione 3,4) e ai bordi spingeva i
    ' mattoni fuori dal frame; fissa = 0.
    SCENE CAMERA 0.0, 16.0, -9.0, -8, -9
    SCENE RENDER

    ' ── 5. present: target 3D → pagina 2D corrente ─────────────────────────
    SCENE PRESENT

    ' ── 6. HUD 2D sopra il 3D ───────────────────────────────────────────────
    ' Il testo (DRAW TEXT) c'è, ma in headless il renderer del font non è
    ' disponibile: le stesse informazioni viaggiano in FORMA (barre e tacche),
    ' così la partita si legge anche senza finestra.
    LINE (0, 0)-(PW - 1, 24), 1, BF                   ' striscia HUD
    LINE (0, 24)-(PW - 1, 24), 7
    LINE (10, 30)-(530, 44), 8, BF                    ' punteggio: 0..4500
    LINE (10, 30)-(10 + 520 * score / 4500, 44), 14, BF
    LINE (10, 52)-(530, 66), 8, BF                    ' mattoni rimasti
    LINE (10, 52)-(10 + 520 * bricks_left / NB, 66), 10, BF
    DRAW TEXT "PUNTI " + CSTR(score), 10, 8
    DRAW TEXT "MATTONI " + CSTR(bricks_left), 10, 46
    FOR lv = 0 TO lives - 1                           ' vite: quadratini pieni
      LINE (1050 - lv * 22, 12)-(1064 - lv * 22, 26), 12, BF
    NEXT lv
    IF over = 1 THEN
      IF won = 1 THEN
        LINE (PW \ 2 - 170, PH \ 2 - 34)-(PW \ 2 + 170, PH \ 2 + 34), 2, BF
        DRAW TEXT "VINTO!  PUNTI " + CSTR(score), PW \ 2 - 96, PH \ 2 - 8
      ELSE
        LINE (PW \ 2 - 170, PH \ 2 - 34)-(PW \ 2 + 170, PH \ 2 + 34), 4, BF
        DRAW TEXT "GAME OVER  PUNTI " + CSTR(score), PW \ 2 - 120, PH \ 2 - 8
      END IF
      LINE (PW \ 2 - 170, PH \ 2 - 34)-(PW \ 2 + 170, PH \ 2 + 34), 15, B
    END IF

    IF over = 1 THEN
      EXIT FOR
    END IF
  NEXT fr

  PRINT "frame giocati: "; fr
  PRINT "punti: "; score; "  mattoni rimasti: "; bricks_left; "  vite: "; lives
  PRINT "vinto: "; won; "  palla: x="; bx; " y="; by; " vx="; vx; " vy="; vy
  PRINT "disegnati: "; SCENE.DRAWN(); "  scartati: "; SCENE.CULLED(); "  pixel: "; SCENE.PIXELS()
  PRINT "hash ultimo frame: "; SCENE.HASH()
END SUB
