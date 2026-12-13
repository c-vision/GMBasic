// FILE: Basic.Databases.Rdd.DelimitedTextDriver.cs
// Base comune per CSV/DELIM: file testo delimitato con quoting RFC 4180.
// Storage, parse/write-back, ordine e SEEK sono nel motore C (`gmb_rdd_*`, driver CSV
// con separatore/header configurabili); questa classe è l'adattatore IDatabaseDriver.

namespace Basic.Databases.Rdd;

public abstract class DelimitedTextDriver : NativeRddDriver
{
    protected string _separator = ",";
    protected bool _hasHeader = true;

    protected string Separator => _separator;
    protected bool HasHeader => _hasHeader;

    protected override string NativeName => "CSV";
    protected override bool UseNativeDelim => true;
    protected override string NativeSeparator => _separator;
    protected override bool NativeHasHeader => _hasHeader;
    protected override bool IsTextDriver => true;
}
