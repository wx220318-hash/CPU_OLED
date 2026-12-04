using System;
using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using FILETIME = System.Runtime.InteropServices.ComTypes.FILETIME;
using LibreHardwareMonitor.Hardware;

internal struct CpuTimes
{
    private readonly ulong idle;
    private readonly ulong kernel;
    private readonly ulong user;

    internal CpuTimes(ulong idle, ulong kernel, ulong user)
    {
        this.idle = idle;
        this.kernel = kernel;
        this.user = user;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    private static extern bool GetSystemTimes(out FILETIME idle, out FILETIME kernel, out FILETIME user);

    private static ulong ReadFileTime(FILETIME time)
    {
        return ((ulong)(uint)time.dwHighDateTime << 32) | (uint)time.dwLowDateTime;
    }

    internal static CpuTimes? Read()
    {
        if (!GetSystemTimes(out FILETIME idle, out FILETIME kernel, out FILETIME user))
            return null;

        return new CpuTimes(ReadFileTime(idle), ReadFileTime(kernel), ReadFileTime(user));
    }

    internal static double? BusyPercent(CpuTimes previous, CpuTimes current)
    {
        if (current.idle < previous.idle || current.kernel < previous.kernel || current.user < previous.user)
            return null;

        ulong idleDelta = current.idle - previous.idle;
        ulong kernelDelta = current.kernel - previous.kernel;
        ulong userDelta = current.user - previous.user;
        double total = (double)kernelDelta + userDelta;
        if (total == 0 || idleDelta > kernelDelta)
            return null;

        return ((double)(kernelDelta - idleDelta) + userDelta) * 100.0 / total;
    }
}

internal sealed class CpuTelemetry : IDisposable
{
    private readonly Computer computer;
    private readonly IHardware cpu;
    private CpuTimes? previousTimes;
    private long previousTime;

    internal CpuTelemetry()
    {
        computer = new Computer { IsCpuEnabled = true };
        computer.Open();
        cpu = computer.Hardware.FirstOrDefault(hardware => hardware.HardwareType == HardwareType.Cpu);
        previousTimes = CpuTimes.Read();
        previousTime = Stopwatch.GetTimestamp();
    }

    internal void Read(out double? usage, out double? temperature)
    {
        CpuTimes? currentTimes = CpuTimes.Read();
        long now = Stopwatch.GetTimestamp();
        long elapsed = now - previousTime;
        usage = previousTimes.HasValue && currentTimes.HasValue && elapsed <= Stopwatch.Frequency * 5 / 2
            ? CpuTimes.BusyPercent(previousTimes.Value, currentTimes.Value)
            : null;
        previousTimes = currentTimes;
        previousTime = now;

        temperature = TryReadTemperature(ReadPackageTemperature);
    }

    private double? ReadPackageTemperature()
    {
        cpu?.Update();
        return cpu?.Sensors.FirstOrDefault(sensor =>
            sensor.SensorType == SensorType.Temperature && sensor.Name == "CPU Package")?.Value;
    }

    internal static double? TryReadTemperature(Func<double?> read)
    {
        try
        {
            return read();
        }
        catch (Exception error) when (error is Win32Exception || error is IOException ||
                                      error is UnauthorizedAccessException || error is InvalidOperationException)
        {
            return null;
        }
    }

    public void Dispose()
    {
        computer.Close();
    }
}
