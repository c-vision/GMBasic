#!/usr/bin/env bash
# GMBASIC — Test end-to-end di `gmblsp` (Language Server C, LSP/JSON-RPC su stdio).
#
# Verifica: initialize/shutdown/exit, didOpen + publishDiagnostics (lexer+lint),
# completion, hover, definition, references, documentSymbol, rename,
# gmb/commands (catalogo condiviso gmb_ide_cmd), workspace/executeCommand
# (edit.toggleComment su documento condiviso) e didChange.
#
# Uso:  tools/sh/test_gmblsp.sh [percorso/gmblsp]
# Exit: 0 = tutti i controlli verdi, 1 = fallimento.
set -u
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BIN="${1:-$ROOT/bin/gmblsp}"
if [ ! -x "$BIN" ]; then
    echo "gmblsp non trovato: $BIN" >&2
    exit 1
fi

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
OUT="$TMP/out.txt"
ERR="$TMP/err.txt"

msg() { local b="$1"; printf 'Content-Length: %d\r\n\r\n%s' "${#b}" "$b"; }

URI='file:///tmp/t.bas'
SRC='SUB Main()\n\tIF x THEN\n  PRINT (1\nEND SUB\n'
{
    msg '{"jsonrpc":"2.0","id":1,"method":"initialize","params":{"capabilities":{}}}'
    msg '{"jsonrpc":"2.0","method":"initialized","params":{}}'
    msg "{\"jsonrpc\":\"2.0\",\"method\":\"textDocument/didOpen\",\"params\":{\"textDocument\":{\"uri\":\"$URI\",\"languageId\":\"gmbasic\",\"version\":1,\"text\":\"$SRC\"}}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":2,\"method\":\"textDocument/completion\",\"params\":{\"textDocument\":{\"uri\":\"$URI\"},\"position\":{\"line\":2,\"character\":8}}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":3,\"method\":\"textDocument/hover\",\"params\":{\"textDocument\":{\"uri\":\"$URI\"},\"position\":{\"line\":0,\"character\":5}}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":4,\"method\":\"textDocument/definition\",\"params\":{\"textDocument\":{\"uri\":\"$URI\"},\"position\":{\"line\":0,\"character\":5}}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"textDocument/references\",\"params\":{\"textDocument\":{\"uri\":\"$URI\"},\"position\":{\"line\":0,\"character\":5},\"context\":{\"includeDeclaration\":true}}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"textDocument/documentSymbol\",\"params\":{\"textDocument\":{\"uri\":\"$URI\"}}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"textDocument/rename\",\"params\":{\"textDocument\":{\"uri\":\"$URI\"},\"position\":{\"line\":0,\"character\":5},\"newName\":\"Start\"}}"
    msg '{"jsonrpc":"2.0","id":8,"method":"gmb/commands","params":{}}'
    msg "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"workspace/executeCommand\",\"params\":{\"command\":\"edit.toggleComment\",\"arguments\":[\"$URI\",\"from=1;to=1\"]}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":10,\"method\":\"workspace/executeCommand\",\"params\":{\"command\":\"edit.indent\",\"arguments\":[\"$URI\",\"from=2;to=2;tab=4\"]}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":11,\"method\":\"workspace/executeCommand\",\"params\":{\"command\":\"file.new\",\"arguments\":[\"$URI\"]}}"
    msg "{\"jsonrpc\":\"2.0\",\"id\":12,\"method\":\"textDocument/didChange\",\"params\":{\"textDocument\":{\"uri\":\"$URI\",\"version\":3},\"contentChanges\":[{\"text\":\"SUB Main()\\n  x = 1\\nEND SUB\\n\"}]}}"
    msg '{"jsonrpc":"2.0","id":13,"method":"shutdown","params":{}}'
    msg '{"jsonrpc":"2.0","method":"exit","params":{}}'
} | "$BIN" >"$OUT" 2>"$ERR"
CODE=$?

FAIL=0
check() {
    local name="$1" pat="$2"
    if grep -aqF -- "$pat" "$OUT"; then
        echo "ok   $name"
    else
        echo "FAIL $name (atteso: $pat)"
        FAIL=1
    fi
}

[ "$CODE" -eq 0 ] && echo "ok   exit code 0" || { echo "FAIL exit code $CODE"; FAIL=1; }
[ ! -s "$ERR" ] && echo "ok   stderr vuoto" || { echo "FAIL stderr: $(cat "$ERR")"; FAIL=1; }

check "initialize capabilities" '"completionProvider"'
check "executeCommandProvider" '"edit.toggleComment"'
check "didOpen diagnostics (lexer+lint)" '"message":"Parentesi non bilanciate"'
check "completion" '"label":"PRINT"'
check "hover" '"value":"**SUB** `Main`'
check "definition" '"id":4,"result":{"uri":"file:///tmp/t.bas"'
check "references" '"id":5,"result":[{"uri":"file:///tmp/t.bas"'
check "documentSymbol" '"id":6,"result":[{"name":"Main","kind":12'
check "rename" '"newText":"Start"'
check "gmb/commands catalogo" '"id":"file.new","title":"File: New"'
check "executeCommand toggleComment applied" '"id":9,"result":{"applied":true}'
check "workspace/applyEdit commento" "SUB Main()\\n\\t' IF x THEN"
check "executeCommand indent applied" '"id":10,"result":{"applied":true}'
check "executeCommand indent 4 spazi" "SUB Main()\\n\\t' IF x THEN\\n      PRINT (1"
check "comando non-testuale rifiutato" '"message":"Il comando file.new non e'"'"' un comando di testo'
check "didChange nuovo documento" '"id":13,"result":null'
check "diagnostica pulita dopo didChange" '"diagnostics":[]'

if [ "$FAIL" -eq 0 ]; then
    echo "test_gmblsp: PASS"
    exit 0
fi
echo "test_gmblsp: FAIL"
exit 1
