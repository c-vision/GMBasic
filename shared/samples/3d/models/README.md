# Modelli della demo HereBeDragons

I modelli sono **versionati** perché la demo `shared/samples/3d/HereBeDragons.bas` deve funzionare da un
clone pulito. Poly Pizza serve i download tramite URL firmati (i path statici rispondono 403),
quindi uno script di download non sarebbe riproducibile: i file sono qui con licenza e SHA-256.

| File | Autore | Licenza | Sorgente | SHA-256 |
|---|---|---|---|---|
| `dragon-evolved.glb` | Quaternius | CC0 1.0 (pubblico dominio) | <https://poly.pizza/m/LlwD0QNUPj> | `f660d8f48be4ea3f39639f6206a0181127e7fe7503cb4bad8d07d27d80528f3a` |
| `capuchin.glb` | Poly by Google | CC BY 3.0 | <https://poly.pizza/m/29hG1_J1Uiq> | `0c622a0033ec1e6bb47014867f66798bec7d2e0043ed7c5b7c63852b860b5229` |
| `antique-camera/` | UX3D | CC0 1.0 | <https://github.com/KhronosGroup/glTF-Sample-Assets/tree/main/Models/AntiqueCamera> | vedi sezione sotto |

## Attribuzione richiesta (capuchin, CC BY 3.0)

> "Capuchin" by **Poly by Google**, licensed under
> [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/), via
> [Poly Pizza](https://poly.pizza/m/29hG1_J1Uiq). Nessuna modifica al modello.

Il drago è CC0: il credito è gradito ma non obbligatorio.

## Antique Camera (CC0, texture multiple)

È il modello che nella demo mostra il **supporto alle texture multiple**: due materiali con due
`baseColorTexture` distinte (corpo e treppiede) dentro **un solo oggetto** — un solo `SCENE LOAD`,
due slot del banco, cambio di texture a metà mesh. Il file è quello degli Khronos glTF Sample
Assets (autore UX3D, logo UX3D su una gamba del treppiede), con due modifiche dichiarate:

- tutte le PNG ridotte a **512×512** (le originali sono 2048/4096): il loader usa la sola
  `baseColorTexture`, ma il file resta completo con normali e roughness;
- i due nodi hanno `scale` **0.30** invece di 0.570: l'originale è alto ~9,5 unità e nella scena
della demo (36 unità di prato) sarebbe un gigante.

SHA-256 dei file versionati (`shasum -a 256 shared/samples/3d/models/antique-camera/*`):

| File | SHA-256 |
|---|---|
| `antique-camera.gltf` | `7fc23d90057d7288e55dee6a10582d90d30a9f68a34f590613346806c052abb4` |
| `antique-camera.bin` | `12f20fc50360bff836ca5753e1d8eadf60d461e28dd088a4a37d9daaff2f265d` |
| `camera_camera_BaseColor.png` | `7faf6853840255a5d295555c2f5f6558dd120c43812334486a864c1ab04bf904` |
| `camera_tripod_BaseColor.png` | `5f2adf910a5dba66c2e0e3aa94bc2376c69a7b47ee37e7377f50824437242671` |
| `camera_camera_Normal.png` | `30d7c7892c2dbb79fb107bdfcd4bbe318c8143d09422bca2ebc97add22de1798` |
| `camera_tripod_Normal.png` | `b5158a3c31069d3539a19f6c4c52f7553715e23078f3c64d5fcf9b303f9b4977` |
| `camera_camera_Roughness.png` | `8994e4c259e4d980665da3a8a0112e91e5416d947f3e698fe219c87cef660d23` |
| `camera_tripod_Roughness.png` | `87df252fd7f2607c44e20873d4fd27cd953528a1b2ede2c741c7132753f51dc8` |

## Note

- I file sono quelli scaricati dalle pagine sorgente, senza modifiche.
- Sono asset **richiesti**: il sample non ha più personaggi di riserva. Se un modello manca o
  non si carica, `SCENE LOAD` ferma il programma con l'errore del motore (e il gate degli asset
  segnala il riferimento mancante prima ancora di eseguire). La macchina fotografica usa **2**
  degli 8 slot del banco: con prato, cielo, drago e scimmia la demo ne occupa **6**.
- Le texture-foto `shared/samples/3d/sky-sunset.png` e `shared/samples/3d/terrain-grass.png` **non** sono
  versionate (provenienza non dichiarata): se mancano, il sample usa i due fallback versionati
  `shared/samples/3d/sky-fallback.png` e `shared/samples/3d/grass-fallback.png` (gradiente tramonto 64x160 e
  rumore verde 128x128, generati per la demo). I fallback sono asset richiesti (il gate
  `tools/sh/check_3d_assets.sh` ne verifica l'esistenza): senza di loro il sample si ferma con
  l'errore del motore, non disegna un fondo nero in silenzio.
- Verifica dell'integrità: `shasum -a 256 shared/samples/3d/models/*.glb`.

## Texture di fallback (`shared/samples/3d/sky-fallback.png`, `shared/samples/3d/grass-fallback.png`)

Anche se la cartella si chiama `models/`, qui stanno le note su tutti gli asset versionati della
demo. Questi due PNG non vengono da terzi: sono generati con `ffmpeg` (filtro `geq` su una
sorgente `lavfi`, nessun file in ingresso) e versionati perché un clone pulito abbia cielo e prato
anche senza `sky-sunset.png`/`terrain-grass.png`. Serve solo `ffmpeg` con `geq` (qui 9.1) e i
comandi sotto rigenerano **gli stessi byte**, verificati con gli SHA in tabella.

| File | Dimensioni | SHA-256 |
|---|---|---|
| `shared/samples/3d/sky-fallback.png` | 64×160 | `508f934fc6ebf542f4b951499420ae254e7ae13445ae697ea9531d9452e882af` |
| `shared/samples/3d/grass-fallback.png` | 128×128 | `cd47c65efddcdf220096646257d809a1a95226b43be983688edfba2fc7674b82` |

### Cielo — perché i colori stanno in quella fascia

`SCENE SKY` non stira il PNG sullo schermo: lo mappa **per angolo** attorno all'osservatore,
quindi il sample ne vede solo una fetta sottile attorno all'orizzonte. Con la camera del sample
(pitch −6°, FOV 52°) la fetta visibile cade a circa **0,34–0,58 dell'altezza**: misurato sul
render, non dedotto — la prima versione, che distribuiva il tramonto su tutta l'altezza 0..1,
mostrava soltanto il viola centrale. Per questo gli stop stanno lì:

| Y/H | colore |
|---|---|
| 0,00 | `#0B1226` blu profondo |
| 0,34 | `#2A2350` blu-viola |
| 0,44 | `#7D3A6A` magenta |
| 0,52 | `#D9663F` rosso-arancio |
| 0,58 e oltre | `#FFA15A` arancio (piatto: fuori campo) |

Se cambiano FOV o pitch in `HereBeDragons.bas`, vanno spostati gli stop nella stessa fascia,
altrimenti si rivede un cielo monocolore. La riga 0 del PNG è l'alto: è la convenzione del loader.

```bash
# dalla radice del monorepo (ffmpeg con geq)
SKY_R="if(lt(Y/H,0.34),11+(Y/H)/0.34*(42-11),if(lt(Y/H,0.44),42+((Y/H)-0.34)/0.10*(125-42),if(lt(Y/H,0.52),125+((Y/H)-0.44)/0.08*(217-125),if(lt(Y/H,0.58),217+((Y/H)-0.52)/0.06*(255-217),255))))"
SKY_G="if(lt(Y/H,0.34),18+(Y/H)/0.34*(35-18),if(lt(Y/H,0.44),35+((Y/H)-0.34)/0.10*(58-35),if(lt(Y/H,0.52),58+((Y/H)-0.44)/0.08*(102-58),if(lt(Y/H,0.58),102+((Y/H)-0.52)/0.06*(161-102),161))))"
SKY_B="if(lt(Y/H,0.34),38+(Y/H)/0.34*(80-38),if(lt(Y/H,0.44),80+((Y/H)-0.34)/0.10*(106-80),if(lt(Y/H,0.52),106+((Y/H)-0.44)/0.08*(63-106),if(lt(Y/H,0.58),63+((Y/H)-0.52)/0.06*(90-63),90))))"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "color=c=black:s=64x160:d=1" \
  -vf "geq=r='$SKY_R':g='$SKY_G':b='$SKY_B'" -frames:v 1 shared/samples/3d/sky-fallback.png
```

### Prato — perché il tiling non ha giunture

Il prato ripete la texture 12 volte (UV 0..12 su un quad da 36 unità): con rumore per-pixel le
giunture si vedono come una griglia. Qui la variazione è la somma di tre prodotti di seni con
**periodi interi** sul lato (2×3, 5×2, 7×6), quindi il bordo destro combacia con il sinistro e il
tiling resta continuo; sopra c'è solo un filo di rumore (`0.03*(random(X)+random(Y)-1)`).
Due dettagli che sono costati un giro di prove:

- `random()` con **un solo asse** (`random(X)`) dà strisce verticali, non rumore: servono entrambi
  gli assi.
- un unico fattore `$GRASS` scala la base RGB (60, 106, 46): le macchie cambiano luminosità senza
  spostare la tinta verso il giallo o il blu.

```bash
GRASS="1+0.09*sin(6.28318*(X*2/128)+0.7)*sin(6.28318*(Y*3/128)+1.9)+0.06*sin(6.28318*(X*5/128)+2.3)*sin(6.28318*(Y*2/128)+0.4)+0.04*sin(6.28318*(X*7/128)+1.1)*sin(6.28318*(Y*6/128)+2.8)+0.03*(random(X)+random(Y)-1)"
ffmpeg -hide_banner -loglevel error -y -f lavfi -i "color=c=black:s=128x128:d=1" \
  -vf "geq=r='60*($GRASS)':g='106*($GRASS)':b='46*($GRASS)'" -frames:v 1 shared/samples/3d/grass-fallback.png
```

Gli SHA sono quelli di `ffmpeg` 9.1: altre versioni possono comprimere diversamente il PNG (stessa
immagine, hash diverso). Per vedere il fallback in azione basta spostare le due texture-foto e
rilanciare `bash shared/samples/3d/HereBeDragons.sh`.
