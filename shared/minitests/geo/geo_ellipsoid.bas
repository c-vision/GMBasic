' GEO (FFI) — ellissoide WGS84, conversione geodetiche<->ECEF, frame locale ENU.
' Valori di riferimento: WGS84 (a=6378137, 1/f=298.257223563); a 45° i valori
' pubblicati sono x=4517590.879, z=4487348.409. Il frame ENU torna in un array
' di 4 GeoPoint3: fr(0) origine ECEF, fr(1) est, fr(2) nord, fr(3) alto.
' EXPECT: a=6378137.0|b=6356752.314|f=0.003353|e2=0.006694|eq=6378137.000,0.000,0.000|pol=0.000,0.000,6356752.314|m45=4517590.879,0.000,4487348.409|rome=4642586.495,1028590.583,4236546.851|rt=12.492400,41.890200,21.000|st= 0 |fo=6378137.0|fe=1.0;fn=1.0;fu=1.0|f45=-0.707107,0.707107,0.707107,0.707107|ec=4642652.525,1028707.637,4236896.048|back=100.000,200.000,300.000|de=111313.839,0.000,-971.421|dn=0.000,110568.775,-964.920|pole=0.000,90.000,0.000|f=0
IMPORT GEO

SUB Main()
  ' parametri dell'ellissoide
  PRINT "a="; FORMAT(GEO.WGS84A(), "#.0");
  PRINT "|b="; FORMAT(GEO.WGS84B(), "#.000");
  PRINT "|f="; FORMAT(GEO.WGS84F(), "#.000000");
  PRINT "|e2="; FORMAT(GEO.WGS84E2(), "#.000000");

  ' equatore, polo e 45°: ECEF (metri)
  DIM p AS GeoPoint3
  p = GEO.GEODETICTOECEF(0, 0, 0)
  PRINT "|eq="; FORMAT(p.X, "#.000"); ","; FORMAT(ABS(p.Y), "#.000"); ","; FORMAT(ABS(p.Z), "#.000");
  p = GEO.GEODETICTOECEF(0, 90, 0)
  PRINT "|pol="; FORMAT(ABS(p.X), "#.000"); ","; FORMAT(ABS(p.Y), "#.000"); ","; FORMAT(p.Z, "#.000");
  p = GEO.GEODETICTOECEF(0, 45, 0)
  PRINT "|m45="; FORMAT(p.X, "#.000"); ","; FORMAT(ABS(p.Y), "#.000"); ","; FORMAT(p.Z, "#.000");

  ' Roma (Colosseo), quota 21 m: andata e ritorno
  p = GEO.GEODETICTOECEF(12.4924, 41.8902, 21)
  PRINT "|rome="; FORMAT(p.X, "#.000"); ","; FORMAT(p.Y, "#.000"); ","; FORMAT(p.Z, "#.000");
  DIM g AS GeoPoint3
  g = GEO.ECEFTOGEODETIC(p.X, p.Y, p.Z)
  PRINT "|rt="; FORMAT(g.X, "#.000000"); ","; FORMAT(g.Y, "#.000000"); ","; FORMAT(g.Z, "#.000");

  ' frame ENU all'equatore: origine = semiasse, est = +Y, nord = +Z, alto = +X
  DIM fr(3) AS GeoPoint3
  DIM st AS LONG
  st = GEO.ENUFRAME(0, 0, 0, fr)
  PRINT "|st="; st;
  PRINT "|fo="; FORMAT(fr(0).X, "#.0");
  PRINT "|fe="; FORMAT(fr(1).Y, "#.0");
  PRINT ";fn="; FORMAT(fr(2).Z, "#.0");
  PRINT ";fu="; FORMAT(fr(3).X, "#.0");

  ' frame a 45°: nord = (-sin45, 0, cos45), alto = (cos45, 0, sin45)
  st = GEO.ENUFRAME(0, 45, 0, fr)
  PRINT "|f45="; FORMAT(fr(2).X, "#.000000"); ","; FORMAT(fr(2).Z, "#.000000");
  PRINT ","; FORMAT(fr(3).X, "#.000000"); ","; FORMAT(fr(3).Z, "#.000000");

  ' ENU (100, 200, 300) attorno a Roma: -> ECEF -> ENU ritorna gli stessi metri
  st = GEO.ENUFRAME(12.4924, 41.8902, 21, fr)
  DIM enu AS GeoPoint3, ec AS GeoPoint3, back AS GeoPoint3
  enu.X = 100 : enu.Y = 200 : enu.Z = 300
  ec = GEO.ENUTTOECEF(12.4924, 41.8902, 21, enu)
  PRINT "|ec="; FORMAT(ec.X, "#.000"); ","; FORMAT(ec.Y, "#.000"); ","; FORMAT(ec.Z, "#.000");
  back = GEO.ECEFTOENU(12.4924, 41.8902, 21, ec)
  PRINT "|back="; FORMAT(back.X, "#.000"); ","; FORMAT(back.Y, "#.000"); ","; FORMAT(back.Z, "#.000");

  ' un grado di longitudine all'equatore nel piano tangente: est ~ 111,3 km,
  ' alto negativo (la superficie si abbassa rispetto al piano tangente).
  p = GEO.GEODETICTOECEF(1, 0, 0)
  back = GEO.ECEFTOENU(0, 0, 0, p)
  PRINT "|de="; FORMAT(back.X, "#.000"); ","; FORMAT(ABS(back.Y), "#.000"); ","; FORMAT(back.Z, "#.000");

  ' un grado di latitudine all'equatore: nord ~ 110,6 km, est nullo
  p = GEO.GEODETICTOECEF(0, 1, 0)
  back = GEO.ECEFTOENU(0, 0, 0, p)
  PRINT "|dn="; FORMAT(ABS(back.X), "#.000"); ","; FORMAT(back.Y, "#.000"); ","; FORMAT(back.Z, "#.000");

  ' sul polo nord ECEF (0,0,b): latitudine 90, quota 0, longitudine 0 per convenzione
  g = GEO.ECEFTOGEODETIC(0, 0, GEO.WGS84B())
  PRINT "|pole="; FORMAT(ABS(g.X), "#.000"); ","; FORMAT(g.Y, "#.000"); ","; FORMAT(ABS(g.Z), "#.000");

  PRINT "|f=0"
END SUB
