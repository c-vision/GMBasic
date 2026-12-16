// FILE: CommonLib.Http.HttpSecurity.cs
// Helper di sicurezza HTTP (header automatici + IP allow/block CIDR): delega al runtime C
// condiviso (gmb_http_security_header / gmb_http_ip_allowed in gmb_network.c).

using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace CommonLib.Http;

/// <summary>
/// Helper condivisi per la sicurezza del server HTTP (HTTP CONFIG):
/// - IP allow/block list con CIDR IPv4 (e IP singoli)
/// - header di sicurezza automatici (HSTS/CSP/X-Frame-Options/X-Content-Type-Options/…)
/// </summary>
public static class HttpSecurity
{
    /// <summary>Header di sicurezza applicati di default quando HTTP CONFIG .SecurityHeaders = TRUE.</summary>
    public static IReadOnlyDictionary<string, string> DefaultSecurityHeaders()
    {
        var headers = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        for (var i = 0; ; i++)
        {
            if (HttpNative.SecurityHeader(i, out var namePtr, out var valuePtr) == 0) break;
            var name = Marshal.PtrToStringUTF8(namePtr) ?? "";
            var value = Marshal.PtrToStringUTF8(valuePtr) ?? "";
            headers[name] = value;
        }
        return headers;
    }

    /// <summary>True se l'IP remoto è ammesso secondo le liste (configurate in HTTP CONFIG):
    /// lista allow non vuota → deve combaciare; lista block → mai combaciare. Le liste sono
    /// separate da virgola; elementi = IP singolo o CIDR IPv4 (es. 10.0.0.0/8).</summary>
    public static bool IpAllowed(string remoteIp, string allowedList, string blockedList)
        => HttpNative.IpAllowed(remoteIp ?? "", allowedList ?? "", blockedList ?? "") != 0;
}
