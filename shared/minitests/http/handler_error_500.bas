' MiniTest HTTP — un errore BASIC non gestito nell'handler non deve uccidere il server:
' risposta 500 con il corpo canonico, poi il server risponde ancora (exit 0). Prima la
' gamba IL lasciava la risposta non inviata (204 vuota). PCode antepone "IP=<n> op=<op>:"
' alla descrizione, quindi si controllano il PREFISSO e il TESTO, non la posizione.
' EXPECT: boom=  500|canon=-1|msg=-1|alive=  200 |alive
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
GO SUB Client(wg) IN wg
WAIT wg
HTTP SERVER STOP
END

SUB Client(wg AS WAITGROUP)
  SLEEP 500
  DIM rb AS FETCHRESULT = FETCH("http://127.0.0.1:8211/boom")
  PRINT "boom= "; rb.StatusCode
  PRINT "canon="; (INSTR(rb.Body, "500 Internal Server Error:") = 1)
  PRINT "msg="; (INSTR(rb.Body, "BASIC Runtime Error: handler boom") > 0)
  ' il server e' ancora vivo: risponde dopo l'errore dell'handler
  DIM ro AS FETCHRESULT = FETCH("http://127.0.0.1:8211/ok")
  PRINT "alive= "; ro.StatusCode; "|"; ro.Body
  DONE wg
END SUB
