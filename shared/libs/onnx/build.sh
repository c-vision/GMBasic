#!/usr/bin/env bash
# build.sh — compila `libgmbonnx` (provider ONNX del motore RAG C).
#
# Non è una libreria FFI BASIC: è un backend opzionale caricato con dlopen dal runtime
# (`gmb_rag_onnx.c`) quando il provider attivo ha kind "onnx". Contiene:
#   - gmb_onnx.c            (ORT C API via dlopen + mean-pool/normalize + cross-encoder)
#   - llmtoken_wordpiece.c  (port 1:1 del BertWordPieceTokenizer C#, da LLMEnv: stessa
#                            sorgente, nessuna seconda implementazione)
#
# onnxruntime NON è linkato: si compila senza di esso e si fa dlopen a runtime di
# `libonnxruntime` (accanto a questa dylib, poi per nome). Se il file non c'è, il provider
# fallisce con un errore esplicito (mai un vettore finto).
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
MONO="$(cd "$HERE/../../.." && pwd)"
LLMENV="${LLMENV:-$MONO/../LLMEnv}"
CC="${CC:-cc}"
UNAME="$(uname -s)"
case "$UNAME" in
  Darwin) EXT="dylib"; SHARED="-dynamiclib" ;;
  *)      EXT="so";    SHARED="-shared -fPIC" ;;
esac
OUT="$HERE/libgmbonnx.$EXT"

[ -f "$LLMENV/LLMToken/llmtoken_wordpiece.c" ] || {
  echo "gmbonnx: LLMEnv non trovato in $LLMENV (serve LLMToken/llmtoken_wordpiece.c)" >&2
  exit 1
}

# shellcheck disable=SC2086
$CC -O2 $SHARED -o "$OUT" \
  "$HERE/src/gmb_onnx.c" \
  "$LLMENV/LLMToken/llmtoken_wordpiece.c" \
  -I"$HERE/include" -I"$LLMENV/LLMToken" \
  -lm -ldl
echo "gmbonnx: $OUT"

# Copia onnxruntime accanto alla dylib se disponibile (NuGet o cache utente), così il
# dlopen "accanto" la trova senza variabili d'ambiente. Non è versionato (vedi .gitignore).
ORT=""
for cand in \
  "$HOME/.gmbasic/libs/$(uname -m | sed 's/x86_64/x64/')/libonnxruntime.$EXT" \
  "$HOME/.nuget/packages/microsoft.ml.onnxruntime/1.28.0/runtimes/osx-arm64/native/libonnxruntime.$EXT" \
  "$HOME/.nuget/packages/microsoft.ml.onnxruntime/1.21.0/runtimes/osx-arm64/native/libonnxruntime.$EXT"; do
  [ -f "$cand" ] && { ORT="$cand"; break; }
done
if [ -n "$ORT" ]; then
  cp -f "$ORT" "$HERE/libonnxruntime.$EXT"
  echo "gmbonnx: onnxruntime copiato da $ORT"
else
  echo "gmbonnx: onnxruntime non trovato (installalo in ~/.gmbasic/libs/<rid>/ o accanto alla lib)" >&2
fi
