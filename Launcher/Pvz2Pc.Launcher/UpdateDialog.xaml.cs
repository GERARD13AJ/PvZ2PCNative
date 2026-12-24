using System.ComponentModel;
using System.Diagnostics;
using System.IO;
using System.Windows;
using System.Windows.Controls;

namespace Pvz2Pc.Launcher;

public partial class UpdateDialog : Window
{
    private readonly LauncherStore _store;
    private readonly LauncherState _state;
    private readonly Action? _onSettingsChanged;
    private string? _foundFile;
    private string? _manualFile;
    private UpdateCandidate? _githubCandidate;
    private CancellationTokenSource? _bgCts;
    private CancellationTokenSource? _dlCts;
    private Thread? _bgThread;
    private bool _loadingChannel;

    public UpdateDialog(LauncherStore store, LauncherState state, Action? onSettingsChanged = null, UpdateCheckResult? initialCheck = null)
    {
        InitializeComponent();
        _store = store;
        _state = state;
        _onSettingsChanged = onSettingsChanged;
        Directory.CreateDirectory(_store.LauncherDirectory);

        CurrentVersionText.Text = $"Versión instalada: {AppInfo.DisplayVersion}" +
            (PublicPackage.Current?.Engine is { Length: > 0 } eng ? $" · Motor empaquetado: {eng}" : "");

        _loadingChannel = true;
        UpdateChannel ch = GitHubUpdater.ParseChannel(_state.Settings?.UpdateChannel);
        foreach (object item in ChannelCombo.Items)
        {
            if (item is ComboBoxItem cbi && string.Equals(cbi.Tag as string, GitHubUpdater.ChannelToString(ch), StringComparison.OrdinalIgnoreCase))
            {
                ChannelCombo.SelectedItem = cbi;
                break;
            }
        }
        _loadingChannel = false;

        Loaded += async (_, _) =>
        {
            if (initialCheck != null)
                ApplyCheckResult(initialCheck);
            else
                await CheckGitHubAsync();
        };
    }

    private UpdateChannel SelectedChannel()
    {
        if (ChannelCombo.SelectedItem is ComboBoxItem cbi && cbi.Tag is string tag)
            return GitHubUpdater.ParseChannel(tag);
        return GitHubUpdater.ParseChannel(_state.Settings?.UpdateChannel);
    }

    private async void ChannelCombo_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (_loadingChannel || !IsLoaded)
            return;
        _state.Settings ??= new GameSettings();
        _state.Settings.UpdateChannel = GitHubUpdater.ChannelToString(SelectedChannel());
        _state.Settings.Normalize();
        _store.Save(_state);
        _onSettingsChanged?.Invoke();
        await CheckGitHubAsync();
    }

    private async void CheckGitHub_Click(object sender, RoutedEventArgs e)
    {
        await CheckGitHubAsync();
    }

    private async Task CheckGitHubAsync()
    {
        CheckGitHubButton.IsEnabled = false;
        DownloadInstallButton.IsEnabled = false;
        _githubCandidate = null;
        ReleaseNotesBox.Visibility = Visibility.Collapsed;
        GitHubStatusText.Text = "Consultando GitHub Releases…";

        try
        {
            UpdateCheckResult result = await GitHubUpdater.CheckForUpdatesAsync(SelectedChannel());
            ApplyCheckResult(result);
        }
        finally
        {
            CheckGitHubButton.IsEnabled = true;
        }
    }

    private void ApplyCheckResult(UpdateCheckResult result)
    {
        _githubCandidate = null;
        DownloadInstallButton.IsEnabled = false;

        if (!result.Succeeded)
        {
            GitHubStatusText.Text = "⚠ " + result.Message;
            ReleaseNotesBox.Visibility = Visibility.Collapsed;
            return;
        }

        if (result.Candidate != null)
        {
            UpdateCandidate c = result.Candidate;
            ReleaseTitleText.Text = c.DisplayName + (c.IsPreRelease ? " (Pre-release)" : " (Estable)");
            ReleaseHashText.Text = $"Archivo: {c.AssetName} · SHA-256 ({c.HashSource}): {c.ExpectedSha256}";
            ReleaseNotesText.Text = string.IsNullOrWhiteSpace(c.ReleaseNotes) ? "Sin notas de versión." : c.ReleaseNotes;
            ReleaseNotesBox.Visibility = Visibility.Visible;

            if (result.UpdateAvailable)
            {
                _githubCandidate = c;
                DownloadInstallButton.IsEnabled = true;
                GitHubStatusText.Text = "✓ " + result.Message;
            }
            else
            {
                GitHubStatusText.Text = "✓ " + result.Message;
            }
        }
        else
        {
            ReleaseNotesBox.Visibility = Visibility.Collapsed;
            GitHubStatusText.Text = result.Message;
        }
    }

    private async void DownloadInstall_Click(object sender, RoutedEventArgs e)
    {
        if (_githubCandidate == null)
            return;

        UpdateCandidate candidate = _githubCandidate;
        _dlCts?.Cancel();
        _dlCts = new CancellationTokenSource();

        CheckGitHubButton.IsEnabled = false;
        DownloadInstallButton.IsEnabled = false;
        CancelDownloadButton.IsEnabled = true;
        DownloadProgress.Visibility = Visibility.Visible;
        DownloadProgress.Value = 0;
        GitHubStatusText.Text = $"Descargando {candidate.AssetName}…";

        var progress = new Progress<(long downloaded, long total)>(p =>
        {
            if (p.total > 0)
            {
                DownloadProgress.IsIndeterminate = false;
                DownloadProgress.Value = Math.Min(100.0, (double)p.downloaded / p.total * 100.0);
                GitHubStatusText.Text = $"Descargando {candidate.AssetName}: {p.downloaded / 1024.0 / 1024.0:0.0} / {p.total / 1024.0 / 1024.0:0.0} MB";
            }
            else
            {
                DownloadProgress.IsIndeterminate = true;
                GitHubStatusText.Text = $"Descargando {candidate.AssetName}: {p.downloaded / 1024.0 / 1024.0:0.0} MB";
            }
        });

        string stagingDir = Path.Combine(_store.LauncherDirectory, "PendingUpdate");
        try
        {
            string verifiedPath = await GitHubUpdater.DownloadAndVerifyInstallerAsync(
                candidate, stagingDir, progress, _dlCts.Token);

            GitHubStatusText.Text = "✓ Integridad SHA-256 verificada. Preparando instalación…";
            DownloadProgress.Value = 100;

            bool inPackage = !string.IsNullOrWhiteSpace(PublicPackage.Current?.RootDirectory);
            string confirmMsg = inPackage
                ? $"Se verificó el instalador oficial {candidate.DisplayName} (SHA-256 OK).\n\n" +
                  "Es una actualización completa del producto: incluye el Launcher y el motor. Se conservan Datos, partidas, perfiles, mods, configuraciones y registros.\n\n" +
                  "El Launcher se cerrará, aplicará la actualización y volverá a abrirse. Si la instalación falla, se restaura la versión anterior automáticamente.\n\n¿Continuar?"
                : $"Se verificó el instalador oficial {candidate.DisplayName} (SHA-256 OK).\n\n" +
                  "Es una actualización completa del producto (Launcher y motor). Se abrirá el instalador para elegir la carpeta de instalación.\n\n¿Continuar?";

            if (MessageBox.Show(this, confirmMsg, "Instalar actualización", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
            {
                GitHubStatusText.Text = "Instalación pospuesta. El instalador verificado queda guardado en PendingUpdate.";
                return;
            }

            GitHubUpdater.StageInstallerAndApply(
                verifiedPath, candidate.ExpectedSha256, stagingDir, candidate.ExpectedSize, candidate.Version);
            if (inPackage)
                Application.Current.Shutdown();
        }
        catch (OperationCanceledException)
        {
            GitHubStatusText.Text = "Descarga cancelada. Tu versión actual no se ha modificado.";
        }
        catch (Exception ex)
        {
            GitHubStatusText.Text = "⚠ No se pudo actualizar: " + ex.Message;
            MessageBox.Show(this, "La actualización se canceló por seguridad:\n\n" + ex.Message +
                "\n\nTu versión actual y tus datos siguen intactos.",
                "Error de actualización", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        finally
        {
            DownloadProgress.IsIndeterminate = false;
            DownloadProgress.Visibility = Visibility.Collapsed;
            CancelDownloadButton.IsEnabled = false;
            CheckGitHubButton.IsEnabled = true;
            DownloadInstallButton.IsEnabled = _githubCandidate != null;
        }
    }

    private void CancelDownload_Click(object sender, RoutedEventArgs e)
    {
        _dlCts?.Cancel();
    }

    private void SearchPc()
    {
        PcStatus.Text = "Buscando en carpetas habituales…";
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
            PcStatus.Text = "No se encontró en las carpetas habituales. Puedes iniciar la búsqueda en segundo plano por todo el PC.";
            FoundFileText.Text = "";
            var r = MessageBox.Show(this,
                "No se encontró en Descargas, Escritorio ni Documentos.\n\n¿Quieres buscar en segundo plano por todo el PC?",
                "Buscar en segundo plano", MessageBoxButton.YesNo, MessageBoxImage.Question);
            if (r == MessageBoxResult.Yes)
                StartBackgroundSearch();
        }
    }

    private string? SearchCommonFolders()
    {
        var roots = new List<string>();
        string downloads = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Downloads");
        if (Directory.Exists(downloads)) roots.Add(downloads);
        roots.Add(Environment.GetFolderPath(Environment.SpecialFolder.Desktop));
        roots.Add(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments));
        roots.Add(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile));
        foreach (string r in roots.Distinct())
        {
            if (!Directory.Exists(r)) continue;
            string? f = FindCandidate(r, maxDepth: 4, maxFiles: 2000);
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
            if (_bgCts?.IsCancellationRequested == true)
                return null;
            var (dir, depth) = stack.Pop();
            if (depth > maxDepth) continue;
            IEnumerable<string> files;
            try { files = Directory.EnumerateFiles(dir); }
            catch { continue; }
            foreach (string f in files)
            {
                if (_bgCts?.IsCancellationRequested == true)
                    return null;
                if (++count > maxFiles) return null;
                if (IsCandidate(f)) return f;
            }
            if (depth < maxDepth)
            {
                IEnumerable<string> sub;
                try { sub = Directory.EnumerateDirectories(dir); }
                catch { continue; }
                foreach (string d in sub) stack.Push((d, depth + 1));
            }
        }
        return null;
    }

    private static bool IsCandidate(string path)
    {
        string name = Path.GetFileName(path).ToLowerInvariant();
        if (!name.EndsWith(".exe")) return false;
        /* By its name and by what it says it is: a "launcher" inside Windows itself was offered once. */
        return name.Contains("pvz") && UpdatePayloadInspector.TryInspect(path, out UpdatePayloadInfo? info, out _) &&
               info?.Kind is UpdatePayloadKind.Launcher or UpdatePayloadKind.Installer;
    }

    private void SearchPc_Click(object sender, RoutedEventArgs e) => SearchPc();

    private void StartBackgroundSearch()
    {
        if (_bgThread != null && _bgThread.IsAlive) return;

        _bgCts = new CancellationTokenSource();
        BackgroundSearchButton.IsEnabled = false;
        CancelBgButton.IsEnabled = true;
        BgProgress.Visibility = Visibility.Visible;
        BgProgress.Value = 0;
        PcStatus.Text = "Búsqueda en segundo plano en curso…";

        _bgThread = new Thread(() =>
        {
            string? found = null;
            try
            {
                var drives = DriveInfo.GetDrives().Where(d => d.IsReady).Select(d => d.RootDirectory.FullName).ToList();
                int total = Math.Max(1, drives.Count);
                for (int i = 0; i < drives.Count; i++)
                {
                    if (_bgCts!.IsCancellationRequested) break;
                    string drive = drives[i];
                    Dispatcher.Invoke(() => { BgProgress.Value = (double)i / total * 100; PcStatus.Text = "Buscando en " + drive; });
                    found = FindCandidate(drive, maxDepth: 6, maxFiles: 200000);
                    if (found != null) break;
                }
            }
            catch { }
            Dispatcher.Invoke(() =>
            {
                BgProgress.Visibility = Visibility.Collapsed;
                CancelBgButton.IsEnabled = false;
                BackgroundSearchButton.IsEnabled = true;
                if (_bgCts?.IsCancellationRequested == true)
                {
                    PcStatus.Text = "Búsqueda cancelada.";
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
                }
            });
        })
        { IsBackground = true, Priority = ThreadPriority.BelowNormal };
        _bgThread.Start();
    }

    private void BackgroundSearch_Click(object sender, RoutedEventArgs e) => StartBackgroundSearch();

    private void CancelBg_Click(object sender, RoutedEventArgs e) => _bgCts?.Cancel();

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
                "Solo sirven los Launchers y los instaladores de PvZ2 PC Native.\n\n" +
                "Si el archivo no es de una versión publicada, verás un aviso con los riesgos antes de instalar nada. ¿Usar este archivo?",
                "Advertencia de archivo de terceros", MessageBoxButton.YesNo, MessageBoxImage.Warning);
            if (r == MessageBoxResult.Yes)
            {
                _manualFile = dlg.FileName;
                ManualFileText.Text = dlg.FileName;
                InstallManualButton.IsEnabled = true;
            }
        }
    }

    private async void InstallFound_Click(object sender, RoutedEventArgs e)
    {
        if (_foundFile != null)
            await ProcessSelectedFileAsync(_foundFile);
    }

    private async void InstallManual_Click(object sender, RoutedEventArgs e)
    {
        if (_manualFile != null)
            await ProcessSelectedFileAsync(_manualFile);
    }

    private async Task ProcessSelectedFileAsync(string sourceFile)
    {
        InstallFoundButton.IsEnabled = false;
        InstallManualButton.IsEnabled = false;
        try
        {
            if (!UpdatePayloadInspector.TryInspect(sourceFile, out UpdatePayloadInfo? payload, out string inspectReason) ||
                payload == null)
            {
                MessageBox.Show(this, inspectReason, "Archivo rechazado",
                    MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }

            if (payload.Kind == UpdatePayloadKind.Launcher)
            {
                string currentExe = Process.GetCurrentProcess().MainModule!.FileName!;
                if (!LauncherSelfUpdate.IsCompatibleCandidate(sourceFile, currentExe, out string launcherReason))
                {
                    MessageBox.Show(this, "No se puede instalar: " + launcherReason, "Actualización rechazada",
                        MessageBoxButton.OK, MessageBoxImage.Warning);
                    return;
                }

                string launcherStaging = Path.Combine(_store.LauncherDirectory, "PendingUpdate");
                LauncherSelfUpdate.StageAndRestart(sourceFile, currentExe, launcherStaging, out _);
                Application.Current.Shutdown();
                return;
            }

            if (payload.Kind != UpdatePayloadKind.Installer)
            {
                MessageBox.Show(this, "El archivo no es un Launcher ni un instalador oficial de PvZ2 PC Native.",
                    "Archivo rechazado", MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }

            if (_foundFile == sourceFile)
                PcStatus.Text = "Verificando la procedencia del instalador encontrado…";

            InstallerTrustResult trust = await OfficialInstallerVerifier.VerifyAsync(sourceFile);
            if (!trust.Verified && !trust.MayInstallAtOwnRisk)
            {
                MessageBox.Show(this, trust.Message, "Archivo rechazado",
                    MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }

            if (payload.Version is SemanticVersion payloadVersion &&
                GitHubUpdater.IsOlderThanInstalled(payloadVersion, out string downgradeMessage))
            {
                MessageBox.Show(this, downgradeMessage, "Instalador rechazado",
                    MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }

            string sha256 = trust.Trust?.Sha256 ?? await Task.Run(() => LauncherSelfUpdate.ComputeSha256(sourceFile));
            string version = InstallerNaming.Version(sourceFile, payload.Version, payload.VersionText, AppInfo.DisplayVersion);
            if (!trust.Verified && !RiskyInstallerWindow.Accepts(this, sourceFile, version, sha256, trust))
                return;
            bool inPackage = !string.IsNullOrWhiteSpace(PublicPackage.Current?.RootDirectory);
            string confirmMsg =
                (trust.Trust is TrustedInstallerRelease verified
                    ? $"Instalador oficial verificado: {verified.AssetName}\nVersión: {verified.VersionText}\nSHA-256: {sha256}\nFuente de confianza: {verified.Source}\n\n"
                    : $"Instalador SIN verificar, bajo tu responsabilidad: {InstallerNaming.FileName(sourceFile)}\n{version}\n\n") +
                "Es una actualización completa del producto (Launcher y motor). Se actualizarán los archivos del programa y se conservarán Datos, partidas, perfiles, mods, configuraciones y registros.\n" +
                (inPackage
                    ? "El Launcher se cerrará, aplicará la actualización y volverá a abrirse.\n\n¿Continuar?"
                    : "Se abrirá el instalador para elegir la carpeta de instalación.\n\n¿Continuar?");
            if (MessageBox.Show(this, confirmMsg, trust.Verified ? "Instalar actualización oficial" : "Instalar archivo sin verificar",
                    MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
                return;

            string stagingDir = Path.Combine(_store.LauncherDirectory, "PendingUpdate");
            GitHubUpdater.StageInstallerAndApply(
                sourceFile, sha256, stagingDir, trust.Trust?.Size ?? payload.Size, payload.Version);
            if (inPackage)
                Application.Current.Shutdown();
        }
        catch (Exception ex)
        {
            MessageBox.Show(this, "No se pudo preparar la actualización: " + ex.Message, "Error",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
        finally
        {
            if (IsLoaded)
            {
                InstallFoundButton.IsEnabled = _foundFile != null;
                InstallManualButton.IsEnabled = _manualFile != null;
            }
        }
    }

    private void Close_Click(object sender, RoutedEventArgs e) => Close();

    protected override void OnClosing(CancelEventArgs e)
    {
        _bgCts?.Cancel();
        _dlCts?.Cancel();
        base.OnClosing(e);
    }
}
