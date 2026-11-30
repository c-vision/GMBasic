# `SPRITE SIZE`, `SPRITE PATH`, `SPRITE MOVETO` — guida utente

Gruppi di sprite, path e movimento a tick: il blocco 3 della parità 2D con Engine1999.
Le tre feature sono **comandi** del namespace `GRAPHICS`; lo stato si legge con sei
**funzioni**. Il motore è uno solo, il runtime grafico C condiviso (`gmb_gfx_sprite_*`), quindi
le quattro gambe danno gli stessi valori.

## Sintassi

```basic
' comandi (nessuna parentesi)
SPRITE SIZE id, w, h
SPRITE PATH id, programma$
SPRITE MOVETO id, x, y, ticks

' funzioni (parentesi obbligatorie)
riga  = SPRITEX(id)
col   = SPRITEY(id)
colonne = SPRITEGROUPCOLS(id)
righe   = SPRITEGROUPROWS(id)
attivo  = SPRITEPATHACTIVE(id)
inMoto  = SPRITEMOVING(id)
```

I comandi seguono la forma di **tutti** gli altri comandi `SPRITE` (`SPRITE LOAD`,
`SPRITE SET POSITION`, `SPRITE ON`): prima il sottocomando, poi l'identificatore. Il
riferimento scrive `SPRITE n, SIZE w, h` con l'id davanti; qui l'ordine è quello del linguaggio
(divergenza dichiarata, nessun effetto sulla semantica).

Le letture sono funzioni esplicite, non una funzione polimorfica `SPRITE("…", n)`: §1 impone
che comando e funzione siano cose distinte e nominabili.

## `SPRITE SIZE id, w, h` — gruppi

| Parametro | Significato |
|---|---|
| `id` | handle della **testa** del blocco (quello restituito da `SPRITE LOAD … INTO`) |
| `w` | colonne del blocco, `1..8` |
| `h` | righe del blocco, `1..8`; `w*h ≤ 64` |

Rende `id` la testa del blocco di sprite **consecutivi** `id .. id+w*h-1`, riga per riga. Il
blocco è **un oggetto solo**:

- posizione, `SPRITE ON`/`OFF`, priorità, rotazione, scala e matrice affine si impostano sulla
  testa; le impostazioni dei membri sono ignorate;
- i membri stanno a una cella di distanza (`cell_w`/`cell_h` della texture della testa; se la
  texture non ha celle, la sua dimensione);
- `SPRITE MOVETO` e `SPRITE PATH` sulla testa muovono il blocco intero;
- `COLLIDE`/`COLLIDEPIXELS` trattano il blocco come l'insieme dei suoi membri, e i membri di uno
  stesso gruppo **non** collidono fra loro;
- `SPRITE SIZE id, 1, 1` scioglie il gruppo e **ripristina** posizione/visibilità/priorità/
  rotazione/scala che i membri avevano prima.

Differenza dichiarata dal riferimento: là le celle sono 16×24 fisse, qui sono la cella della
texture della testa.

## `SPRITE PATH id, programma$` — path

Il programma si **compila tutto prima**: se contiene un errore il comando solleva un errore
BASIC, il path precedente resta intatto e il motivo è nel messaggio. `""` ferma il path
lasciando lo sprite dov'è. Un nuovo path sostituisce il precedente. Un passo per frame.

| Comando | Significato |
|---|---|
| `X+n` / `X-n` / `Y+n` / `Y-n` | `n` pixel **per frame**; il default è un frame |
| `…*k` | durata: il movimento dura `k` frame (`X+3*20` = 3 px × 20 frame) |
| `X=n` / `Y=n` | coordinata impostata **subito** |
| `M dx,dy[*k]` | spostamento per frame |
| `W n` | `n` frame fermo |
| `T n` | durata di default dei movimenti successivi |
| `E n` | evento (anello da 256, leggibile con l'API C `gmb_gfx_sprite_path_event`) |
| `[ … ]n` | ripete il blocco `n` volte (fino a 4 livelli) |
| `R` | riparte da capo |

Massimo 4096 comandi e 256 comandi istantanei per frame, così nessun frame si blocca.
`A`, `D`, `H`, `S`, `P` **non** sono implementati (il runtime C non ha sequenze di immagini né
override per sprite): danno un **errore esplicito**, mai un no-op silenzioso.

Su un membro del gruppo il path è ignorato: comanda la testa.

## `SPRITE MOVETO id, x, y, ticks` — movimento a tick

Porta lo sprite da dove si trova a `(x, y)` in `ticks` frame, con interpolazione lineare e un
passo per frame; all'ultimo frame la posizione è **esattamente** il bersaglio. `ticks ≤ 0`
imposta la posizione subito. Una nuova `SPRITE SET POSITION` o un altro `MOVETO` sostituiscono
il movimento in corso. Su un membro del gruppo è ignorato.

I frame avanzano con `SYNC` (nel ciclo di gioco: `TICK … END TICK`). In headless l'API C offre
`gmb_gfx_sprites_tick(n)` per avanzare in modo deterministico.

## Letture

| Funzione | Valore |
|---|---|
| `SPRITEX(id)` / `SPRITEY(id)` | posizione corrente (centro dello sprite), `0` se l'id non esiste |
| `SPRITEGROUPCOLS(id)` / `SPRITEGROUPROWS(id)` | `w`/`h` del blocco; `1` se `id` non è testa di un gruppo |
| `SPRITEPATHACTIVE(id)` | `-1` mentre il path corre, `0` fermo (contratto del riferimento) |
| `SPRITEMOVING(id)` | `1` mentre un `MOVETO` è in corso, `0` fermo |

Sono **letture**: un id ignoto rende il valore del motore, non sollevano mai.

## Esempio

```basic
IMPORT GRAPHICS

SCREEN 12
DIM testa AS LONG, m2 AS LONG, m3 AS LONG, m4 AS LONG
SPRITE LOAD "player.png", testa
SPRITE LOAD "player.png", m2
SPRITE LOAD "player.png", m3
SPRITE LOAD "player.png", m4

SPRITE SIZE testa, 2, 2          ' blocco 2×2: testa + 3 membri
SPRITE SET POSITION testa, 20, 20
SPRITE MOVETO testa, 60, 20, 8   ' 5 px per frame per 8 frame
DO
  SYNC
LOOP WHILE SPRITEMOVING(testa)
PRINT "arrivato a "; SPRITEX(testa); ","; SPRITEY(testa)

SPRITE PATH testa, "X+2*10W30Y+2*10"   ' destra, pausa, giù
```

## Disponibilità sulle gambe

| Gamba | Comandi | Letture |
|---|---|---|
| C99Native | `gmb_gfx_sprite_set_size` / `_path` / `_moveto` | `gmb_gfx_sprite_x/y/cols/rows/path_active/moving` |
| VM/C | stesse funzioni via `SPRITE_CMD` e i builtin 3949–3954 | stesse funzioni |
| IL | `IGraphicsService.SpriteSetSize/SetPath/MoveTo` (servizio C) | `IlRuntime.SpriteRead` → motore C |
| PCodeVM | `PCodeGraphics.SPRITE_SET_SIZE/PATH/MOVETO_GPM` | `IlRuntime.SpriteRead` |

Il motore è **uno solo** (§0bis) e il rifiuto è sempre un errore BASIC catturabile.

## Errori

- `SPRITE SIZE` con dimensioni fuori `1..8`, `w*h > 64`, testa inesistente, o blocco che invade
  un altro gruppo → **errore BASIC catturabile** (`ERR 5`).
- `SPRITE PATH` con un programma non compilabile → `ERR 5` con il motivo del compilatore di path.
- `SPRITE MOVETO` su un id inesistente → `ERR 5`.
- Gamba senza il motore C (modello headless, motore SDL gestito, PCodeVM senza motore) →
  `ERR 5` con un messaggio esplicito: «richiede il motore grafico C (gmb_gfx)». Con
  `ON ERROR RESUME NEXT` il programma continua e `ERR.Number` vale 5; senza handler l'esecuzione
  si ferma con quell'errore BASIC, mai con uno stack .NET.

## Riferimenti

- MiniTest: `shared/minitests/graphics/sprite_motion_parity.bas` — stesse righe su `il`, `pcode`,
  `vmc`, `c99n` (`parity4 --gfx`) e con `cc` + `tools/sh/zcc`.
- Sample: `shared/samples/graphics/SpriteGroups.bas`.
- Selfcheck C del motore: `native/gmb_runtime_c/tests/gmb_gfx_sprite_groups_selfcheck.c` (97 check)
  e `gmb_gfx_sprite_path_selfcheck.c` (90 check).
- Collisione per pixel: `COLLIDEPIXELS` (guida dedicata).
