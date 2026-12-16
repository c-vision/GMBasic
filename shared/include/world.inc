' world.inc — namespace WORLD (motore 3D, letture) via FFI.
'
' Lo stato del mondo vive SOLO nella dylib `libgmb_3d` (istanza unica dal 2026-11-29:
' comandi e letture FFI condividono la stessa immagine). Il COMANDO `WORLD ...`
' (LOAD/CLOSE/TICK/SECMOVE/HEIGHT/ANIM/SCROLL/LIGHTFX/LAMP/PORTALHOLE) resta builtin.
'
' Uso: IMPORT WORLD (obbligatorio).
'
' Nomi e arità storici:
'   TIME()  MOVING(sector)  LIGHTNOW(sector)  FLOORZ(sector)  CEILZ(sector)  HOLES(sector)

NAMESPACE WORLD

PUBLIC DECLARE FUNCTION TIME LIB "gmb_3d" ALIAS "gmb_world_time" () AS DOUBLE
PUBLIC DECLARE FUNCTION MOVING LIB "gmb_3d" ALIAS "gmb_world_moving" (sector AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION LIGHTNOW LIB "gmb_3d" ALIAS "gmb_world_lightnow" (sector AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION FLOORZ LIB "gmb_3d" ALIAS "gmb_world_floor" (sector AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION CEILZ LIB "gmb_3d" ALIAS "gmb_world_ceil" (sector AS LONG) AS DOUBLE
PUBLIC DECLARE FUNCTION HOLES LIB "gmb_3d" ALIAS "gmb_world_holes" (sector AS LONG) AS DOUBLE
