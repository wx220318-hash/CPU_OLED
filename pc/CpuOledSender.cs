using System;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Ports;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

internal static class CpuOledSender
{
    private const string DefaultPort = "COM7";
    private const int BaudRate = 115200;
    private const int SamplePeriodMs = 1000;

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
                using (var telemetry = new CpuTelemetry())
                {
                    return probe ? Probe(telemetry, stop) : Send(telemetry, portName, stop);
                }
            }
            catch (Exception error)
            {
                Console.Error.WriteLine("Could not read CPU telemetry: " + error.Message);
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
        Console.WriteLine("CpuOledSender.exe [COM7 | --probe | --help]");
        Console.WriteLine("Default: COM7, 115200 8N1, one live sample per second. Ctrl+C stops sending.");
        Console.WriteLine("--probe reads 3 samples without opening a serial port.");
    }

    private static int Probe(CpuTelemetry telemetry, WaitHandle stop)
    {
        int validSamples = 0;
        for (int index = 0; index < 3 && !stop.WaitOne(SamplePeriodMs); ++index)
        {
            telemetry.Read(out double? usage, out double? temperature);
            string frame = TelemetryFrame.Encode(usage, temperature);
            Console.WriteLine("CPU load {0}% | CPU Package {1} C", FormatValue(usage), FormatValue(temperature));
            if (frame != null)
            {
                ++validSamples;
                Console.WriteLine(frame.TrimEnd('\n'));
            }
        }
        if (validSamples == 0)
            Console.Error.WriteLine("No complete sample. If CPU Package is unavailable, run as administrator and check PawnIO.");
        return validSamples > 0 ? 0 : 1;
    }

    private static string FormatValue(double? value)
    {
        return value?.ToString("0.0", CultureInfo.InvariantCulture) ?? "unavailable";
    }

    private static int Send(CpuTelemetry telemetry, string portName, WaitHandle stop)
    {
        Console.WriteLine("CPU OLED on {0} at {1} baud. Ctrl+C to stop.", portName, BaudRate);
        SerialPort serial = null;
        string lastMessage = null;
        int delay = SamplePeriodMs;
        try
        {
            while (!stop.WaitOne(delay))
            {
                Stopwatch clock = Stopwatch.StartNew();
                telemetry.Read(out double? usage, out double? temperature);
                string frame = TelemetryFrame.Encode(usage, temperature);
                if (frame == null)
                {
                    PrintStatus(ref lastMessage,
                        "Waiting for CPU load and CPU Package. If temperature stays unavailable, run as administrator and check PawnIO.");
                }
                else
                {
                    try
                    {
                        if (serial == null)
                            serial = OpenPort(portName);
                        serial.Write(frame);
                        PrintStatus(ref lastMessage, "Sending live CPU load and CPU Package temperature.");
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
