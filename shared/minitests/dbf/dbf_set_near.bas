' MiniTest DBF — SET NEAR / SET SOFTSEEK: posizionamento dopo un SEEK FALLITO.
' Default (NEAR OFF, Clipper): il record pointer va a EOF. Con NEAR ON (o SOFTSEEK ON)
' resta sul record PIU' VICINO (la chiave successiva), con FOUND sempre falso.
' EXPECT: off_eof=-1|off_found= 0|on_eof= 0|on_found= 0|on_rec= 2|on_nome=beta|off2_eof=-1|soft_eof= 0|soft_rec= 2
IMPORT DBF
IMPORT IO

TYPE TN
  Nome AS STRING * 10
END TYPE

SUB Main()
    DIM p AS STRING
    DIM ix AS STRING
    p = "/tmp/gmb_mt_near.dbf"
    ix = "/tmp/gmb_mt_near.ntx"
    KILL p
    KILL ix
    DBF CREATE p FROM TYPE TN
    DBF USE p ALIAS N EXCLUSIVE NEW
    DBF APPEND RECORD {Nome: "alfa"}
    DBF APPEND RECORD {Nome: "beta"}
    DBF APPEND RECORD {Nome: "gamma"}
    DBF INDEX ON Nome TO ix
    DBF SET ORDER TO 1
    ' Default: NEAR OFF -> un seek fallito lascia il record pointer a EOF.
    DBF SEEK "bb"
    PRINT "off_eof="; DBF.EOF()
    PRINT "off_found="; DBF.FOUND()
    ' NEAR ON -> record piu' vicino ("beta"), FOUND falso.
    DBF SET NEAR ON
    DBF SEEK "bb"
    PRINT "on_eof="; DBF.EOF()
    PRINT "on_found="; DBF.FOUND()
    PRINT "on_rec="; DBF.RECNO()
    PRINT "on_nome="; Nome
    ' Di nuovo OFF.
    DBF SET NEAR OFF
    DBF SEEK "bb"
    PRINT "off2_eof="; DBF.EOF()
    ' Alias FoxPro SOFTSEEK.
    DBF SET SOFTSEEK ON
    DBF SEEK "bb"
    PRINT "soft_eof="; DBF.EOF()
    PRINT "soft_rec="; DBF.RECNO()
    DBF CLOSE
    KILL p
    KILL ix
END SUB
