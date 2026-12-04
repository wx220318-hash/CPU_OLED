using System;

internal static class HostTest
{
    private static int failures;
    private static int checks;

    private static void Expect(bool condition, string name)
    {
        ++checks;
        if (!condition)
        {
            ++failures;
            Console.Error.WriteLine("FAIL: " + name);
        }
    }

    internal static int Main()
    {
        Expect(TelemetryFrame.Encode(37.4, 55.5) == "@CPU,037,056*B1\n", "fixed-width invariant ASCII and CRC");
        Expect(TelemetryFrame.Encode(0, 0) == "@CPU,000,000*B0\n", "valid zero load and temperature");
        Expect(TelemetryFrame.Encode(100, 125) == "@CPU,100,125*35\n", "valid upper limits");
        Expect(TelemetryFrame.Encode(42, null) == null, "missing temperature suppresses the frame");
        Expect(TelemetryFrame.Encode(null, 61) == null, "missing load suppresses the frame");
        Expect(TelemetryFrame.Encode(1, Double.NaN) == null, "non-finite temperature suppresses the frame");
        Expect(TelemetryFrame.Encode(Double.PositiveInfinity, 61) == null, "non-finite load suppresses the frame");
        Expect(TelemetryFrame.Encode(100.01, 61) == null, "out-of-range load suppresses the frame");
        Expect(TelemetryFrame.Encode(10, -0.01) == null, "out-of-range temperature suppresses the frame");
        Expect(TelemetryFrame.Encode(10, 125.01) == null, "too-high temperature suppresses the frame");

        var previous = new CpuTimes(100, 200, 300);
        Expect(CpuTimes.BusyPercent(previous, new CpuTimes(125, 250, 350)) == 75.0, "kernel time includes idle");
        Expect(CpuTimes.BusyPercent(previous, new CpuTimes(200, 300, 300)) == 0.0, "entire interval idle");
        Expect(CpuTimes.BusyPercent(previous, new CpuTimes(100, 300, 300)) == 100.0, "entire interval busy");
        Expect(CpuTimes.BusyPercent(previous, previous) == null, "zero elapsed CPU time");
        Expect(CpuTimes.BusyPercent(previous, new CpuTimes(99, 300, 400)) == null, "non-increasing counters");
        Expect(CpuTimes.BusyPercent(previous, new CpuTimes(200, 210, 310)) == null, "inconsistent counters");

        int attempts = 0;
        Func<double?> temperature = () =>
        {
            if (++attempts == 1)
                throw new System.ComponentModel.Win32Exception(6);
            return 56;
        };
        try
        {
            Expect(TelemetryFrame.Encode(37, CpuTelemetry.TryReadTemperature(temperature)) == null,
                "recoverable sensor failure suppresses only the affected frame");
        }
        catch (System.ComponentModel.Win32Exception)
        {
            Expect(false, "recoverable sensor failure escaped and would stop the sender");
        }
        Expect(TelemetryFrame.Encode(37, CpuTelemetry.TryReadTemperature(temperature)) == "@CPU,037,056*B1\n",
            "next successful sample resumes output");

        Expect(TelemetryFrame.EncodeGpu(72, 64) == "@GPU,072,064*B5\n", "GPU frame source and CRC");
        Expect(TelemetryFrame.EncodeGpu(0, 52) == "@GPU,000,052*83\n", "idle GPU has valid zero load");
        Expect(TelemetryFrame.EncodeGpu(12, null) == null, "missing GPU temperature suppresses only its frame");
        Expect(TelemetryFrame.EncodeGpu(null, 64) == null, "missing GPU load suppresses only its frame");
        Expect(TelemetryFrame.EncodeGpu(Double.NaN, 64) == null, "invalid GPU load suppresses its frame");

        Console.WriteLine("Windows telemetry: {0}/{1} passed", checks - failures, checks);
        return failures == 0 ? 0 : 1;
    }
}
