' EXPECT: cam= 6316128|fog= 5789784|clear= 6316128
' scene_arg_negative_expr — un argomento con SEGNO e operatore è UNA espressione.
'
' Le liste di argomenti di un comando (SCENE, DBF, AI, …) sono separate da virgole, e
' il parser C deve decidere dove finisce un argomento. Con un numero dopo il segno il
' letterale veniva piegato subito (`-12`) e l'operatore restava al giro dopo, quindi
' `-12 + SIN(x) * 3` diventava DUE argomenti: `SCENE CAMERA …, -12 + SIN(arc*3)*3`
' usciva a 6 argomenti su 5 e la gamba C si fermava con "SCENE CAMERA x, y, z, yaw,
' pitch" mentre IL/PCode/VM-C (parser C#) la accettavano — è la divergenza che
' bloccava `SceneShowcase.bas`. Ora, come per il termine senza segno, se dopo il
' numero c'è un operatore si riavvolge e si parsa l'espressione intera.
'
' Le tre misure (quad in faccia, texture uniforme 1 cella 0x606060, tinta bianca,
' sole da -z a livello pieno):
'   cam    pitch `-12 + 12` = 0: se il parser lo spezzasse in due argomenti il file
'          non compilerebbe nemmeno (argomenti di troppo);
'   fog    `SCENE FOG 10 + 30` = 40: alla distanza 3 la foschia toglie un po' di luce,
'          quindi il pixel scende sotto il pieno di `clear`;
'   clear  stesso frame senza FOG: il pieno 6316128, per confronto.
IMPORT SCENE

SUB Main()
  ' 1) camera con pitch espresso come `-12 + 12`.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, -12 + 12
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  PRINT "cam="; SCENE.PIXEL(8, 8)

  ' 2) stessa scena con FOG da espressione: 10 + 30 = 40.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 0, -1, 255
  SCENE FOG 10 + 30
  SCENE RENDER
  PRINT "fog="; SCENE.PIXEL(8, 8)

  ' 3) controllo: senza FOG il quad esce pieno.
  SCENE RESET
  SCENE VIEW 16, 16, 60
  SCENE TEXTURE 1, 1
  SCENE OBJECT 255, 255, 255
  SCENE VERTEX -2, -2, 0, 0, 1
  SCENE VERTEX  2, -2, 0, 1, 1
  SCENE VERTEX  2,  2, 0, 1, 0
  SCENE VERTEX -2,  2, 0, 0, 0
  SCENE QUAD 0, 3, 2, 1
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE LIGHT 0, 0, -1, 255
  SCENE RENDER
  PRINT "clear="; SCENE.PIXEL(8, 8)
END SUB
