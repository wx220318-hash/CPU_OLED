using System;
using System.Globalization;

internal static class TelemetryFrame
{
    internal static string Encode(double? usage, double? temperature)
    {
        return Encode("CPU", usage, temperature);
    }

    internal static string EncodeGpu(double? usage, double? temperature)
    {
        return Encode("GPU", usage, temperature);
    }

    private static string Encode(string device, double? usage, double? temperature)
    {
        if (!IsInRange(usage, 100) || !IsInRange(temperature, 125))
            return null;

        int usagePercent = (int)Math.Round(usage.Value, MidpointRounding.AwayFromZero);
        int degreesCelsius = (int)Math.Round(temperature.Value, MidpointRounding.AwayFromZero);
        string payload = String.Format(CultureInfo.InvariantCulture, "{0},{1:D3},{2:D3}",
                                       device, usagePercent, degreesCelsius);
        return "@" + payload + "*" + CalculateCrc(payload).ToString("X2", CultureInfo.InvariantCulture) + "\n";
    }

    private static bool IsInRange(double? value, int maximum)
    {
        // The comparisons also reject infinities and NaN.
        return value.HasValue && value.Value >= 0 && value.Value <= maximum;
    }

    private static byte CalculateCrc(string payload)
    {
        byte crc = 0;
        foreach (char character in payload)
        {
            crc ^= (byte)character;
            for (int bit = 0; bit < 8; ++bit)
                crc = (byte)(((crc & 0x80) == 0) ? crc << 1 : (crc << 1) ^ 0x07);
        }
        return crc;
    }
}
