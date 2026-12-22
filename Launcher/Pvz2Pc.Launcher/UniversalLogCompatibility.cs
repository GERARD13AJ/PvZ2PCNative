using System;
using System.IO;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

/* Version-independent compatibility detection for PvZ2 PC Native logs.
 * Reads only metadata comments; never executes data from the log. */
public static class UniversalLogCompatibility
{
    public const string StateCompatibleVerified = "compatible_verified";
    public const string StateCompatiblePartial = "compatible_partial";
    public const string StateUnknownVersion = "unknown_version";
    public const string StateGenericOnly = "generic_only";
    public const string StateAdapterPending = "adapter_pending";
    public const string StateIncompatibleFormat = "incompatible_format";

    public static string Detect(string path)
    {
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
            return StateIncompatibleFormat;

        string? version = null;
        string? format = null;
        bool hasColumns = false;
        int longLines = 0;
        bool isJsonl = false;
        try
        {
            foreach (string raw in File.ReadLines(path))
            {
                string t = raw.Trim();
                if (t.StartsWith("{"))
                {
                    isJsonl = true;
                    if (version == null)
                    {
                        var vj = Regex.Match(t, @"""version""\s*:\s*""([^""]+)""");
                        if (vj.Success) version = vj.Groups[1].Value;
                    }
                    if (format == null)
                    {
                        var fj = Regex.Match(t, @"""format""\s*:\s*(\d+)");
                        if (fj.Success) format = fj.Groups[1].Value;
                    }
                    if (raw.Length > 8192) longLines++;
                    continue;
                }
                if (raw.StartsWith("#"))
                {
                    if (raw.Contains("columns:")) hasColumns = true;
                    var vm = Regex.Match(raw, @"version=""?([^""\s]+)""?");
                    if (vm.Success && version == null) version = vm.Groups[1].Value;
                    var fm = Regex.Match(raw, @"format=(\d+)");
                    if (fm.Success && format == null) format = fm.Groups[1].Value;
                }
                else if (raw.Length > 8192)
                {
                    longLines++;
                }
            }
        }
        catch (IOException)
        {
            return StateIncompatibleFormat;
        }
        catch (UnauthorizedAccessException)
        {
            return StateIncompatibleFormat;
        }

        if (!isJsonl && !hasColumns && format == null)
            return StateIncompatibleFormat;
        if (isJsonl && format == null && version == null)
            return StateIncompatibleFormat;

        if (string.IsNullOrWhiteSpace(version))
            return StateGenericOnly;

        // Known verified versions (keep in sync with tools/log_universal.py).
        if (version == "13.5.2-row-arm32" || version == "8.8.1-row-arm32")
            return StateCompatibleVerified;

        return StateUnknownVersion;
    }

    public static string Describe(string state) => state switch
    {
        StateCompatibleVerified => "Compatible y verificada",
        StateCompatiblePartial => "Compatible parcialmente",
        StateUnknownVersion => "Version desconocida (diagnostico generico)",
        StateGenericOnly => "Solo diagnostico generico",
        StateAdapterPending => "Adaptador pendiente de investigar",
        StateIncompatibleFormat => "Formato de log no compatible",
        _ => "Desconocido",
    };
}
