// FILE: Compiler/Compiler.TextScreen.cs
// Compilazione del comando TEXTSCREEN (P7 blocco 4) verso la VM/C: un syscall per
// operazione (TEXTSCREEN_ON … TEXTSCREEN_RENDER), arità = numero di argomenti della forma.
// Il motore è gmb_gfx_textscreen_* del runtime C condiviso; qui si emette solo la chiamata
// (§0bis). WRITE porta una stringa sullo stack, le altre forme solo numeri.
namespace Compiler;

public sealed partial class Compiler
{
    private static SysCall TextScreenSysCall(string sub) => sub switch
    {
        "ON" => SysCall.TEXTSCREEN_ON,
        "OFF" => SysCall.TEXTSCREEN_OFF,
        "CLEAR" => SysCall.TEXTSCREEN_CLEAR,
        "PEN" => SysCall.TEXTSCREEN_PEN,
        "LOCATE" => SysCall.TEXTSCREEN_LOCATE,
        "WRITE" => SysCall.TEXTSCREEN_WRITE,
        "SCROLL" => SysCall.TEXTSCREEN_SCROLL,
        "RENDER" => SysCall.TEXTSCREEN_RENDER,
        _ => SysCall.TEXTSCREEN_ON
    };

    private void VisitTextScreenStatement(TextScreenStmt ts)
    {
        foreach (var a in ts.Args) VisitExpression(a);
        EmitByte((byte)OpCode.OP_SYSCALL);
        EmitSysCall(TextScreenSysCall(ts.Sub));
        EmitByte((byte)ts.Args.Length);
    }
}
