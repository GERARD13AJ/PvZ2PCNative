using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

public sealed class RuntimeDiagnostics
{
    public string? LastDiagnostic { get; private set; }
    public DateTime? LastDiagnosticUtc { get; private set; }
    public string? LastNonFatalDiagnostic { get; private set; }
    public DateTime? LastNonFatalDiagnosticUtc { get; private set; }
    public string? FatalException { get; private set; }
    public DateTime? FatalExceptionUtc { get; private set; }
    public string? FatalExceptionCode { get; private set; }
    public string? FatalExceptionAddress { get; private set; }
    public string? FatalExceptionThread { get; private set; }

    public void Record(string line)
    {
        DateTime now = DateTime.UtcNow;
        bool fatal = LooksLikeFatalException(line);
        bool failure = LooksLikeRuntimeFailure(line);

        if (fatal)
        {
            FatalException = line;
            FatalExceptionUtc = now;
            Match code = Regex.Match(line, @"(?i)\b(0x[0-9a-f]{8})\b");
            Match address = Regex.Match(line, @"(?i)\bat\s+(0x[0-9a-f]+|[0-9a-f]{8,16})\b");
            Match thread = Regex.Match(line, @"(?i)\bthread\s+(?:id\s*=?\s*)?(\d+)");
            if (code.Success) FatalExceptionCode = code.Groups[1].Value;
            if (address.Success) FatalExceptionAddress = address.Groups[1].Value;
            if (thread.Success) FatalExceptionThread = thread.Groups[1].Value;
        }
        else if (failure)
        {
            LastNonFatalDiagnostic = line;
            LastNonFatalDiagnosticUtc = now;
        }

        if (fatal || failure)
        {
            LastDiagnostic = line;
            LastDiagnosticUtc = now;
        }
    }

    public double? AgeSeconds(DateTime? utc, DateTime endedUtc) =>
        utc.HasValue ? Math.Max(0, (endedUtc - utc.Value).TotalSeconds) : null;

    public static bool LooksLikeRuntimeFailure(string line)
    {
        string value = line.ToLowerInvariant();
        return value.Contains("error") || value.Contains("fatal") || value.Contains("failed") ||
               value.Contains("missing") || value.Contains("abort") || value.Contains("not found");
    }

    public static bool LooksLikeFatalException(string line)
    {
        string value = line.ToLowerInvariant();
        return value.Contains("[crash] host exception") ||
               value.Contains("access violation") ||
               value.Contains("0xc0000005") ||
               value.Contains("stack overflow") ||
               value.Contains("illegal instruction");
    }
}
