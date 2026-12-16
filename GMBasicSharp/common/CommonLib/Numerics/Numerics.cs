// FILE: StdLib.Numerics.cs — facciata C-backed dei kernel scalari (`gmb_anf_*` via MathNative.cs).

namespace CommonLib;

public static partial class Numerics
{
    public static double Add(double a, double b) => MathNative.Add(a, b);
    public static double Sub(double a, double b) => MathNative.Sub(a, b);
    public static double Mul(double a, double b) => MathNative.Mul(a, b);
    public static double Div(double a, double b) => MathNative.Div(a, b);
    public static double Mod(double a, double b) => MathNative.Mod(a, b);
    public static double Pow(double a, double b) => MathNative.Pow(a, b);
    public static double Neg(double a) => MathNative.Neg(a);
    public static int Compare(double a, double b) => MathNative.Compare(a, b);
    public static bool IsZero(double v) => MathNative.IsZero(v) != 0;
    public static double Clamp(double v, double min, double max) => MathNative.ClampScalar(v, min, max);
    public static long Floor(double v) => MathNative.Floor(v);
    public static long Ceiling(double v) => MathNative.Ceiling(v);
    public static long Round(double v) => MathNative.Round(v);
    public static long Truncate(double v) => MathNative.Truncate(v);
    public static double Abs(double v) => MathNative.Abs(v);
    public static double Sqrt(double v) => MathNative.Sqrt(v);
    public static double Sin(double v) => MathNative.Sin(v);
    public static double Cos(double v) => MathNative.Cos(v);
    public static double Tan(double v) => MathNative.Tan(v);
    public static double Atan2(double y, double x) => MathNative.Atan2(y, x);
    public static double Log(double v) => MathNative.Log(v);
    public static double Log10(double v) => MathNative.Log10(v);
    public static double Exp(double v) => MathNative.Exp(v);
    public static double Min(double a, double b) => MathNative.MinScalar(a, b);
    public static double Max(double a, double b) => MathNative.MaxScalar(a, b);
    public static double DegreesToRadians(double deg) => MathNative.DegreesToRadians(deg);
    public static double RadiansToDegrees(double rad) => MathNative.RadiansToDegrees(rad);
    public static long GreatestCommonDivisor(long a, long b) => MathNative.Gcd(a, b);
    public static long LeastCommonMultiple(long a, long b) => MathNative.Lcm(a, b);
    public static double Average(double[] values) => MathNative.Average(values, values.Length);
    public static double Sum(double[] values) => MathNative.Sum(values, values.Length);
    public static double Factorial(long n) => MathNative.FactorialDouble(n);
}
