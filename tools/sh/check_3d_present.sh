#!/usr/bin/env bash
# check_3d_present.sh — gate di `SCENE PRESENT` (P3, §8.3 della nota tecnica).
#
# Il piano cita questo strumento dal 2026-11-25 ma non esisteva: il test del
# tearing era dichiarato «SKIP senza video» senza che nessuno lo eseguisse. Ora
# il gate esegue `shared/minitests/3d/present_tear.bas` sul leg NATIVO (default
# del monorepo) con l'oracolo `' EXPECT:` del runner canonico — nessuna logica
# di test duplicata qui.
#
# Cosa copre, headless e deterministico:
#   * la copia `SCENE PRESENT` target 3D → pagina 2D è INTERA e uniforme, non
#     una banda (la causa misurabile del tearing);
#   * un frame nuovo sostituisce per intero quello vecchio nella pagina;
#   * una seconda PRESENT senza RENDER lascia la pagina identica.
#
# Cosa NON copre, e per cui il gate dichiara SKIP: il tearing FISICO sullo
# schermo (retrace/vsync fra pagina e finestra). Quello richiede un display e un
# pump SDL: non è osservabile in modo deterministico qui, e fingere un numero
# sarebbe peggio che dichiarare lo SKIP.
#
# Uso: tools/sh/check_3d_present.sh
#      tools/sh/check_3d_present.sh --cc "$PWD/tools/sh/zcc"   # gamba A/B
# Esce 0 = PASS (con SKIP dichiarato), 1 = FAIL.
set -u
REPO="$(cd "$(dirname "$0")/../.." && pwd)"
TEST="3d/present_tear.bas"

CC_ARG=()
while [ $# -gt 0 ]; do
  case "$1" in
    --cc) CC_ARG=(--cc "${2:-}"); shift 2 ;;
    -h|--help) sed -n '2,26p' "$0"; exit 0 ;;
    *) echo "check_3d_present: argomento non riconosciuto: $1" >&2; exit 2 ;;
  esac
done

[ -f "$REPO/shared/minitests/$TEST" ] || {
  echo "check_3d_present: test mancante: shared/minitests/$TEST" >&2; exit 1; }

# Stesso runner dei MiniTest (oracolo `' EXPECT:`), filtrato a UN file.
if GMB_MINI_ONLY="$TEST" bash "$REPO/tools/sh/test_minitests_c99native" ${CC_ARG[@]+"${CC_ARG[@]}"}; then
  echo "PRESENT-TEAR: PASS (copia intera, aggiornamento completo, idempotente)"
else
  echo "PRESENT-TEAR: FAIL (vedi l'output del runner sopra)" >&2
  exit 1
fi

echo "PRESENT-TEAR video: SKIP — il tearing fisico (retrace/vsync fra pagina e finestra)"
echo "  richiede un display e un pump SDL: non è osservabile in modo deterministico qui."
exit 0
