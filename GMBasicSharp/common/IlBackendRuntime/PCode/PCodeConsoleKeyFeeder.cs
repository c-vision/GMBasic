// FILE: Basic.IlBackend.PCode.PCodeConsoleKeyFeeder.cs
// Lettore console → tastiera dell'host (gamba PCode).
//
// PROBLEMA CHIUSO: la PCodeVM gira sull'host headless, la cui tastiera
// (HeadlessKeyboardService) NON ha un lettore di console: la sua coda si riempie solo per
// iniezione (SENDKEY / QueueKey). Lanciata da un terminale vero, WAITKEY/GET (park su
// PCodeWaitKind.Input, kind che il watchdog ESCLUDE perché è un'attesa legittima
// dell'utente) restavano quindi appesi per sempre: nessun tasto poteva mai arrivare.
//
// È il gemello PCode di IlConsoleKeyFeeder, con due differenze volute:
//   • il sink è IKeyboardService.SendKey — la coda che i park di PCodeProcessor leggono
//     già (ReadKeyAsync), non una coda statica del runtime;
//   • la lettura è BLOCCANTE (Console.ReadKey(intercept: true)), non un poll di
//     Console.KeyAvailable: su Unix .NET disabilita ICANON solo DENTRO ReadKey, quindi
//     con il poll il tasto verrebbe consegnato solo dopo INVIO (terminale canonico).
//
// ATTIVAZIONE PIGRA (session + EnsureActive): il lettore parte solo quando un programma
// sta DAVVERO per parcheggiare su un tasto, non all'avvio della VM. Un run che non legge
// input (un server, un calcolo, il prompt di un host che esegue più programmi) non tocca
// la console: nessun tasto sottratto a chi la sta leggendo.
//
// Regole GPM (AGENTS §0ter): questo thread legge la console e fa SOLO enqueue — mai BASIC,
// mai handler. Il dispatch (ON KEY, finestra attiva) resta nel consumatore, come per
// SENDKEY: la coda è letta dai worker GPM.
//
// Solo con console REALE: con stdin rediretto (runner/CI) non parte nulla e vale l'uscita a
// EOF di PCodeProcessor.NoKeySource (parità con isatty(0)==0 delle gambe C).

namespace Basic.IlBackend.PCode;

/// <summary>Lettore console → IKeyboardService dell'host, attivato su richiesta dentro una
/// sessione di run (PCodeVm.Run). Le sessioni sono contate: i run annidati (BSP, macro EVAL,
/// sub-VM) non avviano lettori concorrenti sulla stessa console.</summary>
internal static class PCodeConsoleKeyFeeder
{
    private static readonly object Sync = new();
    private static CancellationTokenSource? _cts;
    private static int _sessions;

    /// <summary>Apre la sessione del run (una per PCodeVm.Run, anche annidato).</summary>
    public static void StartSession()
    {
        lock (Sync) { _sessions++; }
    }

    /// <summary>Chiude la sessione e, se era l'ultima, ferma il lettore. Nessun Join: il thread
    /// è bloccato in Console.ReadKey e se ne accorge al tasto successivo (è background, quindi
    /// non trattiene il processo all'uscita).</summary>
    public static void EndSession()
    {
        CancellationTokenSource? cts;
        lock (Sync)
        {
            if (_sessions > 0) _sessions--;
            if (_sessions > 0 || _cts is null) return;
            cts = _cts;
            _cts = null;
        }
        try { cts.Cancel(); } catch { /* già cancellato */ }
        // Nessun Dispose qui: lo fa ReadLoop nel finally, quando il thread esce davvero.
    }

    /// <summary>Attiva il lettore se serve: sessione aperta, console interattiva, tastiera
    /// senza un lettore proprio (headless). Idempotente — i park ripetuti dello stesso run,
    /// come il re-entry dopo ogni tasto, non creano altri thread.</summary>
    public static void EnsureActive(CommonLib.Keyboard.IKeyboardService keyboard)
    {
        if (keyboard is not CommonLib.Keyboard.HeadlessKeyboardService) return;
        try { if (Console.IsInputRedirected) return; }
        catch { return; }   // console non disponibile

        Thread thread;
        lock (Sync)
        {
            if (_sessions == 0 || _cts is not null) return;   // niente run in corso / già attivo
            var cts = new CancellationTokenSource();
            _cts = cts;
            thread = new Thread(() => ReadLoop(keyboard, cts))
            {
                // Background: una ReadKey bloccata quando nessun run è più attivo non deve
                // trattenere il processo all'uscita.
                IsBackground = true,
                Name = "pcode-console-keys",
            };
        }
        thread.Start();
    }

    private static void ReadLoop(CommonLib.Keyboard.IKeyboardService keyboard, CancellationTokenSource cts)
    {
        var token = cts.Token;
        try
        {
            while (!token.IsCancellationRequested)
            {
                ConsoleKeyInfo key;
                try { key = Console.ReadKey(intercept: true); }
                catch (InvalidOperationException) { return; }   // stdin non più una console
                catch (OperationCanceledException) { return; }
                catch { return; }

                lock (Sync)
                {
                    // Lettore SUPERATO (sessione chiusa mentre eravamo bloccati nella read):
                    // scarta il tasto ed esce, senza riempire la coda di un host che non sta
                    // più eseguendo il programma che aveva chiesto il tasto.
                    if (!ReferenceEquals(_cts, cts)) return;
                }
                if (token.IsCancellationRequested) return;

                if (Map(key) is { } ch)
                {
                    try { keyboard.SendKey(ch); } catch { /* host chiuso: ignora */ }
                }
            }
        }
        finally
        {
            try { cts.Dispose(); } catch { /* già disposto */ }
        }
    }

    /// <summary>ConsoleKeyInfo → il carattere che i park PCode consumano (KeyChar).
    /// Ctrl+C non arriva qui in un terminale vero: genera SIGINT, gestito dal
    /// PosixSignalRegistration di HeadlessKeyboardService (BreakRequested → abort).</summary>
    private static char? Map(ConsoleKeyInfo key) => key.Key switch
    {
        ConsoleKey.Enter => '\r',
        ConsoleKey.Escape => '\x1b',
        ConsoleKey.Backspace => '\b',
        ConsoleKey.Tab => '\t',
        _ => key.KeyChar != '\0' && !char.IsControl(key.KeyChar) ? key.KeyChar : null,
    };
}
