# Migrazione da Engine1999

Questa è la **tabella concetto → superficie GMBasic** per chi porta codice dal riferimento
(Engine1999). Non è una guida ai comandi: per ogni riga c'è il link alla guida utente del dominio,
che è la sede della semantica.

Le regole di provenienza valgono anche qui: si porta la **semantica**, non l'espressione; niente
codice del riferimento, nomi dei suoi sorgenti o struttura interna (vedi
[Provenienza-3D.md](Provenienza-3D.md)).

**Legenda.** ✔ stesso nome e stessa semantica · ◐ stessa cosa con una divergenza **dichiarata**
(la riga dice quale) · ✖ non c'è (e perché).

---

## 1. Le cinque cose da cambiare in *ogni* script

Sono le divergenze trasversali, quelle che rompono uno script anche quando tutti i comandi esistono.
Gli ID sono citabili e vivono nella specifica ([3D-Specifica-Comportamenti.md](3D-Specifica-Comportamenti.md), §«Divergenze dichiarate»).

| # | ID | Riferimento | GMBasic | Cosa tocca lo script |
|---|---|---|---|---|
| 1 | `C-DIVERGE-TIME` | tempo reale: `TICK secondi`, occhio che insegue il pavimento al 40 % per **frame disegnato** | **passo fisso 1/60**, secondi **accodati**, tetto 10 s per `TICK`, interpolazione sull'occhio legata al **tempo simulato** (`T-FIXED`) | i movimenti a velocità data arrivano **un passo alla volta**: stessi `TICK` = stessi numeri. Chi misurava «quanti frame in 0,25 s» deve misurare in **secondi simulati** (`WORLD.TIME()`) |
| 2 | `C-DIVERGE-SEES` | `SEES(n)`: `−1` = **vede** | `SCENE.SEES(n)`: `1` = vede, `0` = non vede, `−1` = **thing inesistente** | **la riga di migrazione più importante**: `IF SEES(n) THEN` funzionava per caso, `IF SEES(n) = 1 THEN` no. Riscrivi `IF SCENE.SEES(n) = 1 THEN`; ogni `−1` che il vecchio codice leggeva come «sì» ora è «assente» |
| 3 | `C-DIVERGE-AXES` | settori: piano `(x, y)`, quota `z`; mesh: piano `(x, z)`, quota `y` | **`WORLD` tiene la convenzione a settori** (piano `x, y`, quota `z`, come `WORLD.FLOORZ`); **`SCENE` (mesh) è y-up**: altezza in `y`, piano `(x, z)`, fronte a yaw 0 = `+z` | le mappe a settori si portano **senza** cambiare coordinate; le **zone** e i **thing** delle mesh invece cambiano ordine (`ZONE x1,x2, y1,y2, z1,z2`: altezza in `y`) |
| 4 | `C-DIVERGE-JSON` | due dialetti: `world-model` (settori) e `e99-mesh-world` (mesh) | **un solo schema** `gmb-3d` v1, `kind: "sectors" \| "mesh"` **obbligatorio**, estensione convenzionale `.gmbscene` | i due file diventano due documenti dello stesso schema; `kind` mancante **è un errore**, non un default. `WORLD LOAD` su un documento mesh (e viceversa) è rifiutato con il kind trovato |
| 5 | `C-DIVERGE-HW` | GL 2 caricato a runtime, parità misurata | stesso approccio, **rinviato** alla fase `PH`; oggi solo software | `SOFTWARE`/`HARDWARE` non esistono come comandi: niente da migrare finché `PH` non esiste |

Un sesto punto, non un'opzione ma una regola: le **sentinelle** sono uniformi (`C-SENTINEL`) —
`−1` = **entità assente** ovunque (`TON`, `SECTORAT`, `ZONE`, `USE`, `SEES`), `SCENE.PIXEL`/`PICK`
tornano `−1` = assente **o** fuori dal target. Un valore che nel riferimento significava qualcosa
d'altro va ricontrollato riga per riga.

---

## 2. Motore a settori (`W3D`) → `WORLD`

Guida: [WORLD-Guida-Utente.md](../Guide/utente/WORLD-Guida-Utente.md).

| Riferimento | GMBasic | Stato | Note |
|---|---|---|---|
| `WORLD` (carica JSON) | `WORLD LOAD path$` | ◐ | un solo schema, `kind:"sectors"` obbligatorio (`C-DIVERGE-JSON`); load **atomico**; dentro un task **parca** (R11), fuori è sincrono |
| — (chiusura implicita) | `WORLD CLOSE` | ✔+ | esplicito: dopo il close le letture tornano ai valori «senza mondo» |
| `TICK secondi` | `WORLD TICK secondi` | ◐ | passo fisso (`C-DIVERGE-TIME`), tetto 10 s |
| `SECMOVE sec, vel, pav[, soff]` | `WORLD SECMOVE` (3 o 4 argomenti) | ✔ | il mover si avvia, non salta; con 4 argomenti pavimento e soffitto arrivano insieme |
| `HEIGHT sec` | `WORLD HEIGHT sec` | ✔ | **ferma** il mover; leggere `FLOORZ`/`CEILZ` **non** ferma niente |
| `ANIM sec, prima, quante, fps` | `WORLD ANIM` | ✔ | tocca solo le picture: quote, mover e orologio restano |
| `SCROLL sec, what, u/s, v/s` | `WORLD SCROLL` | ✔ | `what` 0 = piani, 1 = pareti; `0,0` spegne |
| `LIGHTFX sec, modo, quantità, rate` | `WORLD LIGHTFX` | ✔ | modi 0 spento / 1 flicker / 2 pulse / 3 strobe; `quantità` clampata `0…1` |
| `LAMP x, y, z, raggio, livello` | `WORLD LAMP` | ✔ | massimo **8** lampade per mondo; non colorate; non cambiano `WORLD.LIGHTNOW` |
| `FLOORZ`/`CEILZ`/`MOVING` | `WORLD.FLOORZ`/`CEILZ`/`MOVING` | ✔ | letture qualificate con parentesi; `MOVING` `−1`/`0` per settore |
| — (buchi fra piani: limite dichiarato del riferimento) | `WORLD PORTALHOLE settore, x0, y0, x1, y1, to`; `WORLD.HOLES(settore)` | ✔+ | extra oltre Engine1999: buco rettangolare tra due settori sovrapposti (stesso piano di contatto), max 64 per mondo; il raggio attraversa il buco e disegna il piano oltre |
| `SLOPE`, `GHOST`, `THINGTRANS` | — | ✖ | comandi del riferimento non ancora in superficie (specifica, righe `W-*`); la mappa che li usa oggi non si porta |
| disegno del mondo (ray per colonna) | `gmb_3d_world_render` (C) + golden dell'oracolo | ✖ da BASIC | il dominio BASIC è la **simulazione**; per disegnare da BASIC c'è `SCENE` (mesh) e la superficie 2D per l'HUD |
| `WORLD CHECK` (verifica mappa) | `WORLD CHECK` **non esiste** | ≠ | la validazione sta **nel load** (ogni invariante è fatale, messaggio che nomina l'elemento); il controllo in blocco è `tools/sh/check_3d_assets.sh` |

## 3. Motore a mesh (`M3D`) → `SCENE`

Guida: [SCENE-Guida-Utente.md](../Guide/utente/SCENE-Guida-Utente.md).

| Riferimento | GMBasic | Stato | Note |
|---|---|---|---|
| `WORLD` (mesh, JSON) | `SCENE LOAD path$ [, o]` | ◐ | stesso schema con `kind:"mesh"`, oppure **OBJ**/**GLB**; `SCENE` rifiuta `sectors`. `o` seleziona l'oggetto corrente |
| `OBJECT o, flags, light` | `OBJECT` (oggetto corrente) | ◐ | la superficie a **id esplicito** non c'è ancora: l'id lo assegna l'ordine di dichiarazione (`1…256`) |
| `THING n, x, y, z, tex, w, h` | `THING n, x, y, z, w, h` | ◐ | la texture è una sola per scena (`SCENE TEXTURE`), non per-thing; coordinate y-up (`C-DIVERGE-AXES`) |
| `ZONE` (AABB con tag) | `ZONE`, `FLOORAT`/`CEILAT`, tag | ◐ | altezza in `y1/y2`, piano in `x1/x2`/`z1/z2` |
| `PLAYER r, h, eye, step` | `SCENE PLAYER` | ✔ | + `MOVE`/`TURN`/`LIFT`, `HIT` |
| `SHOOT` / `USE` / `SEES` | `SCENE SHOOT` / `USE` / `SCENE.SEES(n)` | ◐ | `SEES`: sentinella **invertita** (`C-DIVERGE-SEES`) |
| `PICK` / `PIXEL` | `SCENE.PICK` / `SCENE.PIXEL` | ◐ | `−1` = assente o fuori target; con `SCENE PICK on` e `SCENE AA on` l'id è il campione a profondità minima |
| `STATS`, `DRAWN` | `SCENE.STATS("…")`, `DRAWN()`/`CULLED()`/`TRIS()` | ✔ | `DRAWN + CULLED > TRIS`: i due contatori **non** sono una partizione (un triangolo tagliato conta in entrambi) |
| `FAR`, `SKY`, `COLORMAP` | `SCENE FAR`/`SKY`/`COLORMAP` | ◐ | `SKY repeat, shift` obbligatori, texture corrente (`C-DIVERGE-P4SURF`) |
| `SOFTWARE`/`HARDWARE` | — | ✖ | fase `PH` (`C-DIVERGE-HW`) |
| present a video | `SCENE PRESENT` | ≠ | porta il target nella **pagina 2D**; la finestra la mostra il pump SDL. Il 3D non apre finestre |

---

## 4. Superficie 2D (`docs/graphics-subsystem.md` del riferimento)

L'audit riga per riga è in [Piano-Motore-3D.md](Piano-Motore-3D.md) §5; qui la traduzione
operativa. ◐ = **motore C già fatto, superficie BASIC incompleta**: un programma che usa solo la
parte sotto «ciò che c'è» gira.

| Concetto del riferimento | In GMBasic | Stato | Cosa manca a chi migra |
|---|---|---|---|
| 5 layer bitmap con palette propria e priorità | layer come **superficie indicizzata**; composizione nelle **pagine** (`gmb_layers_blit_page`) | ◐ | superficie BASIC dei layer: `SCENE PRESENT`, `CANVAS BLIT`, `SCREENSHOT` e le primitive già convivono nelle pagine |
| Tile a griglia con sotto-scroll in pixel | tile/sprite a griglia: l'offset è in **pixel** | ✔ | nulla (le celle 16×24 del riferimento non sono imposte) |
| Sprite (priorità 0…7, sequenze) | sprite con priorità **per sprite** | ✔ | nulla: la priorità non richiede un layer dedicato |
| Gruppi `SIZE w,h` come un oggetto | `SIZE w,h` (`w*h ≤ 64`), matrice/rotazione/scala sulla testa | ✔ | `SPRITE SIZE id, w, h` + `SPRITEGROUPCOLS/ROWS` su quattro gambe (MiniTest `graphics/sprite_motion_parity.bas`, sample `SpriteGroups.bas`) |
| Path `X+n/M/W/A/E/[ ]n/R` | compilatore ed esecutore di path nel motore sprite | ✔ | `SPRITE PATH id, a$` + `SPRITEPATHACTIVE(id)` su quattro gambe (stessi MiniTest/sample); `A/D/H/S/P` sono un errore esplicito dichiarato |
| `MOVETO` a tick | un passo per frame, arrivo esatto | ✔ | `SPRITE MOVETO id, x, y, ticks` + `SPRITEX/SPRITEY/SPRITEMOVING` su quattro gambe (stessi MiniTest/sample) |
| Collisione **per pixel opaco** | `gmb_gfx_collide_pixels` (stessa soglia di opacità del renderer) | ◐ | superficie BASIC: oggi il linguaggio usa l'AABB |
| Text screen 80×25 a celle | modello `textscreen` (set/write/render) | ✔ | superficie BASIC `TEXTSCREEN ON/OFF/CLEAR/PEN/LOCATE/WRITE/SCROLL/RENDER` + le otto letture `TEXTSCREENON/COLS/ROWS/X/Y/CHAR/FG/BG` sulle quattro gambe (2026-11-30); `TEXTSCREEN RENDER` è esplicito e disegna sulla pagina attiva, errori di scrittura = `ERR 5`, letture fuori griglia = `-1` |
| `GFX DRAW` (GW-BASIC) | `DRAW` con `M/U/D/L/R/E/F/G/H/C/P/B/N`, `S` (scala in quarti), `A` (angolo) | ◐ | `X` (esecuzione di sotto-stringa) |
| `DESIGN` / `@` | `DESIGN` (righe ASCII, palette) | ✔ | nulla per `DESIGN`: è a parità quattro gambe (`DESIGN id, righe$`, MiniTest `graphics/design.bas`, sample `PrintUsingDemo.bas`, [DESIGN-Guida-Utente.md](../Guide/utente/DESIGN-Guida-Utente.md)); `@` (disegno inline) non ha semantica documentata |
| `PRINT USING` / `FORMAT$` | formattatore a campi nel motore | ✔ | nulla: `PRINT USING <fmt>; v1; v2 …` è a parità quattro gambe (MiniTest `strings/print_using.bas`, sample `PrintUsingDemo.bas`, [PRINT-USING-Guida-Utente.md](../Guide/utente/PRINT-USING-Guida-Utente.md)); `^^^^` resta un errore dichiarato, l'esponenziale si fa con `FORMAT$` |
| `INPUT` a campi | campo testo/mask/valuta, … | ✔ | nulla: motore unico `gmb_input_rules_*` (`src/gmb_tui_inputmanager.c`, contratto `include/gmb_input_field.h`), cinque letture `FIELD.TEXT/MASK/MONEY/DATE/ERROR` sulle quattro gambe e `@GET TYPE "masked"/"currency"` che convalida e normalizza alla conferma (2026-12-02; selfcheck `P7-INPUT-FIELD ok=56 fail=0`, MiniTest `tui/input_field_parity.bas`, sample `Controls/InputFields.bas`, guida `INPUT-CAMPI`) |
| `PEEK`/`POKE`/`PEKS` di memoria | `PEEK`/`POKE` (memoria virtuale di 64 KB) | ✔ | nulla per `PEEK`/`POKE`: a parità quattro gambe (MiniTest `memory/peek_poke.bas`, sample `PrintUsingDemo.bas`, [PEEK-Guida-Utente.md](../Guide/utente/PEEK-Guida-Utente.md), [POKE-Guida-Utente.md](../Guide/utente/POKE-Guida-Utente.md)); `PEKS` non ha semantica documentata |
| `JSON` (14 operazioni) | namespace `JSON` (9 procedure) | ✔ | le operazioni non coperte si compongono con quelle presenti |
| `SCREENSHOT` composto | `gmb_gfx_save_screen_png` + `gmb_layers_screenshot` | ✔ | nulla |
| UI dichiarativa (label, button, …) | modello form/widget **imperativo** completo + descrizione `FORMDECL` | ✔ | nulla: `FORMDECL LOAD yaml$` costruisce i controlli del form esistente (nessun secondo modello) e `SET`/`PUT`/`CLEAR` + le letture `FORMDECL.COUNT/NAME/TYPE/HANDLE/FIND/VALUE/TEXT` sono a parità quattro gambe (MiniTest `tui/form_decl_parity.bas`, sample `Controls/FormDeclare.bas`, [FORMDECL-Guida-Utente.md](../Guide/utente/FORMDECL-Guida-Utente.md)); la finestra descritta è leggibile ma non ridimensiona la pagina, e `CLEAR` azzera il form |
| Synth 8 canali, ADSR, MML | sintetizzatore del runtime | ✔ | chiusa in P6; le differenze di timbro sono dichiarate, non silenziose |

---

## 5. Linguaggio ed esecuzione

| Concetto del riferimento | GMBasic | Nota |
|---|---|---|
| `bascomp`/`bastok`/`baspgm` + interprete | `gmb build`, quattro backend (C99Native, IL, PCode, VM/C) | niente da portare: la toolchain **è** il sostituto |
| `BUILD` a eseguibile | `gmb build` | idem |
| `instset.h`, 4096 istruzioni estese | TokenKind unica chiave + syscall numerati | i numeri di operazione del riferimento **non** sono un'interfaccia: si usano i comandi |
| `GFXC`/`GFXQ` con numero di operazione | comandi di dominio (`SCENE`, `WORLD`, `DRAW`, …) | un comando per concetto, non una tabella di numeri da ricordare |
| `SECURITY` sui path | i path sono risolti rispetto alla cartella del programma | non è una sandbox: è una regola di risoluzione |
| `ON KEY/JOY/MOUSE/…` fra due istruzioni | eventi e letture di input (`JOY.MASK`, `MOUSE.X/Y`, `MOUSE.PRESENT`) | la gestione dell'input la fa il gioco, nel task che disegna |

---

## 6. Cosa **non** si porta (per scelta, non per dimenticanza)

| Cosa | Perché |
|---|---|
| hardware GL 2 con parità | fase `PH`, ultima o mai (`C-DIVERGE-HW`): oggi si misura solo il software |
| sprite multi-angolo, più di 4 traslucidi per colonna | limiti dichiarati del riferimento che non aggiungono nulla al gioco e costano pixel |
| due dialetti JSON | un solo schema v1 (`C-DIVERGE-JSON`) |
| memoria virtuale indirizzata dal BASIC | `PEEK`/`POKE` lavorano sulla memoria del processo; un indirizzamento virtuale sarebbe un secondo modello di memoria |

---

## 7. Ordine di migrazione consigliato

1. **Dati prima del codice**: converti le mappe in `gmb-3d` v1 con `kind` esplicito e lancia
   `tools/sh/check_3d_assets.sh`; un documento che non passa il loader non entra nel gioco.
2. **Orologio**: sostituisci ogni «quanti frame in T secondi» con `WORLD TICK`/`WORLD.TIME()`.
3. **Sentinelle**: cerca ogni confronto con `−1` e riscrivilo secondo `C-SENTINEL`; `SEES` per
   primo (`C-DIVERGE-SEES`).
4. **Assi**: sistema le zone/thing delle mesh (`y` = altezza); i settori non cambiano.
5. **Superficie 2D**: migra prima le righe ✔ (§4), poi quelle ◐ quando la superficie BASIC arriva;
   i verbi `GFX DRAW` con `X` e le letture degli oggetti sono gli ultimi pezzi.
