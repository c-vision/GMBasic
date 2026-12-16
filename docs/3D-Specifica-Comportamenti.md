# Specifica di comportamento del motore 3D — oracolo per MiniTest e golden image

> **Stato**: specifica di comportamento, **nessun codice**. È il documento che rende verificabile la parità con `Engine1999` e che dice, funzione per funzione, cosa deve crescere in `gmbsuite`.
> **Metodo**: il riferimento è stato studiato per **capire cosa fa** (documentazione e comportamento osservabile). Il codice si riscrive da zero: vedi `docs/Provenienza-3D.md` per cosa è lecito portare (semantica, non espressione) e per il registro delle fonti.
> **Uso**: ogni voce ha un **ID** (`W-…` per settori, `M-…` per mesh, `C-…` condivisi, `T-…` tempo, `F-…` formati). Nel piano e nei MiniTest si cita l'ID, non la frase.

---

## 0. Come si usa questa specifica

1. **Prima di scrivere una funzione** si cerca qui il suo ID: se manca, la funzione non ha oracolo e non si scrive.
2. **Ogni ID diventa almeno un controllo**: un MiniTest headless (valori stampabili con `' EXPECT:`) o una golden image, secondo §7.
3. **Le divergenze sono dichiarate, non silenziose**: dove la specifica dice *diverso dal riferimento*, il motivo è scritto accanto. Nessuna divergenza non documentata.
4. **I numeri sono oracoli**: i valori riportati (default, limiti, sentinelle) sono il contratto verificabile. Se si cambiano, si aggiorna la specifica e il test, insieme.

---

## 1. Convenzioni comuni (`C-…`)

| ID | Comportamento | Oracolo |
|---|---|---|
| `C-AXES` | Assi: `x` est, `y` nord, `z` su. **Angoli in gradi**: 0 = +x, 90 = +y (antiorario su una mappa con y in su); alla destra di chi guarda è orario. | `BEARING` e `TURN` restituiscono i valori attesi su 4 direzioni cardinali e 4 diagonali. |
| `C-UNITS` | Unità libere; **1 unità = 1 pixel di texture** sulle superfici testurizzate (pareti, box). | Una texture 64×64 su un muro lungo 64 copre esattamente la larghezza. |
| `C-PITCH` | Pitch in gradi, **−80 … +80**, positivo = guarda in su. | Oltre il limite viene bloccato, non avvolto. |
| `C-WIND` | Triangolo **antiorario visto dal fronte**: la normale `(b−a)×(c−a)` punta all'osservatore. Un oggetto a una faccia non disegna né collide dal retro. | Un triangolo noto dà normale con segno atteso; `two-sided` disegna entrambi i lati. |
| `C-INDEX0` | **Alpha 0 del texel = trasparente** (nel riferimento: indice 0 di palette) dove serve (thing, oggetti masked/translucent, cielo); su parete o pavimento **pieno** lascia il pixel trasparente, cioè mostra i layer sotto. | Scena con texture bucata sopra un layer colorato: il colore sotto resta visibile. |
| `C-NOPIC` | Numero di texture mai definito → si disegna **`palette_rgb(n)` del runtime** (non un errore, non il magenta): lo stesso colore che darebbe il 2D. | `TEXTURE` non chiamata: il pixel ha esattamente il colore di `palette_rgb(n)`. |
| `C-SENTINEL` | Sentinelle: `−1` = **entità assente** ovunque (`TON`, `SECTORAT`, `ZONE`, `USE`, `SEES`); `SCENE.PIXEL` e `SCENE.PICK` = `−1` **assente o fuori dal target** (target mai creato, coordinate fuori), e `SCENE.PICK` ha in più `−2` = **buffer spento** (`M-PICK-SENT`), che non significa "assente"; "fuori dal mondo" per le quote `−1000000`; `SEES` **`1` = vede, `0` = non vede, `−1` = thing inesistente** (corretta rispetto al riferimento: `C-DIVERGE-SEES`, §12.3); `WALLS(s)` = il numero che prenderà la prossima parete. | Un controllo per sentinella, con il caso "fuori" e il caso "dentro". |
| `C-LAYER` | Il 3D disegna **in un layer** indicato dal target grafico, sostituendo i pixel della vista; l'HUD si disegna sopra con le primitive 2D. Lo scambio di buffer è del programma, non del renderer. | Scena resa su page A, HUD su B, swap: il fotogramma composto contiene entrambi. |
| `C-NOENV` | Nessun parametro passa da variabili d'ambiente: tutto da statement o dal registro opzioni. | Grep di `getenv` sul codice nuovo: zero. |
| `C-CAPTURE` | **Il fotogramma si cattura dal target 3D** (`gmb_3d_target_capture_argb` / `capture_png`), **mai** dalla finestra: `gmb_gfx_present_capture` richiede video reale e main thread e in headless restituisce `-1`. La cattura è una copia senza scalature: dimensioni diverse sono un errore esplicito. | Golden per RID con `gmb_3d_oracle --check` (0 differenze in software) e `--perturb 1` che **deve** dare `DIFF`. |
| `C-GPM` | **Ogni comando e funzione 3D gira solo dentro un task GPM**: fuori da un task (main thread, job T2, hook) il comando produce un **errore esplicito**, non un no-op; ciò che aspetta una risorsa (file, modelli, texture) **parca** il task e riprende; gli handler (`ON KEY`/`ON MOUSE`/`ON COLLISION`/…) sono dispatchati dal GPM e il disegno avviene nello stesso task che li ha drenati. Il ciclo di gioco è park-based (`gmb_yield_ticks`), mai `gmb_sleep_ms` né spin. Vedi nota tecnica `R1`, `R3`, `R10`, `R11`, §14. | Comando 3D chiamato da un hook/job: errore atteso; `LOAD` che non blocca il worker (contatore di park > 0); `RENDER` dentro un handler funziona e non cambia task; `grep gmb_sleep_ms` = 0. |

---

## 2. `WORLD` — settori e portali (modello `W3D`)

### 2.1 Modello dati

| ID | Comportamento |
|---|---|
| `W-MODEL` | Un settore ha **pavimento e soffitto** (quota), **due texture** (pavimento, soffitto), **livello di luce**, **tag** libero. È delimitato da **pareti** (segmenti 2D); una parete con un settore dietro è **portale**. I **thing** sono immagini piatte che stanno sul pavimento e guardano sempre l'osservatore. |
| `W-ORDER` | Le pareti si elencano **in senso antiorario** attorno al settore (visto dall'alto): così la texture scorre da sinistra a destra. I buchi (pilastri) si elencano **in orario**. Un portale è elencato **in entrambi i settori**, con gli stessi estremi e il proprio `next`. Nessun controllo automatico: un ordine sbagliato specchia l'immagine. |
| `W-LIMITS` | Settori `0…4095`, thing `0…1023`, texture `0…1023` fino a `1024×1024`. Ogni raggio attraversa **al massimo 64 portali**. Al massimo **4 pareti traslucide per colonna**. Al massimo **64 buchi fra piani** per mondo. |
| `W-DEFAULT` | Settore nuovo: texture pavimento e soffitto = **1**, luce = **255**. `WALL` senza `next` = parete solida (`−1`). Vista predefinita `0,0,640,300` a **scala 2**; `FOG` = **1200** (0 = nessun oscuramento per distanza); `PITCH` −80…80. |
| `W-GHOST` | Un **settore fantasma** si vede solo attraverso i portali: non è mai il settore di una posizione (camera, thing, `SECTORAT`) e la collisione ignora le sue pareti. Serve per sfondi sovrapposti ad altre stanze. |

### 2.2 Disegno

| ID | Comportamento | Oracolo |
|---|---|---|
| `W-COLUMN` | **Un raggio 2D per colonna di schermo**, tracciato dentro i settori. Si trova la parete più vicina del settore corrente, si disegnano le righe di soffitto e pavimento fino a lì; parete solida → la colonna finisce; portale → la parete resta **solida fuori dall'apertura** (fascia sopra il varco fino al soffitto, fascia sotto fino al pavimento, più il frontone se il pavimento dietro è più alto), la **finestra di righe si restringe all'apertura** e il raggio prosegue nel settore dietro. Nessun BSP, nessun ordinamento delle pareti; forme concave e buchi funzionano. | 8 direzioni da un punto noto: immagine identica alla golden, pixel per pixel. |
| `W-DEPTH` | Il parametro del raggio è la **profondità lungo la direzione di vista**: niente correzione fish-eye. I piani sono mappati **per pixel** (prospettici), le pareti **per colonna**. | Muro a 45°: altezza costante lungo la colonna, nessun incurvamento. |
| `W-SHEAR` | Guardare su/giù muove l'orizzonte: è uno **shear** dell'immagine, non un tilt vero. | Pitch ±30°: l'orizzonte si sposta linearmente, le verticali restano verticali. |
| `W-DBUFFER` | Un **depth buffer float per pixel** permette di disegnare thing e pareti masked in qualunque ordine. | Un thing dietro una parete bassa non compare sopra il cielo (`W-THINGVIS`). |
| `W-THINGVIS` | **Un thing si disegna solo se il suo settore è stato raggiunto da almeno una colonna** (prima del 2026-11-08 si disegnava tutto con il solo depth test, e i mobili dietro un muretto apparivano sopra il cielo). | Stanza chiusa con thing dentro, vista da fuori: nessun thing visibile. |
| `W-ANCHOR` | Le texture di parete sono **ancorate alla quota del mondo** (bordo inferiore a multipli dell'altezza dell'immagine) e si ripetono; pavimenti e soffitti sono ancorati alle `x, y` del mondo. | Stessa texture su due pareti contigue: nessun salto verticale. |
| `W-ALIGN` | `WALLOFF s,i,xoff,yoff` sposta l'immagine della parete; `WALLFLAG … 1` (masked) **non si ripete in verticale**: poggia sul pavimento più alto e `yoff` la alza. | Offset noti: il texel in (0,0) della parete è quello atteso. |
| `W-SKY` | `SKY tex[,repeat[,shift]]`: il cielo è mappato **per angolo** attorno all'osservatore, `repeat` volte (0.1…64, default 1), `shift` righe su/giù. La parete con flag **8** mostra il cielo per tutta la sua altezza (orizzonte dipinto). | Rotazione completa: il cielo si avvolge esattamente `repeat` volte. |
| `W-LIGHT` | La luminosità è `luce del settore × distanza` via **32 livelli di luce in fixed point** (la rampa che `COLORMAP` definisce; niente tabella di indici, §11); prima della prima chiamata tutti i livelli sono identità → nessuna ombreggiatura. Lampade: fino a **8**, point, falloff **lineare** a zero su `radius`, solo schiariscono (**niente luci colorate**). | Con `COLORMAP` non chiamata il colore è quello della texture; dopo, il **livello** atteso per una data distanza (0…32). |
| `W-TRANS` | Portale con flag **16**: la picture `mid` è **miscelata metà e metà** con ciò che sta dietro; texel con alpha 0 trasparente; poggia sul pavimento più alto e non si ripete in verticale. Miscela = **media per canale** in fixed point (`(a+b)>>1`): niente tabella `256×256`, niente ricostruzione dopo `COLORMAP` (§11). Le pareti traslucide si disegnano **dopo i thing**. | Parete traslucida davanti a un thing: il thing si vede attraverso; il colore è la **media per canale** attesa. |
| `W-INDEX0-SOLID` | Su parete/floor **pieno** (non masked) l'indice 0 lascia il pixel trasparente → si vedono i layer sotto. | Scena sopra un layer colorato: buchi del colore del layer. |
| `W-SLOPE` | `SLOPE s, kind, gx, gy[, ox, oy]` inclina pavimento (0), soffitto (1) o entrambi (2): `gx, gy` = salita per unità in x e y (`|gx|,|gy| ≤ 100`) attorno a `(ox, oy)` (default: centro delle pareti), dove il settore mantiene le quote date. Seguono il piano: pareti, gradini dei portali, piani, thing (i piedi), i piedi dell'osservatore, la collisione (il gradino si misura dove il corpo attraversa la parete), colpi e vista. Il piano è risolto **per pixel** dal raggio. | Rampe al 5 %: quota attesa in 4 punti noti; il gradino limite resta 24. |
| `W-PORTALHOLE` | `WORLD PORTALHOLE settore, x0, y0, x1, y1, to` apre un **buco rettangolare** tra due settori sovrapposti (`a` basso, `b` alto, `b.floor_z == a.ceil_z` entro `1e-4`; angoli dentro entrambi i poligoni; max **64** buchi per mondo; niente sovrapposizione sullo stesso piano). `WORLD.HOLES(settore)` conta i buchi che toccano il settore (`0` se inesistente o senza mondo). Nel renderer, il punto di piano dentro un buco traccia un raggio 3D che attraversa il buco e i portali (max 64 hop) e disegna il primo ostacolo oltre; con `nholes = 0` l'immagine è identica a prima. | Due settori sovrapposti con un buco: il pixel del buco mostra il piano inferiore, la profondità aumenta, i pixel fuori dal buco restano identici; comandi invalidi rifiutati senza cambiare il mondo. |

### 2.3 Movimento, collisione, raggi

| ID | Comportamento | Oracolo |
|---|---|---|
| `W-MOVE` | `MOVE forward,right` cammina **relativo alla vista**, con collisione: scivola lungo le pareti, sale gradini fino a **step** (24 di default), passa i portali in cui il corpo entra (apertura ≥ altezza del giocatore). Imposta `HIT` con bit **1** = una parete ha spinto, **2** = non si è mossi affatto, **4** = cambio di settore. | 10 casi headless: muro frontale, muro obliquo (scivolamento), gradino 24 sì / 40 no, portale basso no, portale alto sì, angolo, cambio settore. |
| `W-PLAYER` | Default: giocatore **56** alto, occhio a **46**, settore alto **128**, step **24**. L'occhio **insegue il pavimento** con una frazione per frame disegnato (40 %): **dipendente dal frame rate** → *diverso da noi* (vedi `T-FIXED`). | Due frame rate diversi devono dare la stessa posizione dell'occhio (nostro comportamento). |
| `W-EYE-CLAMP` | L'occhio è limitato a **2 unità sotto il soffitto**. | Soffitto basso: l'occhio non lo attraversa. |
| `W-CAMERA` | `CAMERA x,y,angle[,pitch[,lift]]` con errore "posizione fuori da ogni settore"; `lift` si somma all'altezza dell'occhio (salto, accovacciarsi). `SECTORZ(x,y,z)` risolve le stanze sovrapposte: settore col pavimento **più alto ≤ z** e soffitto sopra; altrimenti quello col pavimento più vicino. | Camera in punto fuori: errore; punto in due settori sovrapposti: si ottiene quello giusto a due quote diverse. |
| `W-SHOOT` | `SHOOT(range)` spara lungo la vista (anche su/giù col pitch): restituisce il **thing** più vicino colpito (entro **0.4 × larghezza** dal centro, fra i piedi e la cima), `−1` se nessuno. Pareti e porte chiuse fermano il colpo; i portali lo lasciano passare se l'apertura c'è **alla quota del colpo**. Poi `SHOTKIND` 0/1/2 (niente/parete/thing), `SHOTDIST`, `SHOTX`, `SHOTY`. | Bersaglio dietro un vetro smerigliato (flag 4): nessun colpo; dietro un portale aperto: colpo. |
| `W-USE` | `USE(reach)` restituisce il settore dietro il portale davanti entro la portata, `−1` se la parete più vicina è solida o non c'è nulla (è il test "apri la porta"; le porte portano un `TAG`). | Porta davanti vs parete piena davanti. |
| `W-SEES` | `SEES(n)` = **`1`** se il thing **ha** linea di vista verso l'occhio (da **70 %** della sua altezza all'occhio), **`0`** se non ce l'ha, **`−1`** se `n` non è un thing esistente (§12.3). Bloccano: porte chiuse, pareti solide, vetro smerigliato (flag 4). Il trace **si ferma anche sul pavimento e sul soffitto** del settore in cui si trova. | Thing al piano di sopra: non "visto" attraverso il soffitto. |
| `W-FLAGS` | Flag parete: **1** masked (la `mid` si disegna sopra l'apertura, indice 0 trasparente, non ripete in verticale, poggia sul pavimento più alto), **2** il movimento non passa (finestra, ringhiera), **4** non passano colpi e vista (vetro smerigliato), **8** la parete mostra il cielo, **16** traslucida. **I flag sono di un lato**: su una finestra vanno messi su entrambe le pareti. | Matrice 5 flag × 3 raggi (movimento, colpo, vista) = 15 casi. |

### 2.4 Tempo

| ID | Comportamento |
|---|---|
| `T-TICK` | Il mondo ha un orologio **che il programma avanza** (`TICK secondi`): pilota `SECMOVE` (unità/secondo), `ANIM` (texture `first…first+count−1` a `fps`), `SCROLL` (pavimento/soffitto/pareti, unità/secondo), `LIGHTFX` (1 flicker casuale fra `luce−amount` e `luce`, 2 pulse sinusoidale ±`amount`, 3 strobe a mezzo periodo; `rate` al secondo). `TIME` legge l'orologio; `LIGHTNOW` la luce dell'ultimo frame. |
| `T-SECMOVE` | `SECMOVE s, velocità, pavimento[, soffitto]` porta le quote a quei valori; `MOVING(s)` è `−1` mentre si muovono; `HEIGHT` ferma un mover. Porte/ascensori/trituratori: il programma avvia e interroga. |
| `T-FIXED` | **Diverso dal riferimento**: noi usiamo un **passo fisso** (default 1/60) con accumulatore e limite di catch-up, e l'interpolazione dell'occhio è funzione del tempo simulato, non del frame rate. Motivo: determinismo e golden image riproducibili. |
| `T-CLOCK` | Il tempo si legge in **tick interi** (oltre ai secondi), così animazioni e porte sono riproducibili: stesso seed + stessi input → stessa sequenza di frame. |

**Scelte nostre (P2, 2026-11-19).** Il documento dice *cosa* il motore deve fare; queste sono le forme concrete con cui lo fa, e l'oracolo le verifica una per una.

* **Catch-up**: un solo `TICK` accoda al massimo **10 s** (601 passi da 1/60) e l'eccedenza si scarta. Motivo: un frame lungo non deve produrre una spirale di passi che ne genera altri.
* **`SECMOVE`**: con il soffitto il settore trasla **rigido** (ascensore, pavimento e soffitto insieme); **senza** il soffitto si muove solo il pavimento (porta che sale) e il soffitto resta dov'è.
* **`ANIM`** anima **le picture del settore**: `tex_floor` sempre, `tex_ceil` solo se il settore ne aveva già una; le picture sono `first…first+count−1`, il frame è `int(phase × fps) % count`.
* **`SCROLL`**: `what` **0** = piani (pavimento e soffitto), **1** = pareti del settore; gli offset sono cumulativi e possono superare la dimensione della texture (si avvolgono nel campionamento).
* **`LIGHTFX`**: `kind` **0** = nessun effetto (la luce torna alla base), **1** flicker, **2** pulse, **3** strobe. Il flicker usa un **xorshift32 a seed fisso per settore**: casuale all'occhio, identico al bit fra due esecuzioni.
* **`LIGHTNOW(s)`** legge la luce dell'ultimo passo; **`LAMP x,y,z,radius,level`** aggiunge una lampada a runtime (stesso tetto di 8 del `WORLD`).
* **`MOVING`** è **`−1` in moto** e `0` fermo: deroga consapevole alla regola «`−1` = assente», perché è la sentinella che gli script BASIC del riferimento già usano (follow-up 13 del piano). `HEIGHT` ferma un mover e riporta `MOVING` a `0`.
* **Movers, animazioni, scroll e `LIGHTFX` non stanno nel documento mondo**: li avvia il programma via API. Il `.gmbscene` porta solo geometria, texture, `light` di settore, `flags` di parete e `lamps` — così un file resta un *mondo*, non un programma.

### 2.5 Invarianti di authoring (scoperte a proprie spese dal riferimento)

Queste non sono regole del renderer: sono **condizioni che l'autore del mondo deve rispettare**, e che noi controlliamo con un validatore (`W-*` → `tools/…/world_check`).

| ID | Invariante | Sintomo se violata |
|---|---|---|
| `W-INV-RAY` | **Ogni raggio deve finire su una parete**: nessun raggio deve uscire dal mondo. | Spazio vuoto/nero oltre il bordo. |
| `W-INV-HEIGHT` | Un settore che si guarda attraverso deve essere **almeno alto** quanto ciò che sta dietro; un portale **non è mai più alto del più basso dei due settori**. | Casa tagliata in altezza; cielo dove dovrebbe esserci il muro. |
| `W-INV-FLOOR` | Il soffitto di un settore deve stare **sopra** il pavimento. | Settore degenere, divisioni per zero. |
| `W-INV-HOLE` | Un buco (pilastro/apertura nel pavimento) **non deve toccare** le pareti del settore né un altro buco. | Fessure nere nel disegno. |
| `W-INV-CCW` | Ordine antiorario delle pareti, orario dei buchi, portale elencato da entrambi i lati con gli stessi estremi. | Immagine specchiata o portale che non si attraversa. |
| `W-INV-GHOST` | Un settore fantasma non deve essere il settore di una posizione. | Camera/thing "dentro" uno sfondo, collisioni assurde. |

---

## 3. `SCENE` — mesh (modello `M3D`)

### 3.1 Modello dati

| ID | Comportamento |
|---|---|
| `M-MODEL` | Il mondo è un insieme di **oggetti** (`0…16383`): mesh di triangoli con posizione, **yaw attorno a z**, livello di luce `0…255` e flag. La mesh è in coordinate dell'oggetto. `THING` (`0…1023`) sono billboard: picture `w×h` che guarda sempre l'osservatore, base a `z`. |
| `M-BUILD` | Costruzione: `VERTEX o,x,y,z[,u,v]` (vertici numerati da 0 per oggetto), `FACE o,a,b,c,tex`, `QUAD o,a,b,c,d,tex`, `BOX o,x1,y1,z1,x2,y2,z2,tex[,faces]`. `faces` è una **maschera**: 1 `+x`, 2 `−x`, 4 `+y`, 8 `−y`, 16 sopra, 32 sotto, default **63**. Senza `u,v` le coordinate texture seguono la posizione secondo la direzione della faccia. |
| `M-BOXANCHOR` | Le picture dei box sono **ancorate all'oggetto** (1 texel = 1 unità): due box adiacenti combaciano. |
| `M-FLAGS` | **1** masked, **2** translucido (miscela metà e metà, disegnato per ultimo, da lontano a vicino), **4** passabile (niente collisione, niente pavimento/soffitto), **8** see-through (passano colpi, `USE` e vista: vetro, ringhiera), **16** due lati. |
| `M-LIMITS` | Oggetti `0…16383`, thing `0…1023`, lampade **8**, clip near **2**, zone per gioco. |

**Stato P4 (2026-11-25)**: il BASIC espone i flag **1** (masked), **2** (traslucido) e **16** (due
lati) con `SCENE OBJECT r, g, b, flags, luce`; i flag **4** (passabile) e **8** (see-through)
riguardano collisione e raggi, che non sono ancora nella superficie `SCENE`.

### 3.2 Disegno

| ID | Comportamento | Oracolo |
|---|---|---|
| `M-CULL` | Ogni triangolo è scartato se: faccia posteriore (salvo `two-sided`), dietro l'osservatore, fuori schermo. Poi **clip sul piano near = 2** e rasterizzazione con **z-buffer** e **UV corretti in prospettiva**. | Triangolo a cavallo del near: il poligono clippato ha i vertici attesi. |
| `M-ORDER` | Ordine: **cielo** → oggetti **opachi e masked** → **particelle billboard** → **thing da lontano a vicino** (con depth test) → **traslucidi da lontano a vicino**. | Sovrapposizione vetro/thing: il thing si vede attraverso; due vetri: ordine corretto. |
| `M-LIGHT` | Luce per pixel = **luce dell'oggetto** + lampade + fog, con la riga di color map scelta da `COLORMAP`. Lampada: `amount × (1 − d/radius)`; con direzione e semiangolo è un **cono**: `spot = (cos θ − cos semiangolo) / (1 − cos semiangolo)` limitato a 0…1 (pieno sull'asse, zero al bordo). Solo schiarisce; le lampade sono additive **neutre**, la direzionale colorata è `M-LIGHT-COLOR`. | Lampada sull'asse: valore atteso; a 76° fuori cono: buio; puntata altrove: buio. |
| `M-LIGHT-COLOR` | `SCENE LIGHT dx, dy, dz, livello, r, g, b`: direzionale con colore `0…255` per canale (clampato, arrotondato; `NaN`/`Inf` = errore `SCENE LIGHT: colore non finito`). Il colore pesa solo sulla direzionale (lampade neutre, ambiente 40 neutro). Facce senza normali: `dcol = livello·col/255`, `luce_c = round(40 + (dcol−40)·cos/255)` in `lit_rgb` (3 byte/triangolo, allocati pigramente; `STATS("bytes")` invariato senza colore). Normali di vertice: `luce_c = round(base_c·(1 − k + k·f·col/255))`. La forma a 4 argomenti riporta il colore a bianco e lascia i byte di sempre. | `SCENE LIGHT 0,0,−1,255,255,128,0` su faccia bianca rivolta: `0xFF8000`, `255,255,255`: `0xFFFFFF`; 4 argomenti dopo il colore: `0xFFFFFF`; sopravvive a `RESET`. |
| `M-TONE` | Opzione del registro `scene.tone` (`AI SET OPTION`, nessuna variabile d'ambiente): `""`/`0`/`off`/`false`/`no` spento, altro acceso; letta a ogni `RENDER`. Reinhard esposto 2 sul frame intero: `out = (1022c + 255)/(510 + 4c)` (bianco 255→170), dopo il readback hardware e prima di `DEBUG`/`HASH`/`SAVE`/`PIXEL`. | Bianco 255 → `0xAAAAAA`; rosso pieno → `0xAA0000`; voce svuotata → hash e pixel di prima. |
| `M-SHADOWS` | `SCENE SHADOWS 0..2`: `0` spento (default), `1` mappa d'ombra dura, `2` PCF 2×2. Mappa di profondità ortografica 64×64 ricostruita a ogni `RENDER` lungo la direzione di `SCENE LIGHT`, sull'AABB mondo della geometria disegnata (LOD/instancing/skinning compresi), nessuna allocazione; bias costante `0.02` in profondità normalizzata. L'ombra (`shade` 0 = coperto, 1 = luce) attenua il solo termine direzionale: facce senza normali `q = round(q·shade)` (in ombra resta l'ambiente 40), normali di vertice `shade = 0` → `f = 0.18`. Senza luce o senza geometria la mappa è NULL; con `0` i byte del frame sono quelli di prima. Stato del modulo 3D che sopravvive a `RESET`/`CLEAR`; modo fuori `0..2` = errore `SCENE SHADOWS: modo 0..2 (0 spento, 1 dura, 2 PCF)`. | Faccia bianca in luce `0xD4D4D4`, in ombra `0x282828`; normali `0xD5D5D5` / `0x2E2E2E`; PCF 2×2 con pixel intermedio e hash diverso dalla dura; modo 0 riporta l'hash di partenza; errore catturabile; golden esistenti invariate. |
| `M-FX` | `SCENE FX 0..3`: `0` spento (default), `1` vignette, `2` FXAA-lite, `3` entrambi (vignette poi FXAA). Post-effect sul frame intero dopo readback hardware e tonemap e prima dell'overlay `DEBUG` (`PIXEL`/`HASH`/`SAVE` vedono il risultato). Vignette: `f = 255 − 150·d2/maxd` con `d2 = (2x−(w−1))² + (2y−(h−1))²`, `maxd = (w−1)² + (h−1)²`, canale `round(c·f/255)` (angoli `f = 105`, centro `255`). FXAA-lite: luma `(77R + 150G + 29B) >> 8`; se il contrasto con almeno un vicino ortogonale è `≥ 24`, media 5 punti `(2·centro + 4 vicini + 3)/6` per canale, vicini ai bordi limitati al bordo; aree piatte invariate. Stato del modulo 3D che sopravvive a `RESET`/`CLEAR`; modo fuori `0..3` = errore `SCENE FX: modo 0..3 (0 spento, 1 vignette, 2 FXAA, 3 entrambi)`. | Fondo `0x0F1729` e quad bianco 32×32: angolo `988969` / centro `16777215`; vignette angolo `395537`, centro invariato; FXAA pixel del bordo `3620429` / `14145755`, angolo invariato; hash distinti per 0..3; modo 0 riporta l'hash di partenza; errore catturabile; golden esistenti invariate. |
| `M-PARTICLE` | `SCENE PARTICLE n, x, y, z, size, r, g, b`: particella billboard nello slot `n` (`0..63`, 64 slot; riscrivere lo slot lo sostituisce). Quadrato di lato `size` centrato in `(x, y, z)`, rivolto alla camera (assi destro/alto della vista), colore `0..255` clampato e arrotondato, opaco e con depth test; passa da `gmb_3d_mesh_draw_env` (lampade, fog, color map; la direzionale non ha normali). Disegnata dopo gli oggetti opachi e prima di thing/traslucidi; una scena di sole particelle si disegna; non pickabile. Stato della scena azzerato da `RESET`/`CLEAR`; errori espliciti per slot fuori `0..63`, posizione/lato/colore non finiti e lato non positivo. | Target 32×32, camera `0,0,−6`, fov 60: particella rossa `size 2` in `(0,0,0)` → centro `16711680`, angolo `988969`, bordo fra pixel 10 e 11; colore `300,−5,127.6` → `16711808`; quad bianco a `z=−1` copre la particella a `z=0`, a `z=−2` la particella vince; `RESET`/`CLEAR` la tolgono; slot 64 e lato 0 catturabili; golden esistenti invariate. |
| `M-TILT` | `SCENE CAMERA x, y, z, yaw, pitch [, roll]`: la forma a 5 argomenti riporta il roll a `0`; la sesta aggiunge il roll in gradi attorno alla direzione di vista (tilt vero, non shear). `roll` finito (altrimenti `SCENE CAMERA: coordinate non finite`), nessun limite angolare; `TURN`/`MOVE`/`LIFT` conservano il roll, `RESET` lo azzera. La vista ruotata vale per mesh, particelle, thing, pick, debug, cielo e tronco della selezione del terreno; con `roll = 0` i byte sono quelli di sempre. | Target 32×32, camera `0,0,−6`, fov 60, tre particelle (rossa a destra, verde in alto, blu a sinistra): roll `+90` porta verde a destra, blu in alto e rossa in basso; roll `−90` porta rossa in alto e blu in basso; camera a 5 argomenti riporta l'hash di partenza; `TURN` conserva il roll; roll non finito catturabile e camera invariata; golden esistenti invariate. |
| `M-FOG` | `FOG d`: buio alla distanza `d`. `FAR d` salta ciò che è oltre. | Due oggetti a distanze note: righe di colormap attese. |
| `M-SKY` | Cielo = picture mappata **per angolo** attorno all'osservatore. | Rotazione di 360°: avvolgimento esatto. |
| `M-THINGS` | Thing disegnati **da lontano a vicino**, con depth test, base a `z`; contano per `SHOOT`/`SEES`. | Due thing sovrapposti: vince il vicino. |
| `M-PALALPHA` | In un oggetto **translucido**, un texel con **alpha < 255** (canale alpha della texture) si miscela con quell'alpha (0 = niente); alpha 255 = metà e metà. Masked e opachi **ignorano** l'alpha del texel. | Valori esatti: `75 = 50×3/4 + 150/4`, e alpha 0 = nessun disegno. |
| `M-NOPIC` | Numero di picture senza picture → `palette_rgb(numero)`: un vetro colorato non richiede picture. | Vetro con `palette_rgb` a cui è stato dato alpha 0: si vede attraverso, senza texture. |

#### Stato P4 — comportamenti realmente implementati (2026-11-25)

| ID | Superficie BASIC | Comportamento implementato |
|---|---|---|
| `M-LIGHT` | `SCENE LAMP n, x, y, z, raggio, quantità` e `…, dx, dy, dz, angolo`; `SCENE OBJECT r, g, b, flags, luce` | luce **per pixel** = luce base dell'oggetto (default `255`) + lampade, 8 slot; `amount × (1 − d/radius)`; cono `(cos θ − cos α)/(1 − cos α)` in `0…1`; somma clampata a `255`; lampade neutre |
| `M-LIGHT-COLOR` | `SCENE LIGHT dx, dy, dz, livello [, r, g, b]` | 4 argomenti = direzionale neutra (colore riportato a bianco); 7 = direzionale **colorata** per canale (clamp `0…255`, `NaN`/`Inf` errore esplicito): solo il termine direzionale prende il colore, l'ambiente resta neutro; per faccia in `lit_rgb`, con normali per pixel; stato di materiale che sopravvive a `RESET` |
| `M-TONE` | `AI SET OPTION "scene.tone", valore` | tonemap Reinhard esposto 2 sul frame intero, `(1022c+255)/(510+4c)`, acceso da qualunque valore non spento, dopo readback HW e prima di DEBUG/hash |
| `M-SHADOWS` | `SCENE SHADOWS 0..2` | 0 spento (default), 1 mappa dura, 2 PCF 2×2; mappa 64×64 della direzionale ricostruita a ogni `RENDER`, bias `0.02`; attenua solo il termine direzionale (faccia: `q` scalato, ambiente 40; normali: `f = 0.18` in ombra); sopravvive a `RESET`/`CLEAR`; modo fuori `0..2` = errore |
| `M-FX` | `SCENE FX 0..3` | 0 spento (default), 1 vignette (`f = 255 − 150·d2/maxd`), 2 FXAA-lite (contrasto luma `≥ 24`: media 5 punti), 3 entrambi; dopo readback/tonemap e prima di `DEBUG`/`HASH`/`PIXEL`/`SAVE`; sopravvive a `RESET`/`CLEAR`; modo fuori `0..3` = errore |
| `M-TILT` | `SCENE CAMERA x, y, z, yaw, pitch [, roll]` | 5 argomenti = roll 0; 6 = roll in gradi attorno alla direzione di vista; `TURN`/`MOVE`/`LIFT` conservano il roll, `RESET` lo azzera; vista ruotata per mesh, particelle, thing, pick, debug, cielo e selezione del terreno; roll non finito = errore `SCENE CAMERA: coordinate non finite` |
| `M-FOG` | `SCENE FOG d`, `SCENE FAR d` | fog `1 − dist/d` applicato alla luce; `FAR` salta i triangoli con distanza media `> d` (contano in `CULLED()`) |
| `M-FOG-COLOR` | `SCENE FOG d, r, g, b` | nebbia colorata: `lv_c = round(lv_c·k + fog_c·(1−k))`, `k = 1 − dist/d`; colori `0…255` arrotondati e clampati, non finiti = errore `SCENE FOG: colore non finito`; un comando rifiutato non cambia lo stato; la forma a 1 argomento riporta il colore a nero; `RESET` azzera; raster e hardware usano lo stesso nucleo RGB, ma il raster calcola luce e fog **per pixel** e l'hardware **per vertice** (interpolato sulla faccia): la parità byte-per-byte col raster non è garantita su triangoli grandi o con texture |
| `M-SKY` | `SCENE SKY repeat, shift` | picture mappata per angolo; `repeat` giri sui 360°, `shift` in giri; riempie solo i pixel con depth `0` e **non scrive** profondità; copia la texture alla chiamata |
| `M-THINGS` | `SCENE THING n, x, y, z, w, h` | billboard verticale con base in `(x, y, z)`, `y` = altezza; texture corrente; masked e due lati; depth test; da lontano a vicino |
| `M-ORDER` | `SCENE RENDER` | cielo → opachi/masked → thing far→near → traslucidi far→near |
| `M-PALALPHA` | flag `2` di `OBJECT` | alpha `255` = 50/50, alpha `< 255` = quella frazione, alpha `0` = niente; masked e opachi ignorano l'alpha |
| `C-SAME-COLORMAP` | `SCENE COLORMAP` | `q = (lv·31 + 127)/255`, `lv = q·255/31`; default spento, `RESET` lo spegne |

**Divergenze di superficie** (dichiarate, non dimenticanze):

* `SKY` non prende l'indice della picture: usa la **texture corrente** (`SCENE TEXTURE`), e i due
  argomenti sono **obbligatori** (`SKY repeat, shift` invece di `SKY tex [, repeat [, shift]]`).
* `THING` usa la texture corrente e non ha un argomento texture; la luce del thing è piena, senza
  verbo BASIC (`gmb_scene_thing_light` è solo facciata C).
* `LAMP` è **un solo verbo con due arità** (6 = point, 10 = spot con direzione e semiangolo).
* `SCENE VIEW w, h, fov` resta la forma di P3 (target e fov verticale), non `VIEW x, y, w, h, scale`.

Verifica: 6 golden (`lamp_point`, `lamp_spot`, `fog`, `sky`, `thing`, `order`) e 6 MiniTest
(`scene_lamp_point_spot`, `scene_fog`, `scene_far`, `scene_sky`, `scene_colormap`, `scene_thing`)
con gli **stessi valori** su C99Native, IL, PCode e VM/C; `P1-SELFTEST ok=139 fail=0`, `P1-ORACLE
ok=18 diff=0`.

#### `SCENE.PICK` — buffer di id per pixel (P5, 2026-11-26)

| ID | Superficie BASIC | Comportamento implementato |
|---|---|---|
| `M-PICK` | `SCENE PICK on\|off` + `SCENE.PICK(x, y)` | buffer di id per pixel **additivo** e **spento di default**: spento non si alloca e non si scrive nulla, quindi colore, profondità, `PIXEL`, `HASH`, `SAVE` e `PRESENT` restano byte per byte quelli di una scena senza pick. Acceso alloca un terzo array `w×h` di `uint32` accanto a colore e depth; lo stato sopravvive a `RESET`, come gli altri flag |
| `M-PICK-ID` | valore di `SCENE.PICK(x, y)` | l'id è l'**ordine di dichiarazione** degli `SCENE OBJECT`: `1…65536` (capacità dinamica della scena, `M-CAP`), stabile per tutta la vita della scena e rinumerato solo da `RESET` |
| `M-PICK-BG` | valore di `SCENE.PICK(x, y)` | `0` = **fondo**: nessuna geometria ha vinto il pixel. Fondo del target, cielo e **thing** valgono `0` (i thing sono billboard, non hanno id d'oggetto) |
| `M-PICK-DEPTH` | valore di `SCENE.PICK(x, y)` | l'id si scrive **dopo** il depth test, quindi l'occlusione vale: dove due oggetti si sovrappongono vince il **più vicino**, anche se dichiarato per primo. Con `SCENE AA on` l'id è quello del campione a **profondità minima** del pixel (i colori si mediano, l'id no) |
| `M-PICK-SENT` | sentinelle | `−1` = **assente o fuori**: `SCENE VIEW` mai chiamato (nessun target) oppure `x`/`y` fuori da `0…w−1` / `0…h−1`; è la stessa sentinella di `SCENE.PIXEL`. `−2` = **buffer spento**: il target esiste ma `SCENE PICK on` non è stato chiamato (o è stato spento). `−2` non ha altri significati |

**Perché `−1` e non `−2` senza target.** Due errori di scrittura diversi devono dare due numeri
diversi: `−2` dice "hai dimenticato `SCENE PICK on`", `−1` dice "hai dimenticato `SCENE VIEW`"
o sei fuori dallo schermo. Con `−2` anche senza target i due casi sarebbero indistinguibili, e
`−1` = "assente" è già la regola del dominio (`C-SENTINEL`, `SCENE.PIXEL`).

Verifica: `shared/minitests/3d/scene_pick.bas` (nessun target `−1`, pick spento `−2`,
occlusione `1` invece del lontano `2`, fondo `0`, fuori target `−1`, colore invariato) con gli
**stessi valori** su C99Native, IL, PCode e VM/C.

#### Renderer hardware con parità: PH (2026-12-15)

| ID | Superficie BASIC | Comportamento implementato |
|---|---|---|
| `M-HW-AVAIL` | `SCENE.HWAVAIL()` | `1` se il renderer hardware è caricabile a runtime (su macOS: contesto OpenGL 3.2 core CGL offscreen, funzioni GL/CGL caricate con `dlopen`/`dlsym` da `OpenGL.framework`), `0` altrove o senza GPU. La sonda è in cache; la lettura non alza errori |
| `M-HW-SELECT` | `SCENE SOFTWARE`, `SCENE HARDWARE` | `SOFTWARE` sceglie il raster software (`RENDERER=0`, sempre valido); `HARDWARE` sceglie il renderer hardware (`RENDERER=1`) solo se `HWAVAIL=1`, altrimenti è un errore BASIC catturabile (`SCENE HARDWARE: renderer hardware non disponibile`) e lo stato non cambia. La scelta sopravvive a `RESET`/`CLEAR` finché non viene cambiata |
| `M-HW-AUTO` | default `auto` | hardware solo se `HWAVAIL=1` **e** `gmb_gfx_present_video_is_real()` è vero (finestra/present reale); in headless (MiniTest, strumenti, CI) auto resta software. `SCENE HARDWARE` esplicito usa il percorso hardware anche headless (e fallisce catturabile senza GPU) |
| `M-HW-SIM` | ramo senza GPU simulato | `AI SET OPTION "scene.no_gpu", "1"` (voce del registro opzioni, **nessuna variabile d'ambiente**) forza `SCENE.HWAVAIL()=0` senza alterare la sonda reale in cache: `SCENE HARDWARE` resta l'errore catturabile, `SCENE.RENDERER()=0` e il render software funziona. `""`/`0`/`off`/`false`/`no` riattivano la sonda. Gate (`sim= 1`) e MiniTest `scene_renderer` coprono il ramo anche su macchina con GPU |
| `M-HW-RENDERER` | `SCENE.RENDERER()` | renderer effettivo del prossimo/ultimo frame: `0` software, `1` hardware; coerente con la scelta esplicita e con `auto` |
| `M-HW-PIPE` | pipeline hardware | FBO RGBA8 + depth24 della dimensione del target; fondo e cielo (già disegnati in software) come texture fullscreen; i triangoli arrivano **già clippati/cullati** da `gmb_3d_mesh_draw_env` e sono disegnati con pipeline depth, luce e fog **per vertice** (`gmb_3d_light_eval`/`_n`/`_n_shadow`, non per pixel come il raster), texture nearest/bilineare, masked, traslucente e tinta; i segmenti di `SCENE LINE` passano da `GL_LINES` con lo stesso clip e bias di profondità (`d*1.02+0.02`); readback RGBA→ARGB con righe rovesciate prima di `HASH`/`SAVE`/`PRESENT` |
| `M-HW-PARITY` | confronto PH | `tools/basic/check_3d_renderers.bas` disegna **10 scene** 64×48 con `SCENE SOFTWARE` e `SCENE HARDWARE` e confronta i pixel RGB via `SCENE.PIXEL`: media ≤ 2/255 (`meanx100 ≤ 200`) e pixel con almeno un canale a scarto > 2 ≤ 2% (`diffx100 ≤ 200`). Misurato 2026-12-15: 9 scene a media 0,00–0,04/255 con 0 pixel oltre soglia, scena con linee a media 0,90/255 e 1% pixel; tutte con `DRAWN > 0`. `HWAVAIL=0` = **SKIP dichiarato**, non verde finto |
| `M-HW-LIMITS` | limiti dichiarati | in hardware `SCENE PICK` (buffer di id), il contatore `pixels` di `SCENE.PIXELS()`/`STATS`, la normal map di dettaglio, l'overlay `DEBUG` wireframe/normali e `AA` restano del renderer software o non si applicano; l'overlay del frustum (`DEBUG 2+`) è disegnato in software dopo il readback |
| `M-HW-TEST` | verifica | MiniTest `shared/minitests/3d/scene_renderer.bas` (branch su `HWAVAIL`, selezione/errore catturabile/`RESET`/hash software/parità/`sim` con `scene.no_gpu=1`) e sample `shared/samples/3d/RendererBackend.bas`; gate `tools/sh/check_3d_renderers.sh` (inventario, confronto 10 scene, SKIP dichiarato senza GPU, parità software 4 gambe, ramo senza GPU simulato con `sim= 1` in ogni caso) |

Verifica: MiniTest `3d/scene_renderer.bas` → `avok= 1|auto= 0|sw= 1|hw= 1|par= 1|res= 1|back= 1|sim= 1`
su C99Native (A/B `cc` + `tools/sh/zcc`), IL, PCode e VM/C; sample `RendererBackend.bas` identico
sulle quattro gambe; gate `check_3d_renderers.sh` exit 0.

#### Raggi: `SHOOT` / `USE` / `SEES` (P5, 2026-11-27)

| ID | Superficie BASIC | Comportamento implementato |
|---|---|---|
| `M-RAYS` | `SCENE.SHOOT(range)`, `SCENE.USE(reach)` | il raggio parte dall'**occhio** e segue la vista (yaw + pitch, direzione già unitaria); gli ostacoli sono gli **AABB MONDO** degli oggetti — la stessa fonte della collisione (`M-COLLIDE`) e delle quote (`M-FLOOR`), non una seconda copia della geometria |
| `M-RAYS-FLAGS` | quali flag lasciano passare | passa **solo** il flag **8** (see-through), per colpi e vista; il flag **4** (passabile) **non** è trasparenza: ferma il colpo. `USE` ignora **tutti** i flag, come da specifica («l'oggetto davanti qualunque siano i flag») |
| `M-RAYS-THING` | `SHOOT` contro i thing | il thing è un **cilindro verticale** di raggio `w/2`, da `y` a `y+h`; il colpo lo prende prima della geometria dietro e vale `SHOTKIND = 2` |
| `M-RAYS-ID` | valore di ritorno di `SHOOT` | `−1` niente, altrimenti l'id: **oggetto** `1…n` (lo stesso di `SCENE.PICK`, `M-PICK-ID`) o **indice del thing** `0…255`; `SHOTKIND` (0/1/2) dice quale dei due |
| `M-RAYS-SHOT` | `SHOTKIND`, `SHOTOBJ`, `SHOTDIST`, `SHOTX/Y/Z` | stato dell'**ultimo** `SHOOT`: `SHOTKIND` 0/1/2, `SHOTOBJ` = id dell'oggetto (`0` se non era un oggetto, la stessa sentinella del fondo di `PICK`), `SHOTDIST` = distanza (`−1` nessun colpo), `SHOTX/Y/Z` = punto colpito (`−1000000` = assente, `C-SENTINEL`). `USE` **non** tocca questo stato |
| `M-RAYS-SEES` | `SCENE.SEES(n)` | linea di vista dal **70%** dell'altezza del thing verso l'occhio: `1` vede, `0` non vede, `−1` thing inesistente (`C-DIVERGE-SEES`); i thing **non** fanno da ostacolo alla vista (un billboard non nasconde) |
| `M-RAYS-SENT` | argomento non valido | `range`/`reach` non positivo o non finito = **niente in portata** (`−1`), mai un errore di superficie: `SHOOT`/`USE`/`SEES` sono letture (§1) e tornano un numero |
| `M-RAYS-TIE` | due ostacoli alla stessa distanza | vince l'**id più basso**, cioè l'ordine di dichiarazione — la stessa regola di `M-ZONE`; fra un **oggetto** e un **thing** equidistanti vince l'oggetto |
| `M-RAYS-NOALLOC` | costo | la scansione legge il buffer degli AABB già riservato (`gmb_3d_scene_bounds_all`): `SHOOT`/`USE`/`SEES` non allocano e non entrano nel conto `allocs` del frame |

Verifica: `gmb_3d_oracle --raycheck` (**P5-RAYS ok=22 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_ray.c`) e `shared/minitests/3d/scene_rays.bas` con gli **stessi valori**
su C99Native, IL, PCode e VM/C (flag 8 attraversato, flag 4 no, `USE` che prende il vetro,
thing colpito a `z − w/2`, `SEES` 1/0/`−1`, argomento nullo o `NaN` = nessun colpo senza errori).

#### Statistiche: `SCENE.STATS(nome$)` (P5, 2026-11-27)

| ID | Superficie BASIC | Comportamento implementato |
|---|---|---|
| `M-STATS` | `SCENE.STATS(nome$)` | **una lettura, un nome**: il valore è il contatore già presente nel motore (`SCENE.TRIS/DRAWN/CULLED/PIXELS` restano le stesse letture, non una seconda copia). Chiavi: `"tris"`, `"draw"`, `"culled"`, `"pixels"`, `"objs"`, `"bytes"`, `"allocs"`, `"renders"`, `"renders_max"` |
| `M-STATS-GEOM` | `"tris"`, `"objs"`, `"bytes"` | geometria **dichiarata**: triangoli e oggetti correnti; `bytes` = memoria **riservata** (capacità, non uso: 11 float per vertice, indici e luci per triangolo, oggetti e i tre scratch) e quindi **non** scende con `RESET`, che conserva la capacità (`M-CAP`) |
| `M-STATS-PASS` | `"draw"`, `"culled"`, `"pixels"` | contatori dell'**ultimo `RENDER`**, gli stessi di `SCENE.DRAWN/CULLED/PIXELS`. Non sono una partizione della geometria: un triangolo tagliato dal frustum finisce in `CULLED` **e** in `DRAWN` (guida §3) |
| `M-STATS-FRAME` | `"renders"`, `"renders_max"` | `renders` = `RENDER` chiamati nel **frame aperto**: `PRESENT` chiude il frame e lo azzera, `RESET` azzera tutto; un programma che non presenta mai legge il totale dall'ultimo `RESET`. `renders_max` = il massimo raggiunto dopo `RESET`: **> 1 = più `RENDER` nello stesso giro** (`R6` della nota tecnica). La chiusura del frame ha **un punto solo**, `gmb_scene_present_done()`: la chiama `gmb_scene_present()` e la chiamano le gambe che copiano il frame fuori da essa (IL/PCode via `Scene3DNative.Present`, VM/C) dopo una copia riuscita — senza quella chiamata `renders` non riparte, ed è la divergenza che il MiniTest sorveglia |
| `M-STATS-ALLOC` | `"allocs"` | allocazioni del modulo 3D **dall'avvio del processo** (`gmb_3d_alloc_count`): non si azzera mai, `RESET` compreso — è la prova di `R4` («nessuna allocazione per frame»), non una statistica della scena |
| `M-STATS-SENT` | chiave ignota o `NULL` | `−1` (`C-SENTINEL`): è una lettura, non alza errori di superficie e non inventa un valore. Le chiavi **non distinguono maiuscole** (`"TRIS"` = `"tris"`), come tutto il linguaggio |
| `M-STATS-MS` | perché non c'è `frame_ms` | **divergenza dichiarata** da piano §4.3 (`"ms"`) e nota tecnica (`"frame_ms"`): un orologio dentro `RENDER` è esattamente ciò che §0septies vieta («il costo si legge dai contatori, non da un cronometro sotto contesa»). Il tempo di un frame lo misura fuori il banco (`tools/sh/bench_3d.sh`), che non entra nel motore; `renders`/`allocs` sono i due numeri che il motore può garantire deterministici |

Verifica: `gmb_3d_oracle --statscheck` (**P5-STATS ok=22 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_stats.c`) e `shared/minitests/3d/scene_stats.bas` con gli **stessi
valori** su C99Native, IL, PCode e VM/C (geometria dichiarata, pass a zero prima del `RENDER`,
due `RENDER` nello stesso frame con `renders_max = 2`, **`PRESENT` che azzera `renders` lasciando
`renders_max`**, chiave ignota `−1`, `RESET` che azzera i contatori e conserva `bytes`).

#### Keyframe TRS: `SCENE KEY` / `SCENE TIME` (P5, M-KEY)

| codice | regola | comportamento |
|---|---|---|
| `M-KEY` | `SCENE KEY o, t, x, y, z, yaw, pitch, roll` | dichiara una chiave TRS dell'oggetto `o` (`1..nobj`, ordine di dichiarazione come `SCENE.PICK`) al tempo `t` in secondi (`>= 0`). Il comando **non muove niente**: è una dichiarazione, e la campiona `RENDER`. Tetti dichiarati: **32 chiavi per oggetto**, **65536 per scena**; oltre, `E_ARG` con messaggio |
| `M-KEY-SAMPLE` | quando si campiona | **`RENDER`**, al tempo di scena fissato da `SCENE TIME`. Il campione è scritto **nell'oggetto**: modello, culling, quote e raggi lo leggono come se venisse da `OBJPOS`. Un oggetto con piste viene quindi riportato al campione a ogni frame: `OBJPOS` su quella pista non ha effetto visibile |
| `M-KEY-INTERP` | fra due chiavi | interpolazione **lineare** su tutte e sei le componenti, gradi compresi e **senza avvolgimento** (350 → 10 passa per 180: scelta dichiarata, non un caso). Due chiavi allo stesso tempo: vince la seconda, quella scritta per ultima |
| `M-KEY-CLAMP` | fuori dall'intervallo | prima della prima chiave vale la prima, dopo l'ultima vale l'ultima: **nessuna estrapolazione** |
| `M-KEY-TRS` | pitch e roll | ruotano davvero, ordine **Y→X→Z** (`gmb_3d_m4_model_trs`). Con pitch = roll = 0 si passa da `gmb_3d_m4_model`: modello **bit-identico**, quindi culling, quote e golden delle scene senza chiavi non cambiano |
| `M-KEY-CLOCK` | `SCENE TIME t` | tempo di scena in secondi (`>= 0`). **Non avanza da sé** (T-FIXED): lo muove il programma, quindi lo stesso programma dà sempre gli stessi frame. `RESET` lo riporta a 0 e cancella le piste |
| `M-KEY-ALLOC` | costo per frame | **zero allocazioni**: il campionamento legge array già riservati e scrive negli oggetti (le chiavi allocano alla dichiarazione; `P5-KEY` tiene `allocs` fermo su 50 frame) |

Verifica: `gmb_3d_oracle --keycheck` (**P5-KEY ok=49 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_key.c`) e `shared/minitests/3d/scene_key.bas` con gli **stessi valori**
su C99Native, IL, PCode e VM/C: posizione interpolata e clamp letti dal buffer di `PICK`, yaw e
pitch a 90° che mettono il quad di taglio, roll che cambia il frame, `RESET` che azzera le piste.

#### Livello di dettaglio: `SCENE LOD` (P5, M-LOD)

| codice | regola | comportamento |
|---|---|---|
| `M-LOD` | `SCENE LOD o, dist, mesh` | dichiara il livello di dettaglio dell'oggetto `o` (`1..nobj`, ordine di dichiarazione come `SCENE.PICK`): quando la distanza fra l'**occhio** e l'**origine** di `o` supera `dist` (unità mondo, `>= 0`), `RENDER` disegna la geometria dell'oggetto `mesh` — stessa trasformazione (posizione, `yaw`, `pitch`, `roll`) e stessa tinta di `o`. Il comando non disegna: dice **quale** geometria disegnare |
| `M-LOD-SWITCH` | la soglia | confronto **stretto** (`>`, non `>=`): alla distanza esatta vince ancora la geometria piena. `dist = 0` = sempre la mesh (l'occhio non sta nell'origine dell'oggetto) |
| `M-LOD-MESH` | che cos'è `mesh` | un oggetto **come gli altri**: continua a disegnarsi per conto suo (di norma lo si tiene lontano o fuori dal frustum) e non riapplica il proprio LOD — **un livello solo**, quindi nessuna catena e nessun ciclo. `mesh = o` non sostituisce niente: riporta l'oggetto alla propria geometria e al proprio materiale, quindi **annulla un'istanza attiva** (`M-INST-LAST`) — non è un errore |
| `M-LOD-IDENTITY` | identità | la geometria sostituita mantiene l'identità di `o`: `SCENE.PICK` e il buffer di id restituiscono **`o`**, non `mesh`; la tinta è quella di `o` |
| `M-LOD-VIS` | cosa **non** cambia | è solo una scelta di disegno: AABB mondo, `FLOORAT`/`CEILAT`, `SHOOT`/`USE`/`SEES` e collisione restano quelli della geometria **dichiarata** di `o`. Un cambio di dettaglio non sposta il mondo sotto i piedi del giocatore, e golden e raggi delle scene senza LOD non cambiano. L'unica eccezione, dichiarata sotto, è il **culling del frustum**, che guarda la geometria disegnata |
| `M-LOD-CULL` | culling del frustum | il test di visibilità dell'oggetto usa l'AABB **locale della geometria che sta per essere disegnata** (quella di `mesh`), trasformato con il modello di `o`: la scatola dichiarata di `o` non entra nel test. Quindi un oggetto può essere fuori dal frustum con la geometria piena e dentro con la sostitutiva (o il contrario), e `DRAWN`/`CULLED` contano i triangoli della geometria scelta, non quelli dichiarati |
| `M-LOD-EMPTY` | oggetto senza geometria | un `SCENE OBJECT` senza vertici può fare da **ospite** del solo LOD: sotto la soglia non disegna niente (la sua geometria è vuota), oltre la soglia disegna la mesh con trasformazione, tinta e identità di `o`. Non entra nell'AABB mondo (`nvert <= 0`), quindi non è ostacolo per quote, raggi o collisione; `SCENE.PICK` lo restituisce dove la mesh disegnata copre il pixel. La regola è simmetrica: se è la `mesh` a non avere geometria, oltre la soglia non si disegna niente e non è un errore — il test dei triangoli è sulla geometria scelta, non su `o` |
| `M-LOD-RESET` | `RESET` e ri-dichiarazione | `SCENE RESET` azzera il LOD insieme alla geometria; l'ultima `SCENE LOD` su un oggetto vince (è un setter, non una pista) |
| `M-LOD-ALLOC` | costo per frame | **zero allocazioni**: due campi nell'oggetto, letti dal frame (`P5-LOD` tiene `allocs` fermo) |

Verifica: `gmb_3d_oracle --lodcheck` (**P5-LOD ok=35 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_lod.c`) e `shared/minitests/3d/scene_lod.bas` con gli **stessi valori**
su C99Native, IL, PCode e VM/C: soglia stretta, geometria sostitutiva visibile solo quando il LOD
la disegna (le mesh stanno oltre il far plane), identità di `PICK`, un livello solo, raggi che
restano quelli dichiarati, `RESET` che azzera il LOD. `M-LOD-CULL` e `M-LOD-EMPTY` sono
comportamenti del frame come gli altri, ma non hanno ancora un controllo headless dedicato:
`P5-LOD` non distingue una scatola di culling dall'altra né dichiara un oggetto senza vertici.

#### Instancing per materiale: `SCENE INSTANCE` (P5, M-INST)

| codice | regola | comportamento |
|---|---|---|
| `M-INST` | `SCENE INSTANCE o, src` | dichiara che l'oggetto `o` (`1..nobj`, ordine di dichiarazione come `SCENE.PICK`) disegna la **geometria** e il **materiale** dell'oggetto `src`: geometria e materiale si dichiarano **una volta** e valgono per N collocazioni, ognuna con la propria trasformazione (posizione, `yaw`, `pitch`, `roll`) e la propria tinta. Il comando non disegna: dice **quale geometria e quale materiale** |
| `M-INST-MAT` | che cos'è il materiale | il **byte dei flag** e la **luce base** vengono da `src`, così come sono dichiarati; sul disegno contano `1` masked, `2` traslucido e `16` due lati, gli altri bit non lo toccano e raggi/collisione restano quelli dichiarati di `o` (`M-INST-VIS`). La tinta resta quella di `o`, così ogni istanza ha il suo colore. Texture, `SMOOTH`/`ALPHA`/`TWOSIDED`/`AA` sono stato di **scena** (uno per frame), non dell'oggetto |
| `M-INST-SRC` | che cos'è `src` | un oggetto **come gli altri**: continua a disegnarsi per conto suo (di norma lo si tiene fuori scena o fuori dal frustum) e **un livello solo** — la sorgente non riapplica la propria istanza né il proprio LOD, quindi nessuna catena e nessun ciclo. `src = o` riporta `o` alla propria geometria e al proprio materiale, quindi annulla un'istanza e un `LOD` attivi (`M-INST-LAST`): non è un errore |
| `M-INST-LAST` | `INSTANCE` e `LOD` | si contendono la stessa scelta («quale geometria»): l'ultima dichiarazione vince e azzera l'altra. Cambia il materiale: dopo un `INSTANCE` il `LOD` torna a flag e luce di `o`; dopo un `LOD` l'`INSTANCE` prende quelli di `src` |
| `M-INST-IDENTITY` | identità | `SCENE.PICK` e il buffer di id restituiscono **`o`**, non `src` |
| `M-INST-VIS` | cosa **non** cambia | è solo una scelta di disegno: AABB mondo, `FLOORAT`/`CEILAT`, `SHOOT`/`USE`/`SEES` e collisione restano quelli della geometria **dichiarata** di `o`. Un ospite senza vertici non è un ostacolo e non ha quote. Il **culling del frustum**, invece, usa l'AABB della geometria disegnata con il modello di `o`, come `M-LOD-CULL` |
| `M-INST-EMPTY` | oggetto senza geometria | un `SCENE OBJECT` senza vertici può fare da puro **ospite** dell'istanza: disegna la geometria di `src` a ogni frame, **senza soglia di distanza** (a differenza del LOD, che ne ha una) |
| `M-INST-ALLOC` | costo per frame | **zero allocazioni**: un intero nell'oggetto, letto dal frame (`P5-INST` tiene `allocs` fermo) |

Verifica: `gmb_3d_oracle --instcheck` (**P5-INST ok=92 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_inst.c`) e `shared/minitests/3d/scene_instance.bas` con gli **stessi
valori** su C99Native, IL, PCode e VM/C: geometria della sorgente con trasformazione e identità di
`o`, materiale della sorgente (luce 128 → pixel `0x800000`) distinto da quello del LOD
(`0xFF0000`), un livello solo, `src = o`, culling sulla geometria disegnata, raggi e quote sulla
dichiarata, `RESET`.

#### Skinning a 64 ossa: `SCENE BONES`, `POSEBONE`, `WEIGHT`, `ANIM` (P5, M-SKIN)

| codice | regola | comportamento |
|---|---|---|
| `M-SKIN` | i quattro comandi | `SCENE BONES n` dichiara lo scheletro della scena (`0..64` ossa); `SCENE POSEBONE b, x, y, z, yaw [, pitch, roll]` dà la posa dell'osso `b` (`1..n`); `SCENE WEIGHT o, v, bone, w` lega il vertice `v` dell'oggetto `o` all'osso `bone` con peso `w`; `SCENE ANIM b, t, x, y, z, yaw [, pitch, roll]` dichiara una chiave dell'osso `b` al tempo `t`. Nessuno dei quattro disegna: dichiarano |
| `M-SKIN-POSE` | che cos'è una posa | una **TRS nello spazio dell'oggetto**, la stessa convenzione di `OBJPOS`/`KEY` (posizione, `yaw`, `pitch`, `roll`; la forma corta ha `pitch = roll = 0`). La posa di default è l'**identità**: non esiste una bind pose separata — la matrice dell'osso È la trasformazione dei vertici che gli sono legati, quindi una scena senza `POSEBONE` dà gli stessi byte di sempre |
| `M-SKIN-WEIGHT` | che cos'è un peso | il vertice `v` è **0-based e relativo all'oggetto** `o` (come gli indici di `QUAD`/`TRI`), il peso `w` è `0..1` e viene **clampato**. Massimo **due influenze** per vertice; la terza è un errore esplicito (`E_ARG`), non una caduta silenziosa. Ripetere `WEIGHT` con lo stesso osso aggiorna quel peso |
| `M-SKIN-BLEND` | la fusione | lineare, **normalizzata alla somma**: `p' = (w0·M0·p + w1·M1·p) / (w0 + w1)`. Quindi `w = 0` non muove il vertice, due pesi uguali danno il punto medio, un peso solo (anche `0,25`) vale la matrice intera |
| `M-SKIN-NRM` | normali e luce | si skinano le **posizioni**: la luce per faccia (`M-LIGHT`) legge le posizioni skinnate. Le normali dichiarate (`M-LIGHT-N`) restano quelle del vertice: skinning e normali per vertice non si combinano |
| `M-SKIN-VIS` | cosa **non** cambia | AABB mondo, `FLOORAT`/`CEILAT`, `SHOOT`/`USE`/`SEES` e collisione restano quelli della geometria **dichiarata** di `o`, come `M-LOD-VIS`/`M-INST-VIS`. Anche il **culling del frustum** usa l'AABB dichiarato (non quello della posa): una posa che porta i vertici molto fuori dalla scatola può essere scartata in anticipo — limite dichiarato |
| `M-SKIN-BONES` | ridichiarare lo scheletro | `SCENE BONES` azzera pose **e pesi**: cambiare scheletro non lascia legature appese a ossa che non esistono più. `BONES 0` spegne tutto |
| `M-SKIN-RESET` | `RESET` | azzera ossa, pose e pesi: la scena torna al percorso di sempre, senza buffer del skinning letti dal frame |
| `M-SKIN-ALLOC` | costo | i pesi sono **4 byte per vertice** (due ossi da un byte, due pesi da un byte) e i loro buffer **esistono solo per le scene che usano `WEIGHT`**: le altre non pagano né memoria né un passaggio in più. `RENDER` non alloca; le 64 matrici TRS si calcolano una volta per frame |
| `M-SKIN-KEY` | piste di chiavi degli ossi | `SCENE ANIM b, t, …` è l'analogo di `SCENE KEY` per le ossa: le chiavi si **ordinano da sole** per (osso, tempo), `RENDER` le campiona al **tempo di scena** (`SCENE TIME`, lo stesso degli oggetti) e **scrive la posa nell'osso** — da lì in poi vale come un `POSEBONE`, quindi pista e posa a mano sono lo stesso stato e l'ultima scritta vince (la pista viene campionata per ultima, quindi batte il `POSEBONE`). Prima della prima chiave vale la prima, dopo l'ultima l'ultima (§clamp, nessuna estrapolazione); fra due chiavi si interpola linearmente su tutte e sei le componenti, gradi compresi e senza avvolgimento (350→10 passa per 180, come `M-KEY`). Tetti: **32 chiavi per osso, 65536 per scena**. `BONES` svuota le piste insieme a pose e pesi (cambiare scheletro cambia il significato di «osso 3»); `RESET` le azzera con tutto il resto. `ANIM` qui è dentro `SCENE`: il `WORLD ANIM` dei settori (picture animate) è un altro comando, di un altro dominio |
| `M-SKIN-POSE-2` | chi decide la posa | in un frame la posa di un osso è **una sola**: il `POSEBONE` la scrive, la pista la scrive al campionamento di `RENDER`, e il risultato è quello che finisce nella matrice. Senza piste, `POSEBONE` resta l'unico modo e non c'è nessun costo in più |

Verifica: `gmb_3d_oracle --skincheck` (**P5-SKIN ok=59 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_skin.c`) e i MiniTest `shared/minitests/3d/scene_skin.bas` (pose e pesi) e
`scene_anim.bas` (piste di chiavi) con gli **stessi valori** su C99Native, IL, PCode e VM/C: peso 0 e
posa identità che non cambiano un byte (hash uguale), posa `+10`/`+20` che sposta il quad di
9,2/18,5 px, fusione 1:1 al punto medio, peso singolo normalizzato, terza influenza rifiutata, raggi e
quote sulla geometria dichiarata, `BONES` e `RESET` che azzerano pesi e piste, zero allocazioni per
frame; chiavi a metà tempo (posa +10), clamp prima/dopo, pista che batte il `POSEBONE`, tetto di 32
chiavi per osso.

#### Audio posizionale: `SCENE SOUND` (P6, 2026-11-28)

| ID | Superficie BASIC | Comportamento implementato |
|---|---|---|
| `M-SND` | `SCENE SOUND n, freq, dur, x, y, z, dist, vol` | sorgente posizionale nello slot **n 1..16**: suona un tono `freq` Hz per `dur` secondi **alla posizione** `(x, y, z)` e la conserva nella scena. Il **listener è la camera** (`SCENE CAMERA`): non esiste un secondo listener |
| `M-SND-GAIN` | attenuazione | `gain = clamp(1 − d/dist, 0, 1) × vol/100`, con `d` = distanza occhio→sorgente. Oltre `dist` il gain è **0** (clamp, mai negativo); `dist = 0` = **nessuna attenuazione** (gain = vol/100). `vol` 0..100 |
| `M-SND-PAN` | pan | proiezione della direzione camera→sorgente sull'**asse destro** della camera, `−1` sinistra … `+1` destra, clampata. L'asse destro con up `+y` è `(−cos yaw, 0, sin yaw)`: a yaw 0 il **+x è a sinistra** (la convenzione dello schermo, `SCENE.PIXEL`). Il **pitch non entra** nel pan; sorgente sull'occhio = pan 0 |
| `M-SND-PCM` | dove si applica il pan | nei **campioni che sintetizziamo** (pan lineare: centro a piena ampiezza, gli estremi lasciano un solo canale). La tabella `dlopen` del mixer **non cambia**: nessun `Mix_SetPanning`, nessun simbolo in più. Dal confine del synth a 8 voci (`docs/ADR-Audio-Confine-Synth.md`, `M-AUD-NOMIX`) quella tabella **non esiste più**: il pan si applica nel mix del synth per campione; i numeri di `M-SND-GAIN`/`M-SND-PAN` restano questi |
| `M-SND-VOICE` | voce di una sorgente | `voce = (slot − 1) mod 8`, **stabile** finché il tono suona e nessun altro comando prende la voce (ADR D-4): al massimo **8 sorgenti contemporanee**, la nona ruba la voce dello slot che la occupa — lo stesso limite di oggi (`M-SND-NOWAIT`), ora dichiarato e verificabile. Le due letture restano per **slot**, non per voce. La voce è **condivisa** con `SOUND`/`PLAY` e vale una regola sola (ADR D-9): un proprietario per voce, l'ultimo comando vince in **entrambe** le direzioni, il preempted si cancella e non migra; perdere la voce **non** svuota lo slot e `RENDER` non la reclama |
| `M-SND-LIVE` | gain/pan di un tono già avviato | `RENDER` ricalcola gain/pan dalla camera corrente e il motore li applica alla voce **dal blocco successivo**, senza riavviare il tono (`M-AUD-POS-LIVE`) e **solo se** lo slot ne è ancora il proprietario: un `RENDER` non ruba voci (ADR D-9). Lo scatto allo `SCENE SOUND` resta quello del comando; la sorgente che si muove rispetto all'occhio è ora seguita, non congelata |
| `M-SND-SNAP` | pan di un tono | è uno **scatto** al momento del comando: il tono già avviato non si risuona (e non riparte). `RENDER` **ricalcola** gain e pan della sorgente una volta per frame (dalla camera corrente), le due letture li espongono e il tono in corso li segue dal blocco dopo (`M-SND-LIVE`), se lo slot possiede ancora la voce (`M-SND-VOICE`, ADR D-9) |
| `M-SND-READ` | `SCENE.SOUNDGAIN(n)`, `SCENE.SOUNDPAN(n)` | gain 0..1 e pan −1..1 della sorgente; sentinelle `−1` (gain) e `−2` (pan) per slot **vuoto o fuori 1..16** (il pan valido include −1). Sono **letture**: non alzano errori di superficie |
| `M-SND-NOWAIT` | costo | il comando **non attende**: è un effetto one-shot e non blocca un worker GPM (§0ter — in VM/C non esiste una coroutine per il frame C del syscall). I chunk si liberano al `SCENE SOUND` successivo in cui il canale ha finito (8 toni sovrapposti). Senza device (headless) non si sente nulla, ma gain e pan si calcolano lo stesso: è ciò che rende la superficie verificabile |
| `M-SND-ERR` | argomenti non validi | errore **esplicito**, mai un no-op silenzioso: slot fuori 1..16, `freq` fuori 1..20000 Hz, `dur` fuori 0..30 s, posizione non finita, `dist` negativa, `vol` fuori 0..100. Un rifiuto non tocca lo slot |
| `M-SND-RESET` | `RESET` | svuota gli slot con il resto della scena |

Verifica: `gmb_3d_oracle --audiocheck` (**P6-SND ok=32 fail=0**, dentro `check_3d_oracle.sh`, gate
A/B `cc`+`zcc` su `gmb_3d_audio.c`) e `shared/minitests/3d/scene_sound.bas`, identico su C99Native,
IL, PCode e VM-C.

#### Ciclo di gioco: input (P6, 2026-11-28)

Non ci sono comandi nuovi: il primo passo di un gioco è un **controllore** scritto in BASIC con i
verbi che esistono già (`PLAYER`/`MOVE`/`TURN`/`LIFT`, `FLOORAT`) e i lettori di input del
linguaggio (`JOY.MASK`, `MOUSE.X/Y`, `MOUSE.PRESENT`). Qui è dichiarato cosa quei verbi
**garantiscono** quando li guida l'input:

| ID | Comportamento |
|---|---|
| `M-INPUT-MASK` | `JOY.MASK(id)` è una maschera stabile: **1** su, **2** giù, **4** sinistra, **8** destra, **16** fuoco, **32** secondo tasto. Il vettore di movimento è `avanti = bit0 − bit1`, `destra = bit3 − bit2`: le direzioni opposte si **annullano** (nessuna priorità, nessun "ultimo vince") |
| `M-INPUT-LOOK` | mouse-look = delta di `MOUSE.X/Y` (posizione, quindi differenza fra frame) × sensibilità → `TURN` in gradi. Il limite del pitch è **±88**: `TURN` **rifiuta** ±89 con errore esplicito (`M-COLLIDE`), quindi il **clamp è del controllore** — un gioco non deve poter fermare il worker per un pitch troppo alto |
| `M-INPUT-JUMP` | il motore **non** ha una fisica verticale: il salto è `vy` + `LIFT vy` per frame con la gravità del gioco. L'atterraggio si chiede a `FLOORAT(x, piedi, z)` e il corpo ci si mette con `LIFT fl − piedi`; `−1000000` = nessuna superficie (si continua a cadere) |
| `M-INPUT-CROUCH` | accovacciarsi = `PLAYER raggio, altezza, occhio, step` con l'occhio più basso: `PLAYER` **conserva i piedi** (`M-PLAYER`), quindi la testa scende e il corpo non sprofonda. Non cambia la collisione ed è una scelta di telecamera, dichiarata |
| `M-INPUT-AIR` | `MOVE` **riappoggia il corpo** alla superficie calpestabile entro lo `step` (`M-COLLIDE`: è ciò che fa scendere le scale), quindi da in aria riporta giù: un salto che continua a chiamare `MOVE` non si stacca mai. Il controllore sospende `MOVE` mentre è in aria; `LIFT` invece non riappoggia (il salto si fa con `LIFT`) |
| `M-INPUT-HEADLESS` | senza device `MOUSE.PRESENT`, `JOY.PORTS`, `MOUSE.X/Y` e `JOY.MASK` valgono **0** e non aprono niente: lo stesso controllore gira in CI senza finestra e senza pad |
| `M-INPUT-GPM` | il controllore gira **dentro il task GPM** che disegna il frame: l'input si legge e non si aspetta, nessun handler su thread esterni (`C-GPM`, §0ter) |
| `M-INPUT-AABB` | l'AABB di un oggetto è l'**unione** dei suoi `BOX`: due pareti lontane nello stesso `OBJECT` fanno una scatola che contiene il giocatore e la collisione lo espelle. Una parete, un oggetto |

Verifica: `shared/minitests/3d/scene_walk.bas` (mask → vettore, mouse-look con clamp, salto con
gravità e atterraggio su `FLOORAT`, `MOVE` da in aria che riappoggia a terra con `HIT` bit 4,
accovacciato) identico su C99Native, IL, PCode e VM/C, e il
sample `shared/samples/3d/Walk.bas` (stesso controllore: `LIVE = 0` copione deterministico, `LIVE = 1`
pad e mouse veri), pari su quattro gambe.

### 3.3 Collisione, raggi, zone

| ID | Comportamento |
|---|---|
| `M-PLAYER` | Capsula verticale: default **raggio 14, altezza 56, occhio 46, step 24**; `PLAYER raggio, altezza, occhio, step` li cambia. `CAMERA x,y,z,yaw[,pitch]` posiziona l'**occhio** (P3: le golden restano `diff=0`), quindi i **piedi** stanno `EYE` sotto: `SCENE.X/Y/Z` leggono l'occhio e `SCENE.EYE` è l'altezza dell'occhio sui piedi. |
| `M-COLLIDE` | Stessa semantica di `W-MOVE`, sul piano (x, z) e con `y` come altezza: scivola, sale gradini ≤ step, bloccato da soffitto basso. `MOVE avanti, destra` (unità del mondo), `TURN dyaw[, dpitch]` (gradi), `LIFT dy`. `HIT` è una maschera: **1** parete, **2** fermo (la richiesta non ha spostato nulla), **4** quota cambiata. |
| `M-RAYS` | `SHOOT(range)` contro thing e oggetti (`SHOTKIND` 0/1 oggetto/2 thing, `SHOTOBJ`, `SHOTDIST`, `SHOTX/Y/Z`); `USE(reach)` l'oggetto davanti **qualunque siano i flag**; `SEES(n)` linea di vista del thing verso l'occhio. Passano solo i flag 8 (non 4) per vista/colpi. |
| `M-KEY` | `KEY o, t, …` dichiara una chiave TRS e `TIME t` fissa il tempo di scena; `RENDER` campiona (lineare, clamp fuori intervallo, pitch/roll applicati, zero allocazioni per frame); `RESET` azzera piste e tempo. |
| `M-LOD` | `LOD o, dist, mesh` oltre `dist` (stretto) disegna la geometria di `mesh` con trasformazione e tinta di `o`; un livello solo, identità di `o` in `PICK`, raggi, quote e AABB quelli dichiarati mentre il **culling del frustum** usa l'AABB della geometria disegnata, zero allocazioni; un oggetto senza geometria può ospitare solo la mesh; `RESET` azzera. |
| `M-INST` | `INSTANCE o, src` fa disegnare a `o` geometria e materiale (flag, luce base) di `src`, con trasformazione e tinta di `o`; un livello solo, `INSTANCE`/`LOD` last-wins, identità di `o` in `PICK`, culling sulla geometria disegnata e raggi/quote/AABB su quella dichiarata, zero allocazioni; `RESET` azzera. |
| `M-SKIN` | `BONES n`, `POSEBONE b, x,y,z,yaw[,pitch,roll]`, `WEIGHT o,v,bone,w`: posa dell'osso nello spazio dell'oggetto (default identità), peso 0..1 clampato, massimo due influenze normalizzate alla somma; AABB/quote/raggi/collisione sulla geometria dichiarata, culling sull'AABB dichiarato; 4 byte per vertice solo per chi usa `WEIGHT`, zero allocazioni per frame; `BONES` e `RESET` azzerano ossa e pesi. |
| `M-STATS` | `STATS(nome$)` = una misura per nome: `tris`/`objs`/`bytes` (geometria dichiarata e memoria riservata), `draw`/`culled`/`pixels` (ultimo `RENDER`), `renders`/`renders_max` (`RENDER` per frame), `allocs` (allocazioni dall'avvio). Chiave ignota `−1`; il tempo di un frame si misura fuori dal motore. |
| `M-SND` | `SOUND n, freq, dur, x,y,z, dist, vol` = sorgente audio posizionale nello slot `n` (1..16), listener = camera: gain lineare `(1 − d/dist) × vol/100` con clamp a 0 oltre `dist` (`dist` 0 = nessuna attenuazione) e pan `−1…+1` sull'asse destro della camera (+x a **sinistra** a yaw 0). Il pan si applica al **PCM sintetizzato** (la tabella `dlopen` del mixer non cambia), comando **non bloccante**; `SOUNDGAIN(n)`/`SOUNDPAN(n)` leggono i valori ricalcolati da `RENDER` (sentinelle `−1`/`−2` per slot vuoto); `RESET` svuota. |
| `M-FLOOR` | `FLOORAT(x,y,z)` = **superficie più alta a o sotto `y`**, sul punto (x, z); `CEILAT` l'analogo sopra. `−1000000` = nessuna superficie. È ciò che permette di stare su un mobile senza una fisica generale. |
| `M-ZONE` | `ZONE id,x1,y1,x2,y2,z1,z2[,tag]` (`y` = altezza): `ZONE(x,y,z)` = id della **prima** zona che contiene il punto (`y` entro `y1−2 … y2`, `x` in `x1…x2` e `z` in `z1…z2`, estremi inclusi), `−1` se nessuna; `ZONETAG(id)` = il tag (`""` se l'id non esiste). **L'ordine di creazione conta**: le zone dei piani superiori e dei mobili calpestabili vanno create **prima** di quelle sotto. Il renderer non usa le zone. |
| `M-PASSABLE` | Flag 4: nessuna collisione, nessun soffitto e nessun gradino (auto, oggetti decorativi). Sul pavimento ci si passa attraverso **visivamente**, ma `FLOORAT` continua a vederlo. |
| `M-MESH` | `LOAD path$ [, o]` accoda geometria da file all'oggetto corrente (o a `o`): formato deciso dal **contenuto** — OBJ testuale (facce `v`/`v/vt`/`v//vn`/`v/vt/vn`, indici negativi relativi, ventaglio dei poligoni, `vn` e materiali ignorati), documento `gmb-3d` `kind:\"mesh\"` (`vertices` a 5 numeri, `tris` a 3 indici) o GLB (BIN interno, catene `TRS`, accessor `POSITION`/`TEXCOORD_0`/`indices`, solo `mode` 4; nessun `uri` esterno). **Atomico**: un file rotto o assente non modifica la scena ed è un errore BASIC catturabile; nessuna capacità nuova (valgono `M-CAP`). |
| `M-CAP` | Capacità della scena **dinamica**: i buffer partono da 512 oggetti / 32768 vertici / 16384 triangoli e **raddoppiano** alla dichiarazione (`OBJECT`/`VERTEX`/`QUAD`/`BOX`); tetti 65536 / 4.194.304 / 2.097.152, oltre i quali il comando è rifiutato e la scena resta com'era. `RENDER` non alloca (scratch e AABB mondo sono riservati) e `RESET` conserva la capacità. Misurato: 200k triangoli a 52 fps mediani a 640×360. |

---

### 3.4 Terreno georeferenziato (`G-…`)

> Il prefisso è **`G-`** e non `T-`: `T-` è già il **tempo** (`T-FIXED`, `T-CLOCK`,
> `T-SECMOVE`, `T-NULL`). Il piano P10 citava `T-SEAM-EXACT`/`T-SEAM-SKIRT`: qui e nel piano
> sono **`G-SEAM-EXACT`**/**`G-SEAM-SKIRT`**. Il terreno non è un namespace nuovo: sono
> sotto-verbi di `SCENE` (`SCENE TERRAIN …`) e letture `SCENE.TERRAIN*`.

| ID | Comportamento |
|---|---|
| `G-SURFACE` | `SCENE TERRAIN RESET \| GRID \| NODE \| HEIGHTFIELD \| ORIGIN \| TILE \| SSE \| RESIDENT \| UPDATE \| MORPH \| MORPHFACTOR \| SKIRT \| SOURCE \| ENCODING \| CACHE \| OFFLINE \| PROFILE \| IMAGE \| REANCHOR \| SHADOW \| WATER \| DETAIL \| BAKETILE \| GEOID \| VECTOR` e le letture `SCENE.TERRAINZ`, `TERRAINMORPHZ`, `TERRAINZENU`, `TERRAINVALID`, `TERRAINTILES`, `TERRAINLOD`, `TERRAINTRIS`, `TERRAINTEX`, `TERRAINANCHORS`, `SCENE.LINES` (`SCENE.STATS("lines")`). Stato e calcoli nel runtime C: stessi parametri e stessi risultati sulle **quattro gambe**. |
| `G-SPACE` | Scena = **ENU in metri**: `x` est, `y` alto, `z` nord. Ogni vertice nasce da (lon, lat, quota) → ECEF → ENU con l'ellissoide **WGS84** di `gmbgeo`: la curvatura terrestre è nella geometria. ENU in `double` fino all'upload, poi `gm_real` (a 100 km l'ultimo bit vale ~0,01 m). |
| `G-ORIGIN` | Ancora del frame ENU: `TERRAIN ORIGIN lon, lat, h`. **Default: centro dell'extent del campo a quota 0**, impostato da `GRID`; senza ancora nessuna lettura ENU ha senso. Il ri-ancoraggio quando la camera si allontana è **fuori perimetro**. |
| `G-REANCHOR` | L'origine ENU ha una **finestra**: `SCENE TERRAIN REANCHOR km` (`0` = spenta, default). Quando la camera si allontana più di `km` dall'ancora, l'origine si sposta sul punto della vista e i tile si ricostruiscono **una volta**, con la stessa via di `TERRAIN ORIGIN` (una sola ricostruzione). La camera resta sopra lo stesso punto (coordinate rifatte ENU→ECEF→ENU, non traslate). `SCENE.TERRAINANCHORS()` conta gli spostamenti dall'ultimo campo: `TERRAIN RESET`/`GRID` azzerano il contatore, un `TERRAIN ORIGIN` esplicito non si conta. Il controllo gira in `gmb_scene_terrain_update`, che chiama **anche `SCENE RENDER`**: un riancoraggio può quindi arrivare da un `RENDER` che il programma non ha scritto come «sposta l'origine», e dopo quel `RENDER` le letture `SCENE.X`, `SCENE.Y` e `SCENE.Z` possono essere cambiate. **Limite dichiarato**: oggetti, righe e cose tengono le loro coordinate, quindi dopo un riancoraggio stanno su un altro punto del terreno — solo il terreno segue la nuova ancora. Non sposta l'origine se la scena ha una `SCENE LINE` (`gmb_3d_scene_truncate` rifiuta il taglio: la ricostruzione fallirebbe), e un `TERRAIN ORIGIN` esplicito più lontano di `km` dalla camera viene spostato al primo `UPDATE`/`RENDER`. |
| `G-GRID` | Campo `n×n` nodi su un extent in **gradi**, quote in metri WGS84 ellissoidiche (o ortometriche con `GEOID on`, `G-GEOID`): colonna `i` da ovest, riga `j` da sud, indice piatto `j·n+i`. È lo stesso campo che legge `GEO.TERRAINZ`. `GRID` ricostruisce il campo ma **conserva le opzioni della scena** — `SSE`, `RESIDENT`, `MORPH`, `MORPHFACTOR`, `SKIRT`, `SHADOW`, `GEOID` — l'immagine del terreno e la normal map: `SCENE.TERRAINTEX()` non cambia; **spegne l'acqua** (la quota dichiarata valeva per il rilievo vecchio). |
| `G-TILE` | Un tile è **33×33 nodi** (1089 vertici, 2048 triangoli) campionati sul campo o sul DEM; la sorgente immagine resta 256² e si **campiona** col bilineare, non si legge pixel per pixel. Il tile è **un oggetto mesh normale**: clip, z-buffer, luce, culling, `PICK`, `STATS` e `RENDER` sono quelli di P3–P5. |
| `G-SET` | Due insiemi che si sommano: i tile **pinnati** (`TILE lod, x, y` costruisce e resta) e quelli **scelti** (`SSE`/`RESIDENT`/`UPDATE` sulla camera). `TERRAINTILES()` conta i residenti, `TERRAINTRIS()` i loro triangoli (2048 per tile, più 256 per l'anello delle skirts quando è accesa). |
| `G-SSE` | Errore geometrico `e(lod) = mapResolution(lod) · tile_size/(n−1)` metri; `sse = e · screen_h / (2·tan(fov/2)·d)` pixel, con `d` dal **punto più vicino** del tile. Split se `sse > target` e `lod < maxlod`; merge solo sotto `target/2` (**isteresi 2×** contro il thrashing); fuori frustum o `d > FAR` non si chiede. Geodetico: `m/px = res_deg · R · rad(1) · cos(lat)` con `R = 6378137`; Mercatore è già metri/pixel. |
| `G-MORPH` | `Z(t) = Z_own + (1−t)·dz`, con `dz = Z_parent(lon,lat) − Z_own(lon,lat)` campionato alle **stesse** coordinate: `t=1` quota propria, `t=0` forma del genitore, `t=0,5` media. Fattore **per tile**, derivato dall'SSE nella banda di transizione e **quantizzato a 8 passi**: i vertici si riscrivono solo al cambio di passo, in place. `MORPHFACTOR t` lo forza, `−1` torna all'automatico; `MORPH off` disegna la quota propria. |
| `G-TEXTERRAIN` | L'immagine del terreno (`TERRAIN IMAGE`) è **sua**, non della scena: sta in uno slot del banco scelto fuori da quello corrente, quindi `SCENE TEXTURE` non la sostituisce; `SCENE.TERRAINTEX()` è lo slot in uso (`0` = nessuna). Il box dichiarato è l'extent che l'immagine copre: fuori dal box il terreno resta senza immagine (texture corrente, o sola tinta). `IMAGE ""`, `SCENE TERRAIN RESET` tolgono l'immagine e **liberano lo slot** (non c'è più il terreno); `SCENE RESET`, `SCENE CLEAR` e `SCENE TERRAIN GRID` la **conservano** — è materiale del campo, che in quei comandi resta — quindi `SCENE.TERRAINTEX()` non cambia. |
| `G-SEAM-EXACT` | Campo **globale** (heightfield in memoria, campionato per coordinata): posizioni **e quote** dei vertici di bordo coincidono per costruzione — stessa lon/lat → stesso ENU. |
| `G-SEAM-SKIRT` | Sorgente a **immagine**: le posizioni di bordo coincidono, le quote differiscono entro il rilievo di **un pixel sorgente**. Le **skirts** chiudono la fessura: anello a `z_min_bordo − skirt`, `2·(nx+ny) − 4` = **128 vertici** e **256 triangoli** in più per tile. Default **2 m**; `SKIRT 0` la spegne e la cucitura si vede: è una scelta dichiarata, non un difetto. |
| `G-STITCH` | I tile **pinnati** adiacenti (stesso `lod`, lato in comune) e dello **stesso passo di morph** convivono in un solo oggetto mesh e condividono i 33 nodi del lato: un vertice di bordo è uno solo (lo possiede il tile con `(x, y)` più piccolo), i triangoli non cambiano. `SCENE.VERTS()` scende di **33 vertici per lato condiviso** (4 tile in fila: 4×1217 − 3×33 = 4769 invece di 4868); `SCENE.TERRAINTRIS()` resta 2304 per tile (2048 senza skirt) e un frame con un tile pinnato resta identico a prima (golden `terrain_tile`/`terrain_skirt0`/`terrain_morph` diff=0). I vertici di skirt restano per tile; il vertice condiviso porta la normale del tile proprietario. **Limite dichiarato**: i tile della selezione automatica restano un oggetto per tile, perché il loro passo di morph cambia in place per tile (`G-MORPH`). |
| `G-SHADOW` | **Ombra del rilievo (P11.4)**: `SCENE TERRAIN SHADOW on\|off` (default **off**). Con il flag acceso, alla costruzione del tile ogni nodo della griglia 33×33 lancia raggi verso la luce sul campo (`geo_terrain_sample`, passo 31,25 m fino a 4000 m, epsilon 0,5 m): il risultato è **un byte per vertice** (255 = in luce, 0 = ombra) che viaggia con il vertice, si interpola nel clip prospettico e arriva al raster. Il termine direzionale si attenua con `f = amb + (1 − amb)·ndl·shade`, quindi l'ombra non tocca la luce ambiente e con `shade = 1` la formula è bit-identica a prima; `SHADOW off` non tocca i vertici (o li riporta a 255) e il frame torna **identico** a prima. Nessuna allocazione per frame: la banda cresce con i vertici come i buffer M-SKIN. Il costo è alla costruzione, una volta per cambiare di luce o di flag. |
| `G-GEOID` | **Ondulazione del geoide (P11.8)**: `SCENE TERRAIN GEOID on\|off` (default **off**, nessun file esterno né rete). Modello **EGM96 a griglia 15°** dichiarato: 13 righe (lat −90°…+90°) × 24 colonne (lon −180°…+165°), interpolazione bilineare con wrap sul meridiano, errore dichiarato **±15 m** (al centro del tile lod 14 (8704, 4608) `N = 40.404 m` contro `43.4167 m` di EGM96). Con il flag acceso le quote del campo e della sorgente sono **ortometriche**: `terrain_tile_own` somma `N(lon, lat)` a ogni nodo del tile (anche per i gruppi condivisi e le sorgenti; un tile assente resta un buco a 0); vertici, normali, ombra e `SCENE.TERRAINMORPHZ` leggono quote ellissoidali `H + N`. `SCENE.TERRAINZ`/`TERRAINZENU` e `BAKETILE` restano la quota ortometrica del campo. `SCENE TERRAIN GRID` conserva il flag; `SCENE RESET` e `SCENE TERRAIN RESET` lo spengono; cambiarlo invalida lo snapshot e ricostruisce i tile al prossimo `UPDATE`/`RENDER`. Un argomento diverso da 0/1 (`on`/`off`) è errore catturabile. |
| `G-VECTOR` | **Tile vettoriali (P11.9)**: `SCENE TERRAIN VECTOR "file.json"` legge un GeoJSON `FeatureCollection` (`features[].geometry`: `Point` = segmento nullo; `LineString` = N−1 segmenti; `Polygon` = anelli chiusi, un segmento per lato senza duplicare la chiusura già presente) e accoda i segmenti a un **nuovo oggetto** di scena (`#FFDC40`, luce piena) senza cambiare l'oggetto corrente. Ogni `[lon, lat]` è proiettata sul rilievo del campo: quota `SCENE.TERRAINZ` (con `GEOID on` si somma `N(lon, lat)` come ai vertici dei tile) e ENU; un punto fuori dal campo è un errore. I segmenti non aggiungono vertici né triangoli (`VERTS`/`TRIS` invariati); `SCENE.LINES()` conta i segmenti di scena (`SCENE LINE` + `VECTOR`), tetto 2.097.152. Lettura, validazione JSON (`gmb_json_validate`) e proiezione sono atomiche: un errore (file, JSON, `features`, tipo, coordinate, campo mancante) non cambia la scena. Come `SCENE LINE`, la presenza di segmenti fa rifiutare i tagli/ricostruzioni della coda del terreno (`gmb_3d_scene_truncate` con `nl > 0`). |
| `G-BAKE` | **Scrittura delle quote nella sorgente (P11.7)**: `SCENE TERRAIN BAKETILE lod, x, y [, path$]` campiona il campo sui 33×33 nodi del tile e lo scrive come PNG con l'encoding corrente (`0` grigio × scala, `1` terrarium, `2` terrain-rgb, con arrotondamento al passo del formato e clamp; riga 0 del PNG = nord). Senza `path$` usa il percorso della `SOURCE` `xyz`/`tms` (template o cartella, `flipY` per TMS); una sorgente HTTP o MBTiles richiede `path$`, mentre un `path$` esplicito funziona anche senza sorgente. La scrittura è **atomica** (`<file>.tmp.<pid>` + `rename`) e crea le cartelle mancanti; con la cache accesa aggiorna blob e sidecar `.k` (CRC nuovo) e cancella la negativa `.none`, così la lettura successiva è un **hit** con le quote nuove. La coda dei tile si ricostruisce al prossimo `UPDATE`/`RENDER`. Senza campo o con coordinate fuori piramide l'errore è catturabile e non tocca file né scena. Un PNG troncato o corrotto presente in una sorgente è un errore esplicito (`SCENE TERRAIN SOURCE: PNG non decodificabile o troncato`), non un tile vuoto. |
| `G-DETAIL` | **Normal map / dettaglio (P11.6)**: `SCENE TERRAIN DETAIL "file.png" [, metri]` carica una normal map in uno slot del banco scelto fuori da quello corrente (non sostituisce l'immagine del terreno e `SCENE TEXTURE` non la tocca) e la ripete con periodo `metri` (default **64**, `0 < metri ≤ 100000`). L'UV2 del nodo è `(est, nord) / metri` sul piano ENU: due tile adiacenti ripetono senza cuciture. Il raster campiona la texture in UV2 e ruota la normale nel piano tangente (T = est proiettato, B = T × N, N = normale del vertice) prima del nucleo luce; i byte decodificano `(c − 128)/127`, quindi `(128, 128, 255)` lascia la normale identica e `(255, 128, 255)` dà N·L = 0,7071 verso una luce da est. `DETAIL ""` toglie la mappa, libera lo slot e riporta il frame identico a prima. `GRID`, `SCENE RESET` e `SCENE CLEAR` la conservano; `SCENE TERRAIN RESET` e `DETAIL ""` la tolgono. |
| `G-WATER` | **Acqua (P11.5)**: `SCENE TERRAIN WATER z [, colore]` accende un piano d'acqua alla quota `z` (metri, dentro il rilievo del campo: `zmin < z < zmax`), `WATER 0` lo spegne. Il piano è un oggetto mesh normale **in coda dopo i tile** (33×33 nodi sull'extent del campo, 1089 vertici e 2048 triangoli), nessun rasterizzatore nuovo. Il colore dipende dalla **profondità** (`z − quota del terreno`): una texture 128×1 colonne va dalla riva chiara al fondo scuro, scelta in aritmetica intera; il colore base di default è `0x2E6FA8`, `colore` è `0xRRGGBB` (0…16777215). L'**onda** è deterministica nel tempo di scena (`SCENE TIME`): due sinusoidi in metri sul piano ENU, ampiezza 6 m, lunghezza d'onda ~125–180 m; `RENDER` riscrive in place quota e normali dei vertici, nessuna allocazione per frame. Stesso `TIME` ⇒ stesso hash; `TIME` diverso ⇒ frame diverso. Il piano non cambia i conteggi del terreno (`TERRAINTRIS` conta solo i tile) e `WORLD TICK` non lo tocca. `SCENE TERRAIN GRID` lo spegne; `SCENE RESET` e `SCENE TERRAIN RESET` lo spengono e liberano lo slot della texture. |
| `G-SOURCE` | Una sola interfaccia interna (`open/read/close/caps`) con tre backend: **`mbtiles`** (SQLite read-only, chiave TMS `tile_row = 2^z − 1 − y`, `metadata('format'\|'bounds'\|'minzoom'\|'maxzoom'\|'encoding')`), **`tms`**, **`xyz`** (template su disco o HTTP, `flipY`). Una sola cache davanti a tutti: un blob, un percorso, una decodifica. |
| `G-ENCODING` | `0` grigio 8/16 bit × `scale` (default 1 m), `1` **terrarium** (`R·256 + G + B/256 − 32768`), `2` **terrain-rgb** (`(R·65536 + G·256 + B)·0,1 − 10000`). Default: dedotto da `metadata('encoding')`/`format` della sorgente, altrimenti **2**. Quote **ellissoidiche** di default; con `SCENE TERRAIN GEOID on` sono interpretate come ortometriche e la geometria somma l'ondulazione del geoide (`G-GEOID`). |
| `G-CACHE` | Layout gerarchico, scrittura **atomica** (`tmp` + `rename` nella stessa directory), sidecar con lunghezza e **CRC32**, budget **LRU** 0…4096 MB (default **256**), cache **negativa** per i tile assenti, modo `OFFLINE` che non apre la sorgente. Blob troncato o sidecar incoerente → **ricostruito**, mai usato. |
| `G-MISS` | Un **tile assente non è un errore**: la griglia resta a 0 (il terreno buca e il difetto si vede), nessuna seconda richiesta nella stessa passata, il miss si conta in `STATS("terrain_miss")`. |
| `G-DEFAULTS` | `SSE` **8** px (0,1…1024), `RESIDENT` **64** (massimo **256**), `MORPH` **on**, fattore **automatico**, `SKIRT` **2** m (0…1000), `PROFILE` **geodetico** con `maxlod` **18**, `CACHE` **256** MB, `ENCODING` **2**, finestra di riancoratura **0** (spenta), ombra del rilievo **off**, geoide **off**, acqua **spenta** (`WATER 0`), dettaglio **nessuno** (periodo default **64** m). |
| `G-RESET` | `SCENE RESET` conserva **campo, ancora, tile e sorgente** (sono geografia e dati) e rimette morph, fattore, skirt, ombra del rilievo (`SHADOW off`), geoide (`GEOID off`) e acqua (`WATER 0`, con lo slot della texture liberato) ai default; `SCENE TERRAIN RESET` libera anche campo, ancora, tile e sorgente. `SSE`/`RESIDENT` sono impostazioni della scena: `SCENE RESET` li conserva, `SCENE TERRAIN RESET` li azzera; `GRID` li riporta ai default e spegne l'acqua. L'**immagine del terreno** segue il campo: `SCENE RESET` e `SCENE CLEAR` la conservano, `SCENE TERRAIN RESET` e `IMAGE \"\"` la tolgono (`G-TEXTERRAIN`). Anche la **normal map** segue la stessa regola: `GRID`, `SCENE RESET` e `SCENE CLEAR` la conservano, `SCENE TERRAIN RESET` e `DETAIL \"\"` la tolgono (`G-DETAIL`). |
| `G-LIMITS` | `lod` 0…22, `x, y` in 0…2^lod−1; tile residenti ≤ 256 (524.288 triangoli, sotto il tetto dei 2,09 M di `M-CAP`); morph a 8 passi; skirt ≤ 1000 m. |
| `G-GPM` | Apertura, lettura, decodifica e scrittura di cache **parcano** il task; il render resta **sincrono**; un solo task proprietario dello stato 3D (`C-GPM`, nota `R3`). |
| `G-ERRORS` | Ogni errore è BASIC catturabile, la scena resta quella di prima e il messaggio **nomina l'elemento**: `SCENE TERRAIN SKIRT: metri tra 0 e 1000`, `SCENE TERRAIN SOURCE: kind mbtiles\|tms\|xyz`, `SCENE TERRAIN ENCODING: 0 grigio, 1 terrarium, 2 terrain-rgb`, `SCENE TERRAIN CACHE: megabyte tra 0 e 4096`, `SCENE TERRAIN TILE: lod 0..22 e x, y in 0..2^lod-1`, `SCENE TERRAIN IMAGE: box non valido (max > min, lon in -180..180, lat in -90..90)`, `SCENE TERRAIN REANCHOR: chilometri tra 0 e 20000`, `SCENE TERRAIN WATER: quota fuori dal rilievo (min..max)`, `SCENE TERRAIN WATER: colore tra 0 e 16777215`, `SCENE TERRAIN DETAIL: metri tra 0 e 100000`, `SCENE TERRAIN BAKETILE: serve un campo (SCENE TERRAIN GRID prima)`, `SCENE TERRAIN BAKETILE: serve SOURCE xyz|tms o un path`, `SCENE TERRAIN BAKETILE: lod 0..22 e x, y in 0..2^lod-1`, `SCENE TERRAIN SOURCE: PNG non decodificabile o troncato`, `SCENE TERRAIN GEOID: on|off`, `SCENE TERRAIN VECTOR: serve un campo (SCENE TERRAIN GRID prima)`, `SCENE TERRAIN VECTOR: file non leggibile`, `SCENE TERRAIN VECTOR: JSON non valido`, `SCENE TERRAIN VECTOR: features: atteso un array`, `SCENE TERRAIN VECTOR: geometry.type non supportato "..." (Point, LineString, Polygon)`, `SCENE TERRAIN VECTOR: punto fuori dal campo (lon, lat)`. |

---

## 4. Comportamenti condivisi e divergenze dichiarate

| ID | Tema | Riferimento | Noi |
|---|---|---|---|
| `C-DIVERGE-TIME` | Tempo | `TICK` a secondi, occhio che insegue il pavimento al 40 % **per frame disegnato** | **Passo fisso**, interpolazione sull'occhio legata al tempo simulato (`T-FIXED`) |
| `C-DIVERGE-AXES` | Assi del mondo | z-up: altezza in `z`, piano (x, y) | **`SCENE` (mesh) è y-up**: altezza in `y`, piano (x, z), fronte a `yaw` 0 = `+z`, destra = `+x`; `ZONE` ha `y1/y2` in altezza e `x1/x2`, `z1/z2` sul piano (coerente con P3/P4, campioni e golden). **`WORLD` (settori) tiene invece la convenzione del riferimento**: piano (x, y), quota in `z`, come `WORLD.FLOORZ`/`CEILZ` e il documento `demo.gmbscene`; la camera arriva al renderer senza scambi di asse (`src/gmb_3d_sector.c:29`) |
| `C-DIVERGE-JSON` | Formato mondo | due dialetti: `world-model` (settori) e `e99-mesh-world` (mesh) | **un solo schema** `gmb-3d` v1: un documento per file, `kind: "sectors" \| "mesh"` **obbligatorio**, estensione convenzionale `.gmbscene` (`F-SCHEMA`, deciso in **§12.1**) |
| `C-DIVERGE-SEES` | Sentinella di `SEES` | `−1` = **vede** (invertita rispetto a tutto il resto) | `1` = vede, `0` = non vede, `−1` = **thing inesistente**: `−1` significa "assente" in tutta la superficie (specifica §12.3; la conversione degli script presi dal riferimento va in guida, P9) |
| `C-DIVERGE-HW` | Hardware | GL 2 caricato a runtime, con parità misurata (media < 1,2/255) | **consegnato in PH (2026-12-15)**: GL 3.2 core offscreen caricato a runtime su macOS (CGL + `dlsym`), parità misurata su 10 scene (media max 0,90/255, pixel diversi max 1%); altrove `HWAVAIL=0` e gate SKIP dichiarato (`M-HW-*`) |
| `C-DIVERGE-P4SURF` | Superficie `SCENE` di P4 | `SKY tex [, repeat [, shift]]`, `THING n,x,y,z,tex,w,h`, `OBJECT o,flags,light`, `VIEW x,y,w,h,scale` | `SKY repeat, shift` (texture corrente, argomenti obbligatori), `THING n,x,y,z,w,h` (texture corrente), `OBJECT r,g,b,flags,luce`, `VIEW w,h,fov`; `LAMP` è un verbo a 6/10 argomenti |
| `C-SAME-COLORMAP` | Luce | **32 livelli** di luce in fixed point; traslucenza = media per canale | **stessa meccanica, non identico** (target ARGB, §11): il *banding* a 32 livelli resta, le tabelle `256×256` no |
| `C-SAME-CONSOLE` | Test headless | l'host console esegue il mondo **ma non disegna** | identico: `RENDER` in **null mode** per i MiniTest (`T-NULL`) |
| `T-NULL` | Modalità nulla | `RENDER` ritorna subito, lo stato avanza lo stesso | identico, ed è la base dell'oracolo headless |

---

## 5. Cosa **non** portiamo dal riferimento (e perché)

1. **Aritmetica intera/fixed** del raster: il riferimento è integer-heavy per velocità su CPU del 1999. Noi usiamo `gm_real` (double) con oracoli espliciti; dove serve velocità si misura (§0septies), non si cambia tipo in silenzio.
2. **Tabelle precalcolate e costanti di stile** (rampe di palette, tabelle di traslucenza pronte): le nostre si **costruiscono a runtime dalla palette**, come già fanno `gm_gfx_colormap` e la tabella lazy.
3. **Struttura interna dei moduli** (nomi di struct, ordine dei campi, split dei file): la nostra architettura è quella di §3 del piano, non la loro.
4. **Il loro JSON**: prendiamo i *concetti* (environment/start/zones/things/objects), non il testo dello schema.
5. **Difetti noti**: occhio dipendente dal frame rate, shear oltre ~30°, niente buchi fra piani sovrapposti, 4 traslucidi per colonna. Sono **limiti dichiarati**, non requisiti: alcuni li superiamo (buchi, tilt), altri li teniamo come limite esplicito perché costano più di quanto valgono.

---

## 6. Oracoli: come si verifica ogni gruppo

| Gruppo | Verifica | File previsti |
|---|---|---|
| `C-AXES`, `C-PITCH`, `C-WIND`, `C-SENTINEL` | MiniTest headless, valori stampati con `' EXPECT:` | `shared/minitests/3d/scene_math.bas` |
| `C-GPM` | Selfcheck C (hook/job fuori dal task, park del `LOAD`) + MiniTest `RENDER` dentro un handler | `gpm_compat.bas`, `tools/c/gmb_3d_gpm_selfcheck.c` |
| `W-MODEL`, `W-DEFAULTS`, `W-LIMITS` | MiniTest: query su settore appena creato (valori di default), errori sui limiti | `world_model.bas` |
| `W-COLUMN`, `W-DEPTH`, `W-SHEAR`, `W-ANCHOR`, `W-ALIGN` | **Golden image**, 4 direzioni + pitch ±30°, confronto `IMGDIFF` | `world_golden1..8` |
| `W-DBUFFER`, `W-THINGVIS`, `W-TRANS` | Golden + MiniTest su `VISITED`/`DRAWN` | `world_depth.bas`, golden |
| `W-MOVE`, `W-SHOOT`, `W-USE`, `W-SEES`, `W-FLAGS` | MiniTest headless: 10–20 casi con `HIT`, `SHOTKIND`, `SEES` | `world_move.bas`, `world_rays.bas` |
| `W-INV-*` | 6 mappe rotte apposta: **il `LOAD` fallisce** e `ON ERROR` controlla l'elemento nominato (`F-ERRORS`); mappe buone: anche il tool `tools/sh/check_3d_world.sh` in CI (§12.2) | `world_invariants.bas` + fixture JSON |
| `W-PORTALHOLE` | MiniTest headless: `HOLES` prima/dopo, validazione (settori, piani, angoli, sovrapposizione), reload; oracolo `w_hole_checks` su due settori sovrapposti (pixel cambiati, profondità aumentata, fuori buco invariati); le golden esistenti restano identiche (nessun buco) | `world_portalhole.bas`; `check_3d_oracle.sh` |
| `M-CULL`, `M-ORDER`, `M-LIGHT`, `M-FOG`, `M-FOG-COLOR`, `M-SKY`, `M-THINGS`, `M-PALALPHA` | Golden image (6 scene P4: `lamp_point`, `lamp_spot`, `fog`, `sky`, `thing`, `order`, più le 5 mesh) + MiniTest numerici su colore atteso | `scene_golden1..11`; `shared/minitests/3d/scene_lamp_point_spot.bas`, `scene_fog.bas`, `scene_fog_color.bas`, `scene_far.bas`, `scene_sky.bas`, `scene_colormap.bas`, `scene_thing.bas` |
| `M-PICK`, `M-PICK-ID`, `M-PICK-BG`, `M-PICK-DEPTH`, `M-PICK-SENT` | MiniTest headless: nessun target `−1`, pick spento `−2`, id `1..256`, fondo `0`, occlusione, fuori target `−1`; le golden esistenti restano identiche (additività) | `scene_pick.bas`; `check_3d_oracle.sh` (pick spento `diff=0`) |
| `M-SHADOWS` | MiniTest headless: faccia illuminata `212` / in ombra `40`, normali `213` / `46`, PCF 2×2 con pixel intermedio e hash diverso dalla dura, modo `0` riporta l'hash di partenza, sopravvivenza a `RESET`, errore catturabile sul modo `3`; le golden esistenti restano identiche (additività) | `scene_shadows.bas`; `check_3d_oracle.sh` (ombre spente `diff=0`) |
| `M-FX` | MiniTest headless: vignette scurisce l'angolo e lascia il centro, FXAA-lite cambia i pixel del bordo e lascia le aree piatte, modi 0..3 con hash distinti, modo `0` riporta l'hash di partenza, sopravvivenza a `RESET`, errore catturabile sul modo `4`; le golden esistenti restano identiche (additività) | `scene_fx.bas`; `check_3d_oracle.sh` (FX spento `diff=0`) |
| `M-TILT` | MiniTest headless: roll `+90` e `−90` ruotano in modo rigido tre marcatori colorati (destra/alto/sinistra), camera a 5 argomenti riporta l'hash di partenza, `TURN` conserva il roll, roll non finito catturabile con camera invariata; le golden esistenti restano identiche (roll 0) | `scene_camera_roll.bas`; `check_3d_oracle.sh` (roll 0 `diff=0`) |
| `M-BUILD`, `M-FLAGS` | MiniTest: conteggi, maschera `faces` | `scene_model.bas` |
| `M-ZONE`, `M-FLOOR`, `M-PASSABLE` | MiniTest: sentinelle (`−1`, `""`, `−1000000`), zona "prima creata vince", tolleranza `−2` sotto la base, tag di un id inesistente, `FLOORAT` su piani sovrapposti, passabile visto da `FLOORAT`, `CEILAT` | `scene_zones.bas` |
| `M-PLAYER`, `M-COLLIDE` | MiniTest: `MOVE` libero, stop a un raggio dal muro, fermo addosso (`HIT` 3), scivolamento obliquo, gradino ≤ step (`HIT` 4), `TURN`/`LIFT`, `PLAYER`, letture camera | `scene_move.bas` |
| `T-*` | MiniTest di replay: stesso input + stesso seed → stessa sequenza di posizioni e di frame | `time_replay.bas` |
| `G-*` | MiniTest numerici (bilineare, confini, selezione, morph, lettori, cache, profilo) + **golden per RID** per le due invarianti di cucitura: `terrain_tile`/`terrain_skirt0` (coppia che differisce solo per `SKIRT`) e `terrain_morph` | `shared/minitests/3d/scene_terrain.bas`, `scene_terrain_select.bas`, `scene_terrain_morph.bas`, `scene_terrain_source.bas`, `scene_terrain_profile.bas`, `scene_terrain_http.bas`, `scene_terrain_drape.bas` (UV georeferenziate, P11.1), `scene_terrain_shadow.bas` (P11.4), `scene_terrain_water.bas` (P11.5), `scene_terrain_detail.bas` (P11.6), `scene_terrain_baketile.bas` (P11.7), `scene_terrain_geoid.bas` (P11.8), `scene_terrain_vector.bas` (P11.9); golden in `shared/minitests/3d/golden/`; gate `tools/sh/check_3d_oracle.sh`; tempi `tools/sh/bench_3d.sh --terrain N` |
| `F-*` | Round-trip `LOAD → SAVE → LOAD` identico + rifiuto di versioni future | `format_roundtrip.bas` |
| Parità software/hardware | 10 scene (`tools/basic/check_3d_renderers.bas`): media ≤ 2/255, pixel diversi ≤ 2 %; `HWAVAIL=0` = SKIP dichiarato; **golden per RID** sul software | `tools/sh/check_3d_renderers.sh` |

**Regola delle golden**: una golden vale **per RID** (arm64/x64, `cc`/`zcc` possono divergere nei float). Se una scena non è riproducibile fuori dal RID che l'ha generata, si dichiara e si tiene solo come riferimento visivo — non come gate.

---

## 7. Formati (`F-…`)

| ID | Comportamento |
|---|---|
| `F-SCHEMA` | Un solo schema: `{ "format": "gmb-3d", "version": 1, "kind": "sectors"|"mesh", "environment": {...}, "start": {...}, "textures": [...], "objects"|"sectors": [...] }`, **un documento per file**, estensione convenzionale `.gmbscene` (il loader non la impone). `kind` **obbligatorio** e unico: `WORLD` rifiuta `kind:"mesh"` e `SCENE` rifiuta `kind:"sectors"`; un documento non può contenere entrambi i payload (v2). Versionamento esplicito e distinto dalla versione del build. Motivi del formato unico: §12.1. |
| `F-ERRORS` | Gli errori **nominano l'elemento** (`objects[3].boxes[1]: servono 7 numeri`). Un mondo che non si carica dice *dove*. |
| `F-MIGRATE` | `version` minore → migrazione dichiarata (tabella di conversioni); `version` maggiore → **rifiuto esplicito**, non interpretazione best-effort. |
| `F-ROUNDTRIP` | `LOAD → SAVE → LOAD` produce lo stesso documento canonico (chiavi ordinate, numeri normalizzati) — è il test che tiene onesto il formato. |
| `F-TEXTURES` | Le texture sono riferite per **nome/indice** con dimensioni dichiarate; il formato non incorpora immagini di terzi (niente asset GPL: solo asset nostri o generati). |

---

## 8. Cosa deve crescere in `gmbsuite` (contratto per dominio)

> Solo nomi e semantica: nessuna implementazione. Colonne: dominio → funzioni nuove (una per riga) → oracolo.

### 8.1 `gmbgfx-3d` (già esteso in P0 con `gm_mesh_attrs` e `gm_tex`)

| Dominio / file | Funzioni da aggiungere | Oracolo |
|---|---|---|
| `gm_gfx_raster` (estensione) | target **ARGB `0x00RRGGBB`** + depth; blending traslucido con alpha della texture; mip-lite; blit/clip per layer | `M-PALALPHA`, `W-TRANS`, `C-INDEX0` |
| `gm_gfx_sector` **(esiste, P2)** | settore/parete/portale: risoluzione punto→settore (con quota), portali per raggio (≤64), piani per pixel, shear del pitch, cielo per angolo, fog | `W-MODEL`, `W-INV-*`, `W-SECTORZ` |
| `gm_gfx_light` (nuovo) | livelli di luce in fixed point (rampa `COLORMAP`), lampada point (falloff lineare), lampada cono, fog lineare | `W-LIGHT`, `M-LIGHT`, `M-FOG` |
| `gm_gfx_scene` (nuovo) | ordinamento (opachi/things/traslucidi), culling per oggetto/frustum, zone | `M-ORDER`, `M-CULL`, `M-ZONE` |
| `gm_gfx_anim` (nuovo) | keyframe TRS, skinning (oltre il riferimento), interpolazione a tempo simulato | `T-FIXED` |

### 8.2 Monorepo — runtime (`native/gmb_runtime_c`)

| File | Contenuto | Oracolo |
|---|---|---|
| `gmb_3d_world.c` | settori, pareti, flag, thing, query `WORLD.*` | `W-*` |
| `gmb_3d_scene.c` | **esiste dal 2026-11-26 (P5)**: matrici del renderer (`gmb_3d_m4_*`) e culling per oggetto (`gmb_3d_frustum_planes`, `gmb_3d_object_outside`); nessuno stato, così la facciata dei comandi resta sotto le 1200 righe (§0quater) | `M-CULL` |
| `gmb_3d_cmd.c` | **esiste dal 2026-11-24 (P3), esteso in P4 e PH**: facciata `gmb_scene_*` (accumulo geometria, camera, materiale, 8 lampade, fog/FAR, sky, colormap, thing, `OBJECT` con flag e luce), render ordinato cielo→opachi→thing→traslucidi, scelta renderer (`SOFTWARE`/`HARDWARE`, `HWAVAIL`, `RENDERER`) e aggancio hardware dopo il cielo/prima dell'overlay; nessuna formula duplicata (la luce è `gmb_3d_light_eval` in `gmb_3d_frame.c`) | `M-*`, `M-HW-*`, `C-SAME-COLORMAP` |
| `gmb_3d_hw.c` | **esiste dal 2026-12-15 (PH)**: renderer hardware OpenGL 3.2 core offscreen (CGL + `dlopen`/`dlsym` da `OpenGL.framework`, nessun link nuovo), FBO RGBA8+depth24, batch triangoli/linee, luci per vertice, texture/masked/traslucente/tinta, readback ARGB; sonda `HWAVAIL`, scelta `auto`/software/hardware, stub `available=0` altrove | `M-HW-*` |
| `gmb_3d_frame.c` | vedere/clip, target (pagina o canvas), null mode, present; **esiste dal 2026-11-19 (P1)**: `gmb_3d_target_*`, cattura headless, guardie di render, `alloc_count` — nessun header SDL, nessuna dipendenza `gm_*` | `C-CAPTURE`, `C-LAYER`, `T-NULL`, `R3`, `R5` |
| `gmb_3d_scene.c` | oggetti, thing, lampade, zone, query `SCENE.*` | `M-*` |
| `gmb_3d_pick.c` | **esiste dal 2026-11-26 (P5)**: flag `SCENE PICK`, aggancio del buffer di id a VIEW/RENDER, lettura `SCENE.PICK(x, y)` con le sentinelle `−1` (assente/fuori) e `−2` (buffer spento); nessuna formula duplicata (l'id lo scrive il raster in `gmb_3d_frame.c`) | `M-PICK*` |
| `gmb_3d_shadow.c` | **esiste dal 2026-12-16 (M-SHADOWS)**: stato `SCENE SHADOWS 0..2`, mappa d'ombra ortografica 64×64 della direzionale (AABB mondo della geometria disegnata, una volta per RENDER, nessuna allocazione), campionamento duro o PCF 2×2 con bias `0.02`; nessuna formula duplicata (l'attenuazione è nel nucleo luce di `gmb_3d_light.c`) | `M-SHADOWS` |
| `gmb_3d_fx.c` | **esiste dal 2026-12-16 (M-FX)**: stato `SCENE FX 0..3`, vignette intera e FXAA-lite a 5 punti sul frame finito; chiamata da `gmb_scene_render` dopo tonemap e prima di DEBUG/hash; unica fonte per le 4 gambe | `M-FX` |
| `gmb_3d_particle.c` | **esiste dal 2026-12-16 (M-PARTICLE)**: 64 particelle billboard (slot, posizione, lato, colore), disegno via `gmb_3d_mesh_draw_env` dopo gli oggetti opachi e prima di thing/traslucidi; stato azzerato da `RESET`/`CLEAR`; nessuna allocazione per frame | `M-PARTICLE` |
| `gmb_3d_move.c` | corpo, movimento con scivolamento/gradini/portali, `HIT` | `W-MOVE`, `M-COLLIDE` |
| `gmb_3d_ray.c` | `SHOOT`/`USE`/`SEES` sui due modelli, con flag 2/4/8 | `W-SHOOT`, `M-RAYS` |
| `gmb_3d_audio.c` | **esiste dal 2026-11-28 (P6)**: 16 sorgenti posizionali (slot, posizione, distanza, volume), gain/pan dal listener = camera, ricalcolo una volta per `RENDER`; la sintesi con pan è `gmb_audio_sound_panned` in `gmb_audio.c` (nessun simbolo nuovo nella tabella `dlopen`); nessuna allocazione per frame | `M-SND*` |
| `gmb_3d_time.c` | passo fisso, `TICK`, mover, animazioni, scroll, lightfx | `T-*` |
| `gmb_3d_io.c` | **esiste dal 2026-11-19 (P2)**: schema `gmb-3d` v1 `kind:"sectors"`, errori per elemento (`W-INV-FLOOR`/`W-INV-HEIGHT`/`W-INV-CCW`), load atomico; **usabile anche fuori dal GPM** (park se `gmb_cur()!=NULL`, sincrono altrimenti), così l'oracolo non avvia lo scheduler (`R11`) | `F-*`, `C-GPM` |
| `gmb_3d_sector.c` | **esiste dal 2026-11-19 (P2)**: binding `gmb_3d_world_render` su `gm_sector_render`, null mode rispettato, nessuna allocazione per frame | `W-*`, `T-NULL` |
| `gmb_3d_move.c` | **esiste dal 2026-11-19 (P2)**: corpo `W-PLAYER` (raggio 14, altezza 56, occhio 46, step 24), `MOVE` relativo alla vista con scivolamento (spinta a un raggio dal segmento), gradini ≤ `step`, portali alti `height` e larghi `2×raggio`, `HIT` a bit (1 parete, 2 fermo, 4 settore); sotto-passi ≤ raggio/2, nessuna allocazione, `gmb_3d_player_place/view` con `W-EYE-CLAMP` | `W-MOVE`, `W-PLAYER`, `W-EYE-CLAMP` |
| `gmb_3d_check.c` | validatore `W-INV-*` con messaggi che nominano l'elemento, chiamato **dal `gmb_3d_io` durante il load** (violazioni fatali) e dal tool `tools/c/world_check.c`; **nessun comando BASIC** (§12.2) | `W-INV-*` |

**Regola di confine**: la matematica e le primitive restano in `gm_gfx_*` (suite, testabile da sola); lo **stato** e la semantica dei comandi stanno nel runtime, perché le due istanze della dylib non condividono memoria (vedi piano §3.1.3 e spike P0). Nessuna funzione nuova nasce in `gmb_runtime_c` se è pura matematica, e nessuna logica di gioco nasce nella suite.

---

## 9. Rinunce dichiarate (non "dimenticanze")

1. **Nessun** room-over-room con buco visibile: le stanze sovrapposte si uniscono con scale/rampe (come il riferimento); i buchi fra piani restano un'estensione possibile, non un requisito P0–P5.
2. **Nessun** tilt vero prima di P5: shear fino a ~30°, come il riferimento, poi valutazione.
3. **Nessuna** luce colorata nel path a palette: le lampade schiariscono; il colore arriva solo nel path hardware (`PH`), dichiarato.
4. **Nessun** multi-angolo per gli sprite: i thing guardano sempre l'osservatore.
5. **Nessun** asset di terzi: texture nostre o generate; il formato non incorpora immagini GPL.

---

## 10. Domande aperte

> Le quattro questioni di formato/semantica sono chiuse il **2026-11-19**: sotto la risposta in una riga, i motivi in **§12**. Le domande di thread/present sono nella [nota tecnica](Nota-Tecnica-Thread-Present-3D.md) §13, anch'esse chiuse.

1. **Palette o ARGB** — **CHIUSA: ARGB**, target `0x00RRGGBB`, luce a 32 livelli in fixed point, alpha dalle texture. Motivo, conseguenze sul ciclo caldo e cosa si perde: **§11**.
2. **Un solo schema JSON o due file** — **CHIUSA: un solo schema `gmb-3d`, un documento per file, `kind` obbligatorio** (`.gmbscene`). Motivi, costo e cosa la ribalterebbe: **§12.1**.
3. **`WORLD CHECK`: comando o tool** — **CHIUSA: né un comando né un tool come unica via**; le invarianti sono **fatali nel load** e il tool C `tools/c/world_check.c` serve alla CI e alle mappe costruite a statement. Motivi in **§12.2**.
4. **`SEES` con sentinella invertita** — **CHIUSA: si corregge** (`1` vede, `0` non vede, `−1` thing inesistente), divergenza dichiarata (`C-DIVERGE-SEES`). Motivi in **§12.3**.

---

## 11. Decisione: target ARGB (2026-11-19)

> Gli ID di §4 che parlano di "indice di palette" (`C-INDEX0`, `M-PALALPHA`, `C-NOPIC`) descrivono il **riferimento**: accanto è indicato l'equivalente ARGB, che è il contratto nostro.

### 11.1 Cosa serve davvero (verificato nel codice, non dedotto)

- **Le pagine del 2D non sono indicizzate.** `resolve_color()` (`gmb_graphics.c`) risolve l'indice in `0xRRGGBB` **al momento della scrittura**: la pagina contiene word RGB, `gmb_gfx_visible_pixels()` le restituisce così come sono e il present le carica come `ARGB8888`. `PALETTE i,r,g,b` cambia solo i disegni successivi: **non ricolora** i pixel già scritti.
- **La palette nel runtime è un modo di nominare i colori**, non un modello di memoria: `gmb_gfx_point()` fa il percorso inverso (cerca l'indice il cui RGB coincide, altrimenti restituisce l'RGB), e il flag `0x40000000` serve solo a distinguere un argomento "indice" da un argomento "RGB" nelle API.
- **`palette_rgb(idx)` è pubblico** (`gmb_graphics_internal.h`): un modulo 3D può chiedere il colore di un indice senza toccare le pagine.
- **Non esiste alcuna macchina di fade di palette** da preservare: un target indicizzato non renderebbe possibile nulla che oggi manchi, e aggiungerebbe un secondo modello di colore da tenere coerente col primo.

### 11.2 Cosa serve davvero agli effetti a rampa

| Effetto del riferimento | Cosa produce il "look" | In ARGB |
|---|---|---|
| color map a 32 righe | **quantizzazione della luce su 32 gradini** — il banding *è* il look | livello 0…32 in fixed point: **stesso banding** |
| traslucenza `256×256` | media di due colori **snappata alla voce di palette più vicina** | media per canale: differenza solo per colori assenti in palette |
| alpha di palette | trasparenza per texel | canale alpha della texture: uguale, per texel invece che per indice |
| indice 0 trasparente | maschera | alpha 0 |
| "colore pieno dell'indice n" | colore di palette per picture mancante | `palette_rgb(n)`: **identico**, è la stessa palette del 2D |

Il look a rampa **non richiede indici: richiede quantizzazione**. Le tabelle sono un dettaglio dell'hardware dell'epoca, non la sorgente dell'effetto.

### 11.3 Decisione

Target **ARGB**: word `0x00RRGGBB` (alpha 0, **come le pagine**: il present non è in blend mode), depth nel target (float o 16 bit, si misura in P3), alpha solo nelle texture. **Nessun percorso indicizzato**, nemmeno come opzione: sarebbe un secondo modello di colore da mantenere e da rendere coerente con il primo.

### 11.4 Conseguenze sul ciclo caldo

1. Ordine per pixel: test depth → campiona texel (RGBA8) → `alpha == 0` ⇒ salta → moltiplica l'RGB per il livello di luce → scrivi la word. **Niente lookup di palette, niente tabelle da costruire al primo uso.**
2. Aritmetica **intera fixed point** (`(c * L) >> 5`): goldens **byte-identiche** fra `cc` e `zcc`, cosa che con LUT in float non sarebbe garantita.
3. **Ponte col 2D**: il frame si copia nella pagina mascherando `& 0xFFFFFF`; present, `capture`, `SAVE SCREEN` e `POINT` funzionano senza conversioni né seconde palette.
4. Memoria: 4 B/px di colore contro 1 B/px dell'indicizzato. A 640×300 sono 768 KB contro 192 KB, con depth 768 KB: irrilevante; a 1280×720 restano 3,7 MB.
5. Traslucenza: `(a + b) >> 1` per il 50/50; interpolazione con l'alpha del texel per `M-PALALPHA`.

### 11.5 Cosa si perde (dichiarato)

- Il **banding esatto** della rampa 15×16 del riferimento: resta il banding a 32 livelli, non gli stessi scalini.
- La **media snappata** alla palette: colori che nel riferimento collassavano sulla stessa voce ora restano distinti (più fedele, meno "retrò"). Se servisse il look retrò, un'opzione `posterize` che riconduce i colori alla palette richiede una ricerca del più vicino, che oggi non esiste: **fuori da P3**.
- Le tabelle precalcolate non esistono: niente costo di costruzione (~50 ms nel riferimento) al primo frame, ma 3 moltiplicazioni per pixel.

`C-SAME-COLORMAP` passa da "identico" a "stessa meccanica, quantizzazione dichiarata": è l'unica riga della specifica che cambia significato, ed è il motivo per cui la decisione andava presa **prima** del ciclo caldo.

### 11.6 Costo del ciclo caldo: le due opzioni a confronto

Per pixel coperto, opaco, con depth test (target 640×300 = 192.000 px):

| Voce | Indicizzato (1 B) | ARGB (4 B) |
|---|---|---|
| lettura texel | 1 B (indice) | 4 B (RGBA8) |
| lavoro per pixel | 2 lookup (`colormap[livello][texel]`, LUT da 256 B in L1) | 3 moltiplicazioni + 3 shift (fixed point) |
| scrittura colore | 1 B (o 4 B se si scrive già RGB risolto) | 4 B |
| traffico colore per pixel (R+W) | 2 B | 8 B |
| tabelle | colormap 32×256 = 8 KB + traslucenza 256×256 = 64 KB, ricostruite dopo `COLORMAP` | nessuna |
| texture | serve un formato indicizzato: conversione RGB8/BC1 → indice al caricamento, **secondo percorso** in `gm_tex` | RGBA8, quello che esiste già |
| composizione col 2D | conversione indice→RGB per pixel, ogni frame | `memcpy`, o nessuna copia se si disegna nella pagina |
| alpha per texel | tabella di palette separata (256 valori) | canale alpha, 8 bit |
| blending traslucido | tabella 256×256 (o ricostruzione) | `(a+b)>>1` |

**Il vantaggio dell'indicizzato è solo nel fill**: ~2 B contro ~8 B di traffico colore per pixel e due lookup contro sei operazioni aritmetiche. **Stima** (non misura, §0septies) su 640×300: 0,2–0,5 ms per frame a favore dell'indicizzato, in parte riassorbiti dalla conversione per la composizione. Contro: un secondo modello di colore, un secondo formato di texture, due tabelle da costruire e mantenere, 64 KB di traslucenza contro un'addizione.

Esiste anche la variante "ibrida" (texture indicizzate + LUT di luce, ma **scrittura immediata in ARGB** nella pagina): elimina la conversione a fine frame, e resta comunque con LUT, palette, secondo formato di texture e nessun alpha per texel. Anche la sua versione migliore non guadagna abbastanza da pagare il secondo modello.

**Cosa ribalterebbe la decisione**: una misura in P3 in cui il fill superi ~25% del budget di frame (16,7 ms) **e** la conversione risulti più economica del previsto. Fino a quella misura non si paga complessità per un guadagno non misurato.

---

## 12. Decisioni chiuse il 2026-11-19 (quelle che P2 eredita)

> Formato: **scelta**, **motivo**, **cosa costa**, **cosa la ribalterebbe**. Le decisioni thread/present stanno nella loro sede ([nota tecnica](Nota-Tecnica-Thread-Present-3D.md) §13) perché lì vivono gli invarianti; qui stanno formato, validatore e sentinelle. Tutte e sei sono richiamate nel piano (§3.1, §6 P2/P3, §12).

### 12.1 Un solo schema JSON, `kind` obbligatorio (`C-DIVERGE-JSON`, `F-SCHEMA`)

**Scelta.** Un solo documento `gmb-3d` v1 per file: `environment`, `start`, `textures` comuni, e **uno** dei due payload (`sectors` oppure `objects`) scelto da `kind`. `kind` è obbligatorio e unico; `WORLD` rifiuta `kind:"mesh"`, `SCENE` rifiuta `kind:"sectors"`. Estensione convenzionale `.gmbscene`, non imposta dal loader.

**Motivo.**

1. Un loader, un reporter di errori, una migrazione, un round-trip: i quattro oracoli `F-*` restano **uno per tipo** invece di due copie che divergono alla prima modifica.
2. La parte comune è la maggioranza del documento (`environment`, `start`, `textures`, e in `SCENE` perfino i `things` con un campo in più): due dialetti la duplicherebbero per un discriminante di una parola.
3. Il riferimento ha due dialetti perché aveva **due programmi separati**; noi abbiamo un `gmb_3d_io.c` e due namespace che condividono camera, luci, texture, fog e present (piano §3.3).
4. Il rifiuto incrociato (`WORLD LOAD` su un documento mesh) trasforma l'errore più comune — caricare il file sbagliato — in un messaggio immediato invece che in una scena vuota.

**Cosa costa.** `kind` mancante è un errore, non un default: non esiste un "documento vecchio" da indovinare. I `THING` hanno arità diversa nei due `kind` (`x,y` nei settori; `x,y,z` nelle mesh): è dichiarato nella tabella delle chiavi per `kind`, e non è ambiguo perché un documento non può contenere entrambi.

**Cosa la ribalterebbe.** Un mondo che deve contenere **settori e mesh insieme** (una stanza a settori con un'auto a mesh). Oggi non serve: due documenti, due load. Se servirà, è un `kind:"mixed"` in **v2**, non un secondo schema in v1.

### 12.2 `WORLD CHECK` non è un comando: la validazione sta nel load (`W-INV-*`)

**Scelta.** Tre punti, un uso ciascuno:

1. `gmb_3d_check` gira **dentro il caricamento** (`WORLD`/`SCENE` da JSON): ogni `W-INV-*` violata è **fatale**, il load fallisce con l'elemento nominato (`F-ERRORS`), catturabile con `ON ERROR`.
2. **Nessun comando BASIC**: `WORLD CHECK` non esiste nella superficie canonica.
3. Il controllo in blocco (CI, cartelle di mappe) è il **tool** `tools/c/world_check.c` + `tools/sh/check_3d_world.sh`: linka staticamente `gmb_3d_io.c`/`gmb_3d_check.c` (stesso schema dello spike P0, `tools/c/gmb_3d_link_spike.c`), stampa una riga per violazione, exit code `0` = nessuna violazione, `1` = violazioni, `2` = uso/IO.

**Motivo.**

1. Un comando costerebbe ~8 artefatti (TokenKind, lexer, parser, emitter, StdLib C#, `gmb_audit`, guida, MiniTest — piano §3.4) per un'operazione che serve **prima** di giocare, non durante. La superficie canonica è la risorsa scarsa (piano §12, riga 6).
2. La validazione **deve** comunque stare nel load: `W-INV-FLOOR` su un settore degenere significa divisione per zero durante il disegno, e un mondo che non si carica non deve poter entrare. Averla *anche* come comando sarebbe un secondo punto d'ingresso alla stessa funzione, con due comportamenti da tenere allineati.
3. Le invarianti sono **tutte fatali**: nessuna è un avviso, perché ognuna produce un disegno rotto o una divisione per zero, e "un mondo che si carica ma si vede male" non è mai preferibile a un errore che dice dove. Quindi non c'è un canale di warning da inventare (`WORLD.WARN$` non esiste, e non serve).
4. Le mappe costruite a mano con `SECTOR`/`WALL` non passano dal load: chi le vuole validare fa `WORLD SAVE` e lancia il tool. Un giro su disco in più, solo in sviluppo — e il `SAVE` serve comunque a `F-ROUNDTRIP`.

**Cosa costa.** Un binario in più in `tools_verify.sh`; la mappa scritta a statement non è validata a runtime; chi vuole diagnosticare *senza* far fallire il load deve usare il tool.

**Cosa la ribalterebbe.** Un flusso di authoring che costruisca mondi a statement e li testi in CI senza mai serializzarli. In quel caso l'ingresso dal vivo sarebbe un **hook di debug del tool** (una libreria chiamata dal test C), non un comando BASIC.

### 12.3 `SEES` torna un booleano con sentinella di assenza (`W-SEES`, `C-SENTINEL`)

**Scelta.** `SEES(n)`: `1` = il thing ha linea di vista, `0` = non ce l'ha, `−1` = `n` non è un thing esistente. Divergenza dichiarata (`C-DIVERGE-SEES`) e documentata in guida con la riga di migrazione per gli script presi dal riferimento (P9).

**Motivo.**

1. `−1` = "vede" è l'unico punto della superficie dove un valore negativo significa "sì": `IF SEES(3) THEN` funziona per caso, `IF SEES(3) = 1 THEN` no. È la trappola n.1 per chi scrive un gioco e l'abbiamo già annotata come tale nella specifica.
2. Tutte le altre funzioni usano `−1` = **entità assente** (`TON`, `SECTORAT`, `ZONE`, `USE`): tenerla invertita metterebbe due convenzioni opposte nella stessa tabella, e la tabella è l'oracolo.
3. `−1` = assente ha un uso reale che l'inversione toglie: distinguere "non lo vedo perché c'è un muro" da "quel thing non esiste" è la differenza fra un bug del gioco e un bug della mappa.

**Cosa costa.** I casi presi dai numeri del riferimento vanno riscritti con la sentinella corretta (nessuna golden dipende da `SEES`: le golden sono nostre), e la guida deve dire una volta, chiaramente, che il riferimento faceva il contrario.

**Cosa la ribalterebbe.** Niente: è una scelta di superficie, non di prestazioni. Chi volesse il valore del riferimento *per compatibilità* lo otterrebbe da una routine in `shared/libs/e99compat.inc` (P7), non dal motore.
