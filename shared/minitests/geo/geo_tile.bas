' GEO (FFI) — quadtree dei tile (TileKey/Profile): confini di griglia, child/parent/
' neighbor, extent dei tile e mapResolution. y cresce verso SUD.
' mode 0 = geodetico globale WGS84 (gradi/pixel), mode 1 = Web Mercator (metri/pixel).
' EXPECT: |lod0= 1 |outt= 0 |l2= 1 |x4= 0 |deep= 0 |merc= 1 |n0= 1 |n1= 2 |n3= 8 |n23= 0 |e1=-180.0,0.0,0.0,90.0|e2=0.0,-90.0,180.0,0.0|e3=90.0,-90.0,180.0,-45.0|em=-180.00,-85.05,180.00,85.05|adj=0.0=0.0|q0= 1 : 3 , 2 , 4 |q1= 1 : 3 , 3 , 4 |q2= 1 : 3 , 2 , 5 |q3= 1 : 3 , 3 , 5 |cl= 0 |p= 1 : 4 , 15 , 10 |p0= 0 |c= 1 : 2 , 3 , 2 |cn= 1 : 2 , 2 , 1 |cb= 0 |cnb= 0 |c0= 0 |r0=1.406250|r1=0.703125|rm0=156543.0339|rm2=39135.758|rx=0.000000|f=0
IMPORT GEO

SUB Main()
  ' ── validità ai bordi della griglia (profilo geodetico) ──
  PRINT "|lod0="; GEO.TILEVALID(0, 0, 0, 0);
  PRINT "|outt="; GEO.TILEVALID(0, 0, 1, 0);
  PRINT "|l2="; GEO.TILEVALID(0, 2, 3, 3);
  PRINT "|x4="; GEO.TILEVALID(0, 2, 4, 0);
  PRINT "|deep="; GEO.TILEVALID(0, 23, 0, 0);
  PRINT "|merc="; GEO.TILEVALID(1, 0, 0, 0);
  PRINT "|n0="; GEO.TILENUMTILES(0, 0);
  PRINT "|n1="; GEO.TILENUMTILES(0, 1);
  PRINT "|n3="; GEO.TILENUMTILES(0, 3);
  PRINT "|n23="; GEO.TILENUMTILES(0, 23);

  ' ── extent dei tile (gradi): quadranti del livello 1 e angolo sud-est del 2 ──
  DIM e(3) AS DOUBLE
  DIM st AS LONG
  st = GEO.TILEEXTENT(0, 1, 0, 0, e)
  PRINT "|e1="; FORMAT(e(0), "#.0"); ","; FORMAT(e(1), "#.0"); ","; FORMAT(e(2), "#.0"); ","; FORMAT(e(3), "#.0");
  st = GEO.TILEEXTENT(0, 1, 1, 1, e)
  PRINT "|e2="; FORMAT(e(0), "#.0"); ","; FORMAT(e(1), "#.0"); ","; FORMAT(e(2), "#.0"); ","; FORMAT(e(3), "#.0");
  st = GEO.TILEEXTENT(0, 2, 3, 3, e)
  PRINT "|e3="; FORMAT(e(0), "#.0"); ","; FORMAT(e(1), "#.0"); ","; FORMAT(e(2), "#.0"); ","; FORMAT(e(3), "#.0");
  ' profilo Mercatore: taglio a ±85.0511...
  st = GEO.TILEEXTENT(1, 0, 0, 0, e)
  PRINT "|em="; FORMAT(e(0), "#.00"); ","; FORMAT(e(1), "#.00"); ","; FORMAT(e(2), "#.00"); ","; FORMAT(e(3), "#.00");

  ' ── i tile adiacenti condividono il bordo esattamente ──
  st = GEO.TILEEXTENT(0, 2, 1, 2, e)
  DIM bordo AS DOUBLE
  bordo = e(2)
  st = GEO.TILEEXTENT(0, 2, 2, 2, e)
  PRINT "|adj="; FORMAT(bordo, "#.0"); "="; FORMAT(e(0), "#.0");

  ' ── figli: 4 quadranti del tile (lod 2, x 1, y 2) ──
  DIM k(2) AS LONG
  st = GEO.TILECHILD(0, 2, 1, 2, 0, k)
  PRINT "|q0="; st; ":"; k(0); ","; k(1); ","; k(2);
  st = GEO.TILECHILD(0, 2, 1, 2, 1, k)
  PRINT "|q1="; st; ":"; k(0); ","; k(1); ","; k(2);
  st = GEO.TILECHILD(0, 2, 1, 2, 2, k)
  PRINT "|q2="; st; ":"; k(0); ","; k(1); ","; k(2);
  st = GEO.TILECHILD(0, 2, 1, 2, 3, k)
  PRINT "|q3="; st; ":"; k(0); ","; k(1); ","; k(2);
  ' al livello massimo non c'è figlio: il profilo lo rifiuta
  st = GEO.TILECHILD(0, 22, 0, 0, 0, k)
  PRINT "|cl="; st;

  ' ── genitore: (lod 5, 31, 21) -> (lod 4, 15, 10); il livello 0 non ha genitore ──
  st = GEO.TILEPARENT(0, 5, 31, 21, k)
  PRINT "|p="; st; ":"; k(0); ","; k(1); ","; k(2);
  st = GEO.TILEPARENT(0, 0, 0, 0, k)
  PRINT "|p0="; st;

  ' ── vicini: dentro la griglia sì, oltre il bordo no ──
  st = GEO.TILENEIGHBOR(0, 2, 2, 2, 1, 0, k)
  PRINT "|c="; st; ":"; k(0); ","; k(1); ","; k(2);
  st = GEO.TILENEIGHBOR(0, 2, 2, 2, 0, -1, k)
  PRINT "|cn="; st; ":"; k(0); ","; k(1); ","; k(2);
  st = GEO.TILENEIGHBOR(0, 1, 1, 1, 1, 0, k)
  PRINT "|cb="; st;
  st = GEO.TILENEIGHBOR(0, 1, 0, 0, 0, -1, k)
  PRINT "|cnb="; st;
  st = GEO.TILENEIGHBOR(0, 0, 0, 0, 1, 0, k)
  PRINT "|c0="; st;

  ' ── mapResolution: gradi/pixel (geodetico) e metri/pixel (Mercatore) ──
  PRINT "|r0="; FORMAT(GEO.TILEMAPRES(0, 0, 0, 0), "#.000000");
  PRINT "|r1="; FORMAT(GEO.TILEMAPRES(0, 1, 0, 0), "#.000000");
  PRINT "|rm0="; FORMAT(GEO.TILEMAPRES(1, 0, 0, 0), "#.0000");
  PRINT "|rm2="; FORMAT(GEO.TILEMAPRES(1, 2, 3, 1), "#.000");
  ' chiave non valida: nessuna risoluzione
  PRINT "|rx="; FORMAT(GEO.TILEMAPRES(0, 5, 40, 40), "#.000000");

  PRINT "|f=0"
END SUB
