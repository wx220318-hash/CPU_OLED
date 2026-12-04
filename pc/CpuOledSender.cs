using System;
using System.Diagnostics;
using System.IO;
using System.IO.Ports;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

[assembly: System.Reflection.AssemblyVersion("1.1.0.0")]
[assembly: System.Reflection.AssemblyFileVersion("1.1.0.0")]

internal static class CpuOledSender
{
    private const string DefaultPort = "COM7";
    private const int BaudRate = 115200;
    private const int SamplePeriodMs = 1000;
    private static readonly string Version = typeof(CpuOledSender).Assembly.GetName().Version.ToString(3);

    private static int Main(string[] args)
    {
        if (args.Length == 1 && args[0] == "--help")
        {
            PrintUsage();
            return 0;
        }

        bool probe = args.Length == 1 && args[0] == "--probe";
        string portName = args.Length == 1 ? args[0].ToUpperInvariant() : DefaultPort;
        if (args.Length > 1 || (!probe && !Regex.IsMatch(portName, @"^COM[1-9][0-9]*$")))
        {
            PrintUsage();
            return 2;
        }

        using (var stop = new ManualResetEvent(false))
        {
            ConsoleCancelEventHandler cancel = (sender, eventArgs) =>
            {
                eventArgs.Cancel = true;
                stop.Set();
            };
            Console.CancelKeyPress += cancel;
            try
            {
                using (var cpu = new CpuTelemetry())
                using (var gpu = new GpuTelemetry())
                {
                    return probe ? Probe(cpu, gpu, stop) : Send(cpu, gpu, portName, stop);
                }
            }
            catch (Exception error)
            {
                Console.Error.WriteLine("Could not read telemetry: " + error.Message);
                return 1;
            }
            finally
            {
                Console.CancelKeyPress -= cancel;
            }
        }
    }

    private static void PrintUsage()
    {
        Console.WriteLine("CPU OLED v" + Version);
        Console.WriteLine("CpuOledSender.exe [COM7 | --probe | --help]");
        Console.WriteLine("Default: COM7, 115200 8N1, CPU and NVIDIA GPU sampled every second. Ctrl+C stops sending.");
        Console.WriteLine("--probe reads 3 samples without opening a serial port.");
    }

    private static void ReadFrames(CpuTelemetry cpu, GpuTelemetry gpu, out string cpuFrame, out string gpuFrame)
    {
        cpu.Read(out double? cpuUsage, out double? cpuTemperature);
        gpu.Read(out double? gpuUsage, out double? gpuTemperature);
        cpuFrame = TelemetryFrame.Encode(cpuUsage, cpuTemperature);
        gpuFrame = TelemetryFrame.EncodeGpu(gpuUsage, gpuTemperature);
    }

    private static int Probe(CpuTelemetry cpu, GpuTelemetry gpu, WaitHandle stop)
    {
        int validCpuSamples = 0;
        for (int index = 0; index < 3 && !stop.WaitOne(SamplePeriodMs); ++index)
        {
            ReadFrames(cpu, gpu, out string cpuFrame, out string gpuFrame);
            if (cpuFrame != null)
                ++validCpuSamples;
            Console.WriteLine(cpuFrame?.TrimEnd('\n') ?? "CPU sample unavailable.");
            Console.WriteLine(gpuFrame?.TrimEnd('\n') ?? "NVIDIA GPU sample unavailable.");
        }

        if (validCpuSamples == 0)
            Console.Error.WriteLine("No CPU sample. Run as administrator and check PawnIO if CPU Package is unavailable.");
        return validCpuSamples > 0 ? 0 : 1;
    }

    private static int Send(CpuTelemetry cpu, GpuTelemetry gpu, string portName, WaitHandle stop)
    {
        Console.WriteLine("CPU OLED v{0} on {1} at {2} baud. Ctrl+C to stop.", Version, portName, BaudRate);
        SerialPort serial = null;
        string lastMessage = null;
        int delay = SamplePeriodMs;
        try
        {
            while (!stop.WaitOne(delay))
            {
                Stopwatch clock = Stopwatch.StartNew();
                ReadFrames(cpu, gpu, out string cpuFrame, out string gpuFrame);
                if (cpuFrame == null && gpuFrame == null)
                {
                    PrintStatus(ref lastMessage,
                        "Waiting for CPU or GPU data. Run as administrator for CPU Package access.");
                }
                else
                {
                    try
                    {
                        if (serial == null)
                            serial = OpenPort(portName);
                        serial.Write(cpuFrame + gpuFrame);
                        string status = cpuFrame == null
                            ? "Sending GPU data. Run as administrator for CPU Package access."
                            : gpuFrame == null ? "Sending CPU data. NVIDIA GPU readings unavailable."
                                               : "Sending live CPU and GPU data.";
                        PrintStatus(ref lastMessage, status);
                    }
                    catch (Exception error) when (IsSerialError(error))
                    {
                        ClosePort(serial);
                        serial = null;
                        PrintStatus(ref lastMessage, portName + ": " + error.Message + " Retrying.");
                    }
                }
                delay = (int)Math.Max(0, SamplePeriodMs - clock.ElapsedMilliseconds);
            }
        }
        finally
        {
            ClosePort(serial);
        }
        return 0;
    }

    private static SerialPort OpenPort(string name)
    {
        var serial = new SerialPort(name, BaudRate, Parity.None, 8, StopBits.One)
        {
            Encoding = Encoding.ASCII,
            Handshake = Handshake.None,
            DtrEnable = false,
            RtsEnable = false,
            WriteTimeout = 400
        };

        try
        {
            serial.Open();
            return serial;
        }
        catch
        {
            ClosePort(serial);
            throw;
        }
    }

    private static bool IsSerialError(Exception error)
    {
        return error is IOException || error is UnauthorizedAccessException ||
               error is InvalidOperationException || error is TimeoutException || error is ArgumentException;
    }

    private static void ClosePort(SerialPort serial)
    {
        try
        {
            serial?.Dispose();
        }
        catch (IOException)
        {
            // Removing the USB adapter can invalidate the device handle before close.
        }
    }

    private static void PrintStatus(ref string previous, string current)
    {
        if (current != previous)
        {
            Console.WriteLine(current);
            previous = current;
        }
    }
}
