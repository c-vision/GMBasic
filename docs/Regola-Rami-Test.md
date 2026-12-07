# Regola dei rami di test — `main` è l'unico ramo permanente

Regola operativa in vigore dal 2026-12-07. Vale per ogni lavoro che richiede test
(bug, feature, refactor, porting). Nasce dal conto reale: i rami di test si accumulavano
perché nessuno li cancellava dopo il merge (ne erano rimasti 29).

## La regola in cinque punti

| # | Passo | Comando |
|---|---|---|
| 1 | Si parte **sempre** da `main` allineato | `git switch main && git pull --ff-only` |
| 2 | **Un ramo temporaneo per lavoro**, creato al momento, con un solo scopo | `git switch -c dbf-joinwide-test` |
| 3 | **Test sul ramo**: C99Native come riferimento + parità IL/PCode/VM-C, gate A/B `cc`/`zcc`; solo i test dell'unità toccata | vedi «Cosa significa test verdi» |
| 4 | **Merge in `main` solo a test verdi**, fast-forward: nessun merge commit | `git switch main && git merge --ff-only dbf-joinwide-test` |
| 5 | **Cancellazione subito dopo**, locale e remota: non resta nessun ramo di test | `git branch -d dbf-joinwide-test && git push origin --delete dbf-joinwide-test` |

`main` è l'unico ramo permanente. I rami di test sono **usa-e-getta**: non si accumulano,
non si riusano per un secondo lavoro, non restano "per sicurezza".

## Nome del ramo

`<dominio>-<lavoro>-test`, minuscolo, senza spazi: `dbf-joinwide-test`,
`scene-terrain-test`, `geo-tile-test`. Il suffisso `-test` è dichiarativo: chi vede il ramo
sa che non deve diventare permanente.

## Cosa significa «test verdi»

Riferimento = **C99Native** (gamba nativa). Poi la parità sulle altre tre gambe.
Solo i test dell'unità toccata: **nessuno sweep** di dominio o di suite senza permesso esplicito.

```sh
# unità toccata (esempio)
GMB_MINI_ONLY="dbf/dbf_joinwide.bas" bash tools/sh/test_minitests_c99native --cc cc
# parità quattro gambe sullo stesso file
zsh tools/sh/test_minitests_parity.sh "dbf/dbf_joinwide.bas"
# gate A/B della gamba C: Apple clang e zig (portabilità, non solo macOS)
GMB_MINI_ONLY="dbf/dbf_joinwide.bas" bash tools/sh/test_minitests_c99native --cc tools/sh/zcc
```

Rosso = il lavoro non è finito: si corregge **la causa** sul ramo, non si allenta il test.

## Se `main` è avanzato nel frattempo

Il fast-forward non è possibile: si **riporta il ramo su `main`** e si **ripetono i test**,
poi si riprova il `--ff-only`. Mai un merge commit per "far quadrare" la storia.

```sh
git switch dbf-joinwide-test
git rebase main            # oppure: git switch -c <nuovo> main && squash dei commit
# ripetere §2, poi §4 della tabella
```

## Cosa è vietato

- `git merge` senza `--ff-only` su un ramo di test (crea commit di merge inutili).
- Lasciare il ramo dopo il merge, locale o su `origin`.
- Fare i test **dopo** il merge in `main` ("tanto è piccolo").
- Riusare un ramo di test per un altro lavoro: se cambia lo scopo, si crea un ramo nuovo.
- `git push --force` su `main`, `reset --hard` su un working tree condiviso con altri AI
  (vedi le regole git del monorepo: ispezionare prima, mai distruggere lavoro non proprio).
- `--no-verify` per saltare gli hook.

## Push del ramo: solo se serve

Un ramo di test locale non ha bisogno di `origin`. Se serve per la CI o per un'altra macchina,
si pusha e **si cancella appena il merge è verde**:

```sh
git push -u origin dbf-joinwide-test          # solo se serve
# … merge a test verdi …
git push origin --delete dbf-joinwide-test
git branch -d dbf-joinwide-test
git branch -a                                  # verifica: nessun ramo di test superstite
```

## Controllo periodico

```sh
git branch --merged main        # rami locali già dentro main: candidati alla cancellazione
git branch -r --merged main     # idem su origin
```

Se un ramo compare qui, è lavoro già integrato: va cancellato. Se **non** compare, il lavoro
non è in `main` e non va buttato senza una decisione esplicita.
