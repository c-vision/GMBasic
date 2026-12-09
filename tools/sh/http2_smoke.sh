#!/usr/bin/env bash
# tools/sh/http2_smoke.sh — verifica VIVA di HTTP/2 sul server C (C99Native).
#
# Perché serve: HTTP/2 non si può provare da BASIC (il client BASIC parla HTTP/1.1) e i
# MiniTest coprono solo HTTP/1.1. Qui si avvia un vero server nativo e si interroga con curl:
#   h2c (prior knowledge), fallback HTTP/1.1, Range 206, 304, compressione br, HEAD,
#   middleware HTTP USE (401/200), middleware che FALLISCE (500 con corpo canonico e server
#   vivo), middleware che RISPONDE 400 con un corpo controllato, streaming SSE, 413,
#   404 (path inesistente) e 405 (metodo non permesso): ogni via di risposta si prova
#   su h2c E su HTTP/1.1, con lo stesso blocco riusabile.
#
# Uso:  tools/sh/http2_smoke.sh [porta]
# Exit: 0 = tutti i check PASS, 1 = almeno un FAIL.
set -uo pipefail
cd "$(dirname "$0")/../.." || exit 2

PORT="${1:-8781}"
SAMPLES_DIR="shared/samples/Http"
BIN_DIR="${TMPDIR:-/tmp}/gmb_http2_smoke_$$"
PROG="$BIN_DIR/h2srv.bas"
LOG="$BIN_DIR/server.log"
PASS=0; FAIL=0
ok()   { PASS=$((PASS+1)); printf '  \033[32mPASS\033[0m %s\n' "$1"; }
bad()  { FAIL=$((FAIL+1)); printf '  \033[31mFAIL\033[0m %s — %s\n' "$1" "${2:-}"; }
cleanup() {
  [ -n "${SRV_PID:-}" ] && kill "$SRV_PID" 2>/dev/null
  lsof -ti ":$PORT" 2>/dev/null | xargs kill -9 2>/dev/null
  rm -rf "$BIN_DIR"
}
trap cleanup EXIT

mkdir -p "$BIN_DIR/static"
# big.txt = 70000 byte 'A' (> finestra iniziale h2 di 65535), generato con sola shell
head -c 70000 /dev/zero | tr '\0' 'A' > "$BIN_DIR/static/big.txt"

cat > "$PROG" <<EOF
IMPORT HTTP
SUB AuthMw(req AS HTTPREQUEST, res AS HTTPRESPONSE, next AS LONG)
  IF req.Headers.Get("X-Token") = "ok" THEN
    HTTP USE NEXT
  ELSE
    res.SetStatus(401)
    res.Send("no-token")
  END IF
END SUB
SUB Hello(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.Send("hello-h2")
END SUB
SUB Sse(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.StartStream("text/event-stream")
  res.Write("data: uno" + CHR\$(10) + CHR\$(10))
  res.Flush()
  SLEEP 150
  res.Write("data: due" + CHR\$(10) + CHR\$(10))
  res.Flush()
  res.EndStream()
END SUB
SUB Echo(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.Send("len=" + LTRIM\$(STR\$(LEN(req.Body))))
END SUB
SUB BoomMw(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  ERROR 7, "middleware boom"
END SUB
SUB GuardMw(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.SetStatus(400)
  res.Send("denied-by-mw-400")
END SUB
SUB Main()
  DIM cfg AS HTTPCONFIG = NEW HTTPCONFIG
  cfg.Port = $PORT
  cfg.MaxRequestBodySize = 1000
  HTTP CONFIG cfg
  HTTP USE "/api/", AuthMw()
  HTTP USE "/boom/", BoomMw()
  HTTP USE "/guard/", GuardMw()
  HTTP ROUTE "GET", "/boom/x", Hello()
  HTTP ROUTE "GET", "/guard/x", Hello()
  HTTP ROUTE "GET", "/hello", Hello()
  HTTP ROUTE "GET", "/api/hello", Hello()
  HTTP ROUTE "GET", "/sse", Sse()
  HTTP ROUTE "POST", "/echo", Echo()
  HTTP STATIC "/static", "$BIN_DIR/static"
  PRINT "pronto"
  HTTP SERVER $PORT
  SLEEP 60000
END SUB
EOF

echo "== HTTP/2 smoke (C99Native, porta $PORT) =="
lsof -ti ":$PORT" 2>/dev/null | xargs kill -9 2>/dev/null
( timeout 120 tools/sh/gmb_c99native_run.sh "$PROG" h2smoke >"$LOG" 2>&1 & echo $! >"$BIN_DIR/pid" )
SRV_PID="$(cat "$BIN_DIR/pid")"

for _ in $(seq 1 40); do
  curl -s -o /dev/null --max-time 1 "http://127.0.0.1:$PORT/hello" && break
  sleep 1
done

# 1) HTTP/2 h2c
OUT="$(curl -s --http2-prior-knowledge --max-time 8 -w '|%{http_version}' "http://127.0.0.1:$PORT/hello" 2>/dev/null)"
case "$OUT" in
  hello-h2\|2) ok "h2c: $OUT";;
  *) bad "h2c" "$OUT";;
esac

# 2) fallback HTTP/1.1 sulla stessa porta
OUT="$(curl -s --http1.1 --max-time 8 -w '|%{http_version}' "http://127.0.0.1:$PORT/hello" 2>/dev/null)"
case "$OUT" in
  hello-h2\|1.1) ok "http/1.1: $OUT";;
  *) bad "http/1.1" "$OUT";;
esac

# 3) file grande in h2 (flow control: 70 KB > finestra iniziale di 65535)
SZ="$(curl -s --http2-prior-knowledge -o "$BIN_DIR/o.bin" -w '%{size_download}' --max-time 10 "http://127.0.0.1:$PORT/static/big.txt" 2>/dev/null)"
[ "$SZ" = "70000" ] && ok "h2 file 70 KB intero (flow control)" || bad "h2 file 70 KB" "size=$SZ"

# 4) Range 206 in h2
code="$(curl -s --http2-prior-knowledge -o "$BIN_DIR/r.txt" -w '%{http_code}' --max-time 8 -H 'Range: bytes=0-9' "http://127.0.0.1:$PORT/static/big.txt" 2>/dev/null)"
[ "$code" = "206" ] && [ "$(wc -c < "$BIN_DIR/r.txt" | tr -d ' ')" = "10" ] && ok "h2 Range 206 (10 byte)" || bad "h2 Range" "code=$code"

# 5) 304 con ETag in h2
ET="$(curl -s --http2-prior-knowledge -D - -o /dev/null --max-time 8 "http://127.0.0.1:$PORT/static/big.txt" 2>/dev/null | tr -d '\r' | awk 'tolower($1)=="etag:"{print $2}')"
code="$(curl -s --http2-prior-knowledge -o /dev/null -w '%{http_code}' --max-time 8 -H "If-None-Match: $ET" "http://127.0.0.1:$PORT/static/big.txt" 2>/dev/null)"
[ -n "$ET" ] && [ "$code" = "304" ] && ok "h2 304 (ETag $ET)" || bad "h2 304" "code=$code etag=$ET"

# 6) brotli negoziato in h2
OUT="$(curl -s --http2-prior-knowledge -D - -o "$BIN_DIR/br.bin" --max-time 8 -H 'Accept-Encoding: br' "http://127.0.0.1:$PORT/static/big.txt" 2>/dev/null | tr -d '\r' | awk 'tolower($1)=="content-encoding:"{print $2}')"
SZ="$(wc -c < "$BIN_DIR/br.bin" | tr -d ' ')"
[ "$OUT" = "br" ] && [ "$SZ" -lt 100 ] && ok "h2 br (14 byte su 70 KB)" || bad "h2 br" "enc=$OUT size=$SZ"

# 7) HEAD in h2: header, nessun corpo
OUT="$(curl -s --http2-prior-knowledge -I --max-time 8 "http://127.0.0.1:$PORT/static/big.txt" 2>/dev/null | tr -d '\r')"
case "$OUT" in
  *"HTTP/2 200"*"content-length: 70000"*) ok "h2 HEAD (content-length 70000, nessun corpo)";;
  *) bad "h2 HEAD" "$(printf '%s' "$OUT" | head -3)";;
esac

# 8) middleware (HTTP USE) applicato anche su h2: 401 senza token, 200 con token
code="$(curl -s --http2-prior-knowledge -o /dev/null -w '%{http_code}' --max-time 8 "http://127.0.0.1:$PORT/api/hello" 2>/dev/null)"
[ "$code" = "401" ] && ok "h2 middleware: 401 senza token" || bad "h2 middleware 401" "code=$code"
OUT="$(curl -s --http2-prior-knowledge --max-time 8 -H 'X-Token: ok' "http://127.0.0.1:$PORT/api/hello" 2>/dev/null)"
[ "$OUT" = "hello-h2" ] && ok "h2 middleware: passa con X-Token" || bad "h2 middleware pass" "$OUT"

# 9-11) LE VIE DI RISPOSTA, sulle DUE vie di trasporto: h2c (prior knowledge) e HTTP/1.1.
#    Ogni risposta non-stream passa dallo stesso confronto (reply): codice e corpo ESATTI,
#    quindi si prova insieme il corpo atteso e l'assenza del corpo della route ("hello-h2"),
#    cioè la catena ferma (500 non gestito, 400 esplicito) o la route eseguita (200, 413).
#    Dopo il 500 il processo deve restare vivo per la richiesta dopo.
#    Lo streaming (SSE) ha il suo blocco, perché conta anche il tempo dei due eventi.
#    Il 413 ha corpo diverso per via (h1 chiude con corpo vuoto, h2 manda la riga di testo):
#    è il comportamento implementato, non una divergenza tollerata.
CANON_500="500 Internal Server Error: BASIC Runtime Error: middleware boom"
BODY_400="denied-by-mw-400"
BODY_413_H2="413 Payload Too Large"
reply() {          # $1 = flag curl, $2 = etichetta, $3 = path, $4 = codice, $5 = corpo, $6 = POST
  local flag="$1" label="$2" path="$3" want="$4" want_body="$5" data="${6:-}" out code body
  if [ -n "$data" ]; then
    out="$(curl -s "$flag" -X POST --data-binary "$data" --max-time 8 -w '|%{http_code}' "http://127.0.0.1:$PORT$path" 2>/dev/null)"
  else
    out="$(curl -s "$flag" --max-time 8 -w '|%{http_code}' "http://127.0.0.1:$PORT$path" 2>/dev/null)"
  fi
  code="${out##*|}"; body="${out%|*}"
  if [ "$code" = "$want" ] && [ "$body" = "$want_body" ]; then
    ok "$label $path: $want con corpo atteso"
  else
    bad "$label $path: atteso $want con corpo '$want_body'" "code=$code body=${body%%$'\n'*}"
  fi
}
mw_alive() {                    # $1 = flag curl, $2 = etichetta
  local code
  code="$(curl -s "$1" -o /dev/null -w '%{http_code}' --max-time 8 "http://127.0.0.1:$PORT/hello" 2>/dev/null)"
  [ "$code" = "200" ] && ok "$2 server vivo dopo l'errore del middleware (200)" || bad "$2 server vivo dopo l'errore" "code=$code"
}
reply --http2-prior-knowledge h2c /boom/x 500 "$CANON_500"
mw_alive --http2-prior-knowledge h2c
reply --http1.1 http/1.1 /boom/x 500 "$CANON_500"
mw_alive --http1.1 http/1.1
reply --http2-prior-knowledge h2c /guard/x 400 "$BODY_400"
reply --http1.1 http/1.1 /guard/x 400 "$BODY_400"

# 12) STREAMING (SSE): i due eventi arrivano in momenti diversi, senza framing visibile
sse_check() {                   # $1 = flag curl, $2 = etichetta
  local flag="$1" label="$2" body t0 t1 ms expected=$'data: uno\n\ndata: due'
  t0=$(date +%s%N)
  body="$(curl -s "$flag" -N --max-time 10 "http://127.0.0.1:$PORT/sse" 2>/dev/null)"
  t1=$(date +%s%N)
  ms=$(( (t1 - t0) / 1000000 ))
  if [ "$body" = "$expected" ] && [ "$ms" -ge 150 ]; then
    ok "$label SSE in streaming (${ms}ms, corpo pulito)"
  else
    bad "$label SSE" "${ms}ms body=$(printf '%s' "$body" | head -2 | tr '\n' '|')"
  fi
}
sse_check --http2-prior-knowledge h2c
sse_check --http1.1 http/1.1

# 13) 413: corpo oltre MaxRequestBodySize, sulle due vie, col corpo che la via manda
BODY2000="$(head -c 2000 /dev/zero | tr '\0' 'x')"
reply --http2-prior-knowledge h2c /echo 413 "$BODY_413_H2" "$BODY2000"
reply --http1.1 http/1.1 /echo 413 "" "$BODY2000"

# 14) 404: path senza route, né pagina BSP né file statico, sulle due vie
reply --http2-prior-knowledge h2c /no-such-route 404 "Not Found"
reply --http1.1 http/1.1 /no-such-route 404 "Not Found"

# 15) 405: metodo non permesso — POST su una route GET, sulle due vie
reply --http2-prior-knowledge h2c /hello 405 "Method Not Allowed" "x"
reply --http1.1 http/1.1 /hello 405 "Method Not Allowed" "x"

# 16) il 405 non scatta se il path non è una route: POST su path inesistente resta 404
reply --http2-prior-knowledge h2c /no-such-route 404 "Not Found" "x"
reply --http1.1 http/1.1 /no-such-route 404 "Not Found" "x"

echo ""
echo "──────────────────────────────────"
echo "  PASS: $PASS   FAIL: $FAIL"
[ "$FAIL" = "0" ] || exit 1
echo "  http2 smoke OK"
