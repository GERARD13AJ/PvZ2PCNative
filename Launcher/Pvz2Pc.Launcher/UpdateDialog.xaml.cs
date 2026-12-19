using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Windows;

namespace Pvz2Pc.Launcher;

public partial class UpdateDialog : Window
{
    private readonly LauncherStore _store;
    private string? _foundFile;
    private string? _manualFile;
    private CancellationTokenSource? _bgCts;
    private Thread? _bgThread;

    public UpdateDialog(LauncherStore store)
    {
        InitializeComponent();
        _store = store;
        Directory.CreateDirectory(_store.LauncherDirectory);
        Loaded += (_, _) => RunAutoSearch();
    }

    private void RunAutoSearch()
    {
        SearchPc();
        if (_foundFile == null)
        {
            var r = MessageBox.Show(this,
                "No se encontró en las carpetas habituales. ¿Buscar en segundo plano por todo el PC?",
                "Buscar en segundo plano", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (r == MessageBoxResult.Yes)
            {
                StartBackgroundSearch();
            }
            else
            {
                AskThirdParty();
            }
        }
    }

    private void SearchPc()
    {
        PcStatus.Text = "Buscando en carpetas habituales...";
        FoundFileText.Text = "";
        InstallFoundButton.IsEnabled = false;
        _foundFile = null;
        BackgroundSearchButton.IsEnabled = true;

        string? found = SearchCommonFolders();
        if (found != null)
        {
            _foundFile = found;
            FoundFileText.Text = "Encontrado: " + found;
            PcStatus.Text = "Archivo encontrado. Pulsa Instalar para aplicarlo.";
            InstallFoundButton.IsEnabled = true;
        }
        else
        {
            PcStatus.Text = "No se encontró en las carpetas habituales.";
            FoundFileText.Text = "¿Buscar en segundo plano por todo el PC?";
        }
    }

    private string? SearchCommonFolders()
    {
        var roots = new List<string>();
        roots.Add(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile));
        roots.Add(Environment.GetFolderPath(Environment.SpecialFolder.Desktop));
        roots.Add(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments));
        string downloads = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Downloads");
        if (Directory.Exists(downloads)) roots.Add(downloads);
        foreach (var r in roots.Distinct())
        {
            if (!Directory.Exists(r)) continue;
            var f = FindCandidate(r, maxDepth: 4, maxFiles: 2000);
            if (f != null) return f;
        }
        return null;
    }

    private string? FindCandidate(string root, int maxDepth, int maxFiles)
    {
        int count = 0;
        var stack = new Stack<(string dir, int depth)>();
        stack.Push((root, 0));
        while (stack.Count > 0)
        {
            var (dir, depth) = stack.Pop();
            if (depth > maxDepth) continue;
            IEnumerable<string> files;
            try { files = Directory.EnumerateFiles(dir); }
            catch { continue; }
            foreach (var f in files)
            {
                if (++count > maxFiles) return null;
                if (IsCandidate(f)) return f;
            }
            if (depth < maxDepth)
            {
                IEnumerable<string> sub;
                try { sub = Directory.EnumerateDirectories(dir); }
                catch { continue; }
                foreach (var d in sub) stack.Push((d, depth + 1));
            }
        }
        return null;
    }

    private bool IsCandidate(string path)
    {
        string name = Path.GetFileName(path).ToLowerInvariant();
        if (!name.EndsWith(".exe")) return false;
        return name.Contains("pvz") || name.Contains("launcher") || name.Contains("instalar");
    }

    private void SearchPc_Click(object sender, RoutedEventArgs e)
    {
        SearchPc();
    }

    private void StartBackgroundSearch()
    {
        if (_bgThread != null && _bgThread.IsAlive) return;
        var result = MessageBox.Show(this,
            "La búsqueda en segundo plano recorrerá todos los discos y no ralentizará el juego. ¿Continuar?",
            "Buscar en segundo plano", MessageBoxButton.YesNo, MessageBoxImage.Question);
        if (result != MessageBoxResult.Yes) { AskThirdParty(); return; }

        _bgCts = new CancellationTokenSource();
        BackgroundSearchButton.IsEnabled = false;
        CancelBgButton.IsEnabled = true;
        BgProgress.Visibility = Visibility.Visible;
        BgProgress.Value = 0;
        PcStatus.Text = "Búsqueda en segundo plano en curso...";

        _bgThread = new Thread(() =>
        {
            string? found = null;
            try
            {
                var drives = DriveInfo.GetDrives().Where(d => d.IsReady).Select(d => d.RootDirectory.FullName).ToList();
                int total = drives.Count;
                for (int i = 0; i < drives.Count; i++)
                {
                    if (_bgCts!.IsCancellationRequested) break;
                    Dispatcher.Invoke(() => { BgProgress.Value = (double)i / total * 100; PcStatus.Text = "Buscando en " + drives[i]; });
                    found = FindCandidate(drives[i], maxDepth: 6, maxFiles: 200000);
                    if (found != null) break;
                }
            }
            catch { }
            Dispatcher.Invoke(() =>
            {
                BgProgress.Visibility = Visibility.Collapsed;
                CancelBgButton.IsEnabled = false;
                BackgroundSearchButton.IsEnabled = true;
                if (_bgCts.IsCancellationRequested)
                {
                    PcStatus.Text = "Búsqueda cancelada.";
                    AskThirdParty();
                }
                else if (found != null)
                {
                    _foundFile = found;
                    FoundFileText.Text = "Encontrado: " + found;
                    PcStatus.Text = "Archivo encontrado en segundo plano. Pulsa Instalar.";
                    InstallFoundButton.IsEnabled = true;
                }
                else
                {
                    PcStatus.Text = "No se encontró ningún archivo compatible.";
                    AskThirdParty();
                }
            });
        })
        { IsBackground = true, Priority = ThreadPriority.BelowNormal };
        _bgThread.Start();
    }

    private void BackgroundSearch_Click(object sender, RoutedEventArgs e)
    {
        StartBackgroundSearch();
    }

    private void AskThirdParty()
    {
        var r = MessageBox.Show(this,
            "¿Quieres usar un archivo propio de terceros?\n\nUn archivo creado por otra persona no oficial puede ser un virus o un archivo creado con malas intenciones.",
            "Archivo de terceros", MessageBoxButton.YesNo, MessageBoxImage.Warning);
        if (r == MessageBoxResult.Yes)
        {
            PickFile_Click(this, new RoutedEventArgs());
        }
    }

    private void CancelBg_Click(object sender, RoutedEventArgs e)
    {
        _bgCts?.Cancel();
    }

    private void PickFile_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new Microsoft.Win32.OpenFileDialog
        {
            Title = "Elegir archivo de actualización",
            Filter = "Ejecutable (*.exe)|*.exe|Todos los archivos (*.*)|*.*"
        };
        if (dlg.ShowDialog(this) == true)
        {
            var r = MessageBox.Show(this,
                "Advertencia: un archivo incompatible puede bloquear el launcher y obligar a reinstalarlo desde cero. ¿Continuar?",
                "Riesgo de actualización", MessageBoxButton.YesNo, MessageBoxImage.Warning);
            if (r == MessageBoxResult.Yes)
            {
                _manualFile = dlg.FileName;
                ManualFileText.Text = dlg.FileName;
                InstallManualButton.IsEnabled = true;
            }
        }
    }

    private void InstallFound_Click(object sender, RoutedEventArgs e)
    {
        if (_foundFile != null) StageAndRestart(_foundFile);
    }

    private void InstallManual_Click(object sender, RoutedEventArgs e)
    {
        if (_manualFile != null) StageAndRestart(_manualFile);
    }

    private void StageAndRestart(string sourceFile)
    {
        try
        {
            if (!LauncherSelfUpdate.IsCompatibleCandidate(sourceFile, Process.GetCurrentProcess().MainModule!.FileName!, out string reason))
            {
                MessageBox.Show(this, "No se puede instalar: " + reason, "Actualización",
                    MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }

            string staging = Path.Combine(_store.LauncherDirectory, "PendingUpdate");
            string currentExe = Process.GetCurrentProcess().MainModule!.FileName!;
            LauncherSelfUpdate.StageAndRestart(sourceFile, currentExe, staging, out _);

            Application.Current.Shutdown();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, "No se pudo preparar la actualización: " + ex.Message, "Error",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private void Close_Click(object sender, RoutedEventArgs e) => Close();

    protected override void OnClosing(CancelEventArgs e)
    {
        _bgCts?.Cancel();
        base.OnClosing(e);
    }
}