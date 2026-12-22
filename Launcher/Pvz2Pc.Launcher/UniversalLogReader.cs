using System.Text.Json;
using System.Text.RegularExpressions;

namespace Pvz2Pc.Launcher;

public sealed class LogEntry
{
    public string TsUtc { get; set; } = "";
    public double MonoS { get; set; }
    public long? Seq { get; set; }
    public string? SessionId { get; set; }
    public int? ThreadId { get; set; }
    public int? Frame { get; set; }
    public string Category { get; set; } = "";
    public string Event { get; set; } = "";
    public string Severity { get; set; } = "info";
    public string Details { get; set; } = "";
    public string EntityId { get; set; } = "";
    public string EmitterId { get; set; } = "";
    public string ParticleId { get; set; } = "";
    public string ParticleType { get; set; } = "";
    public Dictionary<string, string> Fields { get; set; } = new();
    public string Raw { get; set; } = "";
}

public static class UniversalLogReader
{
    private static readonly Regex TextLine = new(
        @"^\S+\s+\+\S+\s+f=\d+\s+t=\d+\s+(\S+)\s+(\S+)\s*:\s*(.*)$",
        RegexOptions.Compiled);

    public static (List<LogEntry> Entries, string Compatibility) Load(string path)
    {
        var entries = new List<LogEntry>();
        if (string.IsNullOrWhiteSpace(path) || !File.Exists(path))
            return (entries, UniversalLogCompatibility.Detect(path));

        bool isJsonl = false;
        try
        {
            using var sr = new StreamReader(path);
            string? first = sr.ReadLine();
            if (first != null && first.TrimStart().StartsWith("{")) isJsonl = true;
        }
        catch { }

        if (isJsonl)
        {
            foreach (string raw in File.ReadLines(path))
            {
                string t = raw.Trim();
                if (t.Length == 0) continue;
                if (!t.StartsWith("{")) continue;
                try
                {
                    using var doc = JsonDocument.Parse(t);
                    var r = doc.RootElement;
                    var e = new LogEntry { Raw = t };
                    if (r.TryGetProperty("ts_utc", out var ts)) e.TsUtc = ts.GetString() ?? "";
                    if (r.TryGetProperty("mono_s", out var ms) && ms.ValueKind == JsonValueKind.Number) e.MonoS = ms.GetDouble();
                    if (r.TryGetProperty("seq", out var sq) && sq.ValueKind == JsonValueKind.Number) e.Seq = sq.GetInt64();
                    if (r.TryGetProperty("session_id", out var sid) && sid.ValueKind != JsonValueKind.Null) e.SessionId = sid.GetString();
                    if (r.TryGetProperty("thread_id", out var tid) && tid.ValueKind == JsonValueKind.Number) e.ThreadId = tid.GetInt32();
                    if (r.TryGetProperty("frame", out var fr) && fr.ValueKind == JsonValueKind.Number) e.Frame = fr.GetInt32();
                    if (r.TryGetProperty("category", out var cat)) e.Category = cat.GetString() ?? "";
                    if (r.TryGetProperty("event", out var ev)) e.Event = ev.GetString() ?? "";
                    if (r.TryGetProperty("severity", out var sev)) e.Severity = sev.GetString() ?? "info";
                    if (r.TryGetProperty("details", out var det)) e.Details = det.GetString() ?? "";
                    if (r.TryGetProperty("entity_id", out var ent) && ent.ValueKind != JsonValueKind.Null) e.EntityId = ent.GetString() ?? "";
                    if (r.TryGetProperty("emitter_id", out var em) && em.ValueKind != JsonValueKind.Null) e.EmitterId = em.GetString() ?? "";
                    if (r.TryGetProperty("particle_id", out var pid) && pid.ValueKind != JsonValueKind.Null) e.ParticleId = pid.GetString() ?? "";
                    if (r.TryGetProperty("particle_type", out var pt) && pt.ValueKind != JsonValueKind.Null) e.ParticleType = pt.GetString() ?? "";
                    if (r.TryGetProperty("fields", out var flds) && flds.ValueKind == JsonValueKind.Object)
                    {
                        foreach (var p2 in flds.EnumerateObject())
                            e.Fields[p2.Name] = p2.Value.ToString();
                        if (e.EntityId.Length == 0 && e.Fields.TryGetValue("entity", out var v)) e.EntityId = v;
                        if (e.EntityId.Length == 0 && e.Fields.TryGetValue("entity_id", out v)) e.EntityId = v;
                        if (e.EmitterId.Length == 0 && e.Fields.TryGetValue("emitter", out v)) e.EmitterId = v;
                        if (e.EmitterId.Length == 0 && e.Fields.TryGetValue("emitter_id", out v)) e.EmitterId = v;
                        if (e.ParticleId.Length == 0 && e.Fields.TryGetValue("particle", out v)) e.ParticleId = v;
                        if (e.ParticleId.Length == 0 && e.Fields.TryGetValue("particle_id", out v)) e.ParticleId = v;
                        if (e.ParticleType.Length == 0 && e.Fields.TryGetValue("particle_type", out v)) e.ParticleType = v;
                        if (e.ParticleType.Length == 0 && e.Fields.TryGetValue("type", out v)) e.ParticleType = v;
                    }
                    entries.Add(e);
                }
                catch { /* skip malformed line */ }
            }
        }
        else
        {
            foreach (string raw in File.ReadLines(path))
            {
                if (raw.StartsWith("#")) continue;
                var m = TextLine.Match(raw);
                if (!m.Success) continue;
                var e = new LogEntry { Raw = raw, Category = m.Groups[1].Value, Event = m.Groups[2].Value, Details = m.Groups[3].Value };
                // try to extract seq/cid from details
                var sm = Regex.Match(e.Details, @"seq=(\d+)");
                if (sm.Success && long.TryParse(sm.Groups[1].Value, out var sq)) e.Seq = sq;
                var cidm = Regex.Match(e.Details, @"cid=(\d+)");
                // ts from start of line
                var tsm = Regex.Match(raw, @"^(\S+)");
                if (tsm.Success) e.TsUtc = tsm.Groups[1].Value;
                var em = Regex.Match(raw, @"\+\s*(\d+)\.(\d+)s");
                if (em.Success && double.TryParse(em.Groups[1].Value + "." + em.Groups[2].Value, System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out var mono))
                    e.MonoS = mono;
                var fm = Regex.Match(raw, @"f=(\d+)");
                if (fm.Success && int.TryParse(fm.Groups[1].Value, out var f)) e.Frame = f;
                var tm = Regex.Match(raw, @"t=(\d+)");
                if (tm.Success && int.TryParse(tm.Groups[1].Value, out var t)) e.ThreadId = t;
                // severity
                e.Severity = UniversalLogCompatibility.Detect(path) == "x" ? "info" : e.Severity;
                if (e.Category == "CRASH") e.Severity = "fatal";
                else if (e.Category == "ERROR") e.Severity = "error";
                // particle-ish fields from details
                var emm = Regex.Match(e.Details, @"emitter=(\S+)");
                if (emm.Success) e.EmitterId = emm.Groups[1].Value.TrimEnd(',');
                var pm = Regex.Match(e.Details, @"particle=(\S+)");
                if (pm.Success) e.ParticleId = pm.Groups[1].Value.TrimEnd(',');
                entries.Add(e);
            }
        }

        return (entries, UniversalLogCompatibility.Detect(path));
    }

    public static Dictionary<string, int> ParticleByEmitter(IEnumerable<LogEntry> entries)
    {
        var d = new Dictionary<string, int>();
        foreach (var e in entries)
        {
            if (string.IsNullOrEmpty(e.EmitterId) && string.IsNullOrEmpty(e.ParticleId)) continue;
            string key = string.IsNullOrEmpty(e.EmitterId) ? e.ParticleId : e.EmitterId;
            d[key] = d.TryGetValue(key, out var n) ? n + 1 : 1;
        }
        return d;
    }

    public static Dictionary<string, int> ParticleByType(IEnumerable<LogEntry> entries)
    {
        var d = new Dictionary<string, int>();
        foreach (var e in entries)
        {
            if (string.IsNullOrEmpty(e.ParticleType)) continue;
            d[e.ParticleType] = d.TryGetValue(e.ParticleType, out var n) ? n + 1 : 1;
        }
        return d;
    }
}
