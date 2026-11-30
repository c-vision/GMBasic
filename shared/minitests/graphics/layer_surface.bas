' EXPECT: a= 1  b= 2  bg= 2  px= 3  oob=-1 pal= ok badpal=caught free= ok again=caught blit=caught|w= 4  h= 3  pri= 7  gx= 3  goob=-1  cnt= 1  gb=-1  bd= ok badbd=caught rst= 0  rw=-1
' LAYER (P7 blocco 8): i cinque layer indicizzati del riferimento.
' Deterministico e headless: CREATE/FREE/PRIORITY/CLEAR/SET/GET/PALETTE operano su
' buffer di indici, nessuna finestra. GET ritorna l'INDICE di palette (differenza
' dichiarata rispetto a CANVAS, che ritorna il colore impaccato).
' Canone unico (blocco 8bis): LEGGERE rende -1, SCRIVERE è un errore. Le letture (il
' comando GET … INTO e le funzioni LAYER.*) rendono -1 per handle ignoto o coordinate
' fuori dal layer, come CANVAS GET/CANVAS WIDTH; i rifiuti delle scritture (indice o rgb
' fuori intervallo, handle già liberato, BLIT senza pagina) sono errori BASIC catturabili
' e qui passano da TRY/CATCH.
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

  ' fuori dal rettangolo: LETTURA, quindi -1 come CANVAS GET (nessun valore inventato
  ' e nessun errore: leggere non solleva mai)
  LAYER GET a, 99, 0 INTO v
  PRINT " oob="; v;

  LAYER PRIORITY a, 7
  LAYER PALETTE a, 3, 16711680        ' 0x00FF0000: valido
  PRINT "pal= ok";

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

  ' ── LETTURE (P7 blocco 8bis): WIDTH/HEIGHT/PRIORITY/GET/COUNT come FUNZIONI ──
  ' Sono letture: un handle ignoto o coordinate fuori dal layer rendono -1, come CANVAS
  ' GET/WIDTH — stesso esito del comando GET … INTO. Stesso motore gmb_layers_*.
  PRINT " w="; LAYER.WIDTH(a); " h="; LAYER.HEIGHT(a); " pri="; LAYER.PRIORITY(a);
  PRINT " gx="; LAYER.GET(a, 1, 1); " goob="; LAYER.GET(a, 99, 0); " cnt="; LAYER.COUNT();
  PRINT " gb="; LAYER.GET(b, 0, 0);

  ' ── operazioni globali: BACKDROP (rgb valido e rifiutato) e RESET ────────────
  LAYER BACKDROP 8421504                ' 0x808080
  PRINT " bd= ok";
  PRINT " badbd=";
  TRY
    LAYER BACKDROP 16777216             ' 0x1000000: fuori 0..0xFFFFFF
    PRINT "no-error";
  CATCH
    PRINT "caught";
  END TRY

  LAYER RESET                           ' libera tutti i layer e azzera il backdrop
  PRINT " rst="; LAYER.COUNT(); " rw="; LAYER.WIDTH(a)
END SUB
