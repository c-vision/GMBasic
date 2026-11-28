// RETIRED (2026-11-28): STATS non è più registrato; la surface è FFI in stats.inc.
// FILE: Interpreter.StdLib.Stats.cs
// ReSharper disable InconsistentNaming
// ReSharper disable CheckNamespace

/* ==== GMB-STDLIB-AUDIT-BEGIN ====
 * FILE: Stats — namespace 'STATS'
 * 83 funzioni | 0 comandi | 0 tipi | 0 costanti
 *
 * FUNZIONI (83):
 *   Anova
 *   BernoulliPmf
 *   BetaCdf
 *   BetaPdf
 *   BetaPpf
 *   BinomialPmf
 *   Chi2
 *   Chi2Con
 *   ChiCdf
 *   ChiPdf
 *   ChiPpf
 *   ChiSquaredCdf
 *   ChiSquaredIsf
 *   ChiSquaredPdf
 *   ChiSquaredPpf
 *   Correlation
 *   Describe
 *   ExponentialCdf
 *   ExponentialIsf
 *   ExponentialPdf
 *   ExponentialPpf
 *   FCdf
 *   FIsf
 *   FPdf
 *   FPpf
 *   Fisher
 *   GammaCdf
 *   GammaIsf
 *   GammaPdf
 *   GammaPpf
 *   GeometricPmf
 *   HypergeometricPmf
 *   Iqr
 *   JarqueBera
 *   Ks
 *   Kurtosis
 *   KurtosisTest
 *   LinRegress
 *   LogisticPdf
 *   LogisticPpf
 *   LognormalCdf
 *   LognormalPdf
 *   LognormalPpf
 *   Mad
 *   MannWhitney
 *   Mean
 *   Median
 *   Mode
 *   Moment
 *   NegativeBinomialPmf
 *   NormalCdf
 *   NormalIsf
 *   NormalPdf
 *   NormalPpf
 *   NormalTest
 *   ParetoPdf
 *   ParetoPpf
 *   PearsonR
 *   Percentile
 *   PoissonPmf
 *   Shapiro
 *   SkewTest
 *   SkewedNormalPdf
 *   Skewness
 *   SpearmanR
 *   StdDev
 *   StudentTCdf
 *   StudentTIsf
 *   StudentTPdf
 *   StudentTPpf
 *   TTest
 *   TTestOneSample
 *   TTestPaired
 *   TriangularPdf
 *   TriangularPpf
 *   UniformPdf
 *   UniformPpf
 *   Variance
 *   WeibullCdf
 *   WeibullPdf
 *   WeibullPpf
 *   Wilcoxon
 *   ZTest
    ==== GMB-STDLIB-AUDIT-END ==== */


using System.Collections.Immutable;

namespace Basic;

public sealed partial class StdLib
{
    // ========================================================================
    // --- STATS NAMESPACE ---
    // ========================================================================

    /// <summary>
    /// Crea e registra tutte le definizioni per il namespace 'STATS' (Statistiche Descrittive e Distribuzioni).
    /// </summary>
    private void CreateStatsNamespace()
    {
        const string namespaceName = "STATS";
        var publicFlag = SymbolFlags.IsPublic;
        var noFlags = SymbolFlags.None;
        var arrayFlag = SymbolFlags.IsArray;

        var dataArrayParam = new Parameter(-1, T(TokenKind.Identifier, "data"), new ArrayType(new DoubleType()), arrayFlag, null, false);
        var dataArray2Param = new Parameter(-1, T(TokenKind.Identifier, "data2"), new ArrayType(new DoubleType()), arrayFlag, null, false);
        var xParam = new Parameter(-1, T(TokenKind.Identifier, "x"), new DoubleType(), noFlags, null, false);
        var pParam = new Parameter(-1, T(TokenKind.Identifier, "p"), new DoubleType(), noFlags, null, false);

        var procedures = new ProcedureDefinition[]
        {
            // Descrittive

            // Distribuzioni Continue

            // Inverse CDF (ppf) e ISF — quantili e valori critici (scipy.stats)

            // Distribuzioni Discrete
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TTest, "TTest"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.TTest, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TTestPaired, "TTestPaired"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.TTestPaired, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.TTestOneSample, "TTestOneSample"),
                [dataArrayParam, new Parameter(-1, T(TokenKind.Identifier, "mu"), new DoubleType(), noFlags, null, false)],
                new AnyType(), TokenKind.TTestOneSample, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsAnova, "Anova"),
                [new Parameter(-1, T(TokenKind.Identifier, "groups"), new ArrayType(new DoubleType()), arrayFlag, null, false)],
                new AnyType(), TokenKind.StatsAnova, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Chi2Test, "Chi2"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.Chi2Test, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.FisherExact, "Fisher"),
            [
                new Parameter(-1, T(TokenKind.Identifier, "a"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "b"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "c"), new IntegerType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "d"), new IntegerType(), noFlags, null, false)
            ], new AnyType(), TokenKind.FisherExact, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.ShapiroWilk, "Shapiro"),
                [dataArrayParam], new AnyType(), TokenKind.ShapiroWilk, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.NormalTest, "NormalTest"),
                [dataArrayParam], new AnyType(), TokenKind.NormalTest, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.ZTest, "ZTest"),
            [
                dataArrayParam,
                new Parameter(-1, T(TokenKind.Identifier, "mu"), new DoubleType(), noFlags, null, false),
                new Parameter(-1, T(TokenKind.Identifier, "sigma"), new DoubleType(), noFlags, null, false)
            ], new AnyType(), TokenKind.ZTest, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.KolmogorovSmirnov, "Ks"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.KolmogorovSmirnov,
                ExecutionKind: NativeExecutionKind.Pure),

            // --- scipy.stats P0: correlazione, test, Gamma, descrittive ---
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsKendallTau, "KendallTau"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsKendallTau),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsFTest, "FTest"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsFTest),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsKruskal, "Kruskal"),
                [new Parameter(-1, T(TokenKind.Identifier, "groups"), new ArrayType(new ArrayType(new DoubleType())), SymbolFlags.IsArray, null, false)],
                new AnyType(), TokenKind.StatsKruskal),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsPearsonR, "PearsonR"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsPearsonR,
                ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsSpearmanR, "SpearmanR"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsSpearmanR,
                ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsLinRegress, "LinRegress"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsLinRegress,
                ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsChi2Contingency, "Chi2Con"),
                [new Parameter(-1, T(TokenKind.Identifier, "table"), new ArrayType(dataArrayParam.DataType), arrayFlag, null, false)],
                new AnyType(), TokenKind.StatsChi2Contingency, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsMannWhitney, "MannWhitney"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsMannWhitney,
                ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsWilcoxon, "Wilcoxon"),
                [dataArrayParam, dataArray2Param], new AnyType(), TokenKind.StatsWilcoxon,
                ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsKurtosisTest, "KurtosisTest"),
                [dataArrayParam], new AnyType(), TokenKind.StatsKurtosisTest, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsJarqueBera, "JarqueBera"),
                [dataArrayParam], new AnyType(), TokenKind.StatsJarqueBera, ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsDescribe, "Describe"),
                [dataArrayParam], new AnyType(), TokenKind.StatsDescribe, ExecutionKind: NativeExecutionKind.Pure),
            // REGRESS: ex REGRESSION.Regress (namespace eliminato 2026-11-08). Regressione
            // lineare ONE-PASS (CommonLib.Numerics.LinearRegression) → {Slope, Intercept, R2}.
            // NON è un alias di LinRegress (scipy, due passate: R/PValue/Stderr; ~1 ULP di
            // differenza sull'intercetta).
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.Regress, "Regress"),
                [dataArrayParam, dataArray2Param], new RegressionResultType(), TokenKind.Regress,
                ExecutionKind: NativeExecutionKind.Pure),
            new NativeProcedureDefinition(-1, publicFlag, T(TokenKind.StatsSkewTest, "SkewTest"),
                [dataArrayParam], new AnyType(), TokenKind.StatsSkewTest, ExecutionKind: NativeExecutionKind.Pure)
        };
        
        var types = new Dictionary<string, DataType>(StringComparer.OrdinalIgnoreCase)
        {
            { "AnovaResult", new AnovaResultType() },
            { "RegressionResult", new RegressionResultType() }
        };
        RegisterBuiltinNamespace(namespaceName, procedures, types);
    }
}
