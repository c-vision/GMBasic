' MiniTest: COLLIDEPIXELS(id1, id2) — collisione fra i PIXEL OPACHI (P7 blocco 2).
' Due sprite 4x4 con la META' OPACA complementare (sprite_half_l / sprite_half_r):
' alla stessa posizione i rettangoli coincidono (COLLIDE AABB = -1) ma gli opachi sono
' DISGIUNTI (COLLIDEPIXELS = 0) — e' la differenza che la variante per pixel esiste per fare.
' Spostando la meta' destra di -1 px un pixel opaco si sovrappone (-1); SPRITE OFF la toglie (0).
' EXPECT: aabb=-1|pixel= 0|vicini=-1|spento= 0
' WASM PREOPEN: /=.
IMPORT GRAPHICS

SUB Main()
  DIM dir AS STRING
  dir = PROJECTFOLDER() + "/../../samples/Fixtures"

  SCREEN 12
  DIM a AS LONG
  DIM b AS LONG
  SPRITE LOAD dir + "/sprite_half_l.png", a
  SPRITE LOAD dir + "/sprite_half_r.png", b

  DIM r1 AS INTEGER
  DIM r2 AS INTEGER
  DIM r3 AS INTEGER
  DIM r4 AS INTEGER

  ' 1) stessa posizione: AABB sovrapposto, opachi disgiunti
  SPRITE SET POSITION a, 10, 10
  SPRITE SET POSITION b, 10, 10
  SYNC
  r1 = COLLIDE(a, b)
  r2 = COLLIDEPIXELS(a, b)

  ' 2) un pixel opaco in comune (la meta' destra copre la colonna 9)
  SPRITE SET POSITION b, 9, 10
  SYNC
  r3 = COLLIDEPIXELS(a, b)

  ' 3) sprite spento: non partecipa
  SPRITE OFF b
  SYNC
  r4 = COLLIDEPIXELS(a, b)

  SCREEN 0
  PRINT "aabb="; r1
  PRINT "pixel="; r2
  PRINT "vicini="; r3
  PRINT "spento="; r4
END SUB
