' SignalDemo.bas — SIGNALS (namespace SIGNALS): segnali con filtro strutturato + EMIT locale.
' Endpoint implicito (bus locale). Filtri: TYPES/ASSET/MARKET/SYMBOLS; handler (id,type,symbol,value).
IMPORT SIGNALS

SUB OnIV(id AS STRING, type AS STRING, symbol AS STRING, value AS DOUBLE)
  PRINT "[iv] "; symbol; " "; type; " = "; value
END SUB
SUB OnUnusual(id AS STRING, type AS STRING, symbol AS STRING, value AS DOUBLE)
  PRINT "[unusual] "; symbol; " = "; value
END SUB

SUB Main()
  SIGNALS SUBSCRIBE TYPES("iv_rank_high","iv_rank_low") ASSET("options") SYMBOLS("AAPL","MSFT") AS "iv"
  SIGNALS SUBSCRIBE TYPES("unusual") AS "un"
  ON SIGNALS "iv" CALL OnIV
  ON SIGNALS "un" CALL OnUnusual

  ' SLEEP fra gli EMIT: la consegna è un task GPM per sottoscrizione, l'ordine di stampa
  ' fra eventi diversi non è garantito senza un punto di sincronizzazione (parità fra gambe).
  SIGNALS EMIT "iv_rank_high", "AAPL", 85, ASSET("options")
  SLEEP 60
  SIGNALS EMIT "unusual", "TSLA", 12, ASSET("options")
  SLEEP 60
  SIGNALS EMIT "iv_rank_high", "EUR/USD", 30, ASSET("fx")   ' symbol no -> non consegnato
  SLEEP 120

  SIGNALS UNSUBSCRIBE
  SIGNALS PING
  PRINT "done"
END SUB
