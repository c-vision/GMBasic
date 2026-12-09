' MiniTest: un POST verso una route GET deve rispondere 405 "Method Not Allowed" (18 byte)
' su tutte e quattro le gambe (IL, PCode, VM/C, C99Native), non 404. Il 404 scatta solo se il
' path non è una route (verificato qui: POST su /nope). Prima solo C99Native e VM/C avevano il
' 405 (runtime C condiviso); IL e PCode rispondevano 404 "Not Found". La GET sulla route resta
' 200, così il test non è verde per caso.
' EXPECT: get-ok|st= 405|len= 18|body=[Method Not Allowed]|nf= 404|nfb=[Not Found]
IMPORT HTTP

SUB H(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.Send("ok")
END SUB

SUB Main()
  HTTP ROUTE "GET", "/ok", H()
  HTTP SERVER 8214
  SLEEP 400

  DIM fg AS FETCHRESULT = FETCH("http://127.0.0.1:8214/ok")
  IF fg.StatusCode = 200 THEN PRINT "get-ok" ELSE PRINT "get-fail=["; fg.StatusCode; "]"

  DIM op AS HTTPOPTIONS = NEW HTTPOPTIONS
  op.Method = "POST"
  DIM fp AS FETCHRESULT = FETCH("http://127.0.0.1:8214/ok", op)
  PRINT "st="; fp.StatusCode
  PRINT "len="; LEN(fp.Body)
  PRINT "body=["; fp.Body; "]"

  ' Il 405 non deve scattare fuori dalle route: path inesistente ⇒ 404 con il corpo canonico.
  DIM fn AS FETCHRESULT = FETCH("http://127.0.0.1:8214/nope", op)
  PRINT "nf="; fn.StatusCode
  PRINT "nfb=["; fn.Body; "]"

  HTTP SERVER STOP
END SUB
