// FILE: CommonLib.Http.BspSessionManager.cs
// Wrapper dello store sessioni HTTP del runtime C condiviso (`gmb_http_session.c`):
// id/cookie/timeout/scadenza/snapshot vivono in C. Qui restano la cache degli oggetti
// JsonObject vivi e l'adapter ISessionPersistence (backend SQLite managed).

using System.Collections.Concurrent;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace CommonLib.Http;

/// <summary>Snapshot serializzabile di una sessione (persistenza esterna).</summary>
public readonly record struct SessionSnapshot(string DataJson, long LastAccessUtcTicks);

/// <summary>
/// Persistenza esterna delle sessioni (backend opzionali, 2026-09-02): memory è il default
/// dentro <see cref="BspSessionManager"/>; un'implementazione SQLite (RDD-SQL, sempre presente)
/// vive in BRT. Il gestore fa snapshot periodici + salvataggio su create/destroy/cleanup.
/// </summary>
public interface ISessionPersistence
{
    IReadOnlyDictionary<string, SessionSnapshot> Load();
    void Save(IReadOnlyDictionary<string, SessionSnapshot> all);
}

/// <summary>
/// Gestore sessioni per BASIC Scripting Pages. Basato su cookie GMBSESSION con ID random.
/// Il ciclo di vita (id/cookie/timeout/pulizia/snapshot) è nel runtime C condiviso; qui restano
/// i JsonObject vivi e la persistenza managed.
/// </summary>
public sealed class BspSessionManager : IDisposable
{
    private readonly ConcurrentDictionary<string, SessionEntry> _sessions = new();
    private readonly TimeSpan _timeout;
    private readonly Timer _cleanupTimer;
    private readonly ISessionPersistence? _persistence;
    private readonly Timer? _persistTimer;
    private readonly object _persistLock = new();
    private IntPtr _store;
    private int _disposed;

    public BspSessionManager(TimeSpan? timeout = null, ISessionPersistence? persistence = null)
    {
        _timeout = timeout ?? TimeSpan.FromMinutes(30);
        _persistence = persistence;
        _store = SessionStoreNative.New((long)_timeout.TotalMilliseconds);
        if (_store == IntPtr.Zero)
            throw new InvalidOperationException("Session store: allocazione C fallita");
        _cleanupTimer = new Timer(CleanupExpired, null, TimeSpan.FromMinutes(5), TimeSpan.FromMinutes(5));
        if (_persistence != null)
        {
            LoadPersisted();
            _persistTimer = new Timer(_ => Persist(), null, TimeSpan.FromSeconds(2), TimeSpan.FromSeconds(2));
        }
    }

    public void Dispose()
    {
        if (Interlocked.Exchange(ref _disposed, 1) != 0) return;
        try { _cleanupTimer.Dispose(); } catch { }
        try { _persistTimer?.Dispose(); } catch { }
        Persist();
        var h = _store;
        _store = IntPtr.Zero;
        if (h != IntPtr.Zero) SessionStoreNative.Free(h);
    }

    /// <summary>Scrive subito lo snapshot su persistenza (se configurata) — utile nei test.</summary>
    public void Flush() => Persist();

    private void LoadPersisted()
    {
        if (_persistence == null || _store == IntPtr.Zero) return;
        try
        {
            foreach (var kv in _persistence.Load())
            {
                try
                {
                    var node = JsonNode.Parse(kv.Value.DataJson);
                    var data = node as JsonObject ?? new JsonObject();
                    var last = DateTime.FromFileTimeUtc(kv.Value.LastAccessUtcTicks);
                    var lastMs = new DateTimeOffset(last).ToUnixTimeMilliseconds();
                    if (SessionStoreNative.Load(_store, kv.Key, lastMs) != 0)
                        _sessions[kv.Key] = new SessionEntry(data, last);
                }
                catch { /* sessione corrotta: ignorata */ }
            }
        }
        catch { /* file non leggibile: si parte vuoti */ }
    }

    private void Persist()
    {
        var p = _persistence;
        var h = _store;
        if (p == null || h == IntPtr.Zero) return;
        try
        {
            var snap = new Dictionary<string, SessionSnapshot>(StringComparer.Ordinal);
            var rc = SessionStoreNative.Snapshot(h, out var idsPtr, out var lastPtr, out var n);
            if (rc <= 0 || idsPtr == IntPtr.Zero) return;
            try
            {
                for (var i = 0; i < n; i++)
                {
                    var idPtr = Marshal.ReadIntPtr(idsPtr, i * IntPtr.Size);
                    var id = idPtr == IntPtr.Zero ? "" : Marshal.PtrToStringUTF8(idPtr) ?? "";
                    if (!_sessions.TryGetValue(id, out var entry)) continue;
                    string json;
                    lock (entry.Sync) { json = entry.Data.ToJsonString(); }
                    var lastMs = Marshal.ReadInt64(lastPtr, i * 8);
                    var last = DateTimeOffset.FromUnixTimeMilliseconds(lastMs).UtcDateTime;
                    snap[id] = new SessionSnapshot(json, last.ToFileTimeUtc());
                }
            }
            finally
            {
                SessionStoreNative.SnapshotFree(idsPtr, lastPtr, n);
            }
            lock (_persistLock) { p.Save(snap); }
        }
        catch { /* persistenza best-effort */ }
    }

    /// <summary>Crea una nuova sessione e restituisce il cookie da inviare al client.</summary>
    public (string SessionId, string CookieValue) CreateSession()
    {
        var h = _store;
        if (h == IntPtr.Zero) throw new ObjectDisposedException(nameof(BspSessionManager));
        var idBuf = new byte[33];
        var cookieBuf = new byte[128];
        if (SessionStoreNative.Create(h, idBuf, cookieBuf) == 0)
            throw new InvalidOperationException("Session store: creazione sessione C fallita");
        var id = DecodeCString(idBuf, 33);
        var cookie = DecodeCString(cookieBuf, 128);
        _sessions[id] = new SessionEntry(new JsonObject(), DateTime.UtcNow);
        Persist();
        return (id, cookie);
    }

    /// <summary>Recupera i dati di una sessione esistente, o null se scaduta/inesistente.</summary>
    public JsonObject? GetSession(string sessionId)
    {
        var h = _store;
        if (h == IntPtr.Zero) return null;
        if (SessionStoreNative.Get(h, sessionId) == 0)
        {
            _sessions.TryRemove(sessionId, out _);
            return null;
        }
        if (_sessions.TryGetValue(sessionId, out var entry)) return entry.Data;
        var created = new SessionEntry(new JsonObject(), DateTime.UtcNow);
        _sessions[sessionId] = created;
        return created.Data;
    }

    /// <summary>Ottiene o crea una sessione dal cookie di richiesta.</summary>
    public (string SessionId, string? SetCookie, JsonObject Data) GetOrCreate(string? cookieHeader)
    {
        var h = _store;
        if (h == IntPtr.Zero) throw new ObjectDisposedException(nameof(BspSessionManager));
        var idBuf = new byte[33];
        var cookieBuf = new byte[128];
        if (SessionStoreNative.GetOrCreate(h, cookieHeader, idBuf, cookieBuf, out var created) == 0)
            throw new InvalidOperationException("Session store: get_or_create C fallito");
        var id = DecodeCString(idBuf, 33);
        if (created != 0)
            _sessions[id] = new SessionEntry(new JsonObject(), DateTime.UtcNow);
        if (!_sessions.TryGetValue(id, out var entry))
        {
            entry = new SessionEntry(new JsonObject(), DateTime.UtcNow);
            _sessions[id] = entry;
        }
        var cookie = created != 0 ? DecodeCString(cookieBuf, 128) : null;
        return (id, cookie, entry.Data);
    }

    /// <summary>Cancella una sessione (logout).</summary>
    public void Destroy(string sessionId)
    {
        var h = _store;
        if (h == IntPtr.Zero) return;
        if (SessionStoreNative.Destroy(h, sessionId) != 0)
        {
            _sessions.TryRemove(sessionId, out _);
            Persist();
        }
    }

    /// <summary>Numero di sessioni attive.</summary>
    public int Count
    {
        get
        {
            var h = _store;
            return h == IntPtr.Zero ? 0 : SessionStoreNative.Count(h);
        }
    }

    private void CleanupExpired(object? state)
    {
        var h = _store;
        if (h == IntPtr.Zero) return;
        var removed = SessionStoreNative.CleanupRemoved(h, out var idsPtr, out var n);
        try
        {
            if (removed <= 0) return;
            for (var i = 0; i < n; i++)
            {
                var p = Marshal.ReadIntPtr(idsPtr, i * IntPtr.Size);
                if (p == IntPtr.Zero) continue;
                var id = Marshal.PtrToStringUTF8(p) ?? "";
                if (id.Length > 0) _sessions.TryRemove(id, out _);
            }
        }
        finally
        {
            if (idsPtr != IntPtr.Zero) SessionStoreNative.CleanupFree(idsPtr, n);
        }
        Persist();
    }

    private static string DecodeCString(byte[] buf, int cap)
    {
        var n = Array.IndexOf(buf, (byte)0);
        if (n < 0) n = cap;
        return n <= 0 ? string.Empty : Encoding.UTF8.GetString(buf, 0, n);
    }

    internal sealed class SessionEntry
    {
        public JsonObject Data { get; }
        public object Sync { get; } = new();
        public DateTime Created { get; }

        public SessionEntry(JsonObject data, DateTime created)
        {
            Data = data;
            Created = created;
        }
    }
}
