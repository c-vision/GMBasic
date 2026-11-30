# DRAW — Guida utente

`DRAW` è il **turtle** del riferimento (GW-BASIC): il comando esegue una stringa di istruzioni
di movimento, disegnando sul punto in cui si trova il cursore grafico. Il motore è **uno solo**,
nel runtime C condiviso (`native/gmb_runtime_c/src/gmb_graphics_primitive.c`, `gmb_gfx_draw`):
C99Native, IL, PCodeVM e VM/C chiamano tutti quello — nessun backend ne tiene una copia.

Disponibile su **tutte e quattro le gambe**, con gli stessi comandi e gli stessi risultati.
Serve una **pagina attiva** (`SCREEN n`): senza pagina la DRAW non ha dove disegnare.

---

## 1. Sintassi

```
DRAW <stringa di comandi>
```

| Comando | Significato |
|---|---|
| `U<n>` `D<n>` `L<n>` `R<n>` | su / giù / sinistra / destra di `n` passi (default 1) |
| `E<n>` `F<n>` `G<n>` `H<n>` | diagonali (su-destra, giù-destra, giù-sinistra, su-sinistra) |
| `M<dx>,<dy>` | **salto assoluto** al punto (`dx`, `dy`): non disegna, ignora scala e angolo |
| `M<+dx,-dy>` | passo **relativo** dalla posizione corrente (con scala e angolo) |
| `B` / `N` | penna su / penna giù |
| `C<n>` | colore del tratto |
| `P<fill>[,<border>]` | riempimento (PAINT) nella posizione corrente |
| `S<n>` | **scala** del passo in quarti: `S4` = ×1 (default), `S2` = metà, `S8` = doppio |
| `A<n>` | **rotazione** di `n`×90° in senso orario (0..3) applicata ai passi relativi |
| `X<var$>[;]` | **esegue la stringa contenuta nella variabile** (vedi §3) |

`S` e `A` sono **stato fra una DRAW e l'altra** (il turtle continua da riga a riga, come nel
riferimento); ogni DRAW li eredita e può cambiarli.

---

## 2. Esempio

```basic
SCREEN 12
PSET (10, 10), 15
DRAW "S4R10"          ' 10 px a destra, passo pieno
DRAW "S2D10"          ' 5 px in giù: la scala è ancora quella impostata prima
DRAW "S8A1R10"        ' 20 px verso il basso: doppio passo ruotato di 90°
SCREEN 0
```

Sample completo: `shared/samples/graphics/DrawTurtle.bas`. MiniTest del comando e di `X`:
`shared/minitests/graphics/draw_scale_angle_perleg.bas` e
`shared/minitests/graphics/draw_x_var.bas`.

---

## 3. `X<var$>` — eseguire il contenuto di una variabile

`DRAW "X A$"` esegue la stringa contenuta in `A$` come se fosse scritta dentro la DRAW:

```basic
A$ = "R10D5"
DRAW "X A$"           ' destra 10, giù 5, dal punto corrente
DRAW "M100,100X A$"   ' salta a (100,100) e poi esegue A$
```

- Il nome della variabile finisce con `;` (facoltativo a fine riga), come nel riferimento:
  `"X A$;"`.
- Il contenuto è un'altra stringa di comandi; può contenere a sua volta `X`
  (**massimo 4 livelli** di annidamento).
- La variabile risolta è una **STRING GLOBALE** del programma. È la superficie dichiarata di
  questo blocco: il motore grafico non vede le variabili BASIC e il chunk della VM/C trasporta
  solo i nomi dei globali (`global_names`), quindi una variabile **locale** non è visibile a
  `X` su nessuna gamba. Il confronto del nome ignora il `$` finale (`A` e `A$` sono lo stesso
  nome per il lessico).
- **Come funziona**: il motore grafico non conosce le variabili, quindi ogni gamba **registra
  il proprio risolutore** (`gmb_gfx_draw_set_var_fn`, lo stampo di `gmb_eval_env_get_fn`:
  nome → valore, con contesto del chiamante):

  | Gamba | Risolutore |
  |---|---|
  | C99Native | funzione emessa dal programma C (`__gmb_draw_x`) sui propri globali stringa |
  | VM/C | `global_names` del chunk + globals del task |
  | IL | tabella (nome, valore) emessa accanto alla DRAW, risolta nel runtime |
  | PCodeVM | `GlobalNames` del chunk + `task.Globals` correnti |

  In tutti e quattro i casi la semantica è la stessa: il turtle è del runtime C e il rifiuto è
  esplicito.

### Errori

`X` non è mai un comando muto. Se la variabile non è risolvibile (nome ignoto, variabile
locale, nessun risolutore registrato) o se l'annidamento supera i 4 livelli, la DRAW si
interrompe e l'errore è **catturabile** (`TRY`/`CATCH`, `ON ERROR`) con il motivo:

```
DRAW X: variabile stringa non globale o ignota: A$
DRAW X: annidamento oltre 4 livelli
```

Il cursore resta dove il turtle si è fermato; i comandi già eseguiti non vengono annullati.
