# `COLLIDEPIXELS` — guida utente

Collisione fra due sprite calcolata sui **pixel opachi** che si vedono, non sul rettangolo
che li contiene.

## Sintassi

```basic
risultato = COLLIDEPIXELS(id1, id2)
```

`COLLIDEPIXELS` è una **funzione** (parentesi obbligatorie, valore in un'espressione) del
namespace `GRAPHICS`: richiede `IMPORT GRAPHICS`, come `COLLIDE`.

## Parametri

| Parametro | Tipo | Significato |
|---|---|---|
| `id1` | intero | handle del primo sprite (quello restituito da `SPRITE LOAD … INTO`) |
| `id2` | intero | handle del secondo sprite |

Entrambi sono obbligatori. Non esistono forme a un argomento: la variante "elenca chi collide
con me" resta `COLLIDE(id)`.

## Valore restituito

| Valore | Significato |
|---|---|
| `-1` | i due sprite hanno **almeno un pixel visibile in comune** |
| `0` | nessun pixel visibile in comune (o uno dei due è spento con `SPRITE OFF`, o un id non esiste) |

È la convenzione di `COLLIDE` e delle altre letture grafiche (`CANVAS GET`, `LAYER.GET`) — non
solleva mai per un id ignoto.

## Differenza con `COLLIDE`

`COLLIDE` confronta i **rettangoli** (AABB) degli sprite: due sprite che si sovrappongono solo con
le aree trasparenti risultano in collisione. `COLLIDEPIXELS` guarda il pixel che si vede:

- stessa geometria del renderer (centro, scala, rotazione, matrice, gruppi `SPRITE SIZE`);
- stessa soglia di opacità del renderer (alpha < 8 = trasparente);
- prima pota con l'AABB e poi scansiona solo l'intersezione.

Esempio: due metà complementari di un PNG 4×4, alla stessa posizione, hanno lo stesso
rettangolo (`COLLIDE = -1`) ma pixel opachi disgiunti (`COLLIDEPIXELS = 0`).

## Disponibilità sulle gambe

| Gamba | Motore |
|---|---|
| C99Native, VM/C | runtime C condiviso (`gmb_gfx_collide_pixels`) |
| IL, PCodeVM | motore C (`gmb_gfx`) via P/Invoke, che è il servizio grafico **di default** |

Il calcolo è **uno solo** (§0bis): nessuna copia della regola nei backend. I motori gestiti
legacy (modello headless senza pixel, motore SDL gestito) **non** hanno i pixel e sollevano un
errore BASIC invece di restituire l'AABB al posto dei pixel.

## Errori

- `COLLIDEPIXELS` senza `IMPORT GRAPHICS` → errore di compilazione di namespace non importato.
- Numero di argomenti diverso da due → errore di compilazione.
- Gamba senza motore a pixel → **errore BASIC catturabile** (`ERR 5`, illegal function call),
  come i comandi `LAYER`. Con `ON ERROR RESUME NEXT` il programma continua e `ERR` dice:
  `COLLIDEPIXELS richiede il motore grafico C (gmb_gfx): questa gamba non ha i pixel degli sprite.`
  Senza handler l'esecuzione si ferma con quell'errore BASIC (mai uno stack .NET).

## Riferimenti

- MiniTest: `shared/minitests/graphics/collide_pixels_parity.bas` (quattro gambe, stesso output).
- Sample: `shared/samples/graphics/CollidePixels.bas`.
- Selfcheck C del motore: `native/gmb_runtime_c/tests/gmb_gfx_collide_pixels_selfcheck.c`.
- Collisione AABB: `COLLIDE` / `COLLIDEBATCH`.
