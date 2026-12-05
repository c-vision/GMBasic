' MiniTest: DESIGN — l'indice di palette 0 ('0') è un colore OPACO, distinto dal trasparente.
' Il motore definisce lo sprite in 0xAARRGGBB (alpha 0 = buco, 0xFF = opaco): il nero
' (0xFF000000) resta un pixel, quindi '0' non sparisce più come '.'. Prima del fix il contratto
' «0 = trasparente» di gmb_gfx_sprite_def rendeva l'indice 0 indistinguibile dal buco.
' La lettura passa da SPRITE GETPIXELS (-1 = trasparente, indice di palette = opaco).
' Richiede il motore grafico nativo anche su IL/PCode: senza --gfx il servizio Null non
' restituisce i pixel. Comando:
'   tools/sh/parity4 shared/minitests/graphics/design_index_zero.bas --gfx
' EXPECT: [ok-size]|[ok-zero-opaco]|[ok-punto-trasparente]|[done]
IMPORT GRAPHICS

SUB Main()
  DIM px(8) AS INTEGER
  DESIGN 1, "0." + CHR(10) + ".0"
  SPRITE GETPIXELS 1, px

  IF px(0) = 2 AND px(1) = 2 THEN
    PRINT "[ok-size]"
  ELSE
    PRINT "[bad-size]"
  END IF
  IF px(2) = 0 AND px(5) = 0 THEN
    PRINT "[ok-zero-opaco]"
  ELSE
    PRINT "[bad-zero]"
  END IF
  IF px(3) = -1 AND px(4) = -1 THEN
    PRINT "[ok-punto-trasparente]"
  ELSE
    PRINT "[bad-punto]"
  END IF
  PRINT "[done]"
END SUB
