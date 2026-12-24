using Microsoft.Win32;
using System.Collections.ObjectModel;
using System.Diagnostics;
using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Imaging;

namespace Pvz2Pc.Launcher;

public partial class MainWindow : Window
{
    private readonly LauncherStore _store = new();
    private readonly Dictionary<string, int> _openSaves = new(StringComparer.Ordinal); /* profile|version -> process */
    private LauncherState _state = new();
    private readonly ObservableCollection<GameBuild> _builds = [];
    private readonly ObservableCollection<EngineRuntime> _engineRuntimes = [];
    private readonly ObservableCollection<PlayerProfile> _profiles = [];
    private readonly ObservableCollection<CatalogVersion> _catalogVersions = [];
    private FileSystemWatcher? _downloadWatcher;
    private CatalogVersion? _pendingCatalogVersion;
    private DateTime _pendingDownloadStartedUtc;
    private int _autoImportInProgress;
    private CancellationTokenSource? _downloadCancellation;
    private bool _ready;
    private bool _refreshingRuntimes;
    private bool _refreshingOverlayControls;
    private bool _recoveryBootstrapStarted;
    private string _builtInModsError = "";
    private UpdateCheckResult? _latestUpdateCheck;
    private bool _startupUpdateCheckStarted;

    /* M0.8.46: set by "--captura" (App.RunCapture): no modal dialogs, they
     * would block a window nobody is looking at. */
    public static bool SuppressStartupDialogs { get; set; }

    private readonly TaskCompletionSource _startupDone = new();
    /* Completes once the start-up work (runtime verification/registration) is done. */
    public Task StartupCompleted => _startupDone.Task;

    public void SelectTabByHeader(string header)
    {
        foreach (object item in MainTabs.Items)
        {
            if (item is TabItem tab && string.Equals(tab.Header?.ToString(), header, StringComparison.OrdinalIgnoreCase))
            {
                MainTabs.SelectedItem = tab;
                return;
            }
        }
    }

    public MainWindow()
    {
        InitializeComponent();
        /* M0.8.59: public package version (AppInfo.cs). */
        Title = "PvZ 2 · PC Native " + AppInfo.DisplayVersion;
        AppVersionText.Text = "v" + AppInfo.DisplayVersion;
        Closed += (_, _) =>
        {
            StopDownloadWatcher();
            _downloadCancellation?.Cancel();
            _worldCancellation?.Cancel();
            _infiniteCancellation?.Cancel();
        };
        Activated += (_, _) => { if (_ready && _firstGame == null) RefreshLastWorld(); }; /* back from installing the demo */

        try
        {
            _state = _store.Load();
            _state.RuntimePath = "";
            DataPathText.Text = _store.RootDirectory;
            BuildList.ItemsSource = _builds;
            EngineRuntimeCombo.ItemsSource = _engineRuntimes;
            ProfilesList.ItemsSource = _profiles;
            CatalogList.ItemsSource = _catalogVersions;

            RefreshProfiles();
            RefreshBuilds();
            RefreshEngineRuntimes();
            RefreshCatalog();
            RefreshMods();
            LoadSettingsIntoControls();
            InitializeSettingsView();
            ShowRuntimeVersion();
            NewsText.Text = BuildNewsText();
            UpdateHome();
            /* After the first paint, so the dialog never sits over a blank window. */
            ContentRendered += async (_, _) =>
            {
                try
                {
                    await BootstrapRecoveryAsync();
                    CheckUpdateRecovery();
                    OfferSaveImportOnce();
                    _ = CheckForUpdatesInBackgroundAsync();
                }
                finally
                {
                    _startupDone.TrySetResult(); /* M0.8.47: --captura waits for this */
                }
            };
            _ready = true;
            LibraryNotice.Text = "Las versiones importadas se guardan una sola vez en GameVersions y se comparten entre perfiles. Cada perfil conserva sus propias partidas y preferencias.";
            CatalogNotice.Text = "Las descargas verificadas se importan al almacén local. La importación comprueba las bibliotecas ELF necesarias, incluidas las transitivas, sus hashes y el OBB. La compatibilidad jugable se valida por separado.";
            SetStatus("Launcher inicializado. Descargas directas disponibles solo para versiones con URL y hash verificados.");
        }
        catch (Exception ex)
        {
            MessageBox.Show("No se pudo inicializar el launcher:\n" + ex.Message,
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
            SetStatus("Error al inicializar: " + ex.Message);
        }
    }

    private void SaveState()
    {
        _state.RuntimePath = "";
        _store.Save(_state);
    }

    private async Task BootstrapRecoveryAsync()
    {
        if (_recoveryBootstrapStarted)
            return;
        _recoveryBootstrapStarted = true;
        try
        {
            IsEnabled = false;
            SetStatus("Verificando la copia aislada de M0.8.46g y sus dependencias…");
            /* M0.8.59: a public package (paquete.json) never uses the development recovery copy. */
            RecoveryInstallResult result = PublicPackage.Current != null
                ? new RecoveryInstallResult(false, "Paquete " + AppInfo.DisplayVersion + ".")
                : await Task.Run(() => RecoveryInstaller.TryInstall(_store, _state, AppContext.BaseDirectory));
            /* M0.8.47: also register the tested engine in D:\PVZ2PC\JUGAR. */
            string? jugarStatus = await Task.Run(() =>
                JugarRuntimeRegistrar.TryRegister(_store, _state, AppContext.BaseDirectory));
            bool wasReady = _ready;
            _ready = false;
            try
            {
                RefreshProfiles();
                RefreshBuilds();
                RefreshEngineRuntimes();
                UpdateHome();
            }
            finally
            {
                _ready = wasReady;
            }
            SaveState();
            NewsText.Text = BuildNewsText();
            SetStatus(jugarStatus ?? result.Message);
        }
        catch (Exception ex)
        {
            SetStatus("No se pudo verificar el motor M0.8.46g: " + ex.Message);
        }
        finally
        {
            IsEnabled = true;
        }
    }

    private void RefreshEngineRuntimes()
    {
        _engineRuntimes.Clear();
        GameBuild? build = BuildList.SelectedItem as GameBuild;
        // Engine runtimes are installed globally. Profile-specific selection and save paths
        // keep user data separate; an engine registration must not belong to one profile.
        var usableRuntimes = _state.EngineRuntimes
            .OrderBy(x => x.DisplayName, StringComparer.CurrentCultureIgnoreCase)
            .ToList();
        foreach (EngineRuntime runtime in usableRuntimes)
            _engineRuntimes.Add(runtime);
        PlayerProfile? profile = ActiveProfile;
        EngineRuntime? selected = usableRuntimes.FirstOrDefault(x =>
            string.Equals(x.Id, profile?.PreferredEngineRuntimeId, StringComparison.Ordinal) &&
            (build == null || x.SupportedBuildIds.Contains(build.Id, StringComparer.Ordinal)));
        // A newly imported development build must never become the implicit engine
        // for a profile. It is selectable explicitly after its package is verified.
        /* M0.8.58: the newest registered engine, not the first by name -- sorting by
         * DisplayName picked "JUGAR · M0.8.51" over M0.8.57 for 8.8.1 on 2026-12-18. */
        selected ??= usableRuntimes
            .Where(x =>
                build != null &&
                !string.Equals(x.Status, "Development", StringComparison.OrdinalIgnoreCase) &&
                x.SupportedBuildIds.Contains(build.Id, StringComparer.Ordinal))
            .OrderByDescending(x => x.RegisteredUtc)
            .FirstOrDefault();

        _refreshingRuntimes = true;
        EngineRuntimeCombo.SelectedItem = selected;
        _refreshingRuntimes = false;
        if (_ready && profile != null && selected != null && profile.PreferredEngineRuntimeId != selected.Id)
        {
            profile.PreferredEngineRuntimeId = selected.Id;
            SaveState();
        }

        ShowRuntimeVersion();
        UpdateHome();
    }

    private EngineRuntime? SelectedRuntime => EngineRuntimeCombo.SelectedItem as EngineRuntime;

    /* M0.8.59: a game installed or downloaded while the launcher is open is
     * added to the bundled engine at once (JugarRuntimeRegistrar matches it by
     * versionCode), instead of showing "motor no disponible" until a restart. */
    private void RegisterJugarForNewBuild()
    {
        string? status = JugarRuntimeRegistrar.TryRegister(_store, _state, AppContext.BaseDirectory);
        if (!string.IsNullOrWhiteSpace(status))
            SetStatus(status);
        RefreshEngineRuntimes();
    }

    private void EngineRuntimeCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (_refreshingRuntimes || !_ready)
            return;
        if (ActiveProfile is PlayerProfile profile && SelectedRuntime is EngineRuntime runtime)
        {
            profile.PreferredEngineRuntimeId = runtime.Id;
            SaveState();
        }
        ShowRuntimeVersion();
        RefreshResourceOverlayControls();
        UpdateHome();
    }

    private void RefreshProfiles()
    {
        _profiles.Clear();
        foreach (var profile in _state.Profiles.OrderBy(p => p.CreatedUtc))
            _profiles.Add(profile);

        var activeProfiles = _profiles.Where(p => !p.Archived).ToList();
        if (activeProfiles.Count == 0)
        {
            /* Recover gracefully if every profile was archived. */
            var latest = _profiles.OrderByDescending(p => p.CreatedUtc).First();
            latest.Archived = false;
            activeProfiles.Add(latest);
        }

        var active = activeProfiles.FirstOrDefault(p => p.Id == _state.ActiveProfileId) ?? activeProfiles[0];
        _state.ActiveProfileId = active.Id;
        PlayerSelector.ItemsSource = null;
        PlayerSelector.ItemsSource = activeProfiles;
        PlayerSelector.SelectedItem = active;
        ProfilesList.SelectedItem = active;
        SaveState();
    }

    private void RefreshBuilds()
    {
        _builds.Clear();
        foreach (var build in _state.Builds.OrderBy(b => b.DisplayName, StringComparer.CurrentCultureIgnoreCase))
            _builds.Add(build);

        var profile = ActiveProfile;
        var preferred = _builds.FirstOrDefault(b => b.Id == profile?.PreferredBuildId);
        BuildList.SelectedItem = preferred ?? _builds.FirstOrDefault();
        UpdateBuildDetails(BuildList.SelectedItem as GameBuild);
        RefreshEngineRuntimes();
        UpdateHome();
    }

    /* ---- M0.8.45: home page ------------------------------------------------ */

    private string BuildNewsText()
    {
        EngineRuntime? runtime = SelectedRuntime;
        if (runtime == null)
            return "No hay un motor compatible seleccionado.\n\n" +
                   "JUGAR solo se habilita con un motor registrado y una instalación cuyas bibliotecas ELF, hashes y OBB pasen la validación.";

        string validation = runtime.Status.Equals("Verified", StringComparison.OrdinalIgnoreCase)
            ? "Estado de validación: verificado."
            : "Estado de validación: " + runtime.Status + ". La prueba manual de plantación y la estabilidad prolongada siguen pendientes.";
        return "Motor seleccionado: " + runtime.DisplayName + "\n" +
               validation + "\n" +
               "Ejecutable: " + runtime.ExecutablePath + "\n\n" +
               "Antes de cada arranque, el Launcher vuelve a comprobar el SHA-256 del motor, sus archivos requeridos, la clausura transitiva DT_NEEDED, las bibliotecas nativas y el OBB.\n\n" +
               "Cada intento usa una carpeta de sesión propia con configuración, runtime.log, PID, rutas y código de salida. Las partidas permanecen separadas por perfil y versión.";
    }

    /* ---- M0.8.46: settings page --------------------------------------------- */

    private void LoadSettingsIntoControls()
    {
        /* Selecting a ComboBox item raises SelectionChanged. Loading the saved
         * settings is not the user choosing a preset, so suppress the handler:
         * otherwise a profile switch re-applied the first item (Ultra) and
         * overwrote the saved Medium profile. */
        bool previous = _applyingPreset;
        _applyingPreset = true;
        try
        {
            _state.Settings ??= new GameSettings();
            GameSettings s = _state.Settings;
            s.Normalize();
            /* The stored preset name can be older than the stored values (for
             * example 120 FPS saved while the profile said "Alto"). Derive the
             * name from the values, so the combo never shows a preset the
             * settings do not match: selecting that entry would otherwise do
             * nothing, because its SelectionChanged never fires. */
            s.PerformanceProfile = s.MatchingProfile();
            SelectComboByTag(ProfileCombo, s.PerformanceProfile);
            ProfileHint.Text = ProfileHintText(s.PerformanceProfile);
            VSyncSwitch.IsChecked = s.VSync;
            MaximizedSwitch.IsChecked = s.Maximized;
            FullscreenSwitch.IsChecked = s.Fullscreen;
            OwnCursorSwitch.IsChecked = s.OwnCursor;
            FastModeSwitch.IsChecked = s.FastMode;
            DetailedLogSwitch.IsChecked = s.DetailedLog;
            RefreshWorldKeys();
            SelectComboByTag(FpsCombo, s.FpsLimit.ToString());
            SelectComboByTag(LanguageCombo, s.Language);
            SelectComboByTag(UpdateChannelCombo, s.UpdateChannel);
            ExchangeRates rates = CurrentExchangeRates();
            ExchangeCoinCostBox.Text = rates.CoinCost.ToString();
            ExchangeGemGainBox.Text = rates.GemGain.ToString();
            ExchangeGemCostBox.Text = rates.GemCost.ToString();
            ExchangeCoinGainBox.Text = rates.CoinGain.ToString();
            UpdateExchangeLabels();
            UpdateSettingsSummary();
        }
        finally
        {
            _applyingPreset = previous;
        }
    }

    /* M0.8.48: the two local exchanges (coins -> gems and gems -> coins).
     * Each button reads the saved rates, asks for confirmation and rewrites
     * only the two balances of pp.dat (backup first, atomic replace). */

    /* M0.8.65 / 0.3.6: rates are stored per profile. A profile without stored
     * rates inherits the legacy global Settings rates saved by older builds. */
    private ExchangeRates CurrentExchangeRates()
    {
        _state.Settings ??= new GameSettings();
        _state.Settings.Normalize();
        PlayerProfile? profile = ActiveProfile;
        ExchangeRates rates;
        if (profile?.Exchange != null)
        {
            rates = profile.Exchange.Clone();
        }
        else
        {
            GameSettings s = _state.Settings;
            rates = new ExchangeRates
            {
                CoinCost = s.ExchangeCoinCost,
                GemGain = s.ExchangeGemGain,
                GemCost = s.ExchangeGemCost,
                CoinGain = s.ExchangeCoinGain
            };
        }
        rates.Normalize();
        return rates;
    }

    private void UpdateExchangeLabels()
    {
        if (HomeExchangeHint == null || HomeSellHint == null)
            return;
        ExchangeRates rates = CurrentExchangeRates();
        ExchangeCycleInfo cycle = rates.AnalyzeCycle();
        string warning = cycle.IsProfitable ? " · AVISO: ciclo rentable" : "";
        HomeExchangeHint.Text = $"{rates.CoinCost:N0} monedas = {rates.GemGain:N0} gemas · cierra el juego antes de cambiar{warning}";
        HomeSellHint.Text = $"{rates.GemCost:N0} gemas = {rates.CoinGain:N0} monedas · cierra el juego antes de cambiar{warning}";
        if (ExchangeCycleHint != null)
        {
            ExchangeCycleHint.Text = cycle.Summary;
            ExchangeCycleHint.Foreground = (System.Windows.Media.Brush)FindResource(cycle.IsProfitable ? "WarnBrush" : "MutedBrush");
        }
    }

    private string? PrepareExchange()
    {
        if (BuildList.SelectedItem == null && _builds.Count > 0)
            BuildList.SelectedItem = _builds.FirstOrDefault(b => b.Id == ActiveProfile?.PreferredBuildId) ?? _builds[0];
        string? dir = CurrentGameDataDirectory();
        if (dir == null)
        {
            MessageBox.Show("Primero instala el juego.", "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return null;
        }
        string pp = Path.Combine(dir, "pp.dat");
        if (!File.Exists(pp))
        {
            MessageBox.Show("Todavía no hay una partida guardada en este perfil.", "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return null;
        }
        if (Process.GetProcessesByName("pvz2native").Length > 0)
        {
            MessageBox.Show("Cierra el juego antes de hacer el cambio.", "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Warning);
            return null;
        }
        return pp;
    }

    /* M0.8.65 / 0.3.6: important exchange changes are appended to a small log
     * beside state.json. A log failure never hides or undoes the exchange. */
    private void AppendExchangeLog(string message)
    {
        try
        {
            Directory.CreateDirectory(_store.LauncherDirectory);
            string path = Path.Combine(_store.LauncherDirectory, "exchange.log");
            File.AppendAllText(path,
                DateTime.Now.ToString("yyyy-MM-dd HH:mm:ss") + " " + message + Environment.NewLine,
                new UTF8Encoding(false));
        }
        catch (Exception)
        {
            /* The exchange already succeeded and was verified. */
        }
    }

    private void ExchangeSettings_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready)
            return;
        /* M0.8.65: strict validation. Empty text, zero, negatives, decimals,
         * letters and values above 2,147,483,647 are rejected. A rejected field
         * keeps its previous value; the other valid fields still save. Rates are
         * stored for the active profile so every profile keeps its own. */
        ExchangeRates rates = CurrentExchangeRates();
        bool allValid = true;
        string badField = "";
        if (ExchangeRates.TryParseAmount(ExchangeCoinCostBox.Text, out long coinCost)) rates.CoinCost = coinCost;
        else { allValid = false; if (badField.Length == 0) badField = "monedas que se entregan al comprar gemas"; }
        if (ExchangeRates.TryParseAmount(ExchangeGemGainBox.Text, out long gemGain)) rates.GemGain = gemGain;
        else { allValid = false; if (badField.Length == 0) badField = "gemas que se reciben al comprar gemas"; }
        if (ExchangeRates.TryParseAmount(ExchangeGemCostBox.Text, out long gemCost)) rates.GemCost = gemCost;
        else { allValid = false; if (badField.Length == 0) badField = "gemas que se entregan al vender gemas"; }
        if (ExchangeRates.TryParseAmount(ExchangeCoinGainBox.Text, out long coinGain)) rates.CoinGain = coinGain;
        else { allValid = false; if (badField.Length == 0) badField = "monedas que se reciben al vender gemas"; }
        rates.Normalize();
        PlayerProfile? profile = ActiveProfile;
        if (profile != null)
        {
            profile.Exchange = rates.Clone();
        }
        else
        {
            GameSettings s = _state.Settings;
            s.ExchangeCoinCost = rates.CoinCost;
            s.ExchangeGemGain = rates.GemGain;
            s.ExchangeGemCost = rates.GemCost;
            s.ExchangeCoinGain = rates.CoinGain;
        }
        ExchangeCoinCostBox.Text = rates.CoinCost.ToString();
        ExchangeGemGainBox.Text = rates.GemGain.ToString();
        ExchangeGemCostBox.Text = rates.GemCost.ToString();
        ExchangeCoinGainBox.Text = rates.CoinGain.ToString();
        UpdateExchangeLabels();
        SaveState();
        ExchangeCycleInfo cycle = rates.AnalyzeCycle();
        SetStatus(allValid
            ? "Tasas guardadas para «" + (profile?.Name ?? "perfil") + "». " + cycle.Summary
            : "Valor no válido en " + badField + ": usa un entero entre 1 y 2.147.483.647, sin decimales ni texto. Ese campo conserva su valor anterior.");
    }

    private static void SelectComboByTag(ComboBox combo, string tag)
    {
        foreach (object item in combo.Items)
        {
            if (item is ComboBoxItem ci && string.Equals(ci.Tag as string, tag, StringComparison.Ordinal))
            {
                combo.SelectedItem = ci;
                return;
            }
        }
        combo.SelectedIndex = 0;
    }

    private static string ProfileHintText(string profile) => profile switch
    {
        "Ultra" => "Resolución nativa de la pantalla con la ventana maximizada al arrancar. La imagen más nítida; el límite de FPS se elige aparte.",
        "Alto" => "Render 1920×1080; la ventana se maximiza después del arranque. Buena calidad con menos píxeles que Ultra.",
        "Medio" => "Render 1280×720; la ventana se maximiza después del arranque. La textura interna baja de 2922×1536 a 1365×768.",
        "Bajo" => "Render 1024×576 con VSync. Menos trabajo para la GPU sin desgarro de imagen.",
        "Muy bajo" => "Render 1024×576 sin VSync para GPU integradas modestas. El límite de FPS se sigue respetando.",
        _ => "Ajustes gráficos personalizados. Elige un perfil para volver a uno de los cinco valores recomendados; el límite de FPS no cambia."
    };

    private bool _applyingPreset;

    private void ProfileCombo_Changed(object sender, SelectionChangedEventArgs e)
    {
        if (!_ready || _applyingPreset)
            return;
        if (ProfileCombo.SelectedItem is not ComboBoxItem item || item.Tag is not string profile ||
            profile == GameSettings.CustomProfile)
            return;
        GameSettings s = _state.Settings;
        s.ApplyPerformanceProfile(profile);
        _applyingPreset = true;
        try
        {
            MaximizedSwitch.IsChecked = s.Maximized;
            FullscreenSwitch.IsChecked = s.Fullscreen;
            VSyncSwitch.IsChecked = s.VSync;
        }
        finally
        {
            _applyingPreset = false;
        }
        ProfileHint.Text = ProfileHintText(profile);
        UpdateRenderInfo();
        UpdateSettingsSummary();
        SaveState();
        SetStatus("Perfil gráfico «" + profile + "» aplicado. El límite de FPS se mantiene en " + s.FpsLimit +
                  " FPS. Se usará la próxima vez que pulses JUGAR.");
    }

    private void Settings_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _applyingPreset)
            return;
        GameSettings s = _state.Settings;
        s.Maximized = MaximizedSwitch.IsChecked == true;
        s.Fullscreen = FullscreenSwitch.IsChecked == true;
        s.OwnCursor = OwnCursorSwitch.IsChecked == true;
        s.FastMode = FastModeSwitch.IsChecked == true;
        s.DetailedLog = DetailedLogSwitch.IsChecked == true;
        s.VSync = VSyncSwitch.IsChecked == true;
        if (FpsCombo.SelectedItem is ComboBoxItem fps && int.TryParse(fps.Tag as string, out int limit))
            s.FpsLimit = limit;
        if (LanguageCombo.SelectedItem is ComboBoxItem lang && lang.Tag is string locale)
            s.Language = locale;
        if (UpdateChannelCombo.SelectedItem is ComboBoxItem uch && uch.Tag is string channelTag)
            s.UpdateChannel = channelTag;
        s.Normalize();
        /* Only the graphics values pick the profile name: changing FPS, the
         * language or the update channel never turns a profile into Personalizado. */
        string matching = s.MatchingProfile();
        s.PerformanceProfile = matching;
        _applyingPreset = true;
        try
        {
            SelectComboByTag(ProfileCombo, matching);
        }
        finally
        {
            _applyingPreset = false;
        }
        ProfileHint.Text = ProfileHintText(matching);
        UpdateRenderInfo();
        UpdateSettingsSummary();
        SaveState();
        SetStatus("Ajustes guardados. Perfil gráfico: " + matching + " · Límite: " + s.FpsLimit +
                  " FPS. Se aplican la próxima vez que pulses JUGAR.");
    }

    /* ---- 0.4.0: categorized settings page, search and current-values summary --- */

    private readonly Dictionary<string, FrameworkElement> _settingRows = new(StringComparer.Ordinal);
    private readonly Dictionary<string, Border> _settingCategories = new(StringComparer.Ordinal);
    private readonly Dictionary<string, List<string>> _categoryRowIds = new(StringComparer.Ordinal);
    private string _settingsCategory = "graficos";
    private bool _settingsViewReady;
    private bool _suppressSettingsSearch;

    private void InitializeSettingsView()
    {
        _settingRows["extrasmaster"] = RowExtrasMaster;
        _settingRows["extraskeys"] = RowExtrasKeys;
        _settingRows["extrasmenu"] = RowExtrasMenu;
        _settingRows["extrasexchange"] = RowExtrasExchange;
        _settingRows["extrasworld"] = RowExtrasWorld;
        _settingRows["extrasinfinite"] = RowExtrasInfinite;
        _settingRows["extrasmummy"] = RowExtrasMummy;
        _settingRows["profile"] = RowProfile;
        _settingRows["vsync"] = RowVSync;
        _settingRows["maximized"] = RowMaximized;
        _settingRows["fullscreen"] = RowFullscreen;
        _settingRows["fps"] = RowFps;
        _settingRows["fastmem"] = RowFastMode;
        _settingRows["cursor"] = RowCursor;
        _settingRows["language"] = RowLanguage;
        _settingRows["exchange"] = RowExchange;
        _settingRows["detailedlog"] = RowDetailedLog;
        _settingRows["updatechannel"] = RowUpdateChannel;
        _settingRows["engine"] = RowEngine;
        _settingRows["datapath"] = RowDataPath;

        _settingCategories["extras"] = SettingsCatExtras;
        _settingCategories["graficos"] = SettingsCatGraficos;
        _settingCategories["pantalla"] = SettingsCatPantalla;
        _settingCategories["rendimiento"] = SettingsCatRendimiento;
        _settingCategories["juego"] = SettingsCatJuego;
        _settingCategories["controles"] = SettingsCatControles;
        _settingCategories["registro"] = SettingsCatRegistro;
        _settingCategories["actualizaciones"] = SettingsCatActualizaciones;
        _settingCategories["avanzado"] = SettingsCatAvanzado;

        foreach (SettingsCategory category in SettingsCatalog.Categories)
            _categoryRowIds[category.Id] = [];
        foreach (SettingsEntry entry in SettingsCatalog.Entries)
        {
            if (_categoryRowIds.TryGetValue(entry.CategoryId, out List<string>? list) && _settingRows.ContainsKey(entry.Id))
                list.Add(entry.Id);
        }

        _settingsViewReady = true;
        SelectSettingsCategory("extras");
    }

    private void SelectSettingsCategory(string categoryId)
    {
        if (!_settingCategories.ContainsKey(categoryId))
            categoryId = "graficos";
        _settingsCategory = categoryId;
        foreach (object item in SettingsCategoryList.Items)
        {
            if (item is ListBoxItem li && string.Equals(li.Tag as string, categoryId, StringComparison.Ordinal))
            {
                if (!ReferenceEquals(SettingsCategoryList.SelectedItem, li))
                    SettingsCategoryList.SelectedItem = li;
                break;
            }
        }
        ApplySettingsView();
    }

    private void SettingsCategoryList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (!_settingsViewReady || SettingsCategoryList.SelectedItem is not ListBoxItem li || li.Tag is not string id)
            return;
        _settingsCategory = id;
        if (!string.IsNullOrWhiteSpace(SettingsSearchBox.Text))
        {
            _suppressSettingsSearch = true;
            try { SettingsSearchBox.Text = ""; }
            finally { _suppressSettingsSearch = false; }
        }
        ApplySettingsView();
    }

    private void SettingsSearchBox_TextChanged(object sender, TextChangedEventArgs e)
    {
        if (!_settingsViewReady || _suppressSettingsSearch)
            return;
        ApplySettingsView();
    }

    private void ApplySettingsView()
    {
        if (!_settingsViewReady)
            return;
        string query = SettingsSearchBox.Text.Trim();
        bool searching = query.Length > 0;
        IReadOnlyList<SettingsEntry> matches = searching ? SettingsCatalog.Search(query) : [];
        var matchIds = matches.Select(m => m.Id).ToHashSet(StringComparer.Ordinal);
        foreach ((string id, FrameworkElement row) in _settingRows)
            row.Visibility = !searching || matchIds.Contains(id) ? Visibility.Visible : Visibility.Collapsed;
        foreach ((string id, Border panel) in _settingCategories)
        {
            bool visible = searching
                ? _categoryRowIds[id].Any(rowId => _settingRows.TryGetValue(rowId, out FrameworkElement? row) &&
                                                   row.Visibility == Visibility.Visible)
                : id == _settingsCategory;
            panel.Visibility = visible ? Visibility.Visible : Visibility.Collapsed;
        }
        SettingsNoResults.Visibility = searching && matches.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
        SettingsSearchStatus.Text = searching
            ? (matches.Count == 1 ? "1 ajuste encontrado" : matches.Count + " ajustes encontrados")
            : "";
    }

    private void UpdateSettingsSummary()
    {
        if (CurrentSettingsSummary == null)
            return;
        GameSettings s = _state.Settings ?? new GameSettings();
        s.Normalize();
        CurrentSettingsSummary.Text = "Perfil gráfico: " + s.MatchingProfile() +
            " · Límite de FPS: " + s.FpsLimit + " · VSync: " + (s.VSync ? "activado" : "desactivado") +
            " · Idioma: " + s.Language + " · Canal: " + s.UpdateChannel +
            " · Cursor propio: " + (s.OwnCursor ? "sí" : "no") +
            " · Modo rápido: " + (s.FastMode ? "sí" : "no") +
            " · Registro detallado: " + (s.DetailedLog ? "sí" : "no");
        UpdateRenderInfo();
    }

    private void UpdateRenderInfo()
    {
        if (RenderInfoText == null || CurrentGraphicsSummary == null)
            return;
        GameSettings s = _state.Settings ?? new GameSettings();
        s.Normalize();
        CurrentGraphicsSummary.Text = "Resolución y ventana: " + s.GraphicsDescription() +
            " · Pantalla completa: " + (s.Fullscreen ? "sí" : "no");
        RenderInfoText.Text = "Ahora mismo: " + s.GraphicsDescription() +
            ". La resolución de render la fija el perfil gráfico; el límite de FPS se elige en Rendimiento.";
    }

    /* ---- M0.8.47: World Keys (Keysplosion 5.3.1) ------------------------------ */

    private sealed record WorldKeyCard(string Id, string Name, string StatusText, string ButtonText, bool CanOpen,
                                       System.Windows.Media.Brush BorderBrush);

    /* M0.8.54: 8.8.1 ya trae World Keys originales en el motor. El módulo
     * inyectado (worldkeys.cpp) solo actúa en 13.5.2-row-arm32, así que en
     * 8.8.1 el interruptor y el contador de la reconstrucción serían engañosos. */
    private static bool UsesOriginalWorldKeys(GameBuild? build)
    {
        if (build == null)
            return false;
        if (build.VersionCode == 563)
            return true;
        return build.PackageName == "com.ea.game.pvz2_row" &&
               (build.VersionName.StartsWith("8.8", StringComparison.Ordinal) ||
                build.DisplayName.Contains("8.8.1", StringComparison.Ordinal));
    }

    private void RefreshWorldKeys()
    {
        if (WorldKeysSwitch == null)
            return;
        var profile = ActiveProfile;
        bool originalKeys = UsesOriginalWorldKeys(BuildList.SelectedItem as GameBuild);
        WorldKeysOriginalPanel.Visibility = originalKeys ? Visibility.Visible : Visibility.Collapsed;
        WorldKeysSummaryPanel.Visibility = originalKeys ? Visibility.Collapsed : Visibility.Visible;
        WorldKeysWorldsList.Visibility = originalKeys ? Visibility.Collapsed : Visibility.Visible;
        WorldKeysSwitch.Visibility = originalKeys ? Visibility.Collapsed : Visibility.Visible;
        WorldKeysSwitch.IsEnabled = !originalKeys;
        MummyMemoryPanel.IsEnabled = MummyMemoryMod.SupportsBuild(BuildList.SelectedItem as GameBuild);
        MummyMemorySwitch.IsChecked = profile?.MummyMemoryEnabled == true;
        RefreshLastWorld();
        RefreshExtras();
        if (originalKeys)
        {
            WorldKeysWorldsList.ItemsSource = Array.Empty<WorldKeyCard>();
            return;
        }
        WorldKeysSwitch.IsChecked = profile?.WorldKeysEnabled == true;
        string? userdata = CurrentGameDataDirectory();
        WorldKeysState? state = null;
        string? error = null;
        if (userdata != null)
            state = WorldKeysState.Load(userdata, out error);
        bool enabled = profile?.WorldKeysEnabled == true;
        var leaf = (System.Windows.Media.Brush)FindResource("LeafBrush");
        var soft = (System.Windows.Media.Brush)FindResource("BorderBrushSoft");

        if (userdata == null)
        {
            WorldKeysCountText.Text = "—";
            WorldKeysStatusText.Text = "Elige un perfil y una versión del juego para ver sus llaves.";
        }
        else if (state == null)
        {
            WorldKeysCountText.Text = "?";
            WorldKeysStatusText.Text = "No se pudo leer el estado de las llaves (" + error + "). No se ha cambiado nada.";
        }
        else
        {
            WorldKeysCountText.Text = state.Keys == 1 ? "1 llave" : state.Keys + " llaves";
            WorldKeysStatusText.Text = !enabled
                ? "World Keys está apagado en este perfil: el juego funciona como el original."
                : state.Claimed
                    ? "¡Keysplosion conseguida! (Gargantuar de Antiguo Egipto vencido, Día 6). Elige qué mundos abrir."
                    : "Todavía no hay llaves. Vence al Gargantuar de Antiguo Egipto (Día 6) y recibirás 10 de golpe (si ya lo venciste, pulsa JUGAR una vez: se entregan al arrancar).";
        }

        var cards = new List<WorldKeyCard>();
        foreach (var (id, name) in WorldKeysState.Worlds)
        {
            bool open = state?.IsOpen(id) == true;
            bool canOpen = enabled && state != null && !open && state.Keys > 0;
            string status = open ? "Abierto" : state?.Keys > 0 ? "Cerrado" : "Cerrado · sin llaves";
            cards.Add(new WorldKeyCard(id, name, status, open ? "✔ Abierto" : "Abrir (1 llave)", canOpen, open ? leaf : soft));
        }
        WorldKeysWorldsList.ItemsSource = cards;
    }

    private void WorldKeysSwitch_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || ActiveProfile is not PlayerProfile profile)
            return;
        profile.WorldKeysEnabled = WorldKeysSwitch.IsChecked == true;
        SaveState();
        RefreshWorldKeys();
        SetStatus(profile.WorldKeysEnabled
            ? "World Keys activado para «" + profile.Name + "»."
            : "World Keys desactivado para «" + profile.Name + "». Los mundos ya abiertos siguen abiertos.");
    }

    private CancellationTokenSource? _worldCancellation;
    private string? _firstGame;

    private void RefreshLastWorld()
    {
        RefreshInfiniteWorld();
        var build = BuildList.SelectedItem as GameBuild;
        if (_worldCancellation != null)
            return;
        /* Not read back from the panel: IsEnabled is also false while anything around it is off. */
        bool supported = LastWorldMod.SupportsBuild(build);
        LastWorldPanel.IsEnabled = supported;
        if (!supported)
        {
            LastWorldGame.Text = LastWorldState.Text = "";
            LastWorldStatus.Text = "Solo existe para la 13.5.2. Elige esa versión en la Biblioteca.";
            return;
        }
        LastWorldMod.WorldRecord? made = ReadyWorld(build!);
        string? builder = LastWorldMod.FindBuilder(AppContext.BaseDirectory);
        if (_firstGame == null || !File.Exists(_firstGame))
            _firstGame = LastWorldMod.FindFirstGame(
                Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamPath", null) as string, LastWorldMod.ShopFolders());
        LastWorldButton.IsEnabled = builder != null && _firstGame != null;
        LastWorldButton.Content = made == null ? "CREAR EL MUNDO" : "VOLVER A CREARLO";
        LastWorldPickButton.IsEnabled = builder != null;
        LastWorldSwitch.IsEnabled = made != null;
        LastWorldSwitch.IsChecked = made != null && ActiveProfile?.LastWorldEnabled == true;
        LastWorldMod.FirstGameKind kind = LastWorldMod.KindOf(_firstGame);
        bool used = LastWorldSwitch.IsChecked == true, playing = used && !ActiveProfile!.PlayOriginal;
        void Line(TextBlock line, bool good, string text)
        {
            line.Text = "● " + text;
            line.Foreground = good ? System.Windows.Media.Brushes.LightGreen : System.Windows.Media.Brushes.Goldenrod;
        }
        Line(LastWorldGame, kind != LastWorldMod.FirstGameKind.None, kind switch
        {
            LastWorldMod.FirstGameKind.Demo => "Modo demo: usas la demo gratis de Steam. No tienes la GOTY, y no hace falta: el mundo sale igual.",
            LastWorldMod.FirstGameKind.Full => "Modo GOTY: usas tu juego completo de Steam.",
            LastWorldMod.FirstGameKind.Other => "Usas el juego de esta carpeta: " + Path.GetDirectoryName(_firstGame),
            _ => made != null ? "El primer juego ya no está instalado. No hace falta: el mundo ya está creado." : "Sin juego: no tienes ni la demo ni la GOTY."
        });
        Line(LastWorldState, playing, made == null ? "Mundo sin crear."
            : playing ? "Mundo creado y PUESTO en este perfil."
            : used ? "Mundo creado, pero no sale: «Jugar con nuestros extras» está apagado."
            : "Mundo creado, pero QUITADO de este perfil. Enciéndelo abajo.");
        LastWorldDemoButton.Visibility = kind == LastWorldMod.FirstGameKind.None ? Visibility.Visible : Visibility.Collapsed;
        LastWorldPickButton.Content = kind is LastWorldMod.FirstGameKind.None or LastWorldMod.FirstGameKind.Demo
            ? "Ya tengo el juego (GOTY): elegir carpeta…" : "Usar otra carpeta…";
        LastWorldStatus.Text =
            made != null && builder != null && made.BuilderLength != new FileInfo(builder).Length
                ? "El mundo está creado, pero esta versión del launcher trae uno más nuevo: pulsa VOLVER A CREARLO."
            : made != null ? (made.Music ? "" : "Va sin su música: falta bass.dll en la carpeta del primer juego.")
            : builder == null ? "Esta copia del launcher no trae el constructor del mundo. Viene con el instalador."
            : _firstGame == null ? "No encuentro el primer Plants vs. Zombies. En su página de Steam, pulsa el botón de descargar la demo (es gratis, no compres nada) y vuelve aquí cuando se instale. Si ya lo tienes en otra carpeta, elígela."
            : "Juego encontrado: " + Path.GetDirectoryName(_firstGame) + ". Tarda unos minutos y ocupa algo más de 1 GB. Cuando el mundo esté creado, ese juego ya no hace falta.";
    }

    private LastWorldMod.WorldRecord? ReadyWorld(GameBuild build)
    {
        var package = new FileInfo(build.ObbPath);
        return package.Exists ? LastWorldMod.Ready(LastWorldMod.FolderFor(_store.RootDirectory, build), package.Length) : null;
    }

    /* The official demo installs the same main.pak and bass.dll as the full game (checked 2026-12-24).
     * Only its shop page is opened: the player downloads it from Steam. */
    private void LastWorldDemoButton_Click(object sender, RoutedEventArgs e)
    {
        try
        {
            Process.Start(new ProcessStartInfo(LastWorldMod.DemoPage) { UseShellExecute = true });
        }
        catch (System.ComponentModel.Win32Exception ex)
        {
            LastWorldStatus.Text = "No se pudo abrir la página: " + LastWorldMod.DemoPage + " (" + ex.Message + ")";
        }
    }

    private void LastWorldPickButton_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Elige main.pak en la carpeta de tu Plants vs. Zombies de PC",
            Filter = "Datos del juego (main.pak)|main.pak",
            CheckFileExists = true
        };
        if (dialog.ShowDialog(this) != true)
            return;
        if (!LastWorldMod.IsGamePackage(dialog.FileName))
        {
            MessageBox.Show("Ese archivo no es de Plants vs. Zombies para PC.", "Los orígenes", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }
        _firstGame = dialog.FileName;
        RefreshLastWorld();
    }

    private async void LastWorldButton_Click(object sender, RoutedEventArgs e)
    {
        if (_worldCancellation != null)
        {
            _worldCancellation.Cancel();
            return;
        }
        if (BuildList.SelectedItem is not GameBuild build || _firstGame is not string firstGame ||
            LastWorldMod.FindBuilder(AppContext.BaseDirectory) is not string builder)
            return;
        if (RunningGames.Current().Count > 0)
        {
            MessageBox.Show("Cierra el juego antes de crear el mundo.", "Los orígenes", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        PlayerProfile? profile = ActiveProfile;
        _worldCancellation = new CancellationTokenSource();
        LastWorldButton.Content = "CANCELAR";
        LastWorldPickButton.IsEnabled = LastWorldSwitch.IsEnabled = false;
        LastWorldProgress.Value = 0;
        LastWorldProgress.Visibility = Visibility.Visible;
        LastWorldStatus.Text = "Creando el mundo. Puedes seguir usando el launcher; no abras el juego hasta que termine.";
        string? failure = null;
        try
        {
            var progress = new Progress<double>(p => LastWorldProgress.Value = p * 100);
            CancellationToken cancel = _worldCancellation.Token;
            string folder = LastWorldMod.FolderFor(_store.RootDirectory, build);
            await Task.Run(() => LastWorldMod.BuildAsync(builder, build, firstGame, folder, progress, cancel));
            if (profile != null)
            {
                profile.LastWorldEnabled = true;
                SaveState();
            }
            SetStatus("«Los orígenes» está creado" + (profile != null ? " y activado para «" + profile.Name + "»." : "."));
        }
        catch (OperationCanceledException)
        {
            failure = "Cancelado. No se ha cambiado nada.";
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException or InvalidOperationException or System.ComponentModel.Win32Exception)
        {
            failure = "No se pudo crear el mundo: " + ex.Message;
        }
        finally
        {
            _worldCancellation.Dispose();
            _worldCancellation = null;
            LastWorldProgress.Visibility = Visibility.Collapsed;
            RefreshLastWorld();
            if (failure != null)
                LastWorldStatus.Text = failure;
        }
    }

    private void LastWorldSwitch_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || ActiveProfile is not PlayerProfile profile)
            return;
        profile.LastWorldEnabled = LastWorldSwitch.IsChecked == true;
        SaveState();
        RefreshLastWorld();
        SetStatus("«Los orígenes» " + (profile.LastWorldEnabled ? "activado" : "desactivado") + " para «" + profile.Name + "».");
    }

    /* ---- The infinite world: data out of the player's own game, made the first time it is switched on ---- */

    private CancellationTokenSource? _infiniteCancellation;

    private void RefreshInfiniteWorld()
    {
        if (_infiniteCancellation != null)
            return;
        var build = BuildList.SelectedItem as GameBuild;
        bool supported = InfiniteWorldMod.SupportsBuild(build);
        InfiniteWorldPanel.IsEnabled = supported;
        InfiniteWorldSwitch.IsEnabled = true;
        bool on = ActiveProfile?.InfiniteWorldEnabled == true;
        InfiniteWorldSwitch.IsChecked = on;
        InfiniteWorldStatus.Text =
            !supported ? "Solo existe para la 13.5.2. Elige esa versión en la Biblioteca."
            : !on ? ""
            : ActiveProfile!.LastWorldEnabled && ReadyWorld(build!) != null && !InfiniteWorldMod.IsIn(Path.Combine(LastWorldMod.FolderFor(_store.RootDirectory, build!), LastWorldMod.DataFolder))
                ? "Para usarlo a la vez que «Los orígenes», pulsa arriba VOLVER A CREARLO: ese mundo es de una versión anterior."
            : "Está activado.";
    }

    /* Makes it if it is not there or is from another version of the launcher. */
    private async Task PrepareInfiniteWorldAsync(GameBuild build, CancellationToken cancel)
    {
        string folder = InfiniteWorldMod.FolderFor(_store.RootDirectory, build);
        string? builder = LastWorldMod.FindBuilder(AppContext.BaseDirectory);
        long length = new FileInfo(build.ObbPath).Length;
        if (InfiniteWorldMod.IsCurrent(folder, length, builder))
            return;
        if (RunningGames.Current().Count > 0 && InfiniteWorldMod.Ready(folder, length) != null)
            return; /* an open game may be reading it */
        if (builder == null)
            throw new InvalidDataException("Esta copia del launcher no trae el constructor de mundos. Viene con el instalador.");
        await Task.Run(() => InfiniteWorldMod.BuildAsync(builder, build, folder, cancel), cancel);
    }

    private async void InfiniteWorldSwitch_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || ActiveProfile is not PlayerProfile profile || BuildList.SelectedItem is not GameBuild build)
            return;
        string? failure = null;
        if (InfiniteWorldSwitch.IsChecked == true && !profile.InfiniteWorldEnabled)
        {
            _infiniteCancellation = new CancellationTokenSource();
            InfiniteWorldSwitch.IsEnabled = false;
            InfiniteWorldStatus.Text = "Preparándolo con los datos de tu juego. Tarda menos de un minuto en la mayoría de ordenadores…";
            try
            {
                await PrepareInfiniteWorldAsync(build, _infiniteCancellation.Token);
                profile.InfiniteWorldEnabled = true;
            }
            catch (OperationCanceledException)
            {
                failure = "Cancelado. No se ha cambiado nada.";
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException or InvalidOperationException or System.ComponentModel.Win32Exception)
            {
                failure = "No se pudo preparar: " + ex.Message;
            }
            finally
            {
                _infiniteCancellation.Dispose();
                _infiniteCancellation = null;
            }
        }
        else
        {
            profile.InfiniteWorldEnabled = false;
        }
        if (failure == null)
        {
            SaveState();
            SetStatus("«El mundo infinito» " + (profile.InfiniteWorldEnabled ? "activado" : "desactivado") + " para «" + profile.Name + "».");
        }
        RefreshInfiniteWorld();
        if (failure != null)
            InfiniteWorldStatus.Text = failure;
    }

    /* Ajustes, «Extras de PC Native»: every addition of ours in one place, and one switch for all. */
    private void RefreshExtras()
    {
        if (ActiveProfile is not PlayerProfile profile)
            return;
        bool extras = !profile.PlayOriginal;
        ExtrasMasterSwitch.IsChecked = HomeExtrasSwitch.IsChecked = extras;
        HomeExtrasText.Text = extras ? "Jugar con nuestros extras" : "Juego original, sin nuestros extras";
        ExtrasIntro.Text = "Todo lo que hemos añadido nosotros y no viene así en el juego original. Se guarda en el perfil «" + profile.Name + "».";
        ExtrasKeysSwitch.IsChecked = WorldKeysSwitch.IsChecked = profile.WorldKeysEnabled;
        ExtrasMenuSwitch.IsChecked = profile.EnabledModIds?.Contains(BuiltInMods.ModMenuId) == true;
        ExtrasExchangeSwitch.IsChecked = profile.ExchangeButtons;
        foreach (FrameworkElement row in new FrameworkElement[] { RowExtrasKeys, RowExtrasMenu, RowExtrasExchange, RowExtrasWorld, RowExtrasInfinite, RowExtrasMummy })
            row.IsEnabled = extras;
        HomeExchangeButton.Visibility = HomeExchangeHint.Visibility = HomeSellButton.Visibility = HomeSellHint.Visibility =
            profile.UsesExchange ? Visibility.Visible : Visibility.Collapsed;
    }

    private void ExtrasMaster_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || sender is not CheckBox box || ActiveProfile is not PlayerProfile profile)
            return;
        profile.PlayOriginal = box.IsChecked != true;
        SaveState();
        RefreshExtras();
        RefreshLastWorld();
        SetStatus(profile.PlayOriginal
            ? "«" + profile.Name + "» jugará al juego original, sin nuestros extras. Tus elecciones se recuerdan."
            : "«" + profile.Name + "» jugará con los extras que tengas elegidos en Ajustes.");
    }

    private void ExtrasSwitch_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || ActiveProfile is not PlayerProfile profile)
            return;
        profile.WorldKeysEnabled = ExtrasKeysSwitch.IsChecked == true;
        profile.ExchangeButtons = ExtrasExchangeSwitch.IsChecked == true;
        profile.EnabledModIds ??= [];
        profile.SandboxToolkitEnabled = ExtrasMenuSwitch.IsChecked == true;
        if (profile.SandboxToolkitEnabled)
            profile.EnabledModIds.Add(BuiltInMods.ModMenuId);
        else
            profile.EnabledModIds.Remove(BuiltInMods.ModMenuId);
        SaveState();
        RefreshWorldKeys();
        RefreshMods();
        SetStatus("Extras de «" + profile.Name + "» guardados. Se aplican la próxima vez que pulses JUGAR.");
    }

    private void MummyMemorySwitch_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || ActiveProfile is not PlayerProfile profile)
            return;
        profile.MummyMemoryEnabled = MummyMemorySwitch.IsChecked == true;
        SaveState();
        SetStatus(profile.MummyMemoryEnabled
            ? "Mummy Memory activado para «" + profile.Name + "»: Días 7, 16 y 23 de Antiguo Egipto."
            : "Mummy Memory desactivado para «" + profile.Name + "». Vuelven los niveles originales.");
    }

    private void OpenWorldWithKey_Click(object sender, RoutedEventArgs e)
    {
        if ((sender as Button)?.Tag is not string worldId)
            return;
        string? userdata = CurrentGameDataDirectory();
        if (userdata == null)
            return;
        WorldKeysState? state = WorldKeysState.Load(userdata, out string? error);
        if (state == null)
        {
            MessageBox.Show("No se pudo leer el estado de las llaves: " + error, "World Keys",
                MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }
        string name = WorldKeysState.Worlds.First(w => w.Id == worldId).Name;
        if (MessageBox.Show("¿Usar 1 llave para abrir «" + name + "»?\n\nTe quedarán " + (state.Keys - 1) +
                            " llaves. El mundo se abrirá en tu partida la próxima vez que pulses JUGAR.",
                            "World Keys", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
            return;
        if (!state.TryOpen(worldId))
        {
            RefreshWorldKeys();
            return;
        }
        try
        {
            state.Save(userdata);
            SetStatus("«" + name + "» abierto con una llave. Quedan " + state.Keys + ". Se aplica al pulsar JUGAR.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            MessageBox.Show("No se pudo guardar: " + ex.Message, "World Keys", MessageBoxButton.OK, MessageBoxImage.Error);
        }
        RefreshWorldKeys();
    }

    private void ShowRuntimeVersion()
    {
        EngineRuntime? runtime = SelectedRuntime;
        if (runtime == null)
        {
            BuildStatusText.Text = "Motor no seleccionado · falta una versión registrada compatible";
            RuntimeVersionText.Text = "No se iniciará ninguna ruta de desarrollo ni una ruta heredada de state.json.";
            NewsText.Text = BuildNewsText();
            return;
        }

        BuildStatusText.Text = "Motor " + runtime.DisplayName + " · " + runtime.Status;
        RuntimeVersionText.Text = runtime.Version + "\nSHA-256: " + runtime.ExecutableSha256 +
                                  "\nRuta: " + runtime.ExecutablePath;
        NewsText.Text = BuildNewsText();
    }

    private void UpdateHome()
    {
        if (HomeHeadline == null)
            return;
        RefreshWorldKeys(); /* M0.8.47: profile/build changes land here too */
        var profile = ActiveProfile;
        var build = (BuildList.SelectedItem as GameBuild) ?? _builds.FirstOrDefault();
        if (build == null)
        {
            HomeHeadline.Text = "¡Hola, vecino!";
            HomeSubline.Text = "Todavía no tienes el juego instalado. El launcher puede descargar la versión 13.5.2 " +
                               "desde una fuente fija y comprobar su huella SHA-256 antes de instalarla.";
            HomePlayButton.Content = "INSTALAR EL JUEGO";
            HomePlayButton.IsEnabled = true;
        }
        else
        {
            EngineRuntime? runtime = SelectedRuntime;
            bool canLaunch = runtime != null && runtime.SupportedBuildIds.Contains(build.Id, StringComparer.Ordinal);
            HomeHeadline.Text = "¡Hola, " + (profile?.Name ?? "vecino") + "!";
            HomeSubline.Text = "PvZ 2 " + build.DisplayName + " instalado (" + build.Architecture + "). " +
                               (canLaunch ? "Motor: " + runtime!.DisplayName + " (" + runtime.Status + ")." : "No hay un motor registrado compatible con esta instalación y perfil.");
            HomePlayButton.Content = canLaunch ? "JUGAR" : "MOTOR NO DISPONIBLE";
            HomePlayButton.IsEnabled = canLaunch;
        }
    }

    private void HomePlay_Click(object sender, RoutedEventArgs e)
    {
        if (_builds.Count > 0)
        {
            if (BuildList.SelectedItem == null)
                BuildList.SelectedItem = _builds.FirstOrDefault(b => b.Id == ActiveProfile?.PreferredBuildId) ?? _builds[0];
            RunSelected_Click(sender, e);
            return;
        }

        /* Not installed: use the catalogue's verified direct download. */
        var installable = _catalogVersions.FirstOrDefault(v => v.SupportsDirectDownload);
        if (installable == null)
        {
            MessageBox.Show("No hay ninguna versión con descarga verificada en el catálogo.", "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        CatalogList.SelectedItem = installable;
        MainTabs.SelectedItem = CatalogTab;
        DownloadSelectedVersion_Click(sender, e);
    }

    private string? CurrentGameDataDirectory()
    {
        var profile = ActiveProfile;
        var build = (BuildList.SelectedItem as GameBuild) ?? _builds.FirstOrDefault();
        return profile == null || build == null ? null : _store.GetProfileGameDataDirectory(profile, build);
    }

    /* Local coin -> gem exchange. The store's gem products already work with
     * gems; this only gives the player a way to obtain them offline. It edits
     * the two pp.dat balances and never touches the store or the OBB. */
    private void HomeExchange_Click(object sender, RoutedEventArgs e)
    {
        ExchangeRates rates = CurrentExchangeRates();
        ExchangeCycleInfo cycle = rates.AnalyzeCycle();
        string? pp = PrepareExchange();
        if (pp == null)
            return;
        string warning = cycle.IsProfitable ? "\n\nATENCIÓN · " + cycle.Summary : "";
        MessageBoxResult answer = MessageBox.Show(
            $"¿Cambiar {rates.CoinCost:N0} monedas por {rates.GemGain:N0} gemas?\n\nSe guarda en pp.dat y se crea una copia de seguridad.{warning}",
            "PvZ 2 · PC Native", MessageBoxButton.YesNo, MessageBoxImage.Question);
        if (answer != MessageBoxResult.Yes)
            return;
        try
        {
            ExchangeResult result = SaveExchange.ExchangeWithDetails(pp, rates.CoinCost, rates.GemGain);
            AppendExchangeLog($"profile=\"{ActiveProfile?.Name}\" id={ActiveProfile?.Id} action=coins_to_gems rates={rates.CoinCost}->{rates.GemGain} coins={result.OldCoins}->{result.Coins} gems={result.OldGems}->{result.Gems} backup=\"{result.BackupPath}\" cycle_profitable={cycle.IsProfitable}");
            SetStatus("Cambio hecho: monedas " + result.OldCoins.ToString("N0") + " → " + result.Coins.ToString("N0") + ", gemas " + result.OldGems.ToString("N0") + " → " + result.Gems.ToString("N0") + ".");
            MessageBox.Show("Cambio hecho y verificado.\n\nMonedas: " + result.Coins + "\nGemas: " + result.Gems + "\n\nCopia: " + result.BackupPath,
                "PvZ 2 · PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (Exception ex)
        {
            MessageBox.Show("No se pudo cambiar: " + ex.Message, "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    /* Object 2: local gem -> coin exchange (the reverse direction). */
    private void HomeSellGems_Click(object sender, RoutedEventArgs e)
    {
        ExchangeRates rates = CurrentExchangeRates();
        ExchangeCycleInfo cycle = rates.AnalyzeCycle();
        string? pp = PrepareExchange();
        if (pp == null)
            return;
        string warning = cycle.IsProfitable ? "\n\nATENCIÓN · " + cycle.Summary : "";
        MessageBoxResult answer = MessageBox.Show(
            $"¿Cambiar {rates.GemCost:N0} gemas por {rates.CoinGain:N0} monedas?\n\nSe guarda en pp.dat y se crea una copia de seguridad.{warning}",
            "PvZ 2 · PC Native", MessageBoxButton.YesNo, MessageBoxImage.Question);
        if (answer != MessageBoxResult.Yes)
            return;
        try
        {
            ExchangeResult result = SaveExchange.ExchangeGemsForCoinsWithDetails(pp, rates.GemCost, rates.CoinGain);
            AppendExchangeLog($"profile=\"{ActiveProfile?.Name}\" id={ActiveProfile?.Id} action=gems_to_coins rates={rates.GemCost}->{rates.CoinGain} coins={result.OldCoins}->{result.Coins} gems={result.OldGems}->{result.Gems} backup=\"{result.BackupPath}\" cycle_profitable={cycle.IsProfitable}");
            SetStatus("Cambio hecho: monedas " + result.OldCoins.ToString("N0") + " → " + result.Coins.ToString("N0") + ", gemas " + result.OldGems.ToString("N0") + " → " + result.Gems.ToString("N0") + ".");
            MessageBox.Show("Cambio hecho y verificado.\n\nMonedas: " + result.Coins + "\nGemas: " + result.Gems + "\n\nCopia: " + result.BackupPath,
                "PvZ 2 · PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (Exception ex)
        {
            MessageBox.Show("No se pudo cambiar: " + ex.Message, "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private void OpenSaves_Click(object sender, RoutedEventArgs e)
    {
        string? dir = CurrentGameDataDirectory();
        if (dir == null)
        {
            MessageBox.Show("Primero instala el juego.", "PvZ 2 · PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        Directory.CreateDirectory(dir);
        OpenFolder(dir);
    }

    private void OpenLastLog_Click(object sender, RoutedEventArgs e)
    {
        var profile = ActiveProfile;
        var build = (BuildList.SelectedItem as GameBuild) ?? _builds.FirstOrDefault();
        string? log = profile == null || build == null ? null : _store.GetMostRecentSessionLog(profile, build);
        if (log == null || !File.Exists(log))
        {
            MessageBox.Show("Todavía no hay ningún registro: juega una partida desde el launcher primero.",
                "PvZ 2 · PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        var viewer = new LogViewerWindow(log) { Owner = this };
        viewer.Show();
    }

    private async void SaveSupportReport_Click(object sender, RoutedEventArgs e)
    {
        PlayerProfile? profile = ActiveProfile;
        if (profile == null)
            return;
        SendLogButton.IsEnabled = false;
        SetStatus("Preparando el registro…");
        try
        {
            string desktop = Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory);
            string file = await Task.Run(() => SupportReport.Create(_store.SessionsDirectory, profile.Id, desktop, DateTime.Now, SupportReport.DescribePc()));
            SetStatus("Registro guardado: " + file);
            System.Diagnostics.Process.Start("explorer.exe", $"/select,\"{file}\"");
            MessageBox.Show(this, "Listo. En el Escritorio está el archivo:\n\n" + Path.GetFileName(file) +
                "\n\nEnvíalo a quien te ayuda. Lleva tus últimas partidas anotadas y qué PC tienes (también el nombre de tu usuario de Windows, dentro de las rutas). No lleva el juego ni tus guardados.",
                "Enviar registro", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            SetStatus("No se pudo preparar el registro.");
            MessageBox.Show(this, ex.Message, "Enviar registro", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        finally
        {
            SendLogButton.IsEnabled = true;
        }
    }

    private async Task CheckForUpdatesInBackgroundAsync()
    {
        if (SuppressStartupDialogs || _startupUpdateCheckStarted)
            return;
        _startupUpdateCheckStarted = true;
        try
        {
            UpdateChannel ch = GitHubUpdater.ParseChannel(_state.Settings?.UpdateChannel);
            UpdateCheckResult result = await GitHubUpdater.CheckForUpdatesAsync(ch);
            _latestUpdateCheck = result;
            if (!IsLoaded)
                return;
            if (result.Succeeded && result.UpdateAvailable && result.Candidate != null)
            {
                UpdateAvailableButton.Content = $"↑ Nueva versión {result.Candidate.Version}";
                UpdateAvailableButton.Visibility = Visibility.Visible;
                SetStatus($"Actualización disponible en GitHub: {result.Candidate.DisplayName}. Pulsa «Actualizar» para ver detalles.");
            }
            else
            {
                UpdateAvailableButton.Visibility = Visibility.Collapsed;
            }
        }
        catch
        {
            // Never disrupt normal startup when offline or GitHub is unreachable.
        }
    }

    private void UpdateLauncher_Click(object sender, RoutedEventArgs e)
    {
        var dlg = new UpdateDialog(_store, _state, LoadSettingsIntoControls, _latestUpdateCheck) { Owner = this };
        dlg.ShowDialog();
    }

    /* A saved game is the game's own No_Backup folder (pp.dat, local_profiles,
     * ...). Importing copies it into the active profile's data for the selected
     * version; nothing is moved or deleted, and an existing save there is kept
     * as a dated backup first. */
    private void ImportSave_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFolderDialog { Title = "Elige la carpeta userdata de la partida que quieres traer" };
        string? suggested = FindSuggestedSave();
        if (suggested != null)
            dialog.InitialDirectory = suggested;
        if (dialog.ShowDialog(this) == true)
            ImportSaveFrom(dialog.FolderName);
    }

    private static string? FindSuggestedSave()
    {
        DirectoryInfo? directory = new(AppContext.BaseDirectory);
        while (directory != null)
        {
            string candidate = Path.Combine(directory.FullName, "PARTIDA_GUARDADA", "userdata");
            if (Directory.Exists(candidate) && File.Exists(Path.Combine(candidate, "pp.dat")))
                return candidate;
            directory = directory.Parent;
        }
        return null;
    }

    private void ImportSaveFrom(string source)
    {
        string? target = CurrentGameDataDirectory();
        if (target == null)
        {
            MessageBox.Show("Primero instala el juego.", "PvZ 2 · PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        if (!File.Exists(Path.Combine(source, "pp.dat")))
        {
            MessageBox.Show("Esa carpeta no parece una partida de PvZ 2 (falta pp.dat).", "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }
        try
        {
            if (Directory.Exists(target) && Directory.EnumerateFileSystemEntries(target).Any())
            {
                string backup = target.TrimEnd('\\', '/') + "_copia_" + DateTime.Now.ToString("yyyyMMdd_HHmmss");
                CopyDirectory(target, backup);
            }
            CopyDirectory(source, target);
            SetStatus("Partida importada desde " + source + " al perfil " + ActiveProfile?.Name + ".");
            MessageBox.Show("Partida importada. La original no se ha tocado.", "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (Exception ex)
        {
            MessageBox.Show("No se pudo importar la partida:\n" + ex.Message, "PvZ 2 · PC Native",
                MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private static void CopyDirectory(string source, string target)
    {
        Directory.CreateDirectory(target);
        foreach (string dir in Directory.GetDirectories(source, "*", SearchOption.AllDirectories))
            Directory.CreateDirectory(Path.Combine(target, Path.GetRelativePath(source, dir)));
        foreach (string file in Directory.GetFiles(source, "*", SearchOption.AllDirectories))
            File.Copy(file, Path.Combine(target, Path.GetRelativePath(source, file)), true);
    }

    /* M0.3.9 update recovery: a staged installer update writes update_result.txt
     * (OK/FAIL) and keeps Launcher.bak / JUGAR.bak only while it runs. If the
     * launcher starts with those leftovers (an interrupted attempt), they are
     * cleaned and the result is shown once. */
    private void CheckUpdateRecovery()
    {
        string? packageRoot = PublicPackage.Current?.RootDirectory;
        if (string.IsNullOrWhiteSpace(packageRoot))
            return;
        string? message = UpdateRecovery.RecoverOnStartup(packageRoot, DateTime.UtcNow);
        if (string.IsNullOrWhiteSpace(message) || SuppressStartupDialogs)
            return;
        MessageBox.Show(this, message, "PvZ 2 · PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
    }

    /* Offered once per launcher data folder: a save found next to the launcher
     * (D:\PVZ2PC\PARTIDA_GUARDADA on the developer's PC) and an empty profile. */
    private void OfferSaveImportOnce()
    {
        if (SuppressStartupDialogs)
            return;
        if (string.Equals(ActiveProfile?.Name, "Prueba M0.8.46g", StringComparison.Ordinal))
            return; // Keep the recovery profile empty and independent of existing user saves.
        try
        {
            string marker = Path.Combine(_store.LauncherDirectory, "save_import_offered.txt");
            if (File.Exists(marker))
                return;
            string? suggested = FindSuggestedSave();
            string? target = CurrentGameDataDirectory();
            if (suggested == null || target == null)
                return;
            bool empty = !Directory.Exists(target) || !File.Exists(Path.Combine(target, "pp.dat"));
            Directory.CreateDirectory(_store.LauncherDirectory);
            if (!empty)
            {
                File.WriteAllText(marker, DateTime.Now.ToString("O") + " profile already has a save");
                return;
            }
            var answer = MessageBox.Show(this,
                "He encontrado una partida guardada en:\n" + suggested + "\n\n¿Quieres usarla en el perfil «" +
                ActiveProfile?.Name + "»? (Se copia; la original no se toca.)",
                "PvZ 2 · PC Native", MessageBoxButton.YesNo, MessageBoxImage.Question);
            /* Remembered only once the player has actually answered. */
            File.WriteAllText(marker, DateTime.Now.ToString("O") + " answered " + answer);
            if (answer == MessageBoxResult.Yes)
                ImportSaveFrom(suggested);
        }
        catch (Exception ex)
        {
            SetStatus("No se pudo comprobar si había una partida para importar: " + ex.Message);
        }
    }

    /* The Mods folder is created on first use with a short guide, and the
     * built-in Mod Menu mod is copied into Mods\mod-menu when missing. */
    private void EnsureModsFolder()
    {
        Directory.CreateDirectory(_store.ModsDirectory);
        _builtInModsError = "";
        try
        {
            BuiltInMods.Ensure(_store.ModsDirectory);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            _builtInModsError = ex.Message;
        }
        string readme = Path.Combine(_store.ModsDirectory, "LEEME.txt");
        bool writeReadme = !File.Exists(readme);
        if (!writeReadme)
        {
            try
            {
                /* Replace only the old Launcher-generated guide from 0.3.4 and earlier. */
                writeReadme = File.ReadAllText(readme).Contains("Sandbox Toolkit integrado", StringComparison.Ordinal);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
            {
                writeReadme = false;
            }
        }
        if (writeReadme)
        {
            File.WriteAllText(readme,
                "Carpeta de mods de PvZ 2 · PC Native\r\n" +
                "=====================================\r\n\r\n" +
                "Cada mod va en su propia subcarpeta con mod.json y, si quieres, una imagen\r\n" +
                "(\"image\": \"icon.png\", PNG/JPG/BMP/GIF de hasta 4 MiB). Si no indicas image,\r\n" +
                "se busca icon.png o image.png en la carpeta del mod.\r\n\r\n" +
                "El Mod Menu es un mod integrado: su carpeta mod-menu se crea sola y se activa\r\n" +
                "por perfil con el interruptor de su tarjeta, en la pestaña Mods. Dentro del\r\n" +
                "juego se abre con F8.\r\n\r\n" +
                "Los mods de recursos externos se montan con \"Importar overlay local\" en la\r\n" +
                "pestaña Mods (o con tools/mod_manager.py); cada perfil y versión guarda su\r\n" +
                "propio overlay.\r\n\r\n" +
                "Importante: no compartas archivos originales del juego (APK, OBB, .so); los mods\r\n" +
                "deben contener solo vuestros propios cambios.\r\n",
                new UTF8Encoding(false));
        }
    }

    private void RefreshCatalog()
    {
        _catalogVersions.Clear();
        foreach (var version in VersionCatalog.Versions)
            _catalogVersions.Add(version);

        if (_catalogVersions.Count > 0 && CatalogList.SelectedItem == null)
            CatalogList.SelectedIndex = 0;
    }

    private void RefreshBuildSelectionForProfile()
    {
        var profile = ActiveProfile;
        if (profile == null)
            return;

        var preferred = _builds.FirstOrDefault(b => b.Id == profile.PreferredBuildId);
        if (preferred != null)
        {
            BuildList.SelectedItem = preferred;
        }
        else if (_builds.Count > 0)
        {
            BuildList.SelectedItem = _builds[0];
            profile.PreferredBuildId = _builds[0].Id;
            SaveState();
        }
        else
        {
            BuildList.SelectedItem = null;
        }
        RefreshEngineRuntimes();
        RefreshResourceOverlayControls();
    }

    private ModInventorySnapshot RefreshMods()
    {
        EnsureModsFolder();
        ModInventorySnapshot inventory = ModManifestInventory.Scan(_store.ModsDirectory);
        List<ModCard> cards = inventory.Mods.ToList();
        PlayerProfile? profile = ActiveProfile;
        foreach (ModCard card in cards)
        {
            bool builtInMenu = card.Builtin == BuiltInMods.ModMenuBuiltin && card.Id == BuiltInMods.ModMenuId;
            card.CanToggle = builtInMenu;
            card.IsEnabled = builtInMenu && profile?.EnabledModIds?.Contains(card.Id) == true;
            card.PreviewImage = null;
            if (!string.IsNullOrEmpty(card.ImagePath))
            {
                card.PreviewImage = LoadModImage(card.ImagePath, out string imageError);
                if (imageError.Length > 0 && card.ImageError.Length == 0)
                    card.ImageError = imageError;
            }
        }
        var issues = new List<string>(inventory.Issues);
        if (_builtInModsError.Length > 0)
            issues.Add("mod-menu (integrado) — " + _builtInModsError);
        ModsCardsList.ItemsSource = cards;
        ModsIssuesList.ItemsSource = issues;
        int enabled = cards.Count(card => card.IsEnabled);
        ModsCountText.Text = cards.Count == 0
            ? "Sin mods válidos"
            : cards.Count + (cards.Count == 1 ? " mod · " : " mods · ") + enabled +
              (enabled == 1 ? " activo" : " activos");
        ModsEmptyPanel.Visibility = cards.Count == 0 && issues.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
        RefreshResourceOverlayControls();
        return inventory;
    }

    private static object? LoadModImage(string path, out string error)
    {
        error = "";
        try
        {
            var bitmap = new BitmapImage();
            bitmap.BeginInit();
            bitmap.CacheOption = BitmapCacheOption.OnLoad;
            bitmap.CreateOptions = BitmapCreateOptions.IgnoreColorProfile;
            bitmap.UriSource = new Uri(Path.GetFullPath(path), UriKind.Absolute);
            bitmap.DecodePixelWidth = 192;
            bitmap.EndInit();
            bitmap.Freeze();
            return bitmap;
        }
        catch (Exception ex) when (ex is not OutOfMemoryException)
        {
            error = "No se pudo leer la imagen: " + ex.Message;
            return null;
        }
    }

    private void ModToggle_Click(object sender, RoutedEventArgs e)
    {
        if (!_ready || sender is not CheckBox box || ActiveProfile is not PlayerProfile profile)
            return;
        string modId = box.Tag as string ?? "";
        bool enabled = box.IsChecked == true;
        if (modId != BuiltInMods.ModMenuId)
        {
            RefreshMods();
            return;
        }
        profile.EnabledModIds ??= [];
        if (enabled)
            profile.EnabledModIds.Add(modId);
        else
            profile.EnabledModIds.Remove(modId);
        /* Keep the legacy bool in sync so older state readers still see it. */
        profile.SandboxToolkitEnabled = enabled;
        SaveState();
        RefreshMods();
        RefreshExtras();
        SetStatus(enabled
            ? "Mod Menu activado solo para «" + profile.Name + "». Abre el juego y pulsa F8."
            : "Mod Menu desactivado para «" + profile.Name + "». Sus archivos locales se conservan.");
    }

    private void RefreshResourceOverlayControls()
    {
        if (ResourceOverlaySwitch == null || ResourceOverlayStatusText == null)
            return;

        _refreshingOverlayControls = true;
        try
        {
            PlayerProfile? profile = ActiveProfile;
            GameBuild? build = BuildList.SelectedItem as GameBuild;
            if (profile == null || build == null)
            {
                ResourceOverlaySwitch.IsChecked = false;
                ResourceOverlaySwitch.IsEnabled = false;
                ResourceOverlayStatusText.Text = "Selecciona un perfil y una versión del juego.";
                return;
            }

            profile.ResourceOverlayIdsByBuild ??= [];
            profile.EnabledResourceOverlayBuildIds ??= [];
            bool hasId = profile.ResourceOverlayIdsByBuild.TryGetValue(build.Id, out string? overlayId) &&
                         !string.IsNullOrWhiteSpace(overlayId);
            bool enabled = hasId && profile.EnabledResourceOverlayBuildIds.Contains(build.Id);
            string path = hasId ? _store.GetProfileModOverlayDirectory(profile, build, overlayId!) : "";
            bool exists = hasId && File.Exists(Path.Combine(path, "overlay-manifest.json"));
            bool runtimeSupportsOverlay = SelectedRuntime?.SupportsResourceOverlay == true;

            ResourceOverlaySwitch.IsChecked = enabled && exists;
            ResourceOverlaySwitch.IsEnabled = exists && (runtimeSupportsOverlay || enabled);
            if (!hasId)
                ResourceOverlayStatusText.Text = "No hay un overlay importado para «" + profile.Name + "» / " + build.DisplayName + ".";
            else if (!exists)
                ResourceOverlayStatusText.Text = "El overlay seleccionado ya no está en el almacén del perfil. JUGAR bloqueará la activación hasta volver a importarlo.";
            else if (!runtimeSupportsOverlay)
                ResourceOverlayStatusText.Text = "Overlay importado, pero «" + (SelectedRuntime?.DisplayName ?? "el motor actual") + "» no declara soporte. No se enviará resource_overlay a un runtime que podría ignorarlo.";
            else
                ResourceOverlayStatusText.Text = (enabled ? "Activado" : "Desactivado") +
                    " · perfil «" + profile.Name + "» · " + build.DisplayName + " · ID " + overlayId +
                    ". Los hashes se vuelven a comprobar al iniciar.";
        }
        finally
        {
            _refreshingOverlayControls = false;
        }
    }

    private PlayerProfile? ActiveProfile =>
        PlayerSelector.SelectedItem as PlayerProfile ??
        _state.Profiles.FirstOrDefault(p => p.Id == _state.ActiveProfileId && !p.Archived);

    private void SetStatus(string message)
    {
        if (StatusText != null)
            StatusText.Text = DateTime.Now.ToString("HH:mm:ss") + "  ·  " + message;
    }

    private void UpdateBuildDetails(GameBuild? build)
    {
        if (build == null)
        {
            BuildDetails.Text = "No hay versiones registradas.\n\nPulsa «Añadir archivos locales» para seleccionar la biblioteca libPVZ2.so y su archivo OBB.";
            return;
        }

        BuildDetails.Text =
            "Versión: " + build.DisplayName + "\n" +
            "Paquete Android: " + (string.IsNullOrWhiteSpace(build.PackageName) ? "No registrado" : build.PackageName) + "\n" +
            "VersionCode: " + build.VersionCode + "\n" +
            "Arquitectura ELF: " + build.Architecture + "\n" +
            "Biblioteca: " + build.SoPath + "\n" +
            "SHA-256 .so: " + build.SoSha256 + "\n" +
            "Tamaño .so: " + build.SoLength.ToString("N0") + " bytes\n\n" +
            "Datos OBB: " + build.ObbPath + "\n" +
            "SHA-256 OBB: " + build.ObbSha256 + "\n" +
            "Tamaño OBB: " + build.ObbLength.ToString("N0") + " bytes\n\n" +
            "Dependencias ELF empaquetadas: " + (build.NativeLibraries?.Count ?? 0) + "\n" +
            string.Join("\n", (build.NativeLibraries ?? []).Select(x => "  " + x.Name + " · " + x.Length.ToString("N0") + " bytes · SHA-256 " + x.Sha256)) + "\n\n" +
            "SHA-256 paquete descargado: " + build.PackageSha256 + "\n" +
            "Origen declarado: " + build.SourceLabel + "\n" +
            "Procedencia: " + build.Provenance + "\n\n" +
            "El importador comprueba el manifest, package, versionCode, ELF, OBB y hashes locales. No certifica la firma criptográfica del APK ni sustituye un análisis antivirus. La compatibilidad real la decide la tabla de símbolos del motor al arrancar.";
    }

    private void PlayerSelector_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (!_ready || PlayerSelector.SelectedItem is not PlayerProfile profile)
            return;

        _state.ActiveProfileId = profile.Id;
        ProfilesList.SelectedItem = profile;
        RefreshBuildSelectionForProfile();
        RefreshEngineRuntimes();
        LoadSettingsIntoControls();
        RefreshMods();
        RefreshResourceOverlayControls();
        SaveState();
        SetStatus("Perfil activo: " + profile.Name + ". Su versión preferida y sus partidas son independientes.");
    }

    private void BuildList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        var build = BuildList.SelectedItem as GameBuild;
        UpdateBuildDetails(build);
        RefreshWorldKeys();
        if (_ready && build != null && ActiveProfile is PlayerProfile profile)
        {
            profile.PreferredBuildId = build.Id;
            RefreshEngineRuntimes();
            RefreshResourceOverlayControls();
            SaveState();
            SetStatus("Versión asignada al perfil «" + profile.Name + "»: " + build.DisplayName + ". Los archivos se comparten en el almacén global.");
        }
    }

    private void CatalogList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (CatalogList.SelectedItem is not CatalogVersion version)
            return;

        _pendingCatalogVersion = version;
        DownloadCatalogButton.IsEnabled = version.SupportsDirectDownload && _downloadCancellation == null;
        DownloadCatalogButton.Content = version.SupportsDirectDownload
            ? "DESCARGAR E INSTALAR"
            : "DESCARGA DIRECTA NO VERIFICADA";

        CatalogDetails.Text =
            "PvZ 2 " + version.Version + "\n" +
            (version.VersionCode == 0 ? "VersionCode: no verificado\n" : "VersionCode: " + version.VersionCode + "\n") +
            "Package esperado: " + version.PackageName + "\n" +
            "Fecha de publicación: " + version.ReleaseDate + "\n" +
            "Paquete publicado: " + version.PackageSize + "\n" +
            (string.IsNullOrWhiteSpace(version.WorldKeysStage) ? "" : "World Keys: " + version.WorldKeysStage + "\n") +
            "Compatibilidad con este motor: " + version.Compatibility + "\n\n" +
            version.CompatibilityDetails + "\n\n" +
            (!string.IsNullOrWhiteSpace(version.ExpectedPackageSha256)
                ? "SHA-256 publicado del paquete completo: " + version.ExpectedPackageSha256 + "\n"
                : version.PinsContent
                    ? "SHA-256 fijado del contenido (copia probada): libPVZ2.so " + version.ExpectedSoSha256 +
                      " · OBB " + version.ExpectedObbSha256 + "\n"
                    : "SHA-256 publicado: no disponible.\n") +
            (version.SupportsDirectDownload
                ? "Descarga directa HTTPS: disponible. Se verifica tamaño y SHA-256 antes de importar.\n"
                : "Descarga directa: todavía no verificada para esta versión; por eso el botón automático está desactivado.\n") +
            "Fuente: " + new Uri(version.SourceUrl).Host + "\n" +
            "La presencia en el catálogo no garantiza compatibilidad ni arranque.";
    }

    private void ProfilesList_SelectionChanged(object sender, SelectionChangedEventArgs e)
    {
        if (ProfilesList.SelectedItem is PlayerProfile profile)
            SetStatus("Perfil seleccionado: " + profile.Name);
    }

    private void CreateProfile_Click(object sender, RoutedEventArgs e)
    {
        string? name = AskText("Nuevo perfil", "Nombre del jugador:");
        if (string.IsNullOrWhiteSpace(name))
            return;

        name = name.Trim();
        if (name.Length > 48)
        {
            MessageBox.Show("El nombre admite como máximo 48 caracteres.", "PVZ2 PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        var profile = new PlayerProfile { Name = name };
        _state.Profiles.Add(profile);
        _state.ActiveProfileId = profile.Id;
        RefreshProfiles();
        SetStatus("Perfil creado: " + profile.Name);
    }

    private void RenameProfile_Click(object sender, RoutedEventArgs e)
    {
        var profile = ProfilesList.SelectedItem as PlayerProfile ?? ActiveProfile;
        if (profile == null)
            return;

        string? name = AskText("Renombrar perfil", "Nuevo nombre:", profile.Name);
        if (string.IsNullOrWhiteSpace(name))
            return;

        name = name.Trim();
        if (name.Length > 48)
        {
            MessageBox.Show("El nombre admite como máximo 48 caracteres.", "PVZ2 PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        profile.Name = name;
        RefreshProfiles();
        SetStatus("Perfil renombrado: " + profile.Name);
    }

    private void ToggleArchiveProfile_Click(object sender, RoutedEventArgs e)
    {
        var profile = ProfilesList.SelectedItem as PlayerProfile ?? ActiveProfile;
        if (profile == null)
            return;

        if (!profile.Archived && _state.Profiles.Count(p => !p.Archived) <= 1)
        {
            MessageBox.Show("Debe quedar al menos un perfil activo. Puedes crear otro antes de archivar este.",
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        profile.Archived = !profile.Archived;
        if (profile.Archived && _state.ActiveProfileId == profile.Id)
        {
            var replacement = _state.Profiles.First(p => !p.Archived);
            _state.ActiveProfileId = replacement.Id;
        }
        else if (!profile.Archived)
        {
            _state.ActiveProfileId = profile.Id;
        }

        RefreshProfiles();
        SetStatus(profile.Archived
            ? "Perfil archivado; sus datos no se han borrado."
            : "Perfil reactivado: " + profile.Name);
    }

    private async void AddBuild_Click(object sender, RoutedEventArgs e)
    {
        string? version = AskText("Registrar versión local", "Etiqueta para esta versión (no se comprobará automáticamente):");
        if (string.IsNullOrWhiteSpace(version))
            return;

        var soDialog = new OpenFileDialog
        {
            Title = "Selecciona libPVZ2.so de tu copia local",
            Filter = "Biblioteca nativa (*.so)|*.so|Todos los archivos (*.*)|*.*",
            CheckFileExists = true
        };
        if (soDialog.ShowDialog(this) != true)
            return;

        var obbDialog = new OpenFileDialog
        {
            Title = "Selecciona el OBB que crees que corresponde a esa versión",
            Filter = "Archivo OBB (*.obb)|*.obb|Todos los archivos (*.*)|*.*",
            CheckFileExists = true
        };
        if (obbDialog.ShowDialog(this) != true)
            return;

        try
        {
            SetStatus("Analizando ELF, dependencias transitivas y hashes de la biblioteca y del OBB...");
            IsEnabled = false;

            var result = await PackageProbe.InspectAndHashAsync(soDialog.FileName, obbDialog.FileName);
            ElfDependencyReport dependencies = await ElfDependencyInspector.ResolveClosureAsync(soDialog.FileName);
            var build = new GameBuild
            {
                DisplayName = version.Trim(),
                SoPath = Path.GetFullPath(soDialog.FileName),
                ObbPath = Path.GetFullPath(obbDialog.FileName),
                Architecture = result.Probe.Architecture,
                SoSha256 = result.SoHash,
                ObbSha256 = result.ObbHash,
                NativeLibraries = dependencies.PackagedLibraries.ToList(),
                SoLength = result.SoInfo.Length,
                ObbLength = result.ObbInfo.Length,
                SoLastWriteUtcTicks = result.SoInfo.LastWriteTimeUtc.Ticks,
                ObbLastWriteUtcTicks = result.ObbInfo.LastWriteTimeUtc.Ticks
            };

            _state.Builds.Add(build);
            RegisterJugarForNewBuild();
            SaveState();
            RefreshBuilds();
            BuildList.SelectedItem = build;

            SetStatus("Archivos y " + dependencies.PackagedLibraries.Count + " dependencias ELF verificadas por hash. APK y firma siguen sin verificar.");
            MessageBox.Show(
                "La entrada local se ha registrado.\n\nArquitectura: " + build.Architecture +
                "\nDependencias ELF empaquetadas: " + dependencies.PackagedLibraries.Count +
                "\nSHA-256 calculados para biblioteca, dependencias y OBB.\n\nEsto NO confirma que el OBB pertenezca a la biblioteca ni que el juego sea compatible o jugable.",
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (Exception ex)
        {
            MessageBox.Show("No se pudo registrar esta versión:\n" + ex.Message,
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
            SetStatus("Error al analizar archivos: " + ex.Message);
        }
        finally
        {
            IsEnabled = true;
        }
    }

    private async void RunSelected_Click(object sender, RoutedEventArgs e)
    {
        if (BuildList.SelectedItem is not GameBuild build)
        {
            MessageBox.Show("Primero registra y selecciona una versión local.", "PVZ2 PC Native",
                MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        var profile = ActiveProfile;
        if (profile == null)
        {
            MessageBox.Show("No hay un perfil activo.", "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        EngineRuntime? runtime = SelectedRuntime;
        if (runtime == null)
        {
            MessageBox.Show("Este perfil no tiene seleccionado un motor registrado compatible con la versión elegida.",
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (!runtime.SupportedBuildIds.Contains(build.Id, StringComparer.Ordinal))
        {
            MessageBox.Show("El motor «" + runtime.DisplayName + "» no declara compatibilidad con «" + build.DisplayName + "».",
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        if (runtime.Status.Equals("Development", StringComparison.OrdinalIgnoreCase) &&
            !string.Equals(runtime.IsolatedProfileId, profile.Id, StringComparison.Ordinal))
        {
            MessageBox.Show("Este motor de desarrollo solo puede iniciarse desde su perfil de prueba aislado. Cambia al perfil «" +
                            (_state.Profiles.FirstOrDefault(x => x.Id == runtime.IsolatedProfileId)?.Name ?? "no disponible") +
                            ". No se ha copiado ninguna partida existente.",
                "Perfil de desarrollo", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        if (runtime.Status.Equals("Incomplete", StringComparison.OrdinalIgnoreCase) ||
            runtime.Status.Equals("No compatible", StringComparison.OrdinalIgnoreCase))
        {
            MessageBox.Show("El motor seleccionado está marcado como «" + runtime.Status + "» y no puede iniciarse desde JUGAR.",
                "Motor no habilitado", MessageBoxButton.OK, MessageBoxImage.Warning);
            return;
        }

        List<RunningGames.Running> running = RunningGames.Current();
        string saveKey = profile.Id + "|" + build.Id;
        if (RunningGames.UsingSave(_store.SessionsDirectory, profile.Id, build.Id, running) != null ||
            (_openSaves.TryGetValue(saveKey, out int openId) && running.Any(r => r.ProcessId == openId)))
        {
            MessageBox.Show("Esta partida ya está abierta: " + build.DisplayName + " con el perfil «" + profile.Name + "».\n\n" +
                "Dos ventanas con la misma partida la estropearían. Para jugar en otra ventana a la vez, elige otra versión del juego u otro perfil.",
                "Esta partida ya está abierta", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        string sessionDirectory = "";
        string sessionId = "";
        string configPath = "";
        string runtimeLogPath = "";
        string sessionRecordPath = "";
        DateTime launchAttemptUtc = DateTime.UtcNow;
        string runtimePath = runtime.ExecutablePath;
        string? failureReason = null;
        StreamWriter? logWriter = null;
        var logLock = new object();
        var runtimeDiagnostics = new RuntimeDiagnostics();
        Process? gameProcess = null;
        IsEnabled = false;
        try
        {
            sessionDirectory = _store.CreateSessionDirectory(profile, build, out sessionId);
            configPath = Path.Combine(sessionDirectory, "config.ini");
            runtimeLogPath = Path.Combine(sessionDirectory, "runtime.log");
            sessionRecordPath = Path.Combine(sessionDirectory, "session.json");
            runtimePath = Path.GetFullPath(runtime.ExecutablePath);
            Directory.CreateDirectory(sessionDirectory);
            File.WriteAllText(runtimeLogPath,
                "[launcher] launchAttemptUtc=" + launchAttemptUtc.ToString("O") + "\n" +
                "[launcher] sessionId=" + sessionId + "\n" +
                "[launcher] runtime=" + runtimePath + "\n" +
                "[launcher] profile=" + profile.Name + " (" + profile.Id + ")\n" +
                "[launcher] gameBuild=" + build.DisplayName + " (" + build.Id + ")\n",
                new UTF8Encoding(false));
            WriteSessionRecord(sessionRecordPath, new
            {
                schemaVersion = 1,
                sessionId,
                status = "validating",
                launchAttemptUtc,
                profileId = profile.Id,
                profile = profile.Name,
                gameBuildId = build.Id,
                gameBuild = build.DisplayName,
                runtimeId = runtime.Id,
                runtime = runtime.DisplayName,
                executable = runtimePath,
                expectedExecutableSha256 = runtime.ExecutableSha256,
                config = configPath,
                log = runtimeLogPath
            });
            SetStatus("Verificando motor, bibliotecas ELF, hashes y datos de juego…");

            if (!File.Exists(runtimePath))
                throw new FileNotFoundException("Motor no encontrado en la ruta registrada.", runtimePath);
            string runtimeHash = await HashFileAsync(runtimePath);
            if (!string.Equals(runtimeHash, runtime.ExecutableSha256, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("El SHA-256 del ejecutable no coincide con el registro del motor. El arranque se ha bloqueado.");

            string runtimeDirectory = Path.GetDirectoryName(runtimePath)!;
            foreach (EngineRuntimeFile required in runtime.RequiredFiles ?? [])
            {
                if (string.IsNullOrWhiteSpace(required.Name) ||
                    !string.Equals(required.Name, Path.GetFileName(required.Name), StringComparison.Ordinal))
                    throw new InvalidDataException("El registro contiene una ruta no válida para una dependencia del motor.");
                string path = Path.Combine(runtimeDirectory, required.Name);
                if (!File.Exists(path))
                    throw new FileNotFoundException("Falta un archivo requerido por el motor: " + required.Name, path);
                var info = new FileInfo(path);
                if (required.Length > 0 && info.Length != required.Length)
                    throw new InvalidDataException("El tamaño del archivo requerido no coincide: " + required.Name);
                string hash = await HashFileAsync(path);
                if (!string.Equals(hash, required.Sha256, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("El SHA-256 del archivo requerido no coincide: " + required.Name);
            }

            if (runtime.Id == "m0846g-2b05ed43" &&
                !(runtime.RequiredFiles ?? []).Select(x => x.Name).ToHashSet(StringComparer.Ordinal)
                    .SetEquals(["z.dll", "VERSION.txt"]))
                throw new InvalidDataException("El registro de M0.8.46g está incompleto: faltan los hashes de z.dll o VERSION.txt.");

            if (runtime.Id == "m0846g-2b05ed43" &&
                (!string.Equals(build.Architecture, "ARM32", StringComparison.Ordinal) ||
                 !string.Equals(build.PackageName, "com.ea.game.pvz2_row", StringComparison.Ordinal) ||
                 build.VersionCode != 1064))
                throw new InvalidDataException("M0.8.46g requiere la versión 13.5.2 ROW, ARM32, VersionCode 1064.");

            GameBuildValidation validation = await PackageProbe.ValidateBuildAsync(build);
            build.SoLength = validation.SoInfo.Length;
            build.ObbLength = validation.ObbInfo.Length;
            build.SoLastWriteUtcTicks = validation.SoInfo.LastWriteTimeUtc.Ticks;
            build.ObbLastWriteUtcTicks = validation.ObbInfo.LastWriteTimeUtc.Ticks;

            string expectedElfList = string.Join(", ", validation.Dependencies.PackagedLibraries.Select(x => x.Name));
            File.AppendAllText(runtimeLogPath,
                "[launcher] engineSha256=" + runtimeHash + "\n" +
                "[launcher] gameSoSha256=" + validation.SoHash + "\n" +
                "[launcher] obbSha256=" + validation.ObbHash + "\n" +
                "[launcher] packagedElfDependencies=" + expectedElfList + "\n" +
                "[launcher] systemElfDependencies=" + string.Join(", ", validation.Dependencies.SystemLibraries) + "\n",
                new UTF8Encoding(false));

            string preferences = _store.GetProfilePreferencesDirectory(profile, build);
            string gameData = _store.GetProfileGameDataDirectory(profile, build);
            string sandboxData = Path.Combine(sessionDirectory, "SandboxToolkit");
            string? resourceOverlayPath = null;
            ResourceOverlayValidation? overlayValidation = null;
            profile.ResourceOverlayIdsByBuild ??= [];
            profile.EnabledResourceOverlayBuildIds ??= [];
            if (!profile.PlayOriginal && profile.EnabledResourceOverlayBuildIds.Contains(build.Id))
            {
                if (!runtime.SupportsResourceOverlay)
                    throw new InvalidDataException("El motor seleccionado no declara soporte para resource_overlay; no se enviará una clave que ese runtime podría ignorar.");
                if (!profile.ResourceOverlayIdsByBuild.TryGetValue(build.Id, out string? overlayId) ||
                    string.IsNullOrWhiteSpace(overlayId))
                    throw new InvalidDataException("El overlay está marcado como activo, pero el perfil no tiene un ID registrado para esta versión.");
                resourceOverlayPath = _store.GetProfileModOverlayDirectory(profile, build, overlayId);
                overlayValidation = await ResourceOverlayPackage.ValidateAsync(resourceOverlayPath, build);
                if (!string.Equals(overlayValidation.OverlayId, overlayId, StringComparison.Ordinal))
                    throw new InvalidDataException("El manifiesto del overlay no corresponde al ID guardado en el perfil.");
                File.AppendAllText(runtimeLogPath,
                    "[launcher] resourceOverlay=" + resourceOverlayPath + "\n" +
                    "[launcher] resourceOverlayId=" + overlayValidation.OverlayId + "\n" +
                    "[launcher] resourceOverlayManifestSha256=" + overlayValidation.ManifestSha256 + "\n" +
                    "[launcher] resourceOverlayFiles=" + overlayValidation.FileCount + "\n" +
                    "[launcher] resourceOverlayBytes=" + overlayValidation.TotalBytes + "\n",
                    new UTF8Encoding(false));
            }
            Directory.CreateDirectory(preferences);
            Directory.CreateDirectory(gameData);
            profile.EnabledModIds ??= [];
            bool modMenuEnabled = profile.UsesModMenu;
            if (modMenuEnabled)
                Directory.CreateDirectory(sandboxData);

            string? mummyMemoryPath = null;
            if (profile.UsesMummyMemory && MummyMemoryMod.SupportsBuild(build))
            {
                if (!MummyMemoryMod.SupportsEngine(runtime.Version))
                    throw new InvalidDataException("Mummy Memory necesita el motor M0.8.69 o posterior; con uno anterior el juego se queda bloqueado al entrar en el Día 7. Actualiza el motor o apaga Mummy Memory en Ajustes, «Extras de PC Native».");
                SetStatus("Preparando los niveles de Mummy Memory…");
                mummyMemoryPath = Path.Combine(sessionDirectory, MummyMemoryMod.FolderName);
                await Task.Run(() => MummyMemoryMod.Build(build.ObbPath, mummyMemoryPath));
            }

            string gamePackage = build.ObbPath;
            if (profile.UsesLastWorld && LastWorldMod.SupportsBuild(build))
            {
                if (_worldCancellation != null)
                    throw new InvalidDataException("«Los orígenes» se está creando. Espera a que termine o cancélalo.");
                if (!LastWorldMod.SupportsEngine(runtime.Version))
                    throw new InvalidDataException("«Los orígenes» necesita el motor M0.9.0 o posterior. Actualiza el motor o apaga el mundo en Ajustes, «Extras de PC Native».");
                if (ReadyWorld(build) == null)
                    throw new InvalidDataException("«Los orígenes» está activado, pero no está creado en este ordenador. Créalo o apágalo en Ajustes, «Extras de PC Native».");
                string world = LastWorldMod.FolderFor(_store.RootDirectory, build);
                if (running.Count == 0)
                    await Task.Run(() => LastWorldMod.SetMummyMemory(world, build.ObbPath, profile.UsesMummyMemory));
                else
                    File.AppendAllText(runtimeLogPath, "[launcher] lastWorld: another game is open, Mummy Memory levels left as they were\n");
                gamePackage = Path.Combine(world, LastWorldMod.PackageFile);
                mummyMemoryPath = Path.Combine(world, LastWorldMod.DataFolder);
                File.AppendAllText(runtimeLogPath, "[launcher] lastWorld=" + world + "\n");
            }

            bool infinite = profile.UsesInfiniteWorld && InfiniteWorldMod.SupportsBuild(build);
            if (infinite)
            {
                if (_infiniteCancellation != null)
                    throw new InvalidDataException("«El mundo infinito» se está preparando. Espera a que termine.");
                if (!InfiniteWorldMod.SupportsEngine(runtime.Version))
                    throw new InvalidDataException("«El mundo infinito» necesita el motor M0.9.0 o posterior. Actualiza el motor o apágalo en Ajustes, «Extras de PC Native».");
                if (gamePackage != build.ObbPath)
                {
                    if (!InfiniteWorldMod.IsIn(mummyMemoryPath!))
                        throw new InvalidDataException("«Los orígenes» se creó con una versión anterior y no trae «El mundo infinito». Pulsa VOLVER A CREARLO en Ajustes, «Extras de PC Native», o apaga uno de los dos.");
                }
                else
                {
                    SetStatus("Preparando el mundo infinito…");
                    await PrepareInfiniteWorldAsync(build, CancellationToken.None);
                    string own = InfiniteWorldMod.FolderFor(_store.RootDirectory, build);
                    if (running.Count == 0)
                        await Task.Run(() => LastWorldMod.SetMummyMemory(own, build.ObbPath, profile.UsesMummyMemory));
                    else
                        File.AppendAllText(runtimeLogPath, "[launcher] infiniteWorld: another game is open, Mummy Memory levels left as they were\n");
                    mummyMemoryPath = Path.Combine(own, LastWorldMod.DataFolder);
                }
                File.AppendAllText(runtimeLogPath, "[launcher] infiniteWorld=" + mummyMemoryPath + "\n");
            }

            string so = PackageProbe.SafeConfigValue(build.SoPath, "so");
            string obb = PackageProbe.SafeConfigValue(gamePackage, "obb");
            string save = PackageProbe.SafeConfigValue(preferences, "save");
            string userdata = PackageProbe.SafeConfigValue(gameData, "userdata");
            string sandboxDataConfig = PackageProbe.SafeConfigValue(sandboxData, "sandbox_data");

            /* M0.8.46: from the Ajustes page (validated against fixed lists). */
            GameSettings settings = _state.Settings ?? new GameSettings();
            settings.Normalize();

            var config = new StringBuilder();
            config.AppendLine("; Generated by PVZ2 PC Native Launcher. Do not share with game assets.");
            config.AppendLine("[paths]");
            config.AppendLine("so = " + so);
            config.AppendLine("obb = " + obb);
            config.AppendLine("save = " + save);
            config.AppendLine("userdata = " + userdata);
            config.AppendLine("sandbox_data = " + sandboxDataConfig);
            if (!settings.OwnCursor)
                config.AppendLine("cursor = system");
            /* Shared with the tests: exact [video], [game], [mods], [log] and
             * [cpu] keys the engine reads. */
            settings.AppendEngineSettings(config, modMenuEnabled, profile.UsesWorldKeys,
                resourceOverlayPath != null ? PackageProbe.SafeConfigValue(resourceOverlayPath, "resource_overlay") : null,
                mummyMemoryPath != null ? PackageProbe.SafeConfigValue(mummyMemoryPath, "hotpackage_overlay") : null, infinite);

            if (configPath.Length >= 1000)
                throw new PathTooLongException("La ruta del archivo de configuración supera el límite seguro.");

            using (var configStream = new FileStream(configPath, FileMode.CreateNew, FileAccess.Write, FileShare.Read))
            using (var configWriter = new StreamWriter(configStream, new UTF8Encoding(false)))
                configWriter.Write(config.ToString());

            var start = new ProcessStartInfo
            {
                FileName = runtimePath,
                WorkingDirectory = runtimeDirectory,
                UseShellExecute = false,
                CreateNoWindow = true,
                RedirectStandardOutput = true,
                RedirectStandardError = true
            };
            start.ArgumentList.Add("--config");
            start.ArgumentList.Add(configPath);
            start.Environment.Remove("PVZ2_IGNORE_HOST_INPUT");
            start.Environment.Remove("PVZ2_TEST_DRAG");
            start.Environment["PVZ2_HOST_FILE_DRIVER"] = "0";

            File.AppendAllText(runtimeLogPath,
                "[launcher] config=" + configPath + "\n" +
                "[launcher] arguments=--config \"" + configPath + "\"\n" +
                "[launcher] playOriginal=" + profile.PlayOriginal + "\n" +
                "[launcher] modMenu=" + (modMenuEnabled ? "enabled (mod-menu)" : "disabled") + "\n" +
                "[launcher] enabledMods=" + (profile.EnabledModIds.Count == 0 ? "(none)" : string.Join(", ", profile.EnabledModIds.OrderBy(x => x, StringComparer.Ordinal))) + "\n" +
                "[launcher] resourceOverlay=" + (overlayValidation?.OverlayId ?? "disabled") + "\n" +
                "[launcher] mummyMemory=" + (mummyMemoryPath ?? "disabled") + "\n" +
                "[launcher] sandboxOutput=" + sandboxData + "\n" +
                "[launcher] automaticInput=disabled; PVZ2_IGNORE_HOST_INPUT and PVZ2_TEST_DRAG removed\n",
                new UTF8Encoding(false));
            WriteSessionRecord(sessionRecordPath, new
            {
                schemaVersion = 1,
                sessionId,
                status = "ready_to_start",
                launchAttemptUtc,
                profileId = profile.Id,
                profile = profile.Name,
                profilePreferences = preferences,
                profileUserdata = gameData,
                gameBuildId = build.Id,
                gameBuild = build.DisplayName,
                gameSo = build.SoPath,
                obb = build.ObbPath,
                runtimeId = runtime.Id,
                runtime = runtime.DisplayName,
                executable = runtimePath,
                executableSha256 = runtimeHash,
                config = configPath,
                log = runtimeLogPath,
                resourceOverlayId = overlayValidation?.OverlayId,
                resourceOverlayDirectory = resourceOverlayPath,
                resourceOverlayManifestSha256 = overlayValidation?.ManifestSha256,
                arguments = new[] { "--config", configPath },
                automaticInput = false
            });

            SaveState();
            StreamWriter outputWriter = new StreamWriter(
                new FileStream(runtimeLogPath, FileMode.Append, FileAccess.Write, FileShare.ReadWrite),
                new UTF8Encoding(false)) { AutoFlush = true };
            logWriter = outputWriter;
            outputWriter.WriteLine("[launcher] startingUtc=" + DateTime.UtcNow.ToString("O"));

            Process startedProcess = Process.Start(start)
                ?? throw new InvalidOperationException("Windows no devolvió un proceso al intentar iniciar el motor.");
            gameProcess = startedProcess;

            startedProcess.OutputDataReceived += (_, args) =>
            {
                if (args.Data == null) return;
                lock (logLock)
                {
                    outputWriter.WriteLine(args.Data);
                    runtimeDiagnostics.Record(args.Data);
                }
            };
            startedProcess.ErrorDataReceived += (_, args) =>
            {
                if (args.Data == null) return;
                lock (logLock)
                {
                    outputWriter.WriteLine("[stderr] " + args.Data);
                    runtimeDiagnostics.Record(args.Data);
                }
            };
            startedProcess.EnableRaisingEvents = true;
            startedProcess.BeginOutputReadLine();
            startedProcess.BeginErrorReadLine();

            try
            {
                ForwardProjectLog(
                    "WRITE",
                    "Native Runtime",
                    "SESSION_START",
                    "INFO",
                    $"PID {startedProcess.Id}; profile={profile.Name}; build={build.DisplayName}; runtime={runtimePath}; config={configPath}");
            }
            catch (Exception logError)
            {
                outputWriter.WriteLine("[launcher] project log forwarding failed: " + logError.Message);
            }

            int processId = startedProcess.Id;
            _openSaves[saveKey] = processId;
            try
            {
                WriteSessionRecord(sessionRecordPath, new
                {
                    schemaVersion = 1,
                    sessionId,
                    status = "running",
                    launchAttemptUtc,
                    startedUtc = DateTime.UtcNow,
                    processId,
                    profileId = profile.Id,
                    profile = profile.Name,
                    profilePreferences = preferences,
                    profileUserdata = gameData,
                    gameBuildId = build.Id,
                    gameBuild = build.DisplayName,
                    gameSo = build.SoPath,
                    obb = build.ObbPath,
                    runtimeId = runtime.Id,
                    runtime = runtime.DisplayName,
                    executable = runtimePath,
                    executableSha256 = runtimeHash,
                    config = configPath,
                    log = runtimeLogPath,
                    resourceOverlayId = overlayValidation?.OverlayId,
                    resourceOverlayDirectory = resourceOverlayPath,
                    resourceOverlayManifestSha256 = overlayValidation?.ManifestSha256,
                    arguments = new[] { "--config", configPath },
                    automaticInput = false
                });
            }
            catch (Exception recordError)
            {
                outputWriter.WriteLine("[launcher] session metadata update failed: " + recordError.Message);
            }

            /* M0.8.56: copy every save the game rewrites, and keep this session's log.log. */
            var playRecorder = new PlaySessionRecorder(gameData, sessionDirectory);
            try
            {
                playRecorder.Start();
            }
            catch (Exception recorderError)
            {
                outputWriter.WriteLine("[launcher] save recorder not started: " + recorderError.Message);
            }
            string recorderRuntimeDirectory = Path.GetDirectoryName(runtimePath)!;
            string recorderSessionDirectory = sessionDirectory;
            DateTime recorderStartUtc = startedProcess.StartTime.ToUniversalTime();

            _ = Task.Run(() =>
            {
                try
                {
                    startedProcess.WaitForExit();
                    startedProcess.WaitForExit();
                    playRecorder.Dispose();
                    string? archivedLog = PlaySessionRecorder.ArchiveEventLog(
                        recorderRuntimeDirectory, recorderSessionDirectory, recorderStartUtc, startedProcess.ExitTime.ToUniversalTime());
                    string? gameDiary = archivedLog != null
                        ? PlaySessionRecorder.WriteGameDiary(recorderSessionDirectory)
                        : null;
                    lock (logLock)
                    {
                        outputWriter.WriteLine("[launcher] event log archived: " + (archivedLog ?? "(none)"));
                        outputWriter.WriteLine("[launcher] game diary: " + (gameDiary ?? "(none)"));
                    }
                    int exitCode = startedProcess.ExitCode;
                    DateTime endedUtc = DateTime.UtcNow;
                    double? lastProblemAgeSeconds = runtimeDiagnostics.AgeSeconds(runtimeDiagnostics.LastDiagnosticUtc, endedUtc);
                    double? lastNonFatalAgeSeconds = runtimeDiagnostics.AgeSeconds(runtimeDiagnostics.LastNonFatalDiagnosticUtc, endedUtc);
                    double? fatalExceptionAgeSeconds = runtimeDiagnostics.AgeSeconds(runtimeDiagnostics.FatalExceptionUtc, endedUtc);
                    string exitReason = exitCode == 0
                        ? "El motor terminó normalmente con código 0."
                        : runtimeDiagnostics.FatalException != null
                            ? "El motor terminó inesperadamente con código " + exitCode +
                              "; excepción fatal: " + runtimeDiagnostics.FatalException
                            : "El motor terminó inesperadamente con código " + exitCode +
                              (string.IsNullOrWhiteSpace(runtimeDiagnostics.LastDiagnostic) ? "." : "; último diagnóstico no confirmado como fatal: " + runtimeDiagnostics.LastDiagnostic);
                    lock (logLock)
                    {
                        outputWriter.WriteLine("Native process exited with code " + exitCode + ".");
                        outputWriter.WriteLine("[launcher] exitReason=" + exitReason);
                        outputWriter.Dispose();
                    }

                    try
                    {
                        WriteSessionRecord(sessionRecordPath, new
                        {
                            schemaVersion = 1,
                            sessionId,
                            status = exitCode == 0 ? "exited" : "exited_unexpectedly",
                            launchAttemptUtc,
                            startedUtc = startedProcess.StartTime.ToUniversalTime(),
                            endedUtc = DateTime.UtcNow,
                            processId,
                            exitCode,
                            exitReason,
                            lastDiagnostic = runtimeDiagnostics.LastDiagnostic,
                            lastDiagnosticUtc = runtimeDiagnostics.LastDiagnosticUtc,
                            lastDiagnosticAgeSeconds = lastProblemAgeSeconds,
                            lastNonFatalDiagnostic = runtimeDiagnostics.LastNonFatalDiagnostic,
                            lastNonFatalDiagnosticUtc = runtimeDiagnostics.LastNonFatalDiagnosticUtc,
                            lastNonFatalDiagnosticAgeSeconds = lastNonFatalAgeSeconds,
                            fatalException = runtimeDiagnostics.FatalException,
                            fatalExceptionUtc = runtimeDiagnostics.FatalExceptionUtc,
                            fatalExceptionAgeSeconds,
                            fatalExceptionCode = runtimeDiagnostics.FatalExceptionCode,
                            fatalExceptionAddress = runtimeDiagnostics.FatalExceptionAddress,
                            fatalExceptionThread = runtimeDiagnostics.FatalExceptionThread,
                            profileId = profile.Id,
                            profile = profile.Name,
                            gameBuildId = build.Id,
                            gameBuild = build.DisplayName,
                            runtimeId = runtime.Id,
                            runtime = runtime.DisplayName,
                            executable = runtimePath,
                            executableSha256 = runtimeHash,
                            config = configPath,
                            log = runtimeLogPath,
                            resourceOverlayId = overlayValidation?.OverlayId,
                            resourceOverlayDirectory = resourceOverlayPath,
                            resourceOverlayManifestSha256 = overlayValidation?.ManifestSha256
                        });
                    }
                    catch { }

                    try
                    {
                        ForwardProjectLog(
                            "IMPORT",
                            "Runtime Session " + profile.Name + " / " + build.DisplayName,
                            "SESSION_OUTPUT",
                            "INFO",
                            runtimeLogPath);
                        ForwardProjectLog(
                            "WRITE",
                            "Native Runtime",
                            "SESSION_END",
                            exitCode == 0 ? "INFO" : "ERROR",
                            $"PID {processId}; profile={profile.Name}; build={build.DisplayName}; exitCode={exitCode}; reason={exitReason}; log={runtimeLogPath}");
                    }
                    catch (Exception forwardError)
                    {
                        Dispatcher.BeginInvoke(new Action(() =>
                            SetStatus("El motor terminó; no se pudo reenviar el registro: " + forwardError.Message)));
                    }

                    Dispatcher.BeginInvoke(new Action(() =>
                        SetStatus(exitReason + " Registro de sesión: " + runtimeLogPath)));
                }
                catch (Exception logError)
                {
                    try
                    {
                        lock (logLock) outputWriter.Dispose();
                    }
                    catch { }
                    Dispatcher.BeginInvoke(new Action(() =>
                        SetStatus("El motor terminó; no se pudo cerrar el log: " + logError.Message)));
                }
                finally
                {
                    startedProcess.Dispose();
                }
            });

            SetStatus("Motor " + runtime.DisplayName + " iniciado (PID " + processId +
                      ") con perfil «" + profile.Name + "» y juego «" + build.DisplayName + "». Registro: " + runtimeLogPath);
        }
        catch (Exception ex)
        {
            failureReason = ex.Message;
            try
            {
                if (logWriter != null)
                {
                    lock (logLock)
                    {
                        logWriter.WriteLine("[launcher] launchFailedUtc=" + DateTime.UtcNow.ToString("O"));
                        logWriter.WriteLine("[launcher] error=" + ex);
                        logWriter.Dispose();
                    }
                }
                else if (File.Exists(runtimeLogPath))
                {
                    File.AppendAllText(runtimeLogPath, "[launcher] error=" + ex + Environment.NewLine, new UTF8Encoding(false));
                }
                WriteSessionRecord(sessionRecordPath, new
                {
                    schemaVersion = 1,
                    sessionId,
                    status = "launch_failed",
                    launchAttemptUtc,
                    failureUtc = DateTime.UtcNow,
                    failureReason,
                    profileId = profile.Id,
                    profile = profile.Name,
                    gameBuildId = build.Id,
                    gameBuild = build.DisplayName,
                    runtimeId = runtime.Id,
                    runtime = runtime.DisplayName,
                    executable = runtimePath,
                    config = configPath,
                    log = runtimeLogPath
                });
            }
            catch { }
            MessageBox.Show("No se pudo preparar o iniciar la sesión:\n" + ex.Message,
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
            SetStatus("Arranque bloqueado: " + ex.Message + " · registro: " + runtimeLogPath);
        }
        finally
        {
            if (gameProcess == null)
            {
                try { logWriter?.Dispose(); } catch { }
            }
            IsEnabled = true;
        }
    }

    private async void RegisterDevelopmentRuntime_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Selecciona el ejecutable incluido en el paquete de desarrollo",
            Filter = "Motor PvZ2 PC Native (pvz2native.exe)|pvz2native.exe|Ejecutables (*.exe)|*.exe",
            CheckFileExists = true,
            Multiselect = false
        };
        if (dialog.ShowDialog(this) != true)
            return;

        try
        {
            SetStatus("Verificando runtime-manifest.json, dependencias y hashes del motor…");
            IsEnabled = false;
            DevelopmentRuntimeImportResult result = await Task.Run(() =>
                DevelopmentRuntimePackage.Import(dialog.FileName, _store, _state));

            SaveState();
            RefreshProfiles();
            RefreshEngineRuntimes();
            RefreshResourceOverlayControls();

            string capabilityMessage = result.Runtime.SupportsResourceOverlay
                ? " El paquete declara resource-overlay-v1; falta validarlo en una partida real."
                : " No se declaró soporte de overlays.";
            SetStatus((result.AlreadyRegistered ? "El motor ya estaba registrado" : "Motor de desarrollo registrado") +
                      ": " + result.Runtime.DisplayName + " · " + result.Runtime.Version + "." + capabilityMessage +
                      " Se creó un perfil vacío («" +
                      (_state.Profiles.FirstOrDefault(x => x.Id == result.Runtime.IsolatedProfileId)?.Name ?? "perfil de prueba") +
                      "»); cambia a ese perfil para probarlo. No se copiaron partidas existentes.");
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException or JsonException or ArgumentException)
        {
            SetStatus("No se registró el motor de desarrollo: " + ex.Message);
            MessageBox.Show("No se registró el motor. La instalación del juego y las partidas no se modificaron.\n\n" + ex.Message,
                "Runtime de desarrollo no válido", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        finally
        {
            IsEnabled = true;
        }
    }

    private async void RegisterLocalRuntime_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Title = "Selecciona el ejecutable del motor",
            Filter = "Motor PvZ2 PC Native (pvz2native.exe)|pvz2native.exe|Ejecutables (*.exe)|*.exe",
            CheckFileExists = true,
            Multiselect = false
        };
        if (dialog.ShowDialog(this) != true)
            return;

        string name = LocalRuntimeNameBox.Text?.Trim() ?? "";
        try
        {
            SetStatus("Verificando, copiando y registrando el motor…");
            IsEnabled = false;
            LocalEngineImportResult result = await Task.Run(() =>
                LocalEngineRuntime.Import(dialog.FileName, name, _store, _state));

            if (!result.AlreadyRegistered && ActiveProfile is PlayerProfile activeProfile)
                activeProfile.PreferredEngineRuntimeId = result.Runtime.Id;
            SaveState();
            RefreshEngineRuntimes();
            RefreshResourceOverlayControls();
            LocalRuntimeNameBox.Text = "";

            SetStatus((result.AlreadyRegistered ? "Este motor ya estaba registrado: " : "Motor registrado: ") +
                      result.Runtime.DisplayName + " · SHA-256 " + result.Runtime.ExecutableSha256 +
                      ". Estado Experimental; la compatibilidad con el juego no está probada.");
            if (!result.AlreadyRegistered)
                MessageBox.Show(
                    "Motor registrado y copiado al almacén del Launcher:\n\n" + result.Runtime.DisplayName +
                    "\nSHA-256: " + result.Runtime.ExecutableSha256 +
                    "\nDependencias copiadas: " + result.Runtime.RequiredFiles.Count +
                    "\n\nEl estado es Experimental. El Launcher no confirma que este motor sea compatible con el juego: pruébalo desde un perfil desechable.",
                    "Motor registrado", MessageBoxButton.OK, MessageBoxImage.Information);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException or ArgumentException)
        {
            SetStatus("No se registró el motor: " + ex.Message);
            MessageBox.Show("No se registró el motor. La instalación del juego y las partidas no se modificaron.\n\n" + ex.Message,
                "Motor no válido", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        finally
        {
            IsEnabled = true;
        }
    }

    private static async Task<string> HashFileAsync(string path)
    {
        await using var stream = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read,
            1024 * 1024, FileOptions.Asynchronous | FileOptions.SequentialScan);
        return Convert.ToHexString(await SHA256.HashDataAsync(stream));
    }

    private static void WriteSessionRecord(string path, object record)
    {
        byte[] bytes = JsonSerializer.SerializeToUtf8Bytes(record, new JsonSerializerOptions { WriteIndented = true });
        string temporary = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            using (var stream = new FileStream(temporary, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                stream.Write(bytes);
                stream.Flush(flushToDisk: true);
            }
            File.Move(temporary, path, overwrite: true);
        }
        finally
        {
            try { if (File.Exists(temporary)) File.Delete(temporary); } catch { }
        }
    }

    private void OpenCatalogSource_Click(object sender, RoutedEventArgs e)
    {
        if (CatalogList.SelectedItem is not CatalogVersion version)
            return;

        try
        {
            _pendingCatalogVersion = version;
            _pendingDownloadStartedUtc = DateTime.UtcNow;
            StartDownloadWatcher();

            Process.Start(new ProcessStartInfo
            {
                FileName = version.SourceUrl,
                UseShellExecute = true
            });

            CatalogNotice.Text =
                "Página abierta para PvZ 2 " + version.Version +
                ". Descarga el BUNDLE + OBB o XAPK completo. Cuando el archivo termine en Descargas, intentaré importarlo automáticamente. " +
                "Si tu navegador usa otra carpeta, pulsa «Importar archivo descargado».";
            SetStatus("Fuente abierta para " + version.Version + ". Esperando el paquete en Descargas.");
        }
        catch (Exception ex)
        {
            StopDownloadWatcher();
            MessageBox.Show("No se pudo abrir la página de descarga:\n" + ex.Message,
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
        }
    }

    private async void DownloadSelectedVersion_Click(object sender, RoutedEventArgs e)
    {
        if (CatalogList.SelectedItem is not CatalogVersion version)
            return;
        if (!version.SupportsDirectDownload)
        {
            MessageBox.Show("Esta versión todavía no tiene una URL directa y un SHA-256 verificados. No voy a descargar un archivo sin poder comprobarlo.",
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        if (_downloadCancellation != null)
            return;

        var cancellation = new CancellationTokenSource();
        _downloadCancellation = cancellation;
        DownloadCatalogButton.IsEnabled = false;
        CancelDownloadButton.IsEnabled = true;
        DownloadProgressBar.Value = 0;
        DownloadProgressText.Text = "Conectando directamente con el servidor HTTPS…";
        CatalogNotice.Text = "Descarga directa en curso. No se está abriendo ningún navegador.";

        var progress = new Progress<DownloadProgress>(state =>
        {
            double? percentage = state.Percentage;
            if (percentage.HasValue)
            {
                DownloadProgressBar.Value = percentage.Value;
                DownloadProgressText.Text =
                    $"{percentage.Value:N1}% · {state.BytesReceived / 1024d / 1024d:N1} / {state.TotalBytes!.Value / 1024d / 1024d:N1} MiB";
            }
            else
            {
                DownloadProgressText.Text = $"{state.BytesReceived / 1024d / 1024d:N1} MiB descargados…";
            }
        });

        string? downloadedPath = null;
        try
        {
            SetStatus("Descargando PvZ 2 " + version.Version + " directamente desde " + new Uri(version.DirectDownloadUrl).Host + "…");
            downloadedPath = await DirectPackageDownloader.DownloadVerifiedAsync(
                version, Path.Combine(_store.RootDirectory, "Downloads"), progress, cancellation.Token);

            DownloadProgressBar.Value = 100;
            DownloadProgressText.Text = version.PinsContent && string.IsNullOrWhiteSpace(version.ExpectedPackageSha256)
                ? "Descarga completa · tamaño correcto · comprobando SHA-256 de libPVZ2.so y OBB…"
                : "Descarga completa · SHA-256 correcto · Preparando instalación…";
            CatalogNotice.Text = "El paquete se ha descargado y verificado. Ahora se inspeccionan su manifest, biblioteca y OBB.";
            _pendingCatalogVersion = version;

            bool imported = await ImportPackageFromPathAsync(
                downloadedPath, version, automatic: true, verifyCatalogArchive: true);

            if (imported)
            {
                CatalogNotice.Text =
                    "PvZ 2 " + version.Version + " se ha descargado, verificado e importado. " +
                    "El XAPK original se conserva en «" + downloadedPath + "» para poder revisarlo o importarlo otra vez. " +
                    "Compatibilidad del motor todavía pendiente.";
                SetStatus("Descarga e importación completadas. La versión aún no está marcada como jugable.");
            }
            else
            {
                CatalogNotice.Text =
                    "La descarga se verificó, pero el importador no pudo registrar la versión. El XAPK se conserva en Downloads para inspeccionarlo; revisa el error mostrado.";
                SetStatus("Descarga verificada; importación pendiente de corregir.");
            }
        }
        catch (OperationCanceledException)
        {
            DownloadProgressText.Text = "Descarga cancelada.";
            CatalogNotice.Text = "Se ha cancelado la descarga. El archivo parcial se ha eliminado.";
            SetStatus("Descarga cancelada por el usuario.");
        }
        catch (Exception ex)
        {
            DownloadProgressText.Text = "Descarga o instalación fallida.";
            CatalogNotice.Text = "No se ha aceptado el archivo: " + ex.Message;
            MessageBox.Show("No se ha podido descargar o instalar la versión:\n" + ex.Message,
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
            SetStatus("Descarga/instalación bloqueada: " + ex.Message);
        }
        finally
        {
            _downloadCancellation.Dispose();
            _downloadCancellation = null;
            CancelDownloadButton.IsEnabled = false;
            DownloadCatalogButton.IsEnabled =
                CatalogList.SelectedItem is CatalogVersion selected && selected.SupportsDirectDownload;
        }
    }

    private void CancelDownload_Click(object sender, RoutedEventArgs e)
    {
        _downloadCancellation?.Cancel();
        CancelDownloadButton.IsEnabled = false;
        DownloadProgressText.Text = "Cancelando descarga…";
    }

    private void ImportDownloadedFile_Click(object sender, RoutedEventArgs e)
    {
        _pendingCatalogVersion = CatalogList.SelectedItem as CatalogVersion;
        var dialog = new OpenFileDialog
        {
            Title = "Selecciona el APK, XAPK o APKM descargado",
            Filter = "Paquetes Android (*.xapk;*.apkm;*.apk;*.zip)|*.xapk;*.apkm;*.apk;*.zip|Todos los archivos (*.*)|*.*",
            CheckFileExists = true
        };

        string managedDownloads = Path.Combine(_store.RootDirectory, "Downloads");
        string userDownloads = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Downloads");
        if (Directory.Exists(managedDownloads))
            dialog.InitialDirectory = managedDownloads;
        else if (Directory.Exists(userDownloads))
            dialog.InitialDirectory = userDownloads;

        if (dialog.ShowDialog(this) == true)
        {
            // A catalog entry can validate package/version metadata for a manually selected archive,
            // but its archive hash pins one exact container. APK/XAPK repacks can contain identical
            // game files while having different container hashes, so only direct catalog downloads
            // enforce the pinned archive SHA-256.
            CatalogVersion? expectedMetadata = _pendingCatalogVersion is { } catalog
                ? catalog with { ExpectedPackageSha256 = "" }
                : null;
            _ = ImportPackageFromPathAsync(dialog.FileName, expectedMetadata, automatic: false);
        }
    }

    private void StartDownloadWatcher()
    {
        StopDownloadWatcher();

        string downloads = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "Downloads");

        if (!Directory.Exists(downloads))
        {
            CatalogNotice.Text = "No existe la carpeta Descargas estándar. La importación automática no puede vigilarla; usa «Importar archivo descargado».";
            return;
        }

        _downloadWatcher = new FileSystemWatcher(downloads)
        {
            IncludeSubdirectories = false,
            Filter = "*",
            NotifyFilter = NotifyFilters.FileName | NotifyFilters.Size | NotifyFilters.LastWrite,
            EnableRaisingEvents = false
        };
        _downloadWatcher.Created += DownloadWatcher_FileObserved;
        _downloadWatcher.Renamed += DownloadWatcher_FileRenamed;
        _downloadWatcher.EnableRaisingEvents = true;
    }

    private void StopDownloadWatcher()
    {
        if (_downloadWatcher == null)
            return;

        _downloadWatcher.EnableRaisingEvents = false;
        _downloadWatcher.Created -= DownloadWatcher_FileObserved;
        _downloadWatcher.Renamed -= DownloadWatcher_FileRenamed;
        _downloadWatcher.Dispose();
        _downloadWatcher = null;
    }

    private void DownloadWatcher_FileRenamed(object sender, RenamedEventArgs e) =>
        ObserveDownloadedFile(e.FullPath);

    private void DownloadWatcher_FileObserved(object sender, FileSystemEventArgs e) =>
        ObserveDownloadedFile(e.FullPath);

    private void ObserveDownloadedFile(string path)
    {
        CatalogVersion? expected = _pendingCatalogVersion;
        string extension = Path.GetExtension(path).ToLowerInvariant();
        if (expected == null || extension is not ".apk" and not ".xapk" and not ".apkm" and not ".zip")
            return;

        try
        {
            if (File.GetLastWriteTimeUtc(path) < _pendingDownloadStartedUtc.AddSeconds(-3))
                return;
        }
        catch
        {
            return;
        }

        if (Interlocked.CompareExchange(ref _autoImportInProgress, 1, 0) != 0)
            return;

        _ = Task.Run(async () =>
        {
            try
            {
                if (!await WaitForStableDownloadAsync(path, TimeSpan.FromSeconds(60)))
                    return;

                var operation = Dispatcher.InvokeAsync(() =>
                    ImportPackageFromPathAsync(path, expected, automatic: true, verifyCatalogArchive: false));
                await operation.Task.Unwrap();
            }
            catch (Exception ex)
            {
                await Dispatcher.InvokeAsync(() =>
                {
                    CatalogNotice.Text = "No se pudo importar automáticamente: " + ex.Message +
                        ". Puedes seleccionar el archivo manualmente.";
                    SetStatus("Importación automática fallida.");
                });
            }
            finally
            {
                Interlocked.Exchange(ref _autoImportInProgress, 0);
            }
        });
    }

    private static async Task<bool> WaitForStableDownloadAsync(string path, TimeSpan timeout)
    {
        var started = DateTime.UtcNow;
        long lastLength = -1;
        int stableChecks = 0;

        while (DateTime.UtcNow - started < timeout)
        {
            await Task.Delay(1000);
            try
            {
                var info = new FileInfo(path);
                if (!info.Exists || info.Length <= 0)
                {
                    stableChecks = 0;
                    continue;
                }

                if (info.Length == lastLength)
                    stableChecks++;
                else
                    stableChecks = 0;

                lastLength = info.Length;
                if (stableChecks >= 2)
                    return true;
            }
            catch (IOException)
            {
                stableChecks = 0;
            }
            catch (UnauthorizedAccessException)
            {
                stableChecks = 0;
            }
        }

        return false;
    }

    private async Task<bool> ImportPackageFromPathAsync(
        string packagePath,
        CatalogVersion? expected,
        bool automatic,
        bool verifyCatalogArchive = false)
    {
        if (!File.Exists(packagePath))
            return false;

        try
        {
            IsEnabled = false;
            SetStatus("Inspeccionando el APK/XAPK/APKM, su versión, arquitectura, OBB y hashes de contenido...");
            PackageImportResult result;
            CatalogVersion? packageExpectation = expected;
            if (!verifyCatalogArchive && packageExpectation != null)
                packageExpectation = packageExpectation with { ExpectedPackageSha256 = "" };

            try
            {
                result = await PackageArchiveImporter.ImportAsync(
                    packagePath, _store.GameVersionsDirectory, packageExpectation);
            }
            catch (InvalidDataException ex) when (
                ex.Message.StartsWith("Este APK no incluye el archivo de datos OBB", StringComparison.Ordinal))
            {
                var obbDialog = new OpenFileDialog
                {
                    Title = "Selecciona el OBB que corresponde exactamente a este APK",
                    Filter = "Datos OBB (*.obb)|*.obb",
                    CheckFileExists = true
                };

                if (obbDialog.ShowDialog(this) != true)
                {
                    SetStatus("Importación cancelada: falta el OBB correspondiente.");
                    return false;
                }

                result = await PackageArchiveImporter.ImportAsync(
                    packagePath, _store.GameVersionsDirectory, packageExpectation, obbDialog.FileName);
            }

            GameBuild? build = _state.Builds.FirstOrDefault(b =>
                string.Equals(b.Id, result.BuildKey, StringComparison.OrdinalIgnoreCase));

            if (build == null)
            {
                string displayVersion = string.IsNullOrWhiteSpace(result.VersionName)
                    ? result.VersionCode.ToString()
                    : result.VersionName;

                build = new GameBuild
                {
                    Id = result.BuildKey,
                    DisplayName = displayVersion,
                    SoPath = result.SoPath,
                    ObbPath = result.ObbPath,
                    Architecture = result.Architecture,
                    PackageName = result.PackageName,
                    VersionName = displayVersion,
                    VersionCode = result.VersionCode,
                    VersionCodeMajor = result.VersionCodeMajor,
                    PackageSha256 = result.ArchiveSha256,
                    SourceLabel = expected == null
                        ? "Archivo seleccionado localmente; origen no verificado."
                        : new Uri(expected.SourceUrl).Host + " (solo se abrió esa página; no se ha verificado el origen real del archivo).",
                    SoSha256 = result.SoSha256,
                    ObbSha256 = result.ObbSha256,
                    NativeLibraries = result.NativeLibraries.ToList(),
                    SoLength = result.SoLength,
                    ObbLength = result.ObbLength,
                    SoLastWriteUtcTicks = new FileInfo(result.SoPath).LastWriteTimeUtc.Ticks,
                    ObbLastWriteUtcTicks = new FileInfo(result.ObbPath).LastWriteTimeUtc.Ticks,
                    Provenance = "Importado desde " + Path.GetFileName(packagePath) +
                        ". Paquete SHA-256: " + result.ArchiveSha256
                };
                _state.Builds.Add(build);
            }

            if (ActiveProfile is PlayerProfile profile)
                profile.PreferredBuildId = build.Id;

            RegisterJugarForNewBuild();
            SaveState();
            RefreshBuilds();
            BuildList.SelectedItem = build;
            StopDownloadWatcher();
            _pendingCatalogVersion = null;

            string message =
                "Versión importada: " + build.DisplayName + "\n" +
                "Paquete: " + build.PackageName + "\n" +
                "VersionCode: " + build.VersionCode + "\n" +
                "Arquitectura elegida: " + build.Architecture + "\n" +
                "Los archivos se guardan una sola vez y se comparten entre perfiles.\n\n" +
                "IMPORTANTE: la importación correcta no demuestra que el motor pueda ejecutar esta versión. " +
                "La firma del APK y el estado antivirus tampoco se han certificado automáticamente.";

            CatalogNotice.Text = message;
            SetStatus("Importación completada: PvZ 2 " + build.DisplayName + " (" + build.Architecture + "). Arranque todavía no validado.");

            if (!automatic)
                MessageBox.Show(message, "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Information);
            return true;
        }
        catch (Exception ex)
        {
            MessageBox.Show("No se pudo importar el paquete:\n" + ex.Message,
                "PVZ2 PC Native", MessageBoxButton.OK, MessageBoxImage.Error);
            CatalogNotice.Text = ex.Message;
            SetStatus("Importación bloqueada: " + ex.Message);
            return false;
        }
        finally
        {
            IsEnabled = true;
        }
    }

    private void OpenBuildFolder_Click(object sender, RoutedEventArgs e)
    {
        if (BuildList.SelectedItem is not GameBuild build)
            return;
        string folder = Path.GetDirectoryName(build.SoPath) ?? "";
        OpenFolder(folder);
    }

    private void OpenMods_Click(object sender, RoutedEventArgs e)
    {
        EnsureModsFolder();
        OpenFolder(_store.ModsDirectory);
    }

    private void RefreshMods_Click(object sender, RoutedEventArgs e)
    {
        ModInventorySnapshot inventory = RefreshMods();
        SetStatus($"Mods: {inventory.ReadableManifests} tarjetas válidas, {inventory.MissingManifests} sin mod.json, {inventory.InvalidManifests} con error, {inventory.SkippedLinks} enlaces omitidos. El Mod Menu se activa en su tarjeta; los overlays externos abajo.");
    }

    private void ResourceOverlay_Changed(object sender, RoutedEventArgs e)
    {
        if (!_ready || _refreshingOverlayControls || ActiveProfile is not PlayerProfile profile ||
            BuildList.SelectedItem is not GameBuild build)
            return;

        profile.ResourceOverlayIdsByBuild ??= [];
        profile.EnabledResourceOverlayBuildIds ??= [];
        bool enabled = ResourceOverlaySwitch.IsChecked == true;
        if (enabled && SelectedRuntime?.SupportsResourceOverlay != true)
        {
            RefreshResourceOverlayControls();
            MessageBox.Show("El motor seleccionado no declara soporte verificado para overlays. El paquete se conserva, pero no se activará.",
                "Motor sin soporte de overlays", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }
        bool hasOverlay = profile.ResourceOverlayIdsByBuild.TryGetValue(build.Id, out string? overlayId) &&
                          !string.IsNullOrWhiteSpace(overlayId);
        if (enabled && (!hasOverlay || !File.Exists(Path.Combine(
                _store.GetProfileModOverlayDirectory(profile, build, overlayId!), "overlay-manifest.json"))))
        {
            RefreshResourceOverlayControls();
            MessageBox.Show("Importa primero un overlay válido para este perfil y versión.",
                "Overlay no disponible", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        if (enabled)
            profile.EnabledResourceOverlayBuildIds.Add(build.Id);
        else
            profile.EnabledResourceOverlayBuildIds.Remove(build.Id);
        SaveState();
        RefreshResourceOverlayControls();
        SetStatus(enabled
            ? "Overlay activado solo para «" + profile.Name + "» / " + build.DisplayName + ". Se verificará de nuevo al pulsar JUGAR."
            : "Overlay desactivado para «" + profile.Name + "» / " + build.DisplayName + ". Sus archivos importados se conservan.");
    }

    private async void ImportResourceOverlay_Click(object sender, RoutedEventArgs e)
    {
        if (ActiveProfile is not PlayerProfile profile || BuildList.SelectedItem is not GameBuild build)
        {
            MessageBox.Show("Selecciona un perfil y una versión del juego antes de importar.",
                "Overlay de recursos", MessageBoxButton.OK, MessageBoxImage.Information);
            return;
        }

        var dialog = new OpenFolderDialog
        {
            Title = "Selecciona la carpeta que contiene overlay-manifest.json"
        };
        if (dialog.ShowDialog(this) != true)
            return;

        IsEnabled = false;
        SetStatus("Validando el manifiesto, las rutas y los hashes del overlay…");
        try
        {
            string destinationRoot = _store.GetProfileModOverlayRoot(profile, build);
            ResourceOverlayValidation result = await ResourceOverlayPackage.ImportAsync(
                dialog.FolderName, destinationRoot, build);

            profile.ResourceOverlayIdsByBuild ??= [];
            profile.EnabledResourceOverlayBuildIds ??= [];
            profile.ResourceOverlayIdsByBuild[build.Id] = result.OverlayId;
            profile.EnabledResourceOverlayBuildIds.Remove(build.Id);
            SaveState();
            RefreshResourceOverlayControls();
            SetStatus($"Overlay importado y verificado, desactivado por defecto para «{profile.Name}» / {build.DisplayName}: {result.FileCount} archivos, {result.TotalBytes:N0} bytes, SHA-256 de manifiesto {result.ManifestSha256}. Activa el interruptor para montarlo.");
        }
        catch (Exception ex) when (ex is not OperationCanceledException)
        {
            SetStatus("No se importó el overlay: " + ex.Message);
            MessageBox.Show("No se importó el overlay. No se modificaron el juego ni las partidas.\n\n" + ex.Message,
                "Overlay rechazado", MessageBoxButton.OK, MessageBoxImage.Warning);
        }
        finally
        {
            IsEnabled = true;
        }
    }

    private void OpenData_Click(object sender, RoutedEventArgs e)
    {
        OpenFolder(_store.RootDirectory);
    }

    private static void OpenFolder(string folder)
    {
        if (string.IsNullOrWhiteSpace(folder))
            return;
        Directory.CreateDirectory(folder);
        Process.Start(new ProcessStartInfo
        {
            FileName = "explorer.exe",
            Arguments = "\"" + folder + "\"",
            UseShellExecute = true
        });
    }

    private static string? FindProjectLogScript()
    {
        DirectoryInfo? directory = new(AppContext.BaseDirectory);
        while (directory != null)
        {
            string candidate = Path.Combine(directory.FullName, "tools", "project-log.ps1");
            if (File.Exists(candidate))
                return candidate;
            directory = directory.Parent;
        }
        return null;
    }

    private static void ForwardProjectLog(
        string action,
        string component,
        string eventName,
        string level,
        string value)
    {
        try
        {
            string? loggerPath = FindProjectLogScript();
            if (loggerPath == null)
                return;

            var start = new ProcessStartInfo
            {
                FileName = "powershell.exe",
                WorkingDirectory = Path.GetDirectoryName(loggerPath)!,
                UseShellExecute = false,
                CreateNoWindow = true
            };
            start.ArgumentList.Add("-NoProfile");
            start.ArgumentList.Add("-ExecutionPolicy");
            start.ArgumentList.Add("Bypass");
            start.ArgumentList.Add("-File");
            start.ArgumentList.Add(loggerPath);
            start.ArgumentList.Add("-Action");
            start.ArgumentList.Add(action);
            start.ArgumentList.Add("-Component");
            start.ArgumentList.Add(component);
            start.ArgumentList.Add("-Level");
            start.ArgumentList.Add(level);

            if (string.Equals(action, "IMPORT", StringComparison.OrdinalIgnoreCase))
            {
                start.ArgumentList.Add("-InputFile");
                start.ArgumentList.Add(value);
            }
            else
            {
                start.ArgumentList.Add("-Event");
                start.ArgumentList.Add(eventName);
                start.ArgumentList.Add("-Message");
                start.ArgumentList.Add(value);
            }

            using Process? loggerProcess = Process.Start(start);
            loggerProcess?.WaitForExit();
        }
        catch
        {
            // Logging must never prevent the launcher from starting or closing a game session.
        }
    }

    private static string? AskText(string title, string prompt, string initialValue = "")
    {
        var dialog = new Window
        {
            Title = title,
            Width = 430,
            Height = 175,
            WindowStartupLocation = WindowStartupLocation.CenterOwner,
            ResizeMode = ResizeMode.NoResize,
            Owner = System.Windows.Application.Current.MainWindow,
            Background = (System.Windows.Media.Brush)System.Windows.Application.Current.FindResource("PanelBrush"),
            Foreground = (System.Windows.Media.Brush)System.Windows.Application.Current.FindResource("TextBrush")
        };

        var panel = new StackPanel { Margin = new Thickness(18) };
        panel.Children.Add(new TextBlock { Text = prompt, Margin = new Thickness(2, 0, 2, 8) });
        var input = new TextBox { Text = initialValue };
        panel.Children.Add(input);

        var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right };
        var ok = new Button { Content = "Aceptar", IsDefault = true, MinWidth = 90 };
        var cancel = new Button { Content = "Cancelar", IsCancel = true, MinWidth = 90, Background = System.Windows.Media.Brushes.LightGray };
        ok.Click += (_, _) => { dialog.DialogResult = true; dialog.Close(); };
        buttons.Children.Add(ok);
        buttons.Children.Add(cancel);
        panel.Children.Add(buttons);
        dialog.Content = panel;

        input.Focus();
        input.SelectAll();
        return dialog.ShowDialog() == true ? input.Text : null;
    }
}
