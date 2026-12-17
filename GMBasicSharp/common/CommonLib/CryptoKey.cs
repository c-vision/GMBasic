// FILE: CommonLib.CryptoKey.cs
// Chiave asimmetrica (PEM) del runtime C OpenSSL usata da CryptoUtils: il materiale e la
// validazione vivono nel C; qui restano solo il possesso della stringa PEM e i metadati.

namespace CommonLib;

public sealed class CryptoKey
{
    internal CryptoKey(string pem, bool isPrivate, int kind)
    {
        Pem = pem;
        IsPrivate = isPrivate;
        Kind = kind;
    }

    internal string Pem { get; }
    public bool IsPrivate { get; }
    /// <summary>1 = EC/ECDSA, 2 = RSA (dal parser OpenSSL).</summary>
    internal int Kind { get; }
}
