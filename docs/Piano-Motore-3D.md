# Piano — Motore 3D di GMBasic (parità Engine1999 e oltre)

> **Stato**: piano di lavoro. **P0–P4 sono chiusi e le quattro gambe li eseguono**: target 3D e cattura headless nel runtime (`include/gmb_3d.h`, `src/gmb_3d_frame.c`), renderer a settori (`shared/libs/graphics/src/gm_gfx_sector.c`), tempo (`src/gmb_3d_time.c`), collisione, **rasterizzatore mesh** (`gmb_3d_mesh_draw`: clip, z-buffer, UV prospettici), oracolo `tools/gmb_3d_oracle.c` con **18 golden** per RID, la mappa demo di P2 e il dominio `SCENE` agganciato al linguaggio su tutte e quattro le gambe. **P4 è chiuso (2026-11-25)**: luce **per pixel** con **lampade point/spot**, **fog**, **FAR**, **SKY**, **COLORMAP** a 32 livelli e **THING**, con l'ordine sky → opachi → thing → traslucidi; 6 MiniTest e 6 golden nuove, stessi valori su tutte e quattro le gambe. Documento di riferimento per le fasi **P0–P9**, che si eseguono in quest'ordine, più `PH` (hardware) fuori numerazione e **P10** (terrain georeferenziato), che è un piano autonomo con le proprie accettazioni, **chiuso il 2026-12-13** (P10.1–P10.9 consegnati, verifica in §P10.9). Il **ponte C#** dei comandi 3D è chiuso: i 20 MiniTest del dominio `WORLD` girano su C99Native, IL, PCode e VM/C. **P5 è chiuso (2026-11-27, nove blocchi)**: culling per oggetto, superficie interattiva, buffer a capacità dinamica (200k triangoli), **raggi** (`SHOOT`/`USE`/`SEES`), **statistiche** (`SCENE.STATS`), keyframe TRS, LOD, instancing, skinning a 64 ossa e **piste di chiavi degli ossi** (`SCENE ANIM`). **P6 è chiuso (2026-11-28)**: audio posizionale (`SCENE SOUND`) e il controllore in prima persona — pad, mouse-look, salto, accovacciato — con `shared/samples/3d/Walk.bas` e `shared/minitests/3d/scene_walk.bas` identici su quattro gambe. **P7 è chiuso (blocchi 1–9, l'ultimo `INPUT` a campi)**: il blocco 1 (layer 2D con palette propria, priorità, backdrop e composizione) è consegnato il 2026-11-28 con il selfcheck `P7-LAYERS ok=65 fail=0`; l'**audit di §5** dello stesso giorno (14 righe, ognuna con prova `file:riga`) ha ridato l'ordine ai blocchi: prima la **collisione per pixel opaco**, la superficie BASIC dei layer per ultima. Il **blocco 2** (collisione per pixel opaco, `P7-COLLIDE-PIXELS ok=27 fail=0`) è consegnato il 2026-11-28; il **blocco 3** (gruppi di sprite, path e `MOVETO` a tick, `P7-SPRITE-GROUPS ok=97 fail=0` + `P7-SPRITE-PATH ok=90 fail=0`) è consegnato lo stesso giorno; il **blocco 4** (schermo di testo 80×25 a celle 8×12, `P7-TEXTSCREEN ok=82 fail=0`) è consegnato il 2026-11-28; il **blocco 5** (`PRINT USING`, `DESIGN` da righe ASCII e `PEEK`/`POKE` di memoria virtuale: `P7-PRINT-USING ok=39`, `P7-DESIGN ok=36`, `P7-PEEK ok=23`) è consegnato lo stesso giorno, e `PRINT USING` è poi stato collegato al linguaggio su C99Native; nello stesso giorno la **composizione è stata assegnata alle pagine** (i layer scrivono in pagina con `gmb_layers_blit_page`) e il modulo è passato in `src/gmb_graphics_layers.c`; **P8 (tooling) è chiuso il 2026-11-29** — `obj2gmbscene.bas`, i gate degli asset e dei renderer, `SCENE LOAD "file" [, o]` (OBJ / `gmb-3d` mesh / GLB) e l'ispettore `gltfdump`. **P9 (guide e release) è consegnata il 2026-11-29**: la guida `Guide/utente/WORLD-Guida-Utente.md` (prima mancante del tutto), la sezione `SCENE AA on|off` e il polimorfismo 3D nella guida `SCENE`, e `docs/Migrazione-Engine1999.md` con le divergenze dichiarate (§P9 per il dettaglio), con le **schede tool chiuse** — `tools_docs.sh --check` sul vault vero è **verde** (exit 0, 165 schede, 0 divergenti, 0 assenti) — e `check_minitests.sh` **eseguito** il 2026-11-29: `2520 file, 2479 eseguiti — PASS 2476 · CC-FAIL 0 · DRIVER-FAIL 3`, gate **FAIL** per 3 regressioni che stanno nel lavoro **non committato** di un'altra sessione sull'emitter C (§P9). **P7 è chiuso**: gli otto blocchi hanno il motore C e il blocco 8 (superficie BASIC dei layer) è consegnato il 2026-11-29; il **blocco 2 è chiuso** il 2026-11-30 (`COLLIDEPIXELS`), il **blocco 3 è chiuso** il 2026-11-30 (`SPRITE SIZE/PATH/MOVETO` + le sei letture, con MiniTest/sample/guida a quattro gambe), il **blocco 4 è chiuso** lo stesso giorno (`TEXTSCREEN ON/OFF/CLEAR/PEN/LOCATE/WRITE/SCROLL/RENDER` + le otto letture, con MiniTest/sample/guida a quattro gambe) e il **blocco 5 è chiuso** il 2026-12-01 (`PRINT USING`, `DESIGN` e `PEEK`/`POKE` a parità quattro gambe, con MiniTest, sample e guida); il **blocco 6 (`S`/`A`/`X`) è chiuso** il 2026-11-29 con `X<var$>` su tutte e quattro le gambe.
> **P11 — chiuso (2026-12-15)**: il perimetro che P10 ha lasciato fuori di proposito (immagine ortorettificata, ri-ancoraggio ENU, stitching, ombra del rilievo, acqua, dettaglio, scrittura delle quote, geoide, tile vettoriali) è in blocchi numerati con la loro accettazione misurabile, in §P11, e l'ultimo blocco (P11.9) è consegnato il 2026-12-15. **`PH` (hardware con parità) è consegnato il 2026-12-15**, fuori numerazione: renderer OpenGL 3.2 core offscreen caricato a runtime su macOS, `SCENE HARDWARE|SOFTWARE`, `SCENE.HWAVAIL`/`SCENE.RENDERER`, gate `check_3d_renderers.sh` con 10 scene (media max 0,90/255, pixel diversi max 1%) e SKIP dichiarato senza GPU. **Luci colorate + tonemap (fuori numerazione, oltre Engine1999) sono consegnati il 2026-12-16**: `SCENE LIGHT dx, dy, dz, livello [, r, g, b]` e opzione `scene.tone` (Reinhard esposto 2) con MiniTest `scene_light_color.bas`, sample `ColorLightTone.bas`, guida e specifica `M-LIGHT-COLOR`/`M-TONE`. **Ombre (shadow map low-res, PCF-lite) sono consegnate il 2026-12-16**: `SCENE SHADOWS 0..2` con MiniTest `scene_shadows.bas`, sample `ShadowMap.bas`, guida e specifica `M-SHADOWS`. **Post-FX (vignette, FXAA-lite) sono consegnati il 2026-12-16**: `SCENE FX 0..3` con MiniTest `scene_fx.bas`, sample `PostFX.bas`, guida e specifica `M-FX`. **Tilt vero (roll della camera) è consegnato il 2026-12-16**: `SCENE CAMERA x, y, z, yaw, pitch [, roll]` con MiniTest `scene_camera_roll.bas`, sample `CameraRoll.bas`, guida e specifica `M-TILT`. **Buchi fra piani sovrapposti (`WORLD PORTALHOLE`) sono consegnati il 2026-12-16**: `WORLD PORTALHOLE settore, x0, y0, x1, y1, to` e `WORLD.HOLES(settore)` con MiniTest `world_portalhole.bas`, sample `PortalHole.bas`, guida e specifica `W-PORTALHOLE`.
> **Base**: SDL2 (present di GMBasic) + `shared/libs/graphics` (vendored da `gmbsuite`) + `native/gmb_runtime_c`.
> **Riferimento esterno**: [`ekkehard-morgenstern/Engine1999`](https://github.com/ekkehard-morgenstern/Engine1999) — engine SDL2 in C, **GPL-3.0**, con due renderer 3D.
> **Regola di licenza**: di Engine1999 si replica il *comportamento*, mai il codice.
> **Revisione 2**: il piano v1 proponeva di scrivere la math da zero. **Sbagliato**: `gmbsuite/gmbgfx-3d` esiste già ed è vendorizzata qui. Ora il piano la riusa e costruisce l'engine *sopra*.
> **Revisione 3 (2026-11-19)**: il comportamento del riferimento è stato studiato e formalizzato in due documenti che ora fanno parte del piano — [`3D-Specifica-Comportamenti.md`](3D-Specifica-Comportamenti.md) (oracolo con ID: `W-*`, `M-*`, `C-*`, `T-*`, `F-*`, e contratto di crescita di `gmbsuite`) e [`Provenienza-3D.md`](Provenienza-3D.md) (cosa si può portare: semantica e numeri di compatibilità, mai espressione). Ogni funzione del motore deve avere un ID nella specifica *prima* di essere scritta.
> **Nota tecnica (prerequisito di P2/P3)**: [`Nota-Tecnica-Thread-Present-3D.md`](Nota-Tecnica-Thread-Present-3D.md) fissa chi chiama cosa (BASIC/render sul GPM, SDL/present sul main thread), se il frame è sincrono o park, cosa succede se `RENDER` è dentro un handler, e le guardie da aggiungere (`R3`–`R9`).

---

## 0. Vincoli (licenza, perimetro, regole di casa)

1. **Licenza Engine1999 = GPL-3.0** (con `LICENSE-EXCEPTION` solo per programmi nel *suo* linguaggio). GMBasic ha licenza diversa (`LICENSING.md`): **nessuna copia** di codice, header, tabelle, costanti o asset. Parità per **reimplementazione pulita** dalla specifica osservabile (`gfxops.h`, `docs/3d-subsystem.md`, `docs/3d-mesh-subsystem.md`, `docs/graphics-subsystem.md`) e dal comportamento misurato.
2. **Perimetro**: `GMBasic/` dentro il monorepo è libero; **`gmbsuite` è un progetto separato** (suo `AGENTS.md`: non toccare GMBasic; e specularmente noi non tocchiamo gmbsuite senza permesso esplicito). Il piano **prevede** modifiche a `gmbsuite/gmbgfx-3d`: vanno autorizzate prima di scriverle (§11).
3. **Regole di casa GMBasic** che il piano rispetta: logica condivisa solo in `native/gmb_runtime_c` (§0bis), **una sola implementazione**; TokenKind come unica chiave di dispatch; nessuna variabile d'ambiente; file < 1200 righe; GPM per ogni callback; niente Python (`tools/` in BASIC/C/shell); per ogni comando/funzione: **MiniTest + sample + guida** sui 4 backend.

---

## 1. Inventario di Engine1999 (cosa va replicato)

> **L'inventario esecutivo è la specifica**: [3D-Specifica-Comportamenti.md](3D-Specifica-Comportamenti.md). Le sezioni che seguono restano come panoramica; il contratto verificabile (default, limiti, sentinelle, casi limite, invarianti di authoring) è lì, voce per voce con un ID citabile nei MiniTest.
> Studiare il riferimento serve a capire **cosa succede**, non a riprodurne la scrittura: le regole di provenienza sono in [Provenienza-3D.md](Provenienza-3D.md). Sono state studiate anche fonti indipendenti (Doom/Build internals, raycasting di Lode Vandevenne, specifiche Khronos su clip/UV prospettici, formule di attenuazione e fog, passo fisso e replay, vincoli di thread di SDL) per i casi che il riferimento non copre.

Verificato sui sorgenti e sulla doc (144 commit, C 98,8%).

### 1.1 Esecuzione
Compilatore BASIC → bytecode (`bascomp/bastok/baspgm`), interprete, `BUILD` a eseguibile, `instset.h` con 4096 istruzioni estese; il dispatch grafico passa da `GFXC`/`GFXQ` con parametro = **numero di operazione** su tabella. GMBasic ha già 4 backend e `gmb build`: **niente da replicare**; il *modello a tabella* è già quello di GMBasic (TokenKind).

### 1.2 Grafica 2D (`docs/graphics-subsystem.md`)
Schermo **640×300**, **5 layer** in priorità (background → tile → text → graphics → sprites), ogni layer bitmap di **indici palette** con **palette ARGB propria**, priorità scambiabili, backdrop, ridisegno dei soli layer `modified`.
**Tile**: 41×13 celle 16×24, mappa 16×16 (256 immagini), scroll 0..15 px. **Sprite**: 256 (0..247 programma, 248..255 riservati, 255 = puntatore), priorità 0..7, sequenze (256×15), `MOVETO`, **gruppi** `n,SIZE w,h`, **path** (`X+n/W/A/E/[ ]n/R`), collisioni **per pixel opaco** sprite-sprite e sprite-tile con bit indicatori. **Text**: 80×25 celle 8×12, penna/carta per cella, `SYMBOL`, `TXT FILL/COPY/INVERT/SAVE/LOAD`. **Graphics**: penna, `MODE` SET/CLEAR/XOR/OR/AND, PSET/LINE(B/BF)/CIRCLE+archi+ellisse/PAINT/RADIUS/GRAB/BLIT/TEXT scalato/**DRAW** GW-BASIC/LOAD-SAVE BMP con quantizzazione/`VSYNC`/`RESET`. **`DESIGN`/`@`** per disegnare immagini come righe ASCII. **Screenshot** composto.

### 1.3 Toolkit UI
Label, button, check, radio, text field, list, progress, slider, panel, **window trascinabile**, editor multi-riga (selezione/clipboard/undo/caret), tab strip, canvas a celle, grid di caratteri, temi, sintassi colorata, eventi con `KIND/VALUE`, `UI JOY`.

### 1.4 Audio
8 canali logici a 44100 Hz: note/frequenze/glissando, wave 0..3 + **strumenti 4..63**, **ADSR**, vibrato, tremolo, **pan**, **cutoff con glide**, `playchord`, `syncchans`, BPM, **`MML PLAY`**, `busy/silence`.

### 1.5 Altro linguaggio
`JSON` (14 op), `PRINT USING`/`FORMAT$`, `INPUT` a campi, `PEEK/POKE/PEKS`, `ON KEY/JOY/MOUSE/COLLISION/UI/SPRITE` eseguiti **tra due istruzioni**, timer, `SECURITY` sui path.

### 1.6 `W3D` — settori/portali (software, stile Doom/Duke)

* Settori (pavimento/soffitto/texture/luce) + pareti; parete con settore dietro = **portale**; **thing** billboard.
* **Un ray 2D per colonna di schermo** con ricorsione nei portali (max 64/raggio): nessun BSP, nessun sort; pareti textured per colonna, pavimenti/soffitti **per pixel prospettici**; **depth buffer float**; pitch = shear dell'orizzonte.
* Luce: livello settore × distanza → **color map a 32 righe** dalla palette; traslucenza con tabella 256×256 lazy.
* Limiti: settori 0..4095, thing 0..1023, 4 traslucidi per colonna; player 56/occhio 46/step 24; 1 unità = 1 pixel texture.
* Nel motore: **movimento** (sliding, gradini, portali abbastanza alti, `HIT` a bit), **shoot** (raycast), **use** (portale davanti), **sees** (LOS).
* Tempo: `TICK`, `SECMOVE` (porte/ascensori), `ANIM`, `SCROLL`, `LIGHTFX`, `LAMP`, `THINGTRANS`, `SLOPE`, `FAR`, `SKY`, `COLORMAP`, `GHOST`, `WORLD` (JSON).
* Misurato: **0,5 ms/frame a 320×150**, **2 ms a 640×300**.
* Non fatto: hardware, sprite multi-angolo, >4 traslucidi/colonna.

### 1.7 `M3D` — mesh (software + OpenGL 2)

* **Oggetti 0..16383** (posizione, yaw, luce, flag), **thing** billboard, **8 lampade** (point o **cono spot**), **zone** AABB con tag, world da JSON.
* Pipeline: cull (back/fuori schermo/dietro), clip **near = 2**, **z-buffer**, **UV prospettici**, luce per pixel (oggetto + lampade) × fog → riga color map; ordine sky → opachi/masked → thing far→near → traslucidi far→near; `FAR`; `DRAWN`.
* Flag: 1 masked, 2 translucent (mix 50/50, con alpha di palette per texel), 4 passable, 8 see-through, 16 two-sided.
* **Due renderer** dietro `m3drend_t`: software a palette e **OpenGL 2 caricato a runtime** (`SDL_GL_LoadLibrary` + `GetProcAddress`, nessuna lib GL linkata), parità verificata (media <1,2/255, solo bordi).
* Misurato: ~1,6 ms a 320×150 software; hardware 1,7–2,9 ms a 640×264 su GPU reale (readback dominante).
* Non fatto: culling spaziale, skeletal, LOD, ombre, HDR.

---

## 2. Cosa ha **già** GMBasic (evidenza)

### 2.1 Runtime grafico 2D

| Area | Stato | File |
|---|---|---|
| Framebuffer software, pagine, palette VGA/EGA, primitive, TTF, texture PNG, canvas, tilemap, chart, collisioni, screenshot | **Sì** | `gmb_runtime_c/src/gmb_graphics.c` (1071) |
| Present SDL2: framebuffer → `SDL_Texture` ARGB8888; sprite via `SDL_RenderCopyEx` | **Sì** | `gmb_gfx_present_sdl.c` (643) |
| Present alternativo Vulkan/Metal | **Abbozzo** | `include/gmb_gfx_vulkan.h`, `tests/gmb_gfx_vulkan_selfcheck.c` |
| Input tastiera/mouse/pad | **Sì** | `gmb_gfx_input.h`, `gmb_joy.c` |
| Math matriciale | **Sì** | `MATRIX`/`VECTOR`, `LINALG.MATRIX.{TRANSLATE,ROTATE,SCALE,MULTIPLY,WORLD,VIEW,PROJECTION}` |
| Dispatch TokenKind (1918 token) → parser per dominio → emitter `gmb_gfx_*` | **Sì** | `frontend/src/parser/gmb_parser_stmt_*.c`, `gmb_c99_emit.c` |

### 2.2 La suite già vendorizzata: `shared/libs/graphics` (= `gmbsuite/gmbgraphics`)

`VENDOR.md` documenta la catena: **`gmbsuite/gmbgfx-*` → copia in `shared/libs/graphics/{src,include}` → `bash build.sh` (`libgmbgraphics.dylib`) → verifica `tools/sh/gmb_lib.sh check graphics`**. Sorgenti condivisi (compute/math) **non** copiati: una sola copia nel monorepo.

Domini: `gmbgfx-color`, `gmbgfx-2d` (image/bitmap/shape), **`gmbgfx-3d`**, `gmbgfx-surface` (colormap, heatmap, mesh da heightfield), `gmbgfx-codec` (BC1). Test d'integrazione `gmbgraphics/test/run_tests.c`: **220 check eseguiti** dopo P0 (**191** prima); contando il testo, le righe con `check(` erano **198** con 191 eseguiti (1 è la definizione `static void check(`, 3 sono `else check(...)` su rami non percorsi): il numero da citare è quello che stampa il binario, non il conteggio del testo.

**`gmbgfx-3d` oggi (misurato: 1.248 righe nei 5 `src/gm_*.c` + 336 righe di header)**: `gm_gfx_geom` (AABB, `mat4_perspective/ortho/look_at`, frustum, decompose SRT, camera make/view/projection/view_projection/orbit/translate/ndc_ray_dir), `gm_gfx_intersect` (9 coppie sfera/box/piano/segmento/triangolo/cerchio), `gm_gfx_ray` (ray make/at, sphere/plane/triangle/aabb/box, **DDA su griglia** = base Wolfenstein, reflect/refract, cilindro/cono + normali, `gm_shade_phong`, volume render), `gm_gfx_mesh` (sfera UV, box, piano, cilindro: i generatori originali restano a **sole pos + indici**; **P0 ha aggiunto** `gm_mesh_attrs` con normali/UV e 4 generatori `*_uv` **senza modificarli**), `gm_gfx_raster` (target **float RGB + depth float**, `triangle` con colore per vertice, `clip_near`; **P0 ha aggiunto** `gm_tex`, `gm_raster_triangle_tex` con UV prospettici e `gm_raster_to_argb`).

**Superficie BASIC `GFX3D`** (`shared/include/gfx3d.inc`, **60 righe `DECLARE`** — misura: `grep -cE '^DECLARE'`; le 62 occorrenze della parola includono 2 righe di commento — tutte `DECLARE FUNCTION`, tutte con `LIB "gmbgraphics"` e `ALIAS "ofx_gfx_*"`): prospettiva/ortho/lookat, AABB, frustum, decompose, camera (view/projection/view-projection/orbit/translate/ndc-ray), raggi e intersezioni, Phong, volume, mesh primitive con handle (`MESHNV/MESHNT/MESHPOS/MESHTRI/MESHFREE`), **raster con handle** (`RASTERNEW/.../RASTERTRI/RASTERCLIPNEAR`), `MESHSURFACE` (terreno da heightfield), `RAYCASTDDA(EX)`, cilindro/cono, `AABBTRANSFORM`, `RAYAT`, `CAMERAORBIT/TRANSLATE/NDCRAY`. Contratto dichiarato nei test: **«Solo calcolo: nessun display, parità 4 backend»**.

Copertura esistente (misurata): `shared/minitests/graphicsffi/gfx3d_core.bas` **139 righe / 30 campi `EXPECT`**, `gfx3d_more.bas` **110 righe / 23 campi** (in totale 249 righe e 53 asserzioni), più `gfx2d_*`, `gfxcodec_bc1`, `gfx_color_shape`.

**Conclusione**: GMBasic ha già la **fondazione 3D** (math, camera, mesh primitive, ray, raster con depth, DDA, terrain, colormap) esposta a BASIC. **Non** ha: render target con **texture/UV prospettici**, scena/oggetti, renderer **a settori**, modello di **luce/fog**, animazione, IO modelli, integrazione col **framebuffer/present**, e nessun comando `SCENE`/`WORLD`. L'engine va costruito **sopra** questa base, non riscritto.

---

## 3. Architettura (rivista)

### 3.1 Decisioni

1. **Fondazione = `gm_gfx_*`** (stessa sorgente della suite): niente `gmb_3d_math.c`. Si riusano `gm_vec/mat/quat` (`shared/libs/math`), `gm_gfx_geom`, `gm_gfx_intersect`, `gm_gfx_ray`, `gm_gfx_mesh`, `gm_gfx_raster`, `gm_gfx_surface`, `gm_bc1`, e il decoder `shared/libs/media` (già vendorizzato: PNG/JPEG/BMP) per le texture.
2. **L'engine vive nella suite** (`gmbsuite/gmbgfx-3d`, nuovi sorgenti di dominio) perché è lì che vivono le librerie grafiche, è testabile stand-alone (`make -C gmbgraphics test`) ed è riusabile fuori da GMBasic. Poi si **vendorizza** in `shared/libs/graphics` (riga in `VENDOR.md`).
3. **Lo stato (scena, settori, camera, luci) vive nel runtime**, non nella dylib. Motivo misurato nel codice: le FFI caricano `libgmbgraphics.dylib` via `dlopen` con cache (`gmb_ffi_dl.c`): dylib + copia statica = **due istanze**, e una scena creata da BASIC non sarebbe quella renderizzata. Quindi: `GFX3D` resta una superficie **stateless** (solo calcolo, com'è oggi); l'engine ha un unico stato dentro `gmb_runtime_c`, che **compila gli stessi sorgenti** vendored (una sola *sorgente*, nessuna *doppia istanza*).
4. **Renderer software = riferimento** (determinismo, golden image, oracoli MiniTest); hardware opzionale con tolleranza dichiarata.
5. **Nessuna dipendenza nuova**: SDL2, zlib, cJSON, `gm_gfx_*`, `libmedia`. Niente GL linkato (eventualmente caricato a runtime come fa Engine1999).
6. **Thread**: BASIC e render **sul GPM**, present e SDL **sul main thread**, una sola via di comunicazione (frame pubblicato per puntatore + contatore atomico). Il render è **sincrono** (CPU pura, nessuna attesa); il park serve per I/O, mai per disegnare. Dettagli e invarianti in [`Nota-Tecnica-Thread-Present-3D.md`](Nota-Tecnica-Thread-Present-3D.md). **Correzione del 2026-11-19**: il GPM è **multi-worker** (`gmb_gpm_start` avvia `min(ncpu, 8)` thread e i task migrano), quindi «il thread del GPM» non esiste: la proprietà è **del task** (`gmb_cur()`), e lo stato 3D ha **un solo task proprietario alla volta** — il secondo che renderizza riceve un errore, non un'attesa (`R3`).
7. **Target ARGB** (`0x00RRGGBB`, come le pagine 2D), non indicizzato: la luce si quantizza su 32 livelli in **fixed point**, l'alpha vive nelle texture, la palette serve solo ai colori *nominati* (`palette_rgb`). Decisione e cosa si perde: specifica §11.
8. **Un solo schema JSON** (`gmb-3d` v1, `kind: "sectors"|"mesh"` obbligatorio e unico, un documento per file, estensione `.gmbscene`), non due dialetti: un loader, un reporter di errori, una migrazione, un round-trip — quindi un solo `F-*` per tipo invece di due copie che divergono. Il `kind` sbagliato è un errore immediato (`WORLD` rifiuta `mesh`, `SCENE` rifiuta `sectors`). Motivi, costo e cosa la ribalterebbe: specifica §12.1.
9. **Nessun comando `WORLD CHECK`**: le invarianti `W-INV-*` sono **fatali nel load** (elemento nominato, `ON ERROR`) e il controllo in blocco è il tool `tools/c/world_check.c` in `tools_verify.sh`. Motivi: non pagare ~8 artefatti di superficie (§3.4) per un'operazione di sviluppo, e non avere due punti d'ingresso alla stessa funzione. Dettagli: specifica §12.2.
10. **`SEES(n)` = `1` vede, `0` non vede, `−1` thing inesistente**, non la sentinella invertita del riferimento: `−1` = *assente* in tutta la superficie (`TON`, `SECTORAT`, `ZONE`, `USE`), e l'inversione è la trappola n.1 per chi scrive un gioco. Divergenza dichiarata (`C-DIVERGE-SEES`), migrazione in guida (P9). Motivi: specifica §12.3.
11. **Tutto il motore è compatibile GPM** (deciso il 2026-11-19): comandi e `RENDER` solo dentro un task (`gmb_gpm_in_task()` = `gmb_cur()!=NULL`), I/O che **parca** il task (`gmb_c99gpm_extjob_*`) con ripiego sincrono fuori da un task, ciclo di gioco **park-based** come `gmb_form_frame` (niente `gmb_sleep_ms`, niente spin), eventi dispatchati dal GPM (mai sul thread SDL), cap del present **senza backpressure**, stato 3D letto da T0 solo tramite atomi pubblicati dal task, tool nativi (`world_check.c`, oracolo P1) che non avviano lo scheduler. Motivo: è AGENTS §0ter applicato al 3D; l'alternativa — un worker che aspetta, o un handler invocato su T0/T2 — è la classe di bug che il GPM esiste per impedire (precedente: `faa0ae27`). Obbligazione per decisione e invarianti: nota tecnica §3 (`R1`–`R11`) e **§14**, riga `C-GPM` della specifica.

### 3.2 Strati

```
        BASIC:  SCENE ... / WORLD ... / SCENE.FUNC() / WORLD.FUNC()
                              │
        parser C + C# (TokenKind + sotto-verbo) ── emitter C99 / VM ──► gmb_3d_*()
                              │
   ┌──────────────────────────▼───────────────────────────────────────────┐
   │ native/gmb_runtime_c (stato unico, presenti, frame, errori)          │
   │  gmb_3d_api.c     facade, handle, opzioni (settings, no env)         │
   │  gmb_3d_frame.c   VIEW/clip, target (pagina, canvas), present        │
   │  gmb_3d_scene.c   oggetti, thing, lampade, zone, culling, LOD        │
   │  gmb_3d_mesh3.c   geometria con attributi (nrm/uv), materiali        │
   │  gmb_3d_rt.c      render target: ARGB 0xRRGGBB, z, UV prosp.         │
   │  gmb_3d_sector.c  settori/portali, moving sectors, sky               │
   │  gmb_3d_collide.c move/shoot/use/sees                                │
   │  gmb_3d_light.c   luce 32 livelli, lampade, fog, traslucenza         │
   │  gmb_3d_shadow.c  mappa d'ombra 64×64 della direzionale (PCF 2×2)     │
   │  gmb_3d_anim.c    keyframe TRS, skinning (64 ossa)                   │
   │  gmb_3d_io.c      JSON world/scene (cJSON), OBJ/GLB subset           │
   │  gmb_3d_audio.c   audio posizionale (attenuazione + pan)             │
   └───────▲──────────────────────────────▲───────────────────────────────┘
           │ compilato dagli stessi sorgenti (statico)
   ┌───────┴──────────────────────────────┴───────────────────────────────┐
   │ shared/libs/graphics  (vendored da gmbsuite/gmbgraphics)             │
   │  gm_gfx_geom/intersect/ray/mesh/raster/surface/color/codec           │
   │  + NUOVI (in gmbsuite/gmbgfx-3d, poi vendored):                      │
   │    gm_gfx_rt.c     target ARGB, UV prospettici, mip, wrap            │
   │    gm_gfx_scene.c  gerarchia, ordine, culling per oggetto            │
   │    gm_gfx_sector.c portali (ray per colonna) riusando DDA            │
   │    gm_gfx_light.c  colormap, lampade, fog, traslucenza               │
   │    gm_gfx_anim.c   keyframe/skinning                                 │
   └──────────────────────────────────────────────────────────────────────┘
                              │
        present: SDL2 (framebuffer → texture, invariato) · SDL_RenderGeometry (opz.) · Vulkan/Metal (opz.)
```

### 3.3 Due mondi, due comandi

| Namespace | Modello | Parità |
|---|---|---|
| `WORLD` | settori + pareti/portali + thing | 1:1 `W3D` |
| `SCENE` | mesh + billboard + lampade + zone | 1:1 `M3D` |

Condivisi: math (suite), camera/player, color map, fog, texture, present, audio, IO. Il raycast per colonna di `WORLD` **non** è il raster di `SCENE`: stessa camera, pipeline diversa.

### 3.4 Aggiunta di un comando: pipeline obbligatoria

1. `TokenKind.cs` (+ `Lexer.Keywords.cs` se riservata) — 2 soli gruppi nuovi (`Scene`, `World`), sotto-verbi su token esistenti dove possibile.
2. `tools/basic/gen_c_tokenkind.bas` → `gmb_tokenkind.h/.c` (`--check` in gate).
3. `frontend/src/gmb_lexer.c` se riservata.
4. parser: `gmb_parser_stmt_scene.c` / `gmb_parser_stmt_world.c` (pattern `RegisterCommand(TokenKind.Screen, ...)` di `StdLib.Graphics.cs`).
5. emitter: `gmb_c99_emit_3d.c` (solo chiamate `gmb_3d_*`).
6. StdLib C# (`RegisterCommand`/`RegisterFunction`) per IL/PCode via **P/Invoke** alle stesse funzioni C.
7. `gmb_audit` (superficie canonica 982 → N) + `tools/README.md`.
8. MiniTest + sample + guida (§6).

---

## 4. API: parità 1:1 e oltre

### 4.1 `WORLD` (da `W3D`)

`WORLD RESET` · `TEXTURE n, a$` · `SECTOR s, floor, ceil [, tf [, tc [, light]]]` · `WALL s, x1, y1, x2, y2, tex [, next]` · `WALLTEX s, i, mid, upper, lower` · `WALLOFF s, i, xo, yo` · `WALLFLAG s, i, flags` (1 masked, 2 no-pass, 4 no-shot/sight, 8 sky, 16 translucent) · `HEIGHT s, floor, ceil` · `LIGHT s, l` · `TAG s, v` · `SKY tex [, repeat [, shift]]` · `CAMERA x, y, angle [, pitch [, lift]]` · `TURN dangle [, dpitch]` · `PLAYER radius, height, eye, step` · `VIEW x, y, w, h [, scale [, fov]]` · `FOG d` · `FAR d` · `COLORMAP` · `RENDER` · `MOVE f, r` · `LIFT h` · `THING n, x, y, tex, w, h` (+ `THINGZ/TEX/OFF/MOVE/LIGHT/TRANS`) · `SLOPE s, kind, gx, gy [, ox, oy]` · `TICK s` · `SECMOVE s, speed, floor [, ceil]` · `ANIM n, first, count, fps` · `SCROLL s, kind, dx, dy` · `LIGHTFX s, mode [, amount [, rate]]` · `LAMP n, x, y, z, radius, amount` · `GHOST s, flag` · `CLEAR` · `WORLD` (da JSON).

Funzioni: `WORLD.X/Y/Z/ANGLE/PITCH/SECTOR/SECTORAT(x,y)/FLOORAT/CEILAT/FLOOR/CEIL/LIGHT/TAG/WALLS/SECTORS/TX/TY/TSECTOR/TON/DIST/BEARING/HIT/SHOOT(range)/SHOTKIND/SHOTDIST/SHOTX/SHOTY/USE(reach)/SEES(n)/TEXW/TEXH/TZ/FLOORZ/VISITED/SLOPE/SECTORZ(x,y,z)/MOVING/TIME/LIGHTNOW/WALLINFO/SECINFO/THINGINFO`.

### 4.2 `SCENE` (da `M3D`)

`RESET` · `TEXTURE` · `CLEAR` · `VIEW x,y,w,h [, scale [, fov]]` · `FOG` · `FAR` · `SKY tex [, repeat [, shift]]` · `COLORMAP` · `RENDER` · `OBJECT o [, flags [, light]]` · `VERTEX o, x, y, z [, u [, v]]` · `FACE o, a, b, c, tex` · `QUAD o, a, b, c, d, tex` · `BOX o, x1, y1, z1, x2, y2, z2, tex` · `OBJPOS o, x, y, z [, yaw]` · `OBJSHOW/OBJLIGHT/OBJFLAGS` · `THING n, x, y, z, tex, w, h` (+ `POS/TEX/OFF/LIGHT/TRANS/MOVE`) · `CAMERA x, y, z, yaw [, pitch]` · `TURN` · `PLAYER` · `MOVE` · `LIFT` · `LAMP n, x, y, z, radius, amount [, dx, dy, dz, angle]` · `ZONE id, x1, y1, x2, y2, z1, z2 [, tag]` · `WORLD` · `SOFTWARE` / `HARDWARE`.

Funzioni: `SCENE.X/Y/Z/EYE/YAW/PITCH/LIFT/HIT/FLOORZ/FLOORAT/CEILAT/TON/TX/TY/TZ/DIST/BEARING/SHOOT/SHOTKIND/SHOTOBJ/SHOTDIST/SHOTX/SHOTY/SHOTZ/USE/SEES/TEXW/TEXH/OBJON/OBJX/OBJY/OBJZ/OBJYAW/VERTS/TRIS/DRAWN/ZONE/ZONETAG/RENDERER/HWAVAIL`.

> **Agganciate a P3 (2026-11-24) e P4 (2026-11-25)**: dalla superficie di §4.2 sono reali
> `RESET`, `VIEW w, h, fov`, `TEXTURE celle | "file.png"`, `OBJECT r, g, b [, flags [, luce]]`,
> `VERTEX x, y, z, u, v`, `QUAD a, b, c, d`, `BOX x0, y0, z0, x1, y1, z1`, `OBJPOS x, y, z, yaw`,
> `CAMERA x, y, z, yaw, pitch`, `LIGHT dx, dy, dz, livello`, `SMOOTH|ALPHA|TWOSIDED on|off`,
> `LAMP n, x, y, z, raggio, quantità [, dx, dy, dz, angolo]`, `FOG d`, `FAR d`,
> `SKY repeat, shift`, `COLORMAP`, `THING n, x, y, z, w, h`, `RENDER`, `PRESENT`, `SAVE path$`;
> letture `SCENE.VERTS/TRIS/DRAWN/CULLED/PIXELS/HASH/PIXEL(x, y)`. `SKY` richiede **entrambi** gli
> argomenti e usa la texture corrente.
>
> **SCENE v2 chiusa (2026-12-01)**: dalla superficie di §4.2 restano fuori solo `WORLD`,
> `SOFTWARE`/`HARDWARE` e la forma `OBJECT o, flags, luce` (indistinguibile dalla tinta a tre
> argomenti: la luce resta `OBJLIGHT`). Sono agganciate, oltre al primo blocco, le forme a **id
> oggetto esplicito** (`VERTEX o, x, y, z, u, v [, nx, ny, nz]` e `BOX o, …`, che **non** cambiano
> l'oggetto corrente), `OBJECT o` / `OBJECT o, flags`, `TEXTURE n, <sorgente>` sul banco di otto
> slot, i verbi per-thing `THING POS|MOVE|TEX|OFF|LIGHT|TRANS` (verbo su due parole) e le letture
> `SCENE.OBJON/OBJX/OBJY/OBJZ/OBJYAW`. Divergenze e stato completo: §6 P4/P5. La superficie è
> documentata in `Guide/utente/SCENE-Guida-Utente.md`.

### 4.3 In più (oltre Engine1999)

| Funzionalità | API | Perché |
|---|---|---|
| Skinning (64 ossa) | `SCENE BONES`, `WEIGHT o,v,bone,w`, `POSEBONE`, `ANIM b,t,…` (piste di chiavi degli ossi) | assente là — **consegnato** 2026-11-27 (M-SKIN, `P5-SKIN ok=59`, `scene_skin.bas` + `scene_anim.bas` su quattro gambe) |
| Keyframe TRS | `SCENE KEY o, t, x,y,z,yaw,pitch,roll` + `SCENE TIME t` | animazioni dichiarative — **consegnato** 2026-11-27 (M-KEY, `P5-KEY ok=49`, `scene_key.bas` su quattro gambe) |
| LOD + culling spaziale | `SCENE LOD o, dist, mesh` (culling interno) | Engine1999: "no spatial culling" — **consegnato** 2026-11-27 (M-LOD, `P5-LOD ok=35`, `scene_lod.bas` su quattro gambe) |
| Instancing per materiale | `SCENE INSTANCE o, src` | geometria e materiale (flag, luce base) dichiarati una volta e condivisi da N oggetti, trasformazione e tinta proprie — **consegnato** 2026-11-27 (M-INST, `P5-INST ok=92`, `scene_instance.bas` su quattro gambe) |
| Luci colorate + tonemap | `SCENE LIGHT dx, dy, dz, livello [, r, g, b]`, opzione `scene.tone` | là solo additive neutre — **consegnato** 2026-12-16 (M-LIGHT-COLOR/M-TONE, `scene_light_color.bas` + `ColorLightTone.bas` su quattro gambe, tonemap `scene.tone` Reinhard esposto 2) |
| Ombre (shadow map low-res, PCF-lite) | `SCENE SHADOWS 0..2` | là assente — **consegnato** 2026-12-16 (M-SHADOWS, mappa 64×64 della direzionale, dura o PCF 2×2, `scene_shadows.bas` + `ShadowMap.bas` su quattro gambe) |
| Tilt vero | `SCENE CAMERA x, y, z, yaw, pitch [, roll]` | là shear ~30° — **consegnato** 2026-12-16 (M-TILT, roll attorno alla direzione di vista; `scene_camera_roll.bas` + `CameraRoll.bas` su quattro gambe) |
| Buchi tra piani | `WORLD PORTALHOLE` | là non fatto — **consegnato** 2026-12-16 (M-PORTALHOLE, `world_portalhole.bas` + `PortalHole.bas` su quattro gambe) |
| Terrain con LOD | `SCENE TERRAIN` (su `gm_mesh_surface`) | riuso `gmbgfx-surface` — **pianificato in P10** (georeferenziato, non solo mesh) |
| Particelle | `SCENE PARTICLE n, x, y, z, size, r, g, b` | particelle billboard colorate (64 slot) — **consegnato** 2026-12-16 (M-PARTICLE, `scene_particle.bas` + `Particles.bas` su quattro gambe) |
| Audio 3D | `SCENE SOUND n, freq, dur, x,y,z, dist, vol` | attenuazione lineare e pan sul PCM sintetizzato, listener = camera — **consegnato** 2026-11-28 (M-SND*, `P6-SND ok=32`, `scene_sound.bas` su quattro gambe) |
| Post-FX | `SCENE FX 0..3` (vignette, FXAA-lite) | là assente — **consegnato** 2026-12-16 (M-FX, vignette intera e FXAA-lite, `scene_fx.bas` + `PostFX.bas` su quattro gambe) |
| IO modelli | `SCENE LOAD obj|glb` | là solo a mano/JSON — **consegnato** in **P8** (2026-11-29, M-MESH: OBJ, GLB/glTF e documento `gmb-3d` `kind:"mesh"`, MiniTest `scene_load.bas` e sample `mesh_load.bas` su quattro gambe) |
| Debug | `SCENE DEBUG 0..3` (wireframe, frustum, normali) | overlay cumulativo nel rasterizzatore: modi 0 spento / 1 wireframe dei triangoli disegnati / 2 + frustum / 3 + normali; non scrive la profondità, non conta nelle statistiche, `0` riporta al frame identico — **consegnato** 2026-12-01 (M-DEBUG, `scene_debug.bas` su quattro gambe) |
| Statistiche | `SCENE.STATS("tris"|"draw"|"culled"|"pixels"|"objs"|"bytes"|"allocs"|"renders"|"renders_max")` | misure, non impressioni; il tempo (`ms`) si misura fuori (`bench_3d.sh`), non nel frame (`M-STATS-MS`) — **consegnato** in **P5** (2026-11-27, M-STATS, `P5-STATS ok=22`, MiniTest `scene_stats.bas` su quattro gambe) |

> Le righe di questa tabella sono **extra oltre Engine1999**, elencate per completezza, **non** voci
> di accettazione di P0–P9: IO modelli e Statistiche sono consegnate (IO modelli in **P8**,
> Statistiche in **P5**). Il terrain fa eccezione: ha un piano autonomo in **P10**, con le proprie
> accettazioni.

---

## 5. Parità 2D residua (Engine1999)

Audit del 2026-11-28, fatto **prima** di scrivere altro codice: ogni riga è stata confrontata col
runtime e vale solo se ha una prova `file:riga`. Esito sulle 14 righe di P7: **3 già soddisfatte per
intero** (tile sotto-scroll, `JSON`, screenshot composto), **6 parziali al momento dell'audit** (layer,
text cells, `GFX DRAW`, `INPUT` a campi, UI dichiarativa, collisione per pixel) e **5 mancanti**
(gruppi, path, `MOVETO`, `DESIGN`, `PRINT USING`; `PEEK/POKE` di memoria sta dentro la riga parziale
di `INPUT`). Dopo i blocchi 2, 3, 4 e 5 del 2026-11-28 e le superfici BASIC dei blocchi 2, 3, 4 e 5
(2026-11-30 e 2026-12-01)
le parziali sono **0**: `INPUT` a campi è chiuso il 2026-12-02 (`FIELD.TEXT/MASK/MONEY/DATE/ERROR` sulle
quattro gambe e `@GET TYPE "masked"/"currency"` con normalizzazione alla conferma); UI dichiarativa e
layer sono **chiusi** (superfici BASIC dei blocchi 7 e 8/8bis), come collisione per pixel, gruppi, path,
`MOVETO`, text screen, `DESIGN`, `PRINT USING` e `PEEK/POKE` di memoria; le mancanti sono **0**. La
priorità degli sprite, che il blocco 1 presupponeva mancante, **c'è già per sprite**: il «layer» non
aggiunge nulla di osservabile agli sprite.

| Riga §5 | Stato | Evidenza (file:riga) | Cosa resta davvero |
|---|---|---|---|
| Layer multipli con palette propria + priorità | **parziale** (motore fatto) | motore: `src/gmb_graphics_layers.c:184` (`set_priority`), `:229` (ordine stabile), ponte `gmb_layers_blit_page:299`; selfcheck `P7-LAYERS ok=77 fail=0`. **Composizione: le pagine sono proprietarie** (deciso il 2026-11-28). Priorità sprite già indipendente: `src/gmb_graphics_sprite.c:45` + render a fasce `src/gmb_graphics.c:1061` | superficie BASIC (TokenKind `Layer` + 4 gambe + MiniTest + sample + guida); motore e ponte ci sono già |
| Tile/sprite a griglia con sotto-scroll 0..15 px | **tile: già c'è** | `src/gmb_graphics_tilemap.c:83-125`: l'offset è in **pixel** e il disegno è **per pixel** con nearest + skip `alpha < 8` → qualunque offset intero scorre esatto, non solo multipli di cella | il clamp 0..15 (regola del riferimento, non un comportamento assente) e l'eventuale variante «sprite a griglia» |
| Gruppi di sprite (w×h come un oggetto) | **completo** (superficie BASIC 2026-11-30) | `gmb_gfx_sprite_set_size:188` in `src/gmb_graphics_sprite_group.c` (layout `gmb_gfx_group_relayout:88`, tabella inversa testa→membro O(1) per SYNC); render/collisione group-aware in `src/gmb_graphics_sprite.c:284`/`:438` e `src/gmb_graphics.c:1064`; selfcheck `P7-SPRITE-GROUPS ok=97 fail=0`. Differenza dichiarata: cella = `cell_w/cell_h` della testa, non 16×24 fisso | — `SPRITE SIZE id, w, h` + `SPRITEGROUPCOLS/ROWS` sulle quattro gambe; MiniTest `graphics/sprite_motion_parity.bas` (`il == pcode == vmc == c99n`), sample `SpriteGroups.bas`, guida `SPRITE-GRUPPI-PATH-MOVETO` |
| Path di sprite (`X+n/M/W/A/E/[ ]n/R`) | **completo** (superficie BASIC 2026-11-30) | compilatore `path_compile:142` ed esecutore `gmb_gfx_sprite_path:299` in `src/gmb_graphics_sprite_motion.c`; `X+3*20` = 3 px **per frame** per 20 frame, `X=`/`Y=` istantanei, `W`/`T`/`E`/`[ ]n` (≤4 livelli) / `R`, 4096 comandi, 256 istantanei per frame; `A`/`D`/`H`/`S`/`P` = **errore esplicito** (niente sequenze immagini nel runtime C); selfcheck `P7-SPRITE-PATH ok=90 fail=0` | — `SPRITE PATH id, a$` + `SPRITEPATHACTIVE(id)` sulle quattro gambe (stesso MiniTest/sample/guida del blocco 3) |
| `MOVETO ticks` | **completo** (superficie BASIC 2026-11-30) | `gmb_gfx_sprite_moveto:389` e `gmb_gfx_sprites_tick:440` in `src/gmb_graphics_sprite_motion.c`: un passo per frame, arrivo esatto, sostituzione da nuova posizione/MOVETO; `gmb_gfx_sync` avanza un frame prima di disegnare (`src/gmb_graphics.c:1064`); selfcheck `P7-SPRITE-PATH ok=90 fail=0` | — `SPRITE MOVETO id, x, y, ticks` + `SPRITEX/SPRITEY/SPRITEMOVING` sulle quattro gambe (stesso MiniTest/sample/guida del blocco 3) |
| Collisioni per pixel opaco | **completo** (2026-11-30) | `gmb_gfx_collide_pixels` in `src/gmb_graphics_sprite.c:438` (geometria in `sprite_box:345`, soglia `GMB_GFX_OPAQUE_ALPHA:333` = quella del renderer); `gmb_gfx_collide` resta AABB (`src/gmb_graphics_sprite.c:284-317`, contratto delle 4 gambe invariato); selfcheck `P7-COLLIDE-PIXELS ok=27 fail=0` | — `COLLIDEPIXELS(id1, id2)` su quattro gambe, MiniTest dedicato (`parity4 --gfx`) e guida `COLLIDEPIXELS-Guida-Utente.md` |
| Text screen 80×25 a celle con colori | **completo** (superficie BASIC 2026-11-30) | modello: `gmb_gfx_textscreen_set:107`, `gmb_gfx_textscreen_write:156`, `gmb_gfx_textscreen_render:230` in `src/gmb_graphics_textscreen.c` (API `include/gmb_graphics.h:419`): 80×25 celle 8×12, penna/carta per cella, a capo, TAB a zone di 8, scroll, `cell()` in lettura; glifi dal bitmap ASCII 8×16 del runtime campionato a 12 righe (nessun font TTF); primitive TUI invariate (`include/gmb_graphics.h:397`, `src/gmb_gfx_cellfont.c:173`); selfcheck `P7-TEXTSCREEN ok=82 fail=0` | **CHIUSO il 2026-11-30**: `TEXTSCREEN ON/OFF/CLEAR/PEN/LOCATE/WRITE/SCROLL/RENDER` + `TEXTSCREENON/COLS/ROWS/X/Y/CHAR/FG/BG` sulle quattro gambe; MiniTest `graphics/textscreen_parity.bas` (`il == pcode == vmc == c99n`, `cc` + `tools/sh/zcc`), sample `TextScreen.bas`, guida `TEXTSCREEN` |
| `DESIGN`/`@` | **completo** per `DESIGN` (superficie BASIC quattro gambe, 2026-11-29); `@` fuori scope | `gmb_gfx_design:49` in `src/gmb_graphics_design.c` (API `include/gmb_graphics.h:385`): righe ASCII separate da `\n` (`\r` e `\n` finale tollerati), tutte della stessa larghezza, indici di palette in base 36 (`0-9`, `A-Z`/`a-z`), `.`/spazio trasparenti, max 256×256 e 4096 pixel; righe disuguali, caratteri non validi e dimensioni eccessive danno errore con messaggio (mai uno sprite a metà); lo sprite passa da `gmb_gfx_sprite_def`, quindi disegno, collisione e gruppi valgono invariati; selfcheck `P7-DESIGN ok=36 fail=0` | `@` (operatore di disegno inline) non ha semantica documentata nel repo: la definisce il linguaggio, e resta fuori scope. `DESIGN id, righe$` è a **parità quattro gambe** (MiniTest `graphics/design.bas` con `parity4 --gfx` → `PASS`, sample `graphics/PrintUsingDemo.bas`, guida `DESIGN-Guida-Utente.md`). **Linguaggio (2026-11-28)**: `DESIGN id, righe$` è un sottocomando grafico (sub 65) che chiama `gmb_gfx_design`, con l'errore del motore portato su `gmb_raise_error` (riga BASIC, catturabile); MiniTest `shared/minitests/graphics/design.bas` verde con `cc` e `tools/sh/zcc` |
| `GFX DRAW` (GW-BASIC) | **completo** (`S`, `A` e `X` fatti 2026-11-29) | `src/gmb_graphics_primitive.c`: `M/U/D/L/R/E/F/G/H/C/P/B/N` + `S<n>` (scala in quarti, `S4` = ×1, stato fra una `DRAW` e l'altra) e `A<n>` (rotazione di n×90° orari), applicati dal nuovo `draw_step`; selfcheck headless `gmb_gfx_draw_selfcheck` **32 check / 0 fail**; **`X<var$>`** (esegue la stringa di una **STRING GLOBALE**) con l'hook `gmb_gfx_draw_set_var_fn` + `gmb_gfx_draw_error()` (stampo di `gmb_eval_env_get_fn`) registrato da ogni gamba — C99 `__gmb_draw_x` emessa, VM/C su `global_names`, IL tabella (nome, valore), PCode su `GlobalNames` + `task.Globals` — e `draw_exec` ricorsivo (max 4 livelli, errore catturabile, mai muto); MiniTest `graphics/draw_scale_angle_perleg.bas` e `graphics/draw_x_var.bas` (`parity4 --gfx`: il == pcode == vmc == c99n), sample `shared/samples/graphics/DrawTurtle.bas`, guida `Guide/utente/DRAW-Guida-Utente.md`; il turtle managed di IL/PCode è stato **eliminato** lo stesso giorno (`DrawInternal` chiama `gmb_gfx_draw`) | — |
| `PRINT USING` / `FORMAT$` | **completo** (superficie BASIC su quattro gambe, 2026-12-01) | `GMB_TOK_Using` (`include/gmb_tokenkind.h:533`) è il blocco `USING … END USING` (risorsa), non la formattazione. Formattatore a campi: `gmb_print_using_format:242` in `src/gmb_print_using.c` (contratto `include/gmb_print_using.h`): `###`, `.##`, `,`, `+`/`-` iniziali e finali, `$$`, `**`, `&`, `!`, `\ \`, `_`; tipo incoerente, `^^^^` e buffer piccolo = errore esplicito, overflow numerico dichiarato con `%`, formato che riparte a capo quando i campi finiscono; `FORMAT$`/`FORMAT` c'era già (`gmb_format` in `src/gmb_format.c:1094`) e non dà errore di parse; selfcheck `P7-PRINT-USING ok=39 fail=0`. **Linguaggio (2026-11-28)**: `PRINT USING` è nel parser condiviso (`gmb_p_parse_print`, campo `print_using` nell'AST) e l'emitter C99 emette una chiamata a `gmb_print_using_stmt` (`src/gmb_print_using.c`), che prende i valori già valutati come `gmb_val_t` — stringa/numero lo decide il runtime dal valore, non una tabella di tipi per gamba; MiniTest `shared/minitests/strings/print_using.bas` verde su C99Native con `cc` e `tools/sh/zcc` **Parità quattro gambe (2026-12-01)**: `PRINT USING` è nel parser/AST C# (`PrintStmt.Using`), il Linker la propaga (resolver, binding, folding, rewrite, DCE), l'emitter IL chiama `IlRuntime.PrintUsing` (P/Invoke sulla libreria **pura** `libgmb_print_using`, compilata con `GMB_PRINT_USING_NO_STMT`) e la gamba PCode usa la syscall `PRINT_USING = 551`, che lascia la stringa formattata sullo stack e la stampa con gli opcode di `PRINT` (`OP_PRINT_LINE`, oppure `OP_PRINT_VALUE` + `OP_PRINT_FLUSH` con `;` finale); la gamba bytecode/VM-C emette la stessa syscall (`GMB_SC_PRINT_USING = 551`, handler `vm_sys_print_using` → `gmb_print_using_stmt`). MiniTest `shared/minitests/strings/print_using.bas` identico su `il == pcode == vmc == c99n` (`parity4 --gfx` → `PASS`) e verde con `cc` e `tools/sh/zcc`; sample `shared/samples/graphics/PrintUsingDemo.bas` (identico sulle quattro gambe), guida `Guide/utente/PRINT-USING-Guida-Utente.md` |
| `INPUT` a campi, `PEEK/POKE` | `INPUT` a campi e `PEEK/POKE` di memoria **completi** su quattro gambe (INPUT 2026-12-02, PEEK/POKE 2026-11-29) | `src/gmb_tui_inputmanager.c:8-72`: `text`, `masked`, `currency`, `date`. memoria **virtuale** da 64 KB: `gmb_peek:14`, `gmb_poke:20`, `gmb_peek_fill:27` in `src/gmb_peek.c` (contratto `include/gmb_peek.h`): indirizzi 0..65535, byte mascherati 0..255, indirizzo fuori intervallo = `-1` (nessun clamp silenzioso); differenza dichiarata: è memoria del programma BASIC, non video né di processo; selfcheck `P7-PEEK ok=23 fail=0` | `INPUT` a campi **chiuso il 2026-12-02**: `FIELD.TEXT/MASK/MONEY/DATE/ERROR` (letture pure sul motore `gmb_input_rules_*` in `src/gmb_tui_inputmanager.c`, contratto `include/gmb_input_field.h`, selfcheck `P7-INPUT-FIELD ok=56 fail=0`) e `@GET TYPE "masked"/"currency"` che convalida e normalizza il campo alla conferma; MiniTest `tui/input_field_parity.bas` e sample `Controls/InputFields.bas` a parità quattro gambe (`cc` + `tools/sh/zcc`), guida `Guide/utente/INPUT-CAMPI-Guida-Utente.md`; `PEEK/POKE` è a **parità quattro gambe** (MiniTest `memory/peek_poke.bas` con `parity4 --gfx` → `PASS`, sample `graphics/PrintUsingDemo.bas`, guide `PEEK`/`POKE`). **Linguaggio (2026-11-28)**: `POKE indirizzo, valore` è lo statement `GMB_STMT_MEMORY_POKE` (indirizzo in `file_num`, valore in `print_args[0]`), `PEEK(addr)` è la funzione a **un** argomento su `gmb_peek` (la forma a due argomenti resta `NET.PEEK(handle, n)`, stringa); fuori area = errore runtime esplicito per `POKE` e `-1` per `PEEK`. MiniTest `shared/minitests/memory/peek_poke.bas` verde con `cc` e `tools/sh/zcc` |
| Synth 8 canali + MML | **chiusa in P6** | `gmb_synth.c` sopra SDL audio | — |
| UI dichiarativa | **completo** (superficie BASIC 2026-12-01) | `include/gmb_form.h:95-137` (`gmb_form_add_*`), `src/gmb_widget_model.c`: modello **imperativo** completo. Descrizione dichiarativa: `gmb_form_config_t` (`gmb_tui_yaml.h`, parser `gmb_yaml_parse`) → `gmb_form_decl_apply`/`gmb_form_decl_live_*` (`src/gmb_form_decl.c`), selfcheck `P7-FORM-DECL ok=68 fail=0` | — `FORMDECL LOAD/SET/PUT/CLEAR` + 7 letture sulle quattro gambe, MiniTest `tui/form_decl_parity.bas`, sample `Controls/FormDeclare.bas`, guida `FORMDECL` |
| `JSON` namespace | **già c'è** | `shared/spec/registry/surface.csv:620-628` (9 procedure: Extract/KEYS/Load/Parse/ReadSection/ReadValue/Stringify/ToJson/ToObject), parser `frontend/src/parser/gmb_parser_stmt_json.c:10` | nulla |
| `SCREENSHOT` composto | **già c'è** | pagina: `src/gmb_graphics_screenshot.c:113` (`gmb_gfx_save_screen_png`); layer: `gmb_layers_screenshot` (blocco 1) | nulla |

---

## 6. Fasi (con accettazione)

> Stime in **giorni-uomo** focalizzati, AI-assistito. Riuso della suite incluso: **~80–120 gg** (v1: 85–130 senza riuso).
>
> **La numerazione è l'ordine di esecuzione.** `P0 … P9` si eseguono in sequenza: P0, poi P1, poi P2, e così via. Non ci sono inversioni da ricostruire: se un blocco viene prima, ha un numero più basso. L'hardware è **`PH`**, fuori numerazione e in fondo, perché è l'ultima cosa e può anche non esserci.
>
> Per chi ha appunti con la numerazione della revisione 2: `vecchio P0.5 → P1`, `vecchio P3 → P2`, `vecchio P1 → P3`, `vecchio P2 → P4`, `vecchio P4 → P5`, `vecchio P5 → PH`; `P6`–`P9` sono invariati.
>
> **Perché quest'ordine**: (a) i settori riusano una primitiva già verificata (la DDA dello spike) e producono la demo che somiglia al riferimento senza z-buffer né UV prospettici; (b) senza l'oracolo di P1 nessuna fase successiva è verificabile; (c) l'hardware non compra nulla a 320×150 e richiede la stessa astrazione di target, quindi resta fuori dalla sequenza.
>
> **MVP giocabile** (P0+P1+P2): **~16–24 gg**.

### P0 — Fondamenta, linkage e spike ABI — **FATTO** (misurato)

**Spike di linkage** (`tools/c/gmb_3d_link_spike.c` + `tools/sh/check_3d_link.sh`): 19 controlli, tutti PASS, con **`cc` e `tools/sh/zcc`**. Misure:

* gli **11 file di dominio** `shared/libs/graphics/src/gm_*.c` + i 5 sorgenti di `shared-src.txt` linkano **statici con la sola `-lm`**: nessuna dipendenza nascosta;
* i valori coincidono con gli oracoli di `gfx3d_core.bas` (perspective 2/3, look_at −5, box 8/12, raster 8×4 a (1,1) = 0.285714/0.214285/0.5, DDA 2,0,0,1.5) → la copia statica **è** la stessa implementazione;
* la dylib esporta **331 simboli `gm_*`** e `dlsym` restituisce un indirizzo diverso: **due istanze confermate**. Il test disegna sulla raster statica e verifica che quella della dylib **non veda nulla** → stato separato. **Confermata la decisione §3.1.3**: l'engine tiene lo stato nel runtime, `GFX3D` resta stateless;
* nessuna variabile statica mutabile nei domini: il renderer può essere puro.

Nota A/B: con i soli file usati, `zig cc` **elimina le sezioni morte** e mascherava un simbolo mancante (`gm_bitmap_to_image` → `gm_image_alloc`). Il check compila quindi **tutto** lo strato `gm_*.c`, così il gate A/B non passa per ottimizzazione.

**Estensioni in `gmbsuite/gmbgfx-3d`** (additive, nessuna funzione esistente toccata):

* `gm_gfx_mesh`: `gm_mesh_attrs { nrm, uv }` **separato** + `gm_mesh_attrs_none/free/valid`, `gm_mesh_normals` (lisce, pesate per area), `gm_mesh_box_uv` (24 vertici, normali piatte), `gm_mesh_plane_uv`, `gm_mesh_sphere_uv`, `gm_mesh_cylinder_uv`. **Perché separato e non campi in coda**: `gm_mesh` è costruita anche da `gm_mesh_surface` (dominio `gmbgfx-surface`, fuori perimetro) che inizializza solo 4 campi; allungare la struct avrebbe fatto liberare puntatori spazzatura a `gm_mesh_free`. Il blocco a parte è additivo al 100% e i generatori esistenti restano bit-identici;
* `gm_gfx_raster`: `gm_tex` (RGBA8, riga 0 in alto), `gm_tex_alloc/free/set/sample` (wrap repeat, nearest/bilineare), `gm_raster_triangle_tex` (**UV prospettici** via `1/w` per vertice, alpha-test `masked`, z-buffer), `gm_raster_to_argb` (**0x00RRGGBB**, il formato del framebuffer GMBasic).

**Verifica eseguita**: suite `make -C gmbgraphics test` → **220 check, 0 FAIL** (191 prima; il README della suite dichiarava 191 e sul disco le presenze testuali di `check(` erano 198 — ho allineato il README a 220, che è il numero stampato dal binario); dylib ricostruita (`build.sh`) e `gmb_lib.sh check graphics` ok; MiniTest `graphicsffi/gfx3d_core.bas` **PASS** e `gfx3d_more.bas` **PASS**; `check_file_size.sh --quiet` ok; `tools_verify.sh` ok (`readme:conteggi` allineato).

**Rinviato a P3/P4** (dichiarato, non dimenticato): mip-lite, alpha blending traslucido (qui solo alpha-test), luce a **32 livelli** in fixed point (qui RGB float + export ARGB), verifica del **winding** delle facce del box (struttura sì, orientamento visivo no).

**Restano da P0**: opzioni via settings (`engine.3d.*`, nessuna env) e il render headless `SCENE` → canvas/PNG, che presuppongono P1 (oracolo) e P3 (target e present).

### P1 — Oracolo headless — **FATTO** (2026-11-19)

Senza oracolo, P2–P4 non si possono verificare: si fa prima di scrivere un renderer.

* `RENDER` in **null mode** (precedente: l'host console del riferimento esegue il mondo e non disegna): lo stato avanza, il disegno non avviene.
* Cattura del fotogramma **dal target 3D** (o da `gmb_gfx_visible_pixels()` per il 2D) → PNG → confronto. **Non** `gmb_gfx_present_capture`: richiede video reale e main thread e in headless restituisce `-1` (nota tecnica §7).
* **Verificato prima di scrivere: la cattura dal target non esisteva** (`grep` di `gmb_3d*` = 0 file, nessuna API 3D nel runtime). Aggiunta qui, come chiesto: `include/gmb_3d.h` + `src/gmb_3d_frame.c` — `gmb_3d_target_alloc/clear/blit_argb/capture_argb/capture_png`, `gmb_3d_present_mode_*` (null mode), guardie `gmb_3d_render_begin/end` (`R3`/`R5`, senza attese) e `gmb_3d_alloc_count()` per la regola «nessuna allocazione per frame». Il modulo non include header SDL e non dipende da `gm_*`: il raster della suite si compila solo nell'oracolo.
* **Golden per RID** (`osx-arm64`, `linux-x64`, `linux-arm64`, `osx-x64`): `cc` e `zcc` possono divergere nei float; una golden non riproducibile fuori dal RID che l'ha generata si dichiara e resta riferimento visivo, non gate. Le 24 golden per RID (23 scene + `scissor`) esistono per tutti e quattro i RID; `osx-x64` è stata generata il 2026-12-17 dal job CI `golden-3d-osx-x64` su `macos-15-intel` (§P9). Si rigenerano con `bash tools/sh/check_3d_oracle.sh --bless --rid <RID>` (gamba cross Linux: zig + container) oppure, per `osx-x64`, con il `--bless` del job CI. Confronto fra i tre RID del 2026-12-03: 20 scene su 21 **bit-identiche**; `scissor` differisce di **3 byte su 3072** (bordo, dichiarato).
* **L'oracolo è T3 per la cattura**: `--check`/`--bless` girano fuori da un task (processo di test o tool C) e non leggono stato di proprietà. `--selftest` invece avvia **davvero** `gmb_gpm_start` per la sola parte `R3`/`R5`: due task veri sono l'unico modo di dimostrare che la chiusura da non-proprietario non blocca il renderer. Lo stesso codice di cattura resta usabile **dentro** un task, dove però il salvataggio su file **parca** (`R11`).
* Prima scena d'oro: triangolo texturizzato con `gm_raster_triangle_tex` (già pronto da P0) → pipeline completa di verifica senza aspettare il motore.
* **Accettazione**: 3 golden generate e confrontate; un fotogramma con 1 pixel alterato viene respinto; `RENDER` in null mode non alloca per frame.

**Risultato misurato** (`tools/sh/check_3d_oracle.sh`, build in cartella fuori dal repo): gate A/B sul file C con `cc` **e** `tools/sh/zcc`; `--selftest` → **37 check, 0 FAIL** (ricorsione rifiutata `R5`; **due task GPM veri**: il secondo riceve `E_BUSY` senza attesa e il suo `RENDER END` non tocca il claim del proprietario vivo, mentre con il proprietario **finito senza `END`** lo stesso `END` libera il claim orfano e il renderer torna apribile; null mode che non scrive e non alloca su 100 frame, cattura identica bit per bit al target, `alloc_count` invariato, errori espliciti sul blit di dimensioni diverse). Mutazione di prova: togliendo il recupero dell'orfano il selftest diventa **36 ok / 1 FAIL, exit 1**. I riferimenti a GPM sono **forti**: un link senza scheduler fallisce su `_gmb_c99gpm_active`/`_gmb_cur`/`_gmb_task_finished`, quindi la guardia non può tornare inerte in silenzio; `--bless` → 3 golden in `shared/minitests/3d/golden/` (`tri_tex`, `tri_mask`, `tri_depth`, **19200 px** ciascuna); `--check` → **diff=0** su tutte e tre; `--perturb 1` (un pixel alterato) → **3 DIFF, exit 1**. Le golden sono per RID: esistono `osx-arm64` (host), `linux-x64` e `linux-arm64` (generate dall'oracolo cross, 2026-12-03), quindi `--rid linux-*` verifica davvero il RID e non solo l'host; `osx-x64` è stata generata il 2026-12-17 dal job CI `golden-3d-osx-x64` su runner nativo `macos-15-intel` (§P9).

### P2 — Settori/portali, tempo, mappa demo (10–15 gg) — **FATTO** (2026-11-19)

**Prerequisito**: [`Nota-Tecnica-Thread-Present-3D.md`](Nota-Tecnica-Thread-Present-3D.md) — il primo renderer introduce il frame pubblicato, la guardia di ricorsione e il resize differito (`R3`–`R5`, `R7`).

**Decisioni ereditate, già chiuse** (non sono più scelte da prendere dentro P2): schema JSON unico con `kind` (§3.1.8, specifica §12.1); invarianti fatali nel load e `WORLD CHECK` solo come tool (§3.1.9, specifica §12.2); `SEES` 1/0/−1 (§3.1.10, specifica §12.3); cap del present unico con `auto` e triple buffer solo dietro misura (nota §8, §13); identità **del task** invece del thread, quindi `R3` = proprietà e rifiuto, non lock (nota §3, §13). **Tutte con l'obbligazione GPM esplicita** (§3.1.11, nota §14, riga `C-GPM`): il `LOAD` parca, il ciclo parka, T0 legge solo atomi, nessun worker attende.

* `gm_gfx_sector` / `gmb_3d_sector`: ray per colonna, portali ricorsivi (≤64), pareti per colonna, pavimenti/soffitti per pixel, depth float, shear pitch, sky, `FAR`, `SLOPE`, `GHOST`; riuso di `gm_raycast_dda` per i test di punto/cella dove serve.
* `gmb_3d_collide`: player, `MOVE` (sliding/gradini/portali), `LIFT`, `SHOOT`, `USE`, `SEES`, `HIT`.
* Tempo: `TICK`, `SECMOVE`, `ANIM`, `SCROLL`, `LIGHTFX`, `LAMP`.
* Invarianti di authoring (`W-INV-*`) come validatore: è il momento in cui servono, prima che le mappe si moltiplichino.
* **Accettazione**: mappa demo (3 stanze + porta + ascensore + finestra traslucida) a ≤4 ms/frame a 640×300; 20 MiniTest; 6 golden; 10 casi di collisione headless.

**Stato al 2026-11-19 (chiusa).**

| Pezzo | Dove | Cosa fa |
|---|---|---|
| renderer | `shared/libs/graphics/{include,src}/gm_gfx_sector.*` (101 + 372 righe) | un raggio 2D per colonna, portali ricorsivi (≤64), piani per pixel ancorati alle x,y del mondo, pareti 1 unità = 1 texel, shear del pitch, cielo per angolo, fog lineare; luce di settore × lampade (fino a 8, falloff lineare), scroll di piani e pareti, parete traslucida (flag 16) = ricorsione nel settore dietro + media per canale; scrive `unsigned int*` `0x00RRGGBB` + `float*` depth del target P1 |
| load | `src/gmb_3d_io.c` (362) | schema `gmb-3d` v1 `kind:"sectors"`, invarianti fatali e nominate (`W-INV-FLOOR`, `W-INV-HEIGHT`, `W-INV-CCW`), `R11`: file su thread esterno + task parcheggiato (`gmb_3d_load_park_count`), load atomico |
| binding | `src/gmb_3d_sector.c` (42) + `include/gmb_3d.h` | `gmb_3d_world_load/free/render`, `gmb_3d_camera_t`; in null mode non disegna |
| movimento | `src/gmb_3d_move.c` (332) + `include/gmb_3d.h` | `gmb_3d_player_t` (`W-PLAYER`), `MOVE` relativo alla vista: scivolamento, gradini ≤ `step`, portali alti `height` e larghi `2×raggio`, `HIT` a bit (1/2/4), sotto-passi ≤ raggio/2; `place`/`view` con `W-EYE-CLAMP`; le pareti con flag **2** fermano il movimento (`W-FLAGS`) |
| tempo | `src/gmb_3d_time.c` (270) + `include/gmb_3d.h` | `TICK` a passo fisso **1/60** con accumulatore e catch-up ≤ 10 s, `TIME`/`TICKS`; `SECMOVE`/`SECMOVE_CEIL` (mover di pavimento, o rigido col soffitto) con `HEIGHT` che ferma e `MOVING` `−1` in moto; `ANIM` (picture del settore), `SCROLL` (0 piani / 1 pareti), `LIGHTFX` 1 flicker (xorshift32 a seed fisso per settore) / 2 pulse / 3 strobe, `LIGHTNOW`, `LAMP` a runtime; `rt` per settore allocato dal loader e liberato con il mondo |
| mappa demo | `shared/minitests/3d/worlds/demo.gmbscene` | 5 settori (3 stanze **A/B/C**, porta **D**, ascensore **E**), 30 pareti, 8 texture, 1 lampada; porta `1↔0` e `1↔2`, ascensore `3↔2`, finestra traslucida `A↔C` (flag **18** = 2+16, apertura `24…48`); camera `(20,30,46)` angolo `0.6`, fov 90° |
| oracolo | `tools/gmb_3d_oracle{,_world}.c` (534 + 667), `tools/sh/check_3d_oracle.sh` | 7 scene (3 P1 + `sector_room`/`sector_door`/`sector_pitch` + `demo`), 7 golden per RID, selftest **95** check: `E_BUSY` a due task (P1), `R11` dentro e fuori da un task, **10 casi `W-MOVE`** (muro frontale/obliquo/angolo, gradini 24/40, portale basso/stretto/alto, `W-EYE-CLAMP`) più la vista del giocatore dopo il `MOVE`, e **16 `T-*`** (60 passi al secondo, tempo 1.000 s, catch-up ≤ 601, porta a metà in 0.5 s con `MOVING` `−1`→`0`, `HEIGHT` che ferma, ascensore che sale con il soffitto, ANIM a 4 fps, SCROLL piani/pareti, strobe, flicker ripetibile, lampada che schiarisce, demo caricata e fotogramma coperto); `--bench` misura la demo |

**Risultato misurato** (`bash tools/sh/check_3d_oracle.sh`): gate A/B sul file C con `cc` **e** `tools/sh/zcc`; `P1-SELFTEST ok=95 fail=0`; 7 golden `diff=0` (`tri_tex`, `tri_mask`, `tri_depth`, `sector_room`, `sector_door`, `sector_pitch`, `demo`, 19200 px ciascuna per `osx-arm64`); `--bench` sulla mappa demo a **640×300**, 120 frame con 5 di warm-up (tick + render, dinamica vera): **min 0.63 ms, mediana 0.66 ms** contro il limite di accettazione **4 ms**; `gmb_runtime_min` ricompila con `gmb_3d_time.c`. I file toccati restano sotto le 1200 righe (max 667).

Difetti trovati e corretti dall'oracolo: il pavimento non veniva disegnato quando l'occhio è sopra di esso (profondità negativa nel piano), visibile come fondo nero in `sector_door`/`sector_pitch`; la fascia solida sopra il portale mancava (condizione su `y` invertita, il raggio si allargava al soffitto dietro) e il pavimento non veniva disegnato una volta sola; la collisione applica lo spostamento prima della spinta e la spinta riporta il centro dal lato in cui si trova già (il sotto-passo senza spostamento lasciava il corpo fermo, la spinta orientata all'esterno lo espelleva). **P2 chiuso**: settori, portali, collisione, tempo e mappa demo sono verificati dallo stesso gate che resterà la rete di P3.

**Aggancio al linguaggio (2026-11-19).** I comandi del tempo sono raggiungibili dal BASIC su **tutte e quattro le gambe**, con TokenKind canonici e senza un solo dispatch per lessema. `WORLD` **non è** un namespace implicito: senza `IMPORT WORLD` il comando è un errore dichiarato su ogni gamba.

```basic
IMPORT WORLD                        ' obbligatoria: WORLD non è fra i namespace sempre disponibili
WORLD LOAD "worlds/demo.gmbscene"   ' un mondo corrente per processo (come DBF/ISAM: il BASIC non maneggia handle)
WORLD TICK 0.5                      ' orologio a passo fisso 1/60, accumulatore, catch-up ≤ 10 s
WORLD SECMOVE 1, 56, 28             ' pavimento a 28 a 56 u/s; con il quarto argomento anche il soffitto
PRINT WORLD.FLOORZ(1), WORLD.MOVING(1)
WORLD HEIGHT 1                      ' ferma il mover (le letture FLOORZ/CEILZ NON lo fermano)
WORLD ANIM 0, 6, 2, 4               ' picture del settore a 4 fps
WORLD SCROLL 0, 0, 8, 0             ' 0 = piani, 1 = pareti
WORLD LIGHTFX 0, 3, 0.5, 1          ' 1 flicker / 2 pulse / 3 strobe, 0 spegne; si legge in WORLD.LIGHTNOW
WORLD LAMP 40, 40, 50, 90, 0.6
WORLD CLOSE
```

| Pezzo | Dove |
|---|---|
| TokenKind | `common/Ast/TokenKind.cs` + `frontend/include/gmb_tokenkind.h` in coda (`SecMove`, `Moving`, `Anim`, `Lamp`, `LightFx`, `LightNow`, `FloorZ`, `CeilZ`; `World`/`Scroll`/`Height`/`Time` esistevano già), `GMB_TOK_COUNT` 2677 → 2685 |
| lessico | `gmb_lexer.c`: keyword `SECMOVE/MOVING/ANIM/LAMP/LIGHTFX/LIGHTNOW/FLOORZ/CEILZ` |
| comandi (statement) | `gmb_parser_stmt_domain.c` (`GMB_TOK_World` in `g_domain_ns`) + `native/gmb_c99native/src/gmb_c99_emit_3d.c` (`emit_world_domain`) |
| letture (funzioni) | stesso emitter (`emit_bf_world`, tabella builtin); `WORLD.MOVING/LIGHTNOW/TIME/FLOORZ/CEILZ` si risolvono con le tabelle **generate** `gmb_ns_lookup.h`/`gmb_fn_lookup.h` (nessuna tabella dichiarata) e richiedono `IMPORT WORLD` |
| ponte C# — superficie | `common/StdLib/StdLib.World.cs` (`RegisterCommand(TokenKind.World, …)` + 5 `RegisterFunction`), `common/Ast/World3D.cs` (`WorldCommandStmt`), `common/Parser/Parser.Stmt.World.cs`, case in `Linker.Binding/Resolver/Rewrites` |
| ponte C# — P/Invoke | `common/CommonLib/Numerics/World3DNative.cs` → le STESSE `gmb_world_*` di `gmb_3d_cmd.c`, via `libgmb_3d` (target CMake `gmb_3d`, che compila `gmb_3d_cmd.c` + il raster della suite) |
| ponte C# — backend | `Compiler/Compiler.World.cs` (10 `SysCall` `WORLD_*` + `WORLD_SECMOVE_CEIL` separata), `IlProgramCompiler.World.cs`/`IlRuntime.World.cs`, `PCodeProcessor.Syscalls.cs`/`PCodeProcessor.Builtins.World.cs` |
| ponte C — VM/C | `gmb_vm_core.c` (10 handler syscall), `gmb_builtin.c` (5 builtin 3903–3907), `gmb_syscall_codes.h` rigenerato (`GMB_SC_WORLD_*`) |
| facciata C | `native/gmb_runtime_c/src/gmb_3d_cmd.c` (`gmb_world_*`): solo chiamate alle `gmb_3d_*`, nessuna logica duplicata (§0bis) |
| MiniTest | `shared/minitests/3d/*.bas`, **20 file**, tutti con `IMPORT WORLD` e oracolo `' EXPECT:`, **verdi su tutte e quattro le gambe** (nessun marcatore) |
| Guida utente | vault, `Guide/utente/WORLD-Guida-Utente.md` — i 9 comandi e le 5 letture: sintassi, parametri, semantica, gate `IMPORT WORLD`, disponibilità per backend, errori e diagnosi |
| Manuale (libro) | `docs/manual/capitoli/IV.21b–e` — il volume di studio come capitoli della serie: il mondo a settori e il tempo simulato, mover e superfici, luce e programma completo, diagnosi con 20 esercizi e glossario; **non versionato** (`docs/manual/` è in `.gitignore`) |
| Sample completo | `shared/samples/3d/world_demo.bas` (+ `worlds/demo.gmbscene`) — usa **tutti** i comandi e **tutte** le letture su un mondo reale; output atteso di 13 righe, identico sulle quattro gambe |

`WORLD.FLOORZ`/`CEILZ` sono letture pure (`gmb_3d_sector_z`), separate da `HEIGHT` che invece ferma il mover: un HUD che mostra la quota di un ascensore non lo blocca. I comandi non hanno valore di ritorno leggibile dal BASIC (§1): gli errori si verificano **dallo stato** (un `SECMOVE` con soffitto sotto il pavimento non avvia nessun mover), e questo è quello che fanno i MiniTest.

**Ponte chiuso: quattro gambe.** Lo stato 3D resta **solo** nel runtime C; le gambe gestite non ne tengono una copia e inoltrano alla stessa facciata `gmb_world_*` tramite `libgmb_3d` (P/Invoke per IL e PCode, chiamata diretta per la VM/C, che linka la stessa `gmb_3d_cmd.c`). Duplicare caricatore o mover avrebbe significato due mondi divergenti (§0bis).

Conseguenze verificate il 2026-11-19: i 20 MiniTest girano su **c99n, IL, PCode e vmc** (20/20 per gamba, `tools/sh/parity4`); il marcatore `' TAG: native-only` è **ritirato** da test e runner (`parity4`, `MiniTestsParityTests`, che non ha più il filtro); le due tabelle dichiarate — `Moving/LightNow/FloorZ/CeilZ` in `frontend/include/gmb_members.h` e `gmb_p_native_ns_lookup` in `gmb_parser_expressions.c` — sono **rimosse**: le letture qualificate si risolvono con `gmb_ns_lookup.h` generato (`WORLD.TIME` → `GMB_TOK_WorldTime`, un TokenKind dedicato perché `TIME` era già la keyword omonima).

Due dettagli che il ponte ha reso necessari, e che vanno ricordati se si tocca il dominio:

* **`IMPORT WORLD` è obbligatoria — per i comandi E per le letture.** `WORLD` non sta fra i namespace disponibili senza import (solo `SYSTEM`/`CONSOLE`/`CONSTANTS`/`TRAIN`/`GMB` lo sono): la voce in `frontend/include/gmb_ns.h` serve soltanto a far riconoscere `IMPORT WORLD` come namespace **builtin**, cioè a non cercarlo su disco come modulo. Il gate è esplicito in **tutte e quattro le gambe**, sui due punti di risoluzione:
  * **comandi** (`WORLD LOAD/CLOSE/TICK/SECMOVE/HEIGHT/ANIM/SCROLL/LIGHTFX/LAMP`): `ParseStatement` lato C# (`_program.Namespaces`, nessun codice dedicato a WORLD) e il dispatch dei domini in `gmb_parser_statements.c`;
  * **letture qualificate** (`WORLD.TIME()`, `WORLD.FLOORZ()`, `WORLD.CEILZ()`, `WORLD.MOVING()`, `WORLD.LIGHTNOW()`): il caso `QualifiedNameExpr` in `Parser.Expressions.cs` e il punto di risoluzione delle call qualificate in `gmb_parser_expressions.c`. Senza, bastava nominare il namespace per leggere il mondo e `WORLD` sarebbe rimasto implicito di fatto (le altre gambe risolvono i namespace non importati dal registro canonico, es. `TRADING.PORTFOLIO.*`: il gate stringe **solo** su WORLD).

  Lato C il gate è **una funzione sola**, `gmb_p_require_import` in `gmb_parser_ns_guard.c`, chiamata dai due punti di risoluzione: unica sede del messaggio e unica definizione di "caricato" (la stessa del gate dei nomi nudi, `ns_is_loaded`: default del linguaggio + `p->imports` dal pre-scan), così non esistono due tabelle di import da tenere allineate.

  Messaggio unico sulle due fronti: `namespace non importato: WORLD (aggiungi IMPORT WORLD).` Verifica del caso negativo: un programma con le sole cinque letture e senza `IMPORT` esce `rc=2` su c99n, IL, PCode e vmc. I 20 MiniTest lo dichiarano in testa.
* `WORLD.TIME()` ha un **TokenKind dedicato** (`WorldTime`): la keyword `TIME` esiste già e significa secondi dal giorno. Senza la voce in `gmb_ns.h` la qualifica non veniva scomposta e la gamba nativa ripiegava proprio su quella keyword — divergenza misurata e corretta.
* `WORLD_SECMOVE_CEIL` è una syscall **separata** (471) perché l'esecutore non riceve l'arità; in VM/C il vecchio range console `470..475` la ombreggiava (la tabella si scandisce in ordine) e il `SECMOVE` a 4 argomenti non muoveva nulla — le voci `470/471` sono state ritirate dal delegate console.

### P3 — Rasterizzatore mesh, target e present (6–9 gg) — **FATTO**

**Prerequisito**: [`Nota-Tecnica-Thread-Present-3D.md`](Nota-Tecnica-Thread-Present-3D.md) — invarianti `R2`–`R5`, `R8`, ciclo del frame, `RENDER` negli handler. Qui il frame si consuma su **T0** (`frame_acquire`), il cap del present diventa configurabile — **deciso**: una sola opzione `engine.present.max_fps`, default `auto` (60 col 3D, 30 col solo 2D; nota §8) — e il formato del buffer pubblicato è **deciso**: `0x00RRGGBB` come le pagine 2D (specifica §11).

* Decisione **chiusa** (specifica §11; confronto di costo fra le due opzioni in §11.6): target **ARGB `0x00RRGGBB`** + depth, alpha nelle texture. Il ciclo caldo è quindi: test depth → campiona texel → salta alpha 0 → moltiplica l'RGB per il livello di luce (fixed point) → scrivi la word. Nessun lookup di palette, nessuna tabella da costruire.
* Clip near/far + frustum, back-face, z-buffer, **UV prospettici**, texture nearest/bilinear, scissor al `VIEW`, batching per materiale.
* `gmb_3d_frame.c`: target = pagina visibile o canvas; colore `0x00RRGGBB`; la palette entra solo per i colori *nominati* (`palette_rgb`), mai nel ciclo caldo.
* **Accettazione**: sample `shared/samples/3d/MeshBasics.bas` (cubo texturizzato, piano, 100 oggetti) 60 fps a 320×150; 8 golden scene (0 pixel di differenza in software); `SCENE.DRAWN` coerente con i tris rasterizzati; misura del tearing eseguita e riportata (`tools/sh/check_3d_present.sh` + `shared/minitests/3d/present_tear.bas`: PASS headless, **SKIP** dichiarato per il solo tearing **fisico** su display) — il triple buffer si implementa **solo** se supera la soglia della nota §8.3. **Misurato il 2026-12-01**: `shared/samples/3d/MeshBasics.bas` a 320×150 → **0,615 ms/frame** mediani (min 0,608; ~1627 fps), banco `tools/sh/bench_3d_sample.sh`.

**Stato al 2026-11-25 — il rasterizzatore c'è e la superficie `SCENE` è agganciata alle quattro gambe.** Il kernel di P3 è scritto e misurato e i verbi che il kernel sa eseguire (16 comandi + 7 letture) passano dal linguaggio su C99Native, IL, PCode e VM/C; `shared/samples/3d/MeshBasics.bas` usa quella sintassi, senza una sola `DECLARE`. Restano fuori i comandi di §4.2 che presuppongono uno stato che il kernel non ha ancora: `THING`, lampade, `FOG` e `SKY` sono arrivati con P4; zone e player restano a P5.

* **Fatto — kernel**: `gmb_3d_mesh_draw` in `src/gmb_3d_frame.c` (con `gmb_3d_mesh_t`, `gmb_3d_material_t`, `gmb_3d_draw_stats_t` in `include/gmb_3d.h`): clip dei triangoli contro i 6 piani `|x|,|y|,|z| ≤ w` in **clip space** (fan `n ≤ 6`, i vertici nuovi interpolati su `w`), divisione prospettica, back-face sul segno dell'area in screen space, **z-buffer** alla distanza di vista (0 = niente, vince la più piccola — la stessa convenzione di `gm_sector_render`, quindi un pass di mesh dopo i settori testa i loro valori senza conversioni), **UV prospettici** (`u/w`, `v/w`, `1/w` interpolati), nearest e bilinear via `gm_tex_sample`, `masked`, `two_sided`, luce a 32 livelli, alpha della texture, null mode con contatori. Contatori: `tris_in/drawn/culled/clipped/pixels`.
* **Perché il clip in clip space e non `gm_frustum_*`**: `gm_gfx_geom.c` **non è** fra i sorgenti del runtime, quindi `gm_mat4_perspective`/`gm_frustum_from_matrix` non sono linkabili da `gmb_3d_frame.c` senza toccare il CMake (che richiede permesso). Il clip contro i 6 piani in clip space fa lo stesso lavoro con zero dipendenze nuove, e il test è banale: `|x| ≤ w`, `|y| ≤ w`, `|z| ≤ w`.
* **Due difetti reali trovati dai check, non a occhio**: il **winding** era invertito (una faccia frontale, CCW vista da fuori, con la y ribaltata dello schermo dà area **positiva**, non negativa) e il **confronto di depth** era al contrario (si scrive la distanza, quindi vince la più piccola). Entrambi fissati nel kernel e documentati in `gmb_3d.h`, entrambi sarebbero passati inosservati a una demo guardata a vista.
* **Accettazione numerica — verde**: `bash tools/sh/check_3d_oracle.sh` → gate C `cc`+`zcc` sui 5 file 3D, `P1-SELFTEST ok=121 fail=0` (26 check nuovi: winding, two-sided, z-buffer nei **due** ordini di disegno, frustum con la geometria dietro la camera, clip near, UV distinti ai quattro angoli su texture 2×2, errori espliciti `GMB_3D_E_ARG` per matrice mancante / texture senza UV / indice fuori range, null mode che non scrive) e `P1-ORACLE ok=12 diff=0`: 5 scene nuove (`mesh_cube`, `mesh_plane`, `mesh_clip`, `mesh_depth`, `mesh_cull`) con golden per RID più le 7 di P1/P2 ancora a 0 pixel di differenza. Le matrici delle scene si costruiscono **dentro l'oracolo** (perspective + look-at indipendenti), non con il codice del kernel: il test non si autoconferma.
* **Prestazioni misurate**: `--bench` 640×300, 120 frame → **med 0,65 ms** (limite della nota 4,00 ms), minimo 0,64. È il kernel, non il sample.
* **Superficie `SCENE` agganciata (2026-11-24) ed estesa (2026-11-25)** — sintassi di §4.2, stato solo nel runtime C, quattro gambe:

| Pezzo | Dove |
|---|---|
| TokenKind | `common/Ast/TokenKind.cs` + `gmb_tokenkind.h` rigenerato (`Scene`, 16 verbi `Scene*`, 7 letture `SceneVerts…ScenePixel`), `GMB_TOK_COUNT` 2692 → 2711 il 2026-11-24, → **2716** con `e53cbfcc`, → **2722** con P4 |
| lessico | `gmb_lexer.c` / `Lexer.Keywords.cs`: **solo** `SCENE` è keyword; i verbi no (vedi sotto), quindi nessun nome comune diventa riservato |
| comandi (statement) | `gmb_parser_stmt_domain.c` (`GMB_TOK_Scene` in `g_domain_ns` + normalizzazione verbo→TokenKind) + `native/gmb_c99native/src/gmb_c99_emit_3d.c` (`emit_scene_domain`) |
| letture (funzioni) | stesso emitter (`emit_bf_scene`) e tabelle **generate** `gmb_ns_lookup.h`/`gmb_fn_lookup.h`; richiedono `IMPORT SCENE` |
| ponte C# — superficie | `common/StdLib/StdLib.Scene.cs` (`RegisterCommand(TokenKind.Scene, …)` + 7 letture), `common/Ast/Scene3D.cs` (`SceneCommandStmt`), `common/Parser/Parser.Stmt.Scene.cs`, case in `Linker.Binding/Resolver/Rewrites` |
| ponte C# — P/Invoke | `common/CommonLib/Numerics/Scene3DNative.cs` → le STESSE `gmb_scene_*` di `gmb_3d_cmd.c`, via `libgmb_3d` |
| ponte C# — backend | `Compiler/Compiler.Scene.cs` (16 `SysCall` `SCENE_*`), `IlProgramCompiler.Scene.cs`/`IlRuntime.Scene.cs`, `PCodeProcessor.Syscalls.cs`/`PCodeProcessor.Builtins.Scene.cs` |
| ponte C — VM/C | `gmb_vm_core.c` (16 handler), `gmb_builtin.c` (7 builtin), `gmb_syscall_codes.h` (`GMB_SC_SCENE_*`) |
| facciata C | `native/gmb_runtime_c/src/gmb_3d_cmd.c` (`gmb_scene_*`): accumulo + `gmb_3d_mesh_draw`, nessuna logica duplicata (§0bis) |
| MiniTest | `shared/minitests/3d/scene_mesh.bas` — geometria, contatori (`DRAWN`/`CULLED`), determinismo dell'hash, `PIXEL` fuori target: **stessi valori su c99n, IL, PCode e vmc** |
| Guida utente | `Guide/utente/SCENE-Guida-Utente.md` — sintassi, parametri, semantica, gate `IMPORT SCENE`, errori e diagnosi |
| Sample | `shared/samples/3d/MeshBasics.bas` — piano, cubo texturizzato, 100 oggetti, PNG e anteprima ASCII, **senza `DECLARE`** |

* **Accettazione misurata (2026-11-24)**: `shared/samples/3d/MeshBasics.bas` su **tutte e quattro le gambe** (`tools/sh/gmb_c99native_run.sh ../shared/samples/3d/MeshBasics.bas`, `test_ilrun --engine=il|pcode|vmc`) produce lo **stesso** output: 2428 vertici, 1214 triangoli dichiarati, **601 disegnati**, 620 scartati, 23 683 pixel dal depth test, hash FNV-1a **957 827 934** identico fra due render consecutivi, PNG in `shared/samples/3d/MeshBasics.png`. Il diff riga per riga delle sei misure è vuoto su IL, PCode e VM/C rispetto alla gamba nativa.
* **Estensione del 2026-11-25 (`e53cbfcc`) — primo blocco di P4**: `SCENE LIGHT dx, dy, dz, livello` è luce **direzionale per faccia** (normale della faccia × direzione, ambiente 40, stessa quantizzazione intera su tutte le gambe); `SCENE SMOOTH|ALPHA|TWOSIDED on|off` espone i flag già presenti in `gmb_3d_material_t` (bilineare, alpha-test, niente back-face) e sopravvive a `RESET`; `SCENE TEXTURE "file.png"` carica un PNG con `png_decode`, l'unico decoder del runtime (limite 4096 px per lato, alpha 0 = trasparente, una texture sbagliata lascia la precedente); `SCENE PRESENT` porta il target nella pagina 2D corrente (la finestra la mostra il pump SDL sul main thread) e la guardia `gmb_scene_present_check` separa la copia dal gate GPM (`E_NO_TASK` fuori dal task). Con questi arrivano 4 MiniTest (`scene_light`, `scene_material_flags`, `scene_texture_file`, `scene_present`) e 3 sample (`LightFaces`, `MaterialFlags`, `TextureFile`); la guida cresce di 142 righe. Il dominio `SCENE` contava allora **16 verbi e 7 letture** (`GMB_TOK_COUNT` 2716) e `shared/minitests/3d` **25 MiniTest** (20 `WORLD` + 5 `SCENE`); il blocco successivo di P4 (2026-11-25) porta il dominio a **22 verbi e 7 letture** (`GMB_TOK_COUNT` 2722) e i MiniTest a **31**.
* **Verbi e letture agganciati**: `SCENE RESET | VIEW | TEXTURE | OBJECT | VERTEX | QUAD | BOX | OBJPOS | CAMERA | LIGHT | SMOOTH | ALPHA | TWOSIDED | RENDER | PRESENT | SAVE`; letture `SCENE.VERTS/TRIS/DRAWN/CULLED/PIXELS/HASH/PIXEL(x, y)`. Dal 2026-12-01 (SCENE v2, sotto) si aggiungono `CLEAR`, `FACE`, `OBJSHOW`, `OBJLIGHT` e la forma a cinque argomenti `OBJPOS o, x, y, z, yaw`; il secondo blocco (sotto) aggiunge `VERTEX`/`BOX` a id esplicito, `OBJECT o [, flags]`, `TEXTURE n, <sorgente>`, i sei verbi per-thing e le letture `SCENE.OBJ*`. `SAVE` e `PRESENT` sono aggiunte rispetto a §4.2 (cattura PNG e passaggio nella pagina 2D per l'accettazione); `TEXTURE` ha due forme a un argomento — `TEXTURE celle` (scacchi procedurale) e `TEXTURE "file.png"` — e dal 2026-12-01 anche la forma con lo **slot** (`TEXTURE n, <sorgente>`, banco di otto); `OBJECT r, g, b` resta la tinta dell'oggetto, `OBJECT o [, flags]` rende corrente l'oggetto e i `VERTEX`/`BOX` a id esplicito scrivono in `o` senza cambiare il corrente.
* **Nessun verbo nuovo riservato.** `VIEW`, `TEXTURE`, `QUAD`, `BOX` e `SAVE` erano già parole del linguaggio; `RESET`, `OBJECT`, `VERTEX`, `OBJPOS`, `CAMERA` e `RENDER` sono nomi che i programmi usano come variabili. I due parser traducono il lessema del verbo **una volta sola** nei `TokenKind` `Scene*` (stesso schema di `CLOCK FPS`): AST, linker, compiler ed emitter dispatchano solo per TokenKind (§12), e nessun programma esistente perde un nome. Lato C la normalizzazione è `gmb_p_scene_verb_tk` in `gmb_parser_stmt_domain.c`, lato C# `SceneVerbKind` in `Parser.Stmt.Scene.cs`.
* **SCENE v2 — indirizzamento per oggetto (2026-12-01).** Primo blocco della «superficie v2» di §4.2, scelto perché è quello che non chiede stato nuovo al kernel: `SCENE CLEAR` (azzera geometria, oggetti, raggi, piste `KEY` e skin; **non** camera, target, texture, luce, fog/FAR, sky, colormap, flag, zone, audio), `SCENE FACE o, a, b, c` (un triangolo sull'oggetto `o`, indici relativi a `o`), `SCENE OBJPOS o, x, y, z, yaw` (stesso verbo a **cinque** argomenti: la forma si sceglie per arità, la quattro resta l'oggetto corrente), `SCENE OBJSHOW o, on|off` (`off` salta l'oggetto nei **due** cicli di `RENDER` — opachi e traslucidi — mentre AABB, quote, raggi e collisione restano sulla geometria dichiarata, come `LOD`/`INSTANCE`) e `SCENE OBJLIGHT o, livello` (la luce base di `OBJECT`). `o` è **`1..nobj`** in ordine di dichiarazione, lo stesso di `KEY`/`LOD`/`INSTANCE`/`WEIGHT`/`POSEBONE` e degli id di `SCENE.PICK`. Motore: campo `hidden` in `gmb_scene_obj_t` e cinque `gmb_scene_*` in `gmb_3d_cmd.c` (unica fonte, §0bis); quattro `TokenKind` in coda (`SceneClear`, `SceneFace`, `SceneObjShow`, `SceneObjLight`, `GMB_TOK_COUNT` 2804) e syscall in coda `SCENE_CLEAR..SCENE_OBJLIGHT = 556..560`. Un `o` inesistente è un **errore BASIC** catturabile su tutte le gambe (finestra `RaiseBasicError` di PCode e `scene_call` di VM/C estese ai cinque codici). Prove: MiniTest `shared/minitests/3d/scene_obj_addr.bas` (13 misure, `il == pcode == vmc == c99n`, `cc` **e** `tools/sh/zcc`) e sample `shared/samples/3d/SceneObjects.bas` (9 righe, quattro gambe).
* **`IMPORT SCENE` è obbligatoria**, come per WORLD: la voce in `gmb_ns.h` fa riconoscere l'import come namespace **builtin** (niente ricerca su disco), il gate chiude comandi e letture. Caso negativo verificato: senza IMPORT il programma esce `rc=2` su tutte e quattro le gambe (C: `namespace non importato: SCENE (aggiungi IMPORT SCENE).`; C#/IL/PCode/VM-C: il `Token 'SCENE' inatteso` — la stessa asimmetria che WORLD ha già).
* **SCENE v2 — superficie residua (2026-12-01).** Secondo blocco della «superficie v2», consegnato con la stessa pipeline a quattro gambe: forme a **id oggetto esplicito** (`VERTEX o, x, y, z, u, v` a 6 argomenti e `VERTEX o, …, nx, ny, nz` a 9; `BOX o, …` a 7 — nessuna cambia l'oggetto corrente), `OBJECT o` (rendelo corrente) e `OBJECT o, flags` (corrente + flag di materiale), `TEXTURE n, <sorgente>` con banco di **otto slot** (caricare uno slot lo rende corrente; numero = scacchiera, stringa = PNG; atomico), e i **verbi per-thing** `THING POS|MOVE|TEX|OFF|LIGHT|TRANS` (`POS` assoluta, `MOVE` relativa, `TEX` 0 = corrente o slot 1..8, `OFF` scostamento UV, `LIGHT` 0..255, `TRANS` fusione 50%). Le **letture** `SCENE.OBJON/OBJX/OBJY/OBJZ/OBJYAW` sono dichiarate in `shared/include/scene.inc` (tabella FFI rigenerata) e leggono lo stato del runtime: `1/0/−1` per `OBJON`, `−1000000` (C-SENTINEL) per le quote di un oggetto inesistente. Motore: `gmb_3d_scene_obj.c` (unica fonte, §0bis) più il banco texture e il ciclo thing per‑slot in `gmb_3d_cmd.c`; sei `TokenKind` in coda (`SceneThingPos..SceneThingMove`, `GMB_TOK_COUNT` 2804 → 2810, C# `TokenKind` 2638 → **2644**) e syscall in coda `SCENE_TEXTURE_SLOT..SCENE_THING_MOVE = 561..573`; il verbo su **due parole** si normalizza nei due parser solo se la seconda parola non è seguita da una virgola (`SCENE THING pos, …` resta il thing `pos`). Finestre d'errore estese: `RaiseBasicError` di PCode e `scene_call` di VM/C coprono i codici nuovi, così un rifiuto resta catturabile da `TRY`/`ON ERROR` su tutte le gambe. Prove: MiniTest `shared/minitests/3d/scene_thing_opts.bas` (17 misure) e `scene_obj_reads.bas` (25 misure), sample `shared/samples/3d/SceneThings.bas` (16 righe), tutti `il == pcode == vmc == c99n` con `--gfx`; A/B `cc` + `tools/sh/zcc` verde.
* **Sample applicativo — `shared/samples/3d/Arkanoid3D.bas`** (con `Arkanoid3D.png` e `Arkanoid3D-win.png`): un Arkanoid 3D completo sul motore `SCENE` — 45 mattoni (9×5, corpo + pannello frontale), racchetta, palla, neon e HUD 2D sopra il 3D; l'autopilota (`LIVE = 0`) rende la partita deterministica (1161 frame, hash finale stabile), la luce per pixel segue palla e racchetta nel mondo via `OBJPOS` e i mattoni colpiti si spengono con `OBJSHOW`.
* **Non fatto, dichiarato**: i restanti comandi di §4.2 che presuppongono stato che il kernel non ha (`WORLD`, `SOFTWARE`/`HARDWARE`) e la forma `OBJECT o, flags, luce` (indistinguibile dalla tinta a tre argomenti: la luce resta `OBJLIGHT`). Del vecchio elenco resta aperto solo il **batching per materiale**. **Chiusi il 2026-12-01**: i **60 fps a 320×150** del ciclo completo — `MeshBasics.bas` → 0,615 ms/frame mediano (min 0,608; ~1627 fps; scena 2428 vertici / 1214 triangoli / 601 disegnati), banco `tools/sh/bench_3d_sample.sh`, 600 frame × 5 campioni in differenza sul sample vero — e il **tearing** logico, ora coperto da `tools/sh/check_3d_present.sh`: copia intera e uniforme, sostituzione completa del frame, idempotenza; resta SKIP il solo tearing **fisico** (retrace/vsync), che richiede un display.
* **Overlay `DEBUG` — consegnato il 2026-12-01.** `SCENE DEBUG 0..3` è cumulativo e diagnostico: `1` disegna il wireframe dei triangoli che il rasterizzatore ha **disegnato** (dopo clip, far, cull e far-plane), `2` aggiunge il tronco di vista (near 0.1, far di visualizzazione 20) come **diagramma da una camera esterna** nel quadrato in basso a destra — proiettato con la camera di scena il tronco degenera sempre nel bordo del frame, e un rettangolo che coincide con la cornice non informa; la verifica visiva del primo tentativo l'ha mostrato, `3` aggiunge un segmento per vertice lungo la normale sulle mesh che le dichiarano. Colori fissi (verde/ciano/magenta), nessun testo nel frame, nessun parametro di stile: è uno strumento, non una modalità di resa. L'overlay **non scrive la profondità** (i triangoli successivi restano visibili) e **non tocca i contatori** (`VERTS/TRIS/DRAWN/PIXELS` invariati, quindi le misure restano affidabili); `SCENE DEBUG 0` riporta al frame **identico** e il MiniTest lo prova con l'hash di andata e ritorno. Dove sta: stato e disegno in `gmb_3d_frame.c` (stesso modulo del rasterizzatore, così il wireframe vede esattamente ciò che è stato accettato: un pass separato mostrerebbe la geometria dichiarata e nasconderebbe il difetto), frustum chiamato dalla fine di `gmb_scene_render` prima dell'hash, facciata `gmb_scene_debug` in `gmb_3d_cmd.c`. Superficie: nuovo `TokenKind.SceneDebug` (in coda al blocco SCENE, quindi **nessuna rinumerazione** dei token esistenti; derivati rigenerati con `tools/registry-export/update.sh`) e syscall in coda `SCENE_DEBUG = 575`; parser e compiler C#, emitter C99, IL, PCode e VM/C aggiornati. Prove: MiniTest `shared/minitests/3d/scene_debug.bas` (quattro hash distinti, ritorno a `0` identico, contatori invariati, scan della riga centrale che trova il verde del wireframe, `h3 <> h2` per le normali) e sample `shared/samples/3d/DebugViews.bas` (un PNG per modo); entrambi `il == pcode == vmc == c99n` con `--gfx`, e `cc` == `tools/sh/zcc` sul C99Native. Documentazione: `Guide/utente/SCENE-Guida-Utente.md`. Il debug **non** ha una golden propria: la sua verifica sono gli hash, perché il suo scopo è mostrare ciò che le golden non dicono.

* **Scissor al `VIEW` — consegnato il 2026-12-01.** `SCENE VIEW x, y, w, h, fov` (forma a cinque argomenti; la tre resta identica) dichiara la **destinazione** nella pagina 2D e `PRESENT` vi copia il frame con **scissor ai bordi della pagina**: un pannello che sborda è troncato, uno interamente fuori non scrive nulla. È la capacità che mancava per split-screen, minimappe e HUD 3D dentro una pagina 2D condivisa. Target, rasterizzazione e clip del frustum non cambiano — cambia solo dove atterra la copia. Motore: `gmb_scene_view_at` + `gmb_scene_view_origin` in `gmb_3d_cmd.c` (la forma a tre è la cinque con origine `0,0`: una sola implementazione), `gmb_gfx_present_argb_at` in `gmb_graphics.c` (la vecchia `gmb_gfx_present_argb` è la stessa con `0,0`); nessun `TokenKind` nuovo (l'arità sceglie, come `OBJPOS 4/5`), syscall in coda `SCENE_VIEW_AT = 574` (`SysCalls.cs` + header rigenerato da `check_enum_ids --gen`). Gambe: emitter C99, parser, compiler, IL, PCode e VM/C aggiornati; il frame si chiude in un punto solo anche con l'origine. Prove: MiniTest `shared/minitests/3d/scene_view_scissor.bas` (6 misure, `il == pcode == vmc == c99n` con `--gfx`) e sample `shared/samples/3d/SplitHud.bas` (due viste 3D nella stessa pagina 320x180, quattro gambe); golden nuova `shared/minitests/3d/golden/scissor.<rid>.png` della **pagina** (64x48, pannello 20x14 a (40,28)), prodotta da `gmb_3d_oracle --scissorbless` e verificata da `--scissorcheck` dentro `tools/sh/check_3d_oracle.sh` — 0 pixel di differenza, e le 20 golden esistenti restano a 0. Guida: `Guide/utente/SCENE-Guida-Utente.md`. La convenzione «y è l'altezza» usata dal sample appartiene alla superficie (il kernel riceve la matrice ed è agnostico).

### P4 — Luce, materiali, ordine (5–8 gg) — **FATTO** (2026-11-25)

**Consegnato.** Luce **per pixel** (non per faccia), valutata nel punto del mondo interpolato:
`gmb_3d_light_eval` è l'unica formula, usata dal rasterizzatore e dai check. Il punto di partenza
era `e53cbfcc` (luce direzionale per faccia, flag di materiale, texture PNG, `PRESENT`); P4
aggiunge:

| Pezzo | Superficie BASIC | Dove |
|---|---|---|
| Lampada point (8 slot) | `SCENE LAMP n, x, y, z, raggio, quantità` | `gmb_scene_lamp` → `gmb_3d_env_t.lamps[]` |
| Lampada spot (cono) | `SCENE LAMP n, x, y, z, raggio, quantità, dx, dy, dz, angolo` | `gmb_scene_lamp_spot` |
| Fog lineare | `SCENE FOG d [, r, g, b]` | `gmb_scene_fog`/`gmb_scene_fog_color` → `env.fog`, `env.fog_colored`, `env.fog_r/g/b` |
| Taglio di distanza | `SCENE FAR d` | `gmb_scene_far` → `env.far` |
| Cielo per angolo | `SCENE SKY repeat, shift` | `gmb_scene_sky` + `gmb_3d_sky_fill` |
| Rampa a 32 livelli | `SCENE COLORMAP` | `gmb_scene_colormap` → `env.colormap` |
| Billboard | `SCENE THING n, x, y, z, w, h` | `gmb_scene_thing` + `gmb_3d_thing_draw` |
| Flag e luce per oggetto | `SCENE OBJECT r, g, b, flags, luce` | `gmb_scene_object_flags` |

* **Formule, una sola sede** (`gmb_3d_frame.c`): lampada `amount × (1 − d/radius)`, cono
  `spot = (cos θ − cos α)/(1 − cos α)` limitato a `0…1`, fog `1 − dist/d`, colormap
  `q = (lv·31 + 127)/255` e `lv = q·255/31`, ambiente `40`, somma clampata a `255`.
* **Ordine (`M-ORDER`)**: cielo (solo pixel con depth 0, non scrive profondità) → opachi e masked →
  thing da lontano a vicino (depth test) → traslucidi da lontano a vicino con blend (alpha 255 =
  50/50, alpha < 255 = quella frazione).
* **Superficie su quattro gambe**: 6 `TokenKind` nuovi (`SceneLamp`, `SceneFog`, `SceneFar`,
  `SceneSky`, `SceneColormap`, `SceneThing`), `GMB_TOK_COUNT` **2716 → 2722**; parser C
  (`gmb_p_scene_verb_tk`) e C# (`SceneVerbKind`), emitter C99 (`emit_scene_domain`), syscall
  **499–506** (`SCENE_LAMP`, `SCENE_LAMP_SPOT`, `SCENE_FOG`, `SCENE_FAR`, `SCENE_SKY`,
  `SCENE_COLORMAP`, `SCENE_THING`, `SCENE_OBJECT_FLAGS`), P/Invoke `Scene3DNative`, IL/PCode,
  VM/C (`gmb_vm_core.c` + `gmb_syscall_codes.h`). Dominio: **22 verbi e 7 letture**.
* **Accettazione**: `bash tools/sh/check_3d_oracle.sh` → `P1-SELFTEST ok=139 fail=0` (18 check
  nuovi: attenuazione, cono dentro/fuori, fog a metà e oltre, FAR, quantizzazione, cielo
  avvolgente, thing, ordine di disegno), `P1-ORACLE ok=18 diff=0` con **6 golden nuove**
  (`lamp_point`, `lamp_spot`, `fog`, `sky`, `thing`, `order`) per RID, gate A/B `cc`+`zcc` verde,
  bench 640×300 med **0,65 ms**. I 6 MiniTest P4 danno gli **stessi valori** su C99Native, IL,
  PCode e VM/C.
* **Due difetti trovati dai MiniTest, non a occhio**: `gmb_scene_render` usciva se non c'era
  nessuna mesh (una scena di **solo cielo** o di **soli thing** non disegnava nulla) e la luce base
  dell'oggetto veniva sovrascritta dal livello per-triangolo anche **senza** `LIGHT`. Entrambi
  corretti nel kernel (`gmb_3d_cmd.c`), con il default `255` che lascia identiche le scene P3.
* **Divergenze dichiarate**: `SKY` richiede **entrambi** gli argomenti (`repeat, shift`) e usa la
  **texture corrente** invece di un indice (`SKY tex [, repeat [, shift]]` in §4.2); `THING` usa la
  texture corrente; `LAMP` è un solo verbo con due arità (6 e 10), non due comandi; la luce del
  thing non ha ancora un verbo BASIC (`gmb_scene_thing_light` è solo facciata C).

### P5 — Scena, animazione, scalabilità (8–12 gg) — **CHIUSO** (nove blocchi, 2026-11-26 → 2026-11-27)

* Culling spaziale + frustum per oggetto, LOD, instancing per materiale, `KEY` TRS, skinning 64 ossa, zone, `SCENE.STATS`.
* `tools/sh/bench_3d.sh`: tabella misurata (tris, draw, ms, MB) su 3 risoluzioni; prima overhead, poi fill (§0septies).
* **Accettazione**: 500 oggetti / 200k tris a ≥30 fps a 640×360 software; curva di degradazione misurata.

**Consegnato il 2026-11-26 (primo blocco: culling per oggetto e banco).**

| Pezzo | Dove | Verifica |
|---|---|---|
| Culling per **oggetto** (AABB + 6 piani del frustum, conservativo) | `src/gmb_3d_scene.c` (`gmb_3d_frustum_planes`, `gmb_3d_object_outside`), chiamato da `gmb_3d_cmd.c` prima di ogni draw | `gmb_3d_oracle --cullcheck`: **P5-CULL ok=10 fail=0** |
| Matrici del renderer fuori dalla facciata | `gmb_3d_scene.c` (`gmb_3d_m4_*`), prototipi in `gmb_3d_internal.h` | gate A/B `cc`+`zcc` sul file; `gmb_3d_cmd.c` **1178** righe (era 1305) |
| Tetto oggetti 256 → **512**, poi capacità **dinamica** (vedi terzo blocco) | `GMB_SCENE_OBJS_INIT/MAX` (`gmb_3d_internal.h`) | 500 oggetti nel banco |
| Banco misurato a 3 risoluzioni | `tools/sh/bench_3d.sh` → `gmb_3d_oracle --bench-scene` | tabella sotto |
| Accettazione «500 oggetti a ≥30 fps» | `tools/sh/check_3d_oracle.sh` (3quater) | **mediana ≤ 33,3 ms** a 640×360 |

**Perché il culling non si vede**: il rasterizzatore scarta già i triangoli fuori dal frustum
uno per uno e li conta in `CULLED`; un oggetto interamente fuori ha tutti i triangoli fuori. Il
culling per oggetto prende la stessa decisione una volta sola, con un AABB e un margine, e salta
la preparazione. Prova: con gli oggetti fuori campo l'hash del frame è **identico** a quello di
una scena in cui quegli oggetti non sono mai stati dichiarati (`--cullcheck`), e le **20 golden
restano `diff=0`**.

**Misura** (`bash tools/sh/bench_3d.sh 500 60`, `osx-arm64`, macchina condivisa — min e mediana):

| risoluzione | tris | drawn | culled | min ms | med ms | fps (mediana) |
|---|---|---|---|---|---|---|
| 320×180 | 6000 | 2989 | 3059 | 0,823 | 0,842 | 1188 |
| 640×360 | 6000 | 2989 | 3059 | 1,714 | 1,753 | 571 |
| 960×540 | 6000 | 2989 | 3059 | 3,149 | 3,233 | 309 |

`culled=3059` sono le facce posteriori dei 500 box chiusi (back-face), non oggetti scartati: la
scena del banco è tutta davanti alla camera. La demo a settori resta a **0,69 ms** mediana
(limite 4 ms).

**Consegnato il 2026-11-26 (secondo blocco: superficie interattiva).**

| Pezzo | Dove | Verifica |
|---|---|---|
| Corpo, `MOVE`/`TURN`/`LIFT`, collisione con scivolamento, gradini ≤ step, soffitto, `HIT` | `src/gmb_3d_scene_actor.c` (nuovo: `gmb_scene_player/move/turn/lift`) | `gmb_3d_oracle --interactcheck`: **P5-INTERACT ok=45 fail=0** |
| `FLOORAT`/`CEILAT` sulle AABB MONDO degli oggetti, flag 4 passabile | `gmb_3d_scene_bounds` (`gmb_3d_cmd.c`) + `gmb_scene_floor_at/ceil_at` | stessi check; MiniTest `scene_zones.bas` |
| Zone (`ZONE`/`ZONETAG`), prima creata vince, tolleranza `−2` | `gmb_scene_zone/zone_at/zonetag_text` (`gmb_3d_scene_actor.c`) | MiniTest `scene_zones.bas` |
| Camera/corpo leggibili: `SCENE.X/Y/Z/EYE/YAW/PITCH/HIT` | facciata C + 4 gambe | MiniTest `scene_move.bas` |
| 15 TokenKind nuovi, parser C#/C, emitter C99, IL, PCode, VM/C (510–514 e 3920–3930) | `TokenKind.cs`/`gmb_tokenkind.h`, `gmb_c99_emit_3d.c`, `IlRuntime.Scene.cs`, `PCodeProcessor.*`, `gmb_vm_core.c`/`gmb_builtin.c` | le 36 prove di `shared/minitests/3d` PASS; 2 MiniTest nuovi identici su 4 gambe |

`CAMERA` continua a posizionare l'**occhio** (le 20 golden restano `diff=0`): i piedi stanno
`EYE` sotto. Divergenza di assi dichiarata in specifica (`C-DIVERGE-AXES`, y-up).

**Consegnato il 2026-11-27 (terzo blocco: buffer a capacità dinamica e accettazione 200k).**

| Pezzo | Dove | Verifica |
|---|---|---|
| Buffer geometria da statici a **capacità dinamica** (raddoppio alla dichiarazione) | `src/gmb_3d_scene_buf.c` (nuovo): `gmb_3d_scene_geom()`, `reserve_verts/tris/objs`; partono da 32768 vertici / 16384 triangoli / 512 oggetti | tetti alzati a **4.194.304 / 2.097.152 / 65.536**; gate A/B `cc`+`zcc` sul file |
| **Nessuna allocazione per frame** | scratch dei traslucidi (ordine/distanza) e AABB mondo riservati con gli oggetti; `SCENE PICK` alloca una volta per target e azzera a ogni frame | contatore `gmb_3d_alloc_count()`: il banco stampa `allocs=0` e **fallisce** se un frame alloca |
| AABB mondo in buffer persistente (non più `boxes[512]`) | `gmb_3d_scene_bounds_all` in `gmb_3d_scene_buf.c`, usato da `FLOORAT`/`CEILAT`/`MOVE` | `P5-INTERACT ok=45 fail=0`; MiniTest `scene_move.bas`/`scene_zones.bas` invariati |
| Banco a triangoli | `gmb_3d_oracle --bench-scene --tris N` (griglia frontale, 12 triangoli per box) + `tools/sh/bench_3d.sh --tris N` | accettazione **200k dentro `check_3d_oracle.sh`** (3quater-bis) |

**Misura dei 200k** (`bash tools/sh/bench_3d.sh --tris 200000`, `osx-arm64`, macchina condivisa,
20 frame per risoluzione):

| risoluzione | tris | drawn | culled | min ms | med ms | fps (mediana) |
|---|---|---|---|---|---|---|
| 320×180 | 200.004 | 99.742 | 100.262 | 16,881 | 17,286 | **57,9** |
| 640×360 | 200.004 | 99.742 | 100.262 | 19,061 | 19,162 | **52,2** |
| 960×540 | 200.004 | 99.742 | 100.262 | 21,296 | 21,466 | **46,6** |

`culled=100.262` sono le facce posteriori (6 su 12 per box): `drawn` ~100k è la metà frontale dei
200k dichiarati. **Accettazione P5 soddisfatta**: 52 fps mediana a 640×360, contro il limite di 30.
Curva di degradazione a 640×360 (stessa scena, solo densità): 50k → 5,209 ms (192 fps),
100k → 10,088 ms (99 fps), 200k → 19,162 ms (52 fps) — lineare, nessun ginocchio.

**Memoria** della scena da 200k triangoli (capacità riservate, non la dimensione usata: 524.288
vertici e 262.144 triangoli, il raddoppio sopra il necessario): vertici 23,1 MB (pos 6,3 + UV
4,2 + normali 6,3 + normali-mondo 6,3), triangoli 3,7 MB (indici 3,1 + due luci 0,5), oggetti,
scratch e AABB 3,3 MB → **≈ 30 MB** più il target (1,8 MB a 640×360). Tutto riservato alla
dichiarazione e riusato: `SCENE RESET` non libera e non rialloca.

**Consegnato il 2026-11-27 (quarto blocco: raggi).**

| Pezzo | Dove | Verifica |
|---|---|---|
| `SHOOT(range)`, `USE(reach)`, `SEES(n)` e lo stato dell'ultimo colpo (`SHOTKIND/SHOTOBJ/SHOTDIST/SHOTX/Y/Z`) | `src/gmb_3d_ray.c` (nuovo), facciata in `include/gmb_3d.h` | `gmb_3d_oracle --raycheck`: **P5-RAYS ok=22 fail=0**, dentro `check_3d_oracle.sh` |
| Ostacoli = AABB MONDO degli oggetti (una sola fonte con `MOVE`/`FLOORAT`), id dell'oggetto come `SCENE.PICK` | `gmb_3d_scene_bounds_all` + nuovo campo `id` in `gmb_3d_aabb_t` | nessuna allocazione: il buffer è quello riservato dalla scena |
| Flag 8 (see-through) attraversato da colpi e vista; flag 4 (passabile) **non** è trasparenza; `USE` ignora i flag | `gmb_3d_ray.c` | `scene_rays.bas`: stessi valori su C99Native, IL, PCode e VM/C |
| Thing = cilindro verticale (`w/2`, da `y` a `y+h`); `SEES` parte dal 70% dell'altezza | `gmb_3d_scene_things` (accessore in sola lettura, l'array resta in `gmb_3d_cmd.c`) | stesso MiniTest; `SHOTDIST` = 15 con thing a `z = 20` e `w = 10` |
| 9 TokenKind nuovi (2748 in C), 9 builtin (3931–3939) su 4 gambe | `TokenKind.cs`/`gmb_tokenkind.h`, `gmb_ns_lookup.h`, `StdLib.Scene.cs`, IL/PCode/VM-C/C99 | `check_enum_ids` verde; 1 MiniTest nuovo identico su 4 gambe |

**Consegnato il 2026-11-27 (quinto blocco: statistiche).**

| Pezzo | Dove | Verifica |
|---|---|---|
| `SCENE.STATS(nome$)`: `tris`/`draw`/`culled`/`pixels`/`objs`/`bytes`/`allocs`/`renders`/`renders_max`, chiave ignota `−1` | `src/gmb_3d_stats.c` (nuovo), facciata in `include/gmb_3d.h` | `gmb_3d_oracle --statscheck`: **P5-STATS ok=22 fail=0**, dentro `check_3d_oracle.sh` |
| `renders`/`renders_max` per frame: `PRESENT` chiude il frame, `RESET` azzera | `gmb_3d_stats_note_render/note_present/reset`, chiamati da `gmb_3d_cmd.c` | stesso gate; `R6` verificabile senza cronometro |
| `allocs` mai azzerato (prova di `R4`) e `bytes` = memoria riservata, conservata da `RESET` | `gmb_3d_alloc_count()` + capacità di `gmb_3d_scene_buf.c` | i due `RENDER` di `--statscheck` non allocano; `bytes` identico dopo `RESET` |
| 1 TokenKind (2749 in C), 1 builtin (3940) su 4 gambe | `TokenKind.cs`/`gmb_tokenkind.h`, `gmb_ns_lookup.h`, `StdLib.Scene.cs`, IL/PCode/VM-C/C99 | `check_enum_ids` verde; MiniTest `scene_stats.bas` identico su 4 gambe |

**Divergenza dichiarata** (`M-STATS-MS`): niente `ms`/`frame_ms` in `STATS`. Un orologio dentro
`RENDER` è ciò che §0septies vieta; i millisecondi li misura fuori `tools/sh/bench_3d.sh`.

**Consegnato il 2026-11-27 (ottavo blocco: instancing per materiale).**

| Pezzo | Dove | Verifica |
|---|---|---|
| `SCENE INSTANCE o, src`: geometria e materiale (flag, luce base) di `src`, trasformazione e tinta di `o` | `src/gmb_3d_inst.c` (nuovo), facciata in `include/gmb_3d.h` | `gmb_3d_oracle --instcheck`: **P5-INST ok=92 fail=0**, dentro `check_3d_oracle.sh` |
| `INSTANCE` e `LOD` sulla stessa scelta («quale geometria»): l'ultima vince; `src = o` annulla | `gmb_3d_inst.c` + `gmb_3d_lod.c` | stesso gate: il materiale distingue le due strade (`0x800000` la sorgente, `0xFF0000` il LOD) |
| Un livello solo, culling sulla geometria disegnata, raggi/quote/AABB sulla dichiarata, `allocs=0` | `gmb_3d_cmd.c` (`gmb_3d_inst_geom/flags/light`) | stesso gate + `scene_instance.bas` identico su quattro gambe |
| 1 TokenKind (2753 in C), 1 syscall (518) su 4 gambe | `TokenKind.cs`/`gmb_tokenkind.h`, `gmb_parser_stmt_domain.c`, `gmb_c99_emit_3d.c`, IL/PCode/VM-C | `check_enum_ids` verde; gate A/B `cc`+`zcc` su `gmb_3d_inst.c` (e `gmb_3d_lod.c`, prima fuori dall'elenco) |

**Consegnato il 2026-11-27 (nono blocco: skinning a 64 ossa).**

| Pezzo | Dove | Verifica |
|---|---|---|
| `SCENE BONES n` (0..64), `SCENE POSEBONE b, x,y,z,yaw[,pitch,roll]` (posa TRS nello spazio dell'oggetto, default identità), `SCENE WEIGHT o,v,bone,w` | `src/gmb_3d_skin.c` (nuovo), facciata in `include/gmb_3d.h` | `gmb_3d_oracle --skincheck`: **P5-SKIN ok=59 fail=0**, dentro `check_3d_oracle.sh` |
| Vertice 0-based relativo all'oggetto, peso 0..1 clampato, **massimo due influenze** (la terza è `E_ARG`), fusione normalizzata alla somma; si skinano solo le posizioni | `gmb_3d_skin.c` + `gmb_3d_scene_buf.c` (buffer pigri) | stesso gate: identità e `w = 0` che non cambiano l'hash, `+10`/`+20` a 9,2/18,5 px, miscela 1:1 al punto medio, peso singolo normalizzato |
| AABB/quote/raggi/collisione e **culling** sulla geometria dichiarata, `BONES` e `RESET` che azzerano pose e pesi, `allocs=0` per frame | `gmb_3d_cmd.c`, `gmb_3d_scene_buf.c` | stesso gate + `scene_skin.bas` identico su quattro gambe |
| `SCENE ANIM b, t, x,y,z,yaw[,pitch,roll]`: chiavi degli ossi sul tempo di scena, ordinate per (osso, tempo), campionate da `RENDER` con clamp e interpolazione lineare; 32 chiavi per osso, 65536 per scena; pista batte `POSEBONE` | `gmb_3d_skin.c` (`bkey_*`, `gmb_3d_skin_pose_all`) | stesso gate + `scene_anim.bas` identico su quattro gambe |
| 4 TokenKind (2757 in C), 6 syscall (520–525: `POSEBONE` e `ANIM` corto/con pitch-roll sono due funzioni, come OBJECT/LAMP) su 4 gambe | `TokenKind.cs`/`gmb_tokenkind.h`, `gmb_parser_stmt_domain.c`, `gmb_c99_emit_3d.c`, IL/PCode/VM-C | `check_enum_ids` verde (header rigenerato); gate A/B `cc`+`zcc` su `gmb_3d_skin.c` |

**P5 è chiuso**: skinning con pose a mano e con piste di chiavi degli ossi (`SCENE ANIM`), keyframe
degli oggetti, LOD, instancing, raggi, zone, `SCENE.STATS`, culling. L'accettazione (500 oggetti /
200k triangoli a 640×360 ≥ 30 fps) è misurata sopra e dentro `tools/sh/check_3d_oracle.sh`; P6
(audio e input) è consegnato il 2026-11-28.

### P6 — Audio 3D e input (5–7 gg) — **FATTO** (2026-11-28)

* **Consegnato il 2026-11-28 — audio posizionale `SCENE SOUND`**: 16 sorgenti (slot 1..16),
  attenuazione lineare `(1 − d/dist) × vol/100` con clamp, pan sull'asse destro della camera
  (listener = camera) applicato ai **campioni che sintetizziamo** — la tabella `dlopen` del mixer
  non cambia (nessun `Mix_SetPanning`), quindi nessun simbolo in più e nessun fallback da
  documentare. Comando **non bloccante** (§0ter), letture deterministiche
  `SCENE.SOUNDGAIN(n)`/`SCENE.SOUNDPAN(n)` per i test headless, `--audiocheck` nel gate,
  `scene_sound.bas` su quattro gambe. Il **synth a 8 canali** di §5 è consegnato con la fase 1
  dell'ADR audio (`docs/ADR-Audio-Confine-Synth.md`, `gmb_synth.c`): non è un lavoro di P6.
* **Consegnato il 2026-11-28 — input (mouse-look, pad, jump/crouch)**: nessun comando nuovo, il
  ciclo usa i verbi di P5 e i lettori che esistono (`JOY.MASK`, `MOUSE.X/Y`, `MOUSE.PRESENT`).

| Pezzo | Dove | Verifica |
|---|---|---|
| Controllore in prima persona: mask → vettore (le direzioni opposte si annullano), mouse-look con clamp del pitch a ±88 (TURN rifiuta ±89), salto = `vy` con gravità e atterraggio sulla quota di `FLOORAT`, **`MOVE` sospeso in aria** (riappoggia a terra entro lo step: da in aria annullerebbe il salto), accovacciato = `PLAYER` con occhio più basso (i piedi restano) | `shared/samples/3d/Walk.bas` (sample, con `LIVE` 0/1) e `shared/minitests/3d/scene_walk.bas` (MiniTest) | `scene_walk.bas` PASS su C99Native; `parity4 shared/samples/3d/Walk.bas` = 4 gambe identiche |
| Input **headless-safe**: senza device `MOUSE.PRESENT`/`JOY.PORTS`/`MOUSE.X/Y`/`JOY.MASK` valgono 0 e non aprono niente | `gmb_gfx_input.c`, `gmb_joy.c` (nessuna modifica) | il MiniTest gira in CI senza finestra né pad |
| Semantica dichiarata, niente seconda strada: la fisica verticale resta del gioco, l'atterraggio è `FLOORAT` | `docs/3D-Specifica-Comportamenti.md` §3.3 (`M-INPUT-*`) | specifica allineata al sample |
| Superficie invariata | — | nessun TokenKind/syscall nuovo; §4.2 non cambia |

**Perché così.** Un `SCENE JUMP`/`SCENE LOOK` nel motore sarebbe una seconda strada per cose che
`LIFT`/`TURN`/`FLOORAT` già fanno, e la fisica del gioco (gravità, sensibilità, corsa, passo)
è una **scelta del gioco**, non del renderer. Il motore deve garantire le regole
(`M-INPUT-LOOK`: il clamp è di chi chiama, perché `TURN` a ±89 è un errore) e i lettori
devono essere leggibili in headless: è quello che verificano il sample e il MiniTest.

**P6 è chiuso**: audio posizionale e input. **P8 (tooling) è chiuso** (2026-11-29). Restano
P7 (parità 2D Engine1999) e P9 (guide e release).

### P7 — Parità 2D Engine1999 (12–18 gg) — **CHIUSO** (2026-12-02: blocchi 1–9 con audit §5, 0 parziali)

* Tutto §5. Shim `shared/libs/e99compat.inc` per le parti esprimibili come routine.
* **Accettazione**: checklist §1.2–1.5 verde con un MiniTest per riga e una demo per sottosistema.

**Consegnato il 2026-11-28 (blocco 1: layer multipli).** La riga più architetturale di §5 — non la
più urgente, vedi l'audit in §5: il riferimento compone lo schermo da **cinque layer in priorità**
(background → tile → text → graphics → sprites), ognuno un bitmap di **indici di palette** con
una **palette propria**, priorità scambiabili, backdrop sotto tutto e ridisegno dei soli layer
modificati.

| Pezzo | Dove | Verifica |
|---|---|---|
| Stato dei layer: create/free, kind (i 5 del riferimento), dimensioni, **palette per layer** (256 voci, default grigio = indice), indice 0 **opaco o trasparente** per layer, `clear`/`set`/`get` | `src/gmb_graphics_layers.c` + `include/gmb_graphics_layers.h` (317 + 129 righe) | — |
| **Priorità** con ordine crescente e spareggio stabile sull'ordine di creazione; cambiare priorità o backdrop sporca i layer | stesso file | `P7-LAYERS` |
| **Backdrop**, composizione in ARGB `0x00RRGGBB` (stesso formato di pagine 2D e target 3D), clipping di un layer più grande del frame | stesso file | `P7-LAYERS` |
| **Dirty**: `composite_dirty` non scrive niente se nessun layer è modificato; una scrittura che non cambia l'indice **non** sporca | stesso file | `P7-LAYERS` |
| **Screenshot composto** dal PNG unico del runtime (`save_png_rgb24`, §0bis: nessun secondo codificatore) | `gmb_layers_screenshot` | `P7-LAYERS` (firma PNG + file non vuoto) |
| Selfcheck C, 77 check (12 dei quali sul ponte in pagina), registrato in CTest come `gmb_graphics_layers_selfcheck`; gate A/B `cc`+`zcc` sui due file | `tests/gmb_graphics_layers_selfcheck.c` (233 righe) | `P7-LAYERS ok=77 fail=0`, exit 0 |

**Scelte dichiarate.** (a) La composizione è a **frame intero**: il «ridisegno dei soli layer
`modified`» del riferimento qui è «non comporre se nessun layer è modificato». Le primitive 2D
scrivono indici, non rettangoli sporchi, quindi un tracciamento per rect costerebbe una tabella
per layer senza cambiare un pixel; quando servirà la misura, si aggiunge in
`gmb_graphics_layers.c` e non nei chiamanti. (b) La palette è **per layer** e non tocca la VGA16
globale di `g_gfx`: sono due cose diverse e restano separate. (c) Il modulo non dipende da SDL né
dal GPM; l'unica dipendenza dalle pagine è il ponte **esplicito** `gmb_layers_blit_page`, che è
anche l'unico modo per rendere visibili i layer. Il resto della composizione è funzione pura su
buffer, quindi gira anche nell'oracolo e nel selfcheck.

**Proprietà della composizione (deciso il 2026-11-28).** Le **pagine** possiedono la composizione:
primitive, sprite, `SCENE PRESENT`, `CANVAS BLIT` e `SCREENSHOT` convergono in `g_gfx.pages[]` /
`g_gfx.canvases[]`. I layer sono una **superficie indicizzata** della famiglia grafica e depositano
il risultato in una pagina con `gmb_layers_blit_page()`: un solo percorso, lo stesso rapporto che
c'è tra canvas e pagina. Non si fa «pagine backend dei layer» perché le pagine sono ARGB a colore
diretto (`resolve_color` in ogni primitiva) mentre un layer è indici con palette **propria**: farlo
diventare il backend delle pagine significherebbe o un modo indice in tutte le primitive (due
rappresentazioni nello stesso percorso) o perdere la palette per layer, cioè il motivo per cui il
layer esiste. Conseguenza: il modulo è passato in `src/gmb_graphics_layers.c` /
`include/gmb_graphics_layers.h` e non è più stato parallelo a `g_gfx`.

**Ordine dei blocchi di P7 (rivisto il 2026-11-28, dopo l'audit di §5).** Non è più l'ordine della
tabella di §5: quello metteva per prima la riga più strutturale, che però non cambia nessun pixel
osservabile. Criterio nuovo: prima ciò che cambia un **comportamento di gioco** e si verifica senza
schermo, ultima la superficie BASIC dei layer (che non aggiunge nulla finché la composizione non è
decisa).

| Blocco | Righe §5 | Perché in questa posizione | Verifica |
|---|---|---|---|
| **2** | Collisione per pixel opaco | unico gap con un difetto **osservabile**: oggi due sprite trasparenti collidono (`gmb_graphics_sprite.c:284-317` è AABB). ~60-80 righe, riusa `gmb_gfx_canvas_get` | **CHIUSO il 2026-11-30**: `COLLIDEPIXELS(id1, id2)` sulle quattro gambe, MiniTest `graphics/collide_pixels_parity.bas` (`il == pcode == vmc == c99n`), sample `CollidePixels.bas`, guida `COLLIDEPIXELS-Guida-Utente.md` |
| **3** | Gruppi di sprite, path, `MOVETO` a tick | le tre feature di gioco del riferimento, non surrogate da altro codice esistente | **CHIUSO il 2026-11-30**: `SPRITE SIZE/PATH/MOVETO` + `SPRITEX/SPRITEY/SPRITEGROUPCOLS/SPRITEGROUPROWS/SPRITEPATHACTIVE/SPRITEMOVING` sulle quattro gambe; MiniTest `graphics/sprite_motion_parity.bas` (`il == pcode == vmc == c99n`), sample `SpriteGroups.bas`, guida `SPRITE-GRUPPI-PATH-MOVETO` |
| **4** | Text screen 80×25 a celle | primitiva già presente: resta la sola modalità, è il delta più piccolo con effetto visibile | **CHIUSO il 2026-11-30**: `TEXTSCREEN` (8 comandi + 8 letture) sulle quattro gambe, MiniTest `graphics/textscreen_parity.bas` (`il == pcode == vmc == c99n`, `cc` + `tools/sh/zcc`), sample `TextScreen.bas`, guida `TEXTSCREEN` |
| **5** | `PRINT USING`/`FORMAT$`, `DESIGN`/`@`, `PEEK/POKE` | linguaggio: sblocca i programmi del riferimento; `POKE` solo se un sample lo usa | **motore C consegnato** (2026-11-28, `P7-PRINT-USING ok=39`, `P7-DESIGN ok=36`, `P7-PEEK ok=23`) e **tre superfici a parità quattro gambe** (2026-12-01) con MiniTest, sample e guida ciascuna (`PRINT USING`, `DESIGN`, `PEEK`/`POKE`); `@` resta senza semantica documentata |
| **6** | `GFX DRAW` con `S`/`A`/`X` | chiude una riga già per due terzi fatta | **CHIUSO il 2026-11-29**: `S` e `A` (con il fix VM/C: `DRAW` era inghiottita dal blocco «delegate console» 210-228 della tabella syscall) e `X<var$>` con hook di risoluzione per gamba; selfcheck `gmb_gfx_draw_selfcheck` **32 check / 0 fail**, MiniTest `graphics/draw_scale_angle_perleg.bas` e `graphics/draw_x_var.bas` identici su tutte e quattro le gambe (c99n, vmc, il, pcode), sample `DrawTurtle.bas`, guida `DRAW` |
| **7** | UI dichiarativa | sopra il modello form già esistente (`gmb_form.h:95-137`) | **CHIUSO il 2026-12-01**: motore C (2026-11-29) + `FORMDECL LOAD/SET/PUT/CLEAR` e le 7 letture sulle quattro gambe; MiniTest `tui/form_decl_parity.bas` (`il == pcode == vmc == c99n`, `cc` + `tools/sh/zcc`), sample `Controls/FormDeclare.bas`, guida `FORMDECL` |
| **8** | Superficie BASIC dei layer | non cambia pixel: serve solo a chi scrive esplicitamente contro i 5 layer. La decisione che lo bloccava **è presa** (2026-11-28): le pagine possiedono la composizione, il layer scrive in pagina con `gmb_layers_blit_page`. **Forme e cablaggio decisi il 2026-11-29** (mappa per le quattro gambe qui sotto, dopo il blocco 7) | MiniTest + sample + guida |
| **9 (ultimo)** | Superficie BASIC di `INPUT` a campi | il motore C c'era (`src/gmb_tui_inputmanager.c:8-72`) ma i tipi `masked`/`currency` non erano raggiungibili e senza una lettura **pura** non esisteva un ingresso deterministico testabile headless (`@GET`/`READ` con campi attivi parcheggiano) | **CHIUSO il 2026-12-02**: cinque letture `FIELD.TEXT/MASK/MONEY/DATE/ERROR` (motore unico `gmb_input_rules_*`, selfcheck `P7-INPUT-FIELD ok=56 fail=0`) e `@GET TYPE "masked"/"currency"`; MiniTest `tui/input_field_parity.bas` (`il == pcode == vmc == c99n`, `cc` + `tools/sh/zcc`), sample `Controls/InputFields.bas`, guida `INPUT-CAMPI` |

**Consegnato il 2026-11-28 (blocco 2: collisione per pixel opaco).** `gmb_gfx_collide_pixels(id1,id2)`
in `src/gmb_graphics_sprite.c:438` (dichiarazione `include/gmb_graphics.h:325`): `-1` se i due sprite
hanno almeno un pixel **visibile** in comune, `0` altrimenti. Usa la geometria del renderer — centro
intero, `dw = (int)(w*|scale|)`, rotazione attorno al centro, decomposizione della matrice come
`gmb_gfx_sprite_draw` — e la **stessa soglia di opacità** del renderer (`alpha < 8` = trasparente),
quindi guarda il pixel che si vede; prima pota con l'AABB, poi scansiona solo l'intersezione.
`gmb_gfx_collide` (AABB) è **intatto**: il contratto delle 4 gambe non cambia finché la variante
per-pixel non ha MiniTest e parità sul linguaggio. Selfcheck headless
`tests/gmb_gfx_collide_pixels_selfcheck.c` (155 righe, 27 check, CTest
`gmb_gfx_collide_pixels_selfcheck`): due metà complementari con lo stesso rettangolo non collidono,
il blocco dentro il buco no, la cornice sì, scala/rotazione/matrice sì, `SPRITE OFF` e id invalidi no.
Gate A/B `cc` + `tools/sh/zcc` su `gmb_graphics_sprite.c` (exit 0 entrambi);
`check_file_size.sh --quiet` exit 0. Il modulo dei layer non è stato toccato.

**Consegnato il 2026-11-28 (blocco 3: gruppi di sprite, path, `MOVETO` a tick).** Due moduli nuovi,
perché il motore per-frame non esisteva: `src/gmb_graphics_sprite_group.c` (234 righe) e
`src/gmb_graphics_sprite_motion.c` (469), API in `include/gmb_graphics.h`, innesti minimi in
`gmb_graphics_sprite.c` e in `gmb_gfx_sync`.

* **Gruppi** (`gmb_gfx_sprite_set_size:188`): `SIZE w,h` (1..8, `w*h ≤ 64`) rende la testa il blocco
  `n .. n+w*h-1`, riga per riga, e il blocco è **un oggetto solo**: posizione, ON/OFF, priorità,
  rotazione e scala si impostano sulla testa, le impostazioni dei membri sono ignorate e vengono
  **ripristinate** allo scioglimento (`SIZE 1,1`). La tabella inversa testa→membro è O(1) perché
  `SYNC` la interroga per ogni sprite (un `for` sul gruppo costerebbe 1024×1024 per frame). Rotazione
  e scala dispongono il blocco come corpo rigido, e così la **matrice affine** della testa: si
  decompone in rotazione+scala con `gmb_gfx_sprite_rot_scale` (unica sede della decomposizione,
  usata anche dal disegno e dalla collisione per pixel), quindi una matrice impostata sulla testa
  ridispone subito il blocco con la stessa trasformazione con cui la testa viene disegnata.
  Differenza **dichiarata** dal riferimento, che ha
  sprite 16×24 su sprite map: qui la cella è `cell_w/cell_h` della texture della testa.
* **Collisioni**: un blocco collide come il suo insieme di membri (`gmb_gfx_collide:284` AABB e
  `gmb_gfx_collide_pixels:438` per pixel), i membri di uno stesso gruppo **non** collidono tra loro e
  le coppie riportate da `SYNC` nominano la **testa** (`gfx_detect_collisions` salta i membri).
* **Path** (`path_compile:142`, `gmb_gfx_sprite_path:299`): compilazione **tutta prima** — un errore
  ritorna `-1` e lascia intatto il path in corso — poi un passo per frame. `X+3*20` = 3 px **per
  frame** per 20 frame; `X=`/`Y=` istantanei; `M dx,dy[*k]`; `W n`; `T n`; `E n` con anello da 256
  eventi; `[ … ]n` fino a 4 livelli, con conteggio esatto (n ripetizioni, non n+1); `R`. Massimo 4096
  comandi e **256 istantanei per frame**, così nessun frame si blocca. `A`, `D`, `H`, `S`, `P` danno
  un **errore esplicito**: il runtime C non ha sequenze di immagini né override per sprite, e uno
  stub silenzioso mentirebbe (§0bis).
* **`MOVETO`** (`gmb_gfx_sprite_moveto:389`): interpolazione lineare, un passo per frame, arrivo
  **esatto** all'ultimo; una nuova posizione o un altro `MOVETO` sostituiscono quello in corso;
  `ticks ≤ 0` imposta subito; su un membro è ignorato. `gmb_gfx_sprites_tick:440` avanza i frame e
  `gmb_gfx_sync` ne avanza uno prima di disegnare e di rilevare le collisioni
  (`src/gmb_graphics.c:1064`), quindi chi disegna vede lo stato già avanzato; senza path/MOVETO
  attivi è un giro di 1024 flag e i programmi esistenti non cambiano comportamento.
* **Selfcheck headless**: `tests/gmb_gfx_sprite_groups_selfcheck.c` (227 righe, 97 check) e
  `tests/gmb_gfx_sprite_path_selfcheck.c` (238 righe, 90 check), registrati in CTest. Coprono layout
  e priorità/visibilità della testa, membri ignorati e ripristinati, ridimensionamento, conflitti fra
  gruppi, collisione intra-gruppo = 0 e fra gruppi per pixel, render del blocco su canvas, più
  `X+n*k`/`X=`/`W`/`T`/`M`/`[ ]n`/`R`/limite 256/errori che non toccano il path/eventi/MOVETO
  sostituito da una posizione.
* Gate A/B `cc` + `tools/sh/zcc` sui sei file toccati (exit 0 entrambi) e `check_file_size.sh
  --quiet` exit 0. La superficie BASIC dei layer **non** è stata toccata, come da ordine dei blocchi.

**Superficie BASIC del blocco 3 consegnata il 2026-11-30.** Tre comandi e sei letture, con la
pipeline del blocco 2: `SPRITE SIZE id, w, h`, `SPRITE PATH id, a$`, `SPRITE MOVETO id, x, y,
ticks` (comandi, forma di tutti gli altri `SPRITE`; il riferimento scrive l'id davanti —
divergenza dichiarata in guida) e `SPRITEX/SPRITEY`, `SPRITEGROUPCOLS/ROWS`,
`SPRITEPATHACTIVE`, `SPRITEMOVING` (funzioni). TokenKind in coda (`SpriteSize/SpritePath/
SpriteMoveTo/MoveTo/SpriteX/SpriteY/SpriteGroupCols/SpriteGroupRows/SpritePathActive/
SpriteMoving`), `BuiltInFunction` 3949–3954, registry e derivati rigenerati con
`tools/registry-export/update.sh` (gate enum IDs e idempotenza verdi). Il motore resta **uno**
(§0bis): C99Native e VM/C chiamano `gmb_gfx_sprite_set_size/path/moveto` e le sei letture; IL
passa da `IGraphicsService` (servizio C) e PCodeVM da `PCodeGraphics`, e le letture di IL/PCode
vanno a `CGfxGraphicsService.SpriteReadNative` come `LayerRead`. Un rifiuto del motore
(dimensioni non valide, path non compilabile, id inesistente, gamba senza motore C) è un **errore
BASIC catturabile** (`ERR 5`, canone `LAYER`/`COLLIDEPIXELS`), mai un comando muto. La PCodeVM
incapsula `SysCall.SPRITE_CMD` nello schema `RaiseBasicError` (come i codici `SCENE`) e i tre
comandi chiamano il servizio C **sincrono**: la `BasicException` diventa un errore BASIC invece di
sfuggire al `TRY` — misurato da un probe `TRY/CATCH … e.Number` che dà `5 5 5` su tutte e quattro le
gambe. Verifica:
MiniTest `graphics/sprite_motion_parity.bas` (EXPECT
`cols= 2|rows= 2|m2= 14 , 10|…|pa=-1|pa2= 0`) con `parity4 --gfx` → `il == pcode == vmc == c99n`,
runner nativo `PASS=1 FAIL=0` con **`cc` e `tools/sh/zcc`**, sample `graphics/SpriteGroups.bas`
stesso esito su quattro gambe, guida `Guide/utente/SPRITE-GRUPPI-PATH-MOVETO-Guida-Utente.md`.
`docs/Migrazione-Engine1999.md` (gruppi/path/`MOVETO` → ✔) e la riga Graphics di `TODO.md`
aggiornate. Nessun push; restano fuori gli hunk non committati delle altre sessioni.

**Consegnato il 2026-11-28 (blocco 4: schermo di testo 80×25 a celle).** Il runtime aveva le
primitive a celle (`render_cells*`, `draw_cell` del TUI) ma nessun **modello** di text screen:
niente griglia persistente, niente cursore, niente a capo/scroll. Nuovo modulo
`src/gmb_graphics_textscreen.c` (257 righe), API in `include/gmb_graphics.h`, zero modifiche alle
primitive del TUI e al modulo dei layer.

* **Modello**: 80 colonne × 25 righe di celle 8×12 (640×300), ogni cella con carattere, **penna**
  e **carta** propri; `set(1)` accende e azzera con i colori correnti, `set(0)` spegne lasciando il
  contenuto. `pen(fg,bg)` accetta i colori del linguaggio (indice di palette o RGB con flag, `-1`
  = invariato), default bianco su nero.
* **Scrittura** (`gmb_gfx_textscreen_write:156`): al cursore, `\n` a capo in colonna 0, `\r`
  ignorato, TAB alla colonna successiva multipla di 8 riempita di spazi, a capo automatico a fine
  riga e **scroll** in fondo (le righe liberate prendono carta e penna correnti). Ritorna i
  caratteri scritti e **0 a modalità spenta**: nessun no-op silenzioso.
* **Disegno** (`gmb_gfx_textscreen_render:230`): 2000 celle sulla pagina attiva (canvas se c'è)
  dall'angolo in alto a sinistra, glifi dal **bitmap ASCII 8×16 già nel runtime** (Terminus, OFL)
  campionato a 12 righe: nessun font TTF, quindi resa identica in headless e sulla gamba C. Il
  disegno è **esplicito** per scelta, così chi compone decide l'ordine con sprite e layer.
* **Attivazione con schermo**: la pagina diventa 80*8 × 25*12 pixel **nativi** dividendo per il
  render-scale (stessa regola di `render_cells`), quindi il target resta 640×300 anche a
  render-scale 2.
* **Selfcheck headless** `tests/gmb_gfx_textscreen_selfcheck.c` (227 righe, 82 check, CTest
  `gmb_gfx_textscreen_selfcheck`): geometria, penna/carta per cella (le celle già scritte non
  cambiano colore), `\r`/`\n`/TAB, a capo automatico a colonna 79, scroll automatico ed esplicito,
  clear, `cell()` fuori griglia, render su canvas 640×300 con pixel di penna solo dove c'è il
  glifo, idempotenza del render, modo spento che non scrive/non disegna ma conserva la griglia,
  ridimensionamento a 640×300 nativi.
* Gate A/B `cc` + `tools/sh/zcc` su `src/gmb_graphics_textscreen.c` (exit 0 entrambi);
  `check_file_size.sh --quiet` exit 0; CTest P7 5/5 verdi. La superficie dei layer **non** è stata
  toccata.

**Superficie BASIC del blocco 4 consegnata il 2026-11-30.** Un comando e otto letture, con la
stessa pipeline dei blocchi 2 e 3. `TEXTSCREEN` è un `TokenKind` in coda (`TextScreen`, più le
otto letture `TextScreenOn/Cols/Rows/X/Y/Char/Fg/Bg`) e il sottocomando si smista per `TokenKind`
con arità per forma (`ON`/`OFF`/`CLEAR`/`RENDER` 0 argomenti, `PEN`/`LOCATE` 2, `WRITE`/`SCROLL` 1):
niente forma qualificata, come `LAYER`. In `StdLib` il comando è un `RegisterCommand` e le letture
sono `NativeProcedureDefinition` con id nativi 3955–3962 e tipo **`DoubleType`** (la convenzione di
`SPRITEX`, che rende la conversione esplicita nelle assegnazioni IL); il bytecode emette `SysCall
TEXTSCREEN_ON … TEXTSCREEN_RENDER` (543–550) e il linker lega `TextScreenStmt`.

Il motore resta **uno**: `CGfxGraphicsService.TextScreenOpNative/TextScreenReadNative` parlano a
`gmb_gfx_textscreen_*` e le letture di cella passano tutte da `gmb_gfx_textscreen_cell()`. I tre
accessor `char/fg/bg` sono `static inline` in `include/gmb_graphics.h` con guardia propria: nessun
simbolo ABI nuovo, quindi gli host precompilati di IL/PCode li vedono senza ricostruire la dylib
(la sezione estensioni dell'header sta fuori dal guard principale, e una definizione ripetuta non
compila). Un rifiuto del motore (modo spento, `SCROLL` < 1, `RENDER` senza pagina) diventa
`ERR 5` catturabile — la PCodeVM lo incapsula con `RaiseBasicError` — mai un no-op; le letture
rendono `-1` fuori griglia. C99: sottocomandi 76–83 → syscall 543–550 con `gf_textscreen_*`
(il ramo `WRITE` chiama `gmb_gfx_textscreen_write` con la stringa già sullo stack); VM/C: gli otto
handler in `gmb_vm_core.c` più `gmb_bf_textscreen_read` nella tabella 3955–3962; IL: op
`TextScreenOp/TextScreenRead` nel runtime e nei processor. Registry rigenerato (`TokenKind` 2621,
`BuiltInFunction` 1186, C 2778).

Verifica: MiniTest `graphics/textscreen_parity.bas` con **32 valori** identici su `il == pcode ==
vmc == c99n` (`parity4 --gfx` → `PASS`), runner nativo `PASS=1 FAIL=0` con **`cc` e
`tools/sh/zcc`**, sample `graphics/TextScreen.bas` identico sulle quattro gambe, guida
`Guide/utente/TEXTSCREEN-Guida-Utente.md`. `docs/Migrazione-Engine1999.md` (text screen → ✔) e la
riga Graphics di `TODO.md` aggiornate. Nessun push; restano fuori gli hunk non committati delle
altre sessioni.

**Consegnato il 2026-11-28 (blocco 5: `PRINT USING`, `DESIGN`, `PEEK`/`POKE`).** Tre motori nuovi,
tutti nel runtime condiviso e verificati da un selfcheck headless; la superficie BASIC resta al
blocco dedicato (i file del registry sono in lavorazione altrove, e `@` non ha semantica
documentata nel repo).

* **`PRINT USING`** (`src/gmb_print_using.c`, 327 righe, contratto `include/gmb_print_using.h`):
  formattatore a **campi**, cosa diversa da `FORMAT`/.NET che sta in `src/gmb_format.c`. Campi:
  `###` (cifre intere), `.##` (decimali, arrotondamento all'ultima), `,` (migliaia), `+`/`-`
  iniziali e finali, `$$` (dollaro flottante), `**` (riempimento) e `**$`, `&`, `!`, `\ \`
  (larghezza fissa), `_` (escape). Il testo fra i campi è copiato; quando i campi finiscono il
  formato **riparte a capo** (ripetizione per riga); esauriti i valori si copia la coda letterale
  e ci si ferma al primo campo senza valore. Errori **espliciti**, mai stampe sbagliate in
  silenzio: tipo incoerente, `^^^^` (l'esponenziale si fa con `FORMAT`), formato non valido,
  buffer troppo piccolo; le cifre che non entrano producono `%` davanti al numero completo
  (overflow dichiarato, non troncamento). Con un segno **finale** il segno segue le cifre
  (`-5` con `###-` → `"  5-"`).
* **`DESIGN`** (`src/gmb_graphics_design.c`, 129 righe, API `include/gmb_graphics.h:385`): immagine
  definita da righe ASCII, una riga per riga di pixel. Caratteri = indici di palette in base 36
  (`0-9`, `A-Z`/`a-z`), `.` e spazio **trasparenti**; `\r` e `\n` finale tollerati; righe di
  larghezza disuguale, caratteri non validi, più di 256×256 o 4096 pixel = errore con messaggio
  (`gmb_gfx_design_error`), **mai** uno sprite a metà. Lo sprite entra da `gmb_gfx_sprite_def`,
  quindi disegno, collisione per pixel e gruppi valgono invariati (verificato sul canvas: i quattro
  pixel escono con i colori di palette 1..4).
* **`PEEK`/`POKE`** (`src/gmb_peek.c`, 31 righe, contratto `include/gmb_peek.h`): memoria
  **virtuale** di 64 KB di proprietà del programma, indirizzi 0..65535, byte mascherati 0..255,
  indirizzo fuori intervallo = `-1`. È una differenza **dichiarata** dal riferimento (non è la
  memoria video né quella del processo): con quattro gambe e processi diversi un indirizzo assoluto
  non esiste e sarebbe un crash in attesa.
* **Selfcheck headless**: `tests/gmb_print_using_selfcheck.c` (38 check: larghezza, arrotondamento,
  migliaia, dollaro/asterischi, segni, `%`, letterali, `&`/`!`/`\ \`, ripetizione, sei errori),
  `tests/gmb_gfx_design_selfcheck.c` (36 check: pixel e palette, trasparenze, base 36, CRLF, newline
  finale, cinque forme rifiutate, id invalido, disegno su canvas, gruppo) e
  `tests/gmb_peek_selfcheck.c` (23 check: estremi, mascheramento, fuori intervallo, fill). Registrati
  in CTest; i difetti trovati dai test sono stati corretti nel motore, non nei test: punto
  decimale senza cifre (`###.` stampava `3.0`), segno ripetuto con `###+` negativo, `!` su stringa
  vuota che non occupava la cella, `\n` finale contato come riga in `DESIGN`, e `**$` che non era
  riconosciuto come campo.
* Gate A/B `cc -Wall -Wextra` (zero warning) + `tools/sh/zcc` sui sei file nuovi (exit 0 entrambi);
  `check_file_size.sh --quiet` exit 0; CTest P7 7/7 verdi (i tre nuovi più layers, collisione,
  gruppi/path, text screen). La superficie dei layer **non** è stata toccata, e nemmeno
  `gmb_runtime.h`: il formattatore ha il suo header.

**Collegati al linguaggio il 2026-11-28 (C99Native, un MiniTest ognuno).**
`DESIGN id, righe$` entra come sottocomando grafico (sub 65) e chiama `gmb_gfx_design`, con
l'errore del motore portato su `gmb_raise_error` (riga BASIC, catturabile da `ON ERROR`);
`POKE indirizzo, valore` è lo statement `GMB_STMT_MEMORY_POKE` e `PEEK(addr)` la funzione a **un**
argomento su `gmb_peek` (la forma a due argomenti resta `NET.PEEK(handle, n)`, stringa). Fuori
area = errore runtime esplicito per `POKE`, `-1` per `PEEK`: mai un accesso silenzioso.

Le gambe **IL e PCode** invece le **eseguono** (2026-11-29), chiamando lo STESSO motore del
runtime condiviso (§0bis), quindi senza duplicare semantica:
`DESIGN id, righe$` → `DesignStmt` → `IlRuntime.Design` → `gmb_gfx_design` (libgmb_gfx; il
rifiuto del motore diventa un'eccezione BASIC catturabile, con il suo motivo);
`POKE indirizzo, valore` → `MemoryPokeStmt` → `IlRuntime.PokeMemory` → `gmb_poke` (libgmb_peek;
fuori area = errore catturabile); `PEEK(addr)` a **un** argomento numerico → `IlRuntime.PeekMemory`
→ `gmb_peek` (fuori area = -1). Restano invariati `PEEK(lista)` (primo elemento) e
`NET.PEEK(handle, n)` a due argomenti (peek di socket). Il ponte è P/Invoke (`NativePeek`,
`CGfxNative.Design`); `libgmb_peek` è la **stessa** sorgente della static (`src/gmb_peek.c`)
esposta come SHARED per il P/Invoke, come `gmb_pkg`/`gmb_grep`. `DESIGN`/`POKE` sono registrati
**per nome** (`RegisterCommandByName`, nessun TokenKind → nessun drift del registry) e
`DESIGN = …`/`POKE = …` restano assegnazioni. `@` resta non definito. MiniTest
`graphics/design.bas` e `memory/peek_poke.bas` verdi su C99Native (`cc` e `tools/sh/zcc`, A/B), su
IL/PCode e sulla **VM/C**; `check_file_size.sh --quiet` exit 0. La superficie dei layer **non** è stata toccata.

Anche la gamba **bytecode/VM-C** le **esegue** (2026-11-29): i rifiuti in
`gmb_bytecode/src/gmb_compiler.c` sono spariti e il chunk compiler emette le due syscall dell'enum
(`GMB_SC_MEMORY_POKE = 529`, `GMB_SC_DESIGN = 530`, valori in coda per non rinumerare i codici
esistenti; `gmb_syscall_codes.h` rigenerato da `tools/check_enum_ids --gen`). Gli handler stanno in
`native/gmb_vm_c/gmb_vm_core.c` (`vm_sys_memory_poke`, `vm_sys_design`) e chiamano lo STESSO motore
condiviso (`gmb_poke`, `gmb_gfx_design`); fuori area o righe non valide → `gmb_raise_basic_error(5, …)`,
quindi `TRY/CATCH` → `ON ERROR` → errore fatale, come `RaiseBasicError` di PCode e `Throw` di IL.
`PEEK(addr)` a un argomento numerico è nel builtin `gmb_bf_639` (`gmb_builtin.c`), che prima cadeva nel
reset del ramo collezioni e stampava **vuoto** (no-op silenzioso): ora restituisce il byte o `-1`.
Stesso esito sui due produttori di chunk (C# e `gmbchunk`): `[ 44 ] [ 7 ] [ -1 ] [ 3 ] caught done`
e `[ok] [caught-righe] [caught-char] [done]`, identici a C99Native.

**Consegnato il 2026-12-01 (blocco 5: superficie BASIC a quattro gambe).** Con `DESIGN` e
`PEEK`/`POKE` già a parità, il pezzo mancante era `PRINT USING` su IL/PCode/VM-C. Il formato è un
**espressione** (`PrintStmt.Using` in `Ast/Console.cs`, riconosciuta dal parser condiviso in
`Parser.Stmt.Graphics.cs`) e i valori sono gli argomenti di `PRINT`, quindi `print_hold` e newline
restano quelli esistenti; le regole dei campi non sono state copiate: la nuova libreria **pura**
`libgmb_print_using` è lo *stesso* sorgente del runtime (`src/gmb_print_using.c`, compilata con
`-DGMB_PRINT_USING_NO_STMT`; target CMake dedicato, gruppi in `tools/sh/libs_groups.sh`) e IL la
raggiunge con `IlRuntime.PrintUsing` → `NativePrintUsing` (P/Invoke), PCode con la syscall
`PRINT_USING = 551` che lascia la **stringa formattata** sullo stack per gli opcode di `PRINT`
(`OP_PRINT_LINE`, oppure `OP_PRINT_VALUE` + `OP_PRINT_FLUSH` con `;` finale), VM/C con la stessa
syscall (`GMB_SC_PRINT_USING`, handler `vm_sys_print_using` → `gmb_print_using_stmt`). Il rifiuto
del motore (tipo incoerente, `^^^^`, formato non valido) diventa l'errore BASIC catturabile del
motore su tutte e quattro le gambe: nessuna stampa senza formato, e il messaggio è lo stesso
(`PRINT USING: …`).

Verifica: MiniTest `strings/print_using.bas` identico su `il == pcode == vmc == c99n`
(`parity4 --gfx` → `PASS`, 17 righe) e verde con **`cc` e `tools/sh/zcc`** (`PASS=1 FAIL=0`);
`parity4 --gfx` → `PASS` anche per `graphics/design.bas`, `memory/peek_poke.bas` e per il sample
`graphics/PrintUsingDemo.bas` (16 righe, identiche sulle quattro gambe); `check_file_size.sh --quiet`
exit 0. Guida `Guide/utente/PRINT-USING-Guida-Utente.md`, `docs/Migrazione-Engine1999.md` (le tre
righe a ✔) e la riga Graphics di `TODO.md` aggiornate.

**Consegnato il 2026-11-29 (blocco 6, `S` e `A` di `DRAW`).** Il turtle condiviso
(`src/gmb_graphics_primitive.c`) ha i due comandi che mancavano al nucleo, e con essi un solo punto
in cui si applicano scala e rotazione (`draw_step`), usato da `U/D/L/R/E/F/G/H` e dal passo
relativo `M<+dx,-dy>`.

| Pezzo | Dove | Verifica |
|---|---|---|
| `S<n>` scala in quarti (`S4` = ×1, default; `S2` = metà, `S8` = doppio; 0..255) | `gmb_graphics_primitive.c` (`g_draw_scale`, `draw_step`) | selfcheck: 10 → 5 px con `S2`, 10 → 20 px con `S8`, arrotondamento (5 × 2/4 = 2,5 → 3, non troncamento) |
| `A<n>` rotazione a quarti di giro **orari** (y verso il basso: `A1` porta `R` in basso), 0..3, `A0` riporta dritto; vale anche per le diagonali | stesso file (`g_draw_angle`) | selfcheck: `A1R10`, `A2U10`, `A3D10`, `A1E10` sui pixel attesi; `A0` che torna a destra |
| stato **fra** una `DRAW` e l'altra (nel riferimento il turtle continua da riga a riga); il salto assoluto `M x,y` **ignora** scala e angolo e non scrive (invariato) | `g_draw_scale`/`g_draw_angle` statici del modulo | selfcheck §8: `S8A1M200,150` poi `R10` → 20 px in giù, nessuna riga orizzontale |
| **fix VM/C**: `DRAW` non disegnava NIENTE | `native/gmb_vm_c/gmb_vm_core.c`: la riga `{ 220, vm_sys_delegate_console }` stava nel blocco 210-228 e, essendo la tabella a **primo match**, inghiottiva `GMB_SC_DRAW`; ora `{ GMB_SC_DRAW, vm_sys_draw }` chiama il turtle condiviso | `parity4 --gfx` su `DRAW "R5"`/`"U5"`: prima `0 0 0 0`, ora identico a c99n; MiniTest c99n == vmc |
| MiniTest è selfcheck headless, nessun TokenKind né superficie BASIC nuovi (`DRAW` esiste già su tutte e quattro le gambe e la stringa arriva intatta al runtime) | `shared/minitests/graphics/draw_scale_angle_perleg.bas`, `tests/gmb_gfx_draw_selfcheck.c` | runner nativo: PASS `15|0|15|0|15|0|15|15|15|0`; selfcheck **27 check / 0 fail**; gate A/B `cc`+`zcc` sui due file, zero warning; `check_file_size.sh --quiet` exit 0 |

**Divergenza CHIUSA il 2026-11-29.** Il turtle **managed** delle gambe IL/PCode
(`GMBasicSharp/common/CommonGraphics/Graphics/Internals.cs`, `DrawInternal`) era una seconda
implementazione: lì `S` era la *grossezza della penna* e `A` non esisteva. Ora `DrawInternal`
chiama il runtime condiviso via `GfxDrawNative` (`Graphics/GfxDrawNative.cs`, `[DllImport("gmb_gfx")]`
`gmb_gfx_draw`) e rilegge il cursore dal runtime (`gmb_gfx_get_cursor_x/y`), quindi IL e PCode
disegnano con lo STESSO turtle di C99Native e VM/C: `parity4 --gfx` dà
`15|0|15|0|15|0|15|15|15|0` su **tutte e quattro** le gambe. È il caso d'uso di §0bis: si toglie la
copia, non si aggiungono `S`/`A` a una seconda implementazione.

Il MiniTest resta `_perleg` e resta fuori dal cross-leg in-process di `MiniTestsParityTests`, ma
per un motivo diverso e già noto (`design_index_zero.bas`): legge i **pixel** con `GRAPHICS.POINT`,
e lì la gamba IL, senza `--gfx`, non ha un motore grafico che drena le operazioni (accoda e legge
zeri). Il gate è `parity4 --gfx`.

**`X<var$>` consegnato il 2026-11-29 (blocco 6).** Il runtime condiviso non vede le variabili, e
la scelta è stata quella dichiarata dal piano: un **hook di risoluzione registrato dalla gamba**
(`gmb_gfx_draw_set_var_fn(void* ctx, const char* name, char* out, int cap)`, lo stampo di
`gmb_eval_env_get_fn`), non una tabella costruita nel turtle. Il motore resta **uno**
(`gmb_gfx_draw`) e senza hook registrato (C99Native e VM/C della riga di comando, chiunque altro)
la DRAW continua a funzionare; solo `X` chiede il risolutore. La superficie è una **STRING
GLOBALE** del programma, identica sulle quattro gambe: il chunk trasporta solo `global_names` e
le locali non hanno nome a runtime né in C99 né in IL — è il limite dichiarato nella guida
(`Guide/utente/DRAW-Guida-Utente.md`). Gli errori di `X` non sono mai muti: `gmb_gfx_draw_error()`
li restituisce e ogni gamba li traduce nel proprio errore BASIC catturabile. L'esecutore è
**ricorsivo** (`draw_exec`, max 4 livelli) con lo stato del turtle (`x,y,colore,penna`) passato
per riferimento; `g_scale`/`g_angle` restano stato di modulo. Verifica: selfcheck
`P7-DRAW ok=32 fail=0`, MiniTest `graphics/draw_x_var.bas` (`15|0|15|15|15|15`) e
`graphics/draw_scale_angle_perleg.bas`, sample `shared/samples/graphics/DrawTurtle.bas`,
`parity4 --gfx` **PASS** (`il == pcode == vmc == c99n`) su MiniTest e sample.

**Consegnato il 2026-11-29 (blocco 7, motore: UI dichiarativa).** Una descrizione YAML diventa i
controlli del form **esistente**: nessun secondo modello di widget, quindi stile, tema, layout, INTO e
handle restano quelli di sempre.

| Pezzo | Dove | Verifica |
|---|---|---|
| Descrizione → controlli: `text/string` → textbox, `int/number/float` → spinner (min/max/step), `checkbox`, `toggle`, `combo/dropdown/select`, `list`, `radio`, `grid/table`, `progress`; larghezza/altezza dichiarate o default del tipo (dichiarati, non nascosti) | `src/gmb_form_decl.c` (nuovo, 372 righe) + `include/gmb_form_decl.h` | `P7-FORM-DECL` |
| Valori di proprietà del descrittore (`gmb_form_decl_t`): `double` + buffer di testo legati ai widget, getter/setter per nome, handle per nome | stesso file | selfcheck §2 |
| Descrizione sbagliata = **rifiuto per intero** con messaggio (tipo sconosciuto, nome mancante o duplicato, `items`/`columns` assenti, `max < min`): validazione di TUTTI i campi prima di registrare il primo controllo | stesso file (`validate`) | selfcheck §4 (5 forme rifiutate, zero controlli registrati) |
| Parser: `gmb_yaml_parse` + `gmb_yaml_form_config_from_node` (già esistenti, invariati); accetta il form in radice o dentro un unico nodo (`form:`) | `src/gmb_tui_yaml.c` (non toccato) | selfcheck §3 |
| Selfcheck headless, 47 check, registrato in CTest come `gmb_form_decl_selfcheck` | `tests/gmb_form_decl_selfcheck.c` | `P7-FORM-DECL ok=47 fail=0`, exit 0, `ctest -R gmb_form_decl_selfcheck` Passed |

**Scelte dichiarate.** (a) Le clausole di validazione del campo (`max_len`, `min_len`, `case`,
`allowed`, `mask`, `format`, `decimals`, `century`, `frozen`, `multi_select`, `searchable`) **restano
nella descrizione** e si leggono da `gmb_form_decl_config()`: il blocco costruisce controlli, non un
secondo validatore d'ingresso accanto a quello dei widget. (b) La finestra è descritta e leggibile ma
**non** ridimensiona la pagina: la dimensione ha un'unica sede (`gmb_window_resize`) e chi chiama
decide; un builder che ridimensionasse il foglio come effetto collaterale sarebbe un secondo
proprietario del layout. (c) Le liste sono **sequenze a blocchi**: il parser del repo non legge i
flussi `[a, b]`, quindi un flusso vale zero voci e combo/list/radio lo rifiutano con il messaggio su
`items` mancanti, mai una lista vuota in silenzio. (d) Il widget registrato dipende dal modo: in
grafica è del registry form, in testo del registry TUI (dispatch polimorfico già esistente) — il
selfcheck verifica l'handle contro `gmb_control_last_handle()`, che vale su entrambi.

Gate A/B `cc` + `tools/sh/zcc` sui due file nuovi (exit 0 entrambi, zero warning dai file nuovi: i
soli warning sono i `-Wcomment` già presenti in `gmb_runtime.h`/`gmb_network.h`);
`check_file_size.sh --quiet` exit 0. Nessuna riga dei file dei blocchi 1–6 è stata toccata: il lavoro
non committato delle altre sessioni resta intatto (modifiche solo additive, nessun commit).

**Superficie BASIC del blocco 7 consegnata il 2026-12-01.** Il linguaggio dichiarativo sta sopra il
motore **senza** un secondo modello di widget: `FORMDECL LOAD yaml$` costruisce i controlli del form
esistente, `FORMDECL SET nome$, v` / `FORMDECL PUT nome$, s$` scrivono i valori legati ai widget
e `FORMDECL CLEAR` azzera il form e dimentica la descrizione; le letture sono funzioni del namespace
`FORMDECL`: `COUNT()`, `NAME(i)`, `TYPE(i)`, `HANDLE(nome$)`, `FIND(nome$)`, `VALUE(nome$)`,
`TEXT(nome$)`.

| Gamba | Cablaggio |
|---|---|
| Chiave + registry | `TokenKind.FormDecl` + sette letture in coda (`FormDeclCount..FormDeclText`), keyword `FORMDECL`; `gmb_ns.h` allineato (senza, `FORMDECL.COUNT` era «funzione non definita»); derivati rigenerati con `tools/registry-export/update.sh` (idempotente: TokenKind 2629, BuiltInFunction 1186, C 2795) |
| Parser condiviso (C) | `gmb_parser_stmt_net.c` ramo `GMB_TOK_FormDecl` (sotto-codici 84..87), `gmb_parser_statements.c` nel gate `gfx_cmd`; letture via `gmb_ns_lookup` |
| Emitter C99 | `gmb_c99_emit.c` `st_gfx` 84..87 (motore condiviso, rifiuto → `gmb_raise_error(5, gmb_form_decl_error())`), `gmb_c99_emit_builtin.c` sette `gf_formdecl_*` nella `GF_TBL`, `#include "gmb_form_decl.h"` nel prologo |
| VM/C | syscall `FORMDECL_LOAD..CLEAR = 552..555` (`gmb_syscall_codes.h`, `gmb_compiler.c`), quattro handler in `gmb_vm_core.c`, `gmb_bf_formdecl_read` per i builtin 3963..3969 |
| IL | `EmitFormDeclStmt` → `IlRuntime.FormDeclOp(op, a, b, v)` → `CGfxGraphicsService.FormDeclOpNative` (P/Invoke), letture `FormDeclCount/Name/Type/Handle/Find/Value/Text` |
| PCode | un `case` per syscall (con `RaiseBasicError`) e sette entry `BuiltInFunction.FORMDECL*` |

**Semantica dichiarata.** Una sola descrizione viva per processo: i widget sono legati ai suoi buffer,
quindi una seconda `LOAD` senza `CLEAR` è un **errore** (mai una riscrittura silenziosa sotto i
controlli). `CLEAR` chiama `gmb_form_reset()`: azzera anche i controlli imperativi del form corrente,
e il messaggio della guida lo dice. Le **letture** non sollevano mai (descrizione assente, indice o nome
ignoto rendono −1, o `""` per le testuali); le **scritture** e `LOAD` sollevano `ERR 5` catturabile con
il messaggio del motore. Gli handle sono quelli del registry form: sono la chiave per usare la
superficie imperativa (`CONTROL SET`, eventi) sui controlli nati dalla descrizione.

**Due ostacoli d'ambiente trovati e chiusi, non aggirati.** (a) Il modulo non era nel dylib
`libgmb_gfx`: nessun oggetto del dylib lo referenzia, quindi la static non lo trascinava e IL/PCode
morivano con «entry point not found» — ora `src/gmb_form_decl.c` è elencato in `add_library(gmb_gfx …)`
e le 13 funzioni `gmb_form_decl_*` sono in `shared/runtime-abi/gmb_gfx.symbols`. (b) La cache utente
(`~/.gmbasic/libs/<rid>/libgmb_gfx.dylib`) era più vecchia del build: rinfrescata la copia di
sviluppo, come fa `GmbRefreshCacheLibs.cmake` per le lib linkate.

Verifica: MiniTest `tui/form_decl_parity.bas` con `parity4 --gfx` → **PASS** (`il == pcode == vmc ==
c99n`, 1 riga) e runner nativo **PASS=1 FAIL=0** con `cc` e `tools/sh/zcc`; sample
`Controls/FormDeclare.bas` **PASS** sulle quattro gambe (12 righe); selfcheck del motore esteso alle
funzioni live (`P7-FORM-DECL ok=68 fail=0`, CTest verde); guida
`Guide/utente/FORMDECL-Guida-Utente.md`; `docs/Migrazione-Engine1999.md` (UI dichiarativa → ✔) e la
riga Graphics di `TODO.md` aggiornate. Nessun push; restano fuori gli hunk non committati delle altre
sessioni.

**Blocco 9 — superficie BASIC di `INPUT` a campi — CONSEGNATO il 2026-12-02** (additivo: nessun pixel
cambia). Il motore dei campi esisteva dal primo giorno del TUI (`gmb_tui_inputmanager.c`: `text`,
`masked`, `currency`, `date`), ma i due tipi tipizzati **non erano raggiungibili** né dalla console né da
un test: `@GET`/`READ` con campi attivi parcheggiano e diventano `TAG: interactive`. La superficie scelta
è il namespace **`FIELD`** (keyword già registrata, risolta per stringa come `JSON`/`WORLD`), con cinque
letture **pure e deterministiche**: `FIELD.TEXT(testo$, ammessi$, minlen, maxlen)`,
`FIELD.MASK(testo$, maschera$)`, `FIELD.MONEY(testo$, decimali)`, `FIELD.DATE(testo$, secolo)`,
`FIELD.ERROR()`. **Motore unico** (§0bis): `gmb_input_rules_text/mask/money/date/error` in
`src/gmb_tui_inputmanager.c` (contratto `include/gmb_input_field.h`), compilato sia in `gmb_runtime` sia
nel dylib `gmb_gfx`; e **collegamento** sul campo vero: `gmb_read.c` ora riconosce `TYPE "masked"`
(maschera da `PICTURE`) e `TYPE "currency"` (decimali da `PICTURE`, vuoto = 2) e convalida/normalizza il
testo **alla conferma** (ENTER/TAB) prima di `VALID` — un testo fuori regola non conferma e il motivo
resta nel campo. Rifiuto = `""` (mai un esito muto), motivo in `FIELD.ERROR()`. Sulle quattro gambe:
emitter `gf_field_*` in `gmb_c99_emit_builtin.c` + tabella `GF_TBL`, builtin 3970..3974
(`gmb_bf_field_read`), `IlRuntime.FieldText…FieldError` (P/Invoke a `gmb_input_rules_*`, helper
`FormDeclStr`) e casi PCode `BuiltInFunction.FIELDTEXT…FIELDERROR`. **Misure**: selfcheck
`P7-INPUT-FIELD ok=56 fail=0`; MiniTest `shared/minitests/tui/input_field_parity.bas` con
`parity4 --gfx` → **PASS** (`il == pcode == vmc == c99n`) e suite cross-leg in-process superata;
sample `shared/samples/Controls/InputFields.bas` → **PASS** quattro gambe; A/B C nativo `PASS=1 FAIL=0`
sia con `cc` sia con `tools/sh/zcc`. Guida `Guide/utente/INPUT-CAMPI-Guida-Utente.md`. Sigle ABI
`gmb_input_rules_*` in `shared/runtime-abi/gmb_gfx.symbols` (402/402).

**Blocco 8 — superficie BASIC dei layer — CONSEGNATO il 2026-11-29** (modifiche solo additive sui file
che avevano già lavoro non committato di altre sessioni; nessun commit). Il motore del blocco 1 non è
stato toccato: `include/gmb_graphics_layers.h` (`gmb_layers_create/free/set/get/clear/set_priority/
priority/set_palette_entry/set_backdrop/blit_page/reset/count/width/height`). Il blocco è stato **solo
cablaggio** su quattro gambe, con `LAYER` come **TokenKind** (`GMB_TOK_Layer` in coda; `GMB_TOK_COUNT`
2761 → 2762) e non come soft keyword alla `DESIGN`: la chiave di dispatch resta il TokenKind (§0bis).

*Forme consegnate.* Comandi, senza parentesi: `LAYER CREATE kind, w, h INTO id` · `LAYER FREE id` ·
`LAYER PRIORITY id, p` · `LAYER CLEAR id, indice` · `LAYER SET id, x, y, indice` ·
`LAYER GET id, x, y INTO indice` · `LAYER BLIT` · `LAYER PALETTE id, indice, rgb`. Le due forme che
producono un valore (`CREATE`, `GET`) **richiedono** `INTO`; su tutte le altre `INTO` è un errore di
compilazione (una clausola accettata e ignorata sarebbe un comando muto). `LAYER GET` legge l'**indice**
di palette, non il colore: è la differenza dichiarata con `CANVAS GET`. Errori sempre espliciti e
catturabili: id ignoto, coordinate fuori dal layer, indice fuori 0..255, `BLIT` senza pagina attiva;
l'alpha di `rgb` è invece **ignorato** dal motore (bit oltre `0xFFFFFF` mascherati), e il messaggio lo
dice.

**Blocco 8bis — letture e operazioni globali — CONSEGNATO il 2026-11-30.** Chiude la superficie che il
blocco 8 aveva lasciato fuori, senza toccare il motore (`gmb_layers_*` già esponeva tutto): comandi
`LAYER BACKDROP rgb` (syscall 541 → `gmb_layers_set_backdrop`, `rgb` fuori 0..0xFFFFFF = errore
catturabile) e `LAYER RESET` (syscall 542 → `gmb_layers_reset`: libera tutti i layer, backdrop nero,
contatore id da capo), e le **funzioni qualificate** `LAYER.GET(id, x, y)`, `LAYER.PRIORITY(id)`,
`LAYER.COUNT()`, `LAYER.WIDTH(id)`, `LAYER.HEIGHT(id)` — TokenKind nuovi in coda
(`GMB_TOK_LayerGet..LayerHeight`, `GMB_TOK_COUNT` 2762 → 2767), namespace `LAYER` registrato in StdLib,
`BuiltInFunction` 3943..3947 con handler `gmb_bf_layer_read` in VM/C, IL via `IlRuntime.LayerRead` e
PCode via il registry dei builtin, C99 con emitter dedicati su `gmb_graphics.h` (che ora include
`gmb_graphics_layers.h`, così il codice generato vede i prototipi). **Canone unico, deciso dopo il blocco 8bis: leggere rende −1, scrivere è un errore.** Le cinque
funzioni e il comando `LAYER GET … INTO` rendono −1 per handle ignoto o coordinate fuori dal layer,
esattamente come `CANVAS GET`/`CANVAS WIDTH`; i comandi che scrivono (`CREATE`, `FREE`, `PRIORITY`,
`CLEAR`, `SET`, `PALETTE`, `BLIT`, `BACKDROP`) sollevano e restano catturabili. Prima
dell'unificazione `LAYER GET … INTO` sollevava come gli altri comandi: la stessa operazione aveva
due esiti a seconda della forma. Scartata l'ipotesi opposta (letture che sollevano):
contraddirebbe `CANVAS WIDTH`, renderebbe inesprimibile il guardiano `IF LAYER.WIDTH(id) <= 0` e in
C99 richiederebbe un raise dentro un'espressione. Derivati
rigenerati con `tools/registry-export/update.sh` (idempotente) e `gmb_ns.h` allineato. Verifica:
MiniTest `graphics/layer_surface.bas` esteso (EXPECT
`...|w= 4  h= 3  pri= 7  gx= 3  goob=-1  cnt= 1  gb=-1  bd= ok badbd=caught rst= 0  rw=-1`),
sample `LayerSurface.bas` esteso, `parity4 --gfx` **PASS** (`il == pcode == vmc == c99n`) su MiniTest e
sample, A/B `cc` + `zcc`.

| Gamba | File toccati | Forma del cablaggio |
|---|---|---|
| Chiave + registry | `frontend/include/gmb_tokenkind.h`, `GMBasicSharp/common/Ast/TokenKind.cs`, `frontend/src/gmb_lexer.c`, `common/Lexer/Lexer.Keywords.cs` | `GMB_TOK_Layer`/`TokenKind.Layer` in coda; keyword `LAYER`; `surface.csv` rigenerato (`command,,LAYER,Layer`) |
| Parser condiviso (C) | `frontend/src/parser/gmb_parser_stmt_net.c` (+ `gmb_parser_statements.c`) | ramo `GMB_TOK_Layer`: sotto-parola → `net_sub` 66..73, `INTO` su `CREATE`/`GET` |
| Emitter C99 | `native/gmb_c99native/src/gmb_c99_emit.c` (`st_gfx`, dopo `case 65`) | un `case` per sotto-codice → `gmb_layers_*`; `CREATE`/`GET` scrivono il target; rifiuto → `gmb_raise_error(5, …)` |
| VM/C | `native/gmb_bytecode/src/gmb_compiler.c` (`GMB_STMT_GFX`), `common/Compiler/SysCalls.cs`, `native/gmb_vm_c/gmb_syscall_codes.h`, `native/gmb_vm_c/gmb_vm_core.c` | `LAYER_CREATE..LAYER_PALETTE = 533..540` (531/532 sono `SCENE_LOAD`/`SCENE_LOAD_OBJ`), 8 handler `vm_sys_layer_*` + tabella |
| AST + parser C# | `common/Ast/Layer.cs` (nuovo), `common/Parser/Parser.Stmt.Graphics.cs`, `common/StdLib/StdLib.Graphics.cs` | `LayerStmt(Sub, Args, Into, Token)`; `DispatchLayerStatement` con arità per forma e regola `INTO`; `RegisterCommand(TokenKind.Layer, …)` |
| Linker C# | `common/Linker/Linker.Binding.cs`, `Linker.Resolver.cs` | `case LayerStmt` in entrambi; `Into` bindato con `EnsureImplicitTarget` (stampo `CANVAS`) |
| Chunk C# | `common/Compiler/Compiler.Layer.cs` (nuovo), `compiler/Compiler.Statements.cs` | un syscall per operazione, arità = numero di argomenti, poi `AssignVariable` sul target |
| IL | `Partial/IlProgramCompiler.Statements.Graphics.cs`, `TypeSystem.RuntimeMethods.cs`, `IlRuntime.cs`, `BRT/Services/CGfxGraphicsService.cs` | `EmitLayerStmt` → `IlRuntime.LayerOp(op, a0..a4)` → `LayerOpNative` → P/Invoke sulle 8 `gmb_layers_*` (§0bis: nessuna copia managed); rifiuto → `BasicException` catturabile |
| PCode | `PCodeProcessor.Syscalls.cs` | un `case` per `SysCall.LAYER_*`: pop, `IlRuntime.LayerOp`, `RaiseBasicError` sul rifiuto |
| Prove | `shared/minitests/graphics/layer_surface.bas`, `shared/samples/graphics/LayerSurface.bas`, `Guide/utente/LAYER-Guida-Utente.md` | MiniTest `' EXPECT: a= 1  b= 2  bg= 2  px= 3  oob=-1 pal= ok badpal=caught free= ok again=caught blit=caught` (l'`oob=-1` è il canone unificato dal blocco 8bis: `LAYER GET … INTO` è una lettura); sample che usa tutte le forme; guida con sintassi, parametri, errori e differenza con `CANVAS` |

**Verifica eseguita (misurata).** `GMB_MINI_ONLY="graphics/layer_surface.bas"
tools/sh/test_minitests_c99native` → **PASS=1 FAIL=0**; `tools/sh/parity4` → **PASS** su MiniTest e sample
con `OK il == c99n`, `OK pcode == c99n`, `OK vmc == c99n` (quattro gambe, stesso output, `EXIT=0`); gate
A/B sul C generato con **`cc`** (`CC_ARG=cc gmb_c99native_run.sh`) e **`tools/sh/zcc`** (default), entrambi
`exit 0` e stesso output; `tools/registry-export/update.sh` **verde e idempotente** (rigenera
`surface.csv`, `canonical/coverage`, `gmb_registry.gen.h`; il gate enum passa dopo l'aggiornamento di
`GMB_TOK_COUNT`); `check_enum_ids.bas --check` → `OK: gmb_syscall_codes.h in sync ( 523 syscall)`;
`tools/sh/check_file_size.sh --quiet` → exit 0.

**Nota di igiene.** Due hunk non compilabili di altre sessioni, trovati sul percorso, sono stati
**riparati al minimo** con backup (non riscritti): `is_str_t` non dichiarato in un ramo `CASE
<espressione>` di `gmb_c99_emit.c` (sostituito con il test `et == TY_STR`, tolta una riga morta) e
`CaseComparison { Left, Right }` in `IlProgramCompiler.ArrayOps.cs` (il tipo espone `(Operator, Value)`:
il ramo `a IS <tipo>` usa ora `Value` e il soggetto della clausola, come il ramo `CaseTypePattern` sopra).
Il sample **non apre una finestra**: gira identico headless su quattro gambe e mostra il contratto di
`LAYER BLIT` senza pagina (errore atteso e catturato); con una `SCREEN` attiva il `BLIT` compone.

**Blocco 2 — superficie BASIC della collisione per pixel — CONSEGNATO il 2026-11-30.** Il motore c'era
(blocco 2 del 2026-11-28, `gmb_gfx_collide_pixels`): mancava il linguaggio. È una **funzione** del
namespace `GRAPHICS`, `COLLIDEPIXELS(id1, id2)` → `-1`/`0` con la stessa convenzione di `COLLIDE`
(`0` anche per sprite spento o id ignoto) e due argomenti obbligatori: la forma a un argomento resta
`COLLIDE(id)`. Il calcolo è **uno** (`gmb_gfx_collide_pixels`, §0bis): nessuna copia nei backend.

| Gamba | Cablaggio |
|---|---|
| Chiave + registry | `TokenKind.CollidePixels` / `GMB_TOK_CollidePixels` in coda, `BuiltInFunction.COLLIDEPIXELS = 3948`, registrazione in `StdLib.Graphics.cs`; derivati rigenerati (`gmb_ns_lookup.h`, `gmb_fn_lookup.h`, `gmb_builtin_codes.h`, `gmb_ns_types.h`, `surface.csv`, canonical/coverage) |
| IL | `IlProgramCompiler.Builtins` → `EmitSpriteCollideCall(pixels: true)` → `IlRuntime.SpriteCollidePixels` → `IGraphicsService.SpriteCollidePixels` → P/Invoke `gmb_gfx_collide_pixels` |
| PCode | `PCodeProcessor.Builtins[COLLIDEPIXELS]` → `PCodeGraphics.CollidePixels` (motore C) |
| VM/C | `gmb_bf_collidepixels` (3948) in `gmb_builtin.c`, riga nella tabella di `gmb_builtin_ext.c` |
| C99 | `gf_collidepixels` in `gmb_c99_emit_builtin.c` → chiamata diretta alla funzione del runtime |

**Canone esplicito, mai silenzioso.** I motori che non hanno i pixel (modello headless
`NullGraphicsService`, vecchio motore SDL gestito, PCode senza motore) sollevano un **errore BASIC
catturabile** — `BasicException(ErrorCode.IllegalFunctionCall)`, cioè **ERR 5** con il canone dei
comandi `LAYER`, instradato da `RaiseBasicError` sulla PCodeVM — invece di restituire l'AABB, che
sarebbe una risposta sbagliata in silenzio (§0bis), e mai una `NotSupportedException` .NET che
`ON ERROR` non può prendere. Misura: su IL headless senza `--gfx` il programma con `ON ERROR RESUME
NEXT` vede `ERR.Number = 5` e **continua**; senza handler esce `[RUN] BasicException: … in Main
(riga 7)`, nessuno stack .NET. Il motore C è il default delle gambe managed
(`CGfxGraphicsService`), quindi lì la funzione risponde davvero.

**Prove.** Due fixture nuove 4×4 a metà opaca complementare (`shared/samples/Fixtures/sprite_half_l.png`
e `sprite_half_r.png`): alla stessa posizione `COLLIDE = -1` ma `COLLIDEPIXELS = 0`, a `-1` px `-1`,
sprite spento `0`. MiniTest `graphics/collide_pixels_parity.bas` → `parity4 --gfx` **PASS**
(`il == pcode == vmc == c99n`); A/B `cc` + `tools/sh/zcc` sullo stesso MiniTest (stesso output);
`check_file_size.sh --quiet` exit 0. Sample `shared/samples/graphics/CollidePixels.bas` (scansione da
14 a 8, valori raccolti a schermo e stampati dopo `SCREEN 0`) **PASS** sulle quattro gambe. Guida
`Guide/utente/COLLIDEPIXELS-Guida-Utente.md`.

**Fuori da P7 dopo l'audit**: `JSON` (già completo, 9 procedure), screenshot composto (chiuso dal
blocco 1), sotto-scroll del tilemap (già pixel-exact; il clamp 0..15 resta una scelta del chiamante,
non un gap). Il blocco 1 resta consegnato e congelato: nessuna sua riga va estesa prima del blocco 8.

### P8 — Tooling (6–9 gg) — **chiuso il 2026-11-29** (gltfdump + caricatore mesh consegnati)

Consegnato e verificato subito sugli asset e sui sample 3D esistenti:

* **`tools/basic/obj2gmbscene.bas`** — OBJ → documento `gmb-3d` v1 `kind:"mesh"` con geometria **piatta**
  (`vertices`: 5 numeri per vertice, `tris`: 3 indici per triangolo, `counts` con oggetti/vertici/
  triangoli/poligoni) così che la forma si controlli indice per indice. `--check FILE` verifica busta,
  coerenza `counts` ↔ lunghezza reale degli array e indici dentro `0..vertices-1`; `--selftest`
  converte un quad scritto in casa (4 vertici / 2 triangoli / 1 poligono, `--check` verde).
  Fixture `shared/samples/3d/models/cube.obj` → `cube.gmbscene`: 8 posizioni, 4 UV, 6 quad →
  **20 vertici unici**, 12 triangoli, 6 poligoni (un vertice è un angolo `v/vt`, non una posizione).
  `--check` resta il controllo della **forma**; il caricamento lo prova il runtime (vedi sotto).
* **`SCENE LOAD "file" [, o]`** — comando nuovo (M-MESH): parsing, validazione e accodamento
  atomico in un solo punto C (`src/gmb_3d_mesh_io.c`, §0bis), che copre i tre formati scelti dal
  contentuto — **OBJ** (facce `v`, `v/vt`, `v//vn`, `v/vt/vn`, indici negativi relativi, ventaglio
  dei poligoni, `vn`/materiali ignorati), documento **`gmb-3d` `kind:\"mesh"`** (lo stesso che
  scrive `obj2gmbscene.bas`), **GLB** e **`.gltf`** (buffer dal BIN, da `data:` base64 o da file
  affiancati; nodi con matrice/TRS; accessor `POSITION`/`NORMAL`/`TEXCOORD_0`/`indices`
  anche `normalized`, primitive `mode` 4/5/6; materiali `baseColorFactor` e
  `baseColorTexture` PNG). **Scelta: una texture per MATERIALE, dentro un solo oggetto.** Ogni
  immagine distinta del documento prende uno slot del banco (8, condivisi con `SCENE TEXTURE`) e
  ogni triangolo ne ricorda lo slot (`tri_tex`, un byte per triangolo nella geometria); il disegno
  raggruppa i run per (slot, luce) e riaggancia la texture senza spezzare l'oggetto. Così
  trasformazione, tinta, flag, LOD, istanze e culling restano uno per modello, come li vede il
  programma con `SCENE OBJECT`/`OBJPOS`: la strada alternativa (un oggetto per materiale) avrebbe
  moltiplicato gli oggetti esposti a BASIC, tutti da posizionare a mano, e si è scartata. Con una
  sola immagine si resta nella texture dell'oggetto (byte identici a prima); i materiali senza
  texture usano la palette 16x1, che nei modelli misti convive con le immagini; se gli slot liberi
  non bastano il caricatore si ferma PRIMA di accodare (errore esplicito, scena intatta). La geometria si aggiunge all'oggetto corrente o a
  `o`; un file rotto (o inesistente) è un **errore BASIC catturabile da `TRY`** che lascia la scena
  intatta (rollback). Wiring: TokenKind `GMB_TOK_SceneLoad`, syscall **531**/**532**
  (`SCENE_LOAD`/`SCENE_LOAD_OBJ`), stesse quattro gambe.
* **P8/TEX-SHARE — il banco si condivide fra caricamenti (2026-12-06).** Un'immagine occupa
  **uno** slot anche se la citano più cose: due `SCENE LOAD` dello stesso modello, due modelli
  che puntano allo stesso PNG e un `SCENE TEXTURE n, "x.png"` seguito da un modello sulla stessa
  immagine finiscono sullo stesso slot, perché ogni slot del banco ricorda la propria **chiave**
  (il percorso canonico del file; per le immagini dentro il GLB, l'hash FNV-1a dei pixel). Il
  caricatore interroga il banco **prima di decodificare**: la seconda copia di un PNG non costa
  né memoria né slot (dentro il GLB la decodifica resta, ma lo slot è uno). Il conto degli slot
  necessari guarda solo le immagini nuove, quindi un `SCENE LOAD` riesce quando le immagini sono
  già in scena; l'installazione avviene prima della geometria e un errore libera gli slot presi
  (rollback). Lettura nuova **`SCENE.TEXSLOTS()`** (`gmb_scene_texslots`, FFI in
  `shared/include/scene.inc`, nessun TokenKind: è una lettura) dice quanti slot restano liberi
  (0..8). La palette di un modello misto resta per caricamento: è una tabella di colori, non
  un'immagine. MiniTest `shared/minitests/3d/scene_texture_shared.bas` (invariante: il secondo
  LOAD costa **0** slot; il banco non si svuota con `SCENE RESET`, quindi sull'IL il primo può
  trovare l'immagine già dentro), sample `shared/samples/3d/TextureFile.bas` stampa gli slot liberi;
  parità IL/PCode e native verdi. La demo **mostra** il supporto: `shared/samples/3d/HereBeDragons.bas`
  carica `models/antique-camera/` (UX3D, CC0: due materiali con due PNG distinti in un solo
  oggetto, 2 slot) accanto a drago, scimmia, prato e cielo — la scena della demo sta a **6/8**
  slot e il gate lo conta (`scena shared/samples/3d/HereBeDragons.bas: 6/8`).
* **P8/M-LINE — `SCENE LINE x1, y1, z1, x2, y2, z2 [, o]` (2026-12-06).** Il wireframe
  diventa **geometria**: un segmento nello spazio dell'oggetto (corrente, o `o` senza cambiare
  il corrente), con la tinta e la luce base dell'oggetto. Kernel unico `gmb_3d_line.c`
  (`gmb_3d_line_draw`): clip dei sei piani in clip space con il parametro di Liang-Barsky,
  divisione prospettica, DDA e **z-buffer**. Il kernel scrive `1/iw` come distanza e accetta un
  pixel se lo z-buffer è vuoto (`depth == 0`) o se quella distanza non supera
  **`depth*1.02 + 0.02`** — 2% relativo più `0.02` assoluto, la stessa formula dell'overlay in
  `gmb_3d_frame.c`, mentre i triangoli in `gmb_3d_raster.c` restano stretti (`d >= depth`
  scarta): una linea a profondità quasi uguale perde quindi contro la faccia già disegnata.
  Così un filo dietro un solido resta nascosto e uno davanti lo copre, cosa che `SCENE DEBUG 1`
  non fa (non scrive la profondità). Buffer dedicato a capacità dinamica
  (`gmb_3d_scene_reserve_lines`, 6 float per segmento), ownership per segmento con catena per
  oggetto (`line_next`, testa `first_line`, coda `last_line`, conteggio `nline`) — così un
  `SCENE LINE o, …` che arriva a un oggetto non ultimo scrittore resta nel SUO run,
  contatori VERTS/TRIS intatti; i pixel passano dal depth test e, con `SCENE PICK on`, portano
  l'id dell'oggetto. Wiring: TokenKind `GMB_TOK_SceneLine`/`SceneLine` in coda a `SceneLoad`,
  syscall **577**/**578** (`SCENE_LINE`/`SCENE_LINE_O`) in coda a `DBF_FILL_UDT`, catturabili da
  `TRY` sulle quattro gambe. La fase 4 del MiniTest misura il bias sui numeri: quad a distanza
  4.0 e segmento a 4.15, dichiarato dopo e più largo del quad; al centro resta il quad (id 1,
  blu) perché `4.15 > 4.0*1.02+0.02 = 4.10`, fuori dal quad il segmento c'è (colonna 16, id 2,
  rosso). Prove: MiniTest `shared/minitests/3d/scene_line.bas`, sample `shared/samples/3d/Wireframe.bas`,
  guida `SCENE`.
* **`gltfdump`** (`GMBasic/native/gmb_runtime_c/tools/gltfdump.c`, target CMake accanto
  all'oracolo) — ispettore glTF 2.0/GLB: stampa versioni, chunk, conteggi e per primitive `mode`,
  vertici `POSITION`, `NORMAL`, UV, triangoli; per i materiali stampa materiali/immagini e la riga
  **`SLOTS n palette=p totale=n su 8`** — quanti slot del banco texture serve il modello (immagini
  baseColor distinte, deduplicate per `source`, più la palette) — e dichiara **FAIL** su ciò che il
  runtime non carica (`mode` fuori 4/5/6, accessor fuori dal bufferView o dal buffer, una
  `baseColorTexture` con il PNG assente, più di 8 slot). Un'immagine non-baseColor mancante è solo
  un `WARN`: il loader non la legge. `--selftest DIR` scrive un GLB minimo e lo ispeziona: il gate
  prova il tool anche quando il repository non ha `.glb` da controllare.
* **`tools/sh/check_3d_assets.sh`** —   PASS: `4 documenti · 9 gltf · 11 scene · 76 ok · 0
  warn · 42 riferimenti · 9 mutazioni` + selftest di `gltfdump`. Per ogni programma 3D il gate
  **misura la richiesta di slot della scena** — le immagini **distinte** dei suoi `SCENE LOAD`
  (il runtime le condivide: due LOAD dello stesso modello, o due modelli sullo stesso PNG,
  occupano uno slot solo; le immagini incorporate nel documento contano una per caricamento)
  più gli slot nominati da `SCENE TEXTURE n, …`; il banco è uno e `SCENE RESET` non lo libera —
  e dichiara **FAIL** se supera `GMB_3D_SCENE_TEXTURE_SLOTS` (letto dall'header, mai riscritto
  nello script), così il modello che non entra si vede dal gate e non dal `SCENE LOAD` a runtime. I `kind:"sectors"` passano dal **loader vero**
  (`gmb_3d_oracle --world`, modalità aggiunta per questo gate: la superficie BASIC non basta perché
  `WORLD LOAD` è silenzioso sugli errori), i `kind:"mesh"` da `--mesh` (la stessa `gmb_scene_load`
  di `SCENE LOAD`): niente più seconda copia delle regole nel convertitore, che resta solo lo
  **strumento che produce** i documenti. I `.glb`/`.gltf` del repository passano da `gltfdump`,
  che ne stampa anche gli slot texture: un modello che non entra nel banco da 8 si vede dal gate,
  non solo da un `SCENE LOAD` fallito. Come le mutazioni dei documenti, 2 glTF rotti
  (`baseColorTexture` con file assente, modello a 9 slot) devono essere **rifiutati** dall'ispettore.
  7 documenti rotti a mano (version 2, `kind:mesh` con `objects` vuoto, `format` diverso, soffitto
  sotto il pavimento, porta verso un settore inesistente, indice di triangolo fuori range, mesh
  vuota) devono essere **rifiutati** con un messaggio che nomina l'elemento; i riferimenti
  controllati ora includono anche `SCENE LOAD "modello"`.
* **`tools/sh/check_3d_renderers.sh`** — inventario dei renderer con prova `file:riga`; hardware
  assente = **SKIP dichiarato** (criteri PH invariati); parità software `parity4 --gfx` su
  `scene_present` e `scene_mesh` verdi su **tutte e quattro** le gambe (2026-11-29). Il vecchio GAP
  di `scene_mesh` su IL/PCode (`v= 0` contro `v= 28`) non era il ponte mancante: nel processo
  gestito convivevano **due immagini di `libgmb_3d`** — le letture FFI caricavano quella della
  cache utente (nome nudo risolto prima di tutto), i comandi via DllImport quella del build — e
  quindi c'erano due stati SCENE. Ora la risoluzione è una sola: `FfiService` passa dal
  risolutore unico del C (`gmb_lib_path_any`: build quando è più nuovo, altrimenti cache) anche
  per le copie in cache, e `Scene3DNative` registra lo stesso resolver all'ingresso della
  classe, così qualunque entry point arrivi per primo. Il ramo GAP resta nel gate come
  **guardia** (stessa forma esatta = `v= 0` su IL/PCode e `v= 28` sulle gambe C), qualsiasi altra
  divergenza è FAIL.
* Già presenti: `tools/basic/scene_census.bas`, `tools/sh/bench_3d.sh`.

I due gate sono **agganciati a `tools_verify.sh` come gruppo opt-in** (`bash tools/sh/tools_verify.sh
--3d`): un solo comando li esegue entrambi e ne rende l'esito come `3d:assets` e `3d:renderers`
(`0` verde/SKIP/GAP → PASS, `1` → FAIL, `2` infrastruttura → SKIP), con la logica dei gate che resta
solo nei tool. Sono fuori dal default perché compilano C (oracolo del loader) e lanciano `parity4
--gfx` sulle quattro gambe (~4-5 min): la verifica normale non paga quel costo, e `--list` lo dichiara.

Il ponte SCENE su IL/PCode è **chiuso** (2026-11-29): una sola immagine di `libgmb_3d` per
processo, parità `il == pcode == vmc == c99n` su `scene_mesh`. Con `SCENE LOAD` la parità è
estesa a `shared/minitests/3d/scene_load.bas` (OBJ, `gmb-3d` mesh, oggetto esplicito, atomicità
sul file inesistente): **quattro gambe identiche**. Due finestre di errore SCENE non contigue al
resto del dominio (VM/C `GMB_SC_SCENE_RESET..PICK`, PCode `SCENE_RESET..SCENE_LIFT`) sono state
aperte ai codici nuovi: senza, un errore di `LOAD` dentro `TRY` sfuggiva (divergenza reale
misurata, non ipotesi).

* **Accettazione**: `tools/README.md` aggiornato (sezione «3D tooling» + conteggi); gate in
  `tools_verify.sh` come gruppo **opt-in `--3d`** (non nel default: build C + `parity4`).

### P9 — Documentazione e release (5–8 gg) — **consegnata il 2026-11-29; schede tool verdi, `check_minitests.sh` rosso sui 3 file 2D del lavoro non committato di un'altra sessione (riverificato 2026-12-01); il 2026-12-17 i 3 file `PALETTE` sono verdi, restano 4 regressioni non 3D (`ai/ai_impact`, `collections/containsvalue`, `collections/timeline_keys`, `ffi/ffi_udt_result_as_arg`)**

* Guide `SCENE-*`, `WORLD-*`, polimorfismo, tabella di migrazione da Engine1999; schede tool con `tools_docs.sh`.
* **Accettazione**: ogni comando ha MiniTest + sample + guida (§4.1 AGENTS); `check_minitests.sh` verde; nessun file > 1200 righe.

**Consegnato.**

1. `Guide/utente/WORLD-Guida-Utente.md` (nuova, il buco principale): i 9 comandi e le 5 letture con
   argomenti/semantica/errori, lo schema `.gmbscene` `kind:"sectors"` con la tabella delle chiavi
   lette dal loader, le regole di authoring **fatali** con i messaggi reali (`sectors[0]: soffitto
   <= pavimento`), i limiti (4096 settori, 512 pareti/settore, 8 lampade, 64 portali/raggio, 4
   traslucide/colonna), il passo fisso `T-FIXED`, il park R11 nel load, la tabella 4 gambe →
   file:riga, un programma completo, i **20** MiniTest `world_*`/`secmove_*`/… e «cosa non c'è».
   Chiarita lì la convenzione degli assi del dominio (piano `x, y`, quota `z`).
2. `Guide/utente/SCENE-Guida-Utente.md`: sezione **`SCENE AA on|off`** (SSAA 2x, default spento =
   byte di P4, `PICK` non mediato = campione a profondità minima, stato che sopravvive a `RESET`,
   MiniTest `scene_aa.bas`), che prima era citata solo di sfuggita; e sezione **«Polimorfismo della
   superficie 3D»** (`TEXTURE` numero/file, `LOAD` per `kind`, `PRESENT` per contesto, letture mai
   polimorfiche, superficie headless).
3. `docs/Migrazione-Engine1999.md` (nuova): le 5 divergenze trasversali da applicare a **ogni**
   script (tempo, `SEES`, assi, JSON, hardware) con la riga di conversione per `SEES` che la
   specifica §12.3 chiedeva; le rinomine `W3D`→`WORLD` e `M3D`→`SCENE`; la tabella delle 14 righe
   2D dell'audit §5 con lo stato ✔/◐/✖; linguaggio/esecuzione (`bascomp`→`gmb build`, `instset`→
   TokenKind); cosa **non** si porta e perché; ordine di migrazione consigliato.
4. `docs/3D-Specifica-Comportamenti.md`: `C-DIVERGE-AXES` **chiarita** — il y-up vale per `SCENE`
   (mesh), mentre `WORLD` tiene la convenzione a settori del riferimento (piano `x, y`, quota `z`,
   prova: `gmb_3d_sector.c:29` passa la camera così com'è, `WORLD.FLOORZ`/`CEILZ`,    documento `demo.gmbscene`). Prima la riga si poteva leggere come «tutto y-up» ed era in contraddizione con
   il dominio a settori.
5. **Golden per RID chiuse il 2026-12-03.** P1 chiedeva una golden per ogni RID e ne esisteva una
   sola (`osx-arm64`), quindi su Linux il gate non aveva nulla da confrontare. Generate con l'oracolo
   cross (zig, link manuale, esecuzione nel container) le 21 scene di `linux-x64` e `linux-arm64`,
   **42 PNG** in `shared/minitests/3d/golden/`, blessate e riverificate: `P1-ORACLE ok=20 diff=0` e
   `scissor diff=0` su entrambi, selftest `ok=150 fail=0`. Confronto fra RID: **20 scene su 21
   bit-identiche** a `osx-arm64`; `scissor` differisce di **3 byte su 3072** (bordo, dichiarato, non
   è un gate). `osx-x64` è stata aggiunta il 2026-12-17 (punto 6).
   Rigenerazione: `bash tools/sh/check_3d_oracle.sh --bless --rid linux-x64`; la gamba cross non
   esegue i banchi dei tempi, perché sotto emulazione il numero non è quello della RID.
6. **Golden `osx-x64` e job CI `golden-3d-osx-x64` (2026-12-17).** Su questa macchina non esistono
   artefatti `osx-x64` (§0) ed era assente Rosetta, quindi le 24 golden di quel RID mancavano.
   Aggiunto il workflow `.github/workflows/golden-3d-osx-x64.yml` (`workflow_dispatch`, solo
   `macos-15-intel`, nessun altro workflow toccato): prepara le dipendenze obbligatorie, la
   toolchain Zig 0.17.0 e gli header/framework SDL2 2.32.10 / SDL2_ttf 2.24.0 dai DMG ufficiali
   (evita le build da sorgente di brew su Intel), compila l'oracolo nativo con
   `check_3d_oracle.sh --bless`, poi verifica con `check_3d_oracle.sh --check`, e carica
   l'artefatto `golden-3d-osx-x64` con i PNG `*.osx-x64.png`. Le **24 golden** (23 scene +
   `scissor`) sono in `shared/minitests/3d/golden/` e committate.
   Verifica del gate sul runner `osx-x64` (run CI `50068402451`, verde):
   `P1-SELFTEST ok=168 fail=0`, `P1-ORACLE ok=23 diff=0 skip=0 rid=osx-x64`,
   `GOLDEN scissor rid=osx-x64 total=3072 diff=0 pct=0.000% tol=0.00% OK`,
   `PASS golden 3D (23 scene, tol=0.0)`, `PASS scissor SCENE VIEW (P3)`,
   `PASS banco scena 500 oggetti (P5)`. I banchi a tempo girano e stampano il numero misurato,
   ma la soglia è tarata su `osx-arm64`: sul runner Intel i valori sopra soglia sono `SKIP` con
   il numero misurato, non `FAIL` — `BENCH 640x300 frames=120 ... med=6.73ms limite=4.00ms
   LENTO` → `SKIP frame time mappa demo 640x300 (P2) (sopra soglia su osx-x64: med=6.73ms,
   limite=4.00ms; soglia tarata su osx-arm64)` e `BENCH-SCENE objects=16667 ... med=40.738 ...`
   → `SKIP banco 200k triangoli (P5) (sopra soglia su osx-x64: med=40.738ms, limite=33.34ms;
   soglia tarata su osx-arm64)`. Errori funzionali dei banchi restano `FAIL` su ogni host.
   `tools/sh/check_3d_oracle.sh --check` passa quindi da solo su `osx-x64`.

**Schede tool chiuse; `check_minitests.sh` ancora aperto (2026-11-29).**

* **Schede tool (`tools_docs.sh`) — CHIUSA, verde.** Il vault vero è
  `~/Documents/AiWiki/01-Projects/GMBasicMonoRepo` (il vault Obsidian è `~/Documents/AiWiki`).
  `bash tools/sh/tools_docs.sh --check --vault ~/Documents/AiWiki/01-Projects/GMBasicMonoRepo` dà ora
  **exit 0** — `schede: 153 allineate · 0 divergenti · 0 scritte · 0 saltate · 0 assenti · 7 manuali ·
  5 alias`, cioè **165 schede** in `Guide/Tools/` (153 generate + 7 scritte a mano + 5 alias di stem
  condiviso). Il rosso precedente (`exit 1`, 6 divergenti e 11 assenti) è stato chiuso sul vault:
  le 6 divergenti (`libs_build_release`, `libs_index_publish`, `libs_manifest_gh`, `libs_publish_gh`,
  `tools_docs`, `tools_verify`) sono state riallineate con `--write` (backup prima, solo le sezioni
  generate «Scopo» e «Intestazione del tool»), e le 11 assenti (`obj2gmbscene`, `scene_census`,
  `bench_3d`, `c99_emit_gate`, `check_3d_assets`, `check_3d_oracle`, `check_3d_renderers`,
  `check_scene_negatives`, `minitest_parity_perdomain`, `test_c99_first`, `ui_golden_check`) sono
  state scritte a mano nello stile delle esistenti (frontmatter, scopo, header verbatim, note, link
  all'indice) e già allineate all'estrazione dello script. Aggiornato anche `Tools-Indice.md`
  (165 tool: 51 BASIC, 16 C, 93 shell) e verificato con `vaultgate.sh --scope Guide/Tools`:
  `175 note, 0 orfane, 16 indici — OK`.
* **`check_minitests.sh` — ESEGUITO, gate FAIL (3 regressioni).** Prerequisiti verificati sul posto
  (`GMBasic/native/gmb_compiler_c/build/gmb` link eseguibile a `bin/gmb`, baseline con 0 FAIL noti,
  2520 `.bas` in `shared/minitests`, gate SemVer presente) e sweep lanciato il 2026-11-29 con permesso
  esplicito: `MiniTests: 2520 file, 2479 eseguiti — PASS 2476 · CC-FAIL 0 · DRIVER-FAIL 3 (0 crash)`,
  `baseline: 3 nuovi FAIL, 0 risolti — REGRESSIONE`. Le tre regressioni **non vengono da P7**: sono
  `graphics/gfx_surface_parity.bas` e `graphics/gfx_surface_pixels.bas` che falliscono in emissione
  (`emissione: PALETTE DEFINE: argomenti non validi`, rc=4) e `graphics/headless_nonblocking.bas` che
  non parsa `PALETTE 1, 255, 0, 0` (`statement non riconosciuto`, riga 10/12, rc=3). La causa è nel
  **lavoro non committato di un'altra sessione** su `GMBasic/native/gmb_c99native/src/gmb_c99_emit.c`
  (+ `gmb_c99_emit_builtin.c`): finché quel lavoro non è concluso e committato il gate resta rosso, e
  toccarlo da qui significherebbe riscrivere codice in corso d'opera. Il conteggio dei file eseguiti (2479 su 2520) è coerente con i 11 `' TAG: interactive` e i pesanti saltati dal runner.

**Riverifica del 2026-12-01 (i 3 file, gamba nativa, `GMB_MINI_ONLY`)**: sono **ancora rossi** e
peggiorati — `graphics/gfx_surface_parity.bas` e `graphics/gfx_surface_pixels.bas` danno
`Segmentation fault: 11` **nel driver** (emissione; prima era `emissione: PALETTE DEFINE: argomenti
non validi`), `graphics/headless_nonblocking.bas` resta `parse error: statement non riconosciuto
(riga 12)` (`PALETTE 1, 255, 0, 0`). Nessuno dei tre appartiene al piano 3D: sono i comandi `PALETTE`
dell'emitter C che quella sessione ha in corso e non committato. Il rosso di `check_minitests.sh`
**non è un residuo del piano 3D**.

**Riverifica del 2026-12-17 (dopo aver ricompilato `gmb` da HEAD, perché `bin/gmb` era del 15 dicembre).**
I tre file `PALETTE` (`graphics/gfx_surface_parity.bas`, `graphics/gfx_surface_pixels.bas`,
`graphics/headless_nonblocking.bas`) **non sono più in regressione**: quel rosso è chiuso. Il gate resta
FAIL con **4 nuove regressioni**, tutte fuori dal piano 3D e dovute a codice recente di altre sessioni
(emitter C99/runtime): `ai/ai_impact.bas` (`emissione: numero argomenti errato per Mid: arità
disponibili (0)`), `collections/containsvalue.bas` e `collections/timeline_keys.bas` (errori C
`passing 'int'/'gmb_val_t' to parameter of incompatible type 'gmb_val_t'/'gmb_double_t'`),
`ffi/ffi_udt_result_as_arg.bas` (stesso tipo di errore C su `gmb_val_t`). Conteggio: `MiniTests: 2780
file, 2739 eseguiti — PASS 2735 · CC-FAIL 3 · DRIVER-FAIL 1 (di cui 0 crash)`, `baseline: 4 nuovi
FAIL, 0 risolti — REGRESSIONE`. Nessuno dei 4 file appartiene al piano 3D e nessuno dei file toccati
dal piano 3D è coinvolto.

Una nota di scopo: la voce «polimorfismo» è soddisfatta **per i domini 3D** dentro le guide di
`SCENE`/`WORLD`; un documento trasversale a tutto il linguaggio non esiste nel repo e non fa parte
del piano 3D.

### P10 — `SCENE TERRAIN` georeferenziato (14–18 gg) — **CHIUSO** (2026-12-13)

> **Stato: CHIUSO il 2026-12-13.** Non è una voce di accettazione di P0–P9 (§4.3): si è
> eseguito dopo, con i propri passi e le proprie accettazioni (P10.1–P10.9, tutti consegnati).
> Dipende da ciò che era già consegnato — mesh/raster/oggetti/statistiche (P3–P5) e il **passo 0
> geospaziale** in `shared/libs/geo` (ellissoide WGS84 con ECEF/ENU e quadtree
> `TileKey`/`Profile`, 2026-12-07) — e non ha introdotto dipendenze nuove. Il contratto
> verificabile sono i 19 ID `G-*` di §3.4 della specifica; la verifica del blocco finale è in
> §P10.9. Lo split del dispatcher è **finito** (`gmb_3d_terrain.c` **764 righe**, sotto le 1200
> di §0quater): selezione in `gmb_3d_terrain_select.c`, costruzione in `gmb_3d_terrain_build.c`.
> Il gate delle dimensioni copre da 2026-12-13 `native/gmb_runtime_c/src` e
> `native/gmb_c99native/src` con un baseline con blocco (34 file registrati). Anche `P10.7`
> (HTTP) è **dentro** il gate 3D dal 2026-12-13, con lease della porta 8791 e solo su
> `osx-arm64` (§P10.9).

**Obiettivo.** Un terreno **georeferenziato**: dalla coppia (lon, lat) alla quota sul modello,
con piramide di tile, LOD con morphing, e tile presi da MBTiles/TMS/XYZ con cache su disco.
Il rendering non cambia: ogni tile residente è un normale **oggetto mesh** del pipeline P3
(`gmb_3d_mesh_draw`), quindi clip, z-buffer, UV, luce e `SCENE.STATS` funzionano senza un
secondo rasterizzatore.

#### P10.0 — Cosa si riusa (nessun doppione)

| Serve | Da dove | Stato |
|---|---|---|
| profilo, chiavi `lod/x/y`, extent, `mapResolution` | `shared/libs/geo` (`gmbgeo_tile.h`, `GEO.TILE*`) | **consegnato 2026-12-07** |
| geodetiche ↔ ECEF, frame ENU, ellissoide | `shared/libs/geo` (`gmbgeo_ellipsoid.h`, `GEO.GEODETICTOECEF`, `GEO.ENUFRAME`) | **consegnato 2026-12-07** |
| campo di altezza in memoria, quota bilineare, ENU per nodo | `shared/libs/geo` (`gmbgeo_terrain.h`, `GEO.TERRAINNEW`/`LOAD`/`Z`/`VALID`/`ORIGIN`/`ENU`/`POINTENU`) | **consegnato 2026-12-07** (P10.1, solo il lato geo) |
| topologia di griglia (2 triangoli/cella) | `gm_mesh_surface` (`gm_gfx_surface.h`: `nx, ny, sx, sy, zscale`) | presente (suite) |
| normali lisce + blocco UV separato | `gm_mesh_normals`, `gm_mesh_attrs` | P0 |
| target ARGB+depth, clip, UV prospettici | `gmb_3d_mesh_draw` | P3 |
| oggetti, culling, tetto 200k triangoli, `STATS` | `gmb_3d_scene.c`, P5 | consegnato |
| SQLite (MBTiles) | `GMBasic/native/gmb_sql_ext/sqlite346`, apertura **read-only** | presente |
| decodifica immagini | `shared/libs/media`: `mm_png_read` (8/16-bit grigio), `mm_jpeg_read_scaled` (shrink-on-load 1/2/4/8) | presente |
| HTTP per XYZ remoto | `gmb_fetch_curl.c` (I/O che parca il task) | presente |
| opzioni | registro opzioni, sezione `engine` (nessuna env) | presente |

> **Perché il campo di altezza sta in `shared/libs/geo` e non in `gm_gfx_terrain`.** La domanda
> «quanto è alto il suolo a questa lon/lat» è **geografica**: la griglia è indicizzata per gradi e
> ogni nodo si alza con l'ellissoide WGS84 (`geo_enu_frame` + `geo_geodetic_to_ecef` +
> `geo_ecef_to_enu`), cioè con le stesse funzioni che servono alla scena. `libgmbgraphics` **non
> linka `gmbgeo`** (in `shared/libs/graphics/shared-src.txt` ci sono solo `gc_core` e il nucleo di
> `gm_math`) e non deve: è la libreria mesh/2D che usano anche raster e codec, e legarla a `gmbgeo`
> vorrebbe dire una riga in più in `shared-src.txt`, cioè una modifica all'infrastruttura di build,
> per una funzione che interessa solo il terreno. Il campo quindi **vive dove vive l'ellissoide**, si
> prova da solo (`geo/geo_terrain.bas`) e il 3D lo consuma. A `gm_gfx_terrain.c` resta ciò che è
> **spazio-mesh e non datum**: `dz` di morph, applicazione del fattore ai vertici, skirts sul bordo,
> ricostruzione sul `gm_mesh`; quel file nascerà con il morphing (P10.3), e nessun `gmbgeo.h`
> entrerà in `shared/libs/graphics`.
>
> **Deviazione (2026-12-07)**: quella parte mesh è nata in
> `native/gmb_runtime_c/src/gmb_3d_terrain_mesh.c` (+ header), non in `gm_gfx_terrain.c`:
> `shared/libs/graphics` è **vendored** e aggiungerci un sorgente è una modifica
> all'infrastruttura di build, da chiedere. Il confine però è rispettato alla lettera —
> il file **non include `gmbgeo.h`**, riceve `z33` e la quota del genitore e fa solo
> sottrazione, quantizzazione e anello della skirt; quando la suite verrà aggiornata a
> monte, il file si sposta là senza cambiare una riga di chiamata.

#### P10.1 — Decisioni

1. **Superficie**: sotto-verbi di `SCENE` (`SCENE TERRAIN …`) e letture `SCENE.TERRAIN*`,
   **nessun namespace nuovo**. Il terreno *è* una scena mesh: un namespace proprio
   duplicherebbe camera, `VIEW`, `FOG`, `FAR`, `RENDER`, `STATS`.
2. **Spazio di scena = ENU in metri**, origine fissata da `SCENE TERRAIN ORIGIN lon, lat, h`
   (default: **centro dell'extent del campo a quota 0**, impostato da `GRID` — come nel codice,
   specifica `G-ORIGIN`). Ogni vertice nasce da
   (lon, lat, quota) → ECEF → ENU con **gmbgeo**, quindi la curvatura terrestre è **nella
   geometria**, non un'approssimazione. Coordinate ENU in `double` fino all'upload, poi
   `gm_real`: a 100 km l'ultimo bit vale ~0,01 m (misura in accettazione). Il ri-ancoraggio
   dell'origine quando la camera si allontana è **fuori perimetro** (§P10.9).
3. **Terrain = oggetti mesh normali**: un oggetto per tile residente, geometria caricata come
   per `OBJGLTF`; si disegna con `SCENE RENDER` e si culla col culling di P5. Un renderer
   dedicato sarebbe una seconda verità su clip e profondità.
4. **Griglia mesh 33×33 nodi** (32×32 celle, 2048 triangoli per tile). Base: il tetto di P5 è
   200k triangoli; 64 tile × 2048 = **131.072**, dentro con margine per il resto della scena.
   Il campo di lavoro è quindi 33×33 (1089 vertici), non 256×256: l'immagine sorgente resta
   256² e si **campiona**.
5. **Errore geometrico e SSE**: `e(lod) = mapResolution(lod) · tile_size/(n−1)` metri;
   `sse = e(lod) · screen_h / (2·tan(fov/2)·d)` pixel. Split se `sse > 8`, merge se `sse < 4`
   (isteresi 2× contro il thrashing); `lod ≤ max_level`, `d ≤ FAR`, tile nel frustum. Per il
   profilo **geodetico** `GEO.TILEMAPRES` dà gradi/pixel e va convertito sul posto:
   `m/px = res_deg · R · rad(1) · cos(lat)` (R = 6378137); per **Mercatore** è già metri/pixel.
6. **Morphing per vertice** fra la quota propria e quella del genitore:
   `Z(t) = Z_own + (1−t)·dz`, con `dz = Z_parent(lon,lat) − Z_own(lon,lat)` campionato alle
   **stesse** coordinate. `t=1` = LOD proprio, `t=0` = forma del genitore. Il fattore è **per
   tile**, derivato dall'SSE nella banda di transizione e **quantizzato a 8 passi**: si
   ricostruiscono i vertici solo al cambio di passo (64 tile × 1089 ≈ 70k scritture, stima
   ~0,1 ms — da misurare, non da citare). `SCENE TERRAIN MORPHFACTOR t` lo forza per i test.
7. **Cuciture**: le **posizioni** dei vertici di bordo coincidono per costruzione (stessa
   lon/lat → stesso ENU). Le **quote** no, se la sorgente è per-tile: il bordo di un tile legge
   il proprio pixel di bordo, il vicino il proprio, che distano un pixel sorgente. Due
   invarianti distinte, entrambe testate: **`G-SEAM-EXACT`** per i campi globali (heightfield
   in memoria, campionato per coordinata: bordo identico) e **`G-SEAM-SKIRT`** per le sorgenti
   a immagine (differenza entro il rilievo di un pixel, chiusa dalle **skirts**). Skirt default
   2 m (`SCENE TERRAIN SKIRT d`, `0` la spegne: allora la cucitura si vede, è una scelta).
8. **Readers**: una sola interfaccia interna `terrain_source` (`open/read/close/caps`) con tre
   backend — `mbtiles` (SQLite read-only con statement preparato), `tms`, `xyz` (template su
   disco o HTTP) — e **una sola cache** davanti a tutti. Un lettore per formato, una sola
   politica di miss, errore e cache negativa.
9. **Cache su disco**: layout gerarchico, scrittura **atomica** (`tmp` + `rename` nella stessa
   directory), sidecar con lunghezza e CRC32, budget LRU, cache **negativa** per i tile
   assenti, modo `OFFLINE`. La cache è il punto in cui MBTiles e TMS/XYZ si assomigliano: un
   blob, un percorso, una decodifica.
10. **I/O sul GPM**: apertura, lettura, decodifica e scritture di cache **parcano** il task
    (`gmb_c99gpm_extjob_*`, ripiego sincrono fuori da un task); il render resta sincrono.
    Vale la nota tecnica: nessun handler su thread SDL, un solo task proprietario dello stato
    3D (`R3`).
11. **Formati quota** (`SCENE TERRAIN ENCODING k [, scale]`): `0` grigio 8/16 bit × `scale`
    (default 1 m), `1` **terrarium** (`R·256 + G + B/256 − 32768`), `2` **terrain-rgb**
    (`(R·65536 + G·256 + B)·0,1 − 10000`). Default: dedotto da `metadata('encoding')` o
    `format` della sorgente, altrimenti `2`. Quote **ellissoidiche** (h WGS84): l'ondulazione
    del geoide è fuori perimetro, con la costante dichiarata se servirà.
12. **Niente dipendenze nuove, niente env**: SDL2, zlib, cJSON, `gm_gfx_*`, `libmedia`,
    SQLite embedded; le opzioni stanno nel registro (`engine.terrain.cacheDir`, `.cacheMB`,
    `.sse`, `.resident`, `.morphSteps`, `.skirt`), sovrascrivibili per sessione dai comandi.

#### P10.2 — Superficie prevista

> **Consegnato 2026-12-07 (primo blocco del terreno nella scena).** Sotto-verbi
> `SCENE TERRAIN RESET | GRID n, minlon, minlat, maxlon, maxlat | NODE i, j, z |
> ORIGIN lon, lat, h | TILE lod, x, y` e letture `SCENE.TERRAINZ(lon, lat)`,
> `SCENE.TERRAINVALID(lon, lat)`, `SCENE.TERRAINTILES()`, su **quattro gambe**
> (`il == pcode == vmc == c99n`) e `cc == zcc` sul C99Native. Il campo è quello di
> `gmbgeo_terrain.h` (la stessa struttura di `GEO.TERRAIN*`), la quota si legge col
> bilineare di `gmbgeo`, i vertici nascono da (lon, lat, quota) → ECEF → ENU con
> l'ellissoide WGS84 e ogni tile è **un oggetto mesh normale** (33×33 nodi, 2048
> triangoli, posizionato al centro del tile) della scena di P3. Motore:
> `native/gmb_runtime_c/src/gmb_3d_terrain.c` (+ `gmb_3d_scene_truncate` per
> ricostruire un tile senza accumulare geometria), TokenKind/`SysCall` in coda
> (`SCENE_TERRAIN_* = 579..583`), `scene.inc` per le letture. Prove: MiniTest
> `shared/minitests/3d/scene_terrain.bas` e sample `shared/samples/3d/terrain_field.bas`.
> **Far del tronco governabile (2026-12-07)**: il `RENDER` proiettava con il far fissato a
> 300, quindi un tile da ~1,9 km si vedeva solo da vicino. Ora la forma a **quattro**
> argomenti `SCENE VIEW w, h, fov, far` dichiara il far (1..1e7, errore esplicito fuori
> scala); la tre resta il default 300 e la cinque (scissor) resta 300, così nessun sample
> cambia. Motore: `scene_view_core` unica sede (`gmb_scene_view` / `gmb_scene_view_at` /
> `gmb_scene_view_far`), `g_scene_proj_far` azzerato da `SCENE RESET`, syscall in coda
> `SCENE_VIEW_FAR = 584`; prove: MiniTest `3d/scene_view_far.bas` (quad a 1500: 0 con il
> default, 1 con far 5000, di nuovo 0 tornando alla forma a tre) e sample
> `terrain_field.bas` con `SCENE VIEW 160, 120, 60, 8000` e camera a 1200 m.
> **Selezione e residenza (P10.3, consegnato 2026-12-07)**: `SCENE TERRAIN SSE pixels`
> (default 8, 0.1..1024), `SCENE TERRAIN RESIDENT n` (default 64, 1..256) e
> `SCENE TERRAIN UPDATE`; letture `SCENE.TERRAINLOD(lon, lat)` (lod più fine che copre il
> punto, −1 se nessuno), `SCENE.TERRAINTRIS()` (2048 per tile, 2304 con la skirt di
> default) e gli alias
> `terrain_tiles`/`terrain_tris` di `SCENE.STATS`. `RENDER` ricalcola la selezione da sé,
> prima del controllo «scena vuota». La discesa parte dai tile che coprono l'**extent del
> campo** (non da lod 0: il dominio è il campo, non il globo), spezza finché
> `cella·schermo_h/(2·tan(fov/2)·d) > SSE` con `d` = distanza dal **punto più vicino** del
> tile (un tile che contiene la camera ha `d`≈0 e si spezza fino a `maxlod` 18), pota fuori
> dai sei piani del frame / oltre il far / fuori dal campo, e torna foglia solo sotto metà
> del target (isteresi 2×, l'unica memoria è il set precedente). `RESIDENT` limita le
> foglie a budget esaurito in ordine di discesa fisso; i tile pinnati da `TILE` restano
> residenti e si ricostruiscono insieme (unione senza duplicati). La geometria del terreno
> è la **coda** della scena: si taglia alla base e si ricostruisce solo quando l'insieme
> cambia (stessa camera = nessuna scrittura); una scena con `SCENE LINE` non si taglia e
> l'errore è esplicito. Misurato (campo = un tile lod 14, camera 400 m sulla cima, vista
> 96×64 fov 60, far 8000): **16 tile** a lod 16/17, **36.864 triangoli** (16 × 2304,
> skirt inclusa), `TERRAINLOD` del
> centro **17**; `RESIDENT 4` → **4**; `SSE 64` → **1** tile a lod 14; `TILE 14,8704,4608` →
> **17**; tornando ai parametri di partenza lo stesso insieme e gli stessi vertici. Prove:
> MiniTest `shared/minitests/3d/scene_terrain_select.bas` (`il == pcode == vmc == c99n`,
> `cc == zcc`) e sample `shared/samples/3d/terrain_field.bas` con la sezione automatica
> (`sel= 20`, `lod= 16`, `terrtris= 46080`, `draw2= 1`, parità 4 gambe). L'isteresi è
> verificata direttamente: la camera sale a piccoli passi attraverso le due soglie e torna
> (`400→700→720→760→1100→1140→720→700→400` m) e dà **16 / 12 / 4 / 4 / 4 / 1 / 1 / 4 / 16**
> tile, cioè la stessa camera a 720 m dà **4** salendo (era spezzato) e **1** scendendo, e
> l'insieme si richiude solo a 1140 m (sse < 4), con le stesse cifre su 4 gambe. Difetto trovato e
> corretto: l'AABB del tile scambiava nord e alto di `geo_vec3` (che è est, nord, alto)
> contro la scena (x est, y alto, z nord) → il culling buttava via ogni tile (0 residenti).
> **Morphing quantizzato e skirts (P10.4, consegnato 2026-12-07).**
> `SCENE TERRAIN MORPH on|off` (default attivo), `SCENE TERRAIN MORPHFACTOR t`
> (−1 = automatico, altrimenti 0..1 fuori range = errore catturabile) e
> `SCENE TERRAIN SKIRT metri` (default 2, `0` spegne): letture con
> `SCENE.TERRAINMORPHZ(lon, lat)` (quota dopo il morph) accanto a `TERRAINZ`.
> Il passo è **per tile** e **quantizzato a 8 livelli**: `t = clamp((sse − target/2) /
> (target/2), 0, 1)` arrotondato a `k/8`, così il primo quarto di banda mostra il
> genitore e l'ultimo la forma propria; i tile **pinnati** usano la forma propria (o il
> fattore forzato), e `MORPH off` **vince** su `MORPHFACTOR` (precedenza: off → forzato →
> automatico). La quota morphata è `Z = Z_propria + (1−t)·dz`, con `dz` = bilineare sui
> nodi a **indice pari** della griglia 33×33 del figlio (il genitore) meno la quota propria:
> `dz` dipende solo dal tile, quindi si calcola una volta per passo, non per frame.
> La **skirt** è un anello di bordo basso `top − metri`: `4·(n−1) = 128` vertici e `256`
> triangoli per tile in più (2304 in tutto), facce rivolte **fuori** (ordine sud→est→nord→ovest
> visto dall'alto), e chiude la fessura fra tile a lod diversi.
> **Aggiornamento in place**: quando cambia il solo passo di morph, `terrain_update_verts`
> riscrive i vertici del tile (posizioni + AABB) **senza toccare la coda della scena**
> (`VERTS`/`TRIS` restano 1217/2304); il morph è escluso dal confronto dell'insieme, quindi
> un cambio di passo non ricostruisce nulla. Quando invece l'insieme cambia, i tile che
> restano si **ricopiano** dallo snapshot della coda precedente (`terrain_copy_tile`, niente
> ricampionamento) e solo i nuovi si costruiscono. Cambiare `SKIRT` cambia la topologia:
> lì la coda si ricostruisce (2048 triangoli con `SKIRT 0`).
> Misurato (MiniTest `3d/scene_terrain_morph.bas`, campo 33×33 con quota alternata
> 100/140, nodo (9,8): propria 220, genitore 180): `m1= 220`, `mh= 200`, `m0= 180`,
> `morph off= 220`, `v/t= 1217/2304` a ogni passo (in place) → `1089/2048` con `SKIRT 0` →
> `1217/2304` riaccendendola; argomenti fuori range = errori catturabili. Identico su
> **quattro gambe** e `cc == zcc`. Sample `terrain_field.bas` con la sezione dedicata:
> `m1= 451.5625`, `mh= 452.34375`, `m0= 453.125`, `sk2= 1217 / 2304`, `sk0= 1089 / 2048`,
> `skb= 1217 / 2304`, parità 4 gambe.
> **Difetto trovato e corretto**: `SCENE RESET` azzerava i tile ma **non** le opzioni del
> terreno, quindi un programma che finiva con `MORPH off` lasciava il morph spento al
> programma successivo nello stesso processo (le gambe gestite ne girano tre di fila): la
> prima `UPDATE` dava 220 invece di 200 solo su IL. Ora `gmb_3d_terrain_scene_cleared`
> riporta `morph_on=1`, `morph_forced=−1`, `skirt=2` (il RESET riporta la scena allo stato
> iniziale, opzioni comprese).
> Motore: `gmb_3d_terrain.c` (stato e comandi) e, dopo lo split del 2026-12-13,
> `gmb_3d_terrain_build.c` (griglia di morph, skirts, riscrittura in place, snapshot,
> ricopiatura, ricostruzione della coda), `gmb_3d_terrain_mesh.c/.h` (`gmb_terrain_morph_dz`,
> `gmb_terrain_morph_z`, `gmb_terrain_morph_frac`, `gmb_terrain_skirt_ring`), TokenKind/
> `SysCall` in coda (`SCENE_TERRAIN_MORPH|MORPHFACTOR|SKIRT = 588..590`), `scene.inc`.
> Guida utente: `Guide/utente/SCENE-TERRAIN-MORPH-Guida-Utente.md` (sintassi, fattore e
> quantizzazione, precedenza `off`/forzato/automatico, skirt e conteggi, aggiornamento in place,
> `SCENE.TERRAINMORPHZ`, MiniTest e sample con i numeri misurati).
> **Lettori e cache su disco (P10.5/P10.6, consegnato 2026-12-07).**
> `SCENE TERRAIN SOURCE kind$, path$` con `kind$` = `xyz` (default, `{z}/{x}/{y}.{ext}`,
> `y` dall'alto), `tms` (`y` dal basso) o `mbtiles` (file SQLite, `tile_row = 2^z − 1 − y`);
> `path$` è una cartella oppure un template con `{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`.
> `SCENE TERRAIN ENCODING k [, scale]` (0 grigio×scale, 1 terrarium, 2 terrain-rgb =
> default), `SCENE TERRAIN CACHE dir$ [, MB]` (default 256 MB, `MB 0` = **spenta e
> svuotata**: è il modo deterministico con cui un test riparte da zero) e
> `SCENE TERRAIN OFFLINE on|off`. Contatori in `SCENE.STATS`: `terrain_hit|miss|bytes`
> (i `.none` e i miss offline si contano a parte, `notfound`, non esposto).
> Le quote arrivano ora **per tile**: ognuno porta la propria griglia 33×33 (`h[]` nel tile
> e nello snapshot), quindi mesh, morph, `TERRAINMORPHZ` e la ricopiatura leggono **una sola
> copia** — non tre campionamenti. In modalità sorgente si decodifica **in memoria**
> (`png_decode`, nessun file temporaneo); il formato lo decide `metadata('format')` per
> MBTiles e l'estensione del percorso per TMS/XYZ.
> **Cache**: `<dir>/<hash sorgente 8 hex>/g0/<lod>/<x>/<y>.<ext>` + `.k` sidecar
> (`len crc32 ext encoding istante`) + `.none` (TTL 86400 s); scrittura `tmp.<pid>` +
> `rename`, CRC32 ricalcolato in lettura (corruzione → si ricade sulla sorgente), potatura
> LRU ogni 64 scritture e tetto 4096 `.none`. **Regola di scena**: cambiare
> `SOURCE|ENCODING|CACHE|OFFLINE` invalida la coda ricopiabile (`snap_stale`): ricostruire
> copiando dallo snapshot rimetterebbe la quota **vecchia** — è il difetto trovato
> scrivendo il MiniTest (la `miss` restava 0 e la quota ferma al campo).
> Con una sorgente il **campo non serve**: `TERRAIN TILE` accetta `field == NULL` e la
> selezione automatica resta vuota (contano i tile pinnati); l'AABB di culling usa la
> forchetta del campo dichiarato e solo **senza** campo si allarga (−1000…9000). Allargarla
> sempre era un secondo errore trovato: con `pitch` verso l'alto entrava tutto in frustum
> (41 tile invece di 1, e i 40 senza fixture coprivano il punto pinnato con quota 0).
> Un tile assente è **1** (griglia a 0, il terreno buca, nessun errore); un `kind$`
> sconosciuto, un file MBTiles che non si apre e un `ENCODING` fuori 0..2 sono errori
> catturabili. `SOURCE` HTTP/`gmb_fetch_curl` **resta fuori** da questo passo (dichiarato:
> niente rete qui; il percorso HTTP ha il suo MiniTest, `3d/scene_terrain_http.bas`, eseguito
> dal gate 3D), `PROFILE`/`HEIGHTFIELD`/`TERRAINZENU` ereditano il rimando.
> Misurato (MiniTest `3d/scene_terrain_source.bas`, fixture 8×8 grigia 100+10·colonna,
> nodo 8/16 → bilineare 117,5): `xyz= 117.5`, `tms= 117.5`, `mbt= 117.5` (stesso heightfield
> dai tre percorsi), `src= 1`, `hit= 1`, `z2= 117.5` (seconda passata dalla cache), tile
> assente `hole= 0`, `OFFLINE` su sorgente mai vista `off= 0`, `bad= 2|4` (kind ed encoding
> rifiutati, la scena resta) — **quattro gambe** e `cc == zcc`. Sample `terrain_field.bas`
> (sezione P10.5/P10.6): `src1= src2= src3= src4= 135`, `cache= 1 / 3`, `off= 0`,
> `badsrc= 2`, parità 4 gambe.
> Motore: `gmb_3d_terrain_src.c/.h` (lettori, decodifica, cache CRC/atomica/negativa/LRU,
> contatori), `gmb_3d_terrain_build.c` (quote per tile della sorgente),
> `gmb_3d_terrain.c` (`snap_stale`, quattro comandi), SQLite di
> sistema linkato in `gmb_3d`; TokenKind/`SysCall` in coda
> (`SCENE_TERRAIN_SOURCE|ENCODING|CACHE|OFFLINE = 591..594`) su tutte e quattro le gambe.
> Guida utente: `Guide/utente/SCENE-TERRAIN-SOURCE-Guida-Utente.md`.
> **Resti di P10 consegnati (2026-12-07): `PROFILE`, `HEIGHTFIELD`, `TERRAINZENU`.**
> `SCENE TERRAIN PROFILE mode [, maxlod]`: `mode` 0 = geodetico globale WGS84 (Plate
> Carrée, default), 1 = Web Mercatore; `maxlod` 0..22 con default 18. Il profilo è la
> griglia della **piramide di tile**, non del campo: definisce l'extent di un tile
> (`geo_tile_get_extent`, la stessa formula di `GEO.TILE*` — nella dylib la formula non
> è duplicata: `gmb_3d` compila `gmbgeo_tile.c`), i lati della cella radice e il tetto
> della discesa (`s->maxlod`, dove prima c'era la costante). Cambiarlo cambia gli extent:
> residenti, pinnati e coda ricopiabile si azzerano (il campo resta), e
> `terrain_base_lod` non supera il tetto. Per Mercatore la libreria interpola la
> **latitudine linearmente** sull'extent ±85,05112877980659 (non applica la vera inversa
> di Mercatore): è il comportamento dichiarato di `GEO.TILEGETEXTENT`, non una seconda
> strada.
> `SCENE TERRAIN HEIGHTFIELD n, z()`: campo `n×n` (2..4096) in un colpo dalle quote di un
> vettore DOUBLE, riga `j` dal **sud**, colonna `i` da **ovest**, indice piatto `j*n+i`;
> richiede un campo esistente perché l'extent lo dichiara `GRID` (niente dominio
> inventato), vettore ≥ `n*n` quote e quote finite. Ricrea il campo sulle stesse
> coordinate, aggiorna `zmin`/`zmax` e invalida lo snapshot (pinnati e ancora restano).
> `SCENE.TERRAINZENU(e, n)`: ENU → ECEF (`geo_enu_to_ecef`) → geodetico
> (`geo_ecef_to_geodetic`) → `gmb_scene_terrain_z`, cioè l'inversa esatta della
> proiezione che posiziona i vertici; 0 senza ancora, senza campo o fuori dall'extent
> (la sentinella di `TERRAINZ`). La lettura passa dall'FFI come le altre (`scene.inc`).
> Un dettaglio di scena documentato dal test: il **campo sopravvive a `SCENE RESET`**
> (è stato geografico): per ripartire da zero serve `SCENE TERRAIN RESET`, altrimenti un
> programma dipende da chi è girato prima nello stesso processo.
> Misurato (MiniTest `3d/scene_terrain_profile.bas`, campo 2×2 di quote 0/10/20/30 su
> 0,02°×0,02° all'equatore, ancora al centro): `bad= 2` (HEIGHTFIELD senza GRID),
> `z= 15` e `zen= 15` (media dei quattro nodi, stessa quota per la via geografica e per
> quella ENU), `up= down= north= 1` (la quota cresce in entrambi gli assi),
> `out= 0` (50 km fuori extent), `t5= 1`/`l5= 5` (tetto `maxlod`), `l18= 15`, `merc= 0`
> (residenti azzerati dal cambio griglia) `zm= 15` (campo intatto) `tm= 8`/`lm= 15`,
> `bad= 4|6|8|10` (mode, maxlod, n, vettore corto) — **quattro gambe** e `cc == zcc`.
> Sample `terrain_field.bas` (sezione resti di P10): `hf= 15 / 15`, `prof= 0 / 15`,
> `merc= 8 / 15`, `badhf= 2`, parità 4 gambe.
> Motore: `gmb_3d_terrain.c` (stato `prof/have_prof/maxlod`, extent e radici dal profilo,
> tre comandi/letture), `gmbgeo_tile.c` compilato nella dylib; TokenKind/`SysCall` in coda
> (`SCENE_TERRAIN_PROFILE|HEIGHTFIELD = 595..596`) su tutte e quattro le gambe;
> `emit_arr_arg_len` accetta anche la forma `v()` (l'array passato come vettore).
> Guida utente: `Guide/utente/SCENE-TERRAIN-PROFILE-Guida-Utente.md`.
> **P10.7 — lettura XYZ/TMS su HTTP (consegnato 2026-12-07).** Con `SOURCE "xyz"|"tms"`
> il `path$` può essere un **URL**: `http://` o `https://` con lo stesso template
> (`{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`); senza `{` l'URL è una base e vale la regola della
> cartella (`…/{z}/{x}/{y}.{ext}`, `…/{z}/{x}/{flipY}.{ext}` per TMS), con lo `/` finale non
> raddoppiato. Il tile si scarica **in memoria** con il trasporto `gmb_fetch_curl()`
> (`gmb_fetch_curl.c`, autocontenuto: redirect, timeout, stallo, `Range`, `User-Agent`,
> messaggi senza token e URL senza query string), scritto in un `tmpfile()` — nessun percorso
> temporaneo da inventare, nessuna variabile d'ambiente. Da lì la strada è **la stessa del
> disco**: `png_decode` → quote, e il blob passa per la cache con `.k`/CRC.
> **Comportamento dichiarato, cache e `OFFLINE`:**
> - la cache si consulta **prima** della rete (`hit` → nessuna richiesta) e un tile scaricato
>   scrive blob+sidecar come qualsiasi altro: `MB 0` = niente cache, quindi ogni lettura è una
>   richiesta;
> - `OFFLINE on` **non apre nessuna connessione** (`notfound`, nessun errore): la fonte è solo
>   la cache — il test lo dimostra puntando a una **porta chiusa**, dove una richiesta sarebbe
>   un errore di rete;
> - **404/410 = tile assente**, come un file che non c'è (griglia a 0, cache negativa TTL 24 h,
>   nessun errore);
> - ogni altro guasto (connessione, TLS, 5xx, risposta vuota/troncata/oltre 64 MB) è un errore
>   **esplicito**: `GMB_3D_E_NET` (−9, nuovo codice) col messaggio del trasporto, alzato da
>   `UPDATE`/`TILE` e catturabile con `TRY/ON ERROR` — l'errore di rete è «colloso»
>   (`gmb_terrain_src_take_net_error`) e lo consuma il comando che ha chiesto le quote: un
>   guasto non diventa un buco silenzioso;
> - senza libcurl nel build il trasporto è `NULL` e `SOURCE` HTTP fallisce con un errore
>   esplicito (nessuno stub).
> Misurato (MiniTest `3d/scene_terrain_http.bas`, server **locale** `HTTP STATIC` sulla cartella
> delle fixture P10.5, nessuna rete esterna): `http= 117.5` (cache spenta, `miss= 1`),
> `nf= 0` (404 = assente), `hit= 1` (secondo giro dal disco), `cache= 117.5` (server fermo: la
> quota viene dalla cache), `nocache= 0` (`OFFLINE` + porta chiusa: nessuna richiesta),
> `net= 2` (stessa porta, `OFFLINE off`: errore catturato), `off= 0`. **Quattro gambe** e
> `cc == zcc`. Sample `terrain_field.bas` (sezione P10.7): `http= 135`, `httpcache= 135`
> (server spento), parità 4 gambe.
> **Esempio visivo**: `samples/3d/terrain_http_view.bas` serve un DEM 512×512 (un tile lod 12,
> `samples/3d/terrain_http/12/2176/1152.png`) da un server `HTTP STATIC` locale, lo legge via
> HTTP (`ENCODING 0, 10` → 600…2400 m), lo renderizza con la camera sul bordo sud e salva il
> frame con `SCENE SAVE` (`bin/terrain_http_view.png`): `z= 1032.5`, `tris= 2304`,
> `drawn= 1368`, `hash= 1506418934`, `parity4` OK su `il`/`pcode`/`vmc`/`c99n`.
> **Ombreggiatura del rilievo.** Il primo render era piatto — e quasi nero, perché `SCENE LIGHT`
> vuole il livello `0…255` e il primo sample passava `1.0` — perché il terreno non dichiarava
> normali: la sola direzionale era quella **per faccia**, che mostra i triangoli invece del
> rilievo. Ora ogni tile porta le normali di **vertice** (`terrain_grid_normals`: differenze
> centrali dei nodi vicini, croce fra la tangente est e quella nord, in scena `x`=est/`y`=alto/
> `z`=nord) e `SCENE LIGHT` si applica **per pixel** sulla normale interpolata, anche dopo un
> `MORPH` (che riscrive le normali insieme alle quote; lo snapshot passa a 8 float per vertice).
> Le mesh **senza** normali restano sul percorso per faccia, quindi `scene_light.bas`,
> `scene_normals.bas` e `scene_colormap.bas` non cambiano. Nuovo MiniTest:
> `scene_light_pixel.bas`. Il sample pinna il tile e **non** dichiara `GRID`
> (le quote vengono tutte dalla sorgente: la selezione automatica non ha un dominio su cui
> scendere), così il frame è identico sulle quattro gambe invece di dipendere dai lod scelti.
> Il server del test è locale e statico — non un handler BASIC — perché la lettura HTTP blocca
> il thread che esegue il BASIC: un file statico lo manda il thread del server, senza passare
> dal GPM (la stessa ragione per cui i MiniTest HTTP usano `FETCH` invece di un `TCP RECV`).
> Motore: `gmb_3d_terrain_src.c` (`src_is_http`, `src_http_get`, `net_failed`), `gmb_fetch_curl.c`
> compilato nella dylib con libcurl; **nessun comando o lettura nuovi** (P10.7 è una capacità di
> `SOURCE`), quindi `TokenKind`/`SysCall` non cambiano.
> **Due difetti trovati da questo passo:** (1) `SCENE TERRAIN OFFLINE on` non arrivava al runtime
> sulle **gambe C**: la lista che converte `ON|OFF` nel letterale 1/0 in
> `gmb_parser_stmt_domain.c` non includeva `SceneTerrainOffline`, quindi `on` diventava la VAR
> `on` = 0 e il flag non si accendeva **mai** (il MiniTest P10.5 non poteva accorgersene: un
> tile assente dà 0 anche senza `OFFLINE`); (2) il default di `maxlod` era **0** invece di 18
> (`0` è un tetto valido: tutto il mondo in un tile), quindi dopo `SCENE RESET` la radice della
> selezione era `lod 0` — ora la sentinella è `-1` («mai scelto»).
> **Verifica di tutta la lista `ON|OFF`** (dopo P10.7): i verbi `SCENE` con un flag sono
> **nove** — `SMOOTH`, `ALPHA`, `TWOSIDED`, `AA`, `PICK`, `OBJSHOW o, on|off`,
> `THING TRANS n, on|off`, `TERRAIN MORPH`, `TERRAIN OFFLINE` — e sono tutti nella conversione
> del parser C: nessuno mancava. `LAMP` (6 o 10 argomenti numerici), `FOG d`, `FAR d` e
> `PRESENT` (nessun argomento) **non** hanno un flag, quindi non c'era nulla da convertire.
> Il lock è il MiniTest `shared/minitests/3d/scene_flags_onoff.bas`: ogni verbo viene acceso con
> `on` e mostra un numero che con `off` è diverso (`aa_on`/`aa_off`, `pick_on`/`pick_off`,
> `show_on`/`show_off`, `smooth`, `alpha_on`/`alpha_off`, `two_on`/`two_off`,
> `trans_on`/`trans_back`, `morph_on`/`morph_off`, `offline_on`/`offline_off`). Prova che il test
> morde: togliendo `GMB_TOK_SceneTerrainMorph` dalla lista, il nuovo test cade (`morph_on= 220`
> invece di 180) mentre `scene_terrain_morph.bas` resta verde — quel test accende solo `off`,
> e `off` vale 0 anche senza conversione. Le sezioni senza texture dichiarano `SCENE TEXTURE 1, 1`
> e la coda fa `SCENE TERRAIN RESET`: le gambe gestite girano nello stesso processo, quindi texture
> e sorgente sopravvivono al file e sporcherebbero la gamba successiva.
> Guida utente: `Guide/utente/SCENE-TERRAIN-HTTP-Guida-Utente.md`.


| Comando | Argomenti | Semantica |
|---|---|---|
| `SCENE TERRAIN RESET` | — | residenti, cache in RAM e stato a zero |
| `SCENE TERRAIN PROFILE` | `mode [, maxlod]` | `0` geodetico, `1` Mercatore (default `0`, 18) |
| `SCENE TERRAIN ORIGIN` | `lon, lat, h` | ancora del frame ENU della scena |
| `SCENE TERRAIN HEIGHTFIELD` | `n, z()` | campo n×n in memoria sull'extent corrente (test e terreni piccoli) |
| `SCENE TERRAIN SOURCE` | `kind$, path$` | `mbtiles` \| `tms` \| `xyz`; file, cartella o template |
| `SCENE TERRAIN ENCODING` | `k [, scale]` | `0` grigio×scale, `1` terrarium, `2` terrain-rgb |
| `SCENE TERRAIN CACHE` | `path$ [, megabytes]` | directory e budget (default dal registro) |
| `SCENE TERRAIN OFFLINE` | `on\|off` | solo cache: sorgente mai interrogata |
| `SCENE TERRAIN SSE` | `pixels` | errore a schermo (default 8) |
| `SCENE TERRAIN RESIDENT` | `n` | tetto tile in memoria (default 64, massimo 256) |
| `SCENE TERRAIN MORPH` | `on\|off` | morphing attivo; il fattore resta automatico |
| `SCENE TERRAIN MORPHFACTOR` | `t` | forza il fattore 0..1 (test deterministici) |
| `SCENE TERRAIN SKIRT` | `metri` | fascia di bordo (default 2, `0` spenta) |
| `SCENE TERRAIN UPDATE` | — | ricalcola la selezione sulla camera corrente (`RENDER` lo fa da sé) |
| `SCENE TERRAIN IMAGE` | `file$ [, west, south, east, north]` | l'immagine del terreno in uno slot del banco fuori da quello corrente; box omesso = extent del campo, `""` la toglie |
| `SCENE TERRAIN REANCHOR` | `km` | finestra della riancoratura dell'origine ENU (`0` = spenta, default) |
| `SCENE TERRAIN SHADOW` | `on\|off` | ombra del rilievo: il terreno fa ombra a sé stesso (default off) |

| Lettura | Ritorno |
|---|---|
| `SCENE.TERRAINZ(lon, lat)` | quota bilineare in metri (0 se scoperta) |
| `SCENE.TERRAINZENU(e, n)` | quota nel punto ENU della scena |
| `SCENE.TERRAINLOD(lon, lat)` | lod del tile residente che copre il punto, `−1` se nessuno |
| `SCENE.TERRAINVALID(lon, lat)` | `1` coperto da un residente, `0` no |
| `SCENE.TERRAINTILES()` | tile residenti |
| `SCENE.TERRAINTRIS()` | triangoli di terreno disegnati nell'ultimo `RENDER` |
| `SCENE.TERRAINTEX()` | slot del banco con l'immagine del terreno, `0` = nessuna |
| `SCENE.TERRAINANCHORS()` | riancoraggi automatici dell'origine dall'ultimo campo |

`SCENE.STATS` guadagna cinque chiavi, come **alias** e non come secondo calcolo (contratto
`M-STATS`: ogni chiave è una lettura che esiste già, chiave sconosciuta = `−1`):
`terrain_tiles` = `SCENE.TERRAINTILES()`, `terrain_tris` = `SCENE.TERRAINTRIS()`,
`terrain_hit` / `terrain_miss` / `terrain_bytes` = i contatori della cache. Le nove chiavi di
P5 restano invariate.

#### P10.3 — Selezione LOD e residenza

1. **Radice**: il tile che contiene la camera al lod che soddisfa l'SSE a quella distanza.
2. **Split**: `sse > target` e `lod < maxlod` → `GEO.TILECHILD` per i quattro quadranti;
   altrimenti il tile è foglia.
3. **Poda**: fuori frustum o `d > FAR` → non richiesto (e non contato).
4. **Merge con isteresi**: un nodo **già spezzato** resta spezzato finché `sse > target/2`
   (§P10.1.5); la memoria è un discendente nel set precedente, non i quattro figli
   immediati (un albero profondo ha per figli nodi spezzati, non foglie).
5. **Residenza**: massimo `RESIDENT` tile; espulsione per ultimo uso decrescente, **mai** il
   genitore di un tile in morph (servirebbe da bersaglio).
6. **Richiesta**: foglia non residente → `terrain_source.read` (park) → cache → decodifica →
   heightfield → mesh. Il frame in corso disegna il **genitore** già residente: niente buchi e,
   soprattutto, **niente attese nel render**.

#### P10.4 — Costruzione del tile (riuso di `gm_mesh_surface`)

La costruzione si divide in due metà nette: **la quota è geografia** (sta in `gmbgeo`), **il
vertice è mesh** (sta in `gm_gfx_terrain`). Il confine è una firma: `gm_gfx_terrain.c` riceve
`z33[]` e `dz[]` già calcolati e **non include `gmbgeo.h`**.

1. 33×33 coordinate **globali** del tile (lon/lat esatte, `GEO.TILEEXTENT`) → tabella ENU in
   `double` via `GEO.GEODETICTOECEF` + `GEO.ECEFTOENU`; la quota di ogni nodo è il **bilineare sul
   campo** (`geo_terrain_sample`, cioè `GEO.TERRAINZ`), non il pixel della sorgente: il
   ricampionamento da 256² a 33² lo fa la stessa funzione che risponde a «quanto è alto qui».
2. `gm_mesh_surface(z33, 33, 33, sx, sy, 1, &m)`: topologia e vertici su griglia regolare (il
   riuso: una sola implementazione della griglia, 2 triangoli per cella).
3. **Post-passo** (motivo: `gm_mesh_surface` è piana e non conosce i datum): `m.pos[i] =
   ENU[i]` per la curvatura e la georeferenziazione esatte; `gm_mesh_normals(&m, nrm)`;
   `uv[i] = (i/(n−1), j/(n−1))` per le immagini future.
4. `dz[]` = quota del genitore − quota propria **alle stesse lon/lat**: entrambe le quote vengono
   dal bilineare di `gmbgeo` (il genitore è un campo con passo doppio, o un `geo_terrain_field`
   più grande). `gm_gfx_terrain` non campiona: sottrae, applica il fattore e scrive nei vertici.
5. **Skirts**: anello a `z_min_bordo − skirt`, quattro strisce, `2·(nx+ny) − 4` vertici in più,
   normali dal bordo; si ricostruisce insieme al tile quando cambia il fattore di morph. È
   topologia di mesh, non geografia: sta nel lato mesh (`gmb_terrain_skirt_ring`, oggi in
   `gmb_runtime_c/src/gmb_3d_terrain_mesh.c` per la deviazione dichiarata in §P10.0).
   Consegnata: **128 vertici** e **256 triangoli** in più per tile, 2 m di default.
6. Upload nella scena con le chiamate di P3: nessun formato nuovo, nessun percorso speciale.

#### P10.5 — Lettori (MBTiles / TMS / XYZ)

| Backend | Sorgente | Chiave | Note |
|---|---|---|---|
| `mbtiles` | un file SQLite | `zoom_level, tile_column, tile_row` (**TMS**) | `SELECT tile_data FROM tiles WHERE zoom_level=?1 AND tile_column=?2 AND tile_row=?3`; `metadata('format'\|'bounds'\|'minzoom'\|'maxzoom'\|'encoding')`; `tile_row = 2^z − 1 − y` |
| `tms` | cartella o URL | `{z}/{x}/{y}` con `y` dal basso | `{flipY}` per passare a XYZ |
| `xyz` | cartella o URL | `{z}/{x}/{y}.{ext}` con `y` dall'alto | default; HTTP via `gmb_fetch_curl.c` |

Template: `{z}`, `{x}`, `{y}`, `{flipY}`, `{ext}`. Tile assente (file mancante o HTTP 404) →
**cache negativa** (`.none` con istante, TTL dal registro, default 24 h): non si richiede di
nuovo nella stessa sessione. Errore di rete con cache popolata → si usa la cache e si conta
`terrain_miss` una volta; senza cache → tile vuoto, nessun errore fatale (il terreno buca e si
vede: scelta dichiarata).

Decodifica: `mm_png_read` per PNG (8/16-bit grigio: il caso heightmap), `mm_jpeg_read_scaled`
con `shrink` scelto dal rapporto pixel/vertice (256 px → 33 nodi: `shrink=4` dimezza il tempo
di decodifica, stima dal percorso già esistente, da misurare). Se i decoder accettano solo un
**percorso**, il blob passa dalla cache (scritto atomicamente) e si decodifica da lì: è il
percorso comune a MBTiles e TMS/XYZ. Se invece gli interni leggono già da buffer, si aggiunge
`mm_image_read_mem` a `shared/libs/media` (additiva) e si salta la scrittura — decisione al
primo passo, misurata su un tile.

#### P10.6 — Cache su disco

```
<cache>/<hash-sorgente>/<profile>/<lod>/<x>/<y>.<ext>    blob come arriva (già compresso)
<cache>/<hash-sorgente>/<profile>/<lod>/<x>/<y>.k        lunghezza, crc32, formato, encoding, istante
<cache>/<hash-sorgente>/<profile>/<lod>/<x>/<y>.none     cache negativa (TTL)
```

1. **Hit**: sidecar leggibile, lunghezza e CRC32 coerenti → decodifica, `terrain_hit++`.
2. **Miss**: lettura dalla sorgente → scrittura `y.<ext>.tmp.<pid>` → `rename` → sidecar →
   `terrain_miss++`. Un `.tmp` orfano non è mai un hit.
3. **Corruzione**: CRC diverso → si cancella la coppia e si rilegge dalla sorgente.
4. **Budget**: LRU per istante d'uso, applicata all'apertura e ogni 64 scritture (mai per
   frame); default 256 MB, `SCENE TERRAIN CACHE path$, MB` la cambia. Il conteggio esclude i
   `.none` (costano zero byte, ma si potano per numero: tetto 4096).
5. **`OFFLINE on`**: nessuna apertura di sorgente; i miss diventano tile vuoti e `terrain_miss`
   non cresce (sono *not found offline*, contati a parte nelle statistiche di cache).
6. **Determinismo per i test**: la directory di cache è **sempre** temporanea e per-run; il
   MiniTest fa due passate (miss poi hit) e verifica i contatori, non il tempo.

#### P10.7 — File previsti

| File | Righe | Contenuto | Base della misura o della stima |
|---|---|---|---|
| `shared/libs/geo/include/gmbgeo_terrain.h` | **91 misurate** | handle del campo n×n, extent in gradi, `geo_terrain_new/free/nodes/get_node/set_node/load/sample/node_enu/point_enu` — **fatto in P10.1** | `wc -l`, 2026-12-07 |
| `shared/libs/geo/src/gmbgeo_terrain.c` | **160 misurate** | bilineare in lon/lat con snap al nodo (≤1e-12), nessuna quota fuori extent, ENU per nodo e per punto con l'ellissoide — **fatto in P10.1** | `wc -l`, 2026-12-07 |
| `shared/libs/graphics/src/gm_gfx_terrain.c` + h | **non creato** | **solo spazio mesh**: `dz` di morph, applicazione del fattore ai vertici, skirts sul bordo, ricostruzione sul `gm_mesh` | lo spazio mesh è finito in `native/gmb_runtime_c/src/gmb_3d_terrain_mesh.c` (**65 misurate** + 34 di header) |
| `native/gmb_runtime_c/include/gmb_3d_terrain.h` | **non creato** | stato, sorgenti, selezione | l'API sta in `include/gmb_3d.h` (**989 misurate**, 31 righe con `terrain`) |
| `native/gmb_runtime_c/src/gmb_3d_terrain.c` | **764 misurate** (2026-12-13) | origine ENU, campo, comandi e letture del terreno — **fatto in P10.1–P10.8**; la selezione è in `gmb_3d_terrain_select.c` (**402 misurate**) e la costruzione in `gmb_3d_terrain_build.c` (**584 misurate**) | `wc -l` |
| `native/gmb_runtime_c/src/gmb_3d_terrain_src.c` | **798 misurate** (2026-12-13) | `terrain_source`, MBTiles/TMS/XYZ, cache, negativa, LRU — **fatto in P10.4–P10.7** | `wc -l` |
| `native/gmb_runtime_c/src/gmb_3d_terrain_cache.c` | **non creato** | atomicità, CRC, sidecar, budget | la cache sta dentro `gmb_3d_terrain_src.c` (**798 misurate**) |
| `GMBasic/native/gmb_compiler_c/frontend/src/parser/gmb_parser_stmt_domain.c` (estensione) | **690 misurate** (2026-12-13) | i verbi di `SCENE TERRAIN` accanto ai verbi `SCENE` già lì (30 righe con `terrain`) | `wc -l` |
| `native/gmb_c99native/src/gmb_c99_emit_3d_terrain.c` | **non creato** | emissione dei verbi `SCENE TERRAIN` | l'emissione sta in `gmb_c99_emit_3d.c` (**945 misurate**, 55 righe con `terrain`) |
| `GMBasicSharp/common/StdLib/StdLib.Scene.Terrain.cs` | **non creato** | `RegisterCommand`/`RegisterFunction` + P/Invoke | `StdLib.Scene.cs` (**48 misurate**) + `CommonLib/Numerics/Scene3DNative.cs` (**706 misurate**, 77 righe con `terrain`) |
| `shared/minitests/3d/scene_terrain*.bas` | ~4 file | bilineare, confini, selezione, morph, cache, lettori | 1 file per meccanismo |
| `shared/samples/3d/TerrainWalk.bas` | **104 misurate** (2026-12-13) | sample completo (corpo su un DEM sintetico, quota da `TERRAINZENU`, 5 frame salvati) — **fatto in P10.8** | `wc -l` |
| `shared/minitests/geo/geo_terrain.bas` | **102 misurate** | nodi esatti, centro cella = media dei 4 angoli, bordo, fuori extent, ENU contro `GEODETICTOECEF`+`ECEFTOENU` — **fatto in P10.1** | `wc -l`, 2026-12-07 |
| `shared/samples/Geo/GeoTerrainCamera.bas` | **109 misurate** | sample del lato geo: DEM 5×5 caricato con `TERRAINLOAD`, camera a 300 m sul nodo centrale, culling dei vertici in ENU — **fatto in P10.1** | `wc -l`, 2026-12-07 |

> I file entrano in §7.2 **quando consegnati**, con le righe misurate con `wc -l`, non con
> queste stime.

#### P10.8 — Passi e accettazione

| Passo | Contenuto | Accettazione (misurata) |
|---|---|---|
| P10.1 | **lato geo consegnato 2026-12-07**: heightfield in memoria, bilineare, ENU, `TERRAINZ`/`VALID`/`ORIGIN`/`ENU`/`POINTENU` + MiniTest e sample. **Il tile nella scena è consegnato con il primo blocco di P10.2**; resta la selezione automatica (P10.3) | nodi esatti (≤1e-9), centro cella = media dei 4 angoli, fuori extent senza quota; un vertice noto coincide con `GEO.ENUFRAME` + `GEO.GEODETICTOECEF` — **tutti verdi** in `geo/geo_terrain.bas` su `cc`/`zcc` e in parità. Il «1 tile disegnato su 4 gambe» è misurato da `3d/scene_terrain.bas` (2048 triangoli, `DRAWN > 0`): `il == pcode == vmc == c99n`, `cc == zcc` |
| P10.2 | **selezione SSE, residenza, merge con isteresi e `STATS` consegnati 2026-12-07** (`3d/scene_terrain_select.bas`: 16 tile, 32.768 triangoli, stesse cifre su 4 gambe; 64 tile = 131.072 triangoli, dentro il tetto P5) | per camera fissa l'insieme residente (lod,x,y ordinati) è lo stesso su 4 gambe; `SCENE.STATS` coerente (`terrain_tiles`/`terrain_tris`) |
| P10.3 | morphing quantizzato + skirts | `t=0` → quota del genitore, `t=1` → quota propria, `t=0,5` → media (≤1e-9); due LOD adiacenti con skirts: golden `diff=0`; con `SKIRT 0` la differenza si vede (test negativo) |
| P10.4 | cache su disco (atomicità, CRC, LRU, negativa) | seconda passata `terrain_hit > 0` e zero letture di sorgente; `OFFLINE on` con sorgente rinominata rende lo stesso golden; file troncato → ricostruito, non usato |
| P10.5 | TMS/XYZ su disco | lo stesso PNG letto dai tre percorsi dà lo stesso heightfield (hash); `y` TMS/XYZ coerente (`flipY`); tile assente → `.none` e nessuna seconda richiesta |
| P10.6 | MBTiles (SQLite) | fixture `.mbtiles` generata nel test (PNG scritto con `mm_png_write`, righe inserite dalla superficie SQL) letta in read-only: stessi heightfield di P10.5; `metadata('encoding')` rispettato |
| P10.7 | XYZ su HTTP (opzionale) — **nel gate 3D dal 2026-12-13** | `3d/scene_terrain_http.bas`: server HTTP **locale e in-process** (nessuna rete esterna), cache spenta/accesa, 404 = tile assente, `OFFLINE` che non tocca la rete ed errore di rete catturabile da `TRY`; lettura che parca il task. Nel gate solo su `osx-arm64`, con **lease della porta 8791** (due gate in parallelo non se la contendono) e SKIP dichiarato altrove |
| P10.8 | **consegnato 2026-12-13**: superficie completa, guida, sample, golden, bench | capitolo 4 «Terreno georeferenziato» di `Guide/utente/SCENE-Guida-Utente.md` (verbi, letture, default, errori, guide collegate); `shared/samples/3d/TerrainWalk.bas` (**101 righe**, `parity4` PASS: `il == pcode == vmc == c99n`); 3 golden per RID — `terrain_tile`, `terrain_skirt0`, `terrain_morph` — nel gate `check_3d_oracle.sh`, **23/23 `diff=0`** su `osx-arm64`, `linux-x64` e `linux-arm64` (la coppia skirt — camera bassa fuori dal bordo sud, 70 m e 800 m a sud — differisce di **3552 px**, il morph di **12.865 px**: le due scene provano che fascia e morph arrivano davvero ai pixel); `tools/sh/bench_3d.sh --terrain N` (misura a 640×360 con 4 tile pinnati: **9.216** triangoli dei pinnati e **32.256** della selezione automatica, che la tabella tiene in due colonne; **0,14 ms per tile** di costruzione) |

#### P10.9 — Verifica, rischi, provenienza — **CHIUSO** (2026-12-13)

> **Stato: CHIUSO il 2026-12-13.** I quattro comandi del blocco, eseguiti uno per uno su
> `osx-arm64`, escono **0**:
> 1. `GMB_MINI_ONLY="3d/scene_terrain.bas" bash tools/sh/test_minitests_c99native --cc cc` →
>    `PASS=1 FAIL=0 SKIP=0`;
> 2. `zsh tools/sh/test_minitests_parity.sh "3d/scene_terrain.bas"` → gamba nativa `zcc` con la
>    stessa riga di oracolo, gambe gestite IL/PCode/VM-C **1 test superato, 0 falliti**;
> 3. `bash tools/sh/check_3d_oracle.sh` → **23/23 golden `diff=0`**, «tutte le verifiche PASS»;
> 4. `bash tools/sh/bench_3d.sh --terrain 4` → banco misurato (i numeri nella tabella sotto).
>
> Dopo gli split del dispatcher (`src/gmb_3d_terrain_select.c` e poi
> `src/gmb_3d_terrain_build.c`) si è aggiunto un quinto comando, lo stesso MiniTest con
> `--cc tools/sh/zcc`: stessa riga di oracolo, `PASS=1`, quindi la gamba C regge `cc` e `zcc`.
> Ogni split è stato riverificato con i comandi 1, 3 e 5: il file principale è passato da 1.807
> a 1.346 e poi a **764 righe** (selezione 402, costruzione 584).
>
> **Il passo P10.7 è entrato nel gate 3D dietro `--http`** (comando 3, spento di default): con il
> flag `check_3d_oracle.sh` esegue `3d/scene_terrain_http.bas` con il runner nativo. Il test apre
> un server HTTP **in-process** sulla porta **8791**, quindi il passo prende un **lease** su quella
> porta (mkdir atomica + pid, come `tools/sh/msg_broker.sh`; il lease di una run morta si
> recupera) e dichiara **SKIP** su ogni host diverso da `osx-arm64`. Nessuna rete esterna: il
> server è del test stesso.
> **Costo misurato a cache calda**: gate veloce (senza flag) **3,04 s**, con `--http` **40,25 s**
> (≈ +37 s, di cui ≈31 s è `check_chunk_printfile.sh`, che il runner nativo lancia a ogni
> invocazione; il test HTTP da solo costa ≈5 s). Per questo il passo sta dietro un flag.
> Il comando da solo, per il passo:
> `GMB_MINI_ONLY="3d/scene_terrain_http.bas" bash tools/sh/test_minitests_c99native --cc cc`
> → `PASS=1 FAIL=0 SKIP=0` in ≈42 s, perché il runner nativo esegue sempre anche
> `check_chunk_printfile.sh` (≈31 s): il costo non è del test, è dell'avvio del runner.

Il contratto verificabile del terreno è **§3.4 (`G-*`)** di
[`3D-Specifica-Comportamenti.md`](3D-Specifica-Comportamenti.md): ogni ID ha il suo oracolo
nella tabella §6 della stessa specifica.

```sh
GMB_MINI_ONLY="3d/scene_terrain.bas" bash tools/sh/test_minitests_c99native --cc cc
zsh tools/sh/test_minitests_parity.sh "3d/scene_terrain.bas"
bash tools/sh/check_3d_oracle.sh                 # gate veloce: golden terrain, diff=0 (3,04 s)
bash tools/sh/check_3d_oracle.sh --http          # + passo HTTP P10.7, lease porta 8791 (40,25 s)
GMB_MINI_ONLY="3d/scene_terrain_http.bas" bash tools/sh/test_minitests_c99native --cc cc   # il solo test del passo (~37 s)
bash tools/sh/bench_3d.sh --terrain 4            # tile/s, triangoli, ms di build
```

**Dettaglio misurato** dei comandi:

| Comando | Esito misurato |
|---|---|
| MiniTest `3d/scene_terrain.bas` su `cc` | `PASS=1 FAIL=0 SKIP=0`; oracolo `tz0=300 tz1=200 tz2=0 tris=2304 verts=1217 draw=1 bad=2` |
| parità (`zcc` + IL/PCode/VM-C) | gamba nativa `zcc`: stessa riga dell'oracolo; gambe gestite (`MiniTests_IL_PCode_Parity`): **1 test superato, 0 falliti** |
| `check_3d_oracle.sh` | **23/23 golden `diff=0`** su `osx-arm64` (comprese `terrain_tile`, `terrain_skirt0`, `terrain_morph`), `P1-ORACLE ok=23 diff=0 skip=0`, riepilogo «tutte le verifiche PASS» |
| solo test del passo (`GMB_MINI_ONLY="3d/scene_terrain_http.bas"`) | `PASS=1 FAIL=0 SKIP=0`; **≈42 s**, di cui **≈31 s** è `check_chunk_printfile.sh` che il runner nativo lancia a ogni invocazione |
| `check_3d_oracle.sh --http` (passo P10.7) | `PASS http tile locale (P10.7)` (17 voci PASS, exit 0); oracolo `http= 117.5\|miss= 1\|nf= 0\|hit= 1\|cache= 117.5\|nocache= 0\|net= 2\|off= 0`; **40,25 s** con il passo contro **3,04 s** senza |
| `bench_3d.sh --terrain 4` | 4 tile pinnati lod 14: **9.216** triangoli pinnati; selezione automatica **9.216 / 32.256 / 52.992** a 320×180 / 640×360 / 960×540; build **0,33 / 0,16 / 0,14 ms** per tile; **2.996 / 6.359 / 7.055** tile/s; **188,3 / 47,9 / 24,4** fps mediani |

I 9.216 triangoli pinnati sono 4 × 2.304 (2.048 del tile + 256 dell'anello di skirt), coerenti con
`G-TILE`/`G-SEAM-SKIRT`. Il gate ha girato **solo** su `osx-arm64`: `linux-x64` e `linux-arm64`
restano da CI, quindi non sono dichiarati verificati qui.

| Rischio | Gravità | Mitigazione |
|---|---|---|
| Cuciture visibili fra LOD | alta | morphing + skirts; `G-SEAM-EXACT` per i campi globali, `G-SEAM-SKIRT` dichiarato per le immagini; golden dedicata e test negativo con `SKIRT 0` |
| Thrashing di split/merge | media | isteresi 2× (split 8 px / merge 4 px): si torna foglia solo sotto `target/2`, e «era spezzato» guarda un discendente della selezione precedente |
| Memoria dei residenti | media | 64 × (1089 vertici × (pos+nrm+uv) + dz) ≈ pochi MB, **misurata** con `terrain_bytes`; tetto `RESIDENT` |
| Costo di decodifica per tile | media | `shrink-on-load` JPEG, heightfield 33×33 invece di 256², I/O fuori dal frame (park) |
| Precisione `float` a FAR grande | bassa | ENU in double fino all'upload; 0,01 m a 100 km misurati; ri-ancoraggio fuori perimetro |
| Cache corrotta o parziale | media | `tmp` + `rename`, CRC nel sidecar, ricostruzione al primo errore |
| SQLite e GPM | media | apertura e query solo dentro il task proprietario (§P10.1.10); nessun accesso da T0 |
| Dipendenza da rete nei test | alta | sorgenti nei test solo in memoria o su disco; l'unico passo di rete parla con un server **loopback del test stesso**, con lease della porta 8791 e guardia sull'host |

**Provenienza.** La semantica viene da osgEarth (**MIT**, Pelican Mapping): `Profile`/`TileKey`
(già reimplementati in `shared/libs/geo`, passo 0), `ElevationQuery` bilineare, morphing dei
vertici con fattore per tile, layer `MBTiles`/`TMS`/`XYZ`, `FileSystemCache` con cache
negativa. L'espressione è nostra, come impone [`Provenienza-3D.md`](Provenienza-3D.md)
(«semantica sì, espressione no»): nessun file, tabella o costante copiati.

**Fuori perimetro P10** (candidati a un P11, non voci di accettazione): layer di **immagini**
sulle stesse tile (stesso lettore, secondo canale + UV già pronti), normal map e dettaglio,
ombre del terreno, acqua, ondulazione del geoide (EGM96), ri-ancoraggio dell'origine ENU,
stitching con buffer di indici condivisi (qui solo morph + skirts), scrittura delle quote
nella sorgente, cache compressa (il blob è già compresso), tile vettoriali.

---

### P11 — Oltre il terreno — **chiuso** (2026-12-15)

**Cos'è.** Il perimetro che P10 ha lasciato fuori di proposito, messo in blocchi con la
stessa forma dei blocchi chiusi: una superficie BASIC dichiarata, un'unica implementazione
in `gmb_runtime_c` (§0bis), MiniTest + sample + guida, quattro gambe, e un'accettazione
**misurabile** dentro un gate che esiste già. P11 **non** è una voce di accettazione di
P0–P10: un blocco alla volta, chiuso quando il suo gate è verde.

**Regola di blocco** (la stessa di P10, non una nuova): un blocco tocca C + superficie +
documentazione, e si chiude con (a) il suo MiniTest `il == pcode == vmc == c99n`,
(b) `bash tools/sh/check_3d_oracle.sh` exit 0 con le golden di prima `diff=0`,
(c) A/B `--cc cc` e `--cc tools/sh/zcc` sui sorgenti C toccati,
(d) `bash tools/sh/check_file_size.sh --quiet` verde. Nessun blocco si dichiara chiuso con
un gate rosso, e nessuno sweep: si esegue il file toccato.

| # | Blocco | Superficie | Motore | Accettazione misurata | Costo |
|---|---|---|---|---|---|
| P11.1a | **UV georeferenziate del terreno** — **consegnato 2026-12-14**: le UV di un nodo sono `(lon, lat)` relative all'extent del campo, non `0…1` del tile; con una immagine caricata il rilievo è vestito per intero e ogni tile campiona la sua parte | nessuna superficie nuova: `SCENE TEXTURE "orto.png"`, i tile seguono la texture corrente | `terrain_uv` e riquadro dell'extent in `gmb_3d_terrain_build.c`: **una** formula per i nodi e per l'anello delle skirt; senza campo (sorgente sola) restano locali `0…1`, scelta dichiarata | MiniTest `3d/scene_terrain_drape.bas` → `tiles= 2|drawn= 4096|west= 1|across= 0` (ogni tile uniforme, i due tile diversi), `PASS=1 FAIL=0 SKIP=0` su C99Native **e** su IL/PCode/VM-C, A/B `--cc cc` + `--cc tools/sh/zcc` verde, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**; guida `SCENE-Guida-Utente.md` §4.2 | 1 blocco |
| P11.1b | **Comando esplicito dell'immagine** — **consegnato 2026-12-14**: box geografico dichiarato e slot riservato, così la texture del terreno non dipende dalla texture corrente della scena | `SCENE TERRAIN IMAGE "<file.png>" [, west, south, east, north]` (box omesso = extent del campo), `IMAGE ""` la toglie; lettura `SCENE.TERRAINTEX` = slot in uso (`0` = nessuna) | `gmb_3d_terrain.c` (stato, comando, lettura) + UV dal box dichiarato; PNG da `png_decode` | MiniTest `3d/scene_terrain_image.bas` → `tex0= 1\|tex= 1\|westdiff= 1\|eastsame= 1\|off= 0\|restore= 1\|all= 1\|restore2= 1\|gridtex= 1\|gridpx= 1\|gridgone= 0\|resetkeep= 1` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi | 1 blocco |
| P11.2 | **Ri-ancoraggio dell'origine ENU** — **consegnato 2026-12-14**: quando la camera esce dalla finestra l'origine si sposta sul punto della vista e i tile si ricostruiscono una volta | `SCENE TERRAIN REANCHOR km` (0 = spenta, default) e lettura `SCENE.TERRAINANCHORS()` = riancoraggi dall'ultimo campo | `gmb_scene_terrain_origin` come unica ricostruzione (la via nuova la chiama, non la copia); la camera si rilegge nel frame nuovo (ENU → ECEF → ENU), non si trasla | MiniTest `3d/scene_terrain_reanchor.bas` → `inwin= 0\|moved= 1\|coherent= 1\|tex= 1\|moved2= 2\|coherent2= 1\|offx= 1\|offn= 2\|reset= 0\|render= 1\|lineanch= 1\|linex= 1\|linetiles= 1` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi | 1 blocco |
| P11.3 | **Stitching a indici condivisi** — **consegnato 2026-12-15**: i tile pinnati adiacenti dello stesso passo formano un solo oggetto con i 33 nodi del lato condivisi (un vertice solo) | nessuna (solo motore) | `terrain_rebuild` + `terrain_emit_tris` in `gmb_3d_terrain_build.c` (gruppi `terrain_emit_group`); snapshot per tile (P10.4), morph in place per i tile isolati | MiniTest `3d/scene_terrain_stitch.bas` → `t2= 2\|v2= 2434\|tr2= 4608\|t3= 3\|v3= 3585\|t4= 4\|v4= 4769\|tr4= 9216\|s0= 4\|sv0= 4257\|str= 8192\|draw= 1` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`** | 1 blocco |
| P11.4 | **Ombra del rilievo** — **consegnato 2026-12-15**: il terreno fa ombra a sé stesso (raggi sul campo dalla direzione della luce, risultati in una banda per vertice, nessuna allocazione per frame) | `SCENE TERRAIN SHADOW on\|off` (default off) | nuovo `gmb_3d_terrain_shade.c` sul campo (`geo_terrain_sample`) + termini in `gmb_3d_light_eval` | MiniTest `3d/scene_terrain_shadow.bas` → `offsame= 1\|diff= 1\|litkeep= 1\|dark= 1\|litgt= 1\|on= 7503195\|dark= 1776917\|back= 1\|off= 7503195\|offdark= 7503195` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**; banco `--shadow`: build 0,25→0,73 ms/tile (8 tile), frame mediano 3,72→3,73 / 13,95→13,97 / 26,83→26,96 ms | 2 blocchi |
| P11.5 | **Acqua** — **consegnato 2026-12-15**: un piano d'acqua a una quota dichiarata, con colore per profondità e onda deterministica nel tempo | `SCENE TERRAIN WATER z [, colore]` e `WATER 0` per spegnerla | nuovo `gmb_3d_terrain_water.c`: piano 33×33 in coda (1089 vertici, 2048 triangoli), texture 128×1 per profondità, onda in place al tempo di scena; nessun rasterizzatore nuovo | MiniTest `3d/scene_terrain_water.bas` → `abovekeep= 1\|diff= 1\|shallowdeep= 1\|shallowgt= 1\|deepdiff= 1\|v= 2178\|t= 4096\|shallow= 7446469\|deep= 1854329\|same1= 1\|timediff= 1\|timeback= 1\|tick= 1\|bad= 2\|offsame= 1\|offhash= 1\|offcount= 1` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`** | 2 blocchi |
| P11.6 | **Normal map / dettaglio** — **consegnato 2026-12-15**: una seconda immagine ripetuta sposta la normale per pixel (piano tangente T=est, B=nord, N=vertice) e una mappa piatta lascia il frame identico | `SCENE TERRAIN DETAIL "<png>" [, metri]` (default 64 m, `DETAIL ""` la toglie) | banda UV2 pigra in `gmb_3d_scene_buf.c`; UV2 in metri nel nodo da `gmb_3d_terrain_build.c` (tile, copia, gruppo stitched); clip di u2/v2 in `gmb_3d_frame.c` e campionamento in `gmb_3d_light_eval_n_detail`; raster in `gmb_3d_raster.c` | MiniTest `3d/scene_terrain_detail.bas` → `base= 1776917\|flatkeep= 1\|diff= 1\|bright= 1\|slope= 7503195\|expected= 1\|perioddiff= 1\|bad= 2\|offhash= 1\|offpix= 1\|ondiff= 1\|gridkeep= 1` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`** | 2 blocchi |
| P11.7 | **Scrittura delle quote nella sorgente** — **consegnato 2026-12-15**: il rilievo del campo (`GRID` + `NODE`/`HEIGHTFIELD`) si salva in un tile XYZ/TMS come PNG dell'encoding corrente, atomico (`tmp`+`rename`) e con la cache aggiornata (blob + sidecar, CRC nuovo); un PNG troncato in sorgente è un errore esplicito | `SCENE TERRAIN BAKETILE lod, x, y [, path$]` (`path$` omesso = percorso della `SOURCE` xyz/tms) | `gmb_terrain_src_baketile` in `gmb_3d_terrain_src.c` (encoding 0/1/2, scrittura atomica, cache/CRC); `gmb_scene_terrain_baketile` in `gmb_3d_terrain.c` (campiona il campo 33×33); decodifica fallita esplicita in `gmb_terrain_src_heights` | MiniTest `3d/scene_terrain_baketile.bas` → `z1= 260\|z2= 220\|file= 1\|hit= 1\|miss= 0\|z3= 300\|hits2= 1\|miss2= 0\|crchit= 1\|same= 1\|tms= 300\|tmsflip= 1\|expl= 300\|gray= 300\|gray2= 220\|terr= 300\|terr2= 220\|bad= 2\|bad= 4\|bad= 6\|bad= 8` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`** | 1 blocco |
| P11.8 | **Ondulazione del geoide (EGM96)** — **consegnato 2026-12-15**: quota ortometrica oltre l'ellissoide con modello EGM96 a griglia 15° dichiarato (±15 m, nessun file esterno né rete) | `SCENE TERRAIN GEOID on\|off`, default off | tabella EGM96 15° in `gmb_3d_terrain.c`, `gmb_scene_geoid_n` + `gmb_scene_terrain_geoid` + `terrain_add_geoid`; N sommata ai nodi del tile in `terrain_tile_own` (`gmb_3d_terrain_build.c`); `TERRAINZ`/`TERRAINZENU` restano ortometrici, `TERRAINMORPHZ`/geometria ellissoidali | MiniTest `3d/scene_terrain_geoid.bas` → `field= 100\|off= 100\|diff= 40.4\|model= 1\|known= 1\|fieldkeep= 1\|gridkeep= 1\|resetoff= 1\|back= 1\|bad= 2` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`** | 2 blocchi |
| P11.9 | **Tile vettoriali** — **consegnato 2026-12-15**: feature (`Point`, `LineString`, `Polygon`) lette da un GeoJSON `FeatureCollection` e proiettate sul rilievo del campo, con quota `TERRAINZ` (più `N` se `GEOID on`) | `SCENE TERRAIN VECTOR "<file.json>"` e lettura `SCENE.LINES()` (alias `SCENE.STATS("lines")`) | `gmb_scene_terrain_vector` in `gmb_3d_terrain_src.c`: `gmb_json_validate` + `gmb_json_parse` (lettore JSON condiviso), proiezione `terrain_enu`, accodamento via `gmb_scene_line_o` in un nuovo oggetto `#FFDC40`; atomico | MiniTest `3d/scene_terrain_vector.bas` → `base= 1\|lines0= 0\|lines= 2\|grow= 2\|hash= 1\|pick= 1\|vkeep= 1\|poly= 5\|bad= 2\|bad2= 2\|keep= 5\|stats= 5` su 4 gambe, A/B `cc` + `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`** | 3 blocchi |

**Ordine.** P11.1a → P11.1b → P11.2 → P11.3 → P11.4 → P11.5 → P11.6 → P11.7 → P11.8 → P11.9. Il primo è
il più economico e il più utile (chi ha una sorgente di quote ha quasi sempre anche
un'immagine), e i due blocchi di geometria (P11.3, P11.4) vengono dopo perché cambiano i
vertici che P11.1a e P11.2 devono lasciare invariati: così ogni blocco ha una baseline
verde da confrontare.

**P11.1a — consegnato 2026-12-14.** Il riquadro delle UV è l'extent del campo
(`g_terrain.field`), calcolato una volta per tile; `terrain_uv` è l'unica formula, usata
dai nodi e dall'anello delle skirt. La copiatura dallo snapshot non cambia: le UV sono
nello snapshot perché sono un attributo del vertice. Misurato: `scene_terrain_drape.bas`
→ `tiles= 2|drawn= 4096|west= 1|across= 0` su **quattro** gambe (parità gestita
`Superato!`), A/B `cc` e `tools/sh/zcc` verdi, `check_3d_oracle.sh` exit 0 con le 23
golden `diff=0` (nessuna scena golden del terreno carica una texture, quindi le UV non
la toccano).
> **Divergenza annotata in P11.1a — indagata e chiusa (2026-12-14).** L'annotazione
> diceva che sulle gambe gestite `SCENE SAVE` lascia l'immagine salvata come texture
> **corrente**. Non è così: `gmb_scene_save` chiama solo `gmb_3d_target_capture_png`,
> nessuno slot del banco viene toccato e la texture corrente non cambia (misurato su
> C99Native, IL, PCode e VM/C: `slots_after_save` invariato, pixel identici prima e
> dopo il SAVE, scena dopo SAVE senza `SCENE TEXTURE` bianca). La causa vera è un'altra:
> **il banco texture è per processo** (regola di TEX-SHARE: `SCENE RESET` non lo svuota)
> e le gambe in-process (IL, PCode nel runner xUnit) eseguono più file nello stesso
> processo, quindi un programma «nuovo» vede la texture caricata da quello precedente;
> VM/C e C99Native girano un processo per file e sono puliti. Riprodotto con due MiniTest
> nello stesso processo: IL/PCode danno `fresh= 16711680`, `slots_before= 7` (texture
> ereditata), VM/C `fresh= 16777215`, `slots_before= 8`. **Decisione**: il runtime non
> cambia (`RESET` continua a tenere il banco, serve a TEX-SHARE) e l'harness non cambia;
> il confine è pinnato da `shared/minitests/3d/scene_texture_state.bas`
> (`save_noslot= 1\|save_hash= 1\|tex_save_noslot= 1\|tex_save_hash= 1\|reset_keep= 1`
> su quattro gambe: C99Native `cc` e `tools/sh/zcc`, parità gestita IL/PCode/VM-C), che
> prova che il SAVE non lega nulla e che `SCENE RESET` non tocca il banco.
> **Misure relative, non assolute (correzione 2026-12-14).** La prima stesura stampava
> valori assoluti (`fresh= 16777215`, `slots_before= 8`) e non poteva passare la parità:
> nel gate PCode, IL e VM/C girano nello stesso processo, IL **dopo** PCode, quindi su IL
> il banco era già occupato e dava `fresh= 16711680`, `slots_before= 7` (misurato: parità
> rossa, `PCode: fresh= 16777215` contro `IL: fresh= 16711680`). Ora ogni misura confronta
> prima e dopo (slot liberi e hash del frame), quindi vale sia col banco vuoto sia con
> quello ereditato, e il test è verde su tutte e quattro le gambe.

**P11.1b — consegnato 2026-12-14.** L'immagine del terreno ha un comando proprio: il PNG
va in uno slot del banco scelto **fuori da quello corrente** (`gmb_3d_scene_alloc_texture_slot_other`),
quindi `SCENE TEXTURE "altro.png"` non la sostituisce; `SCENE.TERRAINTEX()` è lo slot in uso
(`0` = nessuna). Il **box** dichiarato è il riquadro delle UV: fuori dal box le celle del tile
portano slot 0 (texture corrente, o sola tinta), così le parti fuori restano senza immagine;
senza box il riquadro è l'extent del campo (P11.1a). `IMAGE ""` e
`SCENE TERRAIN RESET` tolgono l'immagine e **liberano lo slot** (non c'è più il terreno);
`SCENE RESET`, `SCENE CLEAR` e `SCENE TERRAIN GRID` la **conservano**, come conservano il campo —
è materiale del terreno, e il terreno in quei tre resta (GRID conserva anche `SSE`, `RESIDENT`,
morph e skirt). Il PNG passa da `png_decode` (una sola sede: il
decoder di `SCENE TEXTURE`, estratto in `scene_load_png`). Superficie: un verbo nuovo del
terreno con syscall in coda `SCENE_TERRAIN_IMAGE = 606`, `TokenKind.SceneTerrainImage`
(`GMB_TOK_COUNT 2824 → 2825`), lettura FFI in `scene.inc`. Misurato: `scene_terrain_image.bas`
→ `tex0= 1|tex= 1|westdiff= 1|eastsame= 1|off= 0|restore= 1|all= 1|restore2= 1|gridtex= 1|gridpx= 1|gridgone= 0|resetkeep= 1`
su **quattro** gambe (parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi.

**P11.2 — consegnato 2026-12-14.** L'origine ENU ha una **finestra**: `SCENE TERRAIN
REANCHOR km` (`0` = spenta, default). Quando la camera si allontana più di `km` dall'ancora,
`terrain_reanchor_if_far` (in `gmb_3d_terrain.c`, chiamata da `gmb_scene_terrain_update`, cioè
`UPDATE` e `RENDER`) prende il punto geografico della camera nel frame vecchio (ENU → ECEF →
geodetico), chiama **`gmb_scene_terrain_origin`** — la stessa ricostruzione di `TERRAIN
ORIGIN`, non una copia — e riporta la camera nel frame nuovo con ENU → ECEF → ENU: è un
cambio di frame, non una traslazione, e per questo la quota del punto sotto la camera resta
la stessa a meno di 1 m anche a 150 km. `SCENE.TERRAINANCHORS()` è il contatore degli
spostamenti automatici (`TERRAIN RESET` e `GRID` lo azzerano; `TERRAIN ORIGIN` esplicito
non si conta). Superficie: syscall in coda `SCENE_TERRAIN_REANCHOR = 607`,
`TokenKind.SceneTerrainReanchor` (`GMB_TOK_COUNT 2831 → 2832`), lettura FFI `TERRAINANCHORS`
in `scene.inc`. **Limite dichiarato**: oggetti, righe e cose tengono le loro coordinate,
quindi dopo un riancoraggio stanno su un altro punto del terreno; solo il terreno segue la
nuova ancora. Revisione (2026-12-14): il riancoraggio **non scatta** se la scena ha una
`SCENE LINE` (la coda non si taglia: spostare il frame lascerebbe i tile vecchi su uno nuovo, e
il `RENDER` fallirebbe lo stesso) e un `TERRAIN ORIGIN` esplicito più lontano della finestra
viene spostato al primo `UPDATE`/`RENDER`. Anche il blocco da `SCENE LINE` è coperto
dal MiniTest (sezione 6): con un oggetto e un segmento in scena, a 150 km con finestra 100 km
l'`UPDATE` non sposta l'ancora (`lineanch= 1`), non rilegge la camera (`linex= 1`, resta a
x = 150000) e costruisce comunque il terreno nel frame vecchio (`linetiles= 1`). Misurato:
`scene_terrain_reanchor.bas` →
`inwin= 0|moved= 1|coherent= 1|tex= 1|moved2= 2|coherent2= 1|offx= 1|offn= 2|reset= 0|render= 1|lineanch= 1|linex= 1|linetiles= 1`
(due attraversamenti della finestra, 150 km a est e poi 120 km a ovest, un terzo innescato da
`SCENE RENDER`, e il blocco da `SCENE LINE`) su **quattro** gambe (parità gestita
`Superato!`), A/B `cc` e `tools/sh/zcc` verdi. Guida: capitolo 4 di
`SCENE-Guida-Utente.md` (§4.1–§4.5).

**P11.3 — consegnato 2026-12-15.** Due tile **pinnati** adiacenti (stesso lod, lato in
comune) e dello stesso passo di morph formano un **gruppo** in `terrain_rebuild`
(`gmb_3d_terrain_build.c`): un solo oggetto mesh, con i 33 nodi del lato condivisi
(proprietario il tile con `(x, y)` più piccolo; `vidx` traduce nodo → indice oggetto) e
i triangoli di `terrain_emit_tris` che rimandano al vertice condiviso. Le skirt restano
per tile; lo snapshot P10.4 resta per tile (estratto dalla scena con `vidx`/`ring_start`);
il morph in place di P10.4 resta per i tile isolati, mentre un gruppo condiviso si
ricostruisce. I tile della **selezione automatica** restano un oggetto per tile: il loro
passo di morph cambia in place (`G-MORPH`) e il raggruppamento cambierebbe l'origine locale
`float` dei tile — è il limite dichiarato che tiene identiche le golden esistenti.
Superficie: nessuna. Misurato: `scene_terrain_stitch.bas` →
`t2= 2|v2= 2434|tr2= 4608|t3= 3|v3= 3585|t4= 4|v4= 4769|tr4= 9216|s0= 4|sv0= 4257|str= 8192|draw= 1`
(2 tile non adiacenti, poi 3 e 4 in fila: 3×33 vertici di bordo in meno; `SKIRT 0`),
su **quattro** gambe (parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi,
`check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**. Guida: capitolo 4 di
`SCENE-Guida-Utente.md`.

**P11.4 — consegnato 2026-12-15.** L'ombra del rilievo vive in u
`gmb_3d_terrain_shade.c` (`terrain_shadow_grid`, in `gmb_3d_terrain_internal.h`): per ognuno
dei 33×33 nodi del tile lancia 128 passi da 31,25 m (4 km) verso la luce dal campo via
`geo_terrain_sample`, con epsilon 0,5 m; la direzione è quella di `SCENE LIGHT` letta da
`gmb_3d_scene_light_dir_get`, convertita da scena (x est, y alto, z nord) a ENU (est, nord,
alto). Con il sole allo zenit, sotto l'orizzonte, senza campo o con `SHADOW off` i nodi
restano a 255. La banda d'ombra è **un byte per vertice** in `gmb_3d_scene_geom_t.shade`
(255 = in luce, 0 = ombra), allocata pigramente al primo uso come i buffer M-SKIN
(`gmb_3d_scene_shade_touch`/`gmb_3d_scene_shade_buf`), cresce con `reserve_verts` e segue i
vertici come le normali; `terrain_shade_write` la scrive per i tile costruiti, per la
copia dallo snapshot e per i gruppi stitched (lo skirt eredita il nodo). Il vertice porta
il valore nel clip prospettico (`sh` di `gmb_3d_vclip`) fino al raster; il nucleo luce
**abbassa solo il termine direzionale** (`f = amb + (1 − amb)·ndl·shade`): con `shade = 1`
la formula è bit-identica a prima. Nessuna allocazione per frame. Superficie: syscall in
coda `SCENE_TERRAIN_SHADOW = 608`, `TokenKind.SceneTerrainShadow` (`GMB_TOK_COUNT 2832 → 2833`),
flag nella lista ON/OFF (ora dieci verbi, lock `3d/scene_terrain_shadow.bas` con `on` e `off`),
emitter C99, VM/C, IL, PCode e FFI `Scene3DNative.TerrainShadow`. `SHADOW` marca `dirty`
(ricostruzione al prossimo `UPDATE`/`RENDER`), `SCENE LIGHT` chiama
`gmb_3d_terrain_shadow_light_changed()` (ricostruzione se il flag è acceso), `SCENE RESET` e
`TERRAIN RESET` lo spengono, `TERRAIN GRID` lo conserva come morph e skirt.
Misurato: `scene_terrain_shadow.bas` →
`offsame= 1|diff= 1|litkeep= 1|dark= 1|litgt= 1|on= 7503195|dark= 1776917|back= 1|off= 7503195|offdark= 7503195`
(su 4 gambe, parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi; sample
`terrain_field.bas` → `shadow_on= 1|shadow_back= 1`.
Per tenere `gmb_3d_cmd.c` sotto il valore registrato in `file_size_baseline.txt` la facciata
`WORLD` è stata estratta in `gmb_3d_world_cmd.c` (stesso codice, nessuna seconda copia).
Banco misurato (`tools/sh/bench_3d.sh --terrain 2 --frames 20`, poi 8 tile a 320×180): off → on
build 0,11 → 0,19 ms/tile (2 tile) e 0,25 → 0,73 ms/tile (8 tile); il frame mediano resta
3,72 → 3,73 ms (320×180), 13,95 → 13,97 ms (640×360), 26,83 → 26,96 ms (960×540): il costo
dell'ombra è tutto alla costruzione, nessuna allocazione per frame. Guida: capitolo 4 di
`SCENE-Guida-Utente.md`.

**P11.5 — consegnato 2026-12-15.** L'acqua vive in `gmb_3d_terrain_water.c`: un piano
33×33 nodi sull'extent del campo (1089 vertici, 2048 triangoli) accodato **dopo i tile** in
`terrain_rebuild`, quindi oggetto mesh normale senza rasterizzatore nuovo. La quota `z`
deve stare in `(zmin, zmax)` del campo (errore BASIC catturabile altrimenti); `colore` è
`0xRRGGBB`, default `0x2E6FA8`. La texture 128×1 per profondità sta in uno slot del banco
fuori dal corrente: riva chiara a `u=0` (profondità 0), fondo scuro a `u=1` (profondità
massima); le UV sono mappate sui centri dei texel (`(W−1)/W`) perché il campionatore fa
wrap e `u=1` tornerebbe a 0. L'onda è deterministica: due sinusoidi in metri sul piano ENU
(`4·sin(0.035x+0.02z+1.5t) + 2·sin(0.05x−0.04z−2.3t)`), `t` da `gmb_scene_time_now()`;
a ogni `RENDER` `gmb_3d_terrain_water_tick()` riscrive quota, normali e AABB in place,
nessuna allocazione per frame. `WATER 0` spegne e libera lo slot; `SCENE RESET`,
`TERRAIN RESET` e `GRID` la spengono. Superficie: syscall in coda
`SCENE_TERRAIN_WATER = 609`, `TokenKind.SceneTerrainWater` (`GMB_TOK_COUNT 2833 → 2834`),
emitter C99, VM/C (lista catturabile), IL, PCode e FFI `Scene3DNative.TerrainWater`.
Misurato: `scene_terrain_water.bas` →
`abovekeep= 1|diff= 1|shallowdeep= 1|shallowgt= 1|deepdiff= 1|v= 2178|t= 4096|shallow= 7446469|deep= 1854329|same1= 1|timediff= 1|timeback= 1|tick= 1|bad= 2|offsame= 1|offhash= 1|offcount= 1`
(su 4 gambe, parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi; sample
`terrain_field.bas` → `water_on= 1|water_off= 1`.

**P11.6 — consegnato 2026-12-15.** La normal map vive come **seconda immagine** del
terreno: `SCENE TERRAIN DETAIL "file.png" [, metri]` (`metri` = periodo di ripetizione,
default **64**, `0 < metri ≤ 100000`; `DETAIL ""` toglie e libera lo slot) la carica in uno
slot del banco scelto fuori da quello corrente, quindi non sostituisce l'immagine del
terreno e `SCENE TEXTURE` non la tocca; un PNG illeggibile o un periodo non valido
lasciano lo stato di prima. La banda **UV2** (`g_geom.uv2`, due float per vertice) nasce
al primo DETAIL come la banda d'ombra (`gmb_3d_scene_uv2_touch/buf`) e cresce con i
vertici; `terrain_build.c` scrive per ogni nodo `(est, nord) / metri` (tile singolo, copia
dallo snapshot, gruppo stitched; lo skirt eredita il nodo), così due tile adiacenti ripetono
senza cuciture. Il clip prospettico porta `u2/v2` come `u/v`; il raster, con
`SCENE LIGHT` attiva, chiama `gmb_3d_light_eval_n_detail` in `gmb_3d_frame.c`, che
campiona la mappa e ruota la normale nel piano tangente (T = est proiettato nel piano
della faccia, B = T × N, N = normale del vertice) prima del nucleo luce. I byte decodificano
`(c − 128)/127`: `(128,128,255)` dà la normale identica (frame bit-identico), `(255,128,255)`
la inclina di 45° verso est (N·L = 0,7071). Superficie: syscall in coda
`SCENE_TERRAIN_DETAIL = 610`, `TokenKind.SceneTerrainDetail` (`GMB_TOK_COUNT 2834 → 2835`),
emitter C99, VM/C (lista catturabile), IL, PCode e FFI `Scene3DNative.TerrainDetail`.
`DETAIL` segue la regola dell'immagine: `GRID`, `SCENE RESET` e `SCENE CLEAR` lo
conservano; `DETAIL ""` e `SCENE TERRAIN RESET` lo tolgono. Asset: `terrain_normal_flat.png`
e `terrain_normal_east.png` in `shared/minitests/3d/` (e la mappa inclinata in
`shared/samples/3d/`). Misurato: `scene_terrain_detail.bas` →
`base= 1776917|flatkeep= 1|diff= 1|bright= 1|slope= 7503195|expected= 1|perioddiff= 1|bad= 2|offhash= 1|offpix= 1|ondiff= 1|gridkeep= 1`
su **quattro** gambe (parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi,
`check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**; sample `terrain_field.bas` →
`detail_on= 1|detail_off= 1`.

**P11.7 — consegnato 2026-12-15.** `SCENE TERRAIN BAKETILE lod, x, y [, path$]`
salva il **rilievo del campo** (`GRID` + `NODE`/`HEIGHTFIELD`) in un tile XYZ/TMS. La
funzione `gmb_scene_terrain_baketile` in `gmb_3d_terrain.c` valida `lod/x/y`, esige un
campo e campiona i 33×33 nodi; `gmb_terrain_src_baketile` in `gmb_3d_terrain_src.c`
codifica i pixel con l'encoding corrente (`0` grigio × scala, `1` terrarium, `2`
terrain-rgb, arrotondamento al passo e clamp), riga 0 = nord, e scrive il PNG su
`<file>.tmp.<pid>` con `save_png_rgb24` + `rename` (crea le cartelle mancanti). Senza
`path$` la destinazione viene dalla `SOURCE` `xyz`/`tms` (template o cartella, `flipY`
per TMS); HTTP/MBTiles richiedono `path$` esplicito. Con la cache accesa aggiorna
blob e sidecar `.k` (CRC nuovo) e toglie la negativa `.none`, quindi la lettura
successiva è un **hit** con le quote nuove; la coda dei tile si ricostruisce al
prossimo `UPDATE`/`RENDER`. In `gmb_terrain_src_heights` un PNG presente ma
illeggibile (troncato/corrotto) ora imposta `SCENE TERRAIN SOURCE: PNG non
decodificabile o troncato` e fallisce, invece di trattarlo come tile assente; il
messaggio arriva a `TILE`/`UPDATE` e si cattura con `TRY`. Superficie: syscall in coda
`SCENE_TERRAIN_BAKETILE = 611`, `TokenKind.SceneTerrainBaketile` (`GMB_TOK_COUNT
2835 → 2836`), emitter C99, VM/C (lista catturabile), IL, PCode e FFI
`Scene3DNative.TerrainBakeTile`. Misurato: `scene_terrain_baketile.bas` →
`z1= 260|z2= 220|file= 1|hit= 1|miss= 0|z3= 300|hits2= 1|miss2= 0|crchit= 1|same= 1|tms= 300|tmsflip= 1|expl= 300|gray= 300|gray2= 220|terr= 300|terr2= 220|bad= 2|bad= 4|bad= 6|bad= 8`
su **quattro** gambe (parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi,
`check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**; sample `terrain_field.bas` →
`baked= 260|bakehit= 1|bakemiss= 0`.

**P11.8 — consegnato 2026-12-15.** `SCENE TERRAIN GEOID on|off` (default spento)
interpreta le quote del campo e della sorgente come **ortometriche** e somma ai nodi
di ogni tile l'ondulazione `N(lon, lat)` del geoide EGM96: modello dichiarato a
griglia **15°** (13 righe × 24 colonne, −90°…+90° e −180°…+165°, interpolazione
bilineare con wrap sul meridiano), tolleranza dichiarata **±15 m**, nessun file
esterno né rete. Al centro del tile lod 14 (8704, 4608) `N = 40.404 m` contro
`43.4167 m` di EGM96. `gmb_scene_geoid_n`, `terrain_add_geoid` e
`gmb_scene_terrain_geoid` vivono in `gmb_3d_terrain.c`; `terrain_tile_own` in
`gmb_3d_terrain_build.c` chiama `terrain_add_geoid` per il campo e, se il tile non
è un buco, per la sorgente. `SCENE.TERRAINZ`/`TERRAINZENU` e `BAKETILE` restano
ortometrici; `TERRAINMORPHZ`, vertici, normali e ombra sono ellissoidali `H + N`.
`GRID` conserva il flag; `SCENE RESET` e `SCENE TERRAIN RESET` lo spengono;
cambiarlo invalida lo snapshot e ricostruisce la coda al prossimo `UPDATE`/`RENDER`.
Superficie: `SCENE_TERRAIN_GEOID = 612`, `TokenKind.SceneTerrainGeoid`
(`GMB_TOK_COUNT 2836 → 2837`), emitter C99, VM/C (lista catturabile), IL
(`IlProgramCompiler.Scene.cs`), PCode e FFI `Scene3DNative.TerrainGeoid`.
Misurato: `scene_terrain_geoid.bas` →
`field= 100|off= 100|diff= 40.4|model= 1|known= 1|fieldkeep= 1|gridkeep= 1|resetoff= 1|back= 1|bad= 2`
su **quattro** gambe (parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc` verdi,
`check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**; sample `terrain_field.bas` →
`geoid_diff= 40.4|geoid_known= 1|geoid_off= 1`.

**P11.9 — consegnato 2026-12-15.** `SCENE TERRAIN VECTOR "file.json"` legge un
GeoJSON `FeatureCollection` (`features[].geometry`: `Point` = segmento nullo,
`LineString` = N−1 segmenti, `Polygon` = anelli chiusi con un segmento per lato e
senza duplicare la chiusura già presente) con il lettore JSON condiviso
(`gmb_json_validate` + `gmb_json_parse`); ogni `[lon, lat]` passa da
`geo_terrain_sample` (quota del campo; con `GEOID on` si somma `gmb_scene_geoid_n`
come ai vertici dei tile) e da `terrain_enu` (scena x=est, y=alto, z=nord). I
segmenti vanno in un **nuovo oggetto** `#FFDC40` a luce piena tramite
`gmb_scene_line_o`, senza cambiare l'oggetto corrente; `SCENE.LINES()` (e
`SCENE.STATS("lines")`) legge `g_scene.nl`. La proiezione in un array temporaneo
precede riserva e accodamento, quindi un errore (file, JSON, `features`, tipo di
geometria, coordinate non valide o fuori dal campo, campo/ancora mancanti) non
cambia la scena. Come `SCENE LINE`, i segmenti impediscono i tagli/ricostruzioni
della coda del terreno finché restano in scena. Superficie:
`SCENE_TERRAIN_VECTOR = 613`, `TokenKind.SceneTerrainVector`
(`GMB_TOK_COUNT 2837 → 2838`), emitter C99, VM/C (lista catturabile), IL
(`IlProgramCompiler.Scene.cs`), PCode e FFI `Scene3DNative.TerrainVector`;
lettura FFI `SCENE.LINES` in `shared/include/scene.inc`. Misurato:
`scene_terrain_vector.bas` →
`base= 1|lines0= 0|lines= 2|grow= 2|hash= 1|pick= 1|vkeep= 1|poly= 5|bad= 2|bad2= 2|keep= 5|stats= 5`
su **quattro** gambe (parità gestita `Superato!`), A/B `cc` e `tools/sh/zcc`
verdi, `check_3d_oracle.sh` exit 0 con le **23 golden `diff=0`**; sample
`terrain_field.bas` →
`vector0= 0|vector1= 2|vector2= 5|vector_draw= 1|vector_bad= 2`.

**Voci chiuse senza lavoro.** *Cache compressa*: non si fa — il blob è già un PNG (o un
blob MBTiles) e la cache non lo ricomprime; una seconda compressione costerebbe CPU per
risparmiare disco già compresso. *Layer di immagini PER TILE* (una immagine per ogni tile,
come in osgEarth): non si fa in P11.1a/P11.1b, che vestono una immagine unica sull'extent; il banco
texture ha otto slot e i tile residenti possono essere 256, quindi il caso per-tile chiede
un banco dimensionato sulle tile — è una voce a sé, da decidere dopo P11.1 con la sua
misura di memoria.

**Fuori da P11, perché non è codice del motore.** (1) La **revisione indipendente** della
provenienza (riga 1 di §12) richiede un revisore che non ha letto il riferimento: non si
sostituisce con una rilettura dello stesso autore. (2) Le **golden 2D** e il **perimetro
Windows** (riga 10 di §12) sono del gate 2D e del porting POSIX, non del 3D.

---

### PH — Hardware con parità (8–12 gg) — **fuori numerazione: ultimo, o mai**

Sta in fondo di proposito: non compare nella sequenza P0–P9 e non è un requisito per nessuna fase precedente.

* Livello 1: `SDL_RenderGeometry` (SDL ≥2.0.18): attributi per vertice, **senza depth** → sort per oggetto; HUD/particelle/UI 3D.
* Livello 2: present **Vulkan/Metal** esistente o GL caricato a runtime (proc address) con pipeline depth.
* `SCENE HARDWARE|SOFTWARE`, default `auto`, `SCENE.HWAVAIL`.
* **Gate**: `tools/sh/check_3d_renderers.sh` confronta 10 scene: media ≤2/255, pixel diversi ≤2% (bordi); GPU assente = **SKIP dichiarato**, non verde finto.
* **Accettazione**: parità nei limiti; nessun crash senza GPU; `SCENE.RENDERER` coerente.

**Consegnato il 2026-12-15.** Livello 2 su macOS: `src/gmb_3d_hw.c` (**767 righe**) crea
un contesto OpenGL 3.2 core **offscreen** con CGL e carica le funzioni GL/CGL a runtime con
`dlopen`/`dlsym` da `OpenGL.framework` (nessun framework in più nel link); fuori da macOS
`gmb_3d_hw_available()` torna 0 e il renderer resta software. Pipeline: FBO RGBA8 + depth24,
fondo e cielo software come texture fullscreen, triangoli già clippati/cullati da
`gmb_3d_mesh_draw_env` con luce per vertice (`gmb_3d_light_eval`/`_n`/`_n_shadow`), texture
nearest/bilineare, masked, traslucente e tinta; segmenti `SCENE LINE` in `GL_LINES` con lo
stesso clip e bias (`d*1.02+0.02`); readback RGBA→ARGB prima di `HASH`/`SAVE`/`PRESENT`.

Superficie: `SCENE SOFTWARE|HARDWARE` (zero argomenti) e letture `SCENE.HWAVAIL()` /
`SCENE.RENDERER()`; default `auto` = hardware solo con `HWAVAIL=1` **e** video reale, quindi i
MiniTest headless restano software; `SCENE HARDWARE` esplicito usa CGL anche headless ed è un
errore catturabile se GPU/OpenGL manca (`SCENE HARDWARE: renderer hardware non disponibile`);
la scelta sopravvive a `RESET`/`CLEAR`. I due comandi hanno TokenKind dedicati (`SceneHardware`,
`SceneSoftware`), syscall VM/C `614`/`615`, mapping C#/IL/PCode e FFI in `scene.inc` +
`Scene3DNative.cs`; i file runtime toccati restano in soglia (`gmb_3d_cmd.c` **1829** con
baseline aggiornata, `gmb_3d_frame.c` **975**, `gmb_3d_light.c` **427**, `gmb_3d_line.c` **146**).

Ramo senza GPU (`HWAVAIL=0`) verificabile in modo ripetibile anche su macchina con GPU: la voce
`scene.no_gpu` del registro opzioni (`AI SET OPTION "scene.no_gpu", "1"`, mai una variabile
d'ambiente; `""`/`0`/`off` la spegne) forza `gmb_3d_hw_available()` a 0 senza alterare la sonda
reale in cache, così `SCENE HARDWARE` resta l'errore catturabile, `SCENE.RENDERER()=0` e il render
software funziona. Gate e MiniTest la usano e stampano `sim= 1`.

Gate: `tools/basic/check_3d_renderers.bas` confronta **10 scene 64×48** SOFTWARE/HARDWARE con
`SCENE.PIXEL` e `tools/sh/check_3d_renderers.sh` pretende media ≤ 2/255 e pixel diversi ≤ 2%
(con `DRAWN > 0` per scena). Misura del 2026-12-15: 9 scene a media **0,00–0,04/255** con 0 pixel
oltre soglia, scena con `SCENE LINE` a media **0,90/255** e **1%** di pixel diversi; `HWAVAIL=0`
= SKIP dichiarato con i criteri invariati, con il ramo simulato verificato sempre (`sim= 1`).
MiniTest `3d/scene_renderer.bas` →
`avok= 1|auto= 0|sw= 1|hw= 1|par= 1|res= 1|back= 1|sim= 1`; sample
`shared/samples/3d/RendererBackend.bas`; guida `Guide/utente/SCENE-Guida-Utente.md`
(§ `SCENE SOFTWARE` · `SCENE HARDWARE`) e specifica `M-HW-*`. Verifica eseguita: MiniTest
`scene_renderer` PASS su C99Native con `cc` e `tools/sh/zcc` e parità `il == pcode == vmc == c99n`;
sample `RendererBackend` PASS su quattro gambe; `check_3d_renderers.sh` exit 0; `check_3d_oracle.sh`
exit 0 con le **23 golden `diff=0`**; `gen_c_tokenkind --check` e `check_enum_ids` verdi. Limiti
dichiarati: in hardware `PICK`, contatore `pixels` di `STATS`/`PIXELS`, normal map di dettaglio,
`DEBUG` wireframe/normali e `AA` restano software o non si applicano; l'overlay del frustum resta
software dopo il readback.

---

### Luci colorate + tonemap — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Luce colorata (`M-LIGHT-COLOR`)**: `SCENE LIGHT dx, dy, dz, livello [, r, g, b]` — stessa
  syscall `SCENE_LIGHT` con due arità (`4`/`7`, nessun TokenKind nuovo); con 7 argomenti il colore
  `0…255` per canale (clampato e arrotondato; `NaN`/`Inf` → errore `SCENE LIGHT: colore non finito`)
  pesa solo sul termine direzionale; le lampade restano additive neutre e l'ambiente di `40`
  resta neutro. La forma a 4 argomenti riporta il colore a bianco. Per faccia:
  `dcol = livello·col/255`, `luce_c = round(40 + (dcol−40)·cos/255)` in `gmb_3d_scene.lit_rgb`
  (3 byte/triangolo allocati pigramente, `STATS("bytes")` invariato senza colore); con normali di
  vertice: `luce_c = round(lv_c·(1−k+k·f·col/255))`. Stato di materiale che sopravvive a `RESET`.
* **Tonemap (`M-TONE`)**: opzione del registro `scene.tone` via `AI SET OPTION "scene.tone", "1"`
  (nessuna variabile d'ambiente; `""`/`0`/`off`/`false`/`no` spento, letto a ogni `RENDER`):
  Reinhard esposto 2 sul frame intero, `out = (1022c + 255)/(510 + 4c)` (bianco 255→170), dopo
  il readback hardware e prima di `DEBUG`/`HASH`/`SAVE`/`PIXEL`. Software e hardware danno gli
  stessi byte.
* **File**: luce spostata da `gmb_3d_frame.c` a `src/gmb_3d_light.c` (**427 righe**: nucleo
  scalare invariato byte-per-byte + nucleo RGB, facce, tonemap); `gmb_3d_cmd.c` **1829** (baseline
  da 1809 a 1829; portato a 1845 da M-SHADOWS); `gmb_3d_raster.c` e `gmb_3d_hw.c` con ramo RGB; `gmb_3d_scene_buf.c` con
  `lit_rgb` pigra; superficie sulle 4 gambe (`gmb_c99_emit_3d.c`, parser C#,
  `IlProgramCompiler.Scene.cs`, `IlRuntime.Scene.cs`, `Scene3DNative.LightColor`,
  `PCodeProcessor.Syscalls.cs`, `gmb_vm_core.c` `vm_sys_scene_light`).
* **Verifica**: MiniTest `3d/scene_light_color.bas` →
  `white7= 16777215|col= 16744448|face= 65344|amb= 2631720|hdiff= 1|toned= 11184810|tonered= 11141120|tonebg= 1779518|off= 16777215|hoff= 1|keep= 16711680|neutral= 16777215`
  (C99Native con `cc` e `tools/sh/zcc`, parità `il == pcode == vmc == c99n`); sample
  `shared/samples/3d/ColorLightTone.bas` su quattro gambe; confronto hardware/software esatto
  (media 0,00/255, 0 pixel oltre soglia) su facce colorate, normali colorate e tonemap;
  regressione `scene_light`, `scene_light_pixel`, `scene_lamp_point_spot`, `scene_colormap`,
  `scene_stats` PASS. Guida `Guide/utente/SCENE-Guida-Utente.md` (§ luce colorata e tonemap).

### Ombre (shadow map low-res, PCF-lite) — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Comando**: `SCENE SHADOWS 0..2` — `0` spento (default), `1` mappa dura, `2` PCF 2×2. Stato del modulo 3D che sopravvive a `RESET`/`CLEAR` come `DEBUG`/`AA`/`PICK`; modo fuori `0..2` = errore esplicito `SCENE SHADOWS: modo 0..2 (0 spento, 1 dura, 2 PCF)`.
* **Modello**: mappa di profondità ortografica 64×64 (`GMB3D_SHADOW_RES`) ricostruita a ogni `SCENE RENDER` lungo la direzione di `SCENE LIGHT`, sull'AABB mondo della geometria effettivamente disegnata (LOD/instancing/skinning come il disegno), in un solo stato statico senza allocazioni; bias costante `0.02` in profondità normalizzata (scelto per non auto-ombreggiare i piani inclinati nella PCF).
* **Applicazione**: `env->shadow` (`gmb_3d_shadow_t*`, NULL = spente) viaggia in `gmb_3d_env_t`: il nucleo luce (`gmb3d_light_core`/`gmb3d_light_core_rgb`) moltiplica `shade` per il fattore della mappa, che attenua il solo termine direzionale (l'ambiente resta: 40 per faccia, 18% con normali di vertice); `gmb_3d_light_faces` scala `q` al centro della faccia (in ombra resta l'ambiente 40). Senza `SCENE LIGHT` o senza geometria la mappa è NULL; con `SHADOWS 0` i byte del frame sono quelli di prima (golden/oracle invariati).
* **File**: nuovo `src/gmb_3d_shadow.c` (**265 righe**); `gmb_3d_light.c` **448** (fattore ombra nei due nuclei e nelle facce); `gmb_3d_cmd.c` **1845** (baseline 1829→1845, `gmb_scene_shadows`, preparazione in `gmb_scene_render`); `gmb_3d_internal.h`/`include/gmb_3d.h`; superficie sulle 4 gambe (`TokenKind.SceneShadows`, `gmb_tokenkind.h`, parser C, `gmb_c99_emit_3d.c`, parser/compiler C#, `SysCall.SCENE_SHADOWS = 616`, `gmb_syscall_codes.h`, `vm_sys_scene_shadows`, `PCodeProcessor.Syscalls.cs`, `IlProgramCompiler.Scene.cs`, `IlRuntime.Scene.cs`, `Scene3DNative.Shadows`).
* **Verifica**: MiniTest `3d/scene_shadows.bas` →
  `h0= 2067089004|flit0= 13948116  fsh0= 13948116|fh1= 1338741032|flit1= 13948116  fsh1= 2631720|n0= 2801957303|nlit0= 14013909  nsh0= 14013909|nh1= 1025540823|nlit1= 14013909  nsh1= 3026478|nh2= 1024319970|nmid= 2  nmidpx= 8553090  nmid0= 14013909  nmidsh= 3026478|keep= 2631720|err= 2|hz= 2801957303`
  (C99Native con `cc` e `tools/sh/zcc`, parità `il == pcode == vmc == c99n`); sample `shared/samples/3d/ShadowMap.bas` su quattro gambe; `check_3d_oracle.sh` con le 23 golden `diff=0`; `scene_census.bas` senza lacune; guida `Guide/utente/SCENE-Guida-Utente.md` (§ `SCENE SHADOWS`) e specifica `M-SHADOWS`.

### Post-FX (vignette, FXAA-lite) — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Comando**: `SCENE FX 0..3` — `0` spento (default), `1` vignette, `2` FXAA-lite, `3` entrambi (prima vignette, poi FXAA). Stato del modulo 3D che sopravvive a `RESET`/`CLEAR` come `SHADOWS`/`DEBUG`/`AA`/`PICK`; modo fuori `0..3` = errore esplicito `SCENE FX: modo 0..3 (0 spento, 1 vignette, 2 FXAA, 3 entrambi)`.
* **Applicazione**: `gmb_3d_fx_apply` in `src/gmb_3d_fx.c` (unica fonte, §0bis), chiamata da `gmb_scene_render` dopo il readback hardware e il tonemap e prima dell'overlay `DEBUG`/hash: `PIXEL`/`HASH`/`SAVE` vedono il frame finito e software/hardware danno gli stessi byte. Vignette intera: `f = 255 − 150·d2/maxd` (angoli `105`, centro `255`), canale `round(c·f/255)`. FXAA-lite: luma `(77R+150G+29B)>>8`, contrasto con almeno un vicino ortogonale `≥ 24` → media 5 punti `(2·centro + 4 vicini + 3)/6`, altrimenti pixel invariato; solo in questo modo alloca una copia temporanea del frame (liberata subito). Con `FX 0` nessuna allocazione e frame identico a prima (golden/oracle invariati).
* **File**: nuovo `src/gmb_3d_fx.c` (**118 righe**); `gmb_3d_cmd.c` **1848** (baseline 1845→1848, chiamata in `gmb_scene_render`); `gmb_3d_internal.h`/`include/gmb_3d.h`; superficie sulle 4 gambe (`TokenKind.SceneFx`, `gmb_tokenkind.h`, parser C, `gmb_c99_emit_3d.c`, parser/compiler C#, `SysCall.SCENE_FX = 617`, `gmb_syscall_codes.h`, `vm_sys_scene_fx`, `PCodeProcessor.Syscalls.cs`, `IlProgramCompiler.Scene.cs`, `IlRuntime.Scene.cs`, `Scene3DNative.Fx`).
* **Verifica**: MiniTest `3d/scene_fx.bas` →
  `f0= 2360617477  c= 16777215  k= 988969  e6= 988969  e7= 16777215|f1= 1301435053  c= 16777215  k= 395537  e6= 857124  e7= 15329769|f2= 3812651173  c= 16777215  k= 988969  e6= 3620429  e7= 14145755|f3= 4035557838  c= 16777215  k= 395537  e6= 3291205  e7= 12961481|keep= 1301435053  kc= 395537|err= 2  eh= 1301435053|fz= 2360617477  c= 16777215  k= 988969  e6= 988969  e7= 16777215`
  (C99Native con `cc` e `tools/sh/zcc`, parità `il == pcode == vmc == c99n`); sample `shared/samples/3d/PostFX.bas` su quattro gambe; `check_3d_oracle.sh` con le 23 golden `diff=0`; guida `Guide/utente/SCENE-Guida-Utente.md` (§ `SCENE FX`) e specifica `M-FX`.

### Particelle (billboard) — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Comando**: `SCENE PARTICLE n, x, y, z, size, r, g, b` — particella billboard nello slot `n` (`0..63`, 64 slot; riscrivere lo slot lo sostituisce). Quadrato di lato `size` centrato in `(x, y, z)`, rivolto alla camera (assi destro/alto della vista), colore `0..255` clampato e arrotondato, opaco e con depth test. Errori espliciti: slot fuori `0..63`, posizione/lato/colore non finiti, lato non positivo.
* **Modello**: `gmb_3d_particles_draw` in `src/gmb_3d_particle.c` (unica fonte, §0bis) costruisce il quad nello spazio mondo e lo disegna con `gmb_3d_mesh_draw_env`: clip, depth test, lampade, fog e color map sono gli stessi di ogni altra mesh, e software e hardware danno gli stessi byte. Disegnata dopo gli oggetti opachi e prima di thing/traslucidi; una scena di sole particelle si disegna; non pickabile. Stato della scena azzerato da `RESET`/`CLEAR`; nessuna allocazione per frame.
* **File**: nuovo `src/gmb_3d_particle.c` (**127 righe**); `gmb_3d_cmd.c` **1856** (baseline 1848→1856, reset/clear, controllo scena vuota, chiamata in `gmb_scene_render`); `gmb_3d_internal.h`/`include/gmb_3d.h`; superficie sulle 4 gambe (`TokenKind.SceneParticle`, `gmb_tokenkind.h`, parser C, `gmb_c99_emit_3d.c`, parser/compiler C#, `SysCall.SCENE_PARTICLE = 618`, `gmb_syscall_codes.h`, `vm_sys_scene_particle`, `PCodeProcessor.Syscalls.cs`, `IlProgramCompiler.Scene.cs`, `IlRuntime.Scene.cs`, `Scene3DNative.Particle`).
* **Verifica**: MiniTest `3d/scene_particle.bas` →
  `p0= 954468504  c= 16711680  k= 988969  e10= 988969  e11= 16711680|p1= 2932350360  c= 65280|p2= 811339544  c= 16711808|occ= 16777215|front= 16711680|reset= 16777215|before= 16711680|clear= 255|err= 2  err2= 2  ec= 16711680`
  (C99Native con `cc` e `tools/sh/zcc`, parità `il == pcode == vmc == c99n`); sample `shared/samples/3d/Particles.bas` su quattro gambe; guida `Guide/utente/SCENE-Guida-Utente.md` (§ `SCENE PARTICLE`) e specifica `M-PARTICLE`.

### Tilt vero (roll della camera) — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Comando**: `SCENE CAMERA x, y, z, yaw, pitch [, roll]` — la forma a 5 argomenti resta quella di sempre e riporta il roll a `0`; la sesta forma aggiunge il roll in gradi attorno alla direzione di vista. `roll` finito (altrimenti errore `SCENE CAMERA: coordinate non finite`), nessun limite angolare; `TURN`/`MOVE`/`LIFT` conservano il roll, `RESET` lo azzera.
* **Modello**: `gmb_3d_m4_view_roll` in `src/gmb_3d_scene.c` (unica fonte, §0bis) costruisce la vista storica con `gmb_3d_m4_look_at` e, se `roll != 0`, ruota gli assi destro/alto attorno alla direzione di vista; con `roll = 0` i bit sono quelli di prima (golden invariate). La stessa vista alimenta mesh, particelle, thing, pick, debug e il tronco della selezione del terreno (`gmb_3d_terrain_select.c`); il cielo ruota con `gmb_3d_sky_fill_roll` (`gmb_3d_frame.c`).
* **File**: `gmb_3d_cmd.c` **1866** (baseline 1856→1866, stato `g_scene_roll`, `gmb_scene_camera_roll`, vista e cielo); `gmb_3d_scene.c` **196** (`gmb_3d_m4_view_roll`); `gmb_3d_frame.c` **1018** (`gmb_3d_sky_fill_roll`); `gmb_3d_terrain_select.c` **420** (stessa vista); `gmb_3d_internal.h`/`include/gmb_3d.h`; superficie sulle 4 gambe (`gmb_c99_emit_3d.c`, parser/compiler C#, `IlProgramCompiler.Scene.cs`, `IlRuntime.Scene.cs`, `Scene3DNative.CameraRoll`, `PCodeProcessor.Syscalls.cs`, `gmb_vm_core.c` `vm_sys_scene_camera`; stesso `TokenKind.SceneCamera` e stessa syscall `SCENE_CAMERA`, arità 5/6).
* **Verifica**: MiniTest `3d/scene_camera_roll.bas` →
  `h0= 654979575  L= 988969  R= 16711680  T= 65280  B= 988969|h90= 660948403  L= 988969  R= 65280  T= 255  B= 16711680|hm90= 3078004471  L= 988969  R= 988969  T= 16711680  B= 255|back= 654979575  L= 988969|keep= 660948403|err= 2  eh= 660948403`
  (C99Native con `cc` e `tools/sh/zcc`, parità `il == pcode == vmc == c99n`); sample `shared/samples/3d/CameraRoll.bas` su quattro gambe; `check_3d_oracle.sh` con le 23 golden `diff=0`; guida `Guide/utente/SCENE-Guida-Utente.md` (§ `SCENE CAMERA`) e specifica `M-TILT`.

### Buchi fra piani sovrapposti (`WORLD PORTALHOLE`) — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Comando**: `WORLD PORTALHOLE settore, x0, y0, x1, y1, to` apre un buco rettangolare tra due settori sovrapposti; `settore` e `to` vengono normalizzati in `a` basso / `b` alto. Lettura `WORLD.HOLES(settore)` = numero di buchi che toccano il settore (`0` se inesistente o senza mondo).
* **Validazione**: settori esistenti e distinti, coordinate finite, `x0 < x1` e `y0 < y1`, `b.floor_z == a.ceil_z` entro `1e-4`, tutti e quattro gli angoli dentro entrambi i poligoni (`gm_sector_contains`), massimo **64** buchi per mondo (`GM_SECTOR_MAX_HOLES`), nessuna sovrapposizione sullo stesso piano. Un comando rifiutato non modifica il mondo.
* **Modello**: `gm_sector_hole { a, b, x0, y0, x1, y1 }` in `gm_sector_world.holes[64]`/`nholes` (`gm_gfx_sector.h`). In `gm_gfx_sector.c`, solo se `nholes > 0`, il punto di piano dentro un buco chiama `trace3d` (raggio 3D con `dzs = (hy − (y + 0.5)) / scale`, profondità `lam`), che trova il primo ostacolo tra pareti/piani, prosegue attraverso buchi e portali (max 64 hop) e riusa `shade`/`texel`/`pixel`; con `nholes = 0` l'immagine è byte-identica a prima. `WORLD LOAD` azzera i buchi del nuovo mondo, `WORLD CLOSE` li libera.
* **File**: `shared/libs/graphics/include/gm_gfx_sector.h` + `src/gm_gfx_sector.c` **483**; `src/gmb_3d_time.c` **338** (`gmb_3d_portalhole`/`gmb_3d_holes`); `src/gmb_3d_world_cmd.c` **124** (facciate `gmb_world_portalhole`/`gmb_world_holes`); `include/gmb_3d.h`; `tools/gmb_3d_oracle_world.c` **792** (`w_hole_checks`, documento `stacked.gmbscene`); `tools/gmb_3d_oracle.c`; superficie sulle 4 gambe (`TokenKind.PortalHole`/`Holes`, `gmb_c99_emit_3d.c` **1106**, parser/compiler C#, `IlProgramCompiler.World.cs`/`Builtins.cs`, `IlRuntime.World.cs`, `World3DNative.PortalHole`/`Holes`, `PCodeProcessor.Syscalls.cs`/`Builtins.World.cs`, `gmb_vm_core.c` `vm_sys_world_portalhole`, `gmb_builtin.c` `gmb_bf_world_holes`, `gmb_syscall_codes.h` `GMB_SC_WORLD_PORTALHOLE 619`, `shared/include/world.inc` `HOLES`).
* **Verifica**: MiniTest `3d/world_portalhole.bas` → `h0= 0|h1= 0|a0= 1|a1= 1|h2= 0|bad= 1|ov= 1|re= 0|up= 1` (C99Native con `cc` e `tools/sh/zcc`, parità `il == pcode == vmc == c99n`); sample `shared/samples/3d/PortalHole.bas` su quattro gambe; `check_3d_oracle.sh` con `P1-SELFTEST ok=166 fail=0`, 23 golden `diff=0` e `w_hole_checks`; guida `Guide/utente/WORLD-Guida-Utente.md` (§ `WORLD PORTALHOLE`) e specifica `W-PORTALHOLE`.

### Nebbia colorata (`M-FOG-COLOR`) — **consegnato il 2026-12-16** (extra oltre Engine1999, fuori numerazione)

* **Comando**: `SCENE FOG d, r, g, b` — stessa syscall `SCENE_FOG` con due arità (`1`/`4`, nessun TokenKind nuovo); la forma a 1 argomento resta la nebbia nera di sempre, la forma a 4 fonde ogni canale verso il colore `0…255` (arrotondato e clampato; `NaN`/`Inf` → errore `SCENE FOG: colore non finito`). `d` resta validata come prima (`SCENE FOG: distanza non negativa e finita`); un comando rifiutato non cambia lo stato; la forma a 1 argomento riporta il colore a nero e `RESET` azzera distanza e colore.
* **Modello**: `env.fog_colored`/`env.fog_r/g/b` in `gmb_3d_env_t`; nel nucleo RGB (`gmb3d_light_core_rgb`) `lv_c = round(lv_c·k + fog_c·(1−k))` con `k = 1 − dist·inv_fog`, clampato `0…255`; con colore nero (1 argomento) la formula scalare e i byte restano quelli di prima. Raster e hardware usano il nucleo RGB anche per i materiali senza `light_rgb` quando la nebbia colorata è attiva (`fog_colored` e `fog > 0`), ma il raster software calcola luce e fog **per pixel** e l'hardware **per vertice** (interpolato sulla faccia): la parità byte-per-byte col raster non è garantita su triangoli grandi o con texture (vedi `M-HW-PARITY`).
* **File**: `gmb_3d_cmd.c` **1898** (baseline 1866→1889→1898, `scene_fog_set`, `gmb_scene_fog`, `gmb_scene_fog_color`); `gmb_3d_light.c` **458** (`gmb3d_fog_apply_c`, ramo colorato nel nucleo RGB); `gmb_3d_raster.c` e `gmb_3d_hw.c` (ramo RGB quando `env->fog_colored && env->fog > 0`); `include/gmb_3d.h`; superficie sulle 4 gambe (`gmb_c99_emit_3d.c`, parser/compiler C#, `IlProgramCompiler.Scene.cs`, `IlRuntime.Scene.cs`, `Scene3DNative.FogColor`, `PCodeProcessor.Syscalls.cs`, `gmb_vm_core.c` `vm_sys_scene_dist`).
* **Verifica**: MiniTest `3d/scene_fog_color.bas` → `black= 8421504|red= 16744576|clamp= 16744640|explicit= 16744640|full= 660510|zero= 16777215|frac= 726047|big= 16711935|back= 8421504|neutral= 16777215|err= 2  errkeep= 16744576|derr= 2|derrkeep= 16744576` (C99Native con `cc` e `tools/sh/zcc`, gate A/B `cc == zcc`; gamba VM/C verificata il 2026-12-17 dopo la correzione del link, parità `vmc == c99n`); sample `shared/samples/3d/FogColor.bas` su IL, PCode e C99Native, e su VM/C il 2026-12-17 con `tools/sh/parity4 --legs vmc,c99n` (PASS, `vmc == c99n`, 5 righe, exit 0); `check_3d_oracle.sh` con le 23 golden `diff=0`; `check_scene_negatives.sh` con le nuove righe FOG; guida `Guide/utente/SCENE-Guida-Utente.md` (§ `SCENE FOG`) e specifica `M-FOG-COLOR`.

---

## 7. File: mappa concreta

### 7.1 `gmbsuite/gmbgfx-3d` (nuovi sorgenti, poi vendored)

| File | Righe | Contenuto |
|---|---|---|
| `src/gm_gfx_mesh.c` + h | **292 + 64 misurate** (erano 118 + 33) | normali/UV `gm_mesh_attrs`, 4 generatori `*_uv`, `gm_mesh_normals` — **fatto in P0** |
| `src/gm_gfx_raster.c` + h | **267 + 80 misurate** (erano 115 + 41) | `gm_tex`, `gm_raster_triangle_tex`, `gm_raster_to_argb` — **fatto in P0** |
| resto del render target (blend, mip, luce a livelli) | **~200 stimate** (≈8 funzioni × 25) | alpha blending traslucido, mip-lite, luce in fixed point |
| `src/gm_gfx_scene.c` + h | ~900 (≈30 funzioni × 30) | gerarchia, ordine, culling, LOD |
| `src/gm_gfx_sector.c` + h | **483 misurate** (2026-12-16) | settori/portali, moving sectors, sky, buchi fra piani (`trace3d`) |
| `src/gm_gfx_light.c` + h | ~500 (≈18 funzioni × 28) | color map, lampade, fog, traslucenza |
| `src/gm_gfx_anim.c` + h | ~500 (≈18 funzioni × 28) | keyframe, skinning |
| `test/` (estensione) | ~400 (**misurato: 124 righe per 29 check** ⇒ ~4 righe/check ≈ 90 check) | nuovi check nella suite |

> **Base delle stime** (misurata, non citata): 1.248 righe / 62 prototipi C nei 5 header (`geom` 22, `intersect` 9, `ray` 10, `mesh` 13, `raster` 8) = **~20 righe per funzione**; i file di motore, con gestione errori, stanno sui **28-30**. Le righe in grassetto sono contate con `wc -l`; le altre sono `funzioni previste × 20-30` e vanno rilette a ogni fase.

### 7.2 Monorepo — runtime (stato e bridge)

| File | Righe | Contenuto |
|---|---|---|
| `include/gmb_3d.h` | **1115 misurate** (2026-12-16) | API `gmb_3d_*`, compresa quella del terreno e dei buchi fra piani |
| `src/gmb_3d_api.c` | ~800 | facade, handle, opzioni, errori |
| `src/gmb_3d_frame.c` | **1018 misurate** (2026-12-16) | VIEW/clip, target, present 3D, cielo con roll (`gmb_3d_sky_fill_roll`) |
| `src/gmb_3d_scene.c` | **196 misurate** (2026-12-16) | matrici del renderer, vista con roll (`gmb_3d_m4_view_roll`) e culling per oggetto — **fatto in P5/M-TILT**; oggetti/thing/lampade/zone restano in `gmb_3d_cmd.c` |
| `src/gmb_3d_time.c` | **338 misurate** (2026-12-16) | orologio, mover, animazioni, scroll, luce, lampade, buchi fra piani (`gmb_3d_portalhole`/`gmb_3d_holes`) — **fatto in P2/M-PORTALHOLE** |
| `src/gmb_3d_world_cmd.c` | **124 misurate** (2026-12-16) | facciate `gmb_world_*` dei comandi e delle letture WORLD — **fatto in P2/M-PORTALHOLE** |
| `src/gmb_3d_mesh3.c` | ~600 | attributi, materiali, upload texture |
| `src/gmb_3d_sector.c` | ~400 | binding su `gm_gfx_sector` |
| `src/gmb_3d_collide.c` | ~600 | move/shoot/use/sees |
| `src/gmb_3d_light.c` | **448 misurate** (2026-12-16) | luce direzionale e lampade (scalare invariato), nucleo RGB, luce per faccia (`lit_rgb`), tonemap `scene.tone`, fattore ombra di `M-SHADOWS` — **fatto in P4/LIGHT-COLOR/M-SHADOWS** |
| `src/gmb_3d_shadow.c` | **265 misurate** (2026-12-16) | mappa d'ombra 64×64 della direzionale, campionamento duro/PCF 2×2, fattore per punto — **fatto in M-SHADOWS** |
| `src/gmb_3d_fx.c` | **118 misurate** (2026-12-16) | post-effect sul frame: stato `SCENE FX 0..3`, vignette intera e FXAA-lite a 5 punti — **fatto in M-FX** |
| `src/gmb_3d_particle.c` | **127 misurate** (2026-12-16) | particelle billboard: 64 slot, quadrato colorato rivolto alla camera, disegno via `gmb_3d_mesh_draw_env` — **fatto in M-PARTICLE** |
| `src/gmb_3d_anim.c` | ~300 | binding su `gm_gfx_anim` |
| `src/gmb_3d_io.c` | ~700 | JSON (cJSON) world/scene, OBJ/GLB |
| `src/gmb_3d_audio.c` | ~300 | audio posizionale |
| `src/gmb_gfx_present_sdl3d.c` | ~500 | `SDL_RenderGeometry` (opz.) |
| `frontend/src/parser/gmb_parser_stmt_domain.c` | **690 misurate** (30 con `terrain`) | parser dei verbi di dominio, `SCENE` e `SCENE TERRAIN` compresi |
| `frontend/src/parser/gmb_parser_stmt_world.c` | ~700 | parser `WORLD` |
| `native/gmb_c99native/src/gmb_c99_emit_3d.c` | **1106 misurate** (2026-12-16) | emissione dei comandi 3D, `SCENE TERRAIN` e `WORLD PORTALHOLE`/`WORLD.HOLES` compresi |
| `tools/gmb_3d_oracle_world.c` | **792 misurate** (2026-12-16) | documento `stacked.gmbscene` e `w_hole_checks` per i buchi fra piani — **fatto in M-PORTALHOLE** |
| `GMBasicSharp/common/StdLib/StdLib.Scene.cs` | **48 misurate** (1 `RegisterCommand`) | registrazione del namespace `SCENE`; il P/Invoke del terreno sta in `CommonLib/Numerics/Scene3DNative.cs` (**706 misurate**, 77 righe con `terrain`) — **non** esiste un `StdLib.Scene3D.cs` né un `StdLib.Scene.Terrain.cs` |

**Terreno (P10) — consegnato, righe misurate con `wc -l` il 2026-12-13.** Le stime di §P10.7
sono sostituite qui e nella tabella sopra; la seconda cifra è quante righe del file nominano
`terrain` (`grep -ci terrain`), perché il terreno vive dentro file già esistenti. I file che
contengono anche altro (`gmb_3d.h`, `gmb_c99_emit_3d.c`, `gmb_parser_stmt_domain.c`) sono già
nella tabella sopra, con la loro parte di terreno:

| File | Righe | Contenuto |
|---|---|---|
| `src/gmb_3d_terrain.c` | **764 misurate** (2026-12-13, dopo i due split) | origine ENU, campo, comandi (`GRID/NODE/ORIGIN/SOURCE/…`) e letture (`TERRAINZ/VALID/LOD/TILES/…`) — **fatto in P10.1–P10.8** |
| `src/gmb_3d_terrain_select.c` | **402 misurate** (2026-12-13) | selezione SSE, residenza, isteresi e culling: estratta da `gmb_3d_terrain.c` senza cambiare comportamento |
| `src/gmb_3d_terrain_build.c` | **584 misurate** (2026-12-13) | costruzione del tile (griglia, normali, skirts, `terrain_build_tile`/`terrain_copy_tile`), riscrittura in place del morph, snapshot della coda e `terrain_rebuild`: estratti dal file principale senza cambiare comportamento |
| `src/gmb_3d_terrain_internal.h` | **193 misurate** (2026-12-13) | stato (`g_terrain`), snapshot (`terrain_snapshot_t`, `g_snap`), chiavi dei tile e helper condivisi fra i tre file; espone solo i simboli che due file usano davvero |
| `src/gmb_3d_terrain_src.c` + `.h` | **798 + 66 misurate** (38 con `terrain`) | sorgenti MBTiles/TMS/XYZ, decodifica, cache su disco e negativa — **fatto in P10.4–P10.7** |
| `src/gmb_3d_terrain_mesh.c` + `.h` | **65 + 34 misurate** (6 con `terrain`) | spazio mesh del tile: vertici, normali, UV, anello di skirt |
| `GMBasicSharp/common/Parser/Parser.Stmt.Scene.cs` · `Compiler/Compiler.Scene.cs` · `IlBackendCodegen/Partial/IlProgramCompiler.Scene.cs` | **424 + 144 + 722 misurate** (51 + 17 + 51 con `terrain`) | parser, compilatore e codegen IL dei verbi del terreno |
| `GMBasicSharp/common/IlBackendRuntime/PCode/PCodeProcessor.Syscalls.cs` (parte terreno) | **8.156 misurate** (39 con `terrain`) | syscall PCode del terreno (core dispatcher, eccezione documentata del gate 1200 righe) |
| `tools/gmb_3d_oracle_terrain.c` + `.h` | **222 + 29 misurate** (51 con `terrain`) | le tre scene golden del terreno (`terrain_tile`, `terrain_skirt0`, `terrain_morph`) |

> Cinque file previsti in §P10.7 **non esistono** e non servono: `gm_gfx_terrain.c`,
> `include/gmb_3d_terrain.h`, `gmb_3d_terrain_cache.c`, `gmb_c99_emit_3d_terrain.c` e
> `StdLib.Scene.Terrain.cs`. Il terreno è entrato nei file già esistenti (header unico
> `gmb_3d.h`, emitter `gmb_c99_emit_3d.c`, `gmb_3d_terrain_mesh.c` per lo spazio mesh, i file
> `*.Scene.cs` + `Scene3DNative.cs`).
>
> **Rischio chiuso (righe), aperto (gate)**: `src/gmb_3d_terrain.c` era a 1.807 righe, sopra la
> soglia di 1200 di §0quater. Due split, entrambi senza cambiare comportamento e con lo stesso
> MiniTest + gate 3D addosso: 2026-12-13 la SELEZIONE in `gmb_3d_terrain_select.c` (**400**), poi
> la COSTRUZIONE in `gmb_3d_terrain_build.c` (**594**). Il file principale è ora a **765 righe**.
> Il gate delle dimensioni ora **vede** quelle cartelle con un **baseline con blocco**
> (2026-12-13): `tools/sh/check_file_size.sh` scansiona `native/gmb_runtime_c/src` e
> `native/gmb_c99native/src` e confronta ogni file con `tools/sh/file_size_baseline.txt`.
> Fallisce solo se un file elencato **cresce** oltre il valore registrato o se un file **nuovo**
> nasce sopra 1200; un file che scende lascia un avviso «abbassa la voce». La fotografia sono
> **34 file** misurati il 2026-12-13 (31 in `gmb_runtime_c/src`, 3 in `gmb_c99native/src`);
> `include/`, `tools/` e `tests/` delle stesse cartelle restano fuori dal perimetro.

> **Base delle stime runtime** (misurata): parser per dominio **385-754 righe** (`gmb_parser_stmt_net.c` 754 per NET, `controls` 490, `assign` 385) → ~700 per `SCENE`/`WORLD` è coerente; `gmb_c99_emit.c` è **37.914 righe** (core dispatcher, eccezione documentata) quindi l'emissione va in un file a parte: per il 3D è `gmb_c99_emit_3d.c` (**945 misurate**); registrazione C# **8,0 righe/comando** misurate.

### 7.3 Monorepo — modifiche puntuali

`TokenKind.cs` (+`Scene`,`World` e sotto-verbi) · `gmb_tokenkind.h/.c` (rigenerati) · `gmb_lexer.c` + `Lexer.Keywords.cs` · `gmb_parser_statements.c` (hook) · `gmb_c99_emit.c` (dispatch) · `shared/libs/graphics/{src,include}` + **`VENDOR.md`** · `shared/libs/graphics/build.sh` (se serve) · `native/gmb_runtime_c/CMakeLists.txt` · `tools/README.md` · `gmb_audit` · `docs/manual/`.

---

## 8. Workflow a due repo (obbligatorio)

1. Si scrive in **`gmbsuite/gmbgfx-3d`** (con la sua `make -C gmbgraphics test` verde).
2. Si copia in **`shared/libs/graphics`** e si aggiorna la riga in `VENDOR.md`.
3. `bash shared/libs/graphics/build.sh` → `libgmbgraphics.dylib`.
4. `bash tools/sh/gmb_lib.sh check graphics` (simboli e superficie).
5. MiniTest del monorepo: `gfx3d_core`, `gfx3d_more` + i nuovi.
6. Commit **separati** nei due repo, con path espliciti, senza footer.

Nessuno dei due passi 1–5 si salta: la copia vendored è l'unica che il runtime compila.

---

## 9. Verifica

1. **MiniTest per ogni comando/funzione** (`shared/minitests/3d/*.bas`), oracolo deterministico in null mode (§4.1 AGENTS).
2. **Golden image**: 20+ scene su canvas, confronto `IMGDIFF` (0 differenze in software).
3. **Parità software/hardware**: soglia dichiarata, SKIP motivato senza GPU.
4. **Parità fra backend**: stesso MiniTest su IL/PCode/VM-C/C99Native (runtime unico → per costruzione; il test lo dimostra).
5. **A/B C**: `--cc cc` e `--cc tools/sh/zcc` sui sorgenti C toccati.
6. **Prestazioni misurate** (mai stimate): `tools/sh/bench_3d.sh` con tabella.
7. **Suite**: `make -C gmbgraphics test` (220 oggi, + i nuovi) e `gmb_lib.sh check graphics`.
8. **Gate statici**: `check_file_size.sh --quiet`, `check_enum_ids`, `gen_c_tokenkind --check`, `tools_docs.sh --check`.
9. **Nessuno sweep senza permesso**: si esegue il singolo file toccato.
10. **Misure, non citazioni**: ogni numero nel piano si riverifica con un comando, e il numero che conta è quello **stampato dal binario**, non il conteggio del testo:
    ```bash
    make -C gmbgraphics test                                  # "PASS: N FAIL: M" (N = check eseguiti)
    grep -o 'check(' gmbgraphics/test/run_tests.c | wc -l      # presenze testuali (include definizione e rami non percorsi)
    grep -cE '^DECLARE' shared/include/gfx3d.inc               # 60 righe DECLARE (62 le occorrenze della parola: 2 nei commenti)
    wc -l shared/libs/graphics/src/gm_gfx_{mesh,raster}.c      # 292 e 267 dopo P0 (erano 118 e 115)
    wc -l GMBasic/native/gmb_compiler_c/frontend/src/parser/gmb_parser_stmt_*.c   # base stime parser
    grep -c 'RegisterCommand(' GMBasicSharp/common/StdLib/StdLib.Graphics.cs     # 36 su 289 righe = 8,0/comando
    ```
    Un numero che non si riesce a misurare si scrive come **stima con la sua base** (`funzioni × 20-30`, `righe/comando`), mai come cifra secca.

---

## 10. Rischi e mitigazioni

| Rischio | Gravità | Mitigazione |
|---|---|---|
| **Contaminazione GPL** (Engine1999) | altissima | solo specifica; revisione separata; nessun file GPL nel repo |
| **Drift suite ↔ vendored** | alta | procedura §8 con 3 gate (`VENDOR.md`, `build.sh`, `gmb_lib.sh check`) |
| **Doppia istanza** (dylib FFI + runtime statico) | alta | stato solo nel runtime; `GFX3D` resta stateless; spike P0 con accettazione esplicita |
| **ABI `gm_mesh`/`gm_raster` rotta** | media | estensioni additive (in P0: `gm_mesh_attrs` separato invece dei campi in coda); le 249 righe / 53 asserzioni di `gfx3d_*` sono il contratto |
| Prestazioni CPU a 640×480 | media | scale (320×150 default), `FAR`, colormap precalcolata, `VIEW` stretto, P5 GPU |
| Determinismo software vs GPU | media | software = reference; tolleranza; nessun golden GPU |
| TokenKind churn (1918 token, audit 982) | media | 2 gruppi nuovi; sotto-verbi su token esistenti; `--check` in gate |
| Quattro backend divergono | media | logica in C, C# via P/Invoke |
| File monolitici | media | split per dominio previsto; gate 1200 righe |
| **Permesso su gmbsuite** | alta | §11: le modifiche alla suite si fanno solo dopo autorizzazione esplicita |

---

## 11. Cosa serve per partire (aggiornato)

* ~~Autorizzazione a scrivere in `gmbsuite/gmbgfx-3d`~~ — **concessa**: P0 è stato eseguito (spike + estensioni additive).
* ~~Un solo schema JSON, `WORLD CHECK`, semantica di `SEES`~~ — **chiuse il 2026-11-19** (specifica §10 e §12; qui §3.1.8–10). ~~Kernel di comandi~~ — **consegnato per P0–P2** il 2026-11-19 (9 comandi + 5 letture del dominio `WORLD`, 20 MiniTest su tutte e quattro le gambe); **P3** è consegnato (motore mesh + superficie `SCENE`, 16 verbi e 7 letture su quattro gambe) e **P4 è consegnato** per intero (luce direzionale e per pixel, lampade point/spot, fog, FAR, sky, `COLORMAP`, `THING`, ordine di disegno; §12 riga 6).
* **Revisione indipendente** della specifica da parte di chi non ha letto il riferimento, se si vuole una garanzia di licenza più forte di quella del registro.
* Permesso per i test di fase (singoli file) — implicito nelle regole di casa.

---

* **Autorizzazione a scrivere in `gmbsuite/gmbgfx-3d`** (progetto separato; anche il suo `AGENTS.md` impone il permesso) — è il punto bloccante n.1.
* Conferma delle scelte: `SCENE`+`WORLD`; 320×150 di default con scale; software di default finché P5 non è verde; parità **semantica** (non pixel-perfect) con Engine1999; porting solo dei **dati** (mappe JSON), non del codice.
* Permesso per la build di verifica e per i MiniTest della fase P0 (singoli file, non sweep).

Con P0+P1 (≈1 settimana) si ha la pipeline di verifica; con P2 (≈3–4 settimane cumulative) un mondo a settori giocabile con porte, ascensori, luci e collisioni — la parte del riferimento che si vede; con P3+P4 (≈6–7 settimane) anche il cubo texturizzato con z-buffer, UV prospettici e luci su tutti e quattro i backend **riusando `gm_gfx_*`**.

---

## 12. Follow-up (stato al 2026-11-25)

| # | Follow-up | Stato | Dove |
|---|---|---|---|
| 1 | Licenza e provenienza (la "clean room" non reggeva) | **Fatto**: registro + regole + checklist; resta aperta la revisione indipendente | `Provenienza-3D.md` |
| 2 | Handle fra le due istanze (dylib vs runtime) | **Deciso**: trasferimento **per dati**, mai per handle; da riflettere nella superficie | piano §3.1.3, specifica §8 |
| 3 | Modello di thread e present (GPM + main thread SDL) | **Fatto e chiuso**: nota con attori, `R1`–`R9`, ciclo del frame, sincrono vs park, `RENDER` negli handler, headless, vincolo GL; le 3 domande finali sono decise (nota §13): cap unico `auto` (60 col 3D, 30 senza), triple buffer solo dietro misura (nota §8.3), identità **del task** (`gmb_cur()`) perché il GPM è multi-worker | `Nota-Tecnica-Thread-Present-3D.md` |
| 4 | Oracolo headless prima dei renderer | **Fatto e chiuso in P1 (2026-11-19), esteso in P3 (2026-11-24) e P4 (2026-11-25)**: `tools/sh/check_3d_oracle.sh` con gate A/B `cc`+`zcc`, `--selftest` **139 check / 0 fail** (95 di P1/P2 + 26 di P3 + 18 di P4), **18 golden** per RID (`--check` → `diff=0`, incluse le 5 scene mesh e le 6 scene P4), `--perturb 1` respinto con `exit 1` | piano §6 P1, P3, P4 |
| 5 | Palette vs ARGB | **Deciso: ARGB** — target `0x00RRGGBB` come le pagine, luce a 32 livelli fixed point, alpha dalle texture, palette solo per i colori nominati. Il fill indicizzato guadagna ~2–5 decimi di ms (stima) e costa un secondo modello di colore: non paga | specifica §11 (motivo) e §11.6 (confronto di costo) |
| 6 | Budget di superficie (90 comandi × 4 backend) | **In corso**: kernel di ~25 comandi per P0–P4 (MVP + i due renderer + luci), resto in "superficie v2". Consegnato il kernel di **P0–P2** il 2026-11-19 — 9 comandi (`WORLD LOAD/CLOSE/TICK`, `SECMOVE`, `HEIGHT`, `ANIM`, `SCROLL`, `LIGHTFX`, `LAMP`) e 5 letture (`WORLD.MOVING/LIGHTNOW/TIME/FLOORZ/CEILZ`) con TokenKind canonici, agganciati **a tutte e quattro le gambe** (ponte C# via `libgmb_3d`) e coperti da 20 MiniTest. Per **P3** sono consegnati il **motore** (`gmb_3d_mesh_draw`: target ARGB+depth, clip/frustum, z-buffer, UV prospettici, back-face, nearest/bilinear, masked, two_sided) con 5 golden e 26 check, e la **superficie BASIC** `SCENE`: dal 2026-11-24 11 verbi + 7 letture su tutte e quattro le gambe, dal 2026-11-25 (`e53cbfcc`) `LIGHT`, `SMOOTH`/`ALPHA`/`TWOSIDED`, `TEXTURE "file.png"` e `PRESENT`, per **16 verbi e 7 letture**; P4 (2026-11-25) aggiunge `LAMP` (6/10 argomenti), `FOG`, `FAR`, `SKY`, `COLORMAP`, `THING` e `OBJECT` a 5 argomenti, per **22 verbi e 7 letture**. Copertura: 22 MiniTest `SCENE` in `shared/minitests/3d`, 18 golden per RID, 139 check di selftest. Il sample d'accettazione `shared/samples/3d/MeshBasics.bas` gira su tutte e quattro le gambe con lo stesso output. **P4 è consegnato** (lampade point/spot, fog, FAR, sky, `COLORMAP`, `THING`, ordine di disegno) con 6 MiniTest e 6 golden, stessi valori su quattro gambe. **P5** ha consegnato il culling per oggetto, il tetto di 512 oggetti, il banco misurato e la **superficie interattiva** (`PLAYER`/`MOVE`/`TURN`/`LIFT`, `ZONE`/`ZONETAG`, `FLOORAT`/`CEILAT`, letture `SCENE.X/Y/Z/EYE/YAW/PITCH/HIT`) con i MiniTest `scene_move.bas` e `scene_zones.bas`: le 36 prove di `shared/minitests/3d` PASS, le 20 golden `diff=0`. Il terzo blocco (2026-11-27) porta i buffer a **capacità dinamica** e consegna l'**accettazione dei 200k triangoli** (52 fps mediani a 640×360, `allocs=0`, dentro `check_3d_oracle.sh`). Il **quarto blocco** (2026-11-27) consegna i **raggi** (`SHOOT`/`USE`/`SEES` + stato dell'ultimo colpo): ostacoli sugli AABB mondo degli oggetti, flag 8 attraversato e flag 4 no, thing come cilindri, letture senza errori di superficie, con `P5-RAYS ok=22` e il MiniTest `scene_rays.bas` su quattro gambe. Il **quinto blocco** (2026-11-27) consegna `SCENE.STATS` (`tris`/`draw`/`culled`/`pixels`/`objs`/`bytes`/`allocs`/`renders`/`renders_max`, `P5-STATS ok=22`, `scene_stats.bas`): i contatori che dimostrano R4/R6 senza un orologio nel frame. Il **sesto blocco** (2026-11-27) consegna i **keyframe TRS** (`SCENE KEY o, t, x, y, z, yaw, pitch, roll` più il tempo di scena `SCENE TIME t`): piste ordinate per (oggetto, tempo), campionate da `RENDER`, interpolazione lineare con clamp fuori intervallo, pitch/roll applicati davvero (modello TRS, bit-identico quando sono zero), `P5-KEY ok=49` e il MiniTest `scene_key.bas` su quattro gambe. Il **settimo blocco** (2026-11-27) consegna il **livello di dettaglio** (`SCENE LOD o, dist, mesh`: oltre una soglia stretta si disegna la geometria di un altro oggetto, con trasformazione e tinta di `o`, un livello solo, identità di `PICK` conservata, raggi/AABB quelli dichiarati, zero allocazioni per frame — `P5-LOD ok=35` e `scene_lod.bas` su quattro gambe). L'**ottavo blocco** (2026-11-27) consegna l'**instancing per materiale** (`SCENE INSTANCE o, src`, `P5-INST ok=92`) e il **nono** lo **skinning a 64 ossa** (`SCENE BONES`/`POSEBONE`/`WEIGHT`, `P5-SKIN ok=59`, `scene_skin.bas` su quattro gambe) con le **piste di chiavi degli ossi** (`SCENE ANIM`, `scene_anim.bas`). P5 è **chiuso**. Il **primo blocco della superficie v2** (2026-12-01) apre la superficie di §4.2 con l'indirizzamento per oggetto — `CLEAR`, `FACE o, a, b, c`, `OBJPOS o` a cinque argomenti, `OBJSHOW o, on|off`, `OBJLIGHT o, livello` — motore in `gmb_3d_cmd.c`, quattro gambe, MiniTest `scene_obj_addr.bas` (PASS su IL/PCode/VM/C/C99Native, `cc` e `zcc`) e sample `shared/samples/3d/SceneObjects.bas` | specifica §7; piano §6 P2, P3, P4, P5 |
| 7 | Ordine delle fasi | **Applicato come numerazione**: P0 → P1 oracolo → P2 settori → P3 mesh → P4 luce → P5 scena → P6–P9 → `PH` hardware fuori numerazione | piano §6 |
| 8 | Formati versionati e passo fisso | **Deciso in v1**: un solo schema `gmb-3d` con `kind` obbligatorio e un documento per file (`.gmbscene`), migrazione dichiarata, `F-ROUNDTRIP` come test del formato; `T-FIXED`, `T-CLOCK` come da specifica | specifica §4, §7, §12.1 |
| 9 | Inventario come oracolo (non prosa) | **Fatto**: specifica con ID e tabella ID→test | `3D-Specifica-Comportamenti.md` |
| 10 | Rischi non coperti (gate 1200 righe, asset, regressione 2D, bench, Windows, dead-strip) | **Parzialmente chiuso**: asset vincolati (`F-TEXTURES`), dead-strip già adottato, regressione 2D del present evitata dal cap `auto` (30 senza 3D), e dal 2026-12-13 il gate righe vede `native/gmb_runtime_c/src` e `native/gmb_c99native/src` con baseline con blocco; restano golden 2D e perimetro Windows | specifica §9 |
| 11 | `WORLD CHECK`: comando o tool | **Deciso: tool** (`tools/c/world_check.c`), con le invarianti **fatali dentro il load**: nessun comando, nessun secondo punto d'ingresso | specifica §12.2 |
| 12 | Sentinella di `SEES` | **Deciso: `1`/`0`/`−1`** (thing inesistente), divergenza dichiarata `C-DIVERGE-SEES` | specifica §12.3 |
| 13 | `MOVING(s)` = `−1` mentre si muove | **Chiuso in P2 (2026-11-19) con deroga scritta**: `−1` in moto, `0` fermo — è la sentinella che gli script BASIC del riferimento già usano, e la deroga alla regola "`−1` = assente" sta accanto alla riga `T-SECMOVE` della specifica | specifica `T-SECMOVE` |
| 14 | **Compatibilità GPM di tutto il motore 3D** | **Fatto e chiuso**: comandi/`RENDER` solo in un task, I/O che parca con ripiego sincrono fuori, ciclo park-based (`R10`), load atomico con validazione nel task (`R11`), stato 3D verso T0 solo per atomi, nessuna seconda via di dispatch | piano §3.1.11; nota §2, §3, §8.1, §8.3, §10, §14; specifica `C-GPM` |
| 15 | **Ponte C# dei comandi 3D (IL/PCode/VM-C)** | **Chiuso (2026-11-19)**: `StdLib.World.cs` (`RegisterCommand`/`RegisterFunction`), nodo `WorldCommandStmt`, linker dei tre backend, P/Invoke `World3DNative` → le stesse `gmb_world_*` via `libgmb_3d`, syscall/builtin in VM/C. Ritirati il marcatore `native-only`, `gmb_p_native_ns_lookup` e le righe WORLD di `gmb_members.h`; i 20 MiniTest girano su tutte e quattro le gambe | piano §6 P2 (aggancio al linguaggio), §7.2 |

**I tre che valgono più di tutti**, nell'ordine: (1) provenienza — fatto; (2) oracolo headless — fatto in P1; (3) handle fra istanze — deciso. La **nota di thread/present** (3) e la **decisione palette/ARGB** (5, → ARGB) sono fatte. Dal 2026-11-19 sono chiuse anche le sei domande che P2 ereditava: le tre di formato/semantica — schema JSON unico (§3.1.8), `WORLD CHECK` come tool con validazione nel load (§3.1.9), `SEES` 1/0/−1 (§3.1.10) — e le tre della nota tecnica (cap `auto`, triple buffer solo dietro misura, identità del **task** invece del thread). Resta aperta la **revisione indipendente** della provenienza (riga 1); il **kernel di P5** (culling spaziale, LOD, instancing, animazione; riga 6) è **chiuso** con il nono blocco. Dal 2026-11-19 c'è anche l'obbligazione trasversale della **compatibilità GPM** (riga 14, §3.1.11): non è una scelta, è un vincolo che ogni fase verifica in accettazione. **P5 è chiuso**: il primo blocco (2026-11-26) consegna il **culling per oggetto** (AABB + sei piani, conservativo: le 20 golden restano `diff=0`), il tetto di **512 oggetti**, il banco misurato `tools/sh/bench_3d.sh` e l'accettazione «500 oggetti a ≥30 fps a 640×360» dentro `check_3d_oracle.sh`. Il secondo blocco (2026-11-26) consegna la **superficie interattiva**: `PLAYER`/`MOVE`/`TURN`/`LIFT` con collisione a scivolamento, gradini e soffitto, `HIT`, `ZONE`/`ZONETAG`, `FLOORAT`/`CEILAT` e le letture `SCENE.X/Y/Z/EYE/YAW/PITCH` — su tutte e quattro le gambe, con i MiniTest `scene_move.bas` e `scene_zones.bas`. Il terzo blocco (2026-11-27) porta i buffer della scena da statici a **capacità dinamica**: 200.000 triangoli dichiarati rendono a **52 fps mediani** a 640×360 (limite 30) con `allocs=0` per frame, e l'accettazione è dentro `check_3d_oracle.sh`. Il quarto blocco (2026-11-27) consegna i **raggi** (`SHOOT`/`USE`/`SEES`, 22 controlli headless e il MiniTest `scene_rays.bas` su quattro gambe). Il quinto (2026-11-27) consegna **`SCENE.STATS`** (nove chiavi, `P5-STATS ok=22`, MiniTest `scene_stats.bas`): `renders`/`renders_max` per R6 e `allocs` per R4, senza orologio dentro il frame. Il sesto (2026-11-27) consegna i **keyframe TRS** (`SCENE KEY` + `SCENE TIME`, `P5-KEY ok=49`, MiniTest `scene_key.bas`): piste per oggetto campionate da `RENDER`, interpolazione lineare con clamp, pitch/roll nel modello (bit-identico a zero), zero allocazioni per frame. Il settimo (2026-11-27) consegna il **livello di dettaglio** (`SCENE LOD o, dist, mesh`, `P5-LOD ok=35`, `scene_lod.bas`): soglia stretta, geometria di un altro oggetto con l'identità e la tinta di `o`, un livello solo, raggi e quote sulla geometria dichiarata, zero allocazioni per frame. L'ottavo blocco consegna l'**instancing per materiale** e il nono lo **skinning a 64 ossa** (pose date a mano con `POSEBONE`) con le **piste di chiavi degli ossi** (`SCENE ANIM`). La superficie `SCENE` resta agganciata e verde su quattro gambe; la **superficie v2** di §4.2 è chiusa il 2026-12-01.

---

## Interfaccia avanzata — capitolo del manuale (VI.32)

Lo strato UI avanzato (layout FLOW, animazione a stato, vista testuale Markdown/diff, inspector, filtro daltonia, palette dei comandi) è documentato in:

| Pezzo | Dove |
|---|---|
| Guida utente | `Guide/utente/Interfaccia-Avanzata-Guida-Utente.md` (le sei capacità: chiavi `STYLE`, proprietà `CONTROL SET/GET`, voci del registro opzioni) e `Guide/utente/Palette-Comandi-Guida-Utente.md` (`PALETTE ADD/TYPE/KEY/OPEN/RUN CALL`) |
| Manuale (libro) | `docs/manual/capitoli/VI.32-interfaccia-avanzata.md` — capitolo della serie: stato invece di thread (regola GPM), layout automatico, animazione, viste testuali, inspector, filtro daltonia, palette; **non versionato** (`docs/manual/` è in `.gitignore`) |
| Sample completi | `shared/samples/Controls/CommandPalette.bas`, `UiChangelog.bas`, `UiWorkbench.bas` — deterministici in headless, output identico sulle quattro gambe (`tools/sh/parity4`, esito `PASS`) |
| Dispatch | unica implementazione in `native/gmb_runtime_c` (`gmb_ui_palette.c`, `gmb_textview.c`, `gmb_form.c`, `gmb_tui_*`); le gambe managed e la VM/C chiamano le stesse `gmb_*` (§0bis) |
| Correzioni di parità | `Linker.Rewrites.cs` (`NormalizeControlSetArgs`: `CONTROL SET nome, prop, <stringa>` → forma canonica a 4 argomenti), `gmb_vm_tui.c` (`vm_form_ctrl_set` senza buffer a 256 byte: un testo di `text` più lungo veniva troncato e `listcount` divergeva), `gmb_form.c`/`gmb_tui_app.c` (clausole `NAME`/`STYLE` applicate al registry TUI anche quando `g_last_is_tui` è 0, perché le factory `LISTBOX`/`COMBOBOX` lo azzerano) |
