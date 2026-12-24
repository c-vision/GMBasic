// FILE: tests/GMBASIC.IlBackend.Tests/FormatCBackedTests.cs
// Verifica il kernel FORMAT sul runtime C condiviso (gmb_format.c).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class FormatCBackedTests
{
    [Fact]
    public void FormatValue_Numeric_And_Sections()
    {
        Assert.Equal("1,234.50", FormatUtils.FormatValue(1234.5, "#,##0.00"));
        Assert.Equal("(1,234.50)", FormatUtils.FormatValue(-1234.5, "#,##0.00;(#,##0.00)"));
        Assert.Equal("ZERO", FormatUtils.FormatValue(0, "#,##0.00;(#,##0.00);ZERO"));
        Assert.Equal("12.3%", FormatUtils.FormatValue(0.1234, "0.0%"));
        Assert.Equal("01234", FormatUtils.FormatValue(1234, "00000"));
        Assert.Equal("Yes", FormatUtils.FormatValue(1, "Yes;No"));
        Assert.Equal("No", FormatUtils.FormatValue(0, "Yes;No"));
        Assert.Equal("7.3", FormatUtils.FormatValue(7.25, "0.0"));
        Assert.Equal("12.5", FormatUtils.FormatValue(12.5, "0.0"));
    }

    [Fact]
    public void FormatValue_DateTime_And_String_Canon()
    {
        var d = new DateTime(2026, 1, 2, 3, 4, 5);
        Assert.Equal("02/01/2026 03:04:05", FormatUtils.FormatValue(d, "dd/MM/yyyy HH:mm:ss"));
        Assert.Equal("2026-01-02", FormatUtils.FormatValue(new DateOnly(2026, 1, 2), "yyyy-MM-dd"));
        Assert.Equal("2026-01-02T03:04:05", FormatUtils.FormatValue(d, "yyyy-MM-ddTHH:mm:ss"));
        Assert.Equal("Thursday, 25 December 2025", FormatUtils.FormatValue(
            new DateTime(2025, 12, 25), "dddd, d MMMM yyyy"));
        Assert.Equal("15/06/2024", FormatUtils.FormatValue("15/06/2024", "HH:mm:ss"));
        Assert.Equal("18:30:00", FormatUtils.FormatValue("18:30:00", "HH:mm:ss"));
    }

    [Fact]
    public void FormatValue_Boolean_And_Public_Helpers()
    {
        Assert.Equal(" Si ", FormatUtils.FormatValue(true, " Si ; No "));
        Assert.Equal(" No ", FormatUtils.FormatValue(false, " Si ; No "));
        Assert.Equal("Sì", FormatUtils.FormatBoolean(true, "'Sì';'No'"));
        Assert.Equal("", FormatUtils.FormatBoolean(false, "Sì"));
        Assert.True(FormatUtils.ContainsDateTimeTokens("yyyy-MM-dd"));
        Assert.False(FormatUtils.ContainsDateTimeTokens("0.00"));
        Assert.True(FormatUtils.IsBooleanFormat("Yes;No"));
        Assert.Equal("yyyy", FormatUtils.GetNextDateTimeToken("yyyy-MM", 0));
        Assert.Equal("02", FormatUtils.FormatSingleDateTimeToken(
            new DateTime(2026, 1, 2), "dd", System.Globalization.CultureInfo.InvariantCulture));
        Assert.Equal("1234.50", FormatUtils.FormatNumeric(1234.5, "0.00"));
        Assert.Equal("1,234.50", FormatUtils.FormatNumberWithMask(-1234.5, "#,##0.00"));
        Assert.Equal("1", FormatUtils.FormatValue(TimeSpan.FromDays(1), "0"));
        Assert.Equal("00:00", FormatUtils.FormatValue(TimeSpan.FromDays(1), "HH:mm"));
        Assert.Equal("01:02:03", FormatUtils.FormatValue(new TimeOnly(1, 2, 3), "HH:mm:ss"));
        Assert.Equal("0.5", FormatUtils.FormatValue(new TimeOnly(12, 0), "0.0"));
    }
}
