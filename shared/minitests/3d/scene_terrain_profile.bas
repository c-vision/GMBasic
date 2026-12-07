' EXPECT: bad= 2|z= 15|zen= 15|up= 1|down= 1|north= 1|out= 0|t5= 1|l5= 5|l18= 15|merc= 0|zm= 15|tm= 8|lm= 15|bad= 4|bad= 6|bad= 8|bad= 10|z2= 15
' Resti di P10 — `SCENE TERRAIN PROFILE mode [, maxlod]`, `SCENE TERRAIN
' HEIGHTFIELD n, z()` e la lettura `SCENE.TERRAINZENU(e, n)`.
'
' Il campo è un 2×2 di quote 0/10/20/30 su un riquadro di 0,02° × 0,02° a cavallo
' dell'equatore: al centro di un campo bilineare su quattro nodi la quota è la
' MEDIA dei quattro, 15 m, e quella è la prima cosa che si controlla.
'   * HEIGHTFIELD senza GRID non ha l'extent da cui partire: rifiuto catturabile
'     (nessuna semantica "campo senza dominio");
'   * con GRID+HEIGHTFIELD `TERRAINZ` al centro dà 15 e, con l'ancora su quel punto,
'     `TERRAINZENU(0, 0)` dà 15: il punto ENU (0,0) È l'ancora, quindi la lettura
'     inversa deve ritrovare la stessa quota. A est, a ovest e a nord la quota sale
'     (0→10→20→30 è monotona in entrambi gli assi), a 50 km si è fuori dall'extent
'     e la sentinella è 0 come per TERRAINZ;
'   * `PROFILE 0, 5` mette il TETTO della discesa a 5: la radice della selezione è
'     una cella 360/2^5 = 11,25°, il campo ci sta dentro intero, quindi un solo
'     tile e il lod del centro è 5 (senza tetto sarebbe 15: la cella più fine che
'     copre il campo);
'   * `PROFILE 1, 18` cambia la griglia (Mercatore, extent ±85,0511…): i residenti
'     non valgono più (0 tile subito dopo il cambio) e si ricostruiscono al primo
'     UPDATE, mentre il CAMPO resta — la geografia non cambia con la proiezione;
'   * mode fuori 0..1, maxlod fuori 0..22, n < 2 e un vettore corto sono errori
'     BASIC catturabili: la scena resta quella di prima.
' Gli stessi valori su C99Native, IL, PCode e VM/C.
IMPORT SCENE

CONST LON0 = 0
CONST LAT0 = 0
CONST DLON = 0.02
CONST DLAT = 0.02
CONST CLON = 0.01
CONST CLAT = 0.01

SUB Main()
  DIM i AS LONG
  DIM j AS LONG
  DIM h(4) AS DOUBLE
  DIM r AS LONG

  SCENE RESET
  ' Il campo (la geografia) SOPRAVVIVE a `SCENE RESET` — è stato geografico, non
  ' scena: per partire davvero da zero serve `SCENE TERRAIN RESET`, che libera il
  ' campo. Senza, questo caso dipenderebbe dal programma eseguito prima nello
  ' stesso processo (le gambe gestite ne girano uno dopo l'altro).
  SCENE TERRAIN RESET
  SCENE VIEW 96, 64, 60, 8000

  ' Quote del 2×2: riga j dal SUD, colonna i da OVEST, indice piatto j*2+i.
  FOR j = 0 TO 1
    FOR i = 0 TO 1
      h(j * 2 + i) = 10 * (j * 2 + i)
    NEXT i
  NEXT j

  ' 1) Senza GRID manca l'extent: non si inventa un dominio, si rifiuta.
  TRY
    SCENE TERRAIN HEIGHTFIELD 2, h()
    PRINT "bad= 1"
  CATCH
    PRINT "bad= 2"
  END TRY

  ' 2) GRID dichiara l'extent (2×2 è il minimo del comando) e HEIGHTFIELD lo
  '    riempie in un colpo: 15 m al centro, la media dei quattro nodi.
  SCENE TERRAIN GRID 2, LON0, LAT0, LON0 + DLON, LAT0 + DLAT
  SCENE TERRAIN HEIGHTFIELD 2, h()
  PRINT "z="; SCENE.TERRAINZ(CLON, CLAT)

  ' 3) TERRAINZENU: l'ancora è il centro del campo, quindi ENU (0,0) → 15 m.
  SCENE TERRAIN ORIGIN CLON, CLAT, 0
  PRINT "zen="; SCENE.TERRAINZENU(0, 0)
  r = 0
  IF SCENE.TERRAINZENU(1000, 0) > 15 THEN r = 1
  PRINT "up="; r
  r = 0
  IF SCENE.TERRAINZENU(-1000, 0) < 15 THEN r = 1
  PRINT "down="; r
  r = 0
  IF SCENE.TERRAINZENU(0, 1000) > 15 THEN r = 1
  PRINT "north="; r
  PRINT "out="; SCENE.TERRAINZENU(50000, 0)

  ' 4) Tetto della discesa: con maxlod 5 la cella radice è 11,25°, il campo (0,02°)
  '    ci sta dentro intero → un tile, e il lod del centro è il tetto stesso.
  SCENE TERRAIN PROFILE 0, 5
  SCENE CAMERA 0, 2000, 0, 0, -80
  SCENE TERRAIN SSE 8
  SCENE TERRAIN UPDATE
  PRINT "t5="; SCENE.TERRAINTILES()
  PRINT "l5="; SCENE.TERRAINLOD(CLON, CLAT)

  ' 5) Senza tetto la discesa arriva alla cella che copre il campo (lod 15).
  SCENE TERRAIN PROFILE 0, 18
  SCENE TERRAIN UPDATE
  PRINT "l18="; SCENE.TERRAINLOD(CLON, CLAT)

  ' 6) Mercatore: altri extent di tile → residenti azzerati subito, poi ricostruiti
  '    al primo UPDATE. Il campo (la geografia) resta dov'era.
  SCENE TERRAIN PROFILE 1, 18
  PRINT "merc="; SCENE.TERRAINTILES()
  PRINT "zm="; SCENE.TERRAINZ(CLON, CLAT)
  SCENE TERRAIN UPDATE
  PRINT "tm="; SCENE.TERRAINTILES()
  PRINT "lm="; SCENE.TERRAINLOD(CLON, CLAT)

  ' 7) Argomenti fuori scala: errori catturabili, la scena resta quella di prima.
  TRY
    SCENE TERRAIN PROFILE 2
    PRINT "bad= 3"
  CATCH
    PRINT "bad= 4"
  END TRY
  TRY
    SCENE TERRAIN PROFILE 0, 23
    PRINT "bad= 5"
  CATCH
    PRINT "bad= 6"
  END TRY
  TRY
    SCENE TERRAIN HEIGHTFIELD 1, h()
    PRINT "bad= 7"
  CATCH
    PRINT "bad= 8"
  END TRY
  ' n*n = 9 quote richieste, il vettore ne ha 4: corto, non si legge oltre.
  TRY
    SCENE TERRAIN HEIGHTFIELD 3, h()
    PRINT "bad= 9"
  CATCH
    PRINT "bad= 10"
  END TRY

  ' Il campo è ancora quello di prima (HEIGHTFIELD rifiutato non tocca nulla).
  PRINT "z2="; SCENE.TERRAINZ(CLON, CLAT)
END SUB
