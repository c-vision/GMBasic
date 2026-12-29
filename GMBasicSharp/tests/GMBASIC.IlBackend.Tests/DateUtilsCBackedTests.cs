// FILE: tests/GMBASIC.IlBackend.Tests/DateUtilsCBackedTests.cs
// Verifica i kernel data/ora sul runtime C condiviso (gmb_datetime.c).
using CommonLib;
using Xunit;

namespace Basic.IlBackend.Tests;

public class DateUtilsCBackedTests
{
    [Fact]
    public void Serial_Value_Parsing()
    {
        var d = DateUtils.CoreDateSerial(2020, 3, 15);
        Assert.Equal(new DateOnly(2020, 3, 15), d);
        Assert.Equal(new DateOnly(2020, 3, 15), DateUtils.CoreDateValue("2020-03-15"));
        var badDate = Assert.Throws<FormatException>(() => DateUtils.CoreDateValue("non-data"));
        Assert.Equal("String 'non-data' was not recognized as a valid DateTime.", badDate.Message);
        var badSerial = Assert.Throws<ArgumentOutOfRangeException>(() =>
            DateUtils.CoreDateSerial(2020, 2, 30));
        Assert.Contains("Date values out of range.", badSerial.Message);
        Assert.Equal(new TimeOnly(23, 45, 30), DateUtils.CoreTimeSerial(23, 45, 30));
        var badTime = Assert.Throws<ArgumentOutOfRangeException>(() =>
            DateUtils.CoreTimeSerial(24, 0, 0));
        Assert.Contains("Time values out of range.", badTime.Message);
        Assert.Equal("20200315", DateUtils.CoreDtos(new DateTime(2020, 3, 15)));
        Assert.Equal(new DateOnly(2020, 3, 15), DateUtils.CoreStod("20200315"));
        Assert.Equal(DateOnly.MinValue, DateUtils.CoreStod("2020-03-15"));
        Assert.True(DateUtils.CoreCtod("2020-03-15") > 0);
    }

    [Fact]
    public void DateAdd_Diff_And_Calendar()
    {
        var jan31 = new DateTime(2020, 1, 31);
        Assert.Equal(new DateTime(2020, 2, 29), DateUtils.CoreDateAdd("m", 1, jan31));
        Assert.Equal(new DateTime(2020, 3, 20), DateUtils.CoreDateAdd("d", 5, new DateTime(2020, 3, 15)));
        var badAdd = Assert.Throws<ArgumentException>(() => DateUtils.CoreDateAdd("minute", 1, jan31));
        Assert.StartsWith("Invalid interval for DATEADD: 'minute'.", badAdd.Message);
        Assert.Equal(TimeSpan.FromDays(74), DateUtils.CoreDateDiff("d",
            new DateTime(2024, 1, 1), new DateTime(2024, 3, 15)));
        Assert.Equal(TimeSpan.FromDays(74), DateUtils.CoreDateDiff("D",
            new DateTime(2024, 1, 1), new DateTime(2024, 3, 15)));
        Assert.Equal(TimeSpan.FromHours(6), DateUtils.CoreDateDiff("h",
            new DateTime(2024, 1, 1, 0, 0, 0), new DateTime(2024, 1, 1, 6, 0, 0)));
        var tsMin = (TimeSpan)DateUtils.CoreDateDiff("n",
            new DateTime(2024, 1, 1, 0, 0, 0), new DateTime(2024, 1, 1, 0, 30, 0));
        Assert.InRange(tsMin.Ticks, TimeSpan.FromMinutes(30).Ticks - 100,
            TimeSpan.FromMinutes(30).Ticks + 100);
        var tsSec = (TimeSpan)DateUtils.CoreDateDiff("s",
            new DateTime(2024, 1, 1, 0, 0, 0), new DateTime(2024, 1, 1, 0, 0, 45));
        Assert.InRange(tsSec.Ticks, TimeSpan.FromSeconds(45).Ticks - 1000,
            TimeSpan.FromSeconds(45).Ticks + 1000);
        Assert.Equal(4L, DateUtils.CoreDateDiff("y",
            new DateTime(2020, 1, 1), new DateTime(2024, 3, 15)));
        var badDiff = Assert.Throws<ArgumentException>(() => DateUtils.CoreDateDiff("minute",
            jan31, jan31));
        Assert.StartsWith("Invalid interval for DATEDIFF: 'minute'.", badDiff.Message);

        var da = new DateTime(2020, 3, 15);
        Assert.Equal("Sunday", DateUtils.CoreCDow(da));
        Assert.Equal("March", DateUtils.CoreCMonth(da));
        Assert.Equal(1L, DateUtils.CoreWeekday(da));
        Assert.Equal("03-15-2020", DateUtils.CoreDtoc(da));
        Assert.Equal(new DateOnly(2020, 3, 31), DateUtils.CoreEomonth(da, 0));
        Assert.Equal(31, DateUtils.CoreDaysInMonth(da));
        Assert.True(DateUtils.CoreIsLeapYear(new DateTime(2020, 2, 15)));
        Assert.False(DateUtils.CoreIsLeapYear(new DateTime(1900, 2, 15)));
        Assert.Equal(new DateOnly(2020, 3, 1), DateUtils.CoreFirstDayOfMonth(da));
        Assert.Equal(11, DateUtils.CoreIsoWeekOfYear(da));
        Assert.Equal(new DateOnly(2020, 3, 15), DateUtils.CoreDateFromUnixTimestamp(1584230400));
        Assert.Equal(1584230400L, DateUtils.CoreUnixTimestamp(da));
    }
}
