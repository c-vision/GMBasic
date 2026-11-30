// FILE: Compiler/Compiler.Layer.cs
// Compilazione del comando LAYER (P7 blocco 8) verso la VM/C: un syscall per operazione
// (LAYER_CREATE..LAYER_PALETTE), arità = numero di argomenti della forma. Il motore è
// gmb_layers_* del runtime C condiviso; qui si emette solo la chiamata (§0bis).
namespace Compiler;

public sealed partial class Compiler
{
    private static SysCall LayerSysCall(string sub) => sub switch
    {
        "CREATE" => SysCall.LAYER_CREATE,
        "FREE" => SysCall.LAYER_FREE,
        "PRIORITY" => SysCall.LAYER_PRIORITY,
        "CLEAR" => SysCall.LAYER_CLEAR,
        "SET" => SysCall.LAYER_SET,
        "GET" => SysCall.LAYER_GET,
        "BLIT" => SysCall.LAYER_BLIT,
        "PALETTE" => SysCall.LAYER_PALETTE,
        "BACKDROP" => SysCall.LAYER_BACKDROP,
        "RESET" => SysCall.LAYER_RESET,
        _ => SysCall.LAYER_BLIT
    };

    private void VisitLayerStatement(LayerStmt ls)
    {
        foreach (var a in ls.Args) VisitExpression(a);
        EmitByte((byte)OpCode.OP_SYSCALL);
        EmitSysCall(LayerSysCall(ls.Sub));
        EmitByte((byte)ls.Args.Length);
        // CREATE e GET lasciano un valore sullo stack: il target INTO lo consuma.
        if (ls.Into != null) AssignVariable(ls.Into, isLet: false);
    }
}
