// FILE: tests/GMBASIC.IlBackend.Tests/WebEncodingCBackedTests.cs
// Verifica WebEncoding sui kernel C condivisi (gmb_runtime_core → gmb_encoding.c).
using Xunit;

namespace Basic.IlBackend.Tests;

public class WebEncodingCBackedTests
{
    [Fact]
    public void WebEncoding_Uses_C_Kernel()
    {
        Assert.Equal("&amp;&lt;&gt;&quot;&#39;", CommonLib.WebEncoding.CoreHtmlEncode("&<>\"'"));
        Assert.Equal("città", CommonLib.WebEncoding.CoreHtmlEncode("città"));
        Assert.Equal("", CommonLib.WebEncoding.CoreHtmlEncode(null!));

        Assert.Equal("a%20b%2Fc%3Fd%3D1%26%C3%A8", CommonLib.WebEncoding.CoreUrlEncode("a b/c?d=1&è"));
        Assert.Equal("AZaz09-._~", CommonLib.WebEncoding.CoreUrlEncode("AZaz09-._~"));
        Assert.Equal("", CommonLib.WebEncoding.CoreUrlEncode(null!));

        Assert.Equal("a\\\"b", CommonLib.WebEncoding.CoreJsEncode("a\"b"));
        Assert.Equal("a\\\\b", CommonLib.WebEncoding.CoreJsEncode("a\\b"));
        Assert.Equal("\\'", CommonLib.WebEncoding.CoreJsEncode("'"));
        Assert.Equal("\\n", CommonLib.WebEncoding.CoreJsEncode("\n"));
        Assert.Equal("\\u0001", CommonLib.WebEncoding.CoreJsEncode("\u0001"));
        Assert.Equal("\\u2028", CommonLib.WebEncoding.CoreJsEncode("\u2028"));
        Assert.Equal("\\u2029", CommonLib.WebEncoding.CoreJsEncode("\u2029"));
        Assert.Equal("é", CommonLib.WebEncoding.CoreJsEncode("é"));
        Assert.Equal("", CommonLib.WebEncoding.CoreJsEncode(null!));
    }
}
