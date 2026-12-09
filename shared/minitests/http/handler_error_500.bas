' MiniTest HTTP — un errore BASIC non gestito dentro l'handler non deve uccidere il
' server: risposta 500 con il corpo canonico e processo con exit 0, su tutte e quattro
' le gambe (IL, PCode, VM/C, C99Native). Prima la gamba IL lasciava la risposta non
' inviata → 204 con corpo vuoto. PCode antepone "IP=<n> op=<op>:" alla descrizione,
' quindi si verificano il PREFISSO e il TESTO dell'errore, non la posizione.
' EXPECT: boom=  500|prefix=-1|msg=-1|alive=  200 |alive
IMPORT HTTP

SUB Boom(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  ERROR 7, "handler boom"
END SUB

SUB Alive(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.Send("alive")
END SUB

HTTP ROUTE "GET", "/boom", Boom()
HTTP ROUTE "GET", "/ok", Alive()
HTTP SERVER 8211

DIM wg AS WAITGROUP
GO SUB C(wg) IN wg
WAIT wg
HTTP SERVER STOP
END

SUB C(wg AS WAITGROUP)
  SLEEP 500
  DIM rb AS FETCHRESULT = FETCH("http://127.0.0.1:8211/boom")
  PRINT "boom= "; rb.StatusCode
  PRINT "prefix="; (INSTR(rb.Body, "500 Internal Server Error:") = 1)
  PRINT "msg="; (INSTR(rb.Body, "BASIC Runtime Error: handler boom") > 0)
  DIM ro AS FETCHRESULT = FETCH("http://127.0.0.1:8211/ok")
  PRINT "alive= "; ro.StatusCode; "|"; ro.Body
  DONE wg
END SUB
