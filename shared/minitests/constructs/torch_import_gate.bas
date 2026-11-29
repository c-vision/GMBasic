' TORCH non è un namespace di default: `TORCH.*` richiede `IMPORT TORCH`.
' TORCH è il binding a un runtime esterno opzionale (libtorch), non parte del linguaggio
' di base: senza import la chiamata qualificata NON deve compilare (stessa regola di
' WORLD/CLOCK/SCENE e del comando VECTOR). 113/113 file che usano TORCH hanno già l'import.
' EXPECT: COMPILE ERROR: namespace non importato

SUB Main()
    PRINT TORCH.AVAILABLE()
END SUB
