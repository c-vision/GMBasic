' EXPECT: a= 1  b= 2  bg= 2  px= 3  oob=caught pal= ok badpal=caught free= ok again=caught blit=caught
' LAYER (P7 blocco 8): i cinque layer indicizzati del riferimento.
' Deterministico e headless: CREATE/FREE/PRIORITY/CLEAR/SET/GET/PALETTE operano su
' buffer di indici, nessuna finestra. GET ritorna l'INDICE di palette (differenza
' dichiarata rispetto a CANVAS, che ritorna il colore impaccato).
' Ogni rifiuto del motore (handle ignoto, coordinate fuori dal layer, rgb fuori
' 0..0xFFFFFF) è un errore BASIC catturabile: qui OOB, rgb invalido, doppio FREE e
' BLIT senza pagina passano tutti da TRY/CATCH.
IMPORT GRAPHICS

SUB Main()
  DIM a AS LONG, b AS LONG, v AS LONG

  LAYER CREATE 0, 4, 3 INTO a          ' background 4×3 (indice 0 opaco)
  LAYER CREATE 4, 2, 2 INTO b          ' sprites 2×2, priorità iniziale = kind
  PRINT "a="; a; " b="; b;

  LAYER CLEAR a, 2
  LAYER SET a, 1, 1, 3
  LAYER GET a, 0, 0 INTO v
  PRINT " bg="; v;
  LAYER GET a, 1, 1 INTO v
  PRINT " px="; v;

  ' fuori dal rettangolo: errore catturabile, mai un valore inventato
  PRINT " oob=";
  TRY
    LAYER GET a, 99, 0 INTO v
    PRINT "no-error";
  CATCH
    PRINT "caught";
  END TRY

  LAYER PRIORITY a, 7
  LAYER PALETTE a, 3, 16711680        ' 0x00FF0000: valido
  PRINT " pal= ok";

  PRINT " badpal=";
  TRY
    LAYER PALETTE a, 999, 16711680    ' indice fuori 0..255: rifiutata
    PRINT "no-error";
  CATCH
    PRINT "caught";
  END TRY

  LAYER FREE b
  PRINT " free= ok";

  PRINT " again=";
  TRY
    LAYER FREE b                       ' handle già liberato: errore esplicito
    PRINT "no-error";
  CATCH
    PRINT "caught";
  END TRY

  ' senza SCREEN aperto non c'è pagina: BLIT è un errore dichiarato, non un no-op
  PRINT " blit=";
  TRY
    LAYER BLIT
    PRINT "ok";
  CATCH
    PRINT "caught"
  END TRY
END SUB
