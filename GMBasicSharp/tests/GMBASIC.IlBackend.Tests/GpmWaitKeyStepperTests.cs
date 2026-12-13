// Regression per Bugs/ILBackend-Gpm-Stepper-For-FrameChain-Hang.md: WAITKEY (e, scoperto
// dopo, anche INKEY var senza timeout) chiamavano IlRuntime.ReadKey()/Inkey() (spin-wait
// bloccante, Thread.Sleep) direttamente anche dentro uno stepper GPM, congelando l'INTERO
// thread del driver (nessun altro task/goroutine avanza) finché non arriva un tasto -- non
// erano riconosciuti come punti di blocco cooperativo da MayParkAnalysis.IsBlockPoint.
//
// La verifica END-TO-END affidabile per questi due statement (che richiedono una vera
// grafica "disponibile" per non prendere lo shortcut no-op) è tramite test_graphics_headless
// (SDL_VIDEODRIVER=dummy, vedi il bug doc §8) -- un doppio in-process di IGraphicsService con
// solo IsAvailable=true (senza una vera SdlGraphicsService dietro) fa sì che il percorso PRINT
// del programma generato (che instrada tramite IRuntimeHost.Console/PrintDispatch) smetta di
// scrivere sull'output catturato dal test, un artefatto del doppio finto, non del fix -- per
// questo qui restano solo i test che NON dipendono da "grafica disponibile" end-to-end.
using System.Reflection;
using Xunit;
using Basic.IlBackend;
using Basic.IlBackend.Gpm;
using Basic.Runtime;
using Basic.Runtime.Gpm;

namespace Basic.IlBackend.Tests;

file sealed class FakeAvailableGraphicsService : NullGraphicsService
{
    public override bool IsAvailable => true;
}

[Collection("GpmRuntimeState")]
public class GpmWaitKeyStepperTests
{
    [Fact]
    public void TwoForLoops_SharedCounter_FrameChainPlusNonFlat_ShouldFinish()
    {
        var source =
            "IMPORT CONCURRENCY\n" +
            "SUB ShowIntro(n AS LONG)\n" +
            "  PRINT \"INTRO\"; n\n" +
            "  SLEEP 10\n" +
            "  PRINT \"INTRO-END\"; n\n" +
            "END SUB\n" +
            "SUB TestNonFlat(cnt AS LONG)\n" +
            "  DIM k AS LONG = 0\n" +
            "  DO\n" +
            "    SLEEP 10\n" +
            "    k = k + 1\n" +
            "    IF k >= cnt THEN EXIT DO\n" +
            "  LOOP\n" +
            "  PRINT \"NONFLAT-DONE\"\n" +
            "END SUB\n" +
            "SUB Main()\n" +
            "  DIM A() AS LONG = {1, 2}\n" +
            "  DIM B() AS LONG = {1, 2}\n" +
            "  FOR I = 0 TO UBOUND(A)\n" +
            "    ShowIntro(A(I))\n" +
            "    TestNonFlat(A(I))\n" +
            "  NEXT I\n" +
            "  FOR I = 0 TO UBOUND(B)\n" +
            "    ShowIntro(B(I))\n" +
            "    TestNonFlat(B(I))\n" +
            "  NEXT I\n" +
            "  PRINT \"MAIN-DONE\"\n" +
            "END SUB\n";

        var output = RunCompiledSample(source, "ScratchTwoFor_");
        Assert.Contains("MAIN-DONE", output);
    }

    /// <summary>Park cooperativo (meccanismo, indipendente dalla console): IlWaitKeyAwait
    /// registra il task in IlRuntime.InkeyWaiters, QueueInkey lo sveglia e TryConsume prende il
    /// tasto. È la semantica che il sample PCodeGpmWaitKeyPark documenta su un TTY reale.</summary>
    [Fact]
    public void IlWaitKeyAwait_RegistersWaiter_ThenWakesOnQueueInkey()
    {
        IlRuntime.ResetProgramState();
        IlRuntime.SetCurrent(new Runtime.HeadlessRuntimeHost(new StringWriter(), new Runtime.RuntimeConfig(), new FakeAvailableGraphicsService()));
        var scheduler = new PCodeScheduler();
        var task = scheduler.CreateTask(0);
        task.Scheduler = scheduler;
        var frame = new IlActivationFrame { ProcedureId = 1, Locals = new object?[16] };

        // Park: il waiter è registrato, nessun tasto consumato.
        var op = new IlWaitKeyAwait(task);
        Assert.False(op.TryStart(task, frame));
        Assert.False(op.TryConsume(out _, out _));
        task.State = PCodeTaskState.Blocked;

        // Arriva un tasto: QueueInkey sveglia il waiter, il resume lo consuma.
        IlRuntime.QueueInkey("A");
        Assert.Equal(PCodeTaskState.Runnable, task.State);
        Assert.True(op.TryConsume(out var value, out var error));
        Assert.Null(error);
        Assert.Equal("A", value);
    }

    /// <summary>Tasto già in coda: WaitKeyStep lo consuma SUBITO, senza parcheggiare (nessun
    /// IlWaitKeyAwait su frame.Await) — è il caso dei MiniTest console con SENDKEY.</summary>
    [Fact]
    public void WaitKeyStep_PendingKey_ConsumedWithoutParking()
    {
        IlRuntime.ResetProgramState();
        IlRuntime.SetCurrent(new Runtime.HeadlessRuntimeHost(new StringWriter(), new Runtime.RuntimeConfig(), new NullGraphicsService()));
        var scheduler = new PCodeScheduler();
        var task = scheduler.CreateTask(0);
        task.Scheduler = scheduler;
        var frame = new IlActivationFrame { ProcedureId = 1, Locals = new object?[16] };

        IlRuntime.QueueInkey("A");
        var consumed = IlGpmRuntime.WaitKeyStep(task, frame, out var key);
        Assert.True(consumed);
        Assert.Equal("A", key);
        Assert.Null(frame.Await);
    }

    /// <summary>Nessuna sorgente di tasti (tastiera headless + stdin rediretto: runner/CI):
    /// WAITKEY esce SUBITO a EOF con "" come IL flat/VM-C/C99Native, senza registrare un
    /// waiter. Senza questo il run restava appeso per sempre su PCodeGpmWaitKeyPark (park senza
    /// scadenza, kind escluso dal watchdog). Su un TTY reale la sorgente esiste e il park resta
    /// (coperto dal sample), quindi il test si applica solo con stdin rediretto.</summary>
    [Fact]
    public void WaitKeyStep_NoKeySource_ReturnsEmptyWithoutParking()
    {
        IlRuntime.ResetProgramState();
        IlRuntime.SetCurrent(new Runtime.HeadlessRuntimeHost(new StringWriter(), new Runtime.RuntimeConfig(), new NullGraphicsService()));
        var scheduler = new PCodeScheduler();
        var task = scheduler.CreateTask(0);
        task.Scheduler = scheduler;
        var frame = new IlActivationFrame { ProcedureId = 1, Locals = new object?[16] };

        if (!Console.IsInputRedirected) return; // TTY reale: park, vedi sample GpmV2WaitKey

        var eof = IlGpmRuntime.WaitKeyStep(task, frame, out var key);
        Assert.True(eof);
        Assert.Equal("", key);
        Assert.Null(frame.Await);
    }

    private static string RunCompiledSample(string source, string prefix)
    {
        var tempDir = Path.Combine(Path.GetTempPath(), "gmbasic-scratch-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(tempDir);
        var sample = Path.Combine(tempDir, prefix + Guid.NewGuid().ToString("N") + ".bas");
        File.WriteAllText(sample, source);
        var program = Basic.Orchestrator.Compile(sample, null, false);
        var asmBuilder = IlProgramCompiler.CompileToAssembly(program, prefix + Guid.NewGuid().ToString("N"), out _);
        using var ms = new MemoryStream();
        asmBuilder.Save(ms);
        var assembly = Assembly.Load(ms.ToArray());
        var programType = assembly.GetType("GeneratedProgram")!;
        var main = programType.GetMethod("Main", BindingFlags.Public | BindingFlags.Static)!;

        var originalOut = Console.Out;
        var sw = new StringWriter();
        try
        {
            Console.SetOut(sw);
            IlRuntime.ResetProgramState();
            IlRuntime.SetCurrent(new Runtime.HeadlessRuntimeHost(Console.Out, new Runtime.RuntimeConfig()));
            var task = Task.Run(() => main.Invoke(null, null));
            Assert.True(task.Wait(TimeSpan.FromSeconds(15)), "driver TIMEOUT\n" + sw);
            task.GetAwaiter().GetResult();
        }
        finally
        {
            Console.SetOut(originalOut);
        }
        return sw.ToString();
    }
}
