' EXPECT: 15|0|15|0|15|0|15|15|15|0
' DRAW con S (scala in quarti) e A (angolo in quarti di giro orari) — P7 blocco 6.
' S e A vivono nell'unico turtle del runtime (gmb_gfx_draw): C99Native, VM/C, PCode e IL
' chiamano tutti quello (GraphicsManager.DrawInternal via GfxDrawNative), quindi la
' semantica è una sola su tutte e quattro le gambe.
' Verifica: `tools/sh/parity4 --gfx shared/minitests/graphics/draw_scale_angle_perleg.bas`
' → il == pcode == vmc == c99n == EXPECT. Il cross-leg in-process resta escluso in
' `MiniTestsParityTests` per la LETTURA DEI PIXEL (come design_index_zero.bas): senza `--gfx`
' la gamba IL non ha un motore grafico che drena le operazioni.
' S e A sono stato fra una DRAW e l'altra: qui ogni riga li imposta, così il test legge
' solo il comportamento del comando. I pixel si leggono a schermo attivo e si stampano
' dopo SCREEN 0 (stdout), come gli altri test grafici.
IMPORT GRAPHICS
SCREEN 12
CLS 0
DIM p1, p2, p3, p4, p5, p6, p7, p8, p9, p10

' scala di default (S4): 10 px
PSET (10, 10), 15
DRAW "S4R10"
p1 = GRAPHICS.POINT(20, 10)
p2 = GRAPHICS.POINT(25, 10)

' S2 = metà passo
PSET (10, 40), 15
DRAW "S2R10"
p3 = GRAPHICS.POINT(15, 40)
p4 = GRAPHICS.POINT(20, 40)

' A1 = 90° orario: R10 scende
PSET (100, 10), 15
DRAW "S4A1R10"
p5 = GRAPHICS.POINT(100, 20)
p6 = GRAPHICS.POINT(110, 10)

' A2 = 180° (U10 scende) e A3 = 270° (D10 va a destra)
PSET (100, 100), 15
DRAW "S4A2U10"
p7 = GRAPHICS.POINT(100, 110)
PSET (150, 100), 15
DRAW "S4A3D10"
p8 = GRAPHICS.POINT(160, 100)

' S8 + A1 dopo un salto assoluto M: 20 px in giù, e il salto non traccia
PSET (10, 180), 15
DRAW "S8A1M200,150R10"
p9 = GRAPHICS.POINT(200, 170)
p10 = GRAPHICS.POINT(220, 150)

SCREEN 0
PRINT p1
PRINT p2
PRINT p3
PRINT p4
PRINT p5
PRINT p6
PRINT p7
PRINT p8
PRINT p9
PRINT p10
