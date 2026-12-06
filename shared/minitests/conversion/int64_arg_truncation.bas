' MiniTest conversion: un argomento Int64 ricevuto da un valore FRAZIONARIO tronca,
' non arrotonda — canone delle gambe C ((int64_t)d) e di PCode ((long)d).
'
' CHR$/CLNG non servono come sonda: le tre gambe managed arrotondano DENTRO il builtin
' (semantica documented half-to-even), quindi non provano la conversione dell'emitter.
' SCENE OBJECT è il caso giusto: r,g,b sono Int64 e il valore arriva al C# già
' convertito, quindi l'unico punto in cui la frazione può essere arrotondata o troncata
' è IlConversion.EmitConvert (double→Int64).
'
' Prima della correzione l'emitter IL passava da Convert.ToInt64(double), che arrotonda
' half-to-even: 200.9 -> 201, 100.9 -> 101, 50.9 -> 51, cioè 0xC96533 = 13198643.
' Canone (tint * luce / 255 con luce piena, come in scene_line): 200,100,50 -> 13132850.
' EXPECT: col= 13132850|pixels= 1369
IMPORT SCENE

SUB Main()
  SCENE VIEW 64, 64, 60
  SCENE CAMERA 0, 0, -3, 0, 0
  SCENE TWOSIDED on

  ' Frazioni tutte sopra ,5 ma lontane da un intero esatto: arrotondare le alza tutte.
  SCENE OBJECT 200.9, 100.9, 50.9
  SCENE VERTEX -1, -1, 0, 0, 0
  SCENE VERTEX 1, -1, 0, 1, 0
  SCENE VERTEX 1, 1, 0, 1, 1
  SCENE VERTEX -1, 1, 0, 0, 1
  SCENE QUAD 0, 1, 2, 3
  SCENE RENDER

  PRINT "col="; SCENE.PIXEL(32, 32)
  PRINT "pixels="; SCENE.PIXELS()
END SUB
