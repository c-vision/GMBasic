// FILE: CommonLib.Numerics.Simulation.cs
// SIMULATION: RNG deterministico (SplitMix64), TPE e ParticleFilter nel runtime C
// (`gmb_sim_*`, `gmb_sim_tpe_ctx`, `gmb_sim_particle_filter` via `gmb_analysis_flat`),
// stato e algoritmi unici condivisi con VM/C e C99Native. L'implementazione managed
// originale è archiviata in `deprecated/commonlib/numerics/Simulation.cs`.
namespace CommonLib;

public static partial class Numerics
{
    public static double SimSeed(double seed)
    {
        SimulationNative.Seed((ulong)seed);
        return 0.0;
    }

    public static double SimUniform() => SimulationNative.Uniform();

    public static double SimNormal() => SimulationNative.Normal();

    public static double SimExponential(double rate) => SimulationNative.Exponential(rate);

    public static double SimBernoulli(double p) => SimulationNative.Bernoulli(p);

    public static double SimBinomial(double nIn, double p) => SimulationNative.Binomial(nIn, p);

    public static double[] Tpe(Func<double[], double> f, double[] lo, double[] hi,
        int nIter, int nInit, double seed)
    {
        var d = lo.Length;
        if (!SimulationNative.TpeReady(f is not null, d, hi?.Length ?? 0, nIter, nInit))
            return Array.Empty<double>();
        return SimulationNative.Tpe(f!, lo, hi!, nIter, nInit, seed);
    }

    public static (double[] Mean, double[] Variance) ParticleFilter(double[] obs, double a,
        double q, double r, int nParticles, double seed)
    {
        var T = obs.Length;
        if (!SimulationNative.ParticleFilterReady(T, nParticles))
            return (Array.Empty<double>(), Array.Empty<double>());
        return SimulationNative.ParticleFilter(obs, a, q, r, nParticles, seed);
    }
}
