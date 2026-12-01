// FILE: Compiler/Compiler.FormDecl.cs
// Compilazione del comando FORMDECL (P7 blocco 7, UI dichiarativa) verso la VM/C: un
// syscall per operazione (FORMDECL_LOAD/SET/PUT/CLEAR), arità = numero di argomenti
// della forma. Il motore è gmb_form_decl_* del runtime C condiviso; qui si emette solo
// la chiamata (§0bis).
namespace Compiler;

public sealed partial class Compiler
{
    private static SysCall FormDeclSysCall(string sub) => sub switch
    {
        "LOAD" => SysCall.FORMDECL_LOAD,
        "SET" => SysCall.FORMDECL_SET,
        "PUT" => SysCall.FORMDECL_PUT,
        "CLEAR" => SysCall.FORMDECL_CLEAR,
        _ => SysCall.FORMDECL_CLEAR
    };

    private void VisitFormDeclStatement(FormDeclStmt fs)
    {
        foreach (var a in fs.Args) VisitExpression(a);
        EmitByte((byte)OpCode.OP_SYSCALL);
        EmitSysCall(FormDeclSysCall(fs.Sub));
        EmitByte((byte)fs.Args.Length);
    }
}
