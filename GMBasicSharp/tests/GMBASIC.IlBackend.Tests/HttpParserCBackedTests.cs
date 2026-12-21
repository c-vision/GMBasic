// FILE: tests/GMBASIC.IlBackend.Tests/HttpParserCBackedTests.cs
// Verifica RequestParser e RequestBodyParser sul parser C condiviso (gmb_http_parse.c).
using System.Buffers;
using System.Text;
using System.Text.Json.Nodes;
using CommonLib.Http;
using Xunit;

namespace Basic.IlBackend.Tests;

public class HttpParserCBackedTests
{
    private static bool Feed(HttpRequestParser parser, ref ReadOnlySequence<byte> seq, string text)
    {
        var bytes = Encoding.UTF8.GetBytes(text);
        var next = new ReadOnlySequence<byte>(bytes);
        // accoda i byte al residuo già presente nel buffer del chiamante
        var merged = new byte[seq.Length + next.Length];
        seq.CopyTo(merged);
        next.CopyTo(merged.AsSpan((int)seq.Length));
        seq = new ReadOnlySequence<byte>(merged);
        return parser.Parse(ref seq);
    }

    [Fact]
    public void RequestParser_Uses_C_StateMachine()
    {
        using var parser = new HttpRequestParser();
        var seq = new ReadOnlySequence<byte>([]);
        Assert.False(Feed(parser, ref seq, "POST /submit?a=1&b=ciao%20tu HTTP/1.1\r\nHost: x\r\n"));

        Assert.False(Feed(parser, ref seq, "Content-Type: application/x-www-form-urlencoded\r\nContent-Length: 10\r\n\r\nna"));
        Assert.Equal(ParsingState.Body, parser.State);
        Assert.True(Feed(parser, ref seq, "me=Mario"));
        Assert.Equal(ParsingState.Complete, parser.State);

        var req = parser.GetCompletedRequest();
        Assert.Equal("POST", req.Method);
        Assert.Equal("/submit", req.Path);
        Assert.Equal("a=1&b=ciao%20tu", req.QueryString);
        Assert.Equal("1", req.Query["a"]?.ToString());
        Assert.Equal("ciao tu", req.Query["b"]?.ToString());
        Assert.Equal("x", req.Headers["Host"]?.ToString());
        Assert.Equal("application/x-www-form-urlencoded", req.Headers["Content-Type"]?.ToString());
        Assert.Equal("name=Mario", req.Body);
        Assert.Equal(Encoding.UTF8.GetBytes("name=Mario"), req.BodyBytes);
        Assert.Equal(ParsingState.RequestLine, parser.State);
        Assert.Equal(0, seq.Length);

        // keep-alive: una seconda richiesta nella stesso buffer resta disponibile
        var two = Encoding.ASCII.GetBytes(
            "GET /one HTTP/1.1\r\nHost: a\r\n\r\n" +
            "GET /two HTTP/1.1\r\nHost: b\r\n\r\n");
        var seq2 = new ReadOnlySequence<byte>(two);
        Assert.True(parser.Parse(ref seq2));
        var r1 = parser.GetCompletedRequest();
        Assert.Equal("/one", r1.Path);
        Assert.True(parser.Parse(ref seq2));
        var r2 = parser.GetCompletedRequest();
        Assert.Equal("/two", r2.Path);
        Assert.Equal("b", r2.Headers["Host"]?.ToString());
        Assert.Equal(0, seq2.Length);
    }

    [Fact]
    public void RequestParser_Marks_Malformed_Invalid()
    {
        using var parser = new HttpRequestParser();
        var bad = new ReadOnlySequence<byte>(Encoding.ASCII.GetBytes("GARBAGE\r\n\r\n"));
        Assert.False(parser.Parse(ref bad));
        Assert.Equal(ParsingState.Invalid, parser.State);
    }

    [Fact]
    public void RequestBodyParser_Uses_C_Form_And_Multipart()
    {
        Assert.Empty(RequestBodyParser.ParseFormData(""));
        Assert.Empty(RequestBodyParser.ParseFormData(null!));
        Assert.Empty(RequestBodyParser.ParseFormDictionary("", "a=1"));
        Assert.Empty(RequestBodyParser.ParseFormDictionary("application/x-www-form-urlencoded", ""));
        var form = RequestBodyParser.ParseFormData("nome=Mario+Rossi&email=mario%40test.com&flag&eta=42");
        Assert.Equal(3, form.Count);
        Assert.Equal("Mario Rossi", form["nome"]);
        Assert.Equal("mario@test.com", form["email"]);
        Assert.Equal("42", form["eta"]);
        Assert.False(form.ContainsKey("flag"));

        var dict = RequestBodyParser.ParseFormDictionary("application/x-www-form-urlencoded; charset=utf-8",
            "a=1&b=2");
        Assert.Equal("1", dict["a"]);
        Assert.Equal("2", dict["b"]);
        Assert.Empty(RequestBodyParser.ParseFormDictionary("application/json", "a=1"));
        Assert.Empty(RequestBodyParser.ParseFormDictionary(
            "application/json; x=application/x-www-form-urlencoded", "a=1"));
        Assert.Empty(RequestBodyParser.ParseFormDictionary(null, "a=1"));

        const string boundary = "----gmb-boundary";
        var body = new List<byte>();
        void Add(string s) => body.AddRange(Encoding.UTF8.GetBytes(s));
        Add("--" + boundary + "\r\n");
        Add("Content-Disposition: form-data; name=\"descrizione\"\r\n\r\n");
        Add("ciao mondo\r\n");
        Add("--" + boundary + "\r\n");
        Add("Content-Disposition: form-data; name=\"upload\"; filename=\"bin.dat\"\r\n");
        Add("Content-Type: application/octet-stream\r\n\r\n");
        body.AddRange([0x00, 0x01, 0x02, 0x7F, 0x80, 0xFF]);
        Add("\r\n--" + boundary + "--\r\n");

        var req = new HttpRequest
        {
            Headers = { ["Content-Type"] = "multipart/form-data; boundary=\"" + boundary + "\"" },
            BodyBytes = body.ToArray()
        };
        var posted = RequestBodyParser.ParseMultipartData(req);
        Assert.NotNull(posted);
        Assert.Single(posted!.FormFields);
        Assert.Equal("descrizione", posted.FormFields[0].Name);
        Assert.Equal("ciao mondo", posted.FormFields[0].Value);
        Assert.Single(posted.FileFields);
        var file = posted.FileFields[0];
        Assert.Equal("upload", file.Name);
        Assert.Equal("bin.dat", file.FileName);
        Assert.Equal("application/octet-stream", file.ContentType);
        Assert.Equal(new byte[] { 0x00, 0x01, 0x02, 0x7F, 0x80, 0xFF }, file.Data);

        Assert.Null(RequestBodyParser.ParseMultipartData(new HttpRequest
        {
            Headers = { ["Content-Type"] = "application/json" },
            BodyBytes = [1, 2, 3]
        }));
    }
}
