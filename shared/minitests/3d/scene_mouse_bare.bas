' scene_mouse_bare — lettura qualificata SENZA parentesi: `MOUSE.X` ≡ `MOUSE.X()`.
'
' Perché serve un MiniTest che importa SCENE. Una lettura qualificata senza parentesi
' (`MOUSE.X`) non ha la selezione (namespace, nome) che il ramo con parentesi fa, quindi il
' parser deve comunque riconoscere un GETTER del namespace e produrre una chiamata a 0
' argomenti — come la leggono IL/PCode/VM-C. Senza, il nome resta un riferimento nudo:
' `X` collide con la FUNCTION FFI che shared/include/scene.inc dichiara
' (`PUBLIC DECLARE FUNCTION X LIB "gmb_3d" ALIAS "gmb_scene_x"`) e la gamba C emetteva un
' valore-funzione `((gmb_fn_t){ .fn = gmb_user_X })` → `dx = MOUSE.X - lastmx` non
' compilava (invalid operands gmb_fn_t / gmb_double_t). È il codice di
' shared/samples/3d/Walk.bas (mouse-look), qui ridotto all'osso e deterministico:
' headless le letture valgono 0 su tutte le gambe, quindi il test non dipende dal device.
' EXPECT: mx= 0|my= 0|dx= 0|my2= 0
IMPORT SCENE
IMPORT MOUSE

SUB Main()
  SCENE RESET
  PRINT "mx="; MOUSE.X
  PRINT "my="; MOUSE.Y
  PRINT "dx="; MOUSE.X - MOUSE.Y
  PRINT "my2="; MOUSE.Y()
END SUB
