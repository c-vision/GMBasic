' MiniTest TYPES — il literal-imbuing non deve timbrare i letterali con il tipo di DESTINAZIONE.
'
' `DIM W() AS BYTE : W(0) = V MOD 256` falliva al COMPILE ("Overflow: il valore 256 non
' rientra nell'intervallo del tipo di destinazione [0, 255]"): il linker propagava l'ExpectedType
' (BYTE) a TUTTI i figli dell'espressione binaria, quindi `256` diventava CBYTE(256) — anche se il
' RISULTATO (192) sta benissimo in BYTE. Ora il contesto passa agli operandi solo se serve
' (letterale che rientra nel tipo atteso, letterale decimale, divisione `/`); altrimenti la
' conversione avviene sul risultato. L'overflow della scrittura diretta (`b = 300`) resta un
' errore di compilazione (non testabile qui: è un errore, non un valore).
'
' EXPECT: r192= 192|b255= 255|mod2= 1|half= 0.5|muldec= 1.5|idiv= 3
SUB Main()
  ' (1) MOD su BYTE: il letterale 256 NON deve essere convertito a BYTE
  DIM W(2) AS BYTE
  DIM V AS LONG
  V = 57536
  W(0) = V MOD 256
  PRINT "r192="; W(0)

  ' (2) addizione di letterali il cui RISULTATO rientra in BYTE (200+55 = 255)
  DIM B AS BYTE
  B = 200 + 55
  PRINT "b255="; B

  ' (3) aritmetica intera esatta: il letterale che rientra mantiene il tipo intero
  DIM X AS LONG
  X = 5 MOD 2
  PRINT "mod2="; X

  ' (4) divisione `/` sui letterali: resta float (0.5), non troncata a intero
  DIM S AS SINGLE
  S = 1 / 2
  PRINT "half="; S

  ' (5) letterale decimale in una moltiplicazione
  PRINT "muldec="; 3 * 0.5

  ' (6) divisione intera `\`
  DIM Q AS INTEGER
  Q = 7 \ 2
  PRINT "idiv="; Q
END SUB
