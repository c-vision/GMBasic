' EXPECT: -4|-9|0.25|512|-6|-4|4|6|-4|14|20
' PRECEDENZA `^` vs meno unario (canone VB / parser C `gmb_p_parse_power`):
' `^` lega PIU' stretto del meno unario, quindi `-2 ^ 2` = -(2^2) = -4.
' Il meno unario lega piu' stretto di `*`/`/`: `-2 * 3` = -6.
' Il destro di `^` e' a livello unario: `2 ^ -2` = 0.25, e `^` resta associativo a destra
' (`2 ^ 3 ^ 2` = 2^(3^2) = 512).
' Prima IL/PCode/VM-C piegavano il meno nel letterale e davano `(-2)^2` = 4 (C99 gia' -4).
SUB Main()
  PRINT -2 ^ 2
  PRINT -3 ^ 2
  PRINT 2 ^ -2
  PRINT 2 ^ 3 ^ 2
  PRINT -2 * 3
  PRINT -(2 ^ 2)
  PRINT (-2) ^ 2
  PRINT 10 - 2 ^ 2
  DIM a AS DOUBLE
  a = 2
  PRINT -a ^ 2
  PRINT 2 + 3 * 4
  PRINT (2 + 3) * 4
END SUB
