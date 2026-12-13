' GEO (FFI) — GRIDQUERY: `idx()` ha per contratto la capacita' `cap` (parametro
' SCALARE), ma `ofx_geo_grid_query` copiava solo gli `r` indici trovati: oltre il conteggio
' restava il valore del chiamante (77 qui). Stessa classe di `graph`/`flow`/`scheduling`
' (out-param dimensionato dal contratto riempito solo in parte). Misurato il 2026-12-10.
' Contratto: «oltre il conteggio, zero». `cap` = 8, un solo punto nella finestra.
' EXPECT: g= 1  : 0  0  0  0  0  0  0  0 |f= 0
IMPORT GEO

SUB Main()
  ' Quadrato (0,0)(4,0)(4,4)(0,4), griglia con cella 1.
  DIM q(3) AS GeoPoint
  q(0).X=0 : q(0).Y=0
  q(1).X=4 : q(1).Y=0
  q(2).X=4 : q(2).Y=4
  q(3).X=0 : q(3).Y=4
  gh = GEO.GRIDNEW(q, 4, 1.0)

  DIM idx(7) AS LONG
  FOR i = 0 TO 7 : idx(i) = 77 : NEXT i

  DIM win AS GeoBox
  win.MinX=0 : win.MinY=0 : win.MaxX=0.5 : win.MaxY=0.5
  r = GEO.GRIDQUERY(gh, win, idx, 8)
  PRINT "g="; r; " :";
  FOR i = 0 TO 7 : PRINT idx(i); : NEXT i
  PRINT "|f="; GEO.GRIDFREE(gh)
  PRINT ""
END SUB
