using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using Microsoft.Win32;

namespace Pvz2Pc.Installer;

/* Installer for PvZ2 PC Native (0.3.16 Alfa).
 *
 * Everything goes into ONE folder the player picks: Launcher\, JUGAR\ (engine),
 * licences, and Datos\ (downloaded game, profiles, saves, logs -- see
 * dataFolder in paquete.json). Nothing is written to AppData or the registry.
 * Re-installing over an existing copy replaces the program files and never
 * touches Datos\. The only files created outside that folder are the optional
 * shortcuts (Desktop / Start menu). Uninstall = delete the folder. */
public static class Program
{
    [STAThread]
    public static int Main(string[] args)
    {
        /* Unattended mode for tests, scripts and self-updates:
         *   --instalar-en <folder> [--abrir] */
        if (args.Length >= 2 && args[0] == "--instalar-en")
        {
            bool launchAfter = args.Length >= 3 && string.Equals(args[2], "--abrir", StringComparison.OrdinalIgnoreCase);
            try
            {
                string target = Path.GetFullPath(args[1]);
                InstallerWindow.Install(target, false, false, new Progress<(double, string)>());
                if (launchAfter)
                {
                    string exe = Path.Combine(target, "Launcher", "PVZ2 PC Native Launcher.exe");
                    if (File.Exists(exe))
                        System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(exe)
                        {
                            UseShellExecute = true,
                            WorkingDirectory = Path.GetDirectoryName(exe)!
                        });
                }
                return 0;
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException)
            {
                return 1;
            }
        }
        var app = new Application();
        app.Run(new InstallerWindow());
        return 0;
    }
}

public sealed class InstallerWindow : Window
{
    private const string ProductName = "PvZ 2 PC Native";
    private const string Version = "0.3.16 Alfa";
    private static readonly Brush Bg = new SolidColorBrush(Color.FromRgb(0x14, 0x24, 0x18));
    private static readonly Brush Panel = new SolidColorBrush(Color.FromRgb(0x1D, 0x33, 0x22));
    private static readonly Brush Accent = new SolidColorBrush(Color.FromRgb(0xF7, 0xC8, 0x44));
    private static readonly Brush Leaf = new SolidColorBrush(Color.FromRgb(0x7C, 0xD3, 0x4C));
    private static readonly Brush TextColor = new SolidColorBrush(Color.FromRgb(0xEE, 0xF2, 0xEA));
    private static readonly Brush Muted = new SolidColorBrush(Color.FromRgb(0xA9, 0xB8, 0xA6));

    private readonly TextBlock _title = new() { FontSize = 24, FontWeight = FontWeights.Black };
    private readonly TextBlock _step = new() { FontSize = 12, Margin = new Thickness(0, 4, 0, 14) };
    private readonly ContentControl _page = new();
    private readonly Button _back = MakeButton("< Atrás");
    private readonly Button _next = MakeButton("Siguiente >");
    private readonly Button _cancel = MakeButton("Cancelar");
    private int _index;

    private readonly CheckBox _acceptLegal = new() { Content = "He leído el aviso y lo acepto" };
    private readonly TextBox _folder = new() { FontSize = 14, Padding = new Thickness(6), MinWidth = 420 };
    private readonly TextBlock _folderInfo = new() { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 10, 0, 0) };
    private readonly CheckBox _desktop = new() { Content = "Acceso directo en el Escritorio", IsChecked = true };
    private readonly CheckBox _startMenu = new() { Content = "Acceso directo en el menú Inicio", IsChecked = true };
    private readonly CheckBox _launch = new() { Content = "Abrir el launcher al terminar", IsChecked = true };
    private readonly ProgressBar _progress = new() { Height = 18, Minimum = 0, Maximum = 1 };
    private readonly TextBlock _progressText = new() { Margin = new Thickness(0, 8, 0, 0), TextWrapping = TextWrapping.Wrap };
    private bool _installed;

    public InstallerWindow()
    {
        Title = "Instalar " + ProductName + " " + Version;
        Width = 680;
        Height = 500;
        ResizeMode = ResizeMode.NoResize;
        WindowStartupLocation = WindowStartupLocation.CenterScreen;
        Background = Bg;
        Foreground = TextColor;
        FontFamily = new FontFamily("Segoe UI");
        FontSize = 14;

        _folder.Text = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), "PvZ2 PC Native");
        _folder.TextChanged += (_, _) => UpdateFolderInfo();
        _acceptLegal.Checked += (_, _) => _next.IsEnabled = true;
        _acceptLegal.Unchecked += (_, _) => _next.IsEnabled = false;
        foreach (CheckBox c in new[] { _acceptLegal, _desktop, _startMenu, _launch })
        {
            c.Foreground = TextColor;
            c.Margin = new Thickness(0, 6, 0, 0);
        }

        _title.Foreground = Accent;
        _step.Foreground = Leaf;
        var buttons = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right };
        buttons.Children.Add(_back);
        buttons.Children.Add(_next);
        buttons.Children.Add(_cancel);
        _back.Click += (_, _) => Show(_index - 1);
        _next.Click += (_, _) => Next();
        _cancel.Click += (_, _) => Close();

        var root = new DockPanel { Margin = new Thickness(26) };
        DockPanel.SetDock(buttons, Dock.Bottom);
        root.Children.Add(buttons);
        var header = new StackPanel();
        header.Children.Add(_title);
        header.Children.Add(_step);
        DockPanel.SetDock(header, Dock.Top);
        root.Children.Add(header);
        var card = new Border
        {
            Background = Panel, CornerRadius = new CornerRadius(12), Padding = new Thickness(20),
            Margin = new Thickness(0, 0, 0, 16), Child = _page
        };
        root.Children.Add(card);
        Content = root;
        Show(0);
    }

    private static Button MakeButton(string text) => new()
    {
        Content = text, MinWidth = 110, Height = 34, Margin = new Thickness(8, 0, 0, 0),
        FontWeight = FontWeights.SemiBold
    };

    private static TextBlock Para(string text, Brush? color = null, double size = 14, bool bold = false) => new()
    {
        Text = text, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 10),
        Foreground = color ?? TextColor, FontSize = size, FontWeight = bold ? FontWeights.Bold : FontWeights.Normal
    };

    private void Show(int index)
    {
        _index = index;
        _back.IsEnabled = index > 0 && index < 4;
        _next.IsEnabled = true;
        _next.Content = "Siguiente >";
        _cancel.IsEnabled = index != 4;
        var p = new StackPanel();
        switch (index)
        {
            case 0:
                _title.Text = ProductName + " " + Version;
                _step.Text = "Paso 1 de 5 · Bienvenida";
                p.Children.Add(Para("Juega al Plants vs. Zombies 2 ORIGINAL de Android en tu PC, sin emulador."));
                p.Children.Add(Para("ALFA: se puede jugar, pero tiene fallos y cosas a medias. Haz copias de tu partida.", Accent, bold: true));
                p.Children.Add(Para("Necesitas: Windows 10/11 de 64 bits, gráfica con OpenGL 3.0 y unos 3 GB libres."));
                p.Children.Add(Para("Internet solo para descargar el juego la primera vez (lo hace el launcher).", Muted));
                break;
            case 1:
                _title.Text = "Aviso importante";
                _step.Text = "Paso 2 de 5 · Léelo, son 5 líneas";
                p.Children.Add(Para("• Plants vs. Zombies 2 es de Electronic Arts y PopCap. Este proyecto NO es oficial ni está aprobado por EA."));
                p.Children.Add(Para("• Este instalador NO trae el juego. El launcher descarga el paquete oficial gratuito y comprueba que es el auténtico."));
                p.Children.Add(Para("• Es gratis y no se vende. Sin trampas de pago: lo que depende de los servidores de EA (Arena, eventos, tienda real) no funciona."));
                p.Children.Add(Para("• Software ALFA, sin garantía. Licencias de terceros en la carpeta LICENCIAS."));
                p.Children.Add(_acceptLegal);
                _next.IsEnabled = _acceptLegal.IsChecked == true;
                break;
            case 2:
                _title.Text = "¿Dónde lo instalo?";
                _step.Text = "Paso 3 de 5 · Carpeta";
                p.Children.Add(Para("TODO irá en esta carpeta: el programa, el juego descargado, tus partidas y los registros. Nada se guarda en otro sitio."));
                var row = new StackPanel { Orientation = Orientation.Horizontal };
                row.Children.Add(_folder);
                var browse = MakeButton("Examinar…");
                browse.Click += (_, _) =>
                {
                    var dialog = new OpenFolderDialog { Title = "Elige la carpeta donde instalar " + ProductName };
                    if (dialog.ShowDialog(this) == true)
                        _folder.Text = Path.Combine(dialog.FolderName, "PvZ2 PC Native");
                };
                row.Children.Add(browse);
                p.Children.Add(row);
                _folderInfo.Foreground = Muted;
                p.Children.Add(_folderInfo);
                UpdateFolderInfo();
                break;
            case 3:
                _title.Text = "Últimos detalles";
                _step.Text = "Paso 4 de 5 · Opciones";
                p.Children.Add(Para("Se instalará en:"));
                p.Children.Add(Para(_folder.Text, Accent, bold: true));
                p.Children.Add(_desktop);
                p.Children.Add(_startMenu);
                p.Children.Add(_launch);
                p.Children.Add(Para("Los accesos directos son lo único que se crea fuera de la carpeta.", Muted, 12));
                _next.Content = "Instalar";
                break;
            case 4:
                _title.Text = "Instalando…";
                _step.Text = "Paso 5 de 5";
                p.Children.Add(_progress);
                p.Children.Add(_progressText);
                _next.IsEnabled = false;
                break;
            case 5:
                _title.Text = "¡Listo!";
                _step.Text = "Instalación terminada";
                p.Children.Add(Para(ProductName + " " + Version + " está en:"));
                p.Children.Add(Para(_folder.Text, Accent, bold: true));
                p.Children.Add(Para("Primeros pasos: pestaña «Descargar versiones» → elige 8.8.1 o 13.5.2 → pestaña «Inicio» → JUGAR."));
                p.Children.Add(Para("Para desinstalar: borra la carpeta. Ojo: dentro, «Datos» guarda tus partidas.", Muted, 12));
                _next.Content = "Cerrar";
                _back.IsEnabled = false;
                _cancel.IsEnabled = false;
                break;
        }
        _page.Content = p;
    }

    private string? FolderProblem(string folder, out bool isUpdate)
    {
        isUpdate = false;
        if (string.IsNullOrWhiteSpace(folder) || !Path.IsPathFullyQualified(folder))
            return "Escribe una ruta completa, por ejemplo C:\\Juegos\\PvZ2 PC Native.";
        string full = Path.GetFullPath(folder);
        foreach (Environment.SpecialFolder protectedFolder in new[]
                 {
                     Environment.SpecialFolder.ProgramFiles, Environment.SpecialFolder.ProgramFilesX86,
                     Environment.SpecialFolder.Windows
                 })
        {
            string pf = Environment.GetFolderPath(protectedFolder);
            if (pf.Length > 0 && full.StartsWith(pf, StringComparison.OrdinalIgnoreCase))
                return "Esa carpeta es del sistema y el launcher no podría guardar ahí el juego ni tus partidas. Elige otra (por ejemplo C:\\Juegos).";
        }
        if (Directory.Exists(full) && Directory.EnumerateFileSystemEntries(full).Any())
        {
            if (File.Exists(Path.Combine(full, "paquete.json")))
                isUpdate = true;
            else
                return "Esa carpeta ya tiene otras cosas. Elige una carpeta nueva o vacía.";
        }
        return null;
    }

    private void UpdateFolderInfo()
    {
        string folder = _folder.Text.Trim();
        string? problem = FolderProblem(folder, out bool isUpdate);
        string space = "";
        try
        {
            string? drive = Path.GetPathRoot(Path.GetFullPath(folder));
            if (!string.IsNullOrEmpty(drive))
            {
                var info = new DriveInfo(drive);
                double freeGb = info.AvailableFreeSpace / 1024.0 / 1024 / 1024;
                space = $"Espacio libre en {drive}: {freeGb:0.0} GB" + (freeGb < 3 ? "  ⚠ menos de 3 GB, puede no caber el juego." : ".");
            }
        }
        catch (Exception ex) when (ex is ArgumentException or IOException or UnauthorizedAccessException or NotSupportedException)
        {
        }
        _folderInfo.Text = problem ?? ((isUpdate
            ? "Ya hay una instalación aquí: se actualizará el programa y se CONSERVARÁN tus partidas (carpeta Datos). "
            : "Se creará la carpeta si no existe. ") + space);
        _folderInfo.Foreground = problem != null ? Brushes.OrangeRed : Muted;
    }

    private async void Next()
    {
        if (_index == 2)
        {
            string? problem = FolderProblem(_folder.Text.Trim(), out bool isUpdate);
            if (problem != null)
            {
                MessageBox.Show(this, problem, "Carpeta no válida", MessageBoxButton.OK, MessageBoxImage.Warning);
                return;
            }
            if (MessageBox.Show(this,
                    (isUpdate ? "Se ACTUALIZARÁ la instalación de:\n\n" : "Todo se instalará y guardará en:\n\n") +
                    Path.GetFullPath(_folder.Text.Trim()) + "\n\n¿Seguro que quieres esta carpeta?",
                    "Confirmar carpeta", MessageBoxButton.YesNo, MessageBoxImage.Question) != MessageBoxResult.Yes)
                return;
        }
        if (_index == 3)
        {
            Show(4);
            await InstallAsync();
            return;
        }
        if (_index == 5)
        {
            if (_installed && _launch.IsChecked == true)
                StartLauncher();
            Close();
            return;
        }
        Show(_index + 1);
    }

    private async Task InstallAsync()
    {
        string target = Path.GetFullPath(_folder.Text.Trim());
        bool desktop = _desktop.IsChecked == true, startMenu = _startMenu.IsChecked == true;
        var progress = new Progress<(double value, string text)>(p =>
        {
            _progress.Value = p.value;
            _progressText.Text = p.text;
        });
        try
        {
            await Task.Run(() => Install(target, desktop, startMenu, progress));
            _installed = true;
            Show(5);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidDataException)
        {
            _progressText.Text = "No se pudo instalar: " + ex.Message;
            _progressText.Foreground = Brushes.OrangeRed;
            _cancel.IsEnabled = true;
            _cancel.Content = "Cerrar";
        }
    }

    internal static void Install(string target, bool desktop, bool startMenu, IProgress<(double, string)> progress)
    {
        using Stream payload = Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip")
            ?? throw new InvalidDataException("El instalador está incompleto (falta payload.zip).");
        using var zip = new ZipArchive(payload, ZipArchiveMode.Read);
        Directory.CreateDirectory(target);
        string dataFolder = "Datos";
        int total = zip.Entries.Count, done = 0;
        foreach (ZipArchiveEntry entry in zip.Entries)
        {
            string relative = entry.FullName.Replace('\\', '/').TrimStart('/');
            string destination = Path.GetFullPath(Path.Combine(target, relative));
            if (!destination.StartsWith(target + Path.DirectorySeparatorChar, StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Ruta no válida en el paquete: " + entry.FullName);
            if (relative.StartsWith(dataFolder + "/", StringComparison.OrdinalIgnoreCase))
                continue; /* never overwrite the player's data */
            progress.Report(((double)done / total, "Copiando " + relative));
            if (relative.EndsWith('/'))
            {
                Directory.CreateDirectory(destination);
            }
            else
            {
                Directory.CreateDirectory(Path.GetDirectoryName(destination)!);
                ExtractWaiting(entry, destination, progress);
            }
            ++done;
        }
        Directory.CreateDirectory(Path.Combine(target, dataFolder));
        progress.Report((1.0, "Creando accesos directos…"));
        string launcher = LauncherPath(target);
        if (desktop)
            CreateShortcut(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), ProductName + ".lnk"), launcher);
        if (startMenu)
        {
            string programs = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs), ProductName);
            Directory.CreateDirectory(programs);
            CreateShortcut(Path.Combine(programs, ProductName + ".lnk"), launcher);
        }
        progress.Report((1.0, "Terminado."));
    }

    /* The launcher that asked for the update may still be closing, and an antivirus may be reading
     * the file: wait up to 20 seconds. Giving up at once left updates from 0.3.7 half done. */
    private static void ExtractWaiting(ZipArchiveEntry entry, string destination, IProgress<(double, string)> progress)
    {
        for (int attempt = 1; ; attempt++)
        {
            try
            {
                entry.ExtractToFile(destination, overwrite: true);
                return;
            }
            catch (Exception ex) when (attempt < 40 && (ex is IOException or UnauthorizedAccessException))
            {
                progress.Report((0, "Esperando a que se cierre " + Path.GetFileName(destination) + "…"));
                System.Threading.Thread.Sleep(500);
            }
        }
    }

    private static string LauncherPath(string target) =>
        Path.Combine(target, "Launcher", "PVZ2 PC Native Launcher.exe");

    private static void CreateShortcut(string linkPath, string targetExe)
    {
        Type? shellType = Type.GetTypeFromProgID("WScript.Shell");
        if (shellType == null)
            return;
        object shell = Activator.CreateInstance(shellType)!;
        object link = shellType.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, shell, new object[] { linkPath })!;
        Type linkType = link.GetType();
        linkType.InvokeMember("TargetPath", BindingFlags.SetProperty, null, link, new object[] { targetExe });
        linkType.InvokeMember("WorkingDirectory", BindingFlags.SetProperty, null, link, new object[] { Path.GetDirectoryName(targetExe)! });
        linkType.InvokeMember("Description", BindingFlags.SetProperty, null, link, new object[] { ProductName + " " + Version });
        linkType.InvokeMember("Save", BindingFlags.InvokeMethod, null, link, null);
    }

    private void StartLauncher()
    {
        string exe = LauncherPath(Path.GetFullPath(_folder.Text.Trim()));
        if (File.Exists(exe))
            System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(exe)
            {
                UseShellExecute = true,
                WorkingDirectory = Path.GetDirectoryName(exe)!
            });
    }
}
