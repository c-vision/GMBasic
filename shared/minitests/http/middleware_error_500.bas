' MiniTest HTTP — un errore BASIC non gestito dentro un middleware (HTTP USE) non
' deve uccidere il server: risposta 500 con il corpo canonico, catena ferma (la
' route non gira) e processo con exit 0, su tutte e quattro le gambe (IL, PCode,
' VM/C, C99Native). Prima la gamba C99Native usciva 6 senza risposta (il wrapper
' del middleware non aveva la guardia setjmp del wrapper route). PCode antepone
' "IP=<n> op=<op>:" alla descrizione, quindi si verificano il PREFISSO e il TESTO
' dell'errore, non la posizione.
' EXPECT: boom=  500|prefix=-1|msg=-1|alive=  200 |alive
IMPORT HTTP

SUB BoomMw(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  ERROR 7, "middleware boom"
END SUB

SUB Alive(req AS HTTPREQUEST, res AS HTTPRESPONSE)
  res.Send("alive")
END SUB

HTTP USE "/mw", BoomMw()
HTTP ROUTE "GET", "/mw/boom", Alive()
HTTP ROUTE "GET", "/ok", Alive()
HTTP SERVER 8213

DIM wg AS WAITGROUP
GO SUB C(wg) IN wg
WAIT wg
HTTP SERVER STOP
END

SUB C(wg AS WAITGROUP)
  SLEEP 500
  DIM rb AS FETCHRESULT = FETCH("http://127.0.0.1:8213/mw/boom")
  PRINT "boom= "; rb.StatusCode
  PRINT "prefix="; (INSTR(rb.Body, "500 Internal Server Error:") = 1)
  PRINT "msg="; (INSTR(rb.Body, "BASIC Runtime Error: middleware boom") > 0)
  DIM ro AS FETCHRESULT = FETCH("http://127.0.0.1:8213/ok")
  PRINT "alive= "; ro.StatusCode; "|"; ro.Body
  DONE wg
END SUB
