using System;
using System.Runtime.InteropServices;

internal sealed class GpuTelemetry : IDisposable
{
    private const string LibraryName = "nvml.dll";
    private const int Success = 0;
    private const uint FirstAdapter = 0;
    private const uint CoreTemperature = 0;

    private bool initialized;
    private bool libraryAvailable = true;

    [StructLayout(LayoutKind.Sequential)]
    private struct NvmlUtilization
    {
        internal uint Gpu;
        internal uint Memory;
    }

    [DllImport(LibraryName, CallingConvention = CallingConvention.Cdecl)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    private static extern int nvmlInit_v2();

    [DllImport(LibraryName, CallingConvention = CallingConvention.Cdecl)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    private static extern int nvmlShutdown();

    [DllImport(LibraryName, CallingConvention = CallingConvention.Cdecl)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    private static extern int nvmlDeviceGetHandleByIndex_v2(uint index, out IntPtr device);

    [DllImport(LibraryName, CallingConvention = CallingConvention.Cdecl)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    private static extern int nvmlDeviceGetUtilizationRates(IntPtr device, out NvmlUtilization utilization);

    [DllImport(LibraryName, CallingConvention = CallingConvention.Cdecl)]
    [DefaultDllImportSearchPaths(DllImportSearchPath.System32)]
    private static extern int nvmlDeviceGetTemperature(IntPtr device, uint sensor, out uint degreesCelsius);

    internal void Read(out double? usage, out double? temperature)
    {
        usage = null;
        temperature = null;
        if (!libraryAvailable)
            return;

        try
        {
            if (!initialized)
                initialized = nvmlInit_v2() == Success;

            if (!initialized || nvmlDeviceGetHandleByIndex_v2(FirstAdapter, out IntPtr device) != Success)
                return;

            if (nvmlDeviceGetUtilizationRates(device, out NvmlUtilization utilization) == Success)
                usage = utilization.Gpu;

            if (nvmlDeviceGetTemperature(device, CoreTemperature, out uint degreesCelsius) == Success)
                temperature = degreesCelsius;
        }
        catch (Exception error) when (error is DllNotFoundException || error is EntryPointNotFoundException ||
                                      error is BadImageFormatException)
        {
            libraryAvailable = false;
            usage = null;
            temperature = null;
        }
    }

    public void Dispose()
    {
        if (initialized)
        {
            nvmlShutdown();
            initialized = false;
        }
    }
}
