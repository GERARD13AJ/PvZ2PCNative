using Microsoft.Win32;
using System.Collections.Generic;
using System.Linq;
using System.Windows;
using System.Windows.Controls;

namespace Pvz2Pc.Launcher;

public partial class LogViewerWindow : Window
{
    private List<LogEntry> _all = new();
    private List<LogEntry> _filtered = new();

    public LogViewerWindow(string? path = null)
    {
        InitializeComponent();
        CategoryFilter.Items.Add("(todas)");
        SeverityFilter.Items.Add("(todas)");
        foreach (var s in new[] { "fatal", "error", "warning", "info", "debug" }) SeverityFilter.Items.Add(s);
        CategoryFilter.SelectedIndex = 0;
        SeverityFilter.SelectedIndex = 0;
        CategoryFilter.SelectionChanged += (_, _) => ApplyFilter();
        SeverityFilter.SelectionChanged += (_, _) => ApplyFilter();
        SearchBox.TextChanged += (_, _) => ApplyFilter();
        if (!string.IsNullOrEmpty(path)) Load(path);
    }

    private void Open_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new OpenFileDialog { Filter = "Registros (*.log;*.jsonl)|*.log;*.jsonl|Todos|*.*" };
        if (dlg.ShowDialog(this) == true) Load(dlg.FileName);
    }

    private void Load(string path)
    {
        try
        {
            var (entries, compat) = UniversalLogReader.Load(path);
            _all = entries;
            CompatText.Text = path + "  —  " + UniversalLogCompatibility.Describe(compat) + " (" + compat + ")";
            // populate categories
            CategoryFilter.Items.Clear();
            CategoryFilter.Items.Add("(todas)");
            foreach (var c in _all.Select(x => x.Category).Distinct().OrderBy(x => x)) CategoryFilter.Items.Add(c);
            CategoryFilter.SelectedIndex = 0;
            ApplyFilter();
            // stats
            var byEmitter = UniversalLogReader.ParticleByEmitter(_all);
            StatsText.Text = $"Eventos: {_all.Count}  |  Errores: {_all.Count(x => x.Severity == "error" || x.Severity == "fatal")}  |  Advertencias: {_all.Count(x => x.Severity == "warning")}  |  Emisores de partículas: {byEmitter.Count}";
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, ex.Message, "Error al abrir registro", MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private void ApplyFilter()
    {
        string q = (SearchBox.Text ?? "").Trim().ToLowerInvariant();
        string cat = CategoryFilter.SelectedItem as string ?? "(todas)";
        string sev = SeverityFilter.SelectedItem as string ?? "(todas)";
        _filtered = _all.Where(e =>
            (cat == "(todas)" || e.Category == cat) &&
            (sev == "(todas)" || e.Severity == sev) &&
            (q.Length == 0 ||
             (e.Category + " " + e.Event + " " + e.Details + " " + e.EntityId + " " + e.EmitterId + " " + e.ParticleId + " " + e.ParticleType).ToLowerInvariant().Contains(q))
        ).ToList();
        EventList.ItemsSource = _filtered.Select(e => $"[{e.Seq?.ToString() ?? "-"}] {e.TsUtc} {e.Category}/{e.Event} {e.Details}").ToList();
    }

    private void EventList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        int i = EventList.SelectedIndex;
        if (i < 0 || i >= _filtered.Count) { DetailText.Text = ""; return; }
        var ev = _filtered[i];
        var sb = new System.Text.StringBuilder();
        sb.AppendLine("TS: " + ev.TsUtc);
        sb.AppendLine("Mono: " + ev.MonoS.ToString("F6"));
        sb.AppendLine("Seq: " + (ev.Seq?.ToString() ?? "-"));
        sb.AppendLine("Session: " + (ev.SessionId ?? "-"));
        sb.AppendLine("Thread: " + (ev.ThreadId?.ToString() ?? "-"));
        sb.AppendLine("Frame: " + (ev.Frame?.ToString() ?? "-"));
        sb.AppendLine("Category: " + ev.Category);
        sb.AppendLine("Event: " + ev.Event);
        sb.AppendLine("Severity: " + ev.Severity);
        sb.AppendLine("Details: " + ev.Details);
        if (ev.EntityId.Length > 0) sb.AppendLine("Entity: " + ev.EntityId);
        if (ev.EmitterId.Length > 0) sb.AppendLine("Emitter: " + ev.EmitterId);
        if (ev.ParticleId.Length > 0) sb.AppendLine("Particle: " + ev.ParticleId);
        if (ev.ParticleType.Length > 0) sb.AppendLine("ParticleType: " + ev.ParticleType);
        if (ev.Fields.Count > 0)
        {
            sb.AppendLine("Fields:");
            foreach (var kv in ev.Fields) sb.AppendLine("  " + kv.Key + " = " + kv.Value);
        }
        DetailText.Text = sb.ToString();
    }
}
