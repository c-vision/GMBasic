// FILE: tests/GMBASIC.IlBackend.Tests/NumericsCBackedTests.cs
// Verifica i kernel di CommonLib.Numerics portati sul runtime C via gmb_analysis_flat /
// gmb_matrix_flat: Math scalare, Bo/gambler/ATE, Boost, RNG di Simulation, integrazione/ODE
// e algebra lineare.
using MathNet.Numerics.LinearAlgebra.Double;
using Xunit;

namespace Basic.IlBackend.Tests;

public class NumericsCBackedTests
{
    private static void AssertClose(double expected, double actual, double tol = 1e-12)
        => Assert.True(Math.Abs(expected - actual) <= tol, $"atteso {expected}, ottenuto {actual}");

    [Fact]
    public void Math_Scalar_Kernels_Match_Formulas()
    {
        AssertClose(3.0, CommonLib.Numerics.Sqr(9.0));
        var sqrErr = Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Sqr(-1.0));
        Assert.Contains("L'argomento di SQR non può essere negativo.", sqrErr.Message);
        var asinErr = Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Asin(2.0));
        Assert.Contains("L'argomento di ASIN deve essere tra -1 e 1.", asinErr.Message);
        var acosErr = Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Acos(2.0));
        Assert.Contains("L'argomento di ACOS deve essere tra -1 e 1.", acosErr.Message);
        AssertClose(-3.0, CommonLib.Numerics.Fix(-3.9));
        AssertClose(5.0, CommonLib.Numerics.Hypot(3.0, 4.0));
        AssertClose(5.0, CommonLib.Numerics.Dist2d(0, 0, 3, 4));
        AssertClose(Math.Sqrt(3.0), CommonLib.Numerics.Dist3d(0, 0, 0, 1, 1, 1));
        AssertClose(5.0, CommonLib.Numerics.PolarX(5.0, 0.0));
        AssertClose(5.0, CommonLib.Numerics.PolarY(5.0, 90.0));
        AssertClose(45.0, CommonLib.Numerics.Angle2d(0, 0, 1, 1));
        AssertClose(60.0, CommonLib.Numerics.Perm(5, 3));
        Assert.Equal(1.0, CommonLib.Numerics.Perm(5, 0));
        Assert.True(double.IsPositiveInfinity(CommonLib.Numerics.Perm(171, 0)));
        AssertClose(10.0, CommonLib.Numerics.Comb(5, 2));
        Assert.Equal(1.0, CommonLib.Numerics.Comb(5, 0));
        Assert.Equal(1.0, CommonLib.Numerics.Comb(5, 5));
        Assert.Equal(1UL, CommonLib.Numerics.Factorial(0));
        Assert.Equal(3628800UL, CommonLib.Numerics.Factorial(10));
        var factOverflow = Assert.Throws<OverflowException>(() => CommonLib.Numerics.Factorial(21));
        Assert.Contains("Overflow: l'argomento massimo è 20.", factOverflow.Message);
        var permErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Perm(2, 3));
        Assert.Contains("Argomenti non validi: n, k devono essere non negativi e k <= n.", permErr.Message);
        Assert.True(CommonLib.Numerics.IsNumeric("123.45"));
        Assert.True(CommonLib.Numerics.IsNumeric(" -1e3 "));
        Assert.True(CommonLib.Numerics.IsNumeric(42));
        Assert.False(CommonLib.Numerics.IsNumeric("0x1F"));
        Assert.False(CommonLib.Numerics.IsNumeric("inf"));
        Assert.False(CommonLib.Numerics.IsNumeric("nan"));
        Assert.False(CommonLib.Numerics.IsNumeric(" "));
        Assert.False(CommonLib.Numerics.IsNumeric("abc"));
        Assert.False(CommonLib.Numerics.IsNumeric(null));
    }

    [Fact]
    public void Bo_Gambler_Ate_Use_C_Kernels()
    {
        // EI con sd=0: max(mu-best-xi, 0); PI con sd=0: indicatore.
        AssertClose(0.5, CommonLib.Numerics.BoEi(1.5, 0.0, 1.0, 0.0));
        AssertClose(0.0, CommonLib.Numerics.BoPi(0.5, 0.0, 1.0, 0.0));
        AssertClose(1.0, CommonLib.Numerics.BoPi(1.5, 0.0, 1.0, 0.0));
        AssertClose(1.0 + 2.0 * 0.5, CommonLib.Numerics.BoUcb(1.0, 2.0, 0.5));
        AssertClose(0.5, CommonLib.Numerics.GamblerRuinProb(5, 10, 0.5));
        AssertClose(25.0, CommonLib.Numerics.GamblerRuinDuration(5, 10, 0.5));
        Assert.True(double.IsNaN(CommonLib.Numerics.GamblerRuinProb(5, 10, 1.5)));

        // ATE IPW: t=[1,0], y=[10,0], ps=[0.5,0.5] → (10/0.5 - 0/0.5)/2 = 10.
        AssertClose(10.0, CommonLib.Numerics.AteIpw([1.0, 0.0], [10.0, 0.0], [0.5, 0.5]));
        // ATE matching: coppia (t=1,y=10) con (t=0,y=0) → att=10, atc=10, media 10.
        AssertClose(10.0, CommonLib.Numerics.AteMatching([1.0, 0.0], [10.0, 0.0], [0.2, 0.8]));
        // Policy min-lunghezza nel C: usa solo i primi n = min(len t, y, ps).
        AssertClose(20.0, CommonLib.Numerics.AteIpw([1.0, 0.0], [10.0, 0.0], [0.5]));
    }

    [Fact]
    public void Boost_Train_Predict_Score_On_Linear_Signal()
    {
        var X = new double[20][];
        var y = new double[20];
        for (var i = 0; i < 20; i++)
        {
            X[i] = [i * 0.1];
            y[i] = 2.0 * X[i][0] + 1.0;
        }
        var model = CommonLib.Numerics.BoostFit(X, y, 0, 10, 0.2, 2);
        Assert.True(model.Length >= 4);
        Assert.True(CommonLib.Numerics.BoostPredict(model, [1.5]) > 2.0);
        Assert.True(CommonLib.Numerics.BoostScore(model, X, y) > 0.9);
        Assert.Empty(CommonLib.Numerics.BoostFit(X, y, 99, 10, 0.1, 2));

        // Guardie/parametri di default sono nel kernel C.
        var (boIndex, boValue) = CommonLib.Numerics.BoNext([1.0], [1.0], [1.0], 1.0, 0.0, 1.0);
        Assert.Equal(-1, boIndex);
        Assert.True(double.IsNaN(boValue));
        Assert.True(double.IsNaN(CommonLib.Numerics.AteIpw([], [], [])));
        Assert.True(double.IsNaN(CommonLib.Numerics.AteMatching([1.0], [2.0], [0.5])));
        var lrDefault = CommonLib.Numerics.BoostFit(X, y, 0, 3, 0.0, 2);
        Assert.Equal(CommonLib.Numerics.BoostFit(X, y, 0, 3, 0.1, 2), lrDefault);
        Assert.True(double.IsNaN(CommonLib.Numerics.BoostPredict([], [1.0])));
        Assert.True(double.IsNaN(CommonLib.Numerics.BoostPredict(model, [])));
        Assert.True(double.IsNaN(CommonLib.Numerics.BoostScore([], X, y)));
        Assert.True(double.IsNaN(CommonLib.Numerics.BoostScore(model, [], [])));
    }

    [Fact]
    public void Simulation_Rng_And_Callback_Orchestration()
    {
        CommonLib.Numerics.SimSeed(12345);
        var a1 = CommonLib.Numerics.SimUniform();
        var a2 = CommonLib.Numerics.SimNormal();
        CommonLib.Numerics.SimSeed(12345);
        AssertClose(a1, CommonLib.Numerics.SimUniform());
        AssertClose(a2, CommonLib.Numerics.SimNormal());
        CommonLib.Numerics.SimSeed(999);
        Assert.NotEqual(a1, CommonLib.Numerics.SimUniform());
        Assert.True(double.IsNaN(CommonLib.Numerics.SimExponential(0)));
        CommonLib.Numerics.SimSeed(7);
        var b = CommonLib.Numerics.SimBinomial(10, 0.5);
        Assert.InRange(b, 0.0, 10.0);

        // ParticleFilter/Tpe orchestrano sopra lo stesso RNG C.
        var obs = new[] { 1.0, 1.2, 0.9, 1.1, 1.0 };
        var pf = CommonLib.Numerics.ParticleFilter(obs, 0.9, 0.1, 0.1, 50, 12345);
        Assert.Equal(obs.Length, pf.Mean.Length);
        Assert.Equal(obs.Length, pf.Variance.Length);
        Assert.All(pf.Mean, v => Assert.True(double.IsFinite(v)));
        var tpe = CommonLib.Numerics.Tpe(x => (x[0] - 0.5) * (x[0] - 0.5), [0.0], [1.0], 5, 4, 1.0);
        Assert.Equal(2, tpe.Length);
        Assert.True(double.IsFinite(tpe[1]));
        // Guardie di dominio nel C (ready): dimensioni/iterazioni/N non valide → risultato vuoto.
        Assert.Empty(CommonLib.Numerics.Tpe(x => x[0], [], [], 5, 4, 1.0));
        Assert.Empty(CommonLib.Numerics.Tpe(x => x[0], [0.0], [1.0], 0, 4, 1.0));
        Assert.Empty(CommonLib.Numerics.Tpe(x => x[0], [0.0], [1.0], 5, 1, 1.0));
        var pfBad = CommonLib.Numerics.ParticleFilter([], 0.9, 0.1, 0.1, 50, 1);
        Assert.Empty(pfBad.Mean);
        var pfBadN = CommonLib.Numerics.ParticleFilter(obs, 0.9, 0.1, 0.1, 1, 1);
        Assert.Empty(pfBadN.Mean);
        Assert.Empty(pfBadN.Variance);
    }

    [Fact]
    public void Integrate_Callbacks_And_Tolerance_Use_C_Kernel()
    {
        AssertClose(1.0 / 3.0, CommonLib.Numerics.IntegrateQuad(x => x * x, 0, 1, 1e-15), 1e-12);
        Assert.True(CommonLib.Numerics.IntegrateQuadError(x => x * x, 0, 1) >= 0);
        Assert.Throws<InvalidOperationException>(() =>
            CommonLib.Numerics.IntegrateQuad(_ => throw new InvalidOperationException("boom"), 0, 1));
        Assert.Throws<InvalidOperationException>(() =>
            CommonLib.Numerics.IntegrateSimpson(_ => throw new InvalidOperationException("boom"), 0, 1));
        Assert.Throws<InvalidOperationException>(() =>
            CommonLib.Numerics.SolveOde((_, _) => throw new InvalidOperationException("boom"), 1, 0, 1, 4));
        Assert.Throws<InvalidOperationException>(() =>
            CommonLib.Numerics.SolveIvpk45((_, _) => throw new InvalidOperationException("boom"), [1.0], 0, 1));
        // Policy ODE nel C: t0==t1 → [y0] senza callback; steps<1 → clamp a 1.
        Assert.Equal([2.0], CommonLib.Numerics.SolveOde(
            (_, _) => throw new InvalidOperationException("non deve essere chiamato"), 2.0, 1.0, 1.0, 10));
        Assert.Equal([1.0, 1.0], CommonLib.Numerics.SolveOde((_, _) => 0.0, 1.0, 0.0, 1.0, 0));
    }

    [Fact]
    public void LinAlg_Kernels_Use_C_Runtime()
    {
        var a = DenseMatrix.OfArray(new double[,] { { 4, 1 }, { 1, 3 } });
        AssertClose(11, CommonLib.Numerics.MatrixDeterminant(a));
        Assert.Equal(2, CommonLib.Numerics.MatrixRank(a));
        AssertClose(7, CommonLib.Numerics.MatrixTrace(a));
        AssertClose((7 + Math.Sqrt(5)) / 2, CommonLib.Numerics.MatrixNorm(a), 1e-9);

        var pinv = CommonLib.Numerics.PseudoInverse(a);
        var ident = a * pinv;
        AssertClose(1, ident[0, 0], 1e-9);
        AssertClose(0, ident[0, 1], 1e-9);
        AssertClose(1, ident[1, 1], 1e-9);

        var singular = DenseMatrix.OfArray(new double[,] { { 1, 2 }, { 2, 4 } });
        var ns = CommonLib.Numerics.NullSpace(singular);
        Assert.Equal(1, ns.ColumnCount);
        AssertClose(1, ns.Column(0).L2Norm(), 1e-9);
        var prod = singular * ns;
        AssertClose(0, prod[0, 0], 1e-9);
        AssertClose(0, prod[1, 0], 1e-9);

        var kron = CommonLib.Numerics.Kronecker(a, DenseMatrix.CreateIdentity(2));
        Assert.Equal(4, kron.RowCount);
        AssertClose(4, kron[0, 0]);
        AssertClose(3, kron[3, 3]);

        var bd = CommonLib.Numerics.BlockDiag(a, a);
        Assert.Equal(4, bd.RowCount);
        AssertClose(4, bd[0, 0]);
        AssertClose(4, bd[2, 2]);
        AssertClose(0, bd[0, 2]);
        AssertClose(0, bd[2, 0]);

        var b = DenseVector.OfArray(new double[] { 5, 4 });
        var x = CommonLib.Numerics.LuSolve(a, b);
        var ax = a * x;
        AssertClose(5, ax[0], 1e-9);
        AssertClose(4, ax[1], 1e-9);
        AssertClose(32, CommonLib.Numerics.VectorDotProduct(
            DenseVector.OfArray(new double[] { 1, 2, 3 }), DenseVector.OfArray(new double[] { 4, 5, 6 })));
        AssertClose(5, CommonLib.Numerics.VectorNorm(DenseVector.OfArray(new double[] { 3, 4 })));
    }

    [Fact]
    public void Simulation_Tpe_ParticleFilter_BoNext_Use_C_Kernels()
    {
        var obs = new double[20];
        for (var i = 0; i < obs.Length; i++)
            obs[i] = 1.0 + 0.5 * Math.Sin(i * 0.4) + 0.1 * Math.Cos(i * 1.3);
        var pf = CommonLib.Numerics.ParticleFilter(obs, 0.9, 0.1, 0.1, 200, 12345);
        Assert.Equal(20, pf.Mean.Length);
        AssertClose(1.091250556210174, pf.Mean[0], 1e-12);
        var pf2 = CommonLib.Numerics.ParticleFilter(obs, 0.9, 0.1, 0.1, 200, 12345);
        for (var i = 0; i < pf.Mean.Length; i++)
            AssertClose(pf.Mean[i], pf2.Mean[i], 1e-15);

        // TPE: out(0)=x0, out(1)=x1, out(2)=f; stesso seed → stesso risultato.
        var lo = new[] { -5.0, -5.0 };
        var hi = new[] { 5.0, 5.0 };
        var tpe = CommonLib.Numerics.Tpe(
            x => (x[0] - 1.5) * (x[0] - 1.5) + (x[1] + 0.5) * (x[1] + 0.5),
            lo, hi, 20, 8, 12345);
        Assert.Equal(3, tpe.Length);
        Assert.All(tpe, v => Assert.True(double.IsFinite(v)));
        var tpe2 = CommonLib.Numerics.Tpe(
            x => (x[0] - 1.5) * (x[0] - 1.5) + (x[1] + 0.5) * (x[1] + 0.5),
            lo, hi, 20, 8, 12345);
        Assert.Equal(tpe, tpe2);

        Assert.Throws<InvalidOperationException>(() =>
            CommonLib.Numerics.Tpe(_ => throw new InvalidOperationException("boom"), lo, hi, 5, 4, 1.0));

        var x = new[] { -2.0, -1.0, 0.0, 1.0, 2.0 };
        var y = new[] { 4.0, 1.0, 0.0, 1.0, 4.0 };
        var cand = new[] { -0.5, 0.5, 1.5 };
        var bn = CommonLib.Numerics.BoNext(x, y, cand, 1.0, 0.01, 2.0);
        Assert.InRange(bn.Index, 0, cand.Length - 1);
        Assert.True(double.IsFinite(bn.Value));
        Assert.Equal((-1, double.NaN), CommonLib.Numerics.BoNext([1.0], y, cand, 1.0, 0.01, 2.0));
    }

    [Fact]
    public void Analysis_Adf_Arima_Anova_Use_C_Kernels()
    {
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.AdfTest([1.0, 2.0, 3.0]));
        var series = new double[50];
        for (var i = 0; i < series.Length; i++) series[i] = i;
        var (stat, pval) = CommonLib.Numerics.AdfTest(series);
        Assert.True(double.IsFinite(stat));
        Assert.InRange(pval, 0.0, 1.0);

        var s = new[] { 1.0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 9, 8, 7, 6, 5 };
        var (ar, ma, aic, fitted) = CommonLib.Numerics.ArimaFit(s, 1, 1, 1);
        Assert.Single(ar);
        Assert.Single(ma);
        Assert.True(double.IsFinite(aic));
        Assert.Equal(s.Length - 1, fitted.Length);
        Assert.True(fitted.Any(v => v != 0));

        var (f, p, ssb, ssw) = CommonLib.Numerics.Anova([[2, 3, 4, 5], [4, 5, 6, 7]]);
        Assert.Equal(4.8, f, 13);
        Assert.Equal(0.07098765432098765, p, 13);
        Assert.Equal(8.0, ssb, 13);
        Assert.Equal(10.0, ssw, 13);

        var degenerate = CommonLib.Numerics.Anova([[1, 1], [1, 1]]);
        Assert.True(double.IsNaN(degenerate.fStat));
        Assert.True(double.IsNaN(degenerate.pValue));
        Assert.Equal(0.0, degenerate.ssBetween);
        Assert.Equal(0.0, degenerate.ssWithin);
        var separated = CommonLib.Numerics.Anova([[1, 1], [2, 2]]);
        Assert.True(double.IsPositiveInfinity(separated.fStat));
        Assert.Equal(1.0, separated.pValue);
        Assert.True(separated.ssBetween > 0.0);
        Assert.Equal(0.0, separated.ssWithin);
    }

    [Fact]
    public void Advanced_HoltWinters_PCA_Cholesky_Use_C_Kernels()
    {
        // Serie lineare, period=1, alpha=1/beta=0/gamma=0: fit in-sample esatto e forecast lineare.
        var (fitted, forecast, mse) = CommonLib.Numerics.HoltWintersFit(
            [1.0, 2.0, 3.0, 4.0], 1, 1.0, 0.0, 0.0, horizon: 2);
        Assert.Equal(4, fitted.Length);
        Assert.Equal(0.0, fitted[0]);
        AssertClose(2.0, fitted[1]);
        AssertClose(3.0, fitted[2]);
        AssertClose(4.0, fitted[3]);
        Assert.Equal(2, forecast.Length);
        AssertClose(5.0, forecast[0]);
        AssertClose(6.0, forecast[1]);
        AssertClose(0.0, mse);

        // PCA dinamica su 10 colonne (oltre il vecchio limite fisso 8 del kernel C).
        var data = new double[5, 10];
        for (var i = 0; i < 5; i++)
            for (var j = 0; j < 10; j++)
                data[i, j] = (i + 1) * (j + 1) + 0.01 * i * j;
        var (ev, evec) = CommonLib.Numerics.PCA(data);
        Assert.Equal(10, ev.Length);
        Assert.Equal(10, evec.GetLength(0));
        Assert.Equal(10, evec.GetLength(1));
        Assert.All(ev, v => Assert.True(double.IsFinite(v)));

        // Cholesky: A SPD [[4,1],[1,3]], b=[5,4] → x=[1,1].
        var x = CommonLib.Numerics.CholeskySolve(new double[,] { { 4, 1 }, { 1, 3 } }, [5.0, 4.0]);
        Assert.NotNull(x);
        AssertClose(1.0, x![0]);
        AssertClose(1.0, x[1]);
        Assert.Null(CommonLib.Numerics.CholeskySolve(new double[,] { { 1, 2 }, { 2, 1 } }, [1.0, 1.0]));
    }

    [Fact]
    public void SimdMatrix_Operations_And_Decompositions_Use_C_Runtime()
    {
        var m = new CommonLib.SimdMatrix([1.0, 2, 3, 4, 5, 6], 2, 3);
        AssertClose(Math.Sqrt(91.0), m.FrobeniusNorm());
        AssertClose(9.0, m.OneNorm());
        AssertClose(15.0, m.InfinityNorm());
        Assert.Equal([6.0, 15.0], m.RowSums());
        Assert.Equal([5.0, 7.0, 9.0], m.ColSums());
        Assert.Equal([2.0, 5.0], m.RowMeans());
        Assert.Equal([2.5, 3.5, 4.5], m.ColMeans());
        AssertClose(2.0 / 3.0, m.RowVariances()[0]);
        AssertClose(2.25, m.ColVariances()[0]);

        var sl = m.Slice(0, 2, 1, 3);
        Assert.Equal(2, sl.Rows);
        Assert.Equal(2, sl.Cols);
        AssertClose(2.0, sl[0, 0]);
        AssertClose(6.0, sl[1, 1]);
        var rs = m.Reshape(3, 2);
        Assert.Equal(3, rs.Rows);
        AssertClose(4.0, rs[1, 1]);
        var cc = CommonLib.SimdMatrix.ConcatCols(m, m);
        Assert.Equal(6, cc.Cols);
        AssertClose(1.0, cc[0, 3]);
        var cr = CommonLib.SimdMatrix.ConcatRows(m, m);
        Assert.Equal(4, cr.Rows);
        AssertClose(1.0, cr[2, 0]);
        AssertClose(6.0, cr[3, 2]);
        var rv = m.AddRowVector([10.0, 20.0, 30.0]);
        AssertClose(11.0, rv[0, 0]);
        AssertClose(36.0, rv[1, 2]);
        var cv = m.AddColVector([10.0, 20.0]);
        AssertClose(24.0, cv[1, 0]);

        var a = new CommonLib.SimdMatrix([4.0, 1, 1, 3], 2, 2);
        var chol = a.Cholesky();
        AssertClose(2.0, chol[0, 0]);
        AssertClose(0.5, chol[1, 0]);
        AssertClose(Math.Sqrt(2.75), chol[1, 1]);
        var (luL, luU) = a.LU();
        Assert.Equal(2, luL.Rows);
        Assert.Equal(2, luU.Rows);
        var (qrQ, qrR) = a.QR();
        Assert.Equal(2, qrQ.Rows);
        Assert.Equal(2, qrR.Rows);
        var (su, ss, svt) = a.SVD();
        var rec = (su * ss) * svt;
        for (var i = 0; i < 2; i++)
            for (var j = 0; j < 2; j++)
                AssertClose(a[i, j], rec[i, j], 1e-8);
        var (ev, evec) = a.Eigen();
        AssertClose((7 - Math.Sqrt(5)) / 2, ev[0], 1e-8);
        AssertClose((7 + Math.Sqrt(5)) / 2, ev[1], 1e-8);
        Assert.Equal(2, evec.Rows);
        Assert.Equal(2, evec.Cols);

        // Core aritmetico C: add/sub/scale/mul/transpose/det/inverse e operazioni vettore.
        var b2 = new CommonLib.SimdMatrix([1.0, 0, 0, 1], 2, 2);
        var sum = a + b2;
        AssertClose(5.0, sum[0, 0]);
        AssertClose(4.0, sum[1, 1]);
        var diff = a - b2;
        AssertClose(3.0, diff[0, 0]);
        AssertClose(2.0, diff[1, 1]);
        var scaled = a * 2.0;
        AssertClose(8.0, scaled[0, 0]);
        AssertClose(6.0, scaled[1, 1]);
        var prod = a * a;
        AssertClose(17.0, prod[0, 0]);
        AssertClose(7.0, prod[0, 1]);
        var tr = a.Transpose();
        AssertClose(1.0, tr[0, 1]);
        AssertClose(1.0, tr[1, 0]);
        Assert.Equal([5.0, 4.0], b2.Multiply([5.0, 4.0]));
        Assert.Equal([5.0, 4.0], b2.MultiplyFromLeft([5.0, 4.0]));
        AssertClose(11.0, a.Determinant());
        var inv = a.Inverse();
        var eye = a * inv;
        AssertClose(1.0, eye[0, 0], 1e-9);
        AssertClose(0.0, eye[0, 1], 1e-9);
        AssertClose(0.0, eye[1, 0], 1e-9);
        AssertClose(1.0, eye[1, 1], 1e-9);

        Assert.True(a.IsSymmetric());
        Assert.False(new CommonLib.SimdMatrix([1.0, 2, 3, 4], 2, 2).IsSymmetric());
        Assert.True(b2.IsOrthogonal());
        Assert.True(new CommonLib.SimdMatrix([1.0, 2, 0, 4], 2, 2).IsUpperTriangular());
        Assert.True(new CommonLib.SimdMatrix([1.0, 0, 3, 4], 2, 2).IsLowerTriangular());
        AssertClose(6.0, m.Max());
        AssertClose(1.0, m.Min());
        Assert.Equal((1, 2), m.ArgMax());
        Assert.Equal((0, 0), m.ArgMin());
        Assert.Equal([false, false, true, true, true, true], m.Mask(2.5));
        var gt = m.GreaterThan(2.5);
        Assert.True(gt[0, 2]);
        Assert.False(gt[0, 1]);
        Assert.True(gt[1, 1]);
    }

    [Fact]
    public void Advanced_Utilities_And_KMeans_Use_C_Kernels()
    {
        // Outliers: ora restituisce INDICI come gmb_ts_outliers (parità con VM/C/C99).
        var outIdx = CommonLib.Numerics.Outliers([1.0, 2.0, 3.0, 4.0, 100.0], 1.5);
        Assert.Equal([4.0], outIdx);
        Assert.Empty(CommonLib.Numerics.Outliers([1.0, 2.0], 3.0));

        // LinearRegression: policy min-lunghezza nel C (x/y di lunghezza diversa → n=min).
        var lr = CommonLib.Numerics.LinearRegression([1.0, 2.0, 3.0], [2.0, 4.0]);
        AssertClose(2.0, lr.slope);
        AssertClose(0.0, lr.intercept);
        AssertClose(1.0, lr.rSquared);

        // RollingRegression: y=2x, finestra 2 → slope 2 nelle finestre complete, 0 prima.
        var slopes = CommonLib.Numerics.RollingRegression([1.0, 2.0, 3.0, 4.0], [2.0, 4.0, 6.0, 8.0], 2);
        Assert.Equal(4, slopes.Length);
        AssertClose(0.0, slopes[0]);
        AssertClose(2.0, slopes[1], 1e-12);
        AssertClose(2.0, slopes[2], 1e-12);
        AssertClose(2.0, slopes[3], 1e-12);
        // Policy min-lunghezza/finestra nel C: x/y diversi → n=min; finestra invalida → zeri.
        var slopesMin = CommonLib.Numerics.RollingRegression([1.0, 2.0, 3.0], [2.0, 4.0], 2);
        Assert.Equal(2, slopesMin.Length);
        AssertClose(0.0, slopesMin[0]);
        AssertClose(2.0, slopesMin[1], 1e-12);
        Assert.Equal([0.0, 0.0], CommonLib.Numerics.RollingRegression([1.0, 2.0], [2.0, 4.0], 5));
        Assert.Empty(CommonLib.Numerics.RollingRegression([], [], 2));

        AssertClose(0.75, CommonLib.Numerics.MaxDrawdown([0.1, 0.2, 0.05, 0.3]));
        AssertClose(2.0, CommonLib.Numerics.MaxReturn([-1.0, 2.0, -0.5]));
        AssertClose(0.0, CommonLib.Numerics.MaxReturn([]));
        AssertClose(0.15, CommonLib.Numerics.ConditionalVaR([-0.1, -0.2, 0.1, 0.05], 0.5));
        AssertClose(0.0, CommonLib.Numerics.ConditionalVaR([]));

        var centroids = CommonLib.Numerics.KMeansCluster([10.0, 11.0, 1.0, 2.0], 2, seed: 42);
        Assert.Equal([1.5, 10.5], centroids);
    }

    [Fact]
    public void Stats_Mv_Copula_ZTest_Use_C_Kernels()
    {
        var logpdf = CommonLib.Numerics.MvGaussLogPdf([0.0], [0.0], [1.0]);
        AssertClose(-0.5 * Math.Log(2.0 * Math.PI), logpdf, 1e-12);
        AssertClose(Math.Exp(logpdf), CommonLib.Numerics.MvGaussPdf([0.0], [0.0], [1.0]), 1e-12);
        AssertClose(Math.Exp(logpdf),
            CommonLib.Numerics.MvStudentPdf([0.0], [0.0], [1.0], double.PositiveInfinity), 1e-12);
        AssertClose(1.0 / Math.Sqrt(7.0), CommonLib.Numerics.CopulaClaytonCdf(0.5, 0.5, 2.0), 1e-12);
        Assert.True(double.IsNaN(CommonLib.Numerics.CopulaGumbelCdf(0.5, 0.5, 0.5)));

        var z = CommonLib.Numerics.ZTestOneSample([1.0, 2.0, 3.0, 4.0], 0.0, 1.0);
        AssertClose(5.0, z.Statistic, 1e-12);
        AssertClose(5.733031438470704e-07, z.PValue, 1e-15);
        Assert.True(double.IsNaN(z.DegreesOfFreedom));
    }

    [Fact]
    public void Stats_Chi2Contingency_ZeroTotal_ReturnsNaN()
    {
        var zero = CommonLib.Numerics.Chi2Contingency([new double[] { 0, 0 }, new double[] { 0, 0 }]);
        Assert.True(double.IsNaN(zero.Statistic));
        Assert.True(double.IsNaN(zero.PValue));
        Assert.True(double.IsNaN(zero.DegreesOfFreedom));
        var noRows = CommonLib.Numerics.Chi2Contingency([]);
        Assert.True(double.IsNaN(noRows.Statistic));
        Assert.True(double.IsNaN(noRows.PValue));
        var emptyCols = CommonLib.Numerics.Chi2Contingency([new double[0]]);
        Assert.True(double.IsNaN(emptyCols.Statistic));
        Assert.True(double.IsNaN(emptyCols.PValue));
        Assert.True(double.IsNaN(emptyCols.DegreesOfFreedom));
    }

    [Fact]
    public void Stats_Normality_And_Describe_Guards_In_C()
    {
        var skew = CommonLib.Numerics.SkewTest([1, 2]);
        Assert.True(double.IsNaN(skew.Statistic));
        Assert.True(double.IsNaN(skew.PValue));
        var kurt = CommonLib.Numerics.KurtosisTest([1, 2, 3]);
        Assert.True(double.IsNaN(kurt.Statistic));
        Assert.True(double.IsNaN(kurt.PValue));
        var jb = CommonLib.Numerics.JarqueBeraTest([1, 2]);
        Assert.True(double.IsNaN(jb.Statistic));
        Assert.True(double.IsNaN(jb.PValue));

        var desc = CommonLib.Numerics.Describe(Array.Empty<double>());
        Assert.Equal(0, desc.Nobs);
        Assert.True(double.IsNaN(desc.Min));
        Assert.True(double.IsNaN(desc.Max));
        Assert.True(double.IsNaN(desc.Mean));
        Assert.True(double.IsNaN(desc.Variance));
        Assert.True(double.IsNaN(desc.Skewness));
        Assert.True(double.IsNaN(desc.Kurtosis));
        Assert.True(double.IsNaN(CommonLib.Numerics.Mode(Array.Empty<double>())));
        Assert.True(double.IsNaN(CommonLib.Numerics.Moment(Array.Empty<double>(), 2)));
    }

    [Fact]
    public void Fitting_Guards_Are_In_C_Kernels()
    {
        Assert.True(double.IsNaN(CommonLib.Numerics.ChebEval(0.5, [])));
        AssertClose(1.0, CommonLib.Numerics.ChebEval(0.5, [1.0]));
        Assert.Equal(0.0, CommonLib.Numerics.PolyLs([], [], 2, new double[3]));
        Assert.Equal(0.0, CommonLib.Numerics.PolyLs([1.0, 2.0], [3.0, 4.0], -1, []));
        Assert.Equal(0.0, CommonLib.Numerics.PolyLs([1.0, 2.0], [3.0, 4.0], 32, new double[33]));
        var fitMismatch = CommonLib.Numerics.PolyFit([0.0, 1.0, 2.0], [2.0, 5.0], 1);
        AssertClose(2.0, fitMismatch.Coef[0]);
        AssertClose(3.0, fitMismatch.Coef[1]);
        Assert.Equal((0.0, 0.0), CommonLib.Numerics.RSquared([]));
        Assert.Equal((0.0, 0.0), CommonLib.Numerics.RSquared([1.0, 2.0]));
        Assert.Equal(0.0, CommonLib.Numerics.RSquaredTest([]));
    }

    [Fact]
    public void Special_Domain_Guards_Are_In_C_Kernels()
    {
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialGamma(double.NaN)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialGamma(-double.PositiveInfinity)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialBeta(0, 1)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialGammaInc(-1, 1)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialBetaInc(0, 1, 0.5)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialGammaIncc(double.NaN, 1)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialBesselJ(double.NaN, 1)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialBesselI(1, double.NaN)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialErfInv(double.NaN)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialErfcInv(double.NaN)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialGammaIncInv(double.NaN, 0.5)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialGammaInccInv(2, double.NaN)));
        Assert.True(double.IsNaN(CommonLib.Numerics.SpecialBetaIncInv(2, 3, double.NaN)));
        Assert.Equal(0.0, CommonLib.Numerics.SpecialBetaIncInv(2, 3, 0.0));
        Assert.Equal(1.0, CommonLib.Numerics.SpecialBetaIncInv(2, 3, 1.0));
    }

    [Fact]
    public void Stats_Distribution_Domain_Guards_Are_In_C_Kernels()
    {
        Assert.Equal(0.0, CommonLib.Numerics.LognormalPdf(0, 0, 1));
        Assert.Equal(0.0, CommonLib.Numerics.LognormalCdf(0, 1, 0));
        Assert.Equal(0.0, CommonLib.Numerics.ChiPdf(0, 1));
        Assert.Equal(0.0, CommonLib.Numerics.ChiCdf(3, -1));
        Assert.Equal(0.0, CommonLib.Numerics.ChiSquaredPdf(0, 1));
        Assert.True(double.IsNaN(CommonLib.Numerics.BetaPdf(0, 1, 0.5)));
        Assert.Equal(0.0, CommonLib.Numerics.BetaPdf(2, 3, 2));
        Assert.True(double.IsNaN(CommonLib.Numerics.WeibullPdf(0, 1, 0.5)));
        Assert.Equal(0.0, CommonLib.Numerics.WeibullCdf(1, 1, -1));
        Assert.True(double.IsNaN(CommonLib.Numerics.FPdf(0, 1, 1)));
        Assert.Equal(0.0, CommonLib.Numerics.FCdf(1, 1, -1));
        Assert.Equal(0.0, CommonLib.Numerics.ExponentialPdf(0, 1));
        Assert.True(double.IsNaN(CommonLib.Numerics.NcBetaPdf(0, 1, 0, 0.5)));
        Assert.Equal(0.0, CommonLib.Numerics.NcChi2Cdf(1, 1, 0));
        AssertClose(0.5, CommonLib.Numerics.NcTCdf(1, 0, 0));
        Assert.True(double.IsNaN(CommonLib.Numerics.NcTPdf(0, 1, 0)));
        Assert.True(double.IsNaN(CommonLib.Numerics.ZTPoissonPmf(0, 1)));
        Assert.Equal(0.0, CommonLib.Numerics.ZTPoissonCdf(2, 0));
        Assert.True(double.IsNaN(CommonLib.Numerics.ParetoCdf(1, 0, 2)));
        Assert.Equal(0.0, CommonLib.Numerics.ParetoPdf(1, 0, 2));
        Assert.True(double.IsNaN(CommonLib.Numerics.LogisticCdf(0, 0, 0.5)));
        Assert.Equal(0.0, CommonLib.Numerics.TriangularCdf(0, 1, 2, -1));
        Assert.Equal(1.0, CommonLib.Numerics.TriangularSf(0, 1, 2, -1));
        Assert.Equal(0.0, CommonLib.Numerics.PoissonPmf(0, 1));
        Assert.Equal(0.0, CommonLib.Numerics.GeometricPmf(0.5, 0));
        Assert.Equal(0.0, CommonLib.Numerics.NegativeBinomialPmf(2, 0.5, -1));
        Assert.True(double.IsNaN(CommonLib.Numerics.UniformCdf(1, 1, 0.5)));
    }

    [Fact]
    public void Hypothesis_Tests_SmallInputs_And_RMT_Use_C_Guards()
    {
        var pearson = CommonLib.Numerics.PearsonR([1.0], [2.0]);
        Assert.True(double.IsNaN(pearson.Statistic));
        Assert.True(double.IsNaN(pearson.PValue));
        Assert.True(double.IsNaN(pearson.DegreesOfFreedom));
        var spearman = CommonLib.Numerics.SpearmanR([], []);
        Assert.True(double.IsNaN(spearman.Statistic));
        Assert.True(double.IsNaN(spearman.PValue));
        var kendall = CommonLib.Numerics.KendallTau([1.0], [2.0]);
        Assert.True(double.IsNaN(kendall.Statistic));
        Assert.True(double.IsNaN(kendall.PValue));
        var ftest = CommonLib.Numerics.FTest([1.0], [2.0]);
        Assert.True(double.IsNaN(ftest.Statistic));
        Assert.True(double.IsNaN(ftest.PValue));
        var linreg = CommonLib.Numerics.LinRegress([1.0], [2.0]);
        Assert.True(double.IsNaN(linreg.Slope));
        Assert.True(double.IsNaN(linreg.Intercept));
        Assert.True(double.IsNaN(linreg.R));
        Assert.True(double.IsNaN(linreg.PValue));
        Assert.True(double.IsNaN(linreg.Stderr));
        var mw = CommonLib.Numerics.MannWhitneyU([], []);
        Assert.True(double.IsNaN(mw.Statistic));
        Assert.True(double.IsNaN(mw.PValue));

        Assert.Equal(0.0, CommonLib.Numerics.GammaPdf(0, 1, 1));
        Assert.Equal(0.0, CommonLib.Numerics.GammaCdf(1, 1, -1));
        Assert.Equal(0.0, CommonLib.Numerics.GammaPpf(1, 1, 0));
        Assert.True(double.IsPositiveInfinity(CommonLib.Numerics.GammaPpf(1, 1, 1)));
        Assert.Equal(0.0, CommonLib.Numerics.MaxReturn([]));
        Assert.True(double.IsNaN(CommonLib.Numerics.RmtLambdaPlus(0, 1, 1)));
        Assert.True(double.IsNaN(CommonLib.Numerics.RmtLambdaMinus(1, 0, 1)));
        Assert.True(double.IsNaN(CommonLib.Numerics.RmtCoherence([])));
        Assert.True(double.IsNaN(CommonLib.Numerics.RmtPrincipalAngle([], [])));
        AssertClose(0.0, CommonLib.Numerics.RmtPrincipalAngle([1.0, 0.0], [1.0, 0.0, 0.0]));
    }

    [Fact]
    public void ChiSquareGoodnessOfFit_Validation_Is_In_C()
    {
        var ok = CommonLib.Numerics.ChiSquareGoodnessOfFit([10.0, 20.0], [15.0, 15.0]);
        AssertClose(10.0 / 3.0, ok.Statistic);
        AssertClose(1.0, ok.DegreesOfFreedom);
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit(null!, [1.0, 2.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([1.0], [1.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([1.0, double.NaN], [1.0, 1.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([1.0, 2.0], [1.0]));
        var chiLen = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([1.0, 2.0], [1.0, 1.0, 1.0]));
        Assert.StartsWith("CHI2 richiede vettori della stessa lunghezza.", chiLen.Message);
        var chiNeg = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([-1.0, 3.0], [1.0, 1.0]));
        Assert.StartsWith("CHI2 richiede osservazioni non negative e attese positive.", chiNeg.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([1.0, 1.0], [1.0, 0.0]));
        var chiSum = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ChiSquareGoodnessOfFit([1.0, 2.0], [1.0, 2.1]));
        Assert.StartsWith("Le frequenze osservate e attese devono avere la stessa somma.", chiSum.Message);
    }

    [Fact]
    public void Hypothesis_Sample_Validation_Is_In_C()
    {
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.TTestIndependent(null!, [1.0, 2.0]));
        var shortSample = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.TTestIndependent([1.0], [1.0, 2.0]));
        Assert.StartsWith("Il campione richiede almeno 2 osservazioni.", shortSample.Message);
        var nonFinite = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.TTestIndependent([1.0, double.NaN], [1.0, 2.0]));
        Assert.StartsWith("Il campione contiene valori non finiti.", nonFinite.Message);
        var pairedLen = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.TTestPaired([1.0, 2.0], [1.0, 2.0, 3.0]));
        Assert.StartsWith("Il t-test appaiato richiede campioni della stessa lunghezza.", pairedLen.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.TTestOneSample([1.0], 0.0));
        var zErr = Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.ZTestOneSample([1.0, 2.0], 0.0, 0.0));
        Assert.Contains("La deviazione standard della popolazione deve essere positiva.", zErr.Message);
        var emptyKs = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.KolmogorovSmirnovTwoSample([], [1.0]));
        Assert.StartsWith("Il campione richiede almeno 1 osservazioni.", emptyKs.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ShapiroWilk([1.0, 2.0]));
        var shapiro = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.ShapiroWilk(new double[5001]));
        Assert.StartsWith("SHAPIRO supporta al massimo 5000 osservazioni.", shapiro.Message);
        var fisher = Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.FisherExact(-1, 1, 1, 1));
        Assert.Contains("FISHER richiede conteggi non negativi.", fisher.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.NormalityTest([1.0, 2.0]));
        var tt = CommonLib.Numerics.TTestIndependent([1.0, 2.0, 3.0, 4.0], [2.0, 3.0, 4.0, 5.0]);
        AssertClose(6.0, tt.DegreesOfFreedom);
    }

    [Fact]
    public void TimeSeries_Degenerate_Guards_Are_In_C_Kernels()
    {
        Assert.Empty(CommonLib.Numerics.Returns([1.0]));
        Assert.Equal([0.0], CommonLib.Numerics.Returns([2.0, 2.0]));
        Assert.Equal(0.0, CommonLib.Numerics.Volatility([1.0]));
        Assert.Empty(CommonLib.Numerics.Outliers([1.0, 2.0], "Z"));
        Assert.Empty(CommonLib.Numerics.FracDiff([1.0, 2.0], -1));
        Assert.Empty(CommonLib.Numerics.BmaWeights([]));
        Assert.Empty(CommonLib.Numerics.Kalman1D([], 1, 1, 1, 1));
        Assert.Empty(CommonLib.Numerics.StationaryBootstrap([], 2, 1));
        Assert.True(double.IsNaN(CommonLib.Numerics.OuFit([1.0, 2.0], 1.0).Theta));
        Assert.True(double.IsNaN(CommonLib.Numerics.Garch11([1.0, 2.0]).Omega));
        Assert.True(double.IsNaN(CommonLib.Numerics.Granger([1.0, 2.0], [1.0, 2.0], 1).Statistic));
        Assert.True(double.IsNaN(CommonLib.Numerics.HurstDfa([1.0, 2.0])));
        Assert.Empty(CommonLib.Numerics.StationaryBootstrap([1.0, 2.0], 0, 1));
    }

    [Fact]
    public void Kruskal_Empty_Guards_Are_In_C()
    {
        var none = CommonLib.Numerics.Kruskal([]);
        Assert.True(double.IsNaN(none.Statistic));
        Assert.True(double.IsNaN(none.PValue));
        var emptyGroups = CommonLib.Numerics.Kruskal([[], []]);
        Assert.True(double.IsNaN(emptyGroups.Statistic));
        Assert.True(double.IsNaN(emptyGroups.PValue));
        var ok = CommonLib.Numerics.Kruskal([[1.0, 2.0], [3.0, 4.0]]);
        AssertClose(1.0, ok.DegreesOfFreedom);
    }

    [Fact]
    public void Distribution_Exception_Checks_Are_In_C()
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.NormalPdf(0, 0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.NormalCdf(0, -1, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.ChiCdf(0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.ChiSf(0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.ChiSquaredCdf(0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.StudentTPdf(0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.StudentTCdf(0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.ExponentialCdf(0, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.LogisticPdf(0, 0, 1));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.UniformPdf(1, 1, 1));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.SkewedNormalPdf(0, 0, 1, 0));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.BernoulliPmf(2, 1));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.BinomialPmf(2, 1, 1));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.GeometricPmf(-1, 1));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.NegativeBinomialPmf(0, 0.5, 1));
    }

    [Fact]
    public void Stats_Multivariate_Gp_Gmm_Svm_Rmt_Guards_In_C()
    {
        var gp = CommonLib.Numerics.GpRegress([], [], [1.0], 1.0, 0.1);
        Assert.True(double.IsNaN(gp.Mean[0]));
        Assert.True(double.IsNaN(gp.Variance[0]));
        var gmm = CommonLib.Numerics.GmmEm1D([1.0], 1, 10);
        Assert.Empty(gmm.Mu);
        Assert.Empty(gmm.Variance);
        Assert.Empty(gmm.Weight);
        var svm = CommonLib.Numerics.SvmFit([], [], 2, 1.0, 10);
        Assert.Empty(svm.W);
        Assert.Equal(2, svm.Classes);
        Assert.Equal(0, svm.Features);
        Assert.True(double.IsNaN(CommonLib.Numerics.RmtSpectralNorm([1.0, 2.0], 2)));
        Assert.True(double.IsNaN(CommonLib.Numerics.MvGaussLogPdf([], [], [])));
        Assert.True(double.IsNaN(CommonLib.Numerics.MvGaussPdf([0.0], [], [1.0])));
        Assert.True(double.IsNaN(CommonLib.Numerics.MvStudentPdf([0.0], [0.0], [1.0], 0.0)));
    }

    [Fact]
    public void Descriptive_Stats_Validation_Is_In_C()
    {
        Assert.Equal(2.0, CommonLib.Numerics.Mean([1.0, 2.0, 3.0]));
        var meanErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Mean([]));
        Assert.StartsWith("L'array di dati per MEAN non può essere vuoto.", meanErr.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Mean(null!));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Median([]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Variance([1.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.StdDev([1.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Skewness([1.0, 2.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Kurtosis([1.0, 2.0, 3.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Correlation([], []));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Correlation([1.0, 2.0], [1.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Min([]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Max([]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Percentile([], 0.5));
        var pctErr = Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Percentile([1.0, 2.0], 1.5));
        Assert.Contains("Il percentile deve essere tra 0 e 1", pctErr.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Mad([]));
    }

    [Fact]
    public void TimeSeries_Validation_Guards_Are_In_C()
    {
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.MovingAverage(null!, 2));
        var winErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MovingAverage([1.0, 2.0], 0));
        Assert.StartsWith("La finestra deve essere almeno 1.", winErr.Message);
        var shortErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MovingAverage([1.0], 2));
        Assert.StartsWith("La serie è troppo corta per la finestra richiesta.", shortErr.Message);
        AssertClose(2.0, CommonLib.Numerics.MovingAverage([1.0, 3.0, 5.0], 2)[0]);
        var emptyErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Ema([], 0.5));
        Assert.StartsWith("Dati vuoti.", emptyErr.Message);
        var alphaErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Ema([1.0], 0.0));
        Assert.StartsWith("Alpha deve essere in (0,1].", alphaErr.Message);
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.Difference(null!));
        var orderErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Difference([1.0], 0));
        Assert.StartsWith("L'ordine deve essere >= 1.", orderErr.Message);
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.Returns(null!));
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.Autocorrelation(null!));
        var lagErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Autocorrelation([1.0, 2.0], 2));
        Assert.StartsWith("Lag non valido.", lagErr.Message);
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.Deseasonalize(null!, 2));
        var seasonErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Deseasonalize([1.0, 2.0, 3.0], 2));
        Assert.StartsWith("Periodo non valido per la destagionalizzazione.", seasonErr.Message);
        var decompErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Decompose([1.0, 2.0, 3.0], 2));
        Assert.StartsWith("Periodo non valido per la decomposizione.", decompErr.Message);
        var emptySeries = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MinMax([]));
        Assert.StartsWith("Serie vuota.", emptySeries.Message);
    }

    [Fact]
    public void TimeSeries_Rolling_Validation_Guards_Are_In_C()
    {
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.RollingMean(null!, 2));
        var rollWinErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingMean([1.0], 2));
        Assert.StartsWith("Finestra non valida.", rollWinErr.Message);
        var stdWinErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingStdDev([1.0, 2.0], 0));
        Assert.StartsWith("Finestra non valida.", stdWinErr.Message);
        var skewErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingSkewness([1.0, 2.0, 3.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", skewErr.Message);
        var kurtErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingKurtosis([1.0, 2.0, 3.0], 3));
        Assert.StartsWith("Dati o finestra non validi.", kurtErr.Message);
        var medErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingMedian([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", medErr.Message);
        var quantWinErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingQuantile([1.0], 2, 0.5));
        Assert.StartsWith("Dati o finestra non validi.", quantWinErr.Message);
        var quantErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingQuantile([1.0, 2.0], 2, 1.5));
        Assert.StartsWith("Quantile fuori intervallo [0,1]", quantErr.Message);
        var sharpeErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingSharpe([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", sharpeErr.Message);
        var madErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingMad([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", madErr.Message);
        var zErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingZScore([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", zErr.Message);
        var rollAutoErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingAutocorrelation([1.0, 2.0, 3.0], 2, 2));
        Assert.StartsWith("Dati, finestra o lag non validi.", rollAutoErr.Message);
        var covLenErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingCovariance([1.0, 2.0, 3.0], [1.0, 2.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", covLenErr.Message);
        var covWinErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingCovariance([1.0, 2.0], [1.0, 2.0], 3));
        Assert.StartsWith("Dati o finestra non validi.", covWinErr.Message);
        var regErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingRegression([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", regErr.Message);
        var regPairsErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingRegressionPairs([1.0, 2.0, 3.0], [1.0], 2));
        var pairFit = CommonLib.Numerics.RollingRegressionPairs([1.0, 2.0, 3.0], [2.0, 4.0], 2);
        Assert.Single(pairFit);
        AssertClose(2.0, pairFit[0].slope);
        AssertClose(0.0, pairFit[0].intercept);
        Assert.StartsWith("Dati o finestra non validi.", regPairsErr.Message);
        var deltaErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingDelta([1.0, 2.0, 3.0], 2, 0));
        Assert.StartsWith("Dati, finestra o ordine non validi.", deltaErr.Message);
        var sortinoErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingSortino([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", sortinoErr.Message);
        var minMaxErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingMinMax([1.0], 2));
        Assert.StartsWith("Dati o finestra non validi.", minMaxErr.Message);
        var corrLenErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingCorrelation([1.0, 2.0], [1.0], 2));
        Assert.StartsWith("Le serie devono avere la stessa lunghezza.", corrLenErr.Message);
        var corrWinErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RollingCorrelation([1.0, 2.0], [1.0, 2.0], 3));
        Assert.StartsWith("Finestra non valida.", corrWinErr.Message);
        Assert.Equal([2.0, 4.0], CommonLib.Numerics.RollingMean([1.0, 3.0, 5.0], 2));
    }

    [Fact]
    public void TimeSeries_Model_Validation_Guards_Are_In_C()
    {
        var joh = CommonLib.Numerics.Johansen([], 0);
        Assert.Empty(joh.EigenValues);
        Assert.Equal(0, joh.Observations);
        Assert.True(double.IsNaN(CommonLib.Numerics.Dfgls([1.0, 2.0, 3.0], 1, 0).Statistic));
        var eg = CommonLib.Numerics.EngleGranger([[1.0]], 0, 0, 0);
        Assert.True(double.IsNaN(eg.Statistic));
        var kpss = CommonLib.Numerics.Kpss([1.0], 1, 0);
        Assert.True(double.IsNaN(kpss.Statistic));
        Assert.Equal(1, kpss.Observations);
        var qlr = CommonLib.Numerics.Qlr(0.0, [], 0.0);
        Assert.True(double.IsNaN(qlr.QlrT));
        Assert.Equal(-1, qlr.BestIndex);
        Assert.True(double.IsNaN(CommonLib.Numerics.HmmForward([], [], [])));
        Assert.Empty(CommonLib.Numerics.HmmViterbi([], [], []));
        var fit = CommonLib.Numerics.HmmFit([], 1, 10);
        Assert.Empty(fit.Pi);
        Assert.True(double.IsNaN(fit.LogLikelihood));
    }

    [Fact]
    public void Math_Scalar_Validation_Is_In_C()
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Sqr(-1.0));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Asin(2.0));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Acos(-2.0));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.Factorial(-1));
        Assert.Throws<OverflowException>(() => CommonLib.Numerics.Factorial(21));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Perm(-1, 0));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Perm(2, 3));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Comb(2, -1));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Comb(2, 3));
        Assert.Equal(1UL, CommonLib.Numerics.Factorial(0));
        Assert.Equal(20.0, CommonLib.Numerics.Perm(5, 2));
        Assert.Equal(10.0, CommonLib.Numerics.Comb(5, 2));
    }

    [Fact]
    public void Advanced_Validation_Guards_Are_In_C()
    {
        var dimErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.EuclideanDistanceSquared([1.0], [1.0, 2.0]));
        Assert.StartsWith("I punti devono avere la stessa dimensionalità.", dimErr.Message);
        AssertClose(25.0, CommonLib.Numerics.EuclideanDistanceSquared([1.0, 2.0], [4.0, 6.0]));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.YuleWalker(null!, 1));
        var ywErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.YuleWalker([1.0], 2));
        Assert.StartsWith("ACF troppo corto per l'ordine AR specificato.", ywErr.Message);
        var anovaGroups = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Anova([[1.0, 2.0]]));
        Assert.StartsWith("ANOVA richiede almeno due gruppi non vuoti.", anovaGroups.Message);
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Anova([[1.0], null!]));
        var anovaDof = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Anova([[1.0], [1.0]]));
        Assert.StartsWith("ANOVA richiede almeno un grado di libertà interno ai gruppi.", anovaDof.Message);
        var anova = CommonLib.Numerics.Anova([[2.0, 3.0, 4.0, 5.0], [4.0, 5.0, 6.0, 7.0]]);
        AssertClose(4.8, anova.fStat, 1e-12);
    }

    [Fact]
    public void TimeSeries_And_HoltWinters_Null_Defaults_Are_In_C()
    {
        Assert.Equal(0.0, CommonLib.Numerics.Volatility(null!));
        Assert.Throws<ArgumentNullException>(() => CommonLib.Numerics.Outliers(null!, "Z"));
        var hw = CommonLib.Numerics.HoltWintersFit(null!, 1, 0.5, 0.1, 0.1);
        Assert.Empty(hw.fitted);
        Assert.Empty(hw.forecast);
        Assert.Equal(0.0, hw.mse);
        var fit = CommonLib.Numerics.HmmFit([[0.0], [1.0]], 1, 0);
        Assert.Single(fit.Pi);
        Assert.True(double.IsFinite(fit.LogLikelihood));
    }

    [Fact]
    public void TimeSeries_String_Dispatch_And_Covariance_Are_In_C()
    {
        Assert.Equal([4], CommonLib.Numerics.Outliers([1.0, 2.0, 3.0, 4.0, 100.0], "iqr"));
        Assert.Equal([4], CommonLib.Numerics.Outliers([1.0, 2.0, 3.0, 4.0, 100.0], "IQR"));
        var methodErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.Outliers([1.0, 2.0, 3.0, 4.0, 100.0], "nope"));
        Assert.StartsWith("Metodo non supportato: NOPE", methodErr.Message);
        Assert.Equal(CommonLib.Numerics.Returns([100.0, 110.0], "LOG"),
            CommonLib.Numerics.Returns([100.0, 110.0], "log"));
        Assert.Equal(CommonLib.Numerics.Volatility([100.0, 110.0], "LOG"),
            CommonLib.Numerics.Volatility([100.0, 110.0], "log"));
        var covNullErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.CovarianceMatrix(null!));
        Assert.StartsWith("Dati insufficienti", covNullErr.Message);
        var covOneErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.CovarianceMatrix([[1.0, 2.0]]));
        Assert.StartsWith("Dati insufficienti", covOneErr.Message);
        var cov = CommonLib.Numerics.CovarianceMatrix([[1.0, 2.0], [3.0, 4.0], [5.0, 6.0]]);
        AssertClose(4.0, cov[0, 0]);
        AssertClose(4.0, cov[0, 1]);
        AssertClose(4.0, cov[1, 1]);
    }

    [Fact]
    public void Analysis_Adf_KMeans_Validation_Is_In_C()
    {
        var adf5 = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.AdfTest([1.0, 2.0, 3.0, 4.0]));
        Assert.StartsWith("Serie troppo corta per il test ADF (minimo 5 punti).", adf5.Message);
        var adf6 = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.AdfTest([1.0, 2.0, 3.0, 4.0, 5.0]));
        Assert.StartsWith("Serie troppo corta per il test ADF aumentato.", adf6.Message);
        var kErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.KMeansCluster([1.0], 0));
        Assert.StartsWith("k deve essere positivo.", kErr.Message);
        var clusterErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.KMeansCluster([1.0], 2));
        Assert.StartsWith("Numero di punti insufficiente per k cluster.", clusterErr.Message);
        var series = Enumerable.Range(0, 50).Select(i => (double)i).ToArray();
        var adf = CommonLib.Numerics.AdfTest(series);
        Assert.True(double.IsFinite(adf.statistic));

        var empty = CommonLib.Numerics.ArimaFit([], 1, 1, 1);
        Assert.Empty(empty.fitted);
        Assert.Single(empty.arCoeffs);
        Assert.Single(empty.maCoeffs);
        Assert.Equal(0.0, empty.aic);
        var nullSeries = CommonLib.Numerics.ArimaFit(null!, 1, 0, 0);
        Assert.Empty(nullSeries.fitted);
        Assert.Single(nullSeries.arCoeffs);
        Assert.Empty(nullSeries.maCoeffs);
    }

    [Fact]
    public void MatrixScipyLinalg_Validation_Is_In_C()
    {
        var rect = Matrix.Build.DenseOfArray(new double[,] { { 1.0, 2.0, 3.0 }, { 4.0, 5.0, 6.0 } });
        var vec = Vector.Build.DenseOfArray([1.0, 2.0, 3.0]);
        var triErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.SolveTriangular(rect, vec, true));
        Assert.StartsWith("solve_triangular richiede matrice quadrata e vettore compatibile.", triErr.Message);
        var eigErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.GeneralEigen(rect));
        Assert.StartsWith("eig richiede una matrice quadrata.", eigErr.Message);
        var schurErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.RealSchur(rect));
        Assert.StartsWith("schur richiede una matrice quadrata.", schurErr.Message);
    }

    [Fact]
    public void MatrixFuncs_And_LinAlg_Validation_Messages_Are_In_C()
    {
        var rect = Matrix.Build.DenseOfArray(new double[,] { { 1.0, 2.0, 3.0 }, { 4.0, 5.0, 6.0 } });
        var detErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MatrixDeterminant(rect));
        Assert.StartsWith("Il determinante richiede una matrice quadrata.", detErr.Message);
        var traceErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MatrixTrace(rect));
        Assert.StartsWith("Matrix must be square", traceErr.Message);
        var dotErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.VectorDotProduct(
            Vector.Build.DenseOfArray([1.0, 2.0]), Vector.Build.DenseOfArray([1.0])));
        Assert.StartsWith("Dimensioni vettore incompatibili.", dotErr.Message);
        var expErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MatrixExp(rect));
        Assert.StartsWith("expm richiede una matrice quadrata.", expErr.Message);
        var sqrtErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MatrixSqrt(rect));
        Assert.StartsWith("sqrtm richiede una matrice quadrata.", sqrtErr.Message);
        var logErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MatrixLogm(rect));
        Assert.StartsWith("logm richiede una matrice quadrata.", logErr.Message);
        var hessErr = Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MatrixHessenberg(rect));
        Assert.StartsWith("hessenberg richiede una matrice quadrata.", hessErr.Message);
    }

    [Fact]
    public void MinMaxInList_E_Clamp_Oggetti_Sul_C()
    {
        Assert.Equal(1, CommonLib.Numerics.MinInList(new List<object?> { 3, 1, 2 }));
        Assert.Equal(3, CommonLib.Numerics.MaxInList(new List<object?> { 3, 1, 2 }));
        Assert.Equal("a", CommonLib.Numerics.MinInList(new List<object?> { "b", "a", "c" }));
        Assert.Equal("c", CommonLib.Numerics.MaxInList(new List<object?> { "b", "a", "c" }));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MinInList(new List<object?>()));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.MaxInList(new List<object?> { 1, null }));
        Assert.Equal(10, CommonLib.Numerics.Clamp(15, 0, 10));
        Assert.Equal(0, CommonLib.Numerics.Clamp(-5, 0, 10));
        Assert.Equal(5, CommonLib.Numerics.Clamp(5, 0, 10));
        Assert.Equal("b", CommonLib.Numerics.Clamp("b", "a", "c"));
        Assert.Throws<ArgumentException>(() => CommonLib.Numerics.Clamp("b", "c", "a"));
    }

    [Fact]
    public void Numerics_Scalar_Facade_Delegates_To_C()
    {
        AssertClose(5.0, CommonLib.Numerics.Add(2.0, 3.0));
        AssertClose(-1.0, CommonLib.Numerics.Sub(2.0, 3.0));
        AssertClose(6.0, CommonLib.Numerics.Mul(2.0, 3.0));
        AssertClose(1.5, CommonLib.Numerics.Div(3.0, 2.0));
        AssertClose(0.0, CommonLib.Numerics.Div(3.0, 0.0));
        AssertClose(1.0, CommonLib.Numerics.Mod(10.0, 3.0));
        AssertClose(0.0, CommonLib.Numerics.Mod(10.0, 0.0));
        AssertClose(8.0, CommonLib.Numerics.Pow(2.0, 3.0));
        AssertClose(-2.0, CommonLib.Numerics.Neg(2.0));
        Assert.Equal(-1, CommonLib.Numerics.Compare(1.0, 2.0));
        Assert.Equal(0, CommonLib.Numerics.Compare(2.0, 2.0));
        Assert.True(CommonLib.Numerics.IsZero(1e-16));
        Assert.False(CommonLib.Numerics.IsZero(1e-14));
        AssertClose(10.0, CommonLib.Numerics.Clamp(15.0, 0.0, 10.0));
        Assert.Equal(3L, CommonLib.Numerics.Floor(3.9));
        Assert.Equal(4L, CommonLib.Numerics.Ceiling(3.1));
        Assert.Equal(4L, CommonLib.Numerics.Round(3.5));
        Assert.Equal(2L, CommonLib.Numerics.Round(2.5));
        Assert.Equal(3L, CommonLib.Numerics.Truncate(3.9));
        AssertClose(2.0, CommonLib.Numerics.Abs(-2.0));
        AssertClose(3.0, CommonLib.Numerics.Sqrt(9.0));
        AssertClose(Math.Sin(0.5), CommonLib.Numerics.Sin(0.5));
        AssertClose(Math.Cos(0.5), CommonLib.Numerics.Cos(0.5));
        AssertClose(Math.Tan(0.5), CommonLib.Numerics.Tan(0.5));
        AssertClose(Math.Atan2(1.0, 2.0), CommonLib.Numerics.Atan2(1.0, 2.0));
        AssertClose(Math.Asin(0.5), CommonLib.Numerics.Asin(0.5));
        AssertClose(Math.Acos(0.5), CommonLib.Numerics.Acos(0.5));
        AssertClose(Math.Log(2.0), CommonLib.Numerics.Log(2.0));
        AssertClose(Math.Log10(100.0), CommonLib.Numerics.Log10(100.0));
        AssertClose(Math.Exp(1.0), CommonLib.Numerics.Exp(1.0));
        AssertClose(2.0, CommonLib.Numerics.Min(2.0, 3.0));
        AssertClose(3.0, CommonLib.Numerics.Max(2.0, 3.0));
        AssertClose(Math.PI, CommonLib.Numerics.DegreesToRadians(180.0));
        AssertClose(180.0, CommonLib.Numerics.RadiansToDegrees(Math.PI));
        Assert.Equal(6L, CommonLib.Numerics.GreatestCommonDivisor(12, 18));
        Assert.Equal(24L, CommonLib.Numerics.LeastCommonMultiple(6, 8));
        Assert.Equal(0L, CommonLib.Numerics.LeastCommonMultiple(0, 8));
        Assert.Equal(5L, CommonLib.Numerics.ComputeModMulInverse(3, 7));
        var invErr = Assert.Throws<ArithmeticException>(() => CommonLib.Numerics.ComputeModMulInverse(2, 4));
        Assert.StartsWith("2 is not invertible in Z/4Z.", invErr.Message);
        AssertClose(2.0, CommonLib.Numerics.Average([1.0, 2.0, 3.0]));
        AssertClose(0.0, CommonLib.Numerics.Average([]));
        AssertClose(6.0, CommonLib.Numerics.Sum([1.0, 2.0, 3.0]));
        AssertClose(120.0, CommonLib.Numerics.Factorial(5L));
        AssertClose(0.0, CommonLib.Numerics.Factorial(-1L));
    }

    [Fact]
    public void Advanced_AutoCorrelation_And_SubtractRowVector_Use_C_Kernels()
    {
        var acf = CommonLib.Numerics.AutoCorrelation([1.0, 2.0, 4.0, 7.0, 11.0, 16.0, 22.0], 3);
        Assert.Equal(4, acf.Length);
        AssertClose(1.0, acf[0]);
        AssertClose(202.0 / 364.0, acf[1]);
        AssertClose(56.0 / 364.0, acf[2]);
        AssertClose(-59.0 / 364.0, acf[3]);
        Assert.Equal([1.0], CommonLib.Numerics.AutoCorrelation([1.0, 2.0, 3.0], 0));
        Assert.Empty(CommonLib.Numerics.AutoCorrelation([1.0], 2));
        Assert.Empty(CommonLib.Numerics.AutoCorrelation([1.0, 2.0], -1));
        Assert.Empty(CommonLib.Numerics.MaCoefficients([1.0, 2.0, 3.0], 0));
        Assert.Empty(CommonLib.Numerics.MaCoefficients([1.0, 2.0], 2));
        Assert.Empty(CommonLib.Numerics.MaCoefficients([1.0, 1.0, 1.0], 1));
        Assert.Empty(CommonLib.Numerics.YuleWalker([1.0, 2.0], 0));

        var m = Matrix.Build.DenseOfArray(new[,] { { 1.0, 2.0 }, { 3.0, 4.0 } });
        var r = CommonLib.Numerics.SubtractRowVector(m, Vector.Build.DenseOfArray([1.0, 1.0]));
        AssertClose(0.0, r[0, 0]);
        AssertClose(1.0, r[0, 1]);
        AssertClose(2.0, r[1, 0]);
        AssertClose(3.0, r[1, 1]);
        var subErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.SubtractRowVector(m, Vector.Build.DenseOfArray([1.0])));
        Assert.StartsWith("Il numero di colonne della matrice deve corrispondere alla lunghezza del vettore da sottrarre.", subErr.Message);
    }

    [Fact]
    public void Interpolation_Validation_And_Clamp_Use_C()
    {
        var orderErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.InterpolateLinear([0.0, 2.0, 1.0], [0.0, 1.0, 2.0], 0.5));
        Assert.StartsWith("L'array xPoints deve essere ordinato in modo crescente.", orderErr.Message);
        Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.InterpolateLinear([0.0, 1.0, 1.0], [0.0, 1.0, 2.0], 0.5));
        var lenErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.InterpolateLinear([0.0, 1.0], [0.0], 0.5));
        Assert.StartsWith("Gli array di punti X e Y devono avere la stessa lunghezza.", lenErr.Message);
        var countErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.InterpolateLinear([0.0], [0.0], 0.5));
        Assert.StartsWith("Servono almeno 2 punti per questo tipo di interpolazione.", countErr.Message);
        var nullErr = Assert.Throws<ArgumentNullException>(() =>
            CommonLib.Numerics.InterpolateLinear(null!, [0.0, 1.0], 0.5));
        Assert.Contains("L'array dei punti X non può essere null.", nullErr.Message);
        AssertClose(15.0, CommonLib.Numerics.InterpolateClamp([0.0, 1.0], [10.0, 20.0], 0.5,
            CommonLib.Numerics.InterpolateLinear));
        AssertClose(10.0, CommonLib.Numerics.InterpolateClamp([0.0, 1.0], [10.0, 20.0], -1.0,
            CommonLib.Numerics.InterpolateLinear));
        AssertClose(20.0, CommonLib.Numerics.InterpolateClamp([0.0, 1.0], [10.0, 20.0], 2.0,
            CommonLib.Numerics.InterpolateLinear));
        AssertClose(15.0, CommonLib.Numerics.InterpolateGeneric("linear", [0.0, 1.0], [10.0, 20.0], 0.5));
        AssertClose(15.0, CommonLib.Numerics.InterpolateGeneric("LINEAR", [0.0, 1.0], [10.0, 20.0], 0.5, clamp: true));
        AssertClose(10.0, CommonLib.Numerics.InterpolateGeneric("linear", [0.0, 1.0], [10.0, 20.0], -1.0, clamp: true));
        AssertClose(20.0, CommonLib.Numerics.InterpolateGeneric("lineAR", [0.0, 1.0], [10.0, 20.0], 2.0, clamp: true));
        AssertClose(15.0, CommonLib.Numerics.InterpolateGeneric("POLY", [0.0, 1.0], [10.0, 20.0], 0.5));
        var typeErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.InterpolateGeneric("nope", [0.0, 1.0], [10.0, 20.0], 0.5));
        Assert.StartsWith("Tipo di interpolazione non supportato: nope", typeErr.Message);
        var splineErr = Assert.Throws<ArgumentException>(() =>
            CommonLib.Numerics.InterpolateGeneric("spline", [0.0, 1.0], [10.0, 20.0], 0.5));
        Assert.StartsWith("Servono almeno 3 punti per questo tipo di interpolazione.", splineErr.Message);
        Assert.True(double.IsNaN(CommonLib.Numerics.InterpolatePolynomial([], [], 0.5)));
    }

    [Fact]
    public void Survival_Functions_And_BoUcb_Use_C()
    {
        AssertClose(1.0 - CommonLib.Numerics.ChiCdf(3.0, 1.0), CommonLib.Numerics.ChiSf(3.0, 1.0), 1e-15);
        AssertClose(1.0, CommonLib.Numerics.ChiSf(3.0, -1.0));
        Assert.Throws<ArgumentOutOfRangeException>(() => CommonLib.Numerics.ChiSf(0.0, 1.0));
        AssertClose(1.0 - CommonLib.Numerics.BetaCdf(2.0, 3.0, 0.4), CommonLib.Numerics.BetaSf(2.0, 3.0, 0.4), 1e-15);
        Assert.True(double.IsNaN(CommonLib.Numerics.BetaSf(0.0, 1.0, 0.5)));
        AssertClose(1.0, CommonLib.Numerics.BetaSf(2.0, 3.0, 0.0));
        AssertClose(0.0, CommonLib.Numerics.BetaSf(2.0, 3.0, 1.0));
        AssertClose(1.0 - CommonLib.Numerics.LogisticCdf(0.0, 1.0, 0.5),
            CommonLib.Numerics.LogisticSf(0.0, 1.0, 0.5), 1e-15);
        Assert.True(double.IsNaN(CommonLib.Numerics.LogisticSf(0.0, 0.0, 0.5)));
        AssertClose(1.0 - CommonLib.Numerics.TriangularCdf(0.0, 2.0, 4.0, 1.0),
            CommonLib.Numerics.TriangularSf(0.0, 2.0, 4.0, 1.0), 1e-15);
        Assert.True(double.IsNaN(CommonLib.Numerics.TriangularSf(0.0, 5.0, 4.0, 1.0)));
        AssertClose(0.75, CommonLib.Numerics.UniformSf(0.0, 1.0, 0.25), 1e-15);
        Assert.True(double.IsNaN(CommonLib.Numerics.UniformSf(1.0, 1.0, 0.5)));
        AssertClose(2.0, CommonLib.Numerics.BoUcb(1.0, 2.0, 0.5));
    }

    [Fact]
    public void Percentile_Frazione_Converts_Sul_C()
    {
        var data = Enumerable.Range(1, 100).Select(i => (double)i).ToArray();
        AssertClose(12.0, CommonLib.Numerics.Percentile(data, 0.125));
        AssertClose(50.0, CommonLib.Numerics.Percentile(data, 0.5));
        AssertClose(38.0, CommonLib.Numerics.Percentile(data, 0.375));
    }

    [Fact]
    public void SimdMatrix_Identity_Swap_Equals_Use_C()
    {
        var id = CommonLib.SimdMatrix.Identity(3);
        AssertClose(1.0, id[0, 0]);
        AssertClose(0.0, id[0, 1]);
        AssertClose(1.0, id[2, 2]);

        var m = new CommonLib.SimdMatrix([1.0, 2.0, 3.0, 4.0], 2, 2);
        m.SwapRows(0, 0);
        Assert.Equal([1.0, 2.0, 3.0, 4.0], m.ToArray());
        m.SwapRows(0, 1);
        Assert.Equal([3.0, 4.0, 1.0, 2.0], m.ToArray());
        m.SwapCols(1, 1);
        Assert.Equal([3.0, 4.0, 1.0, 2.0], m.ToArray());
        m.SwapCols(0, 1);
        Assert.Equal([4.0, 3.0, 2.0, 1.0], m.ToArray());
        Assert.True(m.Equals(new CommonLib.SimdMatrix([4.0, 3.0, 2.0, 1.0], 2, 2)));
        Assert.False(m.Equals(new CommonLib.SimdMatrix([4.0, 3.0, 2.0, 0.0], 2, 2)));
    }

    [Fact]
    public void SimdMatrix_Shape_Validation_Is_In_C()
    {
        var m = new CommonLib.SimdMatrix([1.0, 2.0, 3.0, 4.0, 5.0, 6.0], 2, 3);
        var ctorErr = Assert.Throws<ArgumentException>(() => new CommonLib.SimdMatrix([1.0, 2.0, 3.0], 2, 2));
        Assert.StartsWith("Mismatched dimensions", ctorErr.Message);
        var addErr = Assert.Throws<ArgumentException>(() => m + new CommonLib.SimdMatrix([1.0, 2.0], 1, 2));
        Assert.StartsWith("Dimension mismatch", addErr.Message);
        var mulErr = Assert.Throws<ArgumentException>(() => m * new CommonLib.SimdMatrix([1.0, 2.0], 1, 2));
        Assert.StartsWith("Dimension mismatch for matrix multiplication", mulErr.Message);
        var mvecErr = Assert.Throws<ArgumentException>(() => m.Multiply([1.0, 2.0]));
        Assert.StartsWith("Dimension mismatch for matrix-vector multiplication", mvecErr.Message);
        var vecmErr = Assert.Throws<ArgumentException>(() => m.MultiplyFromLeft([1.0, 2.0, 3.0]));
        Assert.StartsWith("Dimension mismatch for vector-matrix multiplication", vecmErr.Message);
        var rowErr = Assert.Throws<ArgumentException>(() => m.AddRowVector([1.0]));
        Assert.StartsWith("Row vector wrong length", rowErr.Message);
        var colErr = Assert.Throws<ArgumentException>(() => m.AddColVector([1.0, 2.0, 3.0]));
        Assert.StartsWith("Col vector wrong length", colErr.Message);
        var ccErr = Assert.Throws<ArgumentException>(() => CommonLib.SimdMatrix.ConcatCols(m, new CommonLib.SimdMatrix([1.0], 1, 1)));
        Assert.StartsWith("Row mismatch", ccErr.Message);
        var crErr = Assert.Throws<ArgumentException>(() => CommonLib.SimdMatrix.ConcatRows(m, new CommonLib.SimdMatrix([1.0], 1, 1)));
        Assert.StartsWith("Column mismatch", crErr.Message);
        var reshapeErr = Assert.Throws<ArgumentException>(() => m.Reshape(2, 2));
        Assert.StartsWith("Total size mismatch", reshapeErr.Message);
        var detErr = Assert.Throws<InvalidOperationException>(() => m.Determinant());
        Assert.StartsWith("Matrix must be square", detErr.Message);
        var invErr = Assert.Throws<InvalidOperationException>(() => m.Inverse());
        Assert.StartsWith("Matrix must be square", invErr.Message);
        var luErr = Assert.Throws<InvalidOperationException>(() => m.LU());
        Assert.StartsWith("LU: Matrix must be square", luErr.Message);
        var cholErr = Assert.Throws<InvalidOperationException>(() => m.Cholesky());
        Assert.StartsWith("Matrix must be square", cholErr.Message);
        var singularInverse = Assert.Throws<InvalidOperationException>(() =>
            new CommonLib.SimdMatrix([1.0, 2.0, 2.0, 4.0], 2, 2).Inverse());
        Assert.StartsWith("Matrix is singular", singularInverse.Message);
        Assert.False(m.IsSymmetric());
        Assert.False(m.Equals(new CommonLib.SimdMatrix([1.0, 2.0], 1, 2)));
    }
}
