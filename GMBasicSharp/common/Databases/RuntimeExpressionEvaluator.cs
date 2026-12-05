// FILE: Basic.Databases.Rdd.RuntimeExpressionEvaluator.cs
// Valutatore runtime di espressioni di filtro per ISAM SETFILTER/SPEED/scope ISAM.
// Delega interamente alla pipeline unificata Compiler -> P-Code -> PCodeVm interno
// (DbExprPCodeEvaluator, common/IlBackend/) — piena sintassi BASIC, non una whitelist ristretta.

namespace Basic.Databases.Rdd;

/// <summary>Valutatore runtime di espressioni filtro (SET FILTER/SORT TO/JOIN/COPY TO su
/// DBF/ISAM/SPEED, scope ISAM CopyTo/AppendFrom).</summary>
public static class RuntimeExpressionEvaluator
{
    /// <summary>Delegato per valutazione runtime di espressioni filtro.</summary>
    public delegate bool ExpressionEvaluator(string? expr, System.Collections.Generic.IReadOnlyDictionary<string, object?>? ctx);

    /// <summary>
    /// Hook di iniezione verso la pipeline unificata Compiler → P-Code → PCodeVm interno
    /// (DbExprPCodeEvaluator, common/IlBackend/) — questo progetto (Databases) è sotto IlBackend
    /// nel grafo delle dipendenze (IlBackend -> Databases, mai il contrario), quindi non può
    /// referenziare PCodeVm direttamente: serve un punto di iniezione, stesso pattern già usato
    /// per BSP (HttpService.GlobalBspPageHandler). IlBackend imposta questo delegate una volta
    /// (vedi DbFilterHookInit, [ModuleInitializer]) — sempre impostato quando questo backend è in
    /// uso, dato che il ModuleInitializer scatta al primo caricamento dell'assembly IlBackend.
    ///
    /// Non esiste (e non deve esistere) un fallback verso un parser C# ristretto: VM/C e C99 non
    /// possono MAI eseguire codice C# — nessun ponte fra i due mondi, per principio
    /// architetturale (vedi Architecture-Three-Backends.md). Se questo hook non è impostato, la
    /// causa è che l'IL Backend non è ancora caricato in questo processo (non che serva un
    /// fallback più debole): CreateEvaluator ritorna null (nessun filtro) e logga, non inventa
    /// un secondo motore di valutazione da mantenere in parallelo.
    /// </summary>
    public static Func<string, ExpressionEvaluator?>? PCodeEvaluatorFactory { get; set; }

    /// <summary>Crea un evaluator da una stringa di espressione filtro tramite la pipeline
    /// P-Code unificata. Null (nessun filtro, loggato) se l'hook non è impostato o l'espressione
    /// non è compilabile.</summary>
    public static ExpressionEvaluator? CreateEvaluator(string? expression)
    {
        if (string.IsNullOrWhiteSpace(expression))
            return null;

        if (PCodeEvaluatorFactory == null)
        {
            Console.Error.WriteLine(
                $"[RuntimeExpressionEvaluator] PCodeEvaluatorFactory non impostato (IL Backend non caricato in questo processo) — filtro ignorato: '{expression}'");
            return null;
        }

        return PCodeEvaluatorFactory(NormalizeQuotes(expression));
    }

    /// <summary>
    /// I filtri sono spesso scritti in forma SQL-style (<c>ID = 'A2'</c>), che era anche
    /// la sintassi del valutatore storico ("stringa tra apici"). In BASIC l'apice singolo
    /// apre un <b>commento</b>: passando il testo così com'è al compilatore, il letterale
    /// veniva mangiato e il filtro risultava sempre falso, in silenzio. Qui, SOLO per le
    /// espressioni di filtro, <c>'...'</c> diventa <c>"..."</c>: dentro, <c>''</c> è un
    /// apice e <c>"</c> viene raddoppiato. Un apice non chiuso sulla stessa riga resta un
    /// commento (semantica BASIC invariata).
    /// </summary>
    public static string NormalizeQuotes(string src)
    {
        if (src.IndexOf('\'') < 0) return src;

        var sb = new System.Text.StringBuilder(src.Length + 16);
        int i = 0;
        while (i < src.Length)
        {
            char ch = src[i];
            if (ch == '"')
            {
                sb.Append(ch);
                i++;
                while (i < src.Length)
                {
                    char c = src[i];
                    sb.Append(c);
                    if (c == '"')
                    {
                        if (i + 1 < src.Length && src[i + 1] == '"') { sb.Append(src[i + 1]); i += 2; continue; }
                        i++;
                        break;
                    }
                    i++;
                }
                continue;
            }
            if (ch == '\'')
            {
                int j = FindClosingQuote(src, i + 1);
                if (j < 0) { sb.Append(src, i, src.Length - i); break; }   // commento: invariato
                sb.Append('"');
                i++;
                while (i < j)
                {
                    if (src[i] == '\'') { sb.Append('\''); i += 2; }   // apice letterale, dentro "..." e' letterale
                    else if (src[i] == '"') { sb.Append("\"\""); i++; }
                    else sb.Append(src[i++]);
                }
                i = j + 1;
                sb.Append('"');
                continue;
            }
            sb.Append(ch);
            i++;
        }
        return sb.ToString();
    }

    private static int FindClosingQuote(string s, int from)
    {
        int j = from;
        while (j < s.Length && s[j] != '\n')
        {
            if (s[j] == '\'')
            {
                if (j + 1 < s.Length && s[j + 1] == '\'') { j += 2; continue; }
                return j;
            }
            j++;
        }
        return -1;
    }
}
